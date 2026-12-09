// Installs, updates and removes a dummy component in the project the tests run in.
// The download is skipped: archives are built locally.

#if defined(TESTS_ENABLED) && defined(TOOLS_ENABLED)

#include "cpp_test_helpers.h"
#include "editor/sdk_components/component_archive.h"
#include "editor/sdk_components/component_state.h"

#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/json.hpp>
#include <godot_cpp/classes/zip_packer.hpp>

#include <utility>
#include <vector>

using namespace godot;
using namespace editor::sdk_components;

namespace {

constexpr const char *DUMMY_ID = "test_dummy";
constexpr const char *DUMMY_DIR = "addons/sentry/test_dummy";
constexpr const char *ARCHIVE_PATH = "user://sentry_test_dummy.zip";
constexpr const char *ESCAPING_FILE = "addons/sentry/test_dummy/../../sentry_test_escaped.txt";

using ArchiveEntries = std::vector<std::pair<String, String>>;

String _dummy_file(const String &p_name) {
	return String(DUMMY_DIR).path_join(p_name);
}

bool _file_exists(const String &p_path) {
	return FileAccess::file_exists("res://" + p_path);
}

bool _dir_exists(const String &p_path) {
	return DirAccess::dir_exists_absolute("res://" + p_path);
}

String _read(const String &p_path) {
	return FileAccess::get_file_as_string("res://" + p_path);
}

Component _make_component(const String &p_version, const PackedStringArray &p_files) {
	Component component;
	component.id = DUMMY_ID;
	component.title = "Test dummy";
	component.description = "Installed by the C++ tests.";
	component.kind = "test";
	component.version = p_version;
	component.files = p_files;
	return component;
}

String _make_record_json(const Component &p_component) {
	Dictionary record;
	record["id"] = p_component.id;
	record["title"] = p_component.title;
	record["description"] = p_component.description;
	record["kind"] = p_component.kind;
	record["version"] = p_component.version;
	record["files"] = p_component.files;
	return JSON::stringify(record);
}

// Returns the entries of a valid component archive: the component's files, then its install record.
// The content of each file is the version string, so tests can tell which version is installed.
ArchiveEntries _make_entries(const Component &p_component) {
	ArchiveEntries entries;
	const String file_content = p_component.version;
	for (const String &file : p_component.files) {
		entries.push_back({ file, file_content });
	}
	entries.push_back({ get_record_path(p_component.id), _make_record_json(p_component) });
	return entries;
}

// Writes the entries to a ZIP archive at ARCHIVE_PATH.
// Stores the archive's size and checksum in the component, as the index would list them.
// Returns false if the archive cannot be written.
bool _pack(Component &r_component, const ArchiveEntries &p_entries) {
	Ref<ZIPPacker> zip;
	zip.instantiate();
	if (zip->open(ARCHIVE_PATH) != OK) {
		return false;
	}
	for (const auto &[path, content] : p_entries) {
		zip->start_file(path);
		zip->write_file(content.to_utf8_buffer());
		zip->close_file();
	}
	zip->close();

	Ref<FileAccess> file = FileAccess::open(ARCHIVE_PATH, FileAccess::READ);
	if (file.is_null()) {
		return false;
	}
	r_component.size = file->get_length();
	r_component.sha256 = FileAccess::get_sha256(ARCHIVE_PATH);
	return true;
}

// Runs the steps that follow a finished download.
String _install_archive(const Component &p_component) {
	const String error = verify_archive(p_component, ARCHIVE_PATH);
	return error.is_empty() ? extract_archive(p_component, ARCHIVE_PATH) : error;
}

String _install(Component &r_component) {
	if (!_pack(r_component, _make_entries(r_component))) {
		return "Cannot write the test archive.";
	}
	return _install_archive(r_component);
}

void _delete_tree(const String &p_dir) {
	if (!DirAccess::dir_exists_absolute(p_dir)) {
		return;
	}
	for (const String &dir : DirAccess::get_directories_at(p_dir)) {
		_delete_tree(p_dir.path_join(dir));
	}
	for (const String &file : DirAccess::get_files_at(p_dir)) {
		DirAccess::remove_absolute(p_dir.path_join(file));
	}
	DirAccess::remove_absolute(p_dir);
}

// Leaves no trace of the dummy component, also after a test that failed or crashed.
struct CleanProject {
	static void clean() {
		_delete_tree(String("res://") + DUMMY_DIR);
		DirAccess::remove_absolute("res://" + get_record_path(DUMMY_ID));
		DirAccess::remove_absolute(String("res://") + ESCAPING_FILE);
		DirAccess::remove_absolute(ARCHIVE_PATH);
	}

	CleanProject() { clean(); }
	~CleanProject() { clean(); }
};

} // unnamed namespace

TEST_SUITE("Component install") {
	TEST_CASE("Install writes the files and the record") {
		CleanProject project;
		Component component = _make_component("1.0.0", { _dummy_file("a.txt"), _dummy_file("sub/b.txt") });
		CHECK(get_state(component) == ComponentState::NOT_INSTALLED);

		REQUIRED_CHECK(_install(component) == "");

		CHECK(_read(_dummy_file("a.txt")) == "1.0.0");
		CHECK(_read(_dummy_file("sub/b.txt")) == "1.0.0");
		CHECK(get_state(component) == ComponentState::INSTALLED);

		const Component installed = get_installed_component(DUMMY_ID);
		CHECK(installed.version == "1.0.0");
		CHECK(installed.files == component.files);
	}

	TEST_CASE("The archive record tells which component the archive holds") {
		CleanProject project;
		Component component = _make_component("1.0.0", { _dummy_file("a.txt") });
		REQUIRED_CHECK(_pack(component, _make_entries(component)));

		const Component recorded = read_archive_record(ARCHIVE_PATH);
		CHECK(recorded.id == DUMMY_ID);
		CHECK(recorded.version == "1.0.0");
	}

	TEST_CASE("An archive without a record is not a component archive") {
		CleanProject project;
		Component component = _make_component("1.0.0", { _dummy_file("a.txt") });
		ArchiveEntries entries = _make_entries(component);
		// The record is the last entry.
		entries.pop_back();
		REQUIRED_CHECK(_pack(component, entries));

		CHECK(read_archive_record(ARCHIVE_PATH).id == "");
	}

	TEST_CASE("Update removes the files the new version no longer ships") {
		CleanProject project;
		Component v1 = _make_component("1.0.0", { _dummy_file("kept.txt"), _dummy_file("sub/dropped.txt") });
		Component v2 = _make_component("2.0.0", { _dummy_file("kept.txt"), _dummy_file("added.txt") });
		REQUIRED_CHECK(_install(v1) == "");
		CHECK(get_state(v2) == ComponentState::OUTDATED);

		REQUIRED_CHECK(_install(v2) == "");

		CHECK(_read(_dummy_file("kept.txt")) == "2.0.0");
		CHECK(_read(_dummy_file("added.txt")) == "2.0.0");
		CHECK_FALSE(_file_exists(_dummy_file("sub/dropped.txt")));
		CHECK_FALSE(_dir_exists(_dummy_file("sub")));
		CHECK(get_state(v2) == ComponentState::INSTALLED);
		CHECK(get_state(v1) == ComponentState::OUTDATED);
	}

	TEST_CASE("Remove deletes the installed files, the record and emptied directories, and keeps other files") {
		CleanProject project;
		Component component = _make_component("1.0.0", { _dummy_file("a.txt"), _dummy_file("sub/b.txt") });
		REQUIRED_CHECK(_install(component) == "");
		Ref<FileAccess> other = FileAccess::open("res://" + _dummy_file("other.txt"), FileAccess::WRITE);
		REQUIRED_CHECK(other.is_valid());
		other->store_string("other");
		other.unref();

		REQUIRED_CHECK(remove_installed_component(DUMMY_ID) == "");

		CHECK(get_state(component) == ComponentState::NOT_INSTALLED);
		CHECK_FALSE(_file_exists(get_record_path(DUMMY_ID)));
		CHECK_FALSE(_file_exists(_dummy_file("a.txt")));
		CHECK_FALSE(_dir_exists(_dummy_file("sub")));
		CHECK(_read(_dummy_file("other.txt")) == "other");
	}

	TEST_CASE("A rejected archive leaves the installed version in place") {
		CleanProject project;
		Component v1 = _make_component("1.0.0", { _dummy_file("a.txt") });
		REQUIRED_CHECK(_install(v1) == "");

		Component v2 = _make_component("2.0.0", { _dummy_file("a.txt"), _dummy_file("c.txt") });
		ArchiveEntries entries = _make_entries(v2);

		SUBCASE("Wrong checksum") {
			REQUIRED_CHECK(_pack(v2, entries));
			v2.sha256 = String("0").repeat(64);
		}
		SUBCASE("Wrong size") {
			REQUIRED_CHECK(_pack(v2, entries));
			v2.size += 1;
		}
		SUBCASE("Entry the index does not list") {
			entries.push_back({ _dummy_file("unlisted.txt"), "unlisted" });
			REQUIRED_CHECK(_pack(v2, entries));
		}
		SUBCASE("Entry outside the addon") {
			v2.files.push_back(ESCAPING_FILE);
			REQUIRED_CHECK(_pack(v2, _make_entries(v2)));
		}
		SUBCASE("Missing file") {
			entries.erase(entries.begin());
			REQUIRED_CHECK(_pack(v2, entries));
		}
		SUBCASE("Missing record") {
			entries.pop_back();
			REQUIRED_CHECK(_pack(v2, entries));
		}
		SUBCASE("Record of another version") {
			entries.back().second = _make_record_json(_make_component("3.0.0", v2.files));
			REQUIRED_CHECK(_pack(v2, entries));
		}
		SUBCASE("Record with other files") {
			entries.back().second = _make_record_json(_make_component("2.0.0", { _dummy_file("a.txt"), _dummy_file("d.txt") }));
			REQUIRED_CHECK(_pack(v2, entries));
		}

		CHECK(_install_archive(v2) != "");

		CHECK(get_state(v1) == ComponentState::INSTALLED);
		CHECK(_read(_dummy_file("a.txt")) == "1.0.0");
		CHECK_FALSE(_file_exists(_dummy_file("c.txt")));
		CHECK_FALSE(_file_exists(ESCAPING_FILE));
	}
}

#endif // TESTS_ENABLED && TOOLS_ENABLED
