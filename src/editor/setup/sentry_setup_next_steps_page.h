#pragma once

#ifdef TOOLS_ENABLED

#include "editor/setup/sentry_setup_page.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/rich_text_label.hpp>
#include <godot_cpp/classes/syntax_highlighter.hpp>
#include <godot_cpp/classes/tab_container.hpp>

using namespace godot;

// Final page: Guides users through sending a test error from their game and finding it in Sentry.
class SentrySetupNextStepsPage : public SentrySetupPage {
	GDCLASS(SentrySetupNextStepsPage, SentrySetupPage);

private:
	TabContainer *_code_samples = nullptr;
	Button *_copy_button = nullptr;
	Label *_close_hint = nullptr;
	RichTextLabel *_learn_more = nullptr;

	void _add_sample(const String &p_scripting_language, const String &p_code, const Ref<SyntaxHighlighter> &p_highlighter = Ref<SyntaxHighlighter>());
	void _on_copy_pressed();

protected:
	static void _bind_methods() {}
	void _notification(int p_what);

public:
	SentrySetupNextStepsPage();
};

#endif // TOOLS_ENABLED
