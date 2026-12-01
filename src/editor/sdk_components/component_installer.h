#pragma once

#ifdef TOOLS_ENABLED

#include "editor/sdk_components/component_index.h"

#include <godot_cpp/classes/http_request.hpp>
#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/templates/hash_map.hpp>

#include <atomic>

using namespace godot;

// Downloads, verifies and extracts one SDK component.
// Changes nothing in the project until the download is verified;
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
	String _download_path;
	int64_t _task_id = -1;
	String _task_error;

	// Shared with the worker task.
	// Cancel and install each claim VERIFYING atomically, so only one proceeds.
	std::atomic<Phase> _phase{ Phase::DOWNLOADING };

	void _start();
	void _abort();
	void _finish(const String &p_error);
	void _on_request_completed(int p_result, int p_response_code, const PackedStringArray &p_headers, const PackedByteArray &p_body);

	void _install_download();
	String _verify_download() const;
	String _extract_download() const;

protected:
	static void _bind_methods();
	void _notification(int p_what);

public:
	virtual void _process(double p_delta) override;

	void set_component(const editor::sdk_components::Component &p_component) { _component = p_component; }
	const editor::sdk_components::Component &get_component() const { return _component; }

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
	HashMap<String, SentryComponentInstallJob *> _jobs; // Componend ID => Job
	HashMap<String, String> _errors; // Component ID => errors
	HashMap<String, String> _failed_urls; // Component ID => URLs

	void _on_job_finished(const String &p_id, const String &p_error);
	void _component_changed(const String &p_id);

protected:
	static void _bind_methods();

public:
	// Installs the component, replacing an installed version.
	void install(const String &p_id);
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
