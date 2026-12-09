#include "sentry_setup_page.h"

#ifdef TOOLS_ENABLED

#include <godot_cpp/classes/margin_container.hpp>
#include <godot_cpp/classes/style_box.hpp>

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

void SentrySetupPage::_notification(int p_what) {
	if (p_what == NOTIFICATION_THEME_CHANGED) {
		const Ref<Font> bold = get_theme_font("bold", "EditorFonts");
		for (Label *title : _section_titles) {
			title->add_theme_font_override("font", bold);
		}

		// Align padding in margin containers to theme-defined Label's padding.
		const int label_margin = get_theme_stylebox("normal", "Label")->get_margin(SIDE_LEFT);
		for (int i = 0; i < get_child_count(); i++) {
			if (MarginContainer *margin = Object::cast_to<MarginContainer>(get_child(i))) {
				margin->add_theme_constant_override("margin_left", label_margin);
			}
		}
	}
}

#endif // TOOLS_ENABLED
