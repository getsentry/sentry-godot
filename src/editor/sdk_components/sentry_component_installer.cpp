#include "sentry_component_installer.h"

#ifdef TOOLS_ENABLED

#include "editor/sdk_components/component_archive.h"
#include "sentry/util/http_errors.h"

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

void SentryComponentInstallJob::_start() {
	if (!_archive_path.is_empty()) {
		_start_install();
		return;
	}

	const String downloads_dir = EditorInterface::get_singleton()->get_editor_paths()->get_cache_dir().path_join("sentry");
	// The process id keeps editors that install the same component at once apart.
	_archive_path = downloads_dir.path_join(
			vformat("%s-%s.%d.zip.part", _component.id, _component.version, OS::get_singleton()->get_process_id()));
	_delete_archive_when_done = true;
	if (DirAccess::make_dir_recursive_absolute(downloads_dir) != OK) {
		_finish(vformat("Failed to create the download directory \"%s\".", downloads_dir));
		return;
	}

	_request = memnew(HTTPRequest);
	_request->set_use_threads(true);
	_request->set_download_file(_archive_path);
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
	_clean_up_archive();
	_phase.store(Phase::FINISHED);
}

void SentryComponentInstallJob::_clean_up_archive() {
	if (_delete_archive_when_done) {
		DirAccess::remove_absolute(_archive_path);
	}
}

void SentryComponentInstallJob::_finish(const String &p_error) {
	set_process(false);
	_clean_up_archive();
	_phase.store(Phase::FINISHED);
	emit_signal("finished", _component.id, p_error);
}

void SentryComponentInstallJob::_on_request_completed(int p_result, int p_response_code, const PackedStringArray &p_headers, const PackedByteArray &p_body) {
	// The completion may already be queued when the download is cancelled.
	if (_phase.load() != Phase::DOWNLOADING) {
		return;
	}
	if (p_result != HTTPRequest::RESULT_SUCCESS) {
		const String reason = String(sentry::util::http_request_error(p_result)).replace("_", " ");
		_finish(vformat("Download failed (%s).", reason));
		return;
	}
	if (p_response_code != 200) {
		_finish(vformat("Download failed (HTTP %d).", p_response_code));
		return;
	}

	_start_install();
}

void SentryComponentInstallJob::_start_install() {
	_phase.store(Phase::VERIFYING);
	_task_id = WorkerThreadPool::get_singleton()->add_task(
			callable_mp(this, &SentryComponentInstallJob::_run_install_task), false, "Sentry: install component");
	set_process(true);
}

void SentryComponentInstallJob::_run_install_task() {
	_task_error = editor::sdk_components::verify_archive(_component, _archive_path);
	if (!_task_error.is_empty()) {
		return;
	}

	Phase expected = Phase::VERIFYING;
	if (!_phase.compare_exchange_strong(expected, Phase::INSTALLING)) {
		return;
	}
	_task_error = editor::sdk_components::extract_archive(_component, _archive_path);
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

	SentryComponentInstallJob *job = memnew(SentryComponentInstallJob);
	job->set_component(p_component);
	job->set_archive(p_archive_path);
	job->connect("finished", callable_mp(this, &SentryComponentInstaller::_on_job_finished));
	_jobs[p_component.id] = job;
	add_child(job);

	_component_changed(p_component.id);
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

	const String error = editor::sdk_components::remove_installed_component(p_id);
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
