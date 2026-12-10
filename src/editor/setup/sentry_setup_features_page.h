#pragma once

#ifdef TOOLS_ENABLED

#include "editor/setup/sentry_setup_page.h"
#include "editor/setup/setup_features.h"

#include <godot_cpp/classes/check_button.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/classes/style_box_empty.hpp>

using namespace godot;

// Configures SDK features and saves each change immediately to Project Settings.
class SentrySetupFeaturesPage : public SentrySetupPage {
	GDCLASS(SentrySetupFeaturesPage, SentrySetupPage);

private:
	enum DescriptionPlacement {
		DESCRIPTION_INLINE,
		DESCRIPTION_BELOW,
	};

	struct Section {
		HBoxContainer *row = nullptr;
		VBoxContainer *content = nullptr;
	};

	// Grouped features use a CheckBox, the rest a CheckButton.
	Button *_switches[editor::setup::FEATURE_MAX] = {};
	// Shown muted under or next to a feature, where it has one.
	Label *_notes[editor::setup::FEATURE_MAX] = {};
	// Shared by descriptions under check boxes, to line them up with the check box text.
	Ref<StyleBoxEmpty> _description_indent;
	OptionButton *_screenshot_level = nullptr;

	// Adds a section with its title and description in section.content.
	// Add controls to section.content to stack them below the description,
	// or to section.row to place them beside the column.
	Section _add_section(const String &p_title, const String &p_description);
	// Adds a section for one feature, with a switch beside its description.
	void _add_feature_section(editor::setup::Feature p_feature);
	// Adds features from p_first to p_last under one section, a check box each with its description.
	void _add_group_section(const String &p_title, const String &p_description,
			editor::setup::Feature p_first, editor::setup::Feature p_last, DescriptionPlacement p_placement);
	void _on_switch_toggled(bool p_pressed, int p_feature);
	void _on_screenshot_level_selected(int p_index);

protected:
	static void _bind_methods() {}
	void _notification(int p_what);

	virtual void _refresh() override;

public:
	virtual String get_title() const override { return "Enable features"; }

	SentrySetupFeaturesPage();
};

#endif // TOOLS_ENABLED
