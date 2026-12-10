#include "sentry_setup_components_page.h"

#ifdef TOOLS_ENABLED

#include "editor/sdk_components/component_state.h"
#include "editor/setup/setup_features.h"

#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/popup_menu.hpp>
#include <godot_cpp/classes/style_box_flat.hpp>

using namespace editor::sdk_components;
using namespace editor::setup;

namespace {

// Gives button a copy of the theme's button style with two corners squared,
// so it visually joins the button next to it.
void _square_corners(Button *p_button, const Control *p_page, Corner p_first, Corner p_second) {
	for (const char *state : { "normal", "hover", "pressed", "hover_pressed", "disabled" }) {
		Ref<StyleBoxFlat> style = p_page->get_theme_stylebox(state, "Button");
		if (style.is_null()) {
			continue;
		}
		style = style->duplicate();
		style->set_corner_radius(p_first, 0);
		style->set_corner_radius(p_second, 0);
		p_button->add_theme_stylebox_override(state, style);
	}
}

} // unnamed namespace

bool SentrySetupComponentsPage::_is_locked(const Component &p_component) const {
	return p_component.required || get_state(p_component) != ComponentState::NOT_INSTALLED;
}

bool SentrySetupComponentsPage::_is_selected(const Component &p_component) const {
	if (_is_locked(p_component)) {
		return true;
	}
	if (const bool *choice = _choices.getptr(p_component.id)) {
		return *choice;
	}
	// Select by default if the component is needed by an enabled feature.
	return find_enabled_feature_needing(p_component.id) != FEATURE_NONE;
}

void SentrySetupComponentsPage::_update_selection() {
	bool can_install = false;
	const ComponentIndex index = ComponentIndex::load();
	for (const Component &component : index.get_components()) {
		const bool selected = _is_selected(component);
		const Feature feature = find_enabled_feature_needing(component.id);
		const String note = feature == FEATURE_NONE ? String() : String("Needed by enabled feature");
		_list->set_selection(component.id, selected, _is_locked(component), note);

		if (selected && get_state(component) != ComponentState::INSTALLED &&
				_installer && _installer->get_job(component.id).is_null()) {
			can_install = true;
		}
	}
	_install_button->set_disabled(!can_install);
}

void SentrySetupComponentsPage::_on_selection_toggled(const String &p_id, bool p_selected) {
	_choices[p_id] = p_selected;
	_update_selection();
}

void SentrySetupComponentsPage::_on_component_changed(const String &p_id) {
	if (is_visible_in_tree()) {
		_update_selection();
	}
	_emit_status_changed();
}

void SentrySetupComponentsPage::_on_install_pressed() {
	ERR_FAIL_NULL(_installer);
	const ComponentIndex index = ComponentIndex::load();
	for (const Component &component : index.get_components()) {
		if (_is_selected(component) && get_state(component) != ComponentState::INSTALLED) {
			_installer->download_and_install(component.id);
		}
	}
}

void SentrySetupComponentsPage::_on_install_menu_id_pressed(int p_id) {
	if (p_id == INSTALL_FROM_FILE) {
		const float scale = EditorInterface::get_singleton()->get_editor_scale();
		_choose_archive_dialog->popup_centered_clamped(Vector2i(800, 600) * scale, 0.8);
	}
}

void SentrySetupComponentsPage::_on_archive_selected(const String &p_path) {
	ERR_FAIL_NULL(_installer);
	const String error = _installer->install_from_archive(p_path);
	if (!error.is_empty()) {
		_archive_error_dialog->set_text(error);
		_archive_error_dialog->reset_size();
		_archive_error_dialog->popup_centered();
	}
}

bool SentrySetupComponentsPage::is_finished() const {
	const ComponentIndex index = ComponentIndex::load();
	for (const Component &component : index.get_components()) {
		const ComponentState state = get_state(component);
		const bool needed = component.required || state == ComponentState::OUTDATED ||
				find_enabled_feature_needing(component.id) != FEATURE_NONE;
		if (!needed || state == ComponentState::INSTALLED) {
			continue;
		}
		// A running install counts, so users are not held here while it downloads.
		const Ref<SentryComponentInstallJob> job = _installer ? _installer->get_job(component.id) : Ref<SentryComponentInstallJob>();
		if (job.is_null() || job->get_phase() == SentryComponentInstallJob::Phase::CANCELLING) {
			return false;
		}
	}
	return true;
}

void SentrySetupComponentsPage::set_installer(SentryComponentInstaller *p_installer) {
	_installer = p_installer;
	_list->set_installer(p_installer);
	_installer->connect("component_changed", callable_mp(this, &SentrySetupComponentsPage::_on_component_changed));
}

void SentrySetupComponentsPage::_refresh() {
	_list->refresh();
	_update_selection();
}

void SentrySetupComponentsPage::_notification(int p_what) {
	if (p_what == NOTIFICATION_READY) {
		_list->connect("selection_toggled", callable_mp(this, &SentrySetupComponentsPage::_on_selection_toggled));
		_install_button->connect("pressed", callable_mp(this, &SentrySetupComponentsPage::_on_install_pressed));
		_install_menu->get_popup()->connect("id_pressed", callable_mp(this, &SentrySetupComponentsPage::_on_install_menu_id_pressed));
		_choose_archive_dialog->connect("file_selected", callable_mp(this, &SentrySetupComponentsPage::_on_archive_selected));
	} else if (p_what == NOTIFICATION_THEME_CHANGED) {
		_manage_hint->add_theme_color_override("font_color", get_theme_color("font_disabled_color", "Editor"));
		// Weld these two visually together.
		_square_corners(_install_button, this, CORNER_TOP_RIGHT, CORNER_BOTTOM_RIGHT);
		_square_corners(_install_menu, this, CORNER_TOP_LEFT, CORNER_BOTTOM_LEFT);
		_install_menu->set_button_icon(get_theme_icon("GuiDropdown", "EditorIcons"));
	}
}

SentrySetupComponentsPage::SentrySetupComponentsPage() {
	_add_text("Review the selected components, then click Install. The installer adds the files to the Sentry addon folder. "
			  "Downloads continue even if you close the wizard.");

	_list = memnew(SentryComponentList);
	_list->set_selection_mode(true);
	_list->set_v_size_flags(SIZE_EXPAND_FILL);
	add_child(_list);

	HBoxContainer *footer = memnew(HBoxContainer);
	add_child(footer);

	_manage_hint = memnew(Label);
	_manage_hint->set_text("Manage components later from Project > Tools > Sentry > Manage Components");
	_manage_hint->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
	_manage_hint->set_h_size_flags(SIZE_EXPAND_FILL);
	footer->add_child(_manage_hint);

	HBoxContainer *install_box = memnew(HBoxContainer);
	install_box->add_theme_constant_override("separation", 0);
	footer->add_child(install_box);

	_install_button = memnew(Button);
	_install_button->set_text("Install");
	_install_button->set_tooltip_text("Install or update the selected components.");
	install_box->add_child(_install_button);

	_install_menu = memnew(MenuButton);
	_install_menu->set_flat(false);
	_install_menu->set_tooltip_text("More ways to install.");
	_install_menu->get_popup()->add_item("Install from File...", INSTALL_FROM_FILE);
	install_box->add_child(_install_menu);

	_choose_archive_dialog = memnew(EditorFileDialog);
	_choose_archive_dialog->set_access(EditorFileDialog::ACCESS_FILESYSTEM);
	_choose_archive_dialog->set_file_mode(EditorFileDialog::FILE_MODE_OPEN_FILE);
	_choose_archive_dialog->add_filter("*.zip", "Sentry SDK component archive");
	add_child(_choose_archive_dialog);

	_archive_error_dialog = memnew(AcceptDialog);
	_archive_error_dialog->set_title("Sentry Components");
	add_child(_archive_error_dialog);
}

#endif // TOOLS_ENABLED
