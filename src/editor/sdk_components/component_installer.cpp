#include "component_installer.h"

#ifdef TOOLS_ENABLED

#include "editor/sdk_components/component_state.h"
#include "sentry/util/file_permissions.h"

#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/editor_file_system.hpp>
#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/classes/editor_paths.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/classes/worker_thread_pool.hpp>
#include <godot_cpp/classes/zip_reader.hpp>

using editor::sdk_components::Component;
using editor::sdk_components::ComponentIndex;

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

// Deletes the stamp, the files and the file list of an installed component.
String _remove_installed_files(const String &p_id) {
	// The id becomes part of the stamp and list paths.
	if (!p_id.is_valid_filename() || p_id.contains("..")) {
		return vformat("Invalid component id \"%s\".", p_id);
	}

	// The stamp goes first, so a failed removal does not look installed.
	PackedStringArray paths = { "res://" + editor::sdk_components::get_record_path(p_id) };
	// The installed version may ship different files than the one in the index.
	for (const String &file : editor::sdk_components::get_installed_files(p_id)) {
		paths.push_back("res://" + file);
	}
	paths.push_back("res://" + editor::sdk_components::get_file_list_path(p_id));

	for (const String &path : paths) {
		if (!_delete_file(path)) {
			return vformat("Cannot remove \"%s\".", path);
		}
	}
	return String();
}

void _rescan_filesystem() {
	EditorFileSystem *filesystem = EditorInterface::get_singleton()->get_resource_filesystem();
	if (filesystem && !filesystem->is_scanning()) {
		filesystem->scan();
	}
}

} // unnamed namespace

// *** SentryComponentInstallJob

void SentryComponentInstallJob::_start() {
	const String downloads_dir = EditorInterface::get_singleton()->get_editor_paths()->get_cache_dir().path_join("sentry");
	// The process id keeps editors that install the same component at once apart.
	_download_path = downloads_dir.path_join(
			vformat("%s-%s.%d.zip.part", _component.id, _component.version, OS::get_singleton()->get_process_id()));
	if (DirAccess::make_dir_recursive_absolute(downloads_dir) != OK) {
		_finish(vformat("Failed to create the download directory \"%s\".", downloads_dir));
		return;
	}

	_request = memnew(HTTPRequest);
	_request->set_use_threads(true);
	_request->set_download_file(_download_path);
	add_child(_request);
	_request->connect("request_completed", callable_mp(this, &SentryComponentInstallJob::_on_request_completed));

	if (_request->request(_component.url) != OK) {
		_finish("Failed to start the download.");
	}
}

void SentryComponentInstallJob::_abort() {
	if (_phase.load() == Phase::FINISHED) {
		return;
	}
	if (_task_id != -1) {
		Phase expected = Phase::VERIFYING;
		_phase.compare_exchange_strong(expected, Phase::CANCELLING);
		WorkerThreadPool::get_singleton()->wait_for_task_completion(_task_id);
		_task_id = -1;
	} else if (_request) {
		_request->cancel_request();
	}
	DirAccess::remove_absolute(_download_path);
	_phase.store(Phase::FINISHED);
}

void SentryComponentInstallJob::_finish(const String &p_error) {
	set_process(false);
	DirAccess::remove_absolute(_download_path);
	_phase.store(Phase::FINISHED);
	emit_signal("finished", _component.id, p_error);
}

void SentryComponentInstallJob::_on_request_completed(int p_result, int p_response_code, const PackedStringArray &p_headers, const PackedByteArray &p_body) {
	// The completion may already be queued when the download is cancelled.
	if (_phase.load() != Phase::DOWNLOADING) {
		return;
	}
	if (p_result != HTTPRequest::RESULT_SUCCESS) {
		_finish(vformat("Download failed (error %d).", p_result));
		return;
	}
	if (p_response_code != 200) {
		_finish(vformat("Download failed (HTTP %d).", p_response_code));
		return;
	}

	_phase.store(Phase::VERIFYING);
	_task_id = WorkerThreadPool::get_singleton()->add_task(
			callable_mp(this, &SentryComponentInstallJob::_install_download), false, "Sentry: install component");
	set_process(true);
}

void SentryComponentInstallJob::_install_download() {
	_task_error = _verify_download();
	if (!_task_error.is_empty()) {
		return;
	}

	Phase expected = Phase::VERIFYING;
	if (!_phase.compare_exchange_strong(expected, Phase::INSTALLING)) {
		return;
	}
	_task_error = _extract_download();
}

String SentryComponentInstallJob::_verify_download() const {
	Ref<FileAccess> file = FileAccess::open(_download_path, FileAccess::READ);
	if (file.is_null()) {
		return "Cannot read the download.";
	}
	const int64_t length = file->get_length();
	file.unref();
	if (length != _component.size) {
		return vformat("Download is %d bytes, expected %d.", length, _component.size);
	}
	if (FileAccess::get_sha256(_download_path) != _component.sha256.to_lower()) {
		return "Download checksum does not match.";
	}
	return String();
}

String SentryComponentInstallJob::_extract_download() const {
	Ref<ZIPReader> zip;
	zip.instantiate();

	if (zip->open(_download_path) != OK) {
		return "Cannot open the downloaded archive.";
	}

	const String stamp = editor::sdk_components::get_record_path(_component.id);
	const String file_list = editor::sdk_components::get_file_list_path(_component.id);
	const PackedStringArray entries = zip->get_files();
	for (const String &entry : entries) {
		if (entry != stamp && entry != file_list && !_component.files.has(entry)) {
			return vformat("Archive has an unexpected entry \"%s\".", entry);
		}
	}
	for (const String &file : _component.files) {
		if (!entries.has(file)) {
			return vformat("Archive is missing \"%s\".", file);
		}
	}
	const PackedByteArray stamp_data = entries.has(stamp)
			? zip->read_file(stamp)
			: PackedByteArray();
	if (stamp_data.get_string_from_utf8().strip_edges() != _component.version) {
		return vformat("Archive is not version %s.", _component.version);
	}
	const PackedByteArray file_list_data = entries.has(file_list)
			? zip->read_file(file_list)
			: PackedByteArray();
	const PackedStringArray listed = file_list_data.get_string_from_utf8().split("\n", false);
	bool list_matches = listed.size() == _component.files.size();
	for (int i = 0; list_matches && i < listed.size(); i++) {
		list_matches = _component.files.has(listed[i].strip_edges());
	}
	if (!list_matches) {
		return "Archive file list does not match the component index.";
	}

	const String remove_error = _remove_installed_files(_component.id);
	if (!remove_error.is_empty()) {
		return remove_error;
	}

	for (const String &file : _component.files) {
		const String path = "res://" + file;
		const PackedByteArray data = zip->read_file(file);
		const String error = _write_file(path, data);
		if (!error.is_empty()) {
			return error;
		}
		if (_component.kind != "symbols" && _is_elf(data)) {
			sentry::util::ensure_unix_executable(ProjectSettings::get_singleton()->globalize_path(path));
		}
	}

	// Write the file list, so the future update can clean it up.
	const String error = _write_file("res://" + file_list, file_list_data);
	if (!error.is_empty()) {
		return error;
	}
	// The stamp is written last, so a failed install does not look installed.
	return _write_file("res://" + stamp, stamp_data);
}

void SentryComponentInstallJob::_process(double p_delta) {
	if (_task_id != -1 && WorkerThreadPool::get_singleton()->is_task_completed(_task_id)) {
		WorkerThreadPool::get_singleton()->wait_for_task_completion(_task_id);
		_task_id = -1;
		_finish(_phase.load() == Phase::CANCELLING ? String() : _task_error);
	}
}

float SentryComponentInstallJob::get_download_progress() const {
	if (!_request || _component.size <= 0) {
		return 0.0f;
	}
	return CLAMP(float(_request->get_downloaded_bytes()) / float(_component.size), 0.0f, 1.0f);
}

bool SentryComponentInstallJob::can_cancel() const {
	const Phase phase = _phase.load();
	return phase == Phase::DOWNLOADING || phase == Phase::VERIFYING;
}

void SentryComponentInstallJob::cancel() {
	if (_phase.load() == Phase::DOWNLOADING) {
		_request->cancel_request();
		_finish(String());
		return;
	}
	// The job finishes once the worker task notices.
	Phase expected = Phase::VERIFYING;
	_phase.compare_exchange_strong(expected, Phase::CANCELLING);
}

void SentryComponentInstallJob::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_READY: {
			set_process(false);
			_start();
		} break;
		case NOTIFICATION_EXIT_TREE: {
			_abort();
		} break;
	}
}

void SentryComponentInstallJob::_bind_methods() {
	ADD_SIGNAL(MethodInfo("finished", PropertyInfo(Variant::STRING, "id"), PropertyInfo(Variant::STRING, "error")));
}

// *** SentryComponentInstaller

void SentryComponentInstaller::install(const String &p_id) {
	if (_jobs.has(p_id)) {
		return;
	}
	const ComponentIndex index = ComponentIndex::load();
	const Component *component = index.find_by_id(p_id);
	ERR_FAIL_NULL_MSG(component, vformat("Sentry: Unknown component \"%s\".", p_id));

	_errors.erase(p_id);
	_failed_urls.erase(p_id);

	SentryComponentInstallJob *job = memnew(SentryComponentInstallJob);
	job->set_component(*component);
	job->connect("finished", callable_mp(this, &SentryComponentInstaller::_on_job_finished));
	_jobs[p_id] = job;
	add_child(job);

	_component_changed(p_id);
}

void SentryComponentInstaller::cancel(const String &p_id) {
	SentryComponentInstallJob *job = get_job(p_id);
	if (job) {
		job->cancel();
		_component_changed(p_id);
	}
}

void SentryComponentInstaller::remove(const String &p_id) {
	if (_jobs.has(p_id)) {
		return;
	}
	_errors.erase(p_id);
	_failed_urls.erase(p_id);

	const String error = _remove_installed_files(p_id);
	if (!error.is_empty()) {
		_errors[p_id] = error;
	}

	_rescan_filesystem();
	_component_changed(p_id);
}

SentryComponentInstallJob *SentryComponentInstaller::get_job(const String &p_id) const {
	SentryComponentInstallJob *const *job = _jobs.getptr(p_id);
	return job ? *job : nullptr;
}

String SentryComponentInstaller::get_error(const String &p_id) const {
	const String *error = _errors.getptr(p_id);
	return error ? *error : String();
}

String SentryComponentInstaller::get_failed_url(const String &p_id) const {
	const String *url = _failed_urls.getptr(p_id);
	return url ? *url : String();
}

void SentryComponentInstaller::_on_job_finished(const String &p_id, const String &p_error) {
	SentryComponentInstallJob *job = get_job(p_id);
	ERR_FAIL_NULL(job);
	_jobs.erase(p_id);
	job->queue_free();

	if (!p_error.is_empty()) {
		const String url = job->get_component().url;
		_errors[p_id] = p_error;
		_failed_urls[p_id] = url;
		ERR_PRINT(vformat("Sentry: Failed to install component \"%s\": %s Download URL: %s", p_id, p_error, url));
	}

	_rescan_filesystem();
	_component_changed(p_id);
}

void SentryComponentInstaller::_component_changed(const String &p_id) {
	emit_signal("component_changed", p_id);
}

void SentryComponentInstaller::_bind_methods() {
	ADD_SIGNAL(MethodInfo("component_changed", PropertyInfo(Variant::STRING, "id")));
}

#endif // TOOLS_ENABLED
