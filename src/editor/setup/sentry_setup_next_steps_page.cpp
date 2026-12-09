#include "sentry_setup_next_steps_page.h"

#ifdef TOOLS_ENABLED

#include "sentry/dotnet/csharp_interop.h"

#include <godot_cpp/classes/display_server.hpp>
#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/classes/editor_settings.hpp>
#include <godot_cpp/classes/gd_script_syntax_highlighter.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/style_box_empty.hpp>
#include <godot_cpp/classes/style_box_flat.hpp>
#include <godot_cpp/classes/text_edit.hpp>

namespace {

constexpr const char *GDSCRIPT_SAMPLE = R"(extends Node

func _ready() -> void:
    SentrySDK.add_breadcrumb(SentryBreadcrumb.create("World spotted"))
    push_error("Hello, World!"))";

constexpr const char *CSHARP_SAMPLE = R"(using Godot;

public partial class SentryTest : Node
{
    public override void _Ready()
    {
        SentrySdk.AddBreadcrumb("World spotted");
        throw new System.Exception("Hello, World!");
    }
})";

} // unnamed namespace

void SentrySetupNextStepsPage::_add_sample(const String &p_scripting_language, const String &p_code, const Ref<SyntaxHighlighter> &p_highlighter) {
	TextEdit *sample = memnew(TextEdit);
	sample->set_text(p_code);
	sample->set_editable(false);
	sample->set_syntax_highlighter(p_highlighter);
	sample->set_fit_content_height_enabled(true);
	sample->set_line_wrapping_mode(TextEdit::LINE_WRAPPING_BOUNDARY);
	sample->set_indent_wrapped_lines(true);
	_code_samples->add_child(sample);
	_code_samples->set_tab_title(_code_samples->get_tab_count() - 1, p_scripting_language);
}

void SentrySetupNextStepsPage::_on_copy_pressed() {
	const TextEdit *sample = Object::cast_to<TextEdit>(_code_samples->get_current_tab_control());
	ERR_FAIL_NULL(sample);
	DisplayServer::get_singleton()->clipboard_set(sample->get_text());
}

void SentrySetupNextStepsPage::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_READY: {
			_copy_button->connect("pressed", callable_mp(this, &SentrySetupNextStepsPage::_on_copy_pressed));
			_learn_more->connect("meta_clicked", callable_mp(OS::get_singleton(), &OS::shell_open));
		} break;
		case NOTIFICATION_THEME_CHANGED: {
			_close_hint->add_theme_color_override("font_color", get_theme_color("font_disabled_color", "Editor"));
			const Ref<Font> code_font = get_theme_font("source", "EditorFonts");
			const int code_font_size = get_theme_font_size("source_size", "EditorFonts");
			const Color code_background = EditorInterface::get_singleton()->get_editor_settings()->get_setting("text_editor/theme/highlighting/background_color");
			for (int i = 0; i < _code_samples->get_tab_count(); i++) {
				Control *sample = _code_samples->get_tab_control(i);
				sample->add_theme_font_override("font", code_font);
				sample->add_theme_font_size_override("font_size", code_font_size);
				sample->add_theme_color_override("background_color", code_background);
			}

			// Match the selected tab to the code panel and mark it with an accent line.
			// Keep the other tabs and the tab bar transparent.
			Ref<StyleBoxFlat> code_panel;
			code_panel.instantiate();
			code_panel->set_bg_color(code_background);
			_code_samples->add_theme_stylebox_override("panel", code_panel);

			const Ref<StyleBox> theme_tab = get_theme_stylebox("tab_selected", "TabContainer");
			Ref<StyleBoxFlat> selected_tab;
			selected_tab.instantiate();
			selected_tab->set_bg_color(code_background);
			selected_tab->set_border_width(SIDE_TOP, 2 * EditorInterface::get_singleton()->get_editor_scale());
			selected_tab->set_border_color(get_theme_color("accent_color", "Editor"));
			Ref<StyleBoxEmpty> plain_tab;
			plain_tab.instantiate();
			for (Side side : { SIDE_LEFT, SIDE_TOP, SIDE_RIGHT, SIDE_BOTTOM }) {
				selected_tab->set_content_margin(side, theme_tab->get_margin(side));
				plain_tab->set_content_margin(side, theme_tab->get_margin(side));
			}
			_code_samples->add_theme_stylebox_override("tab_selected", selected_tab);
			_code_samples->add_theme_stylebox_override("tab_unselected", plain_tab);
			_code_samples->add_theme_stylebox_override("tab_hovered", plain_tab);

			Ref<StyleBoxEmpty> no_background;
			no_background.instantiate();
			_code_samples->add_theme_stylebox_override("tabbar_background", no_background);
			_learn_more->add_theme_stylebox_override("normal", no_background);
		} break;
	}
}

SentrySetupNextStepsPage::SentrySetupNextStepsPage() {
	_add_section_title("Verify your setup");
	_add_text("Copy the test script below.");

	_code_samples = memnew(TabContainer);
	_add_aligned(_code_samples);

	Ref<GDScriptSyntaxHighlighter> gdscript_highlighter;
	gdscript_highlighter.instantiate();
	_add_sample("GDScript", GDSCRIPT_SAMPLE, gdscript_highlighter);
	if (sentry::dotnet::godot_supports_dotnet()) {
		_add_sample("C#", CSHARP_SAMPLE);
	}

	HBoxContainer *copy_row = memnew(HBoxContainer);
	_add_aligned(copy_row);

	_copy_button = memnew(Button);
	_copy_button->set_text("Copy code");
	_copy_button->set_v_size_flags(SIZE_SHRINK_CENTER);
	copy_row->add_child(_copy_button);

	_close_hint = memnew(Label);
	_close_hint->set_text("You can close this dialog and reopen it later from Project > Tools > Sentry > Setup");
	_close_hint->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
	_close_hint->set_h_size_flags(SIZE_EXPAND_FILL);
	copy_row->add_child(_close_hint);

	_add_text("Attach the script to a Node in a test scene and run the scene. "
			  "In Sentry, open Issues, select your project, and look for \"Hello, World!\".");
	_add_link("Open Issues on sentry.io", "https://sentry.io/issues/");

	Control *spacer = memnew(Control);
	spacer->set_custom_minimum_size(Vector2(0, 8) * EditorInterface::get_singleton()->get_editor_scale());
	add_child(spacer);

	_add_section_title("Learn more");
	_add_text("For more SDK options, open Project Settings and scroll down to the Sentry section.");
	_learn_more = memnew(RichTextLabel);
	_learn_more->set_fit_content(true);
	_learn_more->set_scroll_active(false);
	_learn_more->set_use_bbcode(true);
	_learn_more->set_text("To learn more, check out the [url=https://docs.sentry.io/platforms/godot/]official documentation[/url].");
	_add_aligned(_learn_more);
}

#endif // TOOLS_ENABLED
