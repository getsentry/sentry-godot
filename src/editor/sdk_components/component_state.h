#pragma once

#ifdef TOOLS_ENABLED

#include "editor/sdk_components/component_index.h"

#include <godot_cpp/templates/vector.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>

namespace editor::sdk_components {

// Whether a project-relative path stays inside the addon. Checked for paths that
// come from the project or a download, before a file is written or deleted.
inline bool is_addon_path(const godot::String &p_path) {
	return p_path.begins_with("addons/sentry/") && !p_path.contains("..");
}

// Returns the record an installed component leaves, addons/sentry/components/<id>.json,
// or a component with an empty id if not installed.
// The record describes the installed version; the index describes the version the SDK expects.
// Their versions and files may differ.
Component get_installed_component(const godot::String &p_id);

// Returns the version of the installed component, or empty if not installed.
godot::String get_installed_version(const godot::String &p_id);

// Returns the project-relative path of the component's installed record.
godot::String get_record_path(const godot::String &p_id);

// Returns the project-relative path of the list of files an installed component leaves,
// i.e. addons/sentry/components/<id>.files.
godot::String get_file_list_path(const godot::String &p_id);

// Returns the project-relative paths the installed component put in the project.
// These may differ from the files in the index, which describes the version the
// SDK expects.
godot::PackedStringArray get_installed_files(const godot::String &p_id);

enum class ComponentState {
	NOT_INSTALLED,
	INSTALLED,
	OUTDATED,
};

// Compares the installed version with the version in the index.
ComponentState get_state(const Component &p_component);

enum class FileStatus {
	OK,
	MISSING,
	NOT_INSTALLED,
	OUTDATED,
};

// The result of check_file(): whether the file can be used, and if not, why and how to fix it.
struct FileCheck {
	FileStatus status = FileStatus::OK;
	godot::String path;
	// The component that ships the file; empty if none does.
	Component component;

	bool is_ok() const { return status == FileStatus::OK; }
	bool is_component_file() const { return !component.id.is_empty(); }

	// Explains a status other than OK, for example "Component "Crash handlers" is not installed."
	godot::String describe() const;

	// Points to the installer dialog, or empty if no component ships the file.
	godot::String get_install_hint() const;
};

// Checks that a file exists and, if a component ships it, that the component is installed and current.
FileCheck check_file(const godot::String &p_path);

// Points the user to the installer dialog.
godot::String get_installer_hint();

} // namespace editor::sdk_components

#endif // TOOLS_ENABLED
