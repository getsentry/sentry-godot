#include "native_sdk.h"

#include "sentry.h"
#include "sentry/common_defs.h"
#include "sentry/level.h"
#include "sentry/logging/print.h"
#include "sentry/native/crash_reporter_config.h"
#include "sentry/native/native_breadcrumb.h"
#include "sentry/native/native_event.h"
#include "sentry/native/native_log.h"
#include "sentry/native/native_metric.h"
#include "sentry/native/native_scope.h"
#include "sentry/native/native_span.h"
#include "sentry/native/native_util.h"
#include "sentry/native/platform_detection.h"
#include "sentry/processing/process_event.h"
#include "sentry/processing/process_feedback.h"
#include "sentry/processing/process_log.h"
#include "sentry/processing/process_metric.h"
#include "sentry/processing/process_transaction.h"
#include "sentry/sentry_attachment.h"
#include "sentry/sentry_sdk.h"
#include "sentry/util/file_permissions.h"
#include "sentry/util/screenshot.h"

#include <cstdio>
#include <godot_cpp/classes/display_server.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/classes/resource_uid.hpp>

#ifdef TOOLS_ENABLED
#include "editor/sdk_components/component_state.h"
#endif // TOOLS_ENABLED

namespace {

using sentry::SentryEvent;
using NativeEvent = sentry::native::NativeEvent;
using NativeLog = sentry::native::NativeLog;
using NativeMetric = sentry::native::NativeMetric;

#ifdef TOOLS_ENABLED
using editor::sdk_components::FileCheck;
using editor::sdk_components::FileStatus;

// Prints why a file can't be used. An outdated component is an error; other problems are warnings.
void _print_file_problem(const FileCheck &p_check, const String &p_consequence) {
	const String msg = vformat("Sentry: %s %s %s", p_check.describe(), p_consequence, p_check.get_install_hint()).strip_edges();
	if (p_check.status == FileStatus::OUTDATED) {
		ERR_PRINT(msg);
	} else {
		WARN_PRINT(msg);
	}
}
#endif // TOOLS_ENABLED

#ifdef SENTRY_CRASH_BACKEND_NATIVE

sentry_crash_reporting_mode_t _to_native(sentry::SentryNativeOptions::CrashReportingMode p_mode) {
	switch (p_mode) {
		case sentry::SentryNativeOptions::CRASH_REPORTING_MODE_MINIDUMP:
			return SENTRY_CRASH_REPORTING_MODE_MINIDUMP;
		case sentry::SentryNativeOptions::CRASH_REPORTING_MODE_NATIVE:
			return SENTRY_CRASH_REPORTING_MODE_NATIVE;
		case sentry::SentryNativeOptions::CRASH_REPORTING_MODE_NATIVE_WITH_MINIDUMP:
			return SENTRY_CRASH_REPORTING_MODE_NATIVE_WITH_MINIDUMP;
	}
	return SENTRY_CRASH_REPORTING_MODE_NATIVE_WITH_MINIDUMP;
}

sentry_minidump_mode_t _to_native(sentry::SentryNativeOptions::MinidumpMode p_mode) {
	switch (p_mode) {
		case sentry::SentryNativeOptions::MINIDUMP_MODE_STACK_ONLY:
			return SENTRY_MINIDUMP_MODE_STACK_ONLY;
		case sentry::SentryNativeOptions::MINIDUMP_MODE_SMART:
			return SENTRY_MINIDUMP_MODE_SMART;
		case sentry::SentryNativeOptions::MINIDUMP_MODE_FULL:
			return SENTRY_MINIDUMP_MODE_FULL;
	}
	return SENTRY_MINIDUMP_MODE_SMART;
}

sentry_thread_stackwalk_mode_t _to_native(sentry::SentryNativeOptions::ThreadStackwalkMode p_mode) {
	switch (p_mode) {
		case sentry::SentryNativeOptions::THREAD_STACKWALK_MODE_CRASHED_ONLY:
			return SENTRY_THREAD_STACKWALK_MODE_CRASHED_ONLY;
		case sentry::SentryNativeOptions::THREAD_STACKWALK_MODE_ALL:
			return SENTRY_THREAD_STACKWALK_MODE_ALL;
	}
	return SENTRY_THREAD_STACKWALK_MODE_ALL;
}

sentry_crash_upload_mode_t _to_native(sentry::SentryNativeOptions::CrashUploadMode p_mode) {
	switch (p_mode) {
		case sentry::SentryNativeOptions::CRASH_UPLOAD_MODE_SYNC:
			return SENTRY_CRASH_UPLOAD_MODE_SYNC;
		case sentry::SentryNativeOptions::CRASH_UPLOAD_MODE_ASYNC:
			return SENTRY_CRASH_UPLOAD_MODE_ASYNC;
	}
	return SENTRY_CRASH_UPLOAD_MODE_SYNC;
}

#endif // SENTRY_CRASH_BACKEND_NATIVE

// Returns the absolute path of a crash reporter file, such as its executable or logo, or empty if not found.
String _resolve_crash_reporter_path(const String &p_path) {
	const String path = ResourceUID::ensure_path(p_path);
	if (path.is_empty()) {
		return String();
	}

	// Export places the file beside the game executable.
	const String exe_dir = OS::get_singleton()->get_executable_path().get_base_dir();
	const String exported_path = exe_dir.path_join(path.get_file());
	if (FileAccess::file_exists(exported_path)) {
		return exported_path;
	}

	const String given_path = path.is_relative_path()
			? exe_dir.path_join(path)
			: ProjectSettings::get_singleton()->globalize_path(path);
	if (FileAccess::file_exists(given_path)) {
		return given_path;
	}

	return String();
}

// Sets the crash handler path, or disables the crash backend if the handler can't be used.
void _configure_crash_handler(sentry_options_t *p_options) {
	// Establish handler path.
#ifdef SENTRY_CRASH_BACKEND_NATIVE
	String handler_fn = "sentry-crash";
	const String backend_dir = "native";
#else
	String handler_fn = "crashpad_handler";
	const String backend_dir = "crashpad";
#endif

	String platform_dir;
	String export_subdir;
#ifdef LINUX_ENABLED
	platform_dir = String("linux").path_join(Engine::get_singleton()->get_architecture_name()).path_join(backend_dir);
#elif MACOS_ENABLED
	platform_dir = "macos";
	export_subdir = "../Frameworks";
#elif WINDOWS_ENABLED
	handler_fn += ".exe";
	platform_dir = String("windows").path_join(Engine::get_singleton()->get_architecture_name()).path_join(backend_dir);
#else
	ERR_PRINT("Sentry: Internal Error: NativeSDK should not be initialized on an unsupported platform (this should not happen).");
#endif
	String exe_dir = OS::get_singleton()->get_executable_path().get_base_dir();
	String handler_path = exe_dir.path_join(export_subdir).path_join(handler_fn);
	if (!FileAccess::file_exists(handler_path)) {
		const String addon_bin_dir = "res://addons/sentry/bin/";
		handler_path = ProjectSettings::get_singleton()->globalize_path(
				addon_bin_dir.path_join(platform_dir).path_join(handler_fn));
	}

#ifdef TOOLS_ENABLED
	const FileCheck check = editor::sdk_components::check_file(handler_path);
	if (!check.is_ok()) {
		_print_file_problem(check, "Native crash reporting is disabled.");
		sentry_options_set_backend(p_options, NULL);
		return;
	}
#else
	if (!FileAccess::file_exists(handler_path)) {
		WARN_PRINT_ONCE(vformat("Sentry: Crash handler not found at \"%s\". Native crash reporting is disabled.", handler_path));
		sentry_options_set_backend(p_options, NULL);
		return;
	}
#endif // TOOLS_ENABLED

	sentry_options_set_handler_path(p_options, handler_path.utf8().get_data());
}

void _configure_crash_reporter(sentry_options_t *p_options, const String &p_database_path) {
	Ref<sentry::SentryCrashReporterOptions> reporter_opts = SENTRY_OPTIONS()->get_crash_reporter();
	if (!reporter_opts->get_enabled()) {
		return;
	}

	// The reporter shows a dialog, which needs a display.
	if (DisplayServer::get_singleton() == nullptr || DisplayServer::get_singleton()->get_name() == "headless") {
		sentry::logging::print_debug("Skipping crash reporter on headless display server.");
		return;
	}

	const String path = reporter_opts->get_path();
	if (path.is_empty()) {
		WARN_PRINT_ONCE("Sentry: Crash reporter is enabled, but its path is empty. Crashes will be sent without the reporter dialog.");
		return;
	}

	const String resolved_path = _resolve_crash_reporter_path(path);
#ifdef TOOLS_ENABLED
	const FileCheck check = editor::sdk_components::check_file(resolved_path.is_empty() ? path : resolved_path);
	if (!check.is_ok()) {
		_print_file_problem(check, "Crashes will be sent without the reporter dialog.");
		return;
	}
#endif // TOOLS_ENABLED
	if (resolved_path.is_empty()) {
		WARN_PRINT_ONCE(vformat("Sentry: Crash reporter not found at \"%s\". Crashes will be sent without the reporter dialog.", path));
		return;
	}

#ifdef LINUX_ENABLED
	sentry::util::ensure_unix_executable(resolved_path);
#endif

	const String logo_light_theme = reporter_opts->get_logo_light_theme();
	const String resolved_logo_light_theme = _resolve_crash_reporter_path(logo_light_theme);
	if (!logo_light_theme.is_empty() && resolved_logo_light_theme.is_empty()) {
		WARN_PRINT(vformat("Sentry: Crash reporter logo not found at \"%s\". The reporter will show its default logo.", logo_light_theme));
	}

	const String logo_dark_theme = reporter_opts->get_logo_dark_theme();
	const String resolved_logo_dark_theme = _resolve_crash_reporter_path(logo_dark_theme);
	if (!logo_dark_theme.is_empty() && resolved_logo_dark_theme.is_empty()) {
		WARN_PRINT(vformat("Sentry: Crash reporter logo not found at \"%s\". The reporter will show its default logo.", logo_dark_theme));
	}

	const Dictionary app_config = sentry::crash_reporter::make_app_config(reporter_opts, resolved_logo_light_theme, resolved_logo_dark_theme);
	sentry::crash_reporter::write_app_config(app_config, p_database_path);

	sentry::logging::print_debug("Using crash reporter: ", resolved_path);
	sentry_options_set_external_crash_reporter_path(p_options, resolved_path.utf8().get_data());
}

sentry_value_t _handle_before_send(sentry_value_t event, sentry_hint_t *hint, void *closure) {
	Ref<SentryEvent> event_obj = NativeEvent::wrap(event, false);
	Ref<SentryEvent> processed = sentry::process_event(event_obj);

	if (unlikely(processed.is_null())) {
		// Discard event.
		sentry_value_decref(event);
		return sentry_value_new_null();
	} else {
		return event;
	}
}

sentry_value_t _handle_before_send_transaction(sentry_value_t transaction, void *closure) {
	Ref<SentryEvent> transaction_obj = NativeEvent::wrap(transaction, false);
	Ref<SentryEvent> processed = sentry::process_transaction(transaction_obj);

	if (unlikely(processed.is_null())) {
		sentry_value_decref(transaction);
		return sentry_value_new_null();
	}
	return transaction;
}

sentry_value_t _handle_before_send_feedback(sentry_value_t p_feedback, sentry_hint_t *p_hint, void *p_user_data) {
	Ref<SentryEvent> event_obj = NativeEvent::wrap(p_feedback, false);
	Ref<SentryEvent> processed = sentry::process_feedback(event_obj);

	if (unlikely(processed.is_null())) {
		// Discard feedback.
		sentry_value_decref(p_feedback);
		return sentry_value_new_null();
	} else {
		return p_feedback;
	}
}

sentry_value_t _handle_before_send_log(sentry_value_t p_value, void *p_user_data) {
	Ref<NativeLog> log_obj = memnew(NativeLog(p_value));
	Ref<NativeLog> processed = sentry::process_log(log_obj);

	if (unlikely(processed.is_null())) {
		// Discard event.
		sentry_value_decref(p_value);
		return sentry_value_new_null();
	} else {
		return p_value;
	}
}

sentry_value_t _handle_before_send_metric(sentry_value_t p_value, void *p_user_data) {
	Ref<NativeMetric> metric_obj = memnew(NativeMetric(p_value));
	Ref<NativeMetric> processed = sentry::process_metric(metric_obj);

	if (unlikely(processed.is_null())) {
		// Discard metric.
		sentry_value_decref(p_value);
		return sentry_value_new_null();
	} else {
		return p_value;
	}
}

sentry_value_t _handle_on_crash(const sentry_ucontext_t *uctx, sentry_value_t event, sentry_hint_t *hint, void *closure) {
	Ref<SentryEvent> event_obj = NativeEvent::wrap(event, true);
	Ref<SentryEvent> processed = sentry::process_event(event_obj);

	if (unlikely(processed.is_null())) {
		// Discard event.
		sentry_value_decref(event);
		return sentry_value_new_null();
	} else {
		return event;
	}
}

inline bool _cstring_begins_with(const char *str, size_t str_len, const char *prefix, size_t prefix_len) {
	if (str_len < prefix_len) {
		return false;
	}
	return strncmp(str, prefix, prefix_len) == 0;
}

inline bool _cstring_ends_with(const char *str, size_t str_len, const char *suffix, size_t suffix_len) {
	if (str_len < suffix_len) {
		return false;
	}
	return strncmp(str + str_len - suffix_len, suffix, suffix_len) == 0;
}

void _log_native_message(sentry_level_t level, const char *message, va_list args, void *userdata) {
	char initial_buffer[512];
	va_list args_copy;
	va_copy(args_copy, args);

	int required = vsnprintf(initial_buffer, sizeof(initial_buffer), message, args);
	if (required < 0) {
		va_end(args_copy);
		ERR_FAIL_MSG("Sentry: Error fomatting message");
	}

	char *buffer = initial_buffer;
	if (required >= sizeof(initial_buffer)) {
		buffer = (char *)malloc(required + 1);
		if (buffer) {
			int new_required = vsnprintf(buffer, required + 1, message, args_copy);
			if (new_required < 0) {
				free(buffer);
				buffer = initial_buffer;
			}
		} else {
			buffer = initial_buffer;
		}
	}
	va_end(args_copy);

	bool accepted = true;

	// Filter out warnings about missing attachment files that may not exist in some scenarios.
	constexpr char warning_prefix[] = "failed to read envelope item from";
	constexpr size_t warning_prefix_len = sizeof(warning_prefix) - 1;
	if (_cstring_begins_with(buffer, required, warning_prefix, warning_prefix_len)) {
		constexpr char screenshot_suffix[] = "screenshot.jpg\"";
		constexpr size_t screenshot_len = sizeof(screenshot_suffix) - 1;
		constexpr char vh_suffix[] = "view-hierarchy.json\"";
		constexpr size_t vh_len = sizeof(vh_suffix) - 1;
		if (_cstring_ends_with(buffer, required, screenshot_suffix, screenshot_len) ||
				_cstring_ends_with(buffer, required, vh_suffix, vh_len)) {
			accepted = false;
		}
	}

	if (accepted) {
		sentry::logging::print(sentry::native::native_to_level(level), String(buffer));
	}

	if (buffer != initial_buffer) {
		free(buffer);
	}
}

inline String _uuid_as_string(sentry_uuid_t p_uuid) {
	char str[37];
	sentry_uuid_as_string(&p_uuid, str);
	return str;
}

inline sentry_level_t _log_level_to_native(sentry::LogLevel p_level) {
	switch (p_level) {
		case sentry::LogLevel::LOG_LEVEL_TRACE:
			return SENTRY_LEVEL_TRACE;
		case sentry::LogLevel::LOG_LEVEL_DEBUG:
			return SENTRY_LEVEL_DEBUG;
		case sentry::LogLevel::LOG_LEVEL_INFO:
			return SENTRY_LEVEL_INFO;
		case sentry::LogLevel::LOG_LEVEL_WARN:
			return SENTRY_LEVEL_WARNING;
		case sentry::LogLevel::LOG_LEVEL_ERROR:
			return SENTRY_LEVEL_ERROR;
		case sentry::LogLevel::LOG_LEVEL_FATAL:
			return SENTRY_LEVEL_FATAL;
		default: {
			ERR_PRINT("Sentry: Internal error: Unknown log level.");
			return SENTRY_LEVEL_INFO;
		}
	}
}

} // unnamed namespace

namespace sentry::native {

void NativeSDK::set_context(const String &p_key, const Dictionary &p_value) {
	ERR_FAIL_COND(p_key.is_empty());
	sentry_set_context(p_key.utf8().get_data(), sentry::native::variant_to_sentry_value(p_value));
}

void NativeSDK::remove_context(const String &p_key) {
	ERR_FAIL_COND(p_key.is_empty());
	sentry_remove_context(p_key.utf8().get_data());
}

void NativeSDK::set_tag(const String &p_key, const String &p_value) {
	ERR_FAIL_COND(p_key.is_empty());
	sentry_set_tag(p_key.utf8().get_data(), p_value.utf8().get_data());
}

void NativeSDK::set_tags(const Dictionary &p_tags) {
	sentry_set_tags(sentry::native::variant_to_sentry_value(p_tags));
}

void NativeSDK::remove_tag(const String &p_key) {
	ERR_FAIL_COND(p_key.is_empty());
	sentry_remove_tag(p_key.utf8().get_data());
}

void NativeSDK::set_user(const Ref<SentryUser> &p_user) {
	sentry_set_user(user_to_sentry_value(p_user));
}

void NativeSDK::remove_user() {
	sentry_remove_user();
}

SentryBreadcrumbImpl *NativeSDK::create_breadcrumb() {
	return memnew(NativeBreadcrumb);
}

void NativeSDK::add_breadcrumb(const Ref<SentryBreadcrumb> &p_breadcrumb) {
	NativeBreadcrumb *crumb = Castable::cast_to<NativeBreadcrumb>(p_breadcrumb->get_implementation());
	ERR_FAIL_NULL(crumb);
	sentry_value_t native_crumb = crumb->get_native_breadcrumb();
	sentry_value_incref(native_crumb); // give ownership to native
	sentry_add_breadcrumb(native_crumb);
}

void NativeSDK::capture_log(const Ref<SentryScope> &p_scope, LogLevel p_level, const String &p_body, const Dictionary &p_attributes) {
	if (p_body.is_empty()) {
		return;
	}

	ERR_FAIL_COND(p_scope.is_null());
	NativeScope *native_scope = static_cast<NativeScope *>(p_scope->get_implementation());

	sentry_scope_capture_log(native_scope->get_native_scope(), _log_level_to_native(p_level),
			p_body.utf8().get_data(), dictionary_to_attributes(p_attributes));
}

String NativeSDK::get_last_event_id() {
	MutexLock lock(_last_uuid_mutex);
	return _uuid_as_string(last_uuid);
}

SentryEventImpl *NativeSDK::create_event() {
	return memnew(NativeEvent);
}

String NativeSDK::capture_event(const Ref<SentryScope> &p_scope, const Ref<SentryEvent> &p_event) {
	ERR_FAIL_COND_V_MSG(p_event.is_null(), _uuid_as_string(sentry_uuid_nil()), "Sentry: Can't capture event - event object is null.");

	ERR_FAIL_COND_V(p_scope.is_null(), _uuid_as_string(sentry_uuid_nil()));
	NativeScope *native_scope = static_cast<NativeScope *>(p_scope->get_implementation());

	NativeEvent *native_event = Castable::cast_to<NativeEvent>(p_event->get_implementation());
	ERR_FAIL_NULL_V(native_event, _uuid_as_string(sentry_uuid_nil()));
	sentry_value_t event = native_event->get_native_value();
	sentry_value_incref(event); // Keep ownership.

	sentry_uuid_t uuid = sentry_scope_capture_event(native_scope->get_native_scope(), event, nullptr);

	{
		MutexLock lock(_last_uuid_mutex);
		last_uuid = uuid;
	}

	return _uuid_as_string(uuid);
}

void NativeSDK::capture_feedback(const Ref<SentryScope> &p_scope, const Ref<SentryFeedback> &p_feedback) {
	ERR_FAIL_COND_MSG(p_feedback.is_null(), "Sentry: Can't capture feedback - feedback object is null.");
	ERR_FAIL_COND_MSG(p_feedback->get_message().is_empty(), "Sentry: Can't capture feedback - feedback message is empty.");

	ERR_FAIL_COND(p_scope.is_null());
	NativeScope *native_scope = static_cast<NativeScope *>(p_scope->get_implementation());

	sentry_value_t feedback = sentry_value_new_object();

	sentry_value_set_by_key(feedback, "message",
			sentry_value_new_string(p_feedback->get_message().utf8().get_data()));

	if (!p_feedback->get_contact_email().is_empty()) {
		sentry_value_set_by_key(feedback, "contact_email",
				sentry_value_new_string(p_feedback->get_contact_email().utf8().get_data()));
	}
	if (!p_feedback->get_name().is_empty()) {
		sentry_value_set_by_key(feedback, "name",
				sentry_value_new_string(p_feedback->get_name().utf8().get_data()));
	}
	if (!p_feedback->get_associated_event_id().is_empty()) {
		sentry_value_set_by_key(feedback, "associated_event_id",
				sentry_value_new_string(p_feedback->get_associated_event_id().ascii().get_data()));
	}

	sentry_scope_capture_feedback(native_scope->get_native_scope(), feedback, nullptr);
}

void NativeSDK::add_attachment(const Ref<SentryAttachment> &p_attachment) {
	ERR_FAIL_COND_MSG(p_attachment.is_null(), "Sentry: Can't add null attachment.");
	ERR_FAIL_NULL(ProjectSettings::get_singleton());

	sentry_value_t native_attachment = sentry_value_new_null();

	if (!p_attachment->get_path().is_empty()) {
		// File attachment
		String absolute_path = p_attachment->get_globalized_path();

		sentry::logging::print_debug(vformat("attaching file: %s", absolute_path));

		native_attachment = sentry_attachment_from_file(absolute_path.utf8().get_data());
		ERR_FAIL_COND_MSG(sentry_value_is_null(native_attachment), vformat("Sentry: Failed to create file attachment: %s", absolute_path));

		if (!p_attachment->get_filename().is_empty()) {
			sentry_attachment_set_filename(native_attachment, p_attachment->get_filename().utf8().get_data());
		}
	} else {
		// Bytes attachment
		ERR_FAIL_COND_MSG(p_attachment->get_filename().is_empty(), "Sentry: Can't add bytes attachment without filename.");
		PackedByteArray bytes = p_attachment->get_bytes();

		sentry::logging::print_debug(vformat("attaching bytes with filename: %s", p_attachment->get_filename()));

		native_attachment = sentry_attachment_from_bytes(
				reinterpret_cast<const char *>(bytes.ptr()),
				bytes.size(),
				p_attachment->get_filename().utf8().get_data());
		ERR_FAIL_COND_MSG(sentry_value_is_null(native_attachment), vformat("Sentry: Failed to create bytes attachment with filename: %s", p_attachment->get_filename()));
	}

	if (!p_attachment->get_content_type().is_empty()) {
		sentry_attachment_set_content_type(native_attachment,
				p_attachment->get_content_type().utf8().get_data());
	}

	sentry_uuid_t uuid = sentry_add_attachment(native_attachment);
	ERR_FAIL_COND_MSG(sentry_uuid_is_nil(&uuid), vformat("Sentry: Failed to add attachment: %s", p_attachment->get_path().is_empty() ? p_attachment->get_filename() : p_attachment->get_globalized_path()));
	user_attachments.push_back(uuid);
}

void NativeSDK::clear_attachments() {
	for (sentry_uuid_t uuid : user_attachments) {
		sentry_remove_attachment(uuid);
	}
	user_attachments.clear();
}

void NativeSDK::metrics_add_count(const Ref<SentryScope> &p_scope, const String &p_name, int64_t p_value, const Dictionary &p_attributes) {
	ERR_FAIL_COND(p_scope.is_null());
	NativeScope *native_scope = static_cast<NativeScope *>(p_scope->get_implementation());

	sentry_scope_capture_metric(native_scope->get_native_scope(), SENTRY_METRIC_COUNT,
			p_name.utf8().get_data(), sentry_value_new_int64(p_value), nullptr,
			dictionary_to_attributes(p_attributes));
}

void NativeSDK::metrics_add_gauge(const Ref<SentryScope> &p_scope, const String &p_name, double p_value, const String &p_unit, const Dictionary &p_attributes) {
	ERR_FAIL_COND(p_scope.is_null());
	NativeScope *native_scope = static_cast<NativeScope *>(p_scope->get_implementation());

	sentry_scope_capture_metric(native_scope->get_native_scope(), SENTRY_METRIC_GAUGE,
			p_name.utf8().get_data(), sentry_value_new_double(p_value),
			p_unit.utf8().get_data(), dictionary_to_attributes(p_attributes));
}

void NativeSDK::metrics_add_distribution(const Ref<SentryScope> &p_scope, const String &p_name, double p_value, const String &p_unit, const Dictionary &p_attributes) {
	ERR_FAIL_COND(p_scope.is_null());
	NativeScope *native_scope = static_cast<NativeScope *>(p_scope->get_implementation());

	sentry_scope_capture_metric(native_scope->get_native_scope(), SENTRY_METRIC_DISTRIBUTION,
			p_name.utf8().get_data(), sentry_value_new_double(p_value),
			p_unit.utf8().get_data(), dictionary_to_attributes(p_attributes));
}

void NativeSDK::set_attribute(const String &p_name, const Variant &p_value) {
	sentry_set_attribute(p_name.utf8().get_data(), variant_to_attribute(p_value));
}

void NativeSDK::remove_attribute(const String &p_name) {
	sentry_remove_attribute(p_name.utf8().get_data());
}

SentryScopeImpl *NativeSDK::create_scope() {
	return memnew(NativeScope);
}

SentrySpanImpl *NativeSDK::create_span(const String &p_name, const Dictionary &p_attributes) {
	return NativeSpan::start_root(p_name, p_attributes);
}

void NativeSDK::set_trace(const String &p_trace_id, const String &p_parent_span_id) {
	ERR_FAIL_COND(p_trace_id.is_empty());
	if (p_parent_span_id.is_empty()) {
		sentry_set_trace(p_trace_id.utf8().get_data(), NULL);
	} else {
		sentry_set_trace(p_trace_id.utf8().get_data(), p_parent_span_id.utf8().get_data());
	}
}

void NativeSDK::init() {
	ERR_FAIL_NULL(OS::get_singleton());
	ERR_FAIL_NULL(ProjectSettings::get_singleton());

	sentry_options_t *options = sentry_options_new();

	sentry_options_set_dsn(options, SENTRY_OPTIONS()->get_dsn().utf8().get_data());
	const String db_path = OS::get_singleton()->get_user_data_dir() + "/sentry";
	sentry_options_set_database_path(options, db_path.utf8().get_data());
	sentry_options_set_debug(options, SENTRY_OPTIONS()->is_debug_enabled());
	sentry_options_set_release(options, SENTRY_OPTIONS()->get_release().utf8().get_data());
	sentry_options_set_dist(options, SENTRY_OPTIONS()->get_dist().utf8().get_data());
	sentry_options_set_environment(options, SENTRY_OPTIONS()->get_environment().utf8().get_data());
	sentry_options_set_sample_rate(options, SENTRY_OPTIONS()->get_sample_rate());
	sentry_options_set_traces_sample_rate(options, SENTRY_OPTIONS()->get_traces_sample_rate());
	sentry_options_set_propagate_traceparent(options, SENTRY_OPTIONS()->is_propagate_traceparent_enabled());
	if (!SENTRY_OPTIONS()->get_org_id().is_empty()) {
		sentry_options_set_org_id(options, SENTRY_OPTIONS()->get_org_id().utf8().get_data());
	}
	sentry_options_set_max_breadcrumbs(options, SENTRY_OPTIONS()->get_max_breadcrumbs());
	sentry_options_set_shutdown_timeout(options, SENTRY_OPTIONS()->get_shutdown_timeout_ms());
	sentry_options_set_auto_session_tracking(options, SENTRY_OPTIONS()->is_auto_session_tracking_enabled());
	sentry_options_set_sdk_name(options, "sentry.native.godot");
	sentry_options_set_logger_enabled_when_crashed(options, false);

#ifdef SENTRY_CRASH_BACKEND_NATIVE
	Ref<SentryNativeOptions> native = SENTRY_OPTIONS()->get_native();
	sentry_options_set_crash_reporting_mode(options, _to_native(native->get_crash_reporting_mode()));
	sentry_options_set_minidump_mode(options, _to_native(native->get_minidump_mode()));
	sentry_options_set_thread_stackwalk_mode(options, _to_native(native->get_thread_stackwalk_mode()));
	sentry_options_set_crash_upload_mode(options, _to_native(native->get_crash_upload_mode()));
#endif

	_configure_crash_handler(options);
	_configure_crash_reporter(options, db_path);

	CharString view_hierarchy_path;
	for (const Ref<SentryAttachment> &att : SENTRY_OPTIONS()->get_default_attachments()) {
		String absolute_path = att->get_globalized_path();
		sentry::logging::print_debug("adding attachment \"", absolute_path, "\"");
		if (absolute_path.ends_with(SENTRY_VIEW_HIERARCHY_FN)) {
			view_hierarchy_path = absolute_path.utf8();
		} else {
			sentry_options_add_attachment(options, absolute_path.utf8().get_data());
		}
	}

	sentry_options_set_logs_with_attributes(options, true);

	// Hooks.
	sentry_options_set_before_send(options, _handle_before_send, NULL);
	sentry_options_set_before_transaction(options, _handle_before_send_transaction, NULL);
	sentry_options_set_before_send_feedback(options, _handle_before_send_feedback, NULL);
	sentry_options_set_on_crash(options, _handle_on_crash, NULL);
	sentry_options_set_logger(options, _log_native_message, NULL);
	// The callback runs synchronously in sentry_init, so view_hierarchy_path outlives it.
	sentry_options_set_initial_scope(
			options, [](sentry_scope_t *p_scope, void *p_view_hierarchy_path) {
				sentry_scope_set_user(p_scope, user_to_sentry_value(SentryUser::create_default()));
				if (p_view_hierarchy_path) {
					sentry_value_t attachment = sentry_attachment_from_file(
							static_cast<const char *>(p_view_hierarchy_path));
					sentry_attachment_set_type(attachment, SENTRY_ATTACHMENT_TYPE_VIEW_HIERARCHY);
					sentry_scope_add_attachment(p_scope, attachment);
				}
			},
			view_hierarchy_path.length() > 0 ? const_cast<char *>(view_hierarchy_path.get_data()) : nullptr);

	const Callable &before_send_log = SENTRY_OPTIONS()->get_before_send_log();
	if (before_send_log.is_valid()) {
		sentry_options_set_before_send_log(options, _handle_before_send_log, NULL);
	}

	const Callable &before_send_metric = SENTRY_OPTIONS()->get_before_send_metric();
	if (before_send_metric.is_valid()) {
		sentry_options_set_before_send_metric(options, _handle_before_send_metric, NULL);
	}

#ifdef WINDOWS_ENABLED
	// Enable crashpad stack capture adjustment for Wine/Proton compatibility.
	// Under Wine, TEB stack bounds may be incorrect, causing oversized captures.
	const auto &platform_info = sentry::native::detect_platform();
	if (platform_info.is_wine) {
		sentry::logging::print_debug("Enabling Crashpad stack capture limit for Wine/Proton compatibility");
		sentry_options_set_crashpad_limit_stack_capture_to_sp(options, 1);
	}
#endif

	int err = sentry_init(options);

	if (!is_enabled()) {
		ERR_PRINT("Sentry: Failed to initialize native SDK. Error code: " + itos(err));
	}
}

void NativeSDK::start_session() {
	sentry_start_session();
}

void NativeSDK::end_session() {
	sentry_end_session();
}

void NativeSDK::close() {
	int err = sentry_close();
	user_attachments.clear();

	if (err != 0) {
		ERR_PRINT("Sentry: Failed to close native SDK cleanly. Error code: " + itos(err));
	}
}

bool NativeSDK::is_enabled() const {
	return sentry_is_enabled() != 0;
}

NativeSDK::NativeSDK() {
	last_uuid = sentry_uuid_nil();
}

NativeSDK::~NativeSDK() {
	if (is_enabled()) {
		close();
	}
}

} //namespace sentry::native
