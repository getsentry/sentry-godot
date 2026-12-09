// Tells how far the project has come through the setup dialog.

#pragma once

#ifdef TOOLS_ENABLED

#include <godot_cpp/variant/string.hpp>

namespace editor::setup {

// TODO: SentryOptions could expose the project setting key for each option
//       so the editor plugin code could reuse it.
constexpr const char *DSN_SETTING = "sentry/options/dsn";

// SDK features shown in the setup dialog. Keep each group's enum values consecutive
// because the dialog lists every feature between the group's first and last values.
enum Feature {
	FEATURE_NONE = -1,
	FEATURE_ATTACH_LOG,
	FEATURE_ATTACH_SCENE_TREE,
	FEATURE_ATTACH_SCREENSHOT,
	FEATURE_LOG_ERROR,
	FEATURE_LOG_WARNING,
	FEATURE_LOG_SCRIPT,
	FEATURE_LOG_SHADER,
	FEATURE_LOG_MESSAGE,
	FEATURE_FRAME_METRICS,
	FEATURE_RENDERING_METRICS,
	FEATURE_MEMORY_METRICS,
	FEATURE_NETWORK_METRICS,
	FEATURE_CRASH_REPORTER,
	FEATURE_SEND_DEFAULT_PII,
	FEATURE_MAX,
};

struct FeatureInfo {
	const char *title;
	const char *description;
	const char *project_setting;
	const char *needed_component_id = nullptr;
	int setting_flag = 0;
};

const FeatureInfo &get_feature_info(Feature p_feature);

bool is_feature_enabled(Feature p_feature);
void set_feature_enabled(Feature p_feature, bool p_enabled);

bool should_show_setup_dialog();
void set_show_setup_dialog(bool p_show);

// Checks the DSN format only.
bool is_valid_dsn(const godot::String &p_dsn);

// Whether the project settings hold a valid DSN.
bool is_sentry_project_connected();

// Returns an enabled feature that needs the component, or FEATURE_NONE.
Feature find_enabled_feature_needing(const godot::String &p_component_id);

// Returns true if all installed components are up to date and all components required by
// the SDK or an enabled feature are installed.
bool are_components_ready();

// Whether the steps that ask for something are done.
bool is_setup_complete();

} // namespace editor::setup

#endif // TOOLS_ENABLED
