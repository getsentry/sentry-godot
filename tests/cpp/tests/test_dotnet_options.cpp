// Integration tests verifying that option values survive the native-.net-native roundtrip with the interop structs.

#if defined(TESTS_ENABLED)

#include "cpp_test_helpers.h"
#include "dotnet_test_support.h"

#include "sentry/dotnet/csharp_interop.h"
#include "sentry/sentry_options.h"
#include "sentry/sentry_sdk.h"

#include <godot_cpp/classes/class_db_singleton.hpp>
#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/classes/reg_ex.hpp>
#include <godot_cpp/classes/reg_ex_match.hpp>
#include <godot_cpp/templates/hash_set.hpp>
#include <godot_cpp/templates/local_vector.hpp>
#include <godot_cpp/variant/callable_method_pointer.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include <string>

using namespace godot;
using namespace sentry;

using sentry::tests::InitFixture;

namespace {

struct OptionCase {
	// Project setting used by the native layer as the option's initial value.
	String setting;

	// Indexed property path on SentryOptions, using ':' for nested sub-objects.
	const char *property;

	// Option value written to the setting, expected to arrive on the managed side.
	Variant from_native;

	// Option value written back by the managed init callback, expected to arrive on the native side.
	Variant from_managed;
};

// Returns the property paths of scalar options on p_object and its nested option objects.
PackedStringArray _get_option_paths(Object *p_object, const String &p_prefix = String()) {
	PackedStringArray paths;
	const TypedArray<Dictionary> properties = ClassDBSingleton::get_singleton()->class_get_property_list(p_object->get_class(), true);
	for (int i = 0; i < properties.size(); i++) {
		const Dictionary property = properties[i];
		const String name = property["name"];
		const Variant::Type type = static_cast<Variant::Type>(property["type"].operator int64_t());
		if (type == Variant::OBJECT) {
			Object *nested = p_object->get(name);
			if (nested != nullptr) {
				paths.append_array(_get_option_paths(nested, p_prefix + name + ":"));
			}
		} else if (type != Variant::CALLABLE) {
			paths.push_back(p_prefix + name);
		}
	}
	return paths;
}

void _configure_trace_propagation_targets(const Ref<SentryOptions> &p_options, const Array &p_targets) {
	p_options->set_trace_propagation_targets(p_targets);
}

} // unnamed namespace

TEST_SUITE("[.NET] Options interop") {
	TEST_CASE("Options crossing the interop boundary") {
		// To cover a new option: add a row here, then report it from InitWithInteropOptions()
		// in DotnetTestHarness.cs, keyed by the property path.
		// The two value columns must differ from each other, and "from native" must differ from the
		// option's C# default, or the managed side reports a value that never crossed and the row passes.
		using Strings = PackedStringArray;
		const LocalVector<OptionCase> cases = {
			// clang-format off
			// project setting                                                 property                                        from native                     from managed
			{ "sentry/options/dsn",                                            "dsn",                                          "https://aaa111@127.0.0.1/11",  "https://bbb222@127.0.0.1/22" },
			{ "sentry/options/release",                                        "release",                                      "interop-native-release@1.1.1", "interop-managed-release@2.2.2" },
			{ "sentry/options/dist",                                           "dist",                                         "interop-native-dist",          "interop-managed-dist" },
			{ "sentry/options/environment",                                    "environment",                                  "interop-native-env",           "interop-managed-env" },
			{ "sentry/options/debug_printing",                                 "debug",                                        true,                           false },
			{ "sentry/options/diagnostic_level",                               "diagnostic_level",                             LEVEL_WARNING,                  LEVEL_ERROR },
			{ "sentry/options/sample_rate",                                    "sample_rate",                                  0.5,                            0.75 },
			{ "sentry/options/tracing/traces_sample_rate",                     "traces_sample_rate",                           0.6,                            0.8 },
			{ "sentry/options/tracing/trace_propagation_targets",              "trace_propagation_targets",                    Strings({ "aaa", "bbb" }),      Array({ "ccc", "ddd" }) },
			{ "sentry/options/tracing/propagate_traceparent",                  "propagate_traceparent",                        true,                           false },
			{ "sentry/options/tracing/org_id",                                 "org_id",                                       "111",                          "222" },
			{ "sentry/options/auto_session_tracking",                          "auto_session_tracking",                        true,                           false },
			{ "sentry/options/session_tracking_interval_ms",                  "session_tracking_interval_ms",                  15000,                          45000 },
			{ "sentry/options/max_breadcrumbs",                                "max_breadcrumbs",                              11,                             22 },
			{ "sentry/options/shutdown_timeout_ms",                            "shutdown_timeout_ms",                          1100,                           2200 },
			{ "sentry/options/send_default_pii",                               "send_default_pii",                             true,                           false },
			{ "sentry/options/attach_log",                                     "attach_log",                                   false,                          true },
			{ "sentry/options/attach_scene_tree",                              "attach_scene_tree",                            true,                           false },
			{ "sentry/experimental/attach_screenshot",                         "attach_screenshot",                            true,                           false },
			{ "sentry/experimental/screenshot_level",                          "screenshot_level",                             LEVEL_ERROR,                    LEVEL_WARNING },
			{ "sentry/options/app_hang/tracking",                              "enable_app_hang_tracking",                     false,                          true },
			{ "sentry/options/app_hang/timeout_ms",                            "app_hang_timeout_ms",                          1200,                           2300 },
			{ "sentry/auto_metrics/frame_metrics/enabled",                     "auto_metrics:enable_frame_metrics",            true,                           false },
			{ "sentry/auto_metrics/frame_metrics/interval_sec",                "auto_metrics:frame_metrics_interval_sec",       1.5,                            2.0 },
			{ "sentry/auto_metrics/rendering_metrics/enabled",                 "auto_metrics:enable_rendering_metrics",        true,                           false },
			{ "sentry/auto_metrics/rendering_metrics/interval_sec",            "auto_metrics:rendering_metrics_interval_sec",   2.5,                            3.0 },
			{ "sentry/auto_metrics/memory_metrics/enabled",                    "auto_metrics:enable_memory_metrics",           true,                           false },
			{ "sentry/auto_metrics/memory_metrics/interval_sec",               "auto_metrics:memory_metrics_interval_sec",      30.0,                           45.0 },
			{ "sentry/auto_metrics/network_metrics/enabled",                   "auto_metrics:enable_network_metrics",          true,                           false },
			{ "sentry/auto_metrics/network_metrics/interval_sec",              "auto_metrics:network_metrics_interval_sec",     12.5,                           15.0 },
			{ "sentry/experimental/session_replay/session_sample_rate",        "experimental:session_replay:session_sample_rate", 0.15,                        0.35 },
			{ "sentry/experimental/session_replay/on_error_sample_rate",       "experimental:session_replay:on_error_sample_rate", 0.25,                       0.45 },
			{ "sentry/experimental/session_replay/quality",                    "experimental:session_replay:quality",           SentryReplayOptions::QUALITY_LOW, SentryReplayOptions::QUALITY_HIGH },
			{ "sentry/godot_logger/enabled",                                   "godot_logger:enabled",                         false,                          true },
			{ "sentry/godot_logger/include_source_context",                    "godot_logger:include_source_context",          false,                          true },
			{ "sentry/godot_logger/include_variables",                         "godot_logger:include_variables",               true,                           false },
			{ "sentry/godot_logger/events",                                    "godot_logger:event_mask",                      MASK_ERROR | MASK_WARNING,      MASK_SCRIPT | MASK_SHADER },
			{ "sentry/godot_logger/breadcrumbs",                               "godot_logger:breadcrumb_mask",                 MASK_SCRIPT,                    MASK_WARNING },
			{ "sentry/godot_logger/logs",                                      "godot_logger:log_mask",                        MASK_SHADER,                    MASK_ERROR },
			{ "sentry/godot_logger/limits/events_per_frame",                   "godot_logger:limits:events_per_frame",         11,                             21 },
			{ "sentry/godot_logger/limits/repeated_error_window_ms",           "godot_logger:limits:repeated_error_window_ms", 1101,                           2201 },
			{ "sentry/godot_logger/limits/throttle_events",                    "godot_logger:limits:throttle_events",          12,                             22 },
			{ "sentry/godot_logger/limits/throttle_window_ms",                 "godot_logger:limits:throttle_window_ms",       1102,                           2202 },
			{ "sentry/native/native_crash_backend/crash_reporting_mode",       "native:crash_reporting_mode",                  SentryNativeOptions::CRASH_REPORTING_MODE_MINIDUMP, SentryNativeOptions::CRASH_REPORTING_MODE_NATIVE },
			{ "sentry/native/native_crash_backend/minidump_mode",              "native:minidump_mode",                         SentryNativeOptions::MINIDUMP_MODE_STACK_ONLY, SentryNativeOptions::MINIDUMP_MODE_FULL },
			{ "sentry/native/native_crash_backend/thread_stackwalk_mode",      "native:thread_stackwalk_mode",                 SentryNativeOptions::THREAD_STACKWALK_MODE_CRASHED_ONLY, SentryNativeOptions::THREAD_STACKWALK_MODE_ALL },
			{ "sentry/native/native_crash_backend/crash_upload_mode",          "native:crash_upload_mode",                     SentryNativeOptions::CRASH_UPLOAD_MODE_ASYNC, SentryNativeOptions::CRASH_UPLOAD_MODE_SYNC },
			{ "sentry/android/application_not_responding/enable_detection",    "android:enable_anr_detection",                 false,                          true },
			{ "sentry/android/application_not_responding/timeout_interval_ms", "android:anr_timeout_interval_ms",              1300,                           2400 },
			{ "sentry/android/application_not_responding/attach_thread_dump",  "android:attach_anr_thread_dump",               true,                           false },
			{ "sentry/apple/metrickit/enabled",                                "apple:enable_metrickit",                       true,                           false },
			{ "sentry/crash_reporter/enabled",                                 "crash_reporter:enabled",                       true,                           false },
#if defined(LINUX_ENABLED) || defined(WINDOWS_ENABLED)
			{ SentryCrashReporterOptions::get_current_path_setting(),          "crash_reporter:path",                          "interop-native-reporter",      "interop-managed-reporter" },
#endif
			{ "sentry/crash_reporter/appearance/window_title",                 "crash_reporter:window_title",                  "interop-native-title",         "interop-managed-title" },
			{ "sentry/crash_reporter/appearance/header_text",                  "crash_reporter:header_text",                   "interop-native-header",        "interop-managed-header" },
			{ "sentry/crash_reporter/appearance/header_description",           "crash_reporter:header_description",            "interop-native-description",   "interop-managed-description" },
			{ "sentry/crash_reporter/appearance/submit_button_label",          "crash_reporter:submit_button_label",           "interop-native-submit",        "interop-managed-submit" },
			{ "sentry/crash_reporter/appearance/cancel_button_label",          "crash_reporter:cancel_button_label",           "interop-native-cancel",        "interop-managed-cancel" },
			{ "sentry/crash_reporter/appearance/accent_color",                 "crash_reporter:accent_color",                  Color::hex(0xFF8000FF),         Color::hex(0x224466FF) },
			{ "sentry/crash_reporter/appearance/logo_light_theme",             "crash_reporter:logo_light_theme",              "interop-native-light.png",     "interop-managed-light.png" },
			{ "sentry/crash_reporter/appearance/logo_dark_theme",              "crash_reporter:logo_dark_theme",               "interop-native-dark.png",      "interop-managed-dark.png" },
			{ "sentry/crash_reporter/appearance/window_closable",              "crash_reporter:window_closable",               false,                          true },
			{ "sentry/crash_reporter/appearance/views",                        "crash_reporter:views",                         Array({ 7, 0 }),                Array({ 8, 1 }) },
			// clang-format on
		};

		SUBCASE("Every scalar option is either crossed or deliberately left out") {
			// Strict options inventory: any new SentryOptions property must be
			// added to the crossing cases or deliberately listed as not crossing.
			HashSet<String> crossed;
			for (const OptionCase &option : cases) {
				crossed.insert(option.property);
			}
			// Glob patterns of option paths that deliberately don't cross managed boundary.
			const PackedStringArray exempt_patterns = {
#if !defined(LINUX_ENABLED) && !defined(WINDOWS_ENABLED)
				// The SDK reads the crash reporter path setting only on Linux and Windows.
				"crash_reporter:path",
#endif
				// Web options are not synced because Godot does not support .NET on Web platform.
				"web:*",
				// Only affects the JavaScript SDK on Web.
				"trace_lifecycle",
			};
			const auto is_exempt = [&exempt_patterns](const String &p_path) {
				for (const String &pattern : exempt_patterns) {
					if (p_path.match(pattern)) {
						return true;
					}
				}
				return false;
			};

			Ref<SentryOptions> options;
			options.instantiate();
			for (const String &path : _get_option_paths(options.ptr())) {
				INFO(std::string(path.utf8().get_data()));
				CHECK((crossed.has(path) || is_exempt(path)));
			}
		}

		SUBCASE("Every option survives the crossing in both directions") {
			if (!sentry::dotnet::godot_supports_dotnet()) {
				MESSAGE("Skipping: managed runtime unavailable (non-mono Godot build).");
				return;
			}

			Dictionary saved;
			for (const OptionCase &option : cases) {
				saved[option.setting] = ProjectSettings::get_singleton()->get_setting(option.setting);
				ProjectSettings::get_singleton()->set_setting(option.setting, option.from_native);
			}
			{
				InitFixture fixture("InitWithInteropOptions"); // inits the SDK, closes at scope exit
				Object *harness = fixture.get_harness();
				CHECK(harness != nullptr);
				CHECK(sentry::dotnet::is_managed_layer_registered());

				if (harness != nullptr) {
					const Dictionary received = harness->call("GetReceivedOptions");
					const Ref<SentryOptions> options = SENTRY_OPTIONS();
					for (const OptionCase &option : cases) {
						INFO(std::string(option.property));
						CHECK(received[option.property] == option.from_native);
						CHECK(options->get_indexed(option.property) == option.from_managed);
					}
				}
			}

			for (const OptionCase &option : cases) {
				ProjectSettings::get_singleton()->set_setting(option.setting, saved[option.setting]);
			}
		}

		SUBCASE("Native regex propagation targets survive the managed roundtrip") {
			if (!sentry::dotnet::godot_supports_dotnet()) {
				MESSAGE("Skipping: managed runtime unavailable (non-mono Godot build).");
				return;
			}

			Object *harness = sentry::tests::get_dotnet_harness();
			REQUIRED_CHECK(harness != nullptr);
			Ref<RegEx> configured_regex;
			configured_regex.instantiate();
			REQUIRED_CHECK(configured_regex->compile("api\\.example\\.com") == OK);
			const Array configured_targets({ "literal.example.com", configured_regex });
			SentrySDK::get_singleton()->init(callable_mp_static(&_configure_trace_propagation_targets).bind(configured_targets));
			const PackedStringArray targets = harness->call("GetCurrentTracePropagationTargets");
			CHECK(targets == PackedStringArray({ "string:literal.example.com", "regex:api\\.example\\.com" }));
			const Array native_targets = SENTRY_OPTIONS()->get_trace_propagation_targets();
			CHECK(native_targets.size() == 2);
			if (native_targets.size() == 2) {
				CHECK(native_targets[0] == Variant("literal.example.com"));
				const Ref<RegEx> regex = native_targets[1];
				CHECK(regex.is_valid());
				if (regex.is_valid()) {
					CHECK(regex->get_pattern() == "api\\.example\\.com");
				}
			}
			SentrySDK::get_singleton()->close();
		}

		SUBCASE("Managed regex propagation targets retain their type and matching behavior in native") {
			if (!sentry::dotnet::godot_supports_dotnet()) {
				MESSAGE("Skipping: managed runtime unavailable (non-mono Godot build).");
				return;
			}

			InitFixture fixture("InitWithRegexTracePropagationTargets");
			REQUIRED_CHECK(fixture.get_harness() != nullptr);
			const Array targets = SENTRY_OPTIONS()->get_trace_propagation_targets();
			REQUIRED_CHECK(targets.size() == 3);
			CHECK(targets[0] == Variant("^literal\\.example\\.com$"));
			const Ref<RegEx> regex = targets[1];
			REQUIRED_CHECK(regex.is_valid());
			CHECK(regex->get_pattern() == String::utf8("^https://api\\.example\\.com/żółw$"));
			CHECK(regex->search(String::utf8("https://api.example.com/żółw")).is_valid());
			CHECK(regex->search(String::utf8("https://apiXexample.com/żółw")).is_null());
			const Ref<RegEx> empty_regex = targets[2];
			REQUIRED_CHECK(empty_regex.is_valid());
			CHECK(empty_regex->is_valid());
			CHECK(empty_regex->get_pattern().is_empty());
		}

		SUBCASE("Managed propagation targets can be cleared") {
			if (!sentry::dotnet::godot_supports_dotnet()) {
				MESSAGE("Skipping: managed runtime unavailable (non-mono Godot build).");
				return;
			}

			InitFixture fixture("InitWithEmptyTracePropagationTargets");
			REQUIRED_CHECK(fixture.get_harness() != nullptr);
			CHECK(SENTRY_OPTIONS()->get_trace_propagation_targets().is_empty());
		}
	}
}

#endif // TESTS_ENABLED
