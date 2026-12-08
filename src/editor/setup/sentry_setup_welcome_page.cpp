#include "sentry_setup_welcome_page.h"

#ifdef TOOLS_ENABLED

#include "editor/setup/setup_status.h"

#include <godot_cpp/classes/h_box_container.hpp>

void SentrySetupWelcomePage::_on_dont_show_toggled(bool p_pressed) {
	editor::setup::set_show_setup_dialog(!p_pressed);
}

void SentrySetupWelcomePage::refresh() {
	_dont_show_check->set_pressed_no_signal(!editor::setup::should_show_setup_dialog());
}

void SentrySetupWelcomePage::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_READY: {
			_dont_show_check->connect("toggled", callable_mp(this, &SentrySetupWelcomePage::_on_dont_show_toggled));
		} break;
		case NOTIFICATION_THEME_CHANGED: {
			_dont_show_hint->add_theme_color_override("font_color", get_theme_color("font_disabled_color", "Editor"));
		} break;
	}
}

SentrySetupWelcomePage::SentrySetupWelcomePage() {
	_add_text("Sentry helps you track down errors, crashes, and performance issues in your game.");

	_add_text("This wizard guides you through connecting your Godot project to Sentry, "
			  "choosing features, and installing the components you need. "
			  "You'll also learn how to send a test event to verify your setup.");

	_add_text("You can skip any step and come back to it later. To change your SDK options, "
			  "open Project Settings and scroll down to the Sentry section.");

	_add_link("Official documentation", "https://docs.sentry.io/platforms/godot/");

	Control *spacer = memnew(Control);
	spacer->set_v_size_flags(SIZE_EXPAND_FILL);
	add_child(spacer);

	HBoxContainer *dont_show_row = memnew(HBoxContainer);
	add_child(dont_show_row);

	_dont_show_check = memnew(CheckBox);
	_dont_show_check->set_text("Don't show this wizard on startup");
	_dont_show_check->set_tooltip_text("This setting applies to everyone who opens this project in the editor.");
	dont_show_row->add_child(_dont_show_check);

	_dont_show_hint = memnew(Label);
	_dont_show_hint->set_text("Reopen it from Project > Tools > Sentry > Setup...");
	dont_show_row->add_child(_dont_show_hint);
}

#endif // TOOLS_ENABLED
