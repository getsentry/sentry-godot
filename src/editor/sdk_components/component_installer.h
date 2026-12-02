#pragma once

#ifdef TOOLS_ENABLED

#include "editor/sdk_components/component_index.h"

#include <godot_cpp/classes/http_request.hpp>
#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/templates/hash_map.hpp>

#include <atomic>

using namespace godot;

namespace editor::sdk_components {

// Returns the record a component archive ships, which tells what it installs,
// or a component with an empty id if the file is not a component archive.
Component read_archive_record(const String &p_archive_path);

// Checks the size and checksum of a component archive against the index.
// Returns an error message, or empty if the archive matches.
String verify_archive(const Component &p_component, const String &p_archive_path);

// Installs a component from its archive, replacing an installed version.
// Rejects an archive whose contents differ from what the index lists.
// Does not check the checksum: call verify_archive() first.
// Returns an error message, or empty on success.
String extract_archive(const Component &p_component, const String &p_archive_path);

// Deletes the files of an installed component, then its record.
// Returns an error message, or empty on success.
String remove_installed_component(const String &p_id);

} // namespace editor::sdk_components

// Downloads, verifies and extracts one SDK component.
// Given an archive, it installs from that file instead of downloading.
// Changes nothing in the project until the archive is verified;
// leaving the scene tree aborts the job.
class SentryComponentInstallJob : public Node {
	GDCLASS(SentryComponentInstallJob, Node);

public:
	enum class Phase {
		DOWNLOADING,
		VERIFYING,
		INSTALLING,
		CANCELLING,
		FINISHED,
	};

private:
	HTTPRequest *_request = nullptr;
	editor::sdk_components::Component _component;
	String _archive_path;
	// Set for an archive the job downloaded itself.
	bool _delete_archive_when_done = false;
	int64_t _task_id = -1;
	String _task_error;

	// Shared with the worker task.
	// Cancel and install each claim VERIFYING atomically, so only one proceeds.
	std::atomic<Phase> _phase{ Phase::DOWNLOADING };

	void _start();
	void _start_install();
	void _clean_up_archive();
	void _abort();
	void _finish(const String &p_error);
	void _on_request_completed(int p_result, int p_response_code, const PackedStringArray &p_headers, const PackedByteArray &p_body);

	void _run_install_task();

protected:
	static void _bind_methods();
	void _notification(int p_what);

public:
	virtual void _process(double p_delta) override;

	void set_component(const editor::sdk_components::Component &p_component) { _component = p_component; }
	const editor::sdk_components::Component &get_component() const { return _component; }

	// Installs from a file on disk instead of downloading. Set before the job enters the tree.
	void set_archive(const String &p_archive_path) { _archive_path = p_archive_path; }

	Phase get_phase() const { return _phase.load(); }
	// From 0 to 1.
	float get_download_progress() const;

	bool can_cancel() const;
	// Installing cannot be cancelled, as that would leave the project half-changed.
	void cancel();
};

// Installs, updates and removes SDK components.
// Jobs run in the background, one per component.
class SentryComponentInstaller : public Node {
	GDCLASS(SentryComponentInstaller, Node);

private:
	HashMap<String, SentryComponentInstallJob *> _jobs; // Component ID => Job
	HashMap<String, String> _errors; // Component ID => errors
	HashMap<String, String> _failed_urls; // Component ID => URLs

	void _start_job(const editor::sdk_components::Component &p_component, const String &p_archive_path);
	void _on_job_finished(const String &p_id, const String &p_error);
	void _component_changed(const String &p_id);

protected:
	static void _bind_methods();

public:
	// Downloads and installs the component, replacing an installed version.
	void download_and_install(const String &p_id);
	// Installs the component from a local ZIP archive.
	// Returns an error if the archive is not a component this SDK expects.
	String install_from_archive(const String &p_archive_path);
	void cancel(const String &p_id);
	void remove(const String &p_id);

	// Returns the running job of the component, or nullptr.
	SentryComponentInstallJob *get_job(const String &p_id) const;

	// Returns the error of the last install or removal, or empty if it succeeded.
	String get_error(const String &p_id) const;

	// Returns the download URL of the last install if it failed, or empty.
	String get_failed_url(const String &p_id) const;
};

#endif // TOOLS_ENABLED
