#include "sentry_editor_export_plugin_native.h"

#ifdef TOOLS_ENABLED

#include "editor/sdk_components/component_state.h"
#include "sentry/sentry_options.h"
#include "sentry/util/file_permissions.h"

#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/editor_export_preset.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/classes/resource_uid.hpp>

#include <initializer_list>

using editor::sdk_components::Component;
using editor::sdk_components::FileCheck;
using sentry::SentryCrashReporterOptions;

namespace {

constexpr const char *BACKEND_OPTION = "sentry/crash_backend";
constexpr const char *FEATURE_TAG_NATIVE = "sentry_crash_backend_native";
constexpr const char *FEATURE_TAG_CRASHPAD = "sentry_crash_backend_crashpad";

} // namespace

String SentryEditorExportPluginNative::_get_name() const {
	return "SentryEditorExportPluginNative";
}

bool SentryEditorExportPluginNative::_supports_platform(const Ref<EditorExportPlatform> &p_platform) const {
	return p_platform->get_os_name() == "Linux" || p_platform->get_os_name() == "Windows";
}

TypedArray<Dictionary> SentryEditorExportPluginNative::_get_export_options(const Ref<EditorExportPlatform> &p_platform) const {
	Dictionary option;
	option["option"] = Dictionary(PropertyInfo(Variant::INT, BACKEND_OPTION, PROPERTY_HINT_ENUM, "Auto:0,Native:1,Crashpad:2"));
	option["default_value"] = static_cast<int>(CrashBackend::AUTO);
	TypedArray<Dictionary> options;
	options.push_back(option);
	return options;
}

SentryEditorExportPluginNative::CrashBackend SentryEditorExportPluginNative::_resolve_crash_backend() const {
	// Export option takes precedence over preset feature tags.
	Variant option = get_option(BACKEND_OPTION);
	CrashBackend backend = option.get_type() == Variant::NIL ? CrashBackend::AUTO : static_cast<CrashBackend>(int(option));
	if (backend == CrashBackend::NATIVE || backend == CrashBackend::CRASHPAD) {
		return backend;
	}

	// Export preset feature tags take precedence over the SDK default.
	Ref<EditorExportPreset> preset = get_export_preset();
	if (preset.is_valid()) {
		PackedStringArray features = preset->get_custom_features().split(",", false);
		for (int i = 0; i < features.size(); i++) {
			features[i] = features[i].strip_edges();
		}
		if (features.has(FEATURE_TAG_CRASHPAD)) {
			return CrashBackend::CRASHPAD;
		}
		if (features.has(FEATURE_TAG_NATIVE)) {
			return CrashBackend::NATIVE;
		}
	}

	return DEFAULT_BACKEND;
}

String SentryEditorExportPluginNative::_get_backend_dir(const String &p_platform, const String &p_arch, CrashBackend p_backend) {
	return vformat("res://addons/sentry/bin/%s/%s/%s", p_platform, p_arch,
			p_backend == CrashBackend::NATIVE ? "native" : "crashpad");
}

String SentryEditorExportPluginNative::_get_crash_handler_path(const String &p_platform, const String &p_arch, CrashBackend p_backend) {
	const String handler = vformat("%s%s",
			p_backend == CrashBackend::NATIVE ? "sentry-crash" : "crashpad_handler",
			p_platform == "windows" ? ".exe" : "");
	return _get_backend_dir(p_platform, p_arch, p_backend).path_join(handler);
}

String SentryEditorExportPluginNative::_get_crash_reporter_path(const String &p_platform, const String &p_arch, String &r_path_setting) const {
	Ref<EditorExportPreset> preset = get_export_preset();
	ERR_FAIL_COND_V(preset.is_null(), String());
	r_path_setting = SentryCrashReporterOptions::get_path_setting(p_platform, p_arch);
	// Architectures without a path setting have no reporter.
	return ProjectSettings::get_singleton()->has_setting(r_path_setting)
			? String(preset->get_project_setting(r_path_setting))
			: String();
}

bool SentryEditorExportPluginNative::_is_crash_reporter_enabled() const {
	Ref<EditorExportPreset> preset = get_export_preset();
	ERR_FAIL_COND_V(preset.is_null(), false);
	return preset->get_project_setting("sentry/crash_reporter/enabled").operator bool();
}

String SentryEditorExportPluginNative::_get_export_option_warning(const Ref<EditorExportPlatform> &p_platform, const String &p_option) const {
	if (p_option != BACKEND_OPTION) {
		return String();
	}

	const String platform = p_platform->get_os_name() == "Windows" ? "windows" : "linux";
	const String arch = get_option("binary_format/architecture");
	Vector<FileCheck> checks;
	checks.push_back(editor::sdk_components::check_file(_get_crash_handler_path(platform, arch, _resolve_crash_backend())));
	if (_is_crash_reporter_enabled()) {
		String path_setting;
		const String path = _get_crash_reporter_path(platform, arch, path_setting);
		if (!path.is_empty()) {
			checks.push_back(editor::sdk_components::check_file(path));
		}
	}

	PackedStringArray problems;
	Vector<Component> to_install;
	for (const FileCheck &check : checks) {
		if (check.is_ok()) {
			continue;
		}
		problems.push_back(check.describe());
		if (check.is_component_file()) {
			to_install.push_back(check.component);
		}
	}

	if (problems.is_empty()) {
		return String();
	}
	String warning = "Sentry: " + String(" ").join(problems);
	if (!to_install.is_empty()) {
		warning += " " + editor::sdk_components::make_install_hint(to_install);
	}
	return warning;
}

PackedStringArray SentryEditorExportPluginNative::_get_export_features(const Ref<EditorExportPlatform> &p_platform, bool p_debug) const {
	PackedStringArray features;
	if (_supports_platform(p_platform)) {
		features.push_back(_resolve_crash_backend() == CrashBackend::NATIVE ? FEATURE_TAG_NATIVE : FEATURE_TAG_CRASHPAD);
	}
	return features;
}

void SentryEditorExportPluginNative::_export_begin(const PackedStringArray &p_features, bool p_is_debug, const String &p_path, uint32_t p_flags) {
	_export_path = p_path;
	_exported_reporter = String();
	_exported_logos.clear();
}

void SentryEditorExportPluginNative::_export_end() {
	// Godot copies shared objects without execute bits.
	if (!_exported_reporter.is_empty()) {
		sentry::util::ensure_unix_executable(_export_path.get_base_dir().path_join(_exported_reporter));
	}

	for (const String &logo : _exported_logos) {
		const String source = ProjectSettings::get_singleton()->globalize_path(logo);
		const String target = _export_path.get_base_dir().path_join(logo.get_file());
		if (DirAccess::copy_absolute(source, target) != OK) {
			Ref<EditorExportPlatform> export_platform = get_export_platform();
			if (export_platform.is_valid()) {
				export_platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, "Sentry",
						vformat("Failed to copy crash reporter logo to \"%s\".", target));
			}
		}
	}
}

void SentryEditorExportPluginNative::_export_file(const String &p_path, const String &p_type, const PackedStringArray &p_features) {
	if (p_path != "res://addons/sentry/sentry.gdextension") {
		return;
	}

	const bool is_windows = p_features.has("windows");
	const bool is_linux = p_features.has("linux");

	if (!is_windows && !is_linux) {
		return;
	}

	const String platform = is_windows ? "windows" : "linux";
	const String arch = get_option("binary_format/architecture");
	const CrashBackend backend = _resolve_crash_backend();
	const String source_dir = _get_backend_dir(platform, arch, backend);
	const String extension = vformat("libsentry.%s.%s.%s.%s",
			platform,
			p_features.has("debug") ? "debug" : "release",
			arch,
			is_windows ? "dll" : "so");

	// WORKAROUND: Queue these after Godot's GDExtension exporter so the selected variant replaces its copy.
	// WHY: Godot does not use _get_export_features() tags to select GDExtension libraries (an oversight?),
	// so we resolve and queue the proper backend library explicitly.

	add_shared_object(source_dir.path_join(extension), PackedStringArray(), String());

	_export_crash_handler(platform, arch, backend);
	_export_crash_reporter(platform, arch);
}

void SentryEditorExportPluginNative::_export_crash_handler(const String &p_platform, const String &p_arch, CrashBackend p_backend) {
	const String path = _get_crash_handler_path(p_platform, p_arch, p_backend);
	const FileCheck check = editor::sdk_components::check_file(path);
	if (check.is_ok()) {
		add_shared_object(path, PackedStringArray(), String());
		if (p_platform == "windows") {
			// The handler loads its WER module from its own directory.
			const String wer = p_backend == CrashBackend::NATIVE ? "sentry-wer.dll" : "crashpad_wer.dll";
			add_shared_object(path.get_base_dir().path_join(wer), PackedStringArray(), String());
		}
		return;
	}

	Ref<EditorExportPlatform> export_platform = get_export_platform();
	ERR_FAIL_COND(export_platform.is_null());
	export_platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, "Sentry",
			vformat("%s Exporting without native crash reporting. %s", check.describe(), check.get_install_hint()).strip_edges());
}

void SentryEditorExportPluginNative::_export_crash_reporter(const String &p_platform, const String &p_arch) {
	if (!_is_crash_reporter_enabled()) {
		return;
	}

	Ref<EditorExportPreset> preset = get_export_preset();
	ERR_FAIL_COND(preset.is_null());
	Ref<EditorExportPlatform> export_platform = get_export_platform();
	ERR_FAIL_COND(export_platform.is_null());

	String path_setting;
	const String path = _get_crash_reporter_path(p_platform, p_arch, path_setting);
	if (path.is_empty()) {
		export_platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_WARNING, "Sentry",
				vformat("Crash reporter is enabled, but \"%s\" is empty. Exporting without the crash reporter.", path_setting));
		return;
	}

	const FileCheck check = editor::sdk_components::check_file(path);
	if (!check.is_ok()) {
		const String fix_hint = check.is_component_file()
				? check.get_install_hint()
				: vformat("Update \"%s\" in the project settings.", path_setting);
		export_platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, "Sentry",
				vformat("%s %s Or disable the crash reporter.", check.describe(), fix_hint));
		return;
	}

	add_shared_object(path, PackedStringArray(), String());
	if (p_platform == "linux") {
		_exported_reporter = path.get_file();
	}

	for (const char *theme : { "light", "dark" }) {
		const String setting = vformat("sentry/crash_reporter/appearance/logo_%s_theme", theme);
		const String logo = ResourceUID::ensure_path(preset->get_project_setting(setting));
		if (logo.is_empty() || _exported_logos.has(logo)) {
			continue;
		}
		if (!FileAccess::file_exists(logo)) {
			export_platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, "Sentry",
					vformat("Crash reporter logo not found at \"%s\". Update \"%s\" in the project settings.", logo, setting));
			continue;
		}
		// Logos are copied beside the executable and found there by file name.
		if (!_exported_logos.is_empty() && _exported_logos[0].get_file() == logo.get_file()) {
			export_platform->add_message(EditorExportPlatform::EXPORT_MESSAGE_ERROR, "Sentry",
					vformat("Crash reporter logos \"%s\" and \"%s\" must have different file names.", _exported_logos[0], logo));
			continue;
		}
		_exported_logos.push_back(logo);
	}
}

#endif // TOOLS_ENABLED
