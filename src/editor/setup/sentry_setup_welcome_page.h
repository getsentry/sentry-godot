#pragma once

#ifdef TOOLS_ENABLED

#include "editor/setup/sentry_setup_page.h"

#include <godot_cpp/classes/check_box.hpp>

using namespace godot;

class SentrySetupWelcomePage : public SentrySetupPage {
	GDCLASS(SentrySetupWelcomePage, SentrySetupPage);

private:
	CheckBox *_dont_show_check = nullptr;
	Label *_dont_show_hint = nullptr;

	void _on_dont_show_toggled(bool p_pressed);

protected:
	static void _bind_methods() {}
	void _notification(int p_what);

	virtual void _refresh() override;

public:
	virtual String get_title() const override { return "Welcome"; }

	SentrySetupWelcomePage();
};

#endif // TOOLS_ENABLED
