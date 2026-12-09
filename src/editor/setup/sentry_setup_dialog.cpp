#include "sentry_setup_dialog.h"

#ifdef TOOLS_ENABLED

#include "editor/setup/sentry_setup_connect_page.h"
#include "editor/setup/sentry_setup_features_page.h"
#include "editor/setup/sentry_setup_next_steps_page.h"
#include "editor/setup/sentry_setup_welcome_page.h"

#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/margin_container.hpp>
#include <godot_cpp/classes/scroll_container.hpp>

namespace {

constexpr const char *PAGE_TITLES[SentrySetupDialog::PAGE_MAX] = {
	"Welcome",
	"Connect project",
	"Enable features",
	"Install components",
	"Next steps",
};

constexpr int FIRST_STEP = SentrySetupDialog::PAGE_CONNECT;
constexpr int LAST_STEP = SentrySetupDialog::PAGE_MAX - 1;

} // unnamed namespace

bool SentrySetupDialog::_is_page_finished(int p_page) const {
	const SentrySetupPage *page = _pages[p_page];
	return page->has_task() ? page->is_task_finished() : _opened[p_page];
}

void SentrySetupDialog::_show_page(int p_page) {
	ERR_FAIL_INDEX(p_page, PAGE_MAX);
	_current = p_page;
	for (int i = 0; i < PAGE_MAX; i++) {
		_pages[i]->set_visible(i == p_page);
	}
	_pages[p_page]->refresh();
	_heading->set_text(PAGE_TITLES[p_page]);

	_opened[p_page] = true;
	_update_page_list();
	_update_buttons();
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
		if (_is_page_finished(i)) {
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

void SentrySetupDialog::open(int p_page) {
	const float scale = EditorInterface::get_singleton()->get_editor_scale();
	popup_centered_clamped(Vector2i(960, 680) * scale, 0.8);
	_show_page(p_page);
}

void SentrySetupDialog::open_first_unfinished() {
	int first_unfinished = PAGE_WELCOME;
	bool any_finished = false;
	for (int i = FIRST_STEP; i <= LAST_STEP; i++) {
		if (_is_page_finished(i)) {
			any_finished = true;
		} else if (first_unfinished == PAGE_WELCOME) {
			first_unfinished = i;
		}
	}
	open(any_finished ? first_unfinished : PAGE_WELCOME);
}

void SentrySetupDialog::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_READY: {
			connect("confirmed", callable_mp(this, &SentrySetupDialog::_on_next_pressed));
			_back_button->connect("pressed", callable_mp(this, &SentrySetupDialog::_on_back_pressed));
			_page_list->connect("item_selected", callable_mp(this, &SentrySetupDialog::_on_page_selected));
			for (SentrySetupPage *page : _pages) {
				page->connect("status_changed", callable_mp(this, &SentrySetupDialog::_update_page_list));
			}
		} break;
		case NOTIFICATION_THEME_CHANGED: {
			_heading->add_theme_font_override("font", get_theme_font("bold", "EditorFonts"));
			_heading->add_theme_font_size_override("font_size", get_theme_font_size("doc_title_size", "EditorFonts"));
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

	_page_list = memnew(ItemList);
	_page_list->set_custom_minimum_size(Vector2(200, 0) * scale);
	for (const char *title : PAGE_TITLES) {
		_page_list->add_item(title);
	}
	layout->add_child(_page_list);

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
	_pages[PAGE_WELCOME] = memnew(SentrySetupWelcomePage);
	_pages[PAGE_CONNECT] = memnew(SentrySetupConnectPage);
	_pages[PAGE_FEATURES] = memnew(SentrySetupFeaturesPage);
	_pages[PAGE_COMPONENTS] = _components_page;
	_pages[PAGE_NEXT_STEPS] = memnew(SentrySetupNextStepsPage);
	for (SentrySetupPage *page : _pages) {
		page->set_v_size_flags(Control::SIZE_EXPAND_FILL);
		_page_box->add_child(page);
	}

	_back_button = add_button("Back");
	_update_buttons();
}

#endif // TOOLS_ENABLED
