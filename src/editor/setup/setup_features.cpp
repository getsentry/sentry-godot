#include "setup_features.h"

#ifdef TOOLS_ENABLED

#include "sentry/godot_error_types.h"

#include <godot_cpp/classes/project_settings.hpp>

using namespace godot;

namespace {

// TODO: Define the project setting keys in SentryOptions and reuse them here, so this doesnt drift.
constexpr editor::setup::FeatureInfo FEATURE_INFO[editor::setup::FEATURE_MAX] = {
	{ "Godot log file", "Attach the current log to each event. Godot writes it to user://logs/godot.log by default.", "sentry/options/attach_log" },
	{ "Scene tree hierarchy", "Include the scene tree data with each event so you can see how nodes were organized.", "sentry/options/attach_scene_tree" },
	{ "Screenshot (experimental)", "Include a screenshot with events at or above the severity you choose. Capturing a screenshot can affect performance.", "sentry/experimental/attach_screenshot" },
	{ "Errors", "Engine errors and push_error() calls", "sentry/godot_logger/logs", nullptr, sentry::MASK_ERROR },
	{ "Warnings", "Engine warnings and push_warning() calls", "sentry/godot_logger/logs", nullptr, sentry::MASK_WARNING },
	{ "Script errors", "Script runtime errors", "sentry/godot_logger/logs", nullptr, sentry::MASK_SCRIPT },
	{ "Shader errors", "Shader compilation errors", "sentry/godot_logger/logs", nullptr, sentry::MASK_SHADER },
	{ "Messages", "Console output from print() and printerr()", "sentry/godot_logger/logs", nullptr, sentry::MASK_MESSAGE },
	{ "Frame metrics", "Frame time and frames per second", "sentry/auto_metrics/frame_metrics/enabled" },
	{ "Rendering metrics", "Draw calls, rendered primitives, and video memory usage", "sentry/auto_metrics/rendering_metrics/enabled" },
	{ "Memory metrics", "Memory usage, object count, and node count", "sentry/auto_metrics/memory_metrics/enabled" },
	{ "Network metrics", "Peer count and, with ENet, ping and traffic rates", "sentry/auto_metrics/network_metrics/enabled" },
	{ "Crash reporter", "On Windows and Linux, let players review a crash report, add a comment, and send it to Sentry.", "sentry/crash_reporter/enabled", "crash-reporter" },
	{ "Send default PII", "Include the player's IP address with events. On dedicated servers, also include the host name. This setting is off by default.", "sentry/options/send_default_pii" },
};

} // unnamed namespace

namespace editor::setup {

const FeatureInfo &get_feature_info(Feature p_feature) {
	static constexpr FeatureInfo empty_feature = { "", "", "" };
	ERR_FAIL_INDEX_V(p_feature, FEATURE_MAX, empty_feature);
	return FEATURE_INFO[p_feature];
}

bool is_feature_enabled(Feature p_feature) {
	const FeatureInfo &info = get_feature_info(p_feature);
	const Variant value = ProjectSettings::get_singleton()->get_setting(info.project_setting, false);
	return info.setting_flag ? (int64_t(value) & info.setting_flag) != 0 : bool(value);
}

void set_feature_enabled(Feature p_feature, bool p_enabled) {
	ERR_FAIL_INDEX(p_feature, FEATURE_MAX);
	const FeatureInfo &info = get_feature_info(p_feature);
	ProjectSettings *settings = ProjectSettings::get_singleton();
	if (info.setting_flag) {
		const int64_t mask = settings->get_setting(info.project_setting, 0);
		settings->set_setting(info.project_setting, p_enabled ? mask | info.setting_flag : mask & ~int64_t(info.setting_flag));
	} else {
		settings->set_setting(info.project_setting, p_enabled);
	}
	settings->save();
}

Feature find_enabled_feature_needing(const String &p_component_id) {
	for (int i = 0; i < FEATURE_MAX; i++) {
		const Feature feature = Feature(i);
		const char *component_id = get_feature_info(feature).needed_component_id;
		if (component_id && p_component_id == component_id && is_feature_enabled(feature)) {
			return feature;
		}
	}
	return FEATURE_NONE;
}

} // namespace editor::setup

#endif // TOOLS_ENABLED
