#include "sentry_setup_dialog.h"

#ifdef TOOLS_ENABLED

#include "editor/res/sentry_logo_wordmark.svg.gen.h"
#include "editor/setup/sentry_setup_components_page.h"
#include "editor/setup/sentry_setup_connect_page.h"
#include "editor/setup/sentry_setup_features_page.h"
#include "editor/setup/sentry_setup_finish_page.h"
#include "editor/setup/sentry_setup_welcome_page.h"

#include <godot_cpp/classes/dpi_texture.hpp>
#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/margin_container.hpp>
#include <godot_cpp/classes/scroll_container.hpp>

namespace {

constexpr int LAST_STEP = SentrySetupDialog::PAGE_MAX - 1;

} // unnamed namespace

void SentrySetupDialog::_show_page(int p_page) {
	ERR_FAIL_INDEX(p_page, PAGE_MAX);
	_current = p_page;
	for (int i = 0; i < PAGE_MAX; i++) {
		_pages[i]->set_visible(i == p_page);
	}
	_pages[p_page]->open();
	_heading->set_text(_pages[p_page]->get_title());

	_update_page_list();
	_update_finish_page();
	_update_buttons();
}

void SentrySetupDialog::_update_finish_page() {
	PackedStringArray unfinished;
	for (const SentrySetupPage *page : _pages) {
		if (page->is_required() && !page->is_finished()) {
			unfinished.push_back(page->get_title());
		}
	}
	_finish_page->set_unfinished_steps(unfinished);
}

void SentrySetupDialog::_update_page_list() {
	if (!_page_list->is_inside_tree()) {
		return;
	}
	const Ref<Texture2D> finished_icon = get_theme_icon("StatusSuccess", "EditorIcons");
	const Ref<Texture2D> current_icon = get_theme_icon("GuiRadioChecked", "EditorIcons");
	const Ref<Texture2D> pending_icon = get_theme_icon("GuiRadioUnchecked", "EditorIcons");
	for (int i = 0; i < PAGE_MAX; i++) {
		Ref<Texture2D> icon = pending_icon;
		if (_pages[i]->is_finished()) {
			icon = finished_icon;
		} else if (i == _current) {
			icon = current_icon;
		}
		_page_list->set_item_icon(i, icon);
	}
	_page_list->select(_current);
}

void SentrySetupDialog::_update_buttons() {
	_back_button->set_disabled(_current == PAGE_WELCOME);
	set_ok_button_text(_current == LAST_STEP ? "Finish" : "Next");
}

void SentrySetupDialog::_on_page_status_changed() {
	_update_page_list();
	_update_finish_page();
}

void SentrySetupDialog::_on_next_pressed() {
	if (_current == LAST_STEP) {
		hide();
	} else {
		_show_page(_current + 1);
	}
}

void SentrySetupDialog::_on_back_pressed() {
	if (_current > PAGE_WELCOME) {
		_show_page(_current - 1);
	}
}

void SentrySetupDialog::_on_page_selected(int p_index) {
	_show_page(p_index);
}

void SentrySetupDialog::set_installer(SentryComponentInstaller *p_installer) {
	_components_page->set_installer(p_installer);
}

void SentrySetupDialog::open() {
	const float scale = EditorInterface::get_singleton()->get_editor_scale();
	popup_centered_clamped(Vector2i(960, 680) * scale, 0.8);
	_show_page(_current);
}

void SentrySetupDialog::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_READY: {
			connect("confirmed", callable_mp(this, &SentrySetupDialog::_on_next_pressed));
			_back_button->connect("pressed", callable_mp(this, &SentrySetupDialog::_on_back_pressed));
			_page_list->connect("item_selected", callable_mp(this, &SentrySetupDialog::_on_page_selected));
			for (SentrySetupPage *page : _pages) {
				page->connect("status_changed", callable_mp(this, &SentrySetupDialog::_on_page_status_changed));
			}
		} break;
		case NOTIFICATION_THEME_CHANGED: {
			_heading->add_theme_font_override("font", get_theme_font("bold", "EditorFonts"));
			_heading->add_theme_font_size_override("font_size", get_theme_font_size("doc_title_size", "EditorFonts"));
			// The logo is white, so this gives it the text color of the theme.
			_logo->set_self_modulate(get_theme_color("font_color", "Editor"));
			_update_page_list();
		} break;
	}
}

SentrySetupDialog::SentrySetupDialog() {
	set_title("Sentry Setup");
	set_hide_on_ok(false);

	const float scale = EditorInterface::get_singleton()->get_editor_scale();

	MarginContainer *margin = memnew(MarginContainer);
	margin->add_theme_constant_override("margin_bottom", 12 * scale);
	add_child(margin);

	HBoxContainer *layout = memnew(HBoxContainer);
	layout->add_theme_constant_override("separation", 12 * scale);
	margin->add_child(layout);

	VBoxContainer *sidebar = memnew(VBoxContainer);
	layout->add_child(sidebar);

	MarginContainer *logo_margin = memnew(MarginContainer);
	logo_margin->add_theme_constant_override("margin_top", 7 * scale);
	logo_margin->add_theme_constant_override("margin_bottom", 16 * scale);
	sidebar->add_child(logo_margin);

	_logo = memnew(TextureRect);
	// Relative to the size set in the logo's SVG.
	constexpr float logo_scale = 0.117f;
	_logo->set_texture(DPITexture::create_from_string(editor::res::SENTRY_LOGO_WORDMARK_SVG, logo_scale * scale));
	_logo->set_stretch_mode(TextureRect::STRETCH_KEEP_CENTERED);
	logo_margin->add_child(_logo);

	_page_list = memnew(ItemList);
	_page_list->set_custom_minimum_size(Vector2(200, 0) * scale);
	_page_list->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	sidebar->add_child(_page_list);

	VBoxContainer *content = memnew(VBoxContainer);
	content->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	layout->add_child(content);

	_heading = memnew(Label);
	content->add_child(_heading);

	ScrollContainer *scroll = memnew(ScrollContainer);
	scroll->set_horizontal_scroll_mode(ScrollContainer::SCROLL_MODE_DISABLED);
	scroll->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	content->add_child(scroll);

	_page_box = memnew(VBoxContainer);
	_page_box->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	_page_box->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	scroll->add_child(_page_box);

	_components_page = memnew(SentrySetupComponentsPage);
	_finish_page = memnew(SentrySetupFinishPage);
	_pages[PAGE_WELCOME] = memnew(SentrySetupWelcomePage);
	_pages[PAGE_CONNECT] = memnew(SentrySetupConnectPage);
	_pages[PAGE_FEATURES] = memnew(SentrySetupFeaturesPage);
	_pages[PAGE_COMPONENTS] = _components_page;
	_pages[PAGE_FINISH] = _finish_page;
	for (SentrySetupPage *page : _pages) {
		page->set_v_size_flags(Control::SIZE_EXPAND_FILL);
		_page_list->add_item(page->get_title());
		_page_box->add_child(page);
	}

	_back_button = add_button("Back");
	_update_buttons();
}

#endif // TOOLS_ENABLED
