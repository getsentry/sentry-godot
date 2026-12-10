#pragma once

#ifdef TOOLS_ENABLED

#include <godot_cpp/variant/string.hpp>

namespace editor::setup {

// A curated selection of SDK features shown in the setup dialog.
// Keep each group's enum values consecutive because the dialog lists every
// feature between the group's first and last values.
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
// Writes the feature's project setting and saves the project settings.
void set_feature_enabled(Feature p_feature, bool p_enabled);
// Returns an enabled feature that needs the component, or FEATURE_NONE.
Feature find_enabled_feature_needing(const godot::String &p_component_id);

} // namespace editor::setup

#endif // TOOLS_ENABLED
