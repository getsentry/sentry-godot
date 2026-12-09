#include "setup_status.h"

#ifdef TOOLS_ENABLED

#include "editor/sdk_components/component_state.h"
#include "sentry/engine_lifecycle/engine_lifecycle.h"

#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/classes/reg_ex.hpp>
#include <godot_cpp/classes/reg_ex_match.hpp>
#include <godot_cpp/variant/callable_method_pointer.hpp>

using namespace godot;
using namespace editor::sdk_components;

namespace editor::setup {

namespace {

Ref<RegEx> _dsn_pattern;

void _clear_dsn_pattern() {
	_dsn_pattern.unref();
}

constexpr const char *SHOW_ON_START_SETTING = "sentry/editor/show_setup_on_start";

// TODO: Define the project setting keys in SentryOptions and reuse them here, so this doesnt drift.
constexpr FeatureInfo FEATURE_INFO[FEATURE_MAX] = {
	{ "Godot log file", "Attach the current log to each event. Godot writes it to user://logs/godot.log by default.", "sentry/options/attach_log" },
	{ "Scene tree hierarchy", "Include the scene tree data with each event so you can see how nodes were organized.", "sentry/options/attach_scene_tree" },
	{ "Screenshot (experimental)", "Include a screenshot with events at or above the severity you choose. Capturing a screenshot can affect performance.", "sentry/experimental/attach_screenshot" },
	{ "Frame metrics", "Frame time and frames per second", "sentry/auto_metrics/frame_metrics/enabled" },
	{ "Rendering metrics", "Draw calls, rendered primitives, and video memory usage", "sentry/auto_metrics/rendering_metrics/enabled" },
	{ "Memory metrics", "Memory usage, object count, and node count", "sentry/auto_metrics/memory_metrics/enabled" },
	{ "Network metrics", "Peer count and, with ENet, ping and traffic rates", "sentry/auto_metrics/network_metrics/enabled" },
	{ "Crash reporter", "On Windows and Linux, let players review a crash report, add a comment, and send it to Sentry.", "sentry/crash_reporter/enabled", "crash-reporter" },
	{ "Send default PII", "Include the player's IP address with events. On dedicated servers, also include the host name. This setting is off by default.", "sentry/options/send_default_pii" },
};

} // unnamed namespace

const FeatureInfo &get_feature_info(Feature p_feature) {
	static constexpr FeatureInfo empty_feature = { "", "", "" };
	ERR_FAIL_INDEX_V(p_feature, FEATURE_MAX, empty_feature);
	return FEATURE_INFO[p_feature];
}

bool is_feature_enabled(Feature p_feature) {
	return ProjectSettings::get_singleton()->get_setting(get_feature_info(p_feature).project_setting, false);
}

bool should_show_setup_dialog() {
	ProjectSettings *settings = ProjectSettings::get_singleton();
	const bool show_on_start = settings->get_setting(SHOW_ON_START_SETTING, true);
	if (settings->has_setting(SHOW_ON_START_SETTING)) {
		// Restore the internal flag after loading.
		settings->set_as_internal(SHOW_ON_START_SETTING, true);
	}
	return show_on_start;
}

void set_show_setup_dialog(bool p_show) {
	ProjectSettings *settings = ProjectSettings::get_singleton();
	settings->set_setting(SHOW_ON_START_SETTING, p_show);
	settings->set_as_internal(SHOW_ON_START_SETTING, true);
	settings->save();
}

bool is_valid_dsn(const String &p_dsn) {
	if (_dsn_pattern.is_null()) {
		_dsn_pattern = RegEx::create_from_string(R"(\Ahttps?://[^@/\s?#]+@[^@/\s?#]+/(?:[^\s?#]*/)?[0-9]+\z)");
		sentry::engine_lifecycle::add_module_termination_callback(callable_mp_static(&_clear_dsn_pattern));
	}
	return _dsn_pattern->search(p_dsn).is_valid();
}

bool is_sentry_project_connected() {
	return is_valid_dsn(String(ProjectSettings::get_singleton()->get_setting(DSN_SETTING, String())).strip_edges());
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

bool are_components_ready() {
	const ComponentIndex index = ComponentIndex::load();
	for (const Component &component : index.get_components()) {
		const ComponentState state = get_state(component);
		const bool wanted = component.required ||
				state != ComponentState::NOT_INSTALLED ||
				find_enabled_feature_needing(component.id) != FEATURE_NONE;
		if (wanted && state != ComponentState::INSTALLED) {
			return false;
		}
	}
	return true;
}

bool is_setup_complete() {
	return is_sentry_project_connected() && are_components_ready();
}

} // namespace editor::setup

#endif // TOOLS_ENABLED
