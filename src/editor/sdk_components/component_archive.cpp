#include "component_archive.h"

#ifdef TOOLS_ENABLED

#include "editor/sdk_components/component_state.h"
#include "sentry/util/file_permissions.h"

#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/json.hpp>
#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/classes/zip_reader.hpp>

using namespace godot;
using editor::sdk_components::Component;

namespace {

bool _is_elf(const PackedByteArray &p_data) {
	return p_data.size() >= 4 && p_data[0] == 0x7f && p_data[1] == 'E' && p_data[2] == 'L' && p_data[3] == 'F';
}

String _write_file(const String &p_path, const PackedByteArray &p_data) {
	DirAccess::make_dir_recursive_absolute(p_path.get_base_dir());
	Ref<FileAccess> file = FileAccess::open(p_path, FileAccess::WRITE);
	if (file.is_null()) {
		return vformat("Cannot write \"%s\".", p_path);
	}
	file->store_buffer(p_data);
	if (file->get_error() != OK) {
		return vformat("Cannot write \"%s\".", p_path);
	}
	return String();
}

// Deletes a project file and the directories it leaves empty, up to the addon's root.
bool _delete_file(const String &p_path) {
	if (FileAccess::file_exists(p_path) && DirAccess::remove_absolute(p_path) != OK) {
		return false;
	}
	String dir = p_path.get_base_dir();
	while (dir.begins_with("res://addons/sentry/") && DirAccess::dir_exists_absolute(dir)) {
		if (!DirAccess::get_files_at(dir).is_empty() || !DirAccess::get_directories_at(dir).is_empty()) {
			break;
		}
		if (DirAccess::remove_absolute(dir) != OK) {
			break;
		}
		dir = dir.get_base_dir();
	}
	return true;
}

// Returns a component with an empty id if the data is not a record.
Component _parse_record(const PackedByteArray &p_data) {
	if (p_data.is_empty()) {
		return Component();
	}
	const Variant parsed = JSON::parse_string(p_data.get_string_from_utf8());
	return parsed.get_type() == Variant::DICTIONARY
			? Component::from_json(parsed)
			: Component();
}

} // unnamed namespace

namespace editor::sdk_components {

Component read_archive_record(const String &p_archive_path) {
	Ref<ZIPReader> zip;
	zip.instantiate();
	if (zip->open(p_archive_path) != OK) {
		return Component();
	}
	for (const String &entry : zip->get_files()) {
		const String id = entry.get_file().get_basename();
		if (entry != get_record_path(id)) {
			continue;
		}
		const Component recorded = _parse_record(zip->read_file(entry));
		if (recorded.id == id) {
			return recorded;
		}
	}
	return Component();
}

String verify_archive(const Component &p_component, const String &p_archive_path) {
	Ref<FileAccess> file = FileAccess::open(p_archive_path, FileAccess::READ);
	if (file.is_null()) {
		return "Cannot read the archive.";
	}
	const int64_t length = file->get_length();
	file.unref();
	if (length != p_component.size) {
		return vformat("Archive is %d bytes, expected %d.", length, p_component.size);
	}
	if (FileAccess::get_sha256(p_archive_path) != p_component.sha256.to_lower()) {
		return "Archive checksum does not match.";
	}
	return String();
}

String extract_archive(const Component &p_component, const String &p_archive_path) {
	Ref<ZIPReader> zip;
	zip.instantiate();

	if (zip->open(p_archive_path) != OK) {
		return "Cannot open the archive.";
	}

	const String record = get_record_path(p_component.id);
	const PackedStringArray entries = zip->get_files();
	for (const String &entry : entries) {
		// Directory entries are not extracted.
		if (entry.ends_with("/")) {
			continue;
		}
		const bool is_component_file = p_component.files.has(entry) && is_addon_path(entry);
		if (entry != record && !is_component_file) {
			return vformat("Archive has an unexpected entry \"%s\".", entry);
		}
	}
	for (const String &file : p_component.files) {
		if (!entries.has(file)) {
			return vformat("Archive is missing \"%s\".", file);
		}
	}

	// The record must describe the component the index asks for.
	const PackedByteArray record_data = entries.has(record)
			? zip->read_file(record)
			: PackedByteArray();
	const Component recorded = _parse_record(record_data);
	bool record_matches = recorded.id == p_component.id &&
			recorded.version == p_component.version &&
			recorded.files.size() == p_component.files.size();
	for (int i = 0; record_matches && i < recorded.files.size(); i++) {
		record_matches = p_component.files.has(recorded.files[i]);
	}
	if (!record_matches) {
		return "Archive record does not match the component index.";
	}

	const String remove_error = remove_installed_component(p_component.id);
	if (!remove_error.is_empty()) {
		return remove_error;
	}

	for (const String &file : p_component.files) {
		const String path = "res://" + file;
		const PackedByteArray data = zip->read_file(file);
		const String error = _write_file(path, data);
		if (!error.is_empty()) {
			return error;
		}
		if (p_component.kind != "symbols" && _is_elf(data)) {
			sentry::util::ensure_unix_executable(ProjectSettings::get_singleton()->globalize_path(path));
		}
	}

	// The record is written last, so a failed install does not look installed.
	return _write_file("res://" + record, record_data);
}

String remove_installed_component(const String &p_id) {
	// The id becomes part of the record path.
	if (!p_id.is_valid_filename() || p_id.contains("..")) {
		return vformat("Invalid component id \"%s\".", p_id);
	}

	// The installed version may ship different files than the one in the index.
	PackedStringArray paths;
	const Component component = get_installed_component(p_id);
	for (const String &file : component.files) {
		paths.push_back("res://" + file);
	}
	// The record goes last, so a failed removal can be repeated.
	paths.push_back("res://" + get_record_path(p_id));

	for (const String &path : paths) {
		if (!_delete_file(path)) {
			return vformat("Cannot remove \"%s\".", path);
		}
	}
	return String();
}

} // namespace editor::sdk_components

#endif // TOOLS_ENABLED
