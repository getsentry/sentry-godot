#pragma once

#ifdef TOOLS_ENABLED

#include "editor/setup/sentry_setup_page.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/panel_container.hpp>
#include <godot_cpp/classes/syntax_highlighter.hpp>
#include <godot_cpp/classes/tab_container.hpp>
#include <godot_cpp/classes/text_edit.hpp>
#include <godot_cpp/classes/texture_rect.hpp>

using namespace godot;

// Helps users finish setup by sending a test error and finding it in Sentry.
class SentrySetupFinishPage : public SentrySetupPage {
	GDCLASS(SentrySetupFinishPage, SentrySetupPage);

private:
	PanelContainer *_alert = nullptr;
	TextureRect *_alert_icon = nullptr;
	Label *_alert_text = nullptr;
	TabContainer *_code_samples = nullptr;
	TextEdit *_csharp_sample = nullptr;
	Button *_copy_button = nullptr;
	Label *_close_hint = nullptr;

	TextEdit *_add_sample(const String &p_scripting_language, const String &p_code, const Ref<SyntaxHighlighter> &p_highlighter = Ref<SyntaxHighlighter>());
	void _on_copy_pressed();

protected:
	static void _bind_methods() {}
	void _notification(int p_what);

public:
	virtual String get_title() const override { return "Finish setup"; }

	// Shows a warning that names the steps, or hides it when there are none.
	void set_unfinished_steps(const PackedStringArray &p_titles);

	SentrySetupFinishPage();
};

#endif // TOOLS_ENABLED
