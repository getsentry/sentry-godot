#include "sentry_setup_finish_page.h"

#ifdef TOOLS_ENABLED

#include "sentry/dotnet/csharp_interop.h"

#include <godot_cpp/classes/code_highlighter.hpp>
#include <godot_cpp/classes/display_server.hpp>
#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/classes/editor_settings.hpp>
#include <godot_cpp/classes/gd_script_syntax_highlighter.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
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

Ref<CodeHighlighter> _make_csharp_sample_highlighter(const Ref<EditorSettings> &p_settings) {
	Ref<CodeHighlighter> highlighter;
	highlighter.instantiate();
	const Color keyword_color = p_settings->get_setting("text_editor/theme/highlighting/keyword_color");
	for (const char *keyword : { "using", "public", "partial", "class", "override", "void", "new" }) {
		highlighter->add_keyword_color(keyword, keyword_color);
	}
	highlighter->add_keyword_color("throw", p_settings->get_setting("text_editor/theme/highlighting/control_flow_keyword_color"));
	const Color type_color = p_settings->get_setting("text_editor/theme/highlighting/engine_type_color");
	for (const char *type : { "Node", "SentryTest", "SentrySdk", "Exception" }) {
		highlighter->add_keyword_color(type, type_color);
	}
	highlighter->set_function_color(p_settings->get_setting("text_editor/theme/highlighting/function_color"));
	highlighter->set_symbol_color(p_settings->get_setting("text_editor/theme/highlighting/symbol_color"));
	highlighter->add_color_region("\"", "\"", p_settings->get_setting("text_editor/theme/highlighting/string_color"));
	return highlighter;
}

} // unnamed namespace

TextEdit *SentrySetupFinishPage::_add_sample(const String &p_scripting_language, const String &p_code, const Ref<SyntaxHighlighter> &p_highlighter) {
	TextEdit *sample = memnew(TextEdit);
	sample->set_text(p_code);
	sample->set_editable(false);
	sample->set_syntax_highlighter(p_highlighter);
	sample->set_fit_content_height_enabled(true);
	sample->set_line_wrapping_mode(TextEdit::LINE_WRAPPING_BOUNDARY);
	sample->set_indent_wrapped_lines(true);
	_code_samples->add_child(sample);
	_code_samples->set_tab_title(_code_samples->get_tab_count() - 1, p_scripting_language);
	return sample;
}

void SentrySetupFinishPage::_on_copy_pressed() {
	const TextEdit *sample = Object::cast_to<TextEdit>(_code_samples->get_current_tab_control());
	ERR_FAIL_NULL(sample);
	DisplayServer::get_singleton()->clipboard_set(sample->get_text());
}

void SentrySetupFinishPage::set_unfinished_steps(const PackedStringArray &p_titles) {
	_alert->set_visible(!p_titles.is_empty());
	_alert_text->set_text(vformat("Setup is not complete, so Sentry may not work as expected. Steps required: %s.", String(", ").join(p_titles)));
}

void SentrySetupFinishPage::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_READY: {
			_copy_button->connect("pressed", callable_mp(this, &SentrySetupFinishPage::_on_copy_pressed));
		} break;
		case NOTIFICATION_THEME_CHANGED: {
			const float scale = EditorInterface::get_singleton()->get_editor_scale();
			const Color warning_color = get_theme_color("warning_color", "Editor");

			Ref<StyleBoxFlat> alert_style;
			alert_style.instantiate();
			alert_style->set_bg_color(Color(warning_color, 0.12));
			alert_style->set_border_color(Color(warning_color, 0.6));
			alert_style->set_border_width_all(Math::round(scale));
			alert_style->set_corner_radius_all(4 * scale);
			alert_style->set_content_margin_all(10 * scale);

			_alert->add_theme_stylebox_override("panel", alert_style);
			_alert_icon->set_texture(get_theme_icon("StatusWarning", "EditorIcons"));
			_close_hint->add_theme_color_override("font_color", get_theme_color("font_disabled_color", "Editor"));

			const Ref<Font> code_font = get_theme_font("source", "EditorFonts");
			const int code_font_size = get_theme_font_size("source_size", "EditorFonts");
			const Ref<EditorSettings> settings = EditorInterface::get_singleton()->get_editor_settings();
			const Color code_background = settings->get_setting("text_editor/theme/highlighting/background_color");

			if (_csharp_sample) {
				_csharp_sample->set_syntax_highlighter(_make_csharp_sample_highlighter(settings));
			}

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
		} break;
	}
}

SentrySetupFinishPage::SentrySetupFinishPage() {
	_alert = memnew(PanelContainer);
	_alert->hide();
	_add_aligned(_alert);

	HBoxContainer *alert_row = memnew(HBoxContainer);
	alert_row->add_theme_constant_override("separation", 8 * EditorInterface::get_singleton()->get_editor_scale());
	_alert->add_child(alert_row);

	_alert_icon = memnew(TextureRect);
	_alert_icon->set_stretch_mode(TextureRect::STRETCH_KEEP_CENTERED);
	alert_row->add_child(_alert_icon);

	_alert_text = memnew(Label);
	_alert_text->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
	_alert_text->set_h_size_flags(SIZE_EXPAND_FILL);
	alert_row->add_child(_alert_text);

	_add_section_title("Verify your setup");
	_add_text("Copy the test script below.");

	_code_samples = memnew(TabContainer);
	_add_aligned(_code_samples);

	Ref<GDScriptSyntaxHighlighter> gdscript_highlighter;
	gdscript_highlighter.instantiate();
	_add_sample("GDScript", GDSCRIPT_SAMPLE, gdscript_highlighter);
	if (sentry::dotnet::godot_supports_dotnet()) {
		_csharp_sample = _add_sample("C#", CSHARP_SAMPLE);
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

	_add_section_title("Next steps");
	_add_text("For more SDK options, open Project Settings and scroll down to the Sentry section.");
	_add_rich_text("To learn more, check out the [url=https://docs.sentry.io/platforms/godot/]official documentation[/url].");
}

#endif // TOOLS_ENABLED
