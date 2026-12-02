#include "component_state.h"

#ifdef TOOLS_ENABLED

#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/json.hpp>
#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/classes/resource_uid.hpp>

using namespace godot;

namespace {

constexpr const char *COMPONENTS_DIR = "res://addons/sentry/components";

} // unnamed namespace

namespace editor::sdk_components {

Component get_installed_component(const String &p_id) {
	const String installed_record = String(COMPONENTS_DIR).path_join(p_id + String(".json"));
	if (!FileAccess::file_exists(installed_record)) {
		return Component();
	}
	const Variant parsed = JSON::parse_string(
			FileAccess::get_file_as_string(installed_record));
	if (parsed.get_type() != Variant::DICTIONARY) {
		return Component();
	}
	Component component = Component::from_json(parsed);
	if (component.id != p_id) {
		return Component();
	}

	PackedStringArray files;
	for (const String &file : component.files) {
		if (is_addon_path(file)) {
			files.push_back(file);
		}
	}
	component.files = files;
	return component;
}

String get_installed_version(const String &p_id) {
	return get_installed_component(p_id).version;
}

ComponentState get_state(const Component &p_component) {
	const String installed_version = get_installed_version(p_component.id);
	if (installed_version.is_empty()) {
		return ComponentState::NOT_INSTALLED;
	}
	return installed_version == p_component.version
			? ComponentState::INSTALLED
			: ComponentState::OUTDATED;
}

String FileCheck::describe() const {
	switch (status) {
		case FileStatus::OUTDATED:
			return vformat("Component \"%s\" is outdated: version %s is installed, but this SDK requires %s.",
					component.title, get_installed_version(component.id), component.version);
		case FileStatus::NOT_INSTALLED:
			return vformat("Component \"%s\" is not installed.", component.title);
		case FileStatus::MISSING:
			return vformat("File not found: \"%s\".", path);
		case FileStatus::OK:
			break;
	}
	return String();
}

String FileCheck::get_install_hint() const {
	return is_component_file() ? make_install_hint({ component }) : String();
}

FileCheck check_file(const String &p_path) {
	FileCheck check;
	check.path = ResourceUID::ensure_path(p_path);

	const String local_path = ProjectSettings::get_singleton()->localize_path(check.path);
	if (local_path.begins_with("res://")) {
		const ComponentIndex index = ComponentIndex::load();
		const Component *component = index.find_by_file(local_path.trim_prefix("res://"));
		if (component) {
			check.component = *component;
			switch (get_state(*component)) {
				case ComponentState::NOT_INSTALLED:
					check.status = FileStatus::NOT_INSTALLED;
					return check;
				case ComponentState::OUTDATED:
					check.status = FileStatus::OUTDATED;
					return check;
				case ComponentState::INSTALLED:
					break;
			}
		}
	}

	check.status = FileAccess::file_exists(check.path) ? FileStatus::OK : FileStatus::MISSING;
	return check;
}

String make_install_hint(const Vector<Component> &p_components) {
	PackedStringArray assets;
	for (const Component &component : p_components) {
		String asset = component.url.get_file().uri_decode();
		if (asset.is_empty()) {
			asset = vformat("sentry-godot-%s-%s.zip", component.id, component.version);
		}
		assets.push_back(vformat("\"%s\"", asset));
	}
	return vformat("Download %s from the Sentry SDK release and unzip %s into the project folder.",
			String(" and ").join(assets),
			assets.size() > 1 ? "them" : "it");
}

} // namespace editor::sdk_components

#endif // TOOLS_ENABLED
