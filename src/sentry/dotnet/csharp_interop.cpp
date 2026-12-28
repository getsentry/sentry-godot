#include "sentry/dotnet/csharp_interop.h"

#include "gen/sdk_version.gen.h"
#include "sentry/dotnet/dotnet_scope_observer.h"
#include "sentry/dotnet/process_default_attachments.h"
#include "sentry/environment.h"
#include "sentry/logging/print.h"
#include "sentry/sentry_breadcrumb.h"
#include "sentry/sentry_event.h"
#include "sentry/sentry_sdk.h"
#include "sentry/sentry_user.h"

#ifdef SDK_COCOA
#include "sentry/cocoa/cocoa_debug_images.h"
#endif

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/engine_debugger.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/classes/reg_ex.hpp>
#include <godot_cpp/core/type_info.hpp>

#include <cstring>

#ifdef _WIN32
#define CSHARP_EXPORT __declspec(dllexport)
#else
#define CSHARP_EXPORT __attribute__((visibility("default")))
#endif

using namespace sentry;

extern "C" {

// Native-owned string handle for passing Godot Strings across the interop boundary.
// C# must call csharp_interop_string_free() after reading the data.
// Must match layout of GodotStringHandle in NativeBridge.cs.
struct GodotStringHandle {
	const char32_t *ptr;
	int64_t len;
	void *handle; // Opaque: heap-allocated String* that owns the refcount.
};

GodotStringHandle _make_handle(const String &p_str) {
	String *owned = memnew(String(p_str));
	return { owned->ptr(), owned->length(), (void *)owned };
}

CSHARP_EXPORT void csharp_interop_string_free(void *p_handle) {
	if (p_handle) {
		memdelete((String *)p_handle);
	}
}

// Generic array handle for returning native-allocated arrays across the interop boundary.
// C# casts "ptr" to the concrete element type and must free it via csharp_interop_free_array().
struct NativeArray {
	void *ptr;
	int32_t count;
};

CSHARP_EXPORT void csharp_interop_free_array(void *p_array) {
	if (p_array) {
		// Equivalent to memdelete_arr() for trivially-destructible types.
		// memdelete_arr() can't be used directly here because the call site only has a void*.
		Memory::free_static(p_array, true);
	}
}

// Must match layout of NativeTracePropagationTarget in NativeBridge.cs.
struct NativeTracePropagationTarget {
	GodotStringHandle pattern;
	uint8_t is_regex;
};

static NativeArray _make_trace_propagation_targets(const Array &p_targets) {
	NativeArray result = {};
	if (!p_targets.is_empty()) {
		NativeTracePropagationTarget *items = memnew_arr(NativeTracePropagationTarget, p_targets.size());
		for (const Variant &target : p_targets) {
			if (target.get_type() == Variant::STRING) {
				items[result.count++] = { _make_handle(target), false };
			} else {
				ERR_CONTINUE_MSG(target.get_type() != Variant::OBJECT, "Sentry: Ignoring an invalid trace propagation target.");
				Object *object = target;
				RegEx *regex = Object::cast_to<RegEx>(object);
				ERR_CONTINUE_MSG(regex == nullptr || !regex->is_valid(), "Sentry: Ignoring an invalid trace propagation target.");
				items[result.count++] = { _make_handle(regex->get_pattern()), true };
			}
		}
		result.ptr = items;
	}
	return result;
}

// Managed-owned string map for passing Dictionary<string, string> across P/Invoke.
// C# builds and pins this; native reads it synchronously during the call.
// Buffer layout: key1+val1+key2+val2... concatenated as UTF-16.
// Lengths array: key1_len, val1_len, key2_len, val2_len, ... (2*pair_count entries).
struct ManagedStringMap {
	const char16_t *buffer;
	const int32_t *lengths;
	int32_t pair_count;
};

// Managed-owned trace propagation targets for passing across P/Invoke.
// C# builds and pins this; native reads it synchronously during the call.
// Buffer layout: all patterns concatenated as UTF-16, with one length and regex flag per entry.
struct ManagedTracePropagationTargets {
	const char16_t *buffer;
	const int32_t *lengths;
	const uint8_t *is_regex;
	int32_t count;
};

} // extern "C"

// Copies a typed array into a native array of T elements.
template <typename T, typename E>
static NativeArray _make_native_array(const TypedArray<E> &p_array) {
	NativeArray result = {};
	if (!p_array.is_empty()) {
		T *items = memnew_arr(T, p_array.size());
		for (int i = 0; i < p_array.size(); i++) {
			items[i] = p_array[i];
		}
		result.ptr = items;
		result.count = p_array.size();
	}
	return result;
}

// Decode a ManagedStringMap into a Godot Dictionary (String -> String).
static Dictionary _managed_string_map_to_dictionary(const ManagedStringMap &map) {
	Dictionary dict;
	if (map.pair_count <= 0 || map.buffer == nullptr || map.lengths == nullptr) {
		return dict;
	}
	const char16_t *ptr = map.buffer;
	for (int32_t i = 0; i < map.pair_count; i++) {
		int32_t key_len = map.lengths[i * 2];
		int32_t val_len = map.lengths[i * 2 + 1];
		String key = String::utf16(ptr, key_len);
		ptr += key_len;
		String val = String::utf16(ptr, val_len);
		ptr += val_len;
		dict[key] = val;
	}
	return dict;
}

static Array _managed_trace_propagation_targets_to_array(const ManagedTracePropagationTargets &list) {
	Array result;
	if (list.count <= 0 || list.buffer == nullptr || list.lengths == nullptr || list.is_regex == nullptr) {
		return result;
	}
	const char16_t *ptr = list.buffer;
	for (int32_t i = 0; i < list.count; i++) {
		const int32_t length = list.lengths[i];
		const String pattern = String::utf16(ptr, length);
		ptr += length;
		if (list.is_regex[i]) {
			Ref<RegEx> regex;
			regex.instantiate();
			ERR_CONTINUE_MSG(regex->compile(pattern) != OK, "Sentry: Ignoring a trace propagation target that Godot cannot compile.");
			result.push_back(regex);
		} else {
			result.push_back(pattern);
		}
	}
	return result;
}

extern "C" {

// Managed functions that are called from native layer.
// Must match ManagedFunctions struct in NativeBridge.cs.
struct ManagedFunctions {
	void (*init)();
	void (*close)();
	void (*logger_error)(const char16_t *code, int32_t code_len, const char16_t *file, int32_t file_len);
	void (*add_breadcrumb)(const char16_t *message, int32_t message_len, const char16_t *category, int32_t category_len, const char16_t *type, int32_t type_len, int32_t level);
	void (*set_tag)(const char16_t *name, int32_t name_len, const char16_t *value, int32_t value_len);
	void (*remove_tag)(const char16_t *name, int32_t name_len);
	void (*set_user)(const char16_t *id, int32_t id_len, const char16_t *username, int32_t username_len, const char16_t *email, int32_t email_len, const char16_t *ip, int32_t ip_len);
	void (*remove_user)();
	uint8_t (*process_native_event)(void *event_handle); // Returns 1 to keep, 0 to discard.
	uint8_t (*process_native_transaction)(void *event_handle); // Returns 1 to keep, 0 to discard.
	void (*set_trace)(const char16_t *trace_id, int32_t trace_id_len, const char16_t *parent_span_id, int32_t parent_span_id_len);
};

static ManagedFunctions s_managed_funcs = {};

// Flags indicating which native-layer hooks are implemented in managed code.
// Passed in ManagedOptions.defined_hooks during init to avoid crossing the managed boundary for unset hooks.
// Must match ManagedDefinedHooks in NativeBridge.cs.
enum ManagedDefinedHooks {
	DEFINED_NONE = 0,
	DEFINED_BEFORE_SEND = 1 << 0, // options.Native.SetBeforeSend
	DEFINED_BEFORE_SEND_TRANSACTION = 1 << 1, // options.Native.SetBeforeSendTransaction
};

static BitField<ManagedDefinedHooks> s_managed_defined_hooks = DEFINED_NONE;

// Must match layout of AutoMetricsOptionsData in NativeBridge.cs.
struct AutoMetricsOptionsData {
	uint8_t enable_frame_metrics;
	uint8_t enable_rendering_metrics;
	uint8_t enable_memory_metrics;
	uint8_t enable_network_metrics;
	double frame_metrics_interval_sec;
	double rendering_metrics_interval_sec;
	double memory_metrics_interval_sec;
	double network_metrics_interval_sec;
};

// Must match layout of LoggerLimitsData in NativeBridge.cs.
struct LoggerLimitsData {
	int32_t events_per_frame;
	int32_t repeated_error_window_ms;
	int32_t throttle_events;
	int32_t throttle_window_ms;
};

// Must match layout of SessionReplayOptionsData in NativeBridge.cs.
struct SessionReplayOptionsData {
	double session_sample_rate;
	double on_error_sample_rate;
	int32_t quality;
};

// Must match layout of AttachmentMeta in NativeBridge.cs.
struct AttachmentMeta {
	GodotStringHandle path;
	GodotStringHandle filename;
	GodotStringHandle content_type;
	GodotStringHandle attachment_type;
};

// Must match layout of NativeOptionsData in NativeBridge.cs.
struct NativeOptionsData {
	int32_t crash_reporting_mode;
	int32_t minidump_mode;
	int32_t thread_stackwalk_mode;
	int32_t crash_upload_mode;
};

// Must match layout of NativeOptions in NativeBridge.cs.
struct NativeOptions {
	NativeOptionsData native;
	AutoMetricsOptionsData auto_metrics;
	LoggerLimitsData logger_limits;
	SessionReplayOptionsData session_replay;

	// NOTE: Strings are native-owned, but C# should "take" all strings or it will leak.
	GodotStringHandle dsn;
	GodotStringHandle release;
	GodotStringHandle dist;
	GodotStringHandle environment;

	// Value types
	uint8_t debug;
	int32_t diagnostic_level;
	double sample_rate;
	double traces_sample_rate;
	int32_t max_breadcrumbs;
	double shutdown_timeout_ms;
	uint8_t auto_session_tracking;
	int32_t session_tracking_interval_ms;
	uint8_t send_default_pii;

	// Godot-specific
	uint8_t attach_log;
	uint8_t attach_scene_tree;
	uint8_t attach_screenshot;
	int32_t screenshot_level;
	uint8_t enable_app_hang_tracking;
	int32_t app_hang_timeout_ms;

	// Logger
	uint8_t logger_enabled;
	uint8_t logger_include_source_context;
	uint8_t logger_include_variables;
	int32_t logger_event_mask;
	int32_t logger_breadcrumb_mask;
	int32_t logger_log_mask;

	// Android
	uint8_t android_enable_anr_detection;
	int32_t android_anr_timeout_interval_ms;
	uint8_t android_attach_anr_thread_dump;

	// Apple
	uint8_t apple_enable_metrickit;

	// Crash reporter
	uint8_t crash_reporter_enabled;
	GodotStringHandle crash_reporter_path;
	GodotStringHandle crash_reporter_window_title;
	GodotStringHandle crash_reporter_header_text;
	GodotStringHandle crash_reporter_header_description;
	GodotStringHandle crash_reporter_submit_button_label;
	GodotStringHandle crash_reporter_cancel_button_label;
	GodotStringHandle crash_reporter_logo_light_theme;
	GodotStringHandle crash_reporter_logo_dark_theme;
	NativeArray crash_reporter_views;
	uint32_t crash_reporter_accent_color;
	uint8_t crash_reporter_window_closable;

	// Trace propagation
	GodotStringHandle org_id;
	NativeArray trace_propagation_targets;
	uint8_t propagate_traceparent;
};

// Managed-owned options for passing C# options to native.
// C# pins strings; native reads synchronously. No free needed.
// Must match layout of ManagedOptions in NativeBridge.cs.
struct ManagedOptions {
	NativeOptionsData native;
	AutoMetricsOptionsData auto_metrics;
	LoggerLimitsData logger_limits;
	SessionReplayOptionsData session_replay;

	const char16_t *dsn;
	int32_t dsn_len;
	const char16_t *release;
	int32_t release_len;
	const char16_t *dist;
	int32_t dist_len;
	const char16_t *environment;
	int32_t environment_len;

	uint8_t debug;
	int32_t diagnostic_level;
	double sample_rate;
	double traces_sample_rate;
	int32_t max_breadcrumbs;
	double shutdown_timeout_ms;
	uint8_t auto_session_tracking;
	int32_t session_tracking_interval_ms;
	uint8_t send_default_pii;

	uint8_t attach_log;
	uint8_t attach_scene_tree;
	uint8_t attach_screenshot;
	int32_t screenshot_level;
	uint8_t enable_app_hang_tracking;
	int32_t app_hang_timeout_ms;

	uint8_t logger_enabled;
	uint8_t logger_include_source_context;
	uint8_t logger_include_variables;
	int32_t logger_event_mask;
	int32_t logger_breadcrumb_mask;
	int32_t logger_log_mask;

	// Flags indicating which native-layer hooks are implemented in managed code; see ManagedDefinedHooks.
	uint32_t defined_hooks;

	uint8_t android_enable_anr_detection;
	int32_t android_anr_timeout_interval_ms;
	uint8_t android_attach_anr_thread_dump;

	uint8_t apple_enable_metrickit;

	uint8_t crash_reporter_enabled;
	const char16_t *crash_reporter_path;
	int32_t crash_reporter_path_len;
	const char16_t *crash_reporter_window_title;
	int32_t crash_reporter_window_title_len;
	const char16_t *crash_reporter_header_text;
	int32_t crash_reporter_header_text_len;
	const char16_t *crash_reporter_header_description;
	int32_t crash_reporter_header_description_len;
	const char16_t *crash_reporter_submit_button_label;
	int32_t crash_reporter_submit_button_label_len;
	const char16_t *crash_reporter_cancel_button_label;
	int32_t crash_reporter_cancel_button_label_len;
	const char16_t *crash_reporter_logo_light_theme;
	int32_t crash_reporter_logo_light_theme_len;
	const char16_t *crash_reporter_logo_dark_theme;
	int32_t crash_reporter_logo_dark_theme_len;
	const int32_t *crash_reporter_views;
	int32_t crash_reporter_views_count;
	uint32_t crash_reporter_accent_color;
	uint8_t crash_reporter_window_closable;

	// Trace propagation
	const char16_t *org_id;
	int32_t org_id_len;
	ManagedTracePropagationTargets trace_propagation_targets;
	uint8_t propagate_traceparent;
};

struct NativeTraceContext {
	GodotStringHandle trace_id;
	GodotStringHandle parent_span_id;
};

static void _apply_managed_options(const ManagedOptions &data, Ref<SentryOptions> options) {
	Ref<SentryNativeOptions> native = options->get_native();
	native->set_crash_reporting_mode(static_cast<SentryNativeOptions::CrashReportingMode>(data.native.crash_reporting_mode));
	native->set_minidump_mode(static_cast<SentryNativeOptions::MinidumpMode>(data.native.minidump_mode));
	native->set_thread_stackwalk_mode(static_cast<SentryNativeOptions::ThreadStackwalkMode>(data.native.thread_stackwalk_mode));
	native->set_crash_upload_mode(static_cast<SentryNativeOptions::CrashUploadMode>(data.native.crash_upload_mode));

	Ref<SentryAutoMetricsOptions> auto_metrics = options->get_auto_metrics();
	auto_metrics->set_enable_frame_metrics(data.auto_metrics.enable_frame_metrics);
	auto_metrics->set_enable_rendering_metrics(data.auto_metrics.enable_rendering_metrics);
	auto_metrics->set_enable_memory_metrics(data.auto_metrics.enable_memory_metrics);
	auto_metrics->set_enable_network_metrics(data.auto_metrics.enable_network_metrics);
	auto_metrics->set_frame_metrics_interval_sec(data.auto_metrics.frame_metrics_interval_sec);
	auto_metrics->set_rendering_metrics_interval_sec(data.auto_metrics.rendering_metrics_interval_sec);
	auto_metrics->set_memory_metrics_interval_sec(data.auto_metrics.memory_metrics_interval_sec);
	auto_metrics->set_network_metrics_interval_sec(data.auto_metrics.network_metrics_interval_sec);

	Ref<SentryLoggerLimits> logger_limits = options->get_godot_logger()->get_limits();
	logger_limits->set_events_per_frame(data.logger_limits.events_per_frame);
	logger_limits->set_repeated_error_window_ms(data.logger_limits.repeated_error_window_ms);
	logger_limits->set_throttle_events(data.logger_limits.throttle_events);
	logger_limits->set_throttle_window_ms(data.logger_limits.throttle_window_ms);

	Ref<SentryReplayOptions> session_replay = options->get_experimental()->get_session_replay();
	session_replay->set_session_sample_rate(data.session_replay.session_sample_rate);
	session_replay->set_on_error_sample_rate(data.session_replay.on_error_sample_rate);
	session_replay->set_quality(static_cast<SentryReplayOptions::Quality>(data.session_replay.quality));

	options->set_dsn(String::utf16(data.dsn, data.dsn_len));
	options->set_release(String::utf16(data.release, data.release_len));
	options->set_dist(String::utf16(data.dist, data.dist_len));
	options->set_environment(String::utf16(data.environment, data.environment_len));
	options->set_debug_enabled(data.debug);
	options->set_diagnostic_level((Level)data.diagnostic_level);
	options->set_sample_rate(data.sample_rate);
	options->set_traces_sample_rate(data.traces_sample_rate);
	options->set_max_breadcrumbs(data.max_breadcrumbs);
	options->set_shutdown_timeout_ms(data.shutdown_timeout_ms);
	options->set_auto_session_tracking(data.auto_session_tracking != 0);
	options->set_session_tracking_interval_ms(data.session_tracking_interval_ms);
	options->set_send_default_pii(data.send_default_pii);
	options->set_attach_log(data.attach_log);
	options->set_attach_scene_tree(data.attach_scene_tree);
	options->set_attach_screenshot(data.attach_screenshot);
	options->set_screenshot_level((Level)data.screenshot_level);
	options->set_app_hang_tracking_enabled(data.enable_app_hang_tracking);
	options->set_app_hang_timeout_ms(data.app_hang_timeout_ms);
	options->get_godot_logger()->set_enabled(data.logger_enabled);
	options->get_godot_logger()->set_include_source_context(data.logger_include_source_context);
	options->get_godot_logger()->set_include_variables(data.logger_include_variables);
	options->get_godot_logger()->set_event_mask(data.logger_event_mask);
	options->get_godot_logger()->set_breadcrumb_mask(data.logger_breadcrumb_mask);
	options->get_godot_logger()->set_log_mask(data.logger_log_mask);
	options->get_android()->set_enable_anr_detection(data.android_enable_anr_detection);
	options->get_android()->set_anr_timeout_interval_ms(data.android_anr_timeout_interval_ms);
	options->get_android()->set_attach_anr_thread_dump(data.android_attach_anr_thread_dump);
	options->get_apple()->set_enable_metrickit(data.apple_enable_metrickit);
	Ref<SentryCrashReporterOptions> crash_reporter = options->get_crash_reporter();
	crash_reporter->set_enabled(data.crash_reporter_enabled);
	crash_reporter->set_path(String::utf16(data.crash_reporter_path, data.crash_reporter_path_len));
	crash_reporter->set_window_title(String::utf16(data.crash_reporter_window_title, data.crash_reporter_window_title_len));
	crash_reporter->set_header_text(String::utf16(data.crash_reporter_header_text, data.crash_reporter_header_text_len));
	crash_reporter->set_header_description(String::utf16(data.crash_reporter_header_description, data.crash_reporter_header_description_len));
	crash_reporter->set_submit_button_label(String::utf16(data.crash_reporter_submit_button_label, data.crash_reporter_submit_button_label_len));
	crash_reporter->set_cancel_button_label(String::utf16(data.crash_reporter_cancel_button_label, data.crash_reporter_cancel_button_label_len));
	crash_reporter->set_logo_light_theme(String::utf16(data.crash_reporter_logo_light_theme, data.crash_reporter_logo_light_theme_len));
	crash_reporter->set_logo_dark_theme(String::utf16(data.crash_reporter_logo_dark_theme, data.crash_reporter_logo_dark_theme_len));
	TypedArray<int> crash_reporter_views;
	for (int32_t i = 0; i < data.crash_reporter_views_count; i++) {
		crash_reporter_views.push_back(data.crash_reporter_views[i]);
	}
	crash_reporter->set_views(crash_reporter_views);
	crash_reporter->set_accent_color(Color::hex(data.crash_reporter_accent_color));
	crash_reporter->set_window_closable(data.crash_reporter_window_closable);
	options->set_org_id(String::utf16(data.org_id, data.org_id_len));
	options->set_trace_propagation_targets(_managed_trace_propagation_targets_to_array(data.trace_propagation_targets));
	options->set_propagate_traceparent(data.propagate_traceparent);
}

void _populate_options_data(NativeOptions &r_data, const Ref<SentryOptions> &options) {
	r_data = {};

	Ref<SentryNativeOptions> native = options->get_native();
	r_data.native.crash_reporting_mode = native->get_crash_reporting_mode();
	r_data.native.minidump_mode = native->get_minidump_mode();
	r_data.native.thread_stackwalk_mode = native->get_thread_stackwalk_mode();
	r_data.native.crash_upload_mode = native->get_crash_upload_mode();

	Ref<SentryAutoMetricsOptions> auto_metrics = options->get_auto_metrics();
	r_data.auto_metrics.enable_frame_metrics = auto_metrics->get_enable_frame_metrics();
	r_data.auto_metrics.enable_rendering_metrics = auto_metrics->get_enable_rendering_metrics();
	r_data.auto_metrics.enable_memory_metrics = auto_metrics->get_enable_memory_metrics();
	r_data.auto_metrics.enable_network_metrics = auto_metrics->get_enable_network_metrics();
	r_data.auto_metrics.frame_metrics_interval_sec = auto_metrics->get_frame_metrics_interval_sec();
	r_data.auto_metrics.rendering_metrics_interval_sec = auto_metrics->get_rendering_metrics_interval_sec();
	r_data.auto_metrics.memory_metrics_interval_sec = auto_metrics->get_memory_metrics_interval_sec();
	r_data.auto_metrics.network_metrics_interval_sec = auto_metrics->get_network_metrics_interval_sec();

	Ref<SentryLoggerLimits> limits = options->get_godot_logger()->get_limits();
	r_data.logger_limits.events_per_frame = limits->get_events_per_frame();
	r_data.logger_limits.repeated_error_window_ms = limits->get_repeated_error_window_ms();
	r_data.logger_limits.throttle_events = limits->get_throttle_events();
	r_data.logger_limits.throttle_window_ms = limits->get_throttle_window_ms();

	Ref<SentryReplayOptions> session_replay = options->get_experimental()->get_session_replay();
	r_data.session_replay.session_sample_rate = session_replay->get_session_sample_rate();
	r_data.session_replay.on_error_sample_rate = session_replay->get_on_error_sample_rate();
	r_data.session_replay.quality = session_replay->get_quality();

	r_data.dsn = _make_handle(options->get_dsn());
	r_data.release = _make_handle(options->get_release());
	r_data.dist = _make_handle(options->get_dist());
	r_data.environment = _make_handle(options->get_environment());
	r_data.debug = options->is_debug_enabled();
	r_data.diagnostic_level = options->get_diagnostic_level();
	r_data.sample_rate = options->get_sample_rate();
	r_data.traces_sample_rate = options->get_traces_sample_rate();
	r_data.max_breadcrumbs = options->get_max_breadcrumbs();
	r_data.shutdown_timeout_ms = options->get_shutdown_timeout_ms();
	r_data.auto_session_tracking = options->is_auto_session_tracking_enabled() ? 1 : 0;
	r_data.session_tracking_interval_ms = options->get_session_tracking_interval_ms();
	r_data.send_default_pii = options->is_send_default_pii_enabled();
	r_data.attach_log = options->is_attach_log_enabled();
	r_data.attach_scene_tree = options->is_attach_scene_tree_enabled();
	r_data.attach_screenshot = options->is_attach_screenshot_enabled();
	r_data.screenshot_level = options->get_screenshot_level();
	r_data.enable_app_hang_tracking = options->is_app_hang_tracking_enabled();
	r_data.app_hang_timeout_ms = options->get_app_hang_timeout_ms();
	r_data.logger_enabled = options->get_godot_logger()->get_enabled();
	r_data.logger_include_source_context = options->get_godot_logger()->get_include_source_context();
	r_data.logger_include_variables = options->get_godot_logger()->get_include_variables();
	r_data.logger_event_mask = options->get_godot_logger()->get_event_mask();
	r_data.logger_breadcrumb_mask = options->get_godot_logger()->get_breadcrumb_mask();
	r_data.logger_log_mask = options->get_godot_logger()->get_log_mask();
	r_data.android_enable_anr_detection = options->get_android()->get_enable_anr_detection();
	r_data.android_anr_timeout_interval_ms = options->get_android()->get_anr_timeout_interval_ms();
	r_data.android_attach_anr_thread_dump = options->get_android()->get_attach_anr_thread_dump();
	r_data.apple_enable_metrickit = options->get_apple()->get_enable_metrickit();
	Ref<SentryCrashReporterOptions> crash_reporter = options->get_crash_reporter();
	r_data.crash_reporter_enabled = crash_reporter->get_enabled();
	r_data.crash_reporter_path = _make_handle(crash_reporter->get_path());
	r_data.crash_reporter_window_title = _make_handle(crash_reporter->get_window_title());
	r_data.crash_reporter_header_text = _make_handle(crash_reporter->get_header_text());
	r_data.crash_reporter_header_description = _make_handle(crash_reporter->get_header_description());
	r_data.crash_reporter_submit_button_label = _make_handle(crash_reporter->get_submit_button_label());
	r_data.crash_reporter_cancel_button_label = _make_handle(crash_reporter->get_cancel_button_label());
	r_data.crash_reporter_logo_light_theme = _make_handle(crash_reporter->get_logo_light_theme());
	r_data.crash_reporter_logo_dark_theme = _make_handle(crash_reporter->get_logo_dark_theme());
	r_data.crash_reporter_views = _make_native_array<int32_t>(crash_reporter->get_views());
	r_data.crash_reporter_accent_color = crash_reporter->get_accent_color().to_rgba32();
	r_data.crash_reporter_window_closable = crash_reporter->get_window_closable();
	r_data.org_id = _make_handle(options->get_org_id());
	r_data.trace_propagation_targets = _make_trace_propagation_targets(options->get_trace_propagation_targets());
	r_data.propagate_traceparent = options->is_propagate_traceparent_enabled();
}

// *** Functions called from C#

CSHARP_EXPORT void csharp_interop_register_managed_functions(ManagedFunctions p_functions) {
	s_managed_funcs = p_functions;
}

CSHARP_EXPORT NativeOptions csharp_interop_get_options() {
	NativeOptions data;
	_populate_options_data(data, SentrySDK::get_singleton()->get_options());
	return data;
}

CSHARP_EXPORT NativeOptions csharp_interop_get_options_defaults() {
	NativeOptions data;
	_populate_options_data(data, SentryOptions::create_from_project_settings());
	return data;
}

CSHARP_EXPORT NativeArray csharp_interop_get_default_attachments() {
	NativeArray result = {};
	const Vector<Ref<SentryAttachment>> &atts = SentrySDK::get_singleton()->get_options()->get_default_attachments();
	result.count = atts.size();
	if (result.count > 0) {
		AttachmentMeta *items = memnew_arr(AttachmentMeta, result.count);
		for (int32_t i = 0; i < result.count; ++i) {
			items[i].path = _make_handle(atts[i]->get_globalized_path());
			items[i].filename = _make_handle(atts[i]->get_filename());
			items[i].content_type = _make_handle(atts[i]->get_content_type());
			items[i].attachment_type = _make_handle(atts[i]->get_attachment_type());
		}
		result.ptr = items;
	}
	return result;
}

CSHARP_EXPORT NativeTraceContext csharp_interop_get_trace_context() {
	auto ctx = SentrySDK::get_singleton()->get_trace_context();

	NativeTraceContext interop_ctx;
	interop_ctx.trace_id = _make_handle(ctx.trace_id);
	interop_ctx.parent_span_id = _make_handle(ctx.parent_span_id);

	return interop_ctx;
}

CSHARP_EXPORT GodotStringHandle csharp_interop_detect_environment() {
	return _make_handle(environment::detect_godot_environment());
}

CSHARP_EXPORT GodotStringHandle csharp_interop_get_app_name() {
	return _make_handle(ProjectSettings::get_singleton()->get_setting("application/config/name"));
}

CSHARP_EXPORT GodotStringHandle csharp_interop_get_app_version() {
	return _make_handle(ProjectSettings::get_singleton()->get_setting("application/config/version"));
}

CSHARP_EXPORT bool csharp_interop_sdk_is_enabled() {
	return SentrySDK::get_singleton()->is_enabled();
}

CSHARP_EXPORT bool csharp_interop_is_main_thread() {
	return OS::get_singleton()->get_thread_caller_id() == OS::get_singleton()->get_main_thread_id();
}

CSHARP_EXPORT bool csharp_interop_is_debugger_active() {
	return EngineDebugger::get_singleton() && EngineDebugger::get_singleton()->is_active();
}

CSHARP_EXPORT bool csharp_interop_is_android() {
#ifdef ANDROID_ENABLED
	return true;
#else
	return false;
#endif
}

// Remarks:
// Managed side needs to access assemblies for .NET stack-trace symbolication. On Android, these assemblies live inside
// the application archive, potentially inside a .pck container, so direct file access is not viable. Routing through
// FileAccess lets the engine's virtual filesystem handle packing and decompression. The Sentry SDK needs each
// assembly's PE bytes to build a debug image, but only reads two small segments: the headers at the start and the debug
// directory near the end. The assembly is exposed as a seekable handle so the managed side reads just those segments,
// without marshalling the whole file content.

// Opaque handle for an open managed assembly file.
// Must match layout of AssemblyHandle in NativeBridge.cs.
// Must be closed with csharp_interop_close_managed_assembly().
struct AssemblyHandle {
	void *handle; // Ref<FileAccess>* or nullptr if the assembly was not found
	int64_t length;
};

CSHARP_EXPORT AssemblyHandle csharp_interop_open_managed_assembly(const char16_t *p_name, int32_t p_name_len) {
	AssemblyHandle result = {};

	String name = String::utf16(p_name, p_name_len);
	name = name.get_file();
	if (!name.ends_with(".dll")) {
		name += ".dll";
	}

	String arch = Engine::get_singleton()->get_architecture_name();
	String path = String("res://.godot/mono/publish/").path_join(arch).path_join(name);

	Ref<FileAccess> file = FileAccess::open(path, FileAccess::READ);
	if (file.is_null()) {
		return result;
	}

	result.handle = memnew(Ref<FileAccess>(file));
	result.length = file->get_length();
	return result;
}

CSHARP_EXPORT int64_t csharp_interop_read_managed_assembly(void *p_handle, int64_t p_offset, int64_t p_count, uint8_t *r_dst) {
	if (p_handle == nullptr || r_dst == nullptr || p_count <= 0) {
		return 0;
	}

	const Ref<FileAccess> &file = *static_cast<Ref<FileAccess> *>(p_handle);
	if (file.is_null()) {
		return 0;
	}

	file->seek(p_offset);
	PackedByteArray data = file->get_buffer(p_count);
	int64_t num_read = data.size();
	if (num_read > 0) {
		memcpy(r_dst, data.ptr(), num_read);
	}
	return num_read;
}

CSHARP_EXPORT void csharp_interop_close_managed_assembly(void *p_handle) {
	if (p_handle != nullptr) {
		memdelete(static_cast<Ref<FileAccess> *>(p_handle));
	}
}

#ifdef SDK_COCOA

// Mach-O debug image entry returned to C# for NativeAOT stack symbolication on iOS.
// Must match layout of CocoaDebugImageEntry in NativeBridge.cs.
struct CocoaDebugImageEntry {
	GodotStringHandle code_file;
	GodotStringHandle debug_id;
	int64_t image_address;
	int64_t image_size;
};

CSHARP_EXPORT int32_t csharp_interop_get_cocoa_debug_images(
		const int64_t *p_addresses, int32_t p_addresses_count,
		CocoaDebugImageEntry *r_entries, int32_t p_entries_capacity) {
	if (p_addresses == nullptr || p_addresses_count <= 0 || r_entries == nullptr || p_entries_capacity <= 0) {
		return 0;
	}

	Vector<sentry::cocoa::DebugImage> images = sentry::cocoa::get_debug_images(p_addresses, p_addresses_count);
	int32_t count = MIN(static_cast<int32_t>(images.size()), p_entries_capacity);
	for (int32_t i = 0; i < count; ++i) {
		const sentry::cocoa::DebugImage &image = images[i];
		CocoaDebugImageEntry &entry = r_entries[i];
		entry.code_file = _make_handle(image.code_file);
		entry.debug_id = _make_handle(image.debug_id);
		entry.image_address = image.image_address;
		entry.image_size = image.image_size;
	}
	return count;
}

#endif // SDK_COCOA

static ManagedOptions s_pending_managed_opts;

static void _apply_pending_managed_options(const Ref<SentryOptions> &options) {
	_apply_managed_options(s_pending_managed_opts, options);
}

CSHARP_EXPORT void csharp_interop_sdk_init(ManagedOptions managed_opts) {
	s_pending_managed_opts = managed_opts;
	s_managed_defined_hooks = managed_opts.defined_hooks;
	SentrySDK::get_singleton()->init(callable_mp_static(_apply_pending_managed_options));
	s_pending_managed_opts = {};
}

CSHARP_EXPORT void csharp_interop_sdk_close() {
	SentrySDK::get_singleton()->close();
}

CSHARP_EXPORT void csharp_interop_sdk_start_session() {
	SentrySDK::get_singleton()->start_session();
}

CSHARP_EXPORT void csharp_interop_sdk_end_session() {
	SentrySDK::get_singleton()->end_session();
}

CSHARP_EXPORT void csharp_interop_process_default_attachments(int32_t level) {
	sentry::dotnet::process_default_attachments(static_cast<sentry::Level>(level));
}

CSHARP_EXPORT void csharp_interop_sdk_add_breadcrumb(
		const char16_t *message, int32_t message_len,
		const char16_t *category, int32_t category_len,
		const char16_t *type, int32_t type_len,
		int32_t level,
		ManagedStringMap data) {
	sentry::dotnet::DotnetScopeObserver::SyncGuard guard;
	Ref<SentryBreadcrumb> crumb = SentryBreadcrumb::create(String::utf16(message, message_len));
	crumb->set_category(String::utf16(category, category_len));
	crumb->set_type(String::utf16(type, type_len));
	crumb->set_level((Level)level);
	crumb->set_data(_managed_string_map_to_dictionary(data));
	SentrySDK::get_singleton()->add_breadcrumb(crumb);
}

CSHARP_EXPORT void csharp_interop_sdk_set_tag(const char16_t *key, int32_t key_len, const char16_t *value, int32_t value_len) {
	sentry::dotnet::DotnetScopeObserver::SyncGuard guard;
	String k = String::utf16(key, key_len);
	String v = String::utf16(value, value_len);
	SentrySDK::get_singleton()->set_tag(k, v);
}

CSHARP_EXPORT void csharp_interop_sdk_remove_tag(const char16_t *key, int32_t key_len) {
	sentry::dotnet::DotnetScopeObserver::SyncGuard guard;
	String k = String::utf16(key, key_len);
	SentrySDK::get_singleton()->remove_tag(k);
}

CSHARP_EXPORT void csharp_interop_sdk_set_user(
		const char16_t *id, int32_t id_len,
		const char16_t *username, int32_t username_len,
		const char16_t *email, int32_t email_len,
		const char16_t *ip_address, int32_t ip_address_len) {
	sentry::dotnet::DotnetScopeObserver::SyncGuard guard;
	Ref<SentryUser> user;
	user.instantiate();
	user->set_id(String::utf16(id, id_len));
	user->set_username(String::utf16(username, username_len));
	user->set_email(String::utf16(email, email_len));
	user->set_ip_address(String::utf16(ip_address, ip_address_len));
	SentrySDK::get_singleton()->set_user(user);
}

CSHARP_EXPORT void csharp_interop_sdk_remove_user() {
	sentry::dotnet::DotnetScopeObserver::SyncGuard guard;
	SentrySDK::get_singleton()->remove_user();
}

CSHARP_EXPORT void csharp_interop_sdk_set_trace(const char16_t *trace_id, int32_t trace_id_len, const char16_t *parent_span_id, int32_t parent_span_id_len) {
	sentry::dotnet::DotnetScopeObserver::SyncGuard guard;
	SentrySDK::get_singleton()->set_trace(
			String::utf16(trace_id, trace_id_len),
			String::utf16(parent_span_id, parent_span_id_len));
}

CSHARP_EXPORT const char *csharp_interop_get_sdk_version() {
	return SENTRY_GODOT_SDK_VERSION;
}

CSHARP_EXPORT void csharp_interop_log(int32_t level, const char16_t *msg, int32_t len) {
	sentry::logging::print(
			static_cast<sentry::Level>(level),
			String::utf16(msg, len));
}

CSHARP_EXPORT void csharp_interop_push_warning(const char16_t *msg, int32_t len) {
	UtilityFunctions::push_warning(String::utf16(msg, len));
}

// *** Event accessors used by the options.Native.SetBeforeSend callback.

// The handle is the SentryEvent* passed to the managed layer; it is valid only for the duration of that call.
// The managed wrapper SentryNativeEvent reads and writes the event lazily through these functions,
// so cost is proportional to the fields touched.

static inline SentryEvent *_event_from_handle(void *p_handle) {
	return static_cast<SentryEvent *>(p_handle);
}

CSHARP_EXPORT GodotStringHandle csharp_interop_event_get_id(void *p_handle) {
	return _make_handle(_event_from_handle(p_handle)->get_id());
}

CSHARP_EXPORT GodotStringHandle csharp_interop_event_get_platform(void *p_handle) {
	return _make_handle(_event_from_handle(p_handle)->get_platform());
}

CSHARP_EXPORT GodotStringHandle csharp_interop_event_get_message(void *p_handle) {
	return _make_handle(_event_from_handle(p_handle)->get_message());
}

CSHARP_EXPORT void csharp_interop_event_set_message(void *p_handle, const char16_t *p_value, int32_t p_value_len) {
	_event_from_handle(p_handle)->set_message(String::utf16(p_value, p_value_len));
}

CSHARP_EXPORT int32_t csharp_interop_event_get_level(void *p_handle) {
	return static_cast<int32_t>(_event_from_handle(p_handle)->get_level());
}

CSHARP_EXPORT void csharp_interop_event_set_level(void *p_handle, int32_t p_level) {
	_event_from_handle(p_handle)->set_level(static_cast<sentry::Level>(p_level));
}

CSHARP_EXPORT GodotStringHandle csharp_interop_event_get_logger(void *p_handle) {
	return _make_handle(_event_from_handle(p_handle)->get_logger());
}

CSHARP_EXPORT void csharp_interop_event_set_logger(void *p_handle, const char16_t *p_value, int32_t p_value_len) {
	_event_from_handle(p_handle)->set_logger(String::utf16(p_value, p_value_len));
}

CSHARP_EXPORT GodotStringHandle csharp_interop_event_get_release(void *p_handle) {
	return _make_handle(_event_from_handle(p_handle)->get_release());
}

CSHARP_EXPORT void csharp_interop_event_set_release(void *p_handle, const char16_t *p_value, int32_t p_value_len) {
	_event_from_handle(p_handle)->set_release(String::utf16(p_value, p_value_len));
}

CSHARP_EXPORT GodotStringHandle csharp_interop_event_get_dist(void *p_handle) {
	return _make_handle(_event_from_handle(p_handle)->get_dist());
}

CSHARP_EXPORT void csharp_interop_event_set_dist(void *p_handle, const char16_t *p_value, int32_t p_value_len) {
	_event_from_handle(p_handle)->set_dist(String::utf16(p_value, p_value_len));
}

CSHARP_EXPORT GodotStringHandle csharp_interop_event_get_environment(void *p_handle) {
	return _make_handle(_event_from_handle(p_handle)->get_environment());
}

CSHARP_EXPORT void csharp_interop_event_set_environment(void *p_handle, const char16_t *p_value, int32_t p_value_len) {
	_event_from_handle(p_handle)->set_environment(String::utf16(p_value, p_value_len));
}

CSHARP_EXPORT GodotStringHandle csharp_interop_event_get_tag(void *p_handle, const char16_t *p_key, int32_t p_key_len) {
	return _make_handle(_event_from_handle(p_handle)->get_tag(String::utf16(p_key, p_key_len)));
}

CSHARP_EXPORT void csharp_interop_event_set_tag(void *p_handle, const char16_t *p_key, int32_t p_key_len, const char16_t *p_value, int32_t p_value_len) {
	_event_from_handle(p_handle)->set_tag(String::utf16(p_key, p_key_len), String::utf16(p_value, p_value_len));
}

CSHARP_EXPORT void csharp_interop_event_remove_tag(void *p_handle, const char16_t *p_key, int32_t p_key_len) {
	_event_from_handle(p_handle)->remove_tag(String::utf16(p_key, p_key_len));
}

CSHARP_EXPORT int32_t csharp_interop_event_get_exception_count(void *p_handle) {
	return _event_from_handle(p_handle)->get_exception_count();
}

CSHARP_EXPORT GodotStringHandle csharp_interop_event_get_exception_value(void *p_handle, int32_t p_index) {
	return _make_handle(_event_from_handle(p_handle)->get_exception_value(p_index));
}

CSHARP_EXPORT void csharp_interop_event_set_exception_value(void *p_handle, int32_t p_index, const char16_t *p_value, int32_t p_value_len) {
	_event_from_handle(p_handle)->set_exception_value(p_index, String::utf16(p_value, p_value_len));
}

} // extern "C"

// *** Functions called from native

namespace sentry::dotnet {

bool godot_supports_dotnet() {
	// CSharpScript only exists in a mono (.NET) Godot build.
	return godot::ClassDB::class_exists("CSharpScript");
}

void init() {
	if (s_managed_funcs.init) {
		s_managed_funcs.init();
	}
}

void close() {
	if (s_managed_funcs.close) {
		s_managed_funcs.close();
	}
	s_managed_defined_hooks = DEFINED_NONE;
}

void release_bindings() {
	s_managed_funcs = {};
}

void handle_logger_error(const String &p_file, const String &p_code) {
	if (s_managed_funcs.logger_error) {
		Char16String code_utf16 = p_code.utf16();
		Char16String file_utf16 = p_file.utf16();
		s_managed_funcs.logger_error(
				code_utf16.get_data(), code_utf16.length(),
				file_utf16.get_data(), file_utf16.length());
	}
}

void add_breadcrumb(const Ref<SentryBreadcrumb> &p_breadcrumb) {
	if (s_managed_funcs.add_breadcrumb) {
		Char16String message_utf16 = p_breadcrumb->get_message().utf16();
		Char16String category_utf16 = p_breadcrumb->get_category().utf16();
		Char16String type_utf16 = p_breadcrumb->get_type().utf16();
		// TODO: SentryBreadcrumb::get_data() is not implemented
		s_managed_funcs.add_breadcrumb(
				message_utf16.get_data(), message_utf16.length(),
				category_utf16.get_data(), category_utf16.length(),
				type_utf16.get_data(), type_utf16.length(),
				static_cast<int32_t>(p_breadcrumb->get_level()));
	}
}

void set_tag(const String &p_key, const String &p_value) {
	if (s_managed_funcs.set_tag) {
		Char16String key_utf16 = p_key.utf16();
		Char16String value_utf16 = p_value.utf16();
		s_managed_funcs.set_tag(
				key_utf16.get_data(), key_utf16.length(),
				value_utf16.get_data(), value_utf16.length());
	}
}

void remove_tag(const String &p_key) {
	if (s_managed_funcs.remove_tag) {
		Char16String key_utf16 = p_key.utf16();
		s_managed_funcs.remove_tag(
				key_utf16.get_data(), key_utf16.length());
	}
}

void set_user(const Ref<SentryUser> &p_user) {
	if (s_managed_funcs.set_user) {
		Char16String id_utf16 = p_user->get_id().utf16();
		Char16String username_utf16 = p_user->get_username().utf16();
		Char16String email_utf16 = p_user->get_email().utf16();
		Char16String ip_utf16 = p_user->get_ip_address().utf16();

		s_managed_funcs.set_user(
				id_utf16.get_data(), id_utf16.length(),
				username_utf16.get_data(), username_utf16.length(),
				email_utf16.get_data(), email_utf16.length(),
				ip_utf16.get_data(), ip_utf16.length());
	}
}

void remove_user() {
	if (s_managed_funcs.remove_user) {
		s_managed_funcs.remove_user();
	}
}

void set_trace(const String &p_trace_id, const String &p_parent_span_id) {
	if (s_managed_funcs.set_trace) {
		Char16String trace_id_utf16 = p_trace_id.utf16();
		Char16String parent_span_id_utf16 = p_parent_span_id.utf16();
		s_managed_funcs.set_trace(
				trace_id_utf16.get_data(), trace_id_utf16.length(),
				parent_span_id_utf16.get_data(), parent_span_id_utf16.length());
	}
}

bool process_event_in_managed_layer(const Ref<SentryEvent> &p_event) {
	FAIL_COND_V_PRINT_ERROR(p_event.is_null(), true, "Internal error: options.Native.SetBeforeSend received a null native event.");

	if (s_managed_funcs.process_native_event == nullptr || !s_managed_defined_hooks.has_flag(DEFINED_BEFORE_SEND)) {
		// .NET layer unavailable, or no before-send callback registered.
		return true;
	}

	static thread_local bool in_before_send = false;
	if (in_before_send) {
		return true;
	}
	in_before_send = true;

	const bool keep = s_managed_funcs.process_native_event((void *)p_event.ptr()) != 0;

	in_before_send = false;
	return keep;
}

bool process_transaction_in_managed_layer(const Ref<SentryEvent> &p_transaction) {
	FAIL_COND_V_PRINT_ERROR(p_transaction.is_null(), true, "Internal error: options.Native.SetBeforeSendTransaction received a null native transaction.");

	if (s_managed_funcs.process_native_transaction == nullptr || !s_managed_defined_hooks.has_flag(DEFINED_BEFORE_SEND_TRANSACTION)) {
		// .NET layer unavailable, or no before-send-transaction callback registered.
		return true;
	}

	static thread_local bool in_before_send_transaction = false;
	if (in_before_send_transaction) {
		return true;
	}
	in_before_send_transaction = true;

	const bool keep = s_managed_funcs.process_native_transaction((void *)p_transaction.ptr()) != 0;

	in_before_send_transaction = false;
	return keep;
}

bool is_managed_layer_registered() {
	return s_managed_funcs.init != nullptr;
}

#ifdef TESTS_ENABLED

bool is_before_send_defined() {
	return s_managed_defined_hooks.has_flag(DEFINED_BEFORE_SEND);
}

bool is_before_send_transaction_defined() {
	return s_managed_defined_hooks.has_flag(DEFINED_BEFORE_SEND_TRANSACTION);
}

#endif // TESTS_ENABLED

} // namespace sentry::dotnet
