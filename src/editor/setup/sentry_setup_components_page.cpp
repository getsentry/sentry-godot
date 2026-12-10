#include "sentry_setup_components_page.h"

#ifdef TOOLS_ENABLED

#include "editor/sdk_components/component_state.h"
#include "editor/setup/setup_features.h"

#include <godot_cpp/classes/h_box_container.hpp>

using namespace editor::sdk_components;
using namespace editor::setup;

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
	_emit_status_changed();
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

bool SentrySetupComponentsPage::is_finished() const {
	const ComponentIndex index = ComponentIndex::load();
	for (const Component &component : index.get_components()) {
		if (!_is_selected(component) || get_state(component) == ComponentState::INSTALLED) {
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
	} else if (p_what == NOTIFICATION_THEME_CHANGED) {
		_manage_hint->add_theme_color_override("font_color", get_theme_color("font_disabled_color", "Editor"));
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

	_install_button = memnew(Button);
	_install_button->set_text("Install");
	_install_button->set_tooltip_text("Install or update the selected components.");
	footer->add_child(_install_button);
}

#endif // TOOLS_ENABLED
