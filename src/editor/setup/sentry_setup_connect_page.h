#pragma once

#ifdef TOOLS_ENABLED

#include "editor/setup/sentry_setup_page.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/http_request.hpp>
#include <godot_cpp/classes/line_edit.hpp>
#include <godot_cpp/classes/timer.hpp>

using namespace godot;

// Configures DSN picked during browser sign-in, or one the user pastes manually.
class SentrySetupConnectPage : public SentrySetupPage {
	GDCLASS(SentrySetupConnectPage, SentrySetupPage);

private:
	enum SessionState {
		SESSION_IDLE,
		SESSION_STARTING,
		SESSION_WAITING_FOR_BROWSER,
		SESSION_FAILED,
	};

	SessionState _state = SESSION_IDLE;
	String _session_hash;
	// Sign-in progress or what went wrong; empty when there is nothing to report.
	String _message;

	HTTPRequest *_http = nullptr;
	// A separate request lets the next sign-in start while the previous one closes.
	HTTPRequest *_session_closer = nullptr;
	Timer *_poll_timer = nullptr;

	Button *_choose_project_button = nullptr;
	Label *_status = nullptr;
	Label *_choose_project_hint = nullptr;
	LineEdit *_dsn = nullptr;
	Label *_dsn_warning = nullptr;
	Label *_dsn_hint = nullptr;

	void _set_state(SessionState p_state, const String &p_message = String());
	void _update_status();
	void _update_choose_project_button(bool p_dsn_valid);

	void _start_session();
	void _fail_session(const String &p_reason);
	void _close_session();
	void _poll_session();

	// Returns false if Project Settings could not be saved.
	bool _save_dsn(const String &p_dsn);

	void _on_choose_project_pressed();
	void _on_request_completed(int p_result, int p_response_code, const PackedStringArray &p_headers, const PackedByteArray &p_body);
	void _on_dsn_editing_toggled(bool p_editing);

protected:
	static void _bind_methods() {}
	void _notification(int p_what);

	virtual void _refresh() override;

public:
	virtual String get_title() const override { return "Connect project"; }
	virtual bool is_required() const override { return true; }
	virtual bool is_finished() const override;

	SentrySetupConnectPage();
};

#endif // TOOLS_ENABLED
