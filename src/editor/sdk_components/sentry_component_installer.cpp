#include "sentry_component_installer.h"

#ifdef TOOLS_ENABLED

#include "editor/http_download.h"
#include "editor/sdk_components/component_archive.h"

#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/editor_file_system.hpp>
#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/classes/editor_paths.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/worker_thread_pool.hpp>

using editor::sdk_components::Component;
using editor::sdk_components::ComponentIndex;

namespace {

void _rescan_filesystem() {
	EditorFileSystem *filesystem = EditorInterface::get_singleton()->get_resource_filesystem();
	if (filesystem && !filesystem->is_scanning()) {
		filesystem->scan();
	}
}

} // unnamed namespace

// *** SentryComponentInstallJob

void SentryComponentInstallJob::start(const Component &p_component, const String &p_archive_path) {
	_component = p_component;
	_archive_path = p_archive_path;

	if (_archive_path.is_empty()) {
		const String downloads_dir = EditorInterface::get_singleton()->get_editor_paths()->get_cache_dir().path_join("sentry");
		if (DirAccess::make_dir_recursive_absolute(downloads_dir) != OK) {
			_error = vformat("Failed to create the download directory \"%s\".", downloads_dir);
			_phase.store(Phase::FINISHED);
			return;
		}
		// The cache directory is shared by all editors; the process id gives each its own download file.
		_archive_path = downloads_dir.path_join(
				vformat("%s-%s.%d.zip.part", _component.id, _component.version, OS::get_singleton()->get_process_id()));
		_delete_archive_when_done = true;
		_phase.store(Phase::DOWNLOADING);
	} else {
		_phase.store(Phase::VERIFYING);
	}

	_task_id = WorkerThreadPool::get_singleton()->add_task(
			callable_mp(this, &SentryComponentInstallJob::_run_install_task), false, "Sentry: install component");
}

void SentryComponentInstallJob::_run_install_task() {
	if (_phase.load() == Phase::DOWNLOADING) {
		const editor::DownloadResult result = editor::download_file_blocking(_component.url, _archive_path, _download);
		if (result.error != editor::DownloadError::OK) {
			_error = vformat("Download failed (%s).", editor::download_error_string(result));
			return;
		}
		if (!_advance(Phase::DOWNLOADING, Phase::VERIFYING)) {
			return;
		}
	}

	_error = editor::sdk_components::verify_archive(_component, _archive_path);
	if (!_error.is_empty() || !_advance(Phase::VERIFYING, Phase::INSTALLING)) {
		return;
	}
	_error = editor::sdk_components::extract_archive(_component, _archive_path);
}

void SentryComponentInstallJob::_finish() {
	// Also releases the task.
	WorkerThreadPool::get_singleton()->wait_for_task_completion(_task_id);
	_task_id = -1;

	if (_phase.load() == Phase::CANCELLING) {
		_error = String();
	}
	if (_delete_archive_when_done) {
		DirAccess::remove_absolute(_archive_path);
	}
	_phase.store(Phase::FINISHED);
}

void SentryComponentInstallJob::poll() {
	if (_task_id != -1 && WorkerThreadPool::get_singleton()->is_task_completed(_task_id)) {
		_finish();
	}
}

float SentryComponentInstallJob::get_download_progress() const {
	if (_component.size <= 0) {
		return 0.0f;
	}
	return CLAMP(float(_download.downloaded_bytes.load()) / float(_component.size), 0.0f, 1.0f);
}

bool SentryComponentInstallJob::can_cancel() const {
	const Phase phase = _phase.load();
	// Installing cannot be cancelled, as that would leave the project half-changed.
	return phase == Phase::DOWNLOADING || phase == Phase::VERIFYING;
}

void SentryComponentInstallJob::cancel() {
	// The job finishes once the worker task notices.
	if (_advance(Phase::DOWNLOADING, Phase::CANCELLING) || _advance(Phase::VERIFYING, Phase::CANCELLING)) {
		_download.cancelled.store(true);
	}
}

SentryComponentInstallJob::~SentryComponentInstallJob() {
	// The worker task uses this object, so wait for it; cancel first if that is still possible.
	if (_task_id != -1) {
		cancel();
		_finish();
	}
}

// *** SentryComponentInstaller

void SentryComponentInstaller::download_and_install(const String &p_id) {
	if (_jobs.has(p_id)) {
		return;
	}
	const ComponentIndex index = ComponentIndex::load();
	const Component *component = index.find_by_id(p_id);
	ERR_FAIL_NULL_MSG(component, vformat("Sentry: Unknown component \"%s\".", p_id));

	_start_job(*component, String());
}

String SentryComponentInstaller::install_from_archive(const String &p_archive_path) {
	const Component recorded = editor::sdk_components::read_archive_record(p_archive_path);
	if (recorded.id.is_empty()) {
		return "The file is not a Sentry SDK component archive.";
	}
	const ComponentIndex index = ComponentIndex::load();
	const Component *component = index.find_by_id(recorded.id);
	if (!component) {
		return vformat("This SDK has no component \"%s\".", recorded.id);
	}
	if (recorded.version != component->version) {
		return vformat("The archive holds version %s of \"%s\", but this SDK requires %s.",
				recorded.version, component->title, component->version);
	}
	if (_jobs.has(recorded.id)) {
		return vformat("\"%s\" is already being installed.", component->title);
	}

	_start_job(*component, p_archive_path);
	return String();
}

void SentryComponentInstaller::_start_job(const Component &p_component, const String &p_archive_path) {
	_errors.erase(p_component.id);
	_failed_urls.erase(p_component.id);

	Ref<SentryComponentInstallJob> job;
	job.instantiate();
	job->start(p_component, p_archive_path);
	_jobs[p_component.id] = job;

	if (job->is_finished()) {
		// The job could not start.
		_finish_job(p_component.id);
	} else {
		_component_changed(p_component.id);
	}
}

void SentryComponentInstaller::cancel(const String &p_id) {
	const Ref<SentryComponentInstallJob> job = get_job(p_id);
	if (job.is_valid()) {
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

	const String error = editor::sdk_components::remove_installed_component(p_id);
	if (!error.is_empty()) {
		_errors[p_id] = error;
	}

	_rescan_filesystem();
	_component_changed(p_id);
}

Ref<SentryComponentInstallJob> SentryComponentInstaller::get_job(const String &p_id) const {
	const Ref<SentryComponentInstallJob> *job = _jobs.getptr(p_id);
	return job ? *job : Ref<SentryComponentInstallJob>();
}

String SentryComponentInstaller::get_error(const String &p_id) const {
	const String *error = _errors.getptr(p_id);
	return error ? *error : String();
}

String SentryComponentInstaller::get_failed_url(const String &p_id) const {
	const String *url = _failed_urls.getptr(p_id);
	return url ? *url : String();
}

void SentryComponentInstaller::_process(double p_delta) {
	PackedStringArray finished;
	for (const KeyValue<String, Ref<SentryComponentInstallJob>> &entry : _jobs) {
		entry.value->poll();
		if (entry.value->is_finished()) {
			finished.push_back(entry.key);
		}
	}
	for (const String &id : finished) {
		_finish_job(id);
	}
}

void SentryComponentInstaller::_finish_job(const String &p_id) {
	const Ref<SentryComponentInstallJob> job = get_job(p_id);
	ERR_FAIL_COND(job.is_null());
	_jobs.erase(p_id);

	const String error = job->get_error();
	if (!error.is_empty()) {
		const String url = job->get_component().url;
		_errors[p_id] = error;
		_failed_urls[p_id] = url;
		ERR_PRINT(vformat("Sentry: Failed to install component \"%s\": %s Download URL: %s", p_id, error, url));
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
