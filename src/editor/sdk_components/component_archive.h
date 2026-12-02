#pragma once

#ifdef TOOLS_ENABLED

#include "editor/sdk_components/component_index.h"

#include <godot_cpp/variant/string.hpp>

// What the installer does with a component archive already on disk, and with an installed component.
// These functions block while they read or write files.
namespace editor::sdk_components {

// Returns the record a component archive ships, which tells what it installs,
// or a component with an empty id if the file is not a component archive.
Component read_archive_record(const godot::String &p_archive_path);

// Checks the size and checksum of a component archive against the index.
// Returns an error message, or empty if the archive matches.
godot::String verify_archive(const Component &p_component, const godot::String &p_archive_path);

// Installs a component from its archive, replacing an installed version.
// Rejects an archive whose contents differ from what the index lists.
// Does not check the checksum: call verify_archive() first.
// Returns an error message, or empty on success.
godot::String extract_archive(const Component &p_component, const godot::String &p_archive_path);

// Deletes the files of an installed component, then its record.
// Returns an error message, or empty on success.
godot::String remove_installed_component(const godot::String &p_id);

} // namespace editor::sdk_components

#endif // TOOLS_ENABLED
