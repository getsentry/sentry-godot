#include "sentry_setup_features_page.h"

#ifdef TOOLS_ENABLED

#include "editor/sdk_components/component_index.h"
#include "sentry/level.h"

#include <godot_cpp/classes/check_box.hpp>
#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/classes/grid_container.hpp>
#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/classes/style_box.hpp>
#include <godot_cpp/classes/texture2d.hpp>

using namespace editor::sdk_components;
using namespace editor::setup;

namespace {

constexpr const char *SCREENSHOT_LEVEL_SETTING = "sentry/experimental/screenshot_level";

} // unnamed namespace

SentrySetupFeaturesPage::Section SentrySetupFeaturesPage::_add_section(const String &p_title, const String &p_description) {
	Control *spacer = memnew(Control);
	spacer->set_custom_minimum_size(Vector2(0, 8) * EditorInterface::get_singleton()->get_editor_scale());
	add_child(spacer);

	Section section;
	section.row = memnew(HBoxContainer);
	add_child(section.row);

	section.content = memnew(VBoxContainer);
	section.content->set_h_size_flags(SIZE_EXPAND_FILL);
	section.content->add_theme_constant_override("separation", 0);
	section.row->add_child(section.content);

	Label *title = memnew(Label);
	title->set_text(p_title);
	section.content->add_child(title);
	_section_titles.push_back(title);

	Label *description = memnew(Label);
	description->set_text(p_description);
	description->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
	section.content->add_child(description);

	return section;
}

void SentrySetupFeaturesPage::_add_feature_section(Feature p_feature) {
	const FeatureInfo &info = get_feature_info(p_feature);
	const Section section = _add_section(info.title, info.description);

	if (info.needed_component_id) {
		_notes[p_feature] = memnew(Label);
		section.content->add_child(_notes[p_feature]);
	}

	_switches[p_feature] = memnew(CheckButton);
	_switches[p_feature]->set_v_size_flags(SIZE_SHRINK_CENTER);
	section.row->add_child(_switches[p_feature]);
}

void SentrySetupFeaturesPage::_add_group_section(const String &p_title, const String &p_description,
		Feature p_first, Feature p_last, DescriptionPlacement p_placement) {
	const Section section = _add_section(p_title, p_description);

	// Inline descriptions line up in a column.
	Container *container = section.content;
	if (p_placement == DESCRIPTION_INLINE) {
		GridContainer *grid = memnew(GridContainer);
		grid->set_columns(2);
		section.content->add_child(grid);
		container = grid;
	}

	for (int i = p_first; i <= p_last; i++) {
		const FeatureInfo &info = get_feature_info(Feature(i));

		HBoxContainer *header = memnew(HBoxContainer);
		container->add_child(header);

		_switches[i] = memnew(CheckBox);
		_switches[i]->set_text(info.title);
		header->add_child(_switches[i]);

		if (i == FEATURE_ATTACH_SCREENSHOT) {
			_screenshot_level = memnew(OptionButton);
			_screenshot_level->set_tooltip_text("Choose the lowest event severity that gets a screenshot.");
			_screenshot_level->add_item("Debug", sentry::LEVEL_DEBUG);
			_screenshot_level->add_item("Info", sentry::LEVEL_INFO);
			_screenshot_level->add_item("Warning", sentry::LEVEL_WARNING);
			_screenshot_level->add_item("Error (recommended)", sentry::LEVEL_ERROR);
			_screenshot_level->add_item("Fatal", sentry::LEVEL_FATAL);
			header->add_child(_screenshot_level);
		}

		_notes[i] = memnew(Label);
		_notes[i]->set_text(info.description);
		_notes[i]->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
		_notes[i]->set_h_size_flags(SIZE_EXPAND_FILL);
		if (p_placement == DESCRIPTION_BELOW) {
			_notes[i]->add_theme_stylebox_override("normal", _description_indent);
		}
		container->add_child(_notes[i]);
	}
}

void SentrySetupFeaturesPage::_on_switch_toggled(bool p_pressed, int p_feature) {
	ProjectSettings::get_singleton()->set_setting(get_feature_info(Feature(p_feature)).project_setting, p_pressed);
	ProjectSettings::get_singleton()->save();
	if (p_feature == FEATURE_ATTACH_SCREENSHOT) {
		_screenshot_level->set_disabled(!p_pressed);
	}
	_emit_status_changed();
}

void SentrySetupFeaturesPage::_on_screenshot_level_selected(int p_index) {
	ProjectSettings::get_singleton()->set_setting(SCREENSHOT_LEVEL_SETTING, _screenshot_level->get_item_id(p_index));
	ProjectSettings::get_singleton()->save();
}

void SentrySetupFeaturesPage::refresh() {
	const ComponentIndex index = ComponentIndex::load();
	for (int i = 0; i < FEATURE_MAX; i++) {
		_switches[i]->set_pressed_no_signal(is_feature_enabled(Feature(i)));
		if (get_feature_info(Feature(i)).needed_component_id) {
			const String component_id = get_feature_info(Feature(i)).needed_component_id;
			const Component *component = index.find_by_id(component_id);
			_notes[i]->set_text(vformat("Requires the %s component.",
					component ? component->title : component_id));
		}
	}
	const int level = ProjectSettings::get_singleton()->get_setting(SCREENSHOT_LEVEL_SETTING, sentry::LEVEL_FATAL);
	_screenshot_level->select(_screenshot_level->get_item_index(level));
	_screenshot_level->set_disabled(!is_feature_enabled(FEATURE_ATTACH_SCREENSHOT));
}

void SentrySetupFeaturesPage::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_READY: {
			for (int i = 0; i < FEATURE_MAX; i++) {
				_switches[i]->connect("toggled", callable_mp(this, &SentrySetupFeaturesPage::_on_switch_toggled).bind(i));
			}
			_screenshot_level->connect("item_selected", callable_mp(this, &SentrySetupFeaturesPage::_on_screenshot_level_selected));
		} break;
		case NOTIFICATION_THEME_CHANGED: {
			const Ref<Font> bold = get_theme_font("bold", "EditorFonts");
			const Color note_color = get_theme_color("font_disabled_color", "Editor");
			for (Label *title : _section_titles) {
				title->add_theme_font_override("font", bold);
			}
			for (Label *note : _notes) {
				if (note) {
					note->add_theme_color_override("font_color", note_color);
				}
			}
			const Ref<StyleBox> label_style = get_theme_stylebox("normal", "Label");
			_description_indent->set_content_margin(SIDE_LEFT, get_theme_stylebox("normal", "CheckBox")->get_margin(SIDE_LEFT) + get_theme_icon("unchecked", "CheckBox")->get_width() + get_theme_constant("h_separation", "CheckBox"));
			_description_indent->set_content_margin(SIDE_TOP, label_style->get_margin(SIDE_TOP));
			_description_indent->set_content_margin(SIDE_RIGHT, label_style->get_margin(SIDE_RIGHT));
			_description_indent->set_content_margin(SIDE_BOTTOM, label_style->get_margin(SIDE_BOTTOM));
		} break;
	}
}

SentrySetupFeaturesPage::SentrySetupFeaturesPage() {
	_description_indent.instantiate();

	_add_text("Choose the features you want. Changes are saved in Project Settings.");

	_add_group_section("Attachments", "Choose what to include with events sent to Sentry.",
			FEATURE_ATTACH_LOG, FEATURE_ATTACH_SCREENSHOT, DESCRIPTION_BELOW);
	_add_group_section("Application metrics", "Choose which metrics your game sends to Sentry at regular intervals.",
			FEATURE_FRAME_METRICS, FEATURE_NETWORK_METRICS, DESCRIPTION_INLINE);
	_add_link("Learn more about Metrics", "https://docs.sentry.io/product/metrics/");
	_add_feature_section(FEATURE_CRASH_REPORTER);
	_add_feature_section(FEATURE_SEND_DEFAULT_PII);
}

#endif // TOOLS_ENABLED
