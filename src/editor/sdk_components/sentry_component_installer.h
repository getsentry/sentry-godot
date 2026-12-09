#pragma once

#ifdef TOOLS_ENABLED

#include "editor/http_download.h"
#include "editor/sdk_components/component_index.h"

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/templates/hash_map.hpp>

#include <atomic>

using namespace godot;

// Downloads, verifies and extracts one SDK component on a worker thread.
// Given an archive, it installs from that file instead of downloading.
// Changes nothing in the project until the archive is verified.
class SentryComponentInstallJob : public RefCounted {
	GDCLASS(SentryComponentInstallJob, RefCounted);

public:
	enum class Phase {
		DOWNLOADING,
		VERIFYING,
		INSTALLING,
		CANCELLING,
		FINISHED,
	};

private:
	editor::sdk_components::Component _component;
	String _archive_path;
	// Set for an archive the job downloaded itself.
	bool _delete_archive_when_done = false;
	int64_t _task_id = -1;
	String _error;

	// Shared with the worker task.
	// Cancelling and the task's next step each claim the current phase atomically, so only one proceeds.
	std::atomic<Phase> _phase{ Phase::DOWNLOADING };
	editor::DownloadControl _download;

	// Moves to the next phase, unless the phase changed meanwhile.
	bool _advance(Phase p_from, Phase p_to) { return _phase.compare_exchange_strong(p_from, p_to); }
	void _run_install_task();
	void _finish();

protected:
	static void _bind_methods() {}

public:
	// Starts the job. With an archive, installs from that file instead of downloading.
	void start(const editor::sdk_components::Component &p_component, const String &p_archive_path = String());
	// Finishes the job once its worker task is done.
	void poll();

	const editor::sdk_components::Component &get_component() const { return _component; }

	Phase get_phase() const { return _phase.load(); }
	bool is_finished() const { return _phase.load() == Phase::FINISHED; }
	String get_error() const { return _error; }
	// From 0 to 1.
	float get_download_progress() const;

	bool can_cancel() const;
	void cancel();

	~SentryComponentInstallJob();
};

// Installs, updates and removes SDK components.
// Jobs run in the background, one per component.
class SentryComponentInstaller : public Node {
	GDCLASS(SentryComponentInstaller, Node);

private:
	HashMap<String, Ref<SentryComponentInstallJob>> _jobs; // Component ID => Job
	HashMap<String, String> _errors; // Component ID => errors
	HashMap<String, String> _failed_urls; // Component ID => URLs

	void _start_job(const editor::sdk_components::Component &p_component, const String &p_archive_path);
	void _finish_job(const String &p_id);
	void _component_changed(const String &p_id);

protected:
	static void _bind_methods();

public:
	virtual void _process(double p_delta) override;

	// Downloads and installs the component, replacing an installed version.
	void download_and_install(const String &p_id);
	// Installs the component from a local ZIP archive.
	// Returns an error if the archive is not a component this SDK expects.
	String install_from_archive(const String &p_archive_path);
	void cancel(const String &p_id);
	void remove(const String &p_id);

	// Returns the running job of the component, or null.
	Ref<SentryComponentInstallJob> get_job(const String &p_id) const;

	// Returns the error of the last install or removal, or empty if it succeeded.
	String get_error(const String &p_id) const;

	// Returns the download URL of the last install if it failed, or empty.
	String get_failed_url(const String &p_id) const;
};

#endif // TOOLS_ENABLED
