#include "editor/sentry_editor_plugin.h"
#include "sentry/auto_metrics/sentry_auto_metrics.h"
#include "sentry/dotnet/dotnet_scope_observer.h"
#include "sentry/engine_lifecycle/engine_lifecycle.h"
#include "sentry/engine_lifecycle/sentry_scene_tree_watcher.h"
#include "sentry/integrations/godot_logger/sentry_godot_logger.h"
#include "sentry/processing/enrichment_processor.h"
#include "sentry/processing/screenshot_processor.h"
#include "sentry/processing/sentry_event_processor.h"
#include "sentry/processing/view_hierarchy_processor.h"
#include "sentry/runtime_config.h"
#include "sentry/sentry_attachment.h"
#include "sentry/sentry_bad_code.h"
#include "sentry/sentry_breadcrumb.h"
#include "sentry/sentry_event.h"
#include "sentry/sentry_feedback.h"
#include "sentry/sentry_http_request.h"
#include "sentry/sentry_log.h"
#include "sentry/sentry_logger.h"
#include "sentry/sentry_metric.h"
#include "sentry/sentry_metrics.h"
#include "sentry/sentry_options.h"
#include "sentry/sentry_scope.h"
#include "sentry/sentry_scope_observer.h"
#include "sentry/sentry_sdk.h"
#include "sentry/sentry_span.h"
#include "sentry/sentry_unit.h"
#include "sentry/sentry_user.h"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/window.hpp>

#ifdef SDK_NATIVE
#include "sentry/native/native_log.h"
#include "sentry/native/native_metric.h"
#endif // SDK_NATIVE

#ifdef SDK_ANDROID
#include "sentry/android/android_log.h"
#include "sentry/android/android_metric.h"
#include "sentry/android/android_sdk.h"
#endif // SDK_ANDROID

#ifdef SDK_COCOA
#include "sentry/cocoa/cocoa_log.h"
#include "sentry/cocoa/cocoa_metric.h"
#endif // SDK_COCOA

#ifdef SDK_JAVASCRIPT
#include "sentry/javascript/javascript_log.h"
#include "sentry/javascript/javascript_metric.h"
#include "sentry/javascript/javascript_sdk.h"
#endif

#ifdef TESTS_ENABLED
#include "cpp_test_runner.h"
#include <godot_cpp/variant/callable_method_pointer.hpp>
#endif

#ifdef TOOLS_ENABLED
#include "editor/sentry_editor_export_plugin_android.h"
#include "editor/sentry_editor_export_plugin_ios.h"
#include "editor/sentry_editor_export_plugin_macos.h"
#include "editor/sentry_editor_export_plugin_native.h"
#include "editor/sentry_editor_export_plugin_unix.h"
#include "editor/sentry_editor_export_plugin_web.h"
#include "editor/sentry_editor_plugin.h"
#include "editor/setup/sentry_setup_components_page.h"
#include "editor/setup/sentry_setup_connect_page.h"
#include "editor/setup/sentry_setup_dialog.h"
#include "editor/setup/sentry_setup_features_page.h"
#include "editor/setup/sentry_setup_finish_page.h"
#include "editor/setup/sentry_setup_welcome_page.h"
#include <godot_cpp/classes/editor_plugin_registration.hpp>
#endif // TOOLS_ENABLED

using namespace godot;
using namespace sentry;

void register_runtime_classes() {
	GDREGISTER_CLASS(SentryLoggerLimits);
	GDREGISTER_CLASS(SentryAndroidOptions);
	GDREGISTER_CLASS(SentryNativeOptions);
	GDREGISTER_CLASS(SentryCrashReporterOptions);
	GDREGISTER_CLASS(SentryAppleOptions);
	GDREGISTER_CLASS(SentryWebOptions);
	GDREGISTER_CLASS(SentryAutoMetricsOptions);
	GDREGISTER_CLASS(SentryGodotLoggerOptions);
	GDREGISTER_CLASS(SentryReplayOptions);
	GDREGISTER_CLASS(SentryExperimentalOptions);
	GDREGISTER_CLASS(SentryOptions);
	GDREGISTER_INTERNAL_CLASS(RuntimeConfig);
	GDREGISTER_INTERNAL_CLASS(SentryAutoMetrics);
	GDREGISTER_CLASS(SentryUser);
	GDREGISTER_CLASS(SentryTimestamp);
	GDREGISTER_CLASS(SentryLogger);
	GDREGISTER_CLASS(SentryMetrics);
	GDREGISTER_CLASS(SentryBadCode);
	GDREGISTER_CLASS(SentryUnit);
	GDREGISTER_CLASS(SentryFeedback);
	GDREGISTER_CLASS(SentryHTTPRequest);
	GDREGISTER_ABSTRACT_CLASS(SentrySpan);
	GDREGISTER_CLASS(SentrySDK);
	GDREGISTER_ABSTRACT_CLASS(SentryAttachment);
	GDREGISTER_CLASS(SentryEvent);
	GDREGISTER_CLASS(SentryBreadcrumb);
	GDREGISTER_ABSTRACT_CLASS(SentryLog);
	GDREGISTER_ABSTRACT_CLASS(SentryMetric);
	GDREGISTER_ABSTRACT_CLASS(SentryScope);
	GDREGISTER_INTERNAL_CLASS(SentryEventProcessor);
	GDREGISTER_INTERNAL_CLASS(EnrichmentProcessor);
	GDREGISTER_INTERNAL_CLASS(ScreenshotProcessor);
	GDREGISTER_INTERNAL_CLASS(ViewHierarchyProcessor);
	GDREGISTER_INTERNAL_CLASS(logging::SentryGodotLogger);
	GDREGISTER_INTERNAL_CLASS(SentryScopeObserver);
	GDREGISTER_INTERNAL_CLASS(sentry::dotnet::DotnetScopeObserver);
	GDREGISTER_INTERNAL_CLASS(sentry::engine_lifecycle::SentrySceneTreeWatcher);

#ifdef SDK_NATIVE
	GDREGISTER_INTERNAL_CLASS(native::NativeLog);
	GDREGISTER_INTERNAL_CLASS(native::NativeMetric);
#endif

#ifdef SDK_ANDROID
	GDREGISTER_INTERNAL_CLASS(android::AndroidLog);
	GDREGISTER_INTERNAL_CLASS(android::AndroidMetric);
	GDREGISTER_INTERNAL_CLASS(android::SentryAndroidBeforeSendHandler);
	GDREGISTER_INTERNAL_CLASS(android::SentryAndroidBeforeSendTransactionHandler);
	GDREGISTER_INTERNAL_CLASS(android::SentryAndroidBeforeSendFeedbackHandler);
	GDREGISTER_INTERNAL_CLASS(android::SentryAndroidBeforeSendLogHandler);
	GDREGISTER_INTERNAL_CLASS(android::SentryAndroidBeforeSendMetricHandler);
#endif

#ifdef SDK_COCOA
	GDREGISTER_INTERNAL_CLASS(cocoa::CocoaLog);
	GDREGISTER_INTERNAL_CLASS(cocoa::CocoaMetric);
#endif

#ifdef SDK_JAVASCRIPT
	GDREGISTER_INTERNAL_CLASS(javascript::JavaScriptLog);
	GDREGISTER_INTERNAL_CLASS(javascript::JavaScriptMetric);
#endif
}

void register_editor_classes() {
#ifdef TOOLS_ENABLED
	GDREGISTER_INTERNAL_CLASS(SentryEditorExportPluginAndroid);
	GDREGISTER_INTERNAL_CLASS(SentryEditorExportPluginWeb);
	GDREGISTER_INTERNAL_CLASS(SentryEditorExportPluginIOS);
	GDREGISTER_INTERNAL_CLASS(SentryEditorExportPluginMacOS);
	GDREGISTER_INTERNAL_CLASS(SentryEditorExportPluginNative);
	GDREGISTER_INTERNAL_CLASS(SentryComponentInstallJob);
	GDREGISTER_INTERNAL_CLASS(SentryComponentInstaller);
	GDREGISTER_INTERNAL_CLASS(SentryComponentList);
	GDREGISTER_INTERNAL_CLASS(SentryComponentManager);
	GDREGISTER_INTERNAL_CLASS(SentrySetupPage);
	GDREGISTER_INTERNAL_CLASS(SentrySetupWelcomePage);
	GDREGISTER_INTERNAL_CLASS(SentrySetupConnectPage);
	GDREGISTER_INTERNAL_CLASS(SentrySetupFeaturesPage);
	GDREGISTER_INTERNAL_CLASS(SentrySetupComponentsPage);
	GDREGISTER_INTERNAL_CLASS(SentrySetupFinishPage);
	GDREGISTER_INTERNAL_CLASS(SentrySetupDialog);
	GDREGISTER_INTERNAL_CLASS(SentryEditorPlugin);

#ifndef WINDOWS_ENABLED
	GDREGISTER_INTERNAL_CLASS(SentryEditorExportPluginUnix);
#endif // !WINDOWS_ENABLED

#endif // TOOLS_ENABLED
}

void initialize_module(ModuleInitializationLevel p_level) {
	if (p_level == MODULE_INITIALIZATION_LEVEL_CORE) {
	} else if (p_level == MODULE_INITIALIZATION_LEVEL_SERVERS) {
	} else if (p_level == MODULE_INITIALIZATION_LEVEL_SCENE) {
		register_runtime_classes();
		SentryUnit::create_singleton();
		SentrySDK::create_singleton();
#ifdef TESTS_ENABLED
		// If --test-sentry was passed, run the test session and exit.
		if (sentry::tests::should_run_cpp_tests()) {
			// Defer until GodotSharp loads - .NET tests need the managed runtime.
			callable_mp_static(sentry::tests::run_cpp_tests_and_exit).call_deferred();
		}
#endif
		SentrySDK::get_singleton()->prepare_and_auto_initialize();
	} else if (p_level == MODULE_INITIALIZATION_LEVEL_EDITOR) {
#ifdef TOOLS_ENABLED
		register_editor_classes();
		EditorPlugins::add_by_type<SentryEditorPlugin>();
#endif // TOOLS_ENABLED
	}
}

void uninitialize_module(ModuleInitializationLevel p_level) {
	if (p_level == MODULE_INITIALIZATION_LEVEL_SCENE) {
		SentrySDK::destroy_singleton();
		SentryUnit::destroy_singleton();
		engine_lifecycle::notify_module_terminating();
	}
}

extern "C" {
// Initialization.
GDExtensionBool GDE_EXPORT sentry_gdextension_init(GDExtensionInterfaceGetProcAddress p_get_proc_address, const GDExtensionClassLibraryPtr p_library, GDExtensionInitialization *r_initialization) {
	godot::GDExtensionBinding::InitObject init_obj(p_get_proc_address, p_library, r_initialization);

	init_obj.register_initializer(initialize_module);
	init_obj.register_terminator(uninitialize_module);
	init_obj.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);

	return init_obj.init();
}
}
