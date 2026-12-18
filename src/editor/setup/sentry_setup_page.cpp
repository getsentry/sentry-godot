#include "sentry_setup_page.h"

#ifdef TOOLS_ENABLED

#include "editor/editor_utils.h"

#include <godot_cpp/classes/margin_container.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/style_box_empty.hpp>
#include <godot_cpp/classes/window.hpp>

void SentrySetupPage::_show_settings_save_error(const String &p_message) {
	Window *wizard = get_window();
	if (wizard->is_visible()) {
		editor::show_alert(wizard, "Sentry Setup", p_message);
	}
}

void SentrySetupPage::_add_section_title(const String &p_title, Container *p_parent) {
	Label *title = memnew(Label);
	title->set_text(p_title);
	(p_parent ? p_parent : this)->add_child(title);
	_section_titles.push_back(title);
}

Label *SentrySetupPage::_add_text(const String &p_text) {
	Label *label = memnew(Label);
	label->set_text(p_text);
	label->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
	add_child(label);
	return label;
}

RichTextLabel *SentrySetupPage::_add_rich_text(const String &p_bbcode) {
	RichTextLabel *rich_text = memnew(RichTextLabel);
	rich_text->set_fit_content(true);
	rich_text->set_scroll_active(false);
	rich_text->set_use_bbcode(true);
	rich_text->set_text(p_bbcode);
	_add_aligned(rich_text);
	_rich_texts.push_back(rich_text);
	return rich_text;
}

LinkButton *SentrySetupPage::_add_link(const String &p_text, const String &p_uri) {
	LinkButton *link = memnew(LinkButton);
	link->set_text(p_text);
	link->set_uri(p_uri);
	link->set_tooltip_text(p_uri);
	link->set_h_size_flags(SIZE_SHRINK_BEGIN);
	_add_aligned(link);
	return link;
}

void SentrySetupPage::_add_aligned(Control *p_control) {
	MarginContainer *margin = memnew(MarginContainer);
	margin->add_child(p_control);
	add_child(margin);
}

void SentrySetupPage::open() {
	_opened = true;
	_refresh();
}

void SentrySetupPage::_bind_methods() {
	ADD_SIGNAL(MethodInfo("status_changed"));
}

void SentrySetupPage::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_READY: {
			for (RichTextLabel *rich_text : _rich_texts) {
				rich_text->connect("meta_clicked", callable_mp(OS::get_singleton(), &OS::shell_open));
			}
		} break;
		case NOTIFICATION_THEME_CHANGED: {
			const Ref<Font> bold = get_theme_font("bold", "EditorFonts");
			for (Label *title : _section_titles) {
				title->add_theme_font_override("font", bold);
			}

			Ref<StyleBoxEmpty> no_background;
			no_background.instantiate();
			for (RichTextLabel *rich_text : _rich_texts) {
				rich_text->add_theme_stylebox_override("normal", no_background);
			}

			// Align padding in margin containers to theme-defined Label's padding.
			const int label_margin = get_theme_stylebox("normal", "Label")->get_margin(SIDE_LEFT);
			for (int i = 0; i < get_child_count(); i++) {
				if (MarginContainer *margin = Object::cast_to<MarginContainer>(get_child(i))) {
					margin->add_theme_constant_override("margin_left", label_margin);
				}
			}
		} break;
	}
}

#endif // TOOLS_ENABLED
