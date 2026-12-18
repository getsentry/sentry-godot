#include "sentry_setup_connect_page.h"

#ifdef TOOLS_ENABLED

#include "editor/setup/setup_status.h"
#include "sentry/util/text.h"

#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/classes/editor_settings.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/http_client.hpp>
#include <godot_cpp/classes/input.hpp>
#include <godot_cpp/classes/json.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/texture2d.hpp>

namespace {

// The editor creates a session and polls it for projects while the user signs in through the browser.
// Caveat: Selecting a project also creates an org:ci token, though we currently only need the DSN.
// Deleting the wizard session leaves the token active and orphaned.
constexpr const char *SESSION_API_URL = "https://sentry.io/api/0/wizard/";
constexpr const char *SESSION_PAGE_URL = "https://sentry.io/account/settings/wizard/";
// The wizard API returns HTTP 400 while browser sign-in is pending.
constexpr int SESSION_PENDING_STATUS = 400;

constexpr double POLL_INTERVAL_SECONDS = 1.0;
constexpr double REQUEST_TIMEOUT_SECONDS = 30.0;

// The hash from the API must be safe to insert into a URL as a single path segment.
bool _is_valid_session_hash(const String &p_hash) {
	if (p_hash.is_empty()) {
		return false;
	}
	for (int i = 0; i < p_hash.length(); i++) {
		if (!sentry::util::is_alpha_ascii(p_hash[i]) && !sentry::util::is_numeric_ascii(p_hash[i])) {
			return false;
		}
	}
	return true;
}

// Returns the DSN of the project the user picked in the browser, or an empty string if the response has none.
String _read_picked_dsn(const Variant &p_response) {
	if (p_response.get_type() != Variant::DICTIONARY) {
		return String();
	}
	const Variant projects = Dictionary(p_response).get("projects", Variant());
	if (projects.get_type() != Variant::ARRAY) {
		return String();
	}
	for (const Variant &item : Array(projects)) {
		const Array keys = Dictionary(item).get("keys", Array());
		if (keys.is_empty()) {
			continue;
		}
		const String dsn = Dictionary(Dictionary(keys[0]).get("dsn", Dictionary())).get("public", String());
		if (!dsn.is_empty()) {
			return dsn;
		}
	}
	return String();
}

} // unnamed namespace

void SentrySetupConnectPage::_set_state(SessionState p_state, const String &p_message) {
	_state = p_state;
	_message = p_message;
	_update_status();
}

void SentrySetupConnectPage::_update_status() {
	const String dsn = _dsn->get_text().strip_edges();
	const bool valid = editor::setup::is_valid_dsn(dsn);
	const bool session_open = _state == SESSION_STARTING || _state == SESSION_WAITING_FOR_BROWSER;

	_status->set_text(_message);
	if (session_open) {
		_status->remove_theme_color_override("font_color");
	} else {
		_status->add_theme_color_override("font_color", get_theme_color("error_color", "Editor"));
	}
	_dsn->set_right_icon(valid ? get_theme_icon("StatusSuccess", "EditorIcons") : Ref<Texture2D>());
	_dsn_warning->set_visible(!dsn.is_empty() && !valid);
	_update_choose_project_button(valid);
}

void SentrySetupConnectPage::_update_choose_project_button(bool p_dsn_valid) {
	if (!p_dsn_valid && _state == SESSION_IDLE) {
		_choose_project_button->add_theme_color_override("font_color", get_theme_color("accent_color", "Editor"));
	} else {
		_choose_project_button->remove_theme_color_override("font_color");
	}
	switch (_state) {
		case SESSION_IDLE: {
			_choose_project_button->set_text("Choose project on sentry.io");
		} break;
		case SESSION_STARTING:
		case SESSION_WAITING_FOR_BROWSER: {
			_choose_project_button->set_text("Cancel");
		} break;
		case SESSION_FAILED: {
			_choose_project_button->set_text("Retry");
		} break;
	}
}

void SentrySetupConnectPage::_start_session() {
	const Ref<EditorSettings> settings = EditorInterface::get_singleton()->get_editor_settings();
	const String proxy_host = settings->get_setting("network/http_proxy/host");
	const int proxy_port = settings->get_setting("network/http_proxy/port");
	for (HTTPRequest *http : { _http, _session_closer }) {
		http->set_http_proxy(proxy_host, proxy_port);
		http->set_https_proxy(proxy_host, proxy_port);
	}

	if (_http->request(SESSION_API_URL) != OK) {
		_fail_session("Could not reach sentry.io.");
		return;
	}
	_set_state(SESSION_STARTING, "Connecting to sentry.io...");
}

void SentrySetupConnectPage::_fail_session(const String &p_reason) {
	_close_session();
	_set_state(SESSION_FAILED, p_reason);
}

void SentrySetupConnectPage::_close_session() {
	_poll_timer->stop();
	_http->cancel_request();
	if (_session_hash.is_empty()) {
		return;
	}
	_session_closer->cancel_request();
	_session_closer->request(SESSION_API_URL + _session_hash + "/", PackedStringArray(), HTTPClient::METHOD_DELETE);
	_session_hash = String();
}

void SentrySetupConnectPage::_poll_session() {
	if (_http->request(SESSION_API_URL + _session_hash + "/") != OK) {
		_fail_session("Could not reach sentry.io.");
	}
}

bool SentrySetupConnectPage::_save_dsn(const String &p_dsn) {
	// Show the DSN before saving, so one picked in the browser is not lost if saving fails.
	if (_dsn->get_text().strip_edges() != p_dsn) {
		_dsn->set_text(p_dsn);
	}
	if (!editor::setup::save_dsn(p_dsn)) {
		_message = "Could not save the DSN to Project Settings.";
		_update_status();
		_show_settings_save_error(_message);
		return false;
	}
	if (editor::setup::is_valid_dsn(p_dsn)) {
		// An open or failed sign-in no longer matters once the project is connected.
		_close_session();
		_state = SESSION_IDLE;
	}
	if (_state == SESSION_IDLE) {
		_message = String();
	}
	_update_status();
	_emit_status_changed();
	return true;
}

void SentrySetupConnectPage::_on_choose_project_pressed() {
	if (_state == SESSION_STARTING || _state == SESSION_WAITING_FOR_BROWSER) {
		_close_session();
		_set_state(SESSION_IDLE);
	} else {
		_start_session();
	}
}

void SentrySetupConnectPage::_on_request_completed(int p_result, int p_response_code, const PackedStringArray &p_headers, const PackedByteArray &p_body) {
	const bool received = p_result == HTTPRequest::RESULT_SUCCESS;
	switch (_state) {
		case SESSION_STARTING: {
			if (!received) {
				_fail_session("Could not reach sentry.io. Check your connection and try again.");
				return;
			}
			const Variant response = JSON::parse_string(p_body.get_string_from_utf8());
			const String hash = response.get_type() == Variant::DICTIONARY
					? String(Dictionary(response).get("hash", String()))
					: String();
			if (p_response_code != HTTPClient::RESPONSE_OK || !_is_valid_session_hash(hash)) {
				_fail_session(vformat("Could not start sign-in on sentry.io (HTTP %d).", p_response_code));
				return;
			}
			_session_hash = hash;
			if (OS::get_singleton()->shell_open(SESSION_PAGE_URL + _session_hash + "/") != OK) {
				_fail_session("Could not open your browser. Retry or paste your DSN below.");
				return;
			}
			_set_state(SESSION_WAITING_FOR_BROWSER, "Waiting for you to finish signing in...");
			_poll_timer->start();
		} break;
		case SESSION_WAITING_FOR_BROWSER: {
			// Keep the session open across network interruptions so the user can finish signing in.
			if (!received || p_response_code == SESSION_PENDING_STATUS) {
				_poll_timer->start();
				return;
			}
			if (p_response_code != HTTPClient::RESPONSE_OK) {
				_fail_session(vformat("Could not complete sign-in (HTTP %d). Try signing in again.", p_response_code));
				return;
			}
			const String dsn = _read_picked_dsn(JSON::parse_string(p_body.get_string_from_utf8()));
			if (dsn.is_empty()) {
				_fail_session("sentry.io returned no project. Try signing in again.");
				return;
			}
			_close_session();
			_set_state(SESSION_IDLE);
			_save_dsn(dsn);
		} break;
		default: {
			return;
		} break;
	}
}

void SentrySetupConnectPage::_on_dsn_editing_toggled(bool p_editing) {
	if (p_editing) {
		return;
	}
	if (Input::get_singleton()->is_action_pressed("ui_cancel")) {
		// ESC closes the dialog, so discard the pending DSN edit.
		_refresh();
		return;
	}
	const String dsn = _dsn->get_text().strip_edges();
	if (dsn != editor::setup::get_dsn() && (dsn.is_empty() || editor::setup::is_valid_dsn(dsn))) {
		_save_dsn(dsn);
	}
}

bool SentrySetupConnectPage::is_finished() const {
	return editor::setup::is_valid_dsn(editor::setup::get_dsn());
}

void SentrySetupConnectPage::_refresh() {
	_dsn->set_text(editor::setup::get_dsn());
	_update_status();
}

void SentrySetupConnectPage::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_THEME_CHANGED: {
			const Color hint_color = get_theme_color("font_disabled_color", "Editor");
			_choose_project_hint->add_theme_color_override("font_color", hint_color);
			_dsn_hint->add_theme_color_override("font_color", hint_color);
			_dsn_warning->add_theme_color_override("font_color", get_theme_color("warning_color", "Editor"));
			_update_status();
		} break;
		case NOTIFICATION_READY: {
			_choose_project_button->connect("pressed", callable_mp(this, &SentrySetupConnectPage::_on_choose_project_pressed));
			_http->connect("request_completed", callable_mp(this, &SentrySetupConnectPage::_on_request_completed));
			_poll_timer->connect("timeout", callable_mp(this, &SentrySetupConnectPage::_poll_session));
			_dsn->connect("text_changed", callable_mp(this, &SentrySetupConnectPage::_update_status).unbind(1));
			_dsn->connect("editing_toggled", callable_mp(this, &SentrySetupConnectPage::_on_dsn_editing_toggled));
		} break;
	}
}

SentrySetupConnectPage::SentrySetupConnectPage() {
	_http = memnew(HTTPRequest);
	_http->set_timeout(REQUEST_TIMEOUT_SECONDS);
	add_child(_http);

	_session_closer = memnew(HTTPRequest);
	_session_closer->set_timeout(REQUEST_TIMEOUT_SECONDS);
	add_child(_session_closer);

	_poll_timer = memnew(Timer);
	_poll_timer->set_one_shot(true);
	_poll_timer->set_wait_time(POLL_INTERVAL_SECONDS);
	add_child(_poll_timer);

	_add_text("Choose the Sentry project that should receive events from your game.");

	HBoxContainer *choose_project_row = memnew(HBoxContainer);
	_add_aligned(choose_project_row);

	_choose_project_button = memnew(Button);
	choose_project_row->add_child(_choose_project_button);

	_status = memnew(Label);
	_status->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
	_status->set_h_size_flags(SIZE_EXPAND_FILL);
	choose_project_row->add_child(_status);

	_choose_project_hint = _add_text("Opens your browser to sign in and choose a project.");

	Control *spacer = memnew(Control);
	spacer->set_custom_minimum_size(Vector2(0, 8) * EditorInterface::get_singleton()->get_editor_scale());
	add_child(spacer);

	HBoxContainer *dsn_row = memnew(HBoxContainer);
	add_child(dsn_row);

	Label *dsn_label = memnew(Label);
	dsn_label->set_text("DSN");
	dsn_row->add_child(dsn_label);

	_dsn = memnew(LineEdit);
	_dsn->set_placeholder("https://<key>@<organization>.ingest.sentry.io/<project>");
	_dsn->set_h_size_flags(SIZE_EXPAND_FILL);
	dsn_row->add_child(_dsn);

	_dsn_warning = _add_text("This doesn't look like a DSN. It should look like https://<key>@<host>/<project ID>.");
	_dsn_hint = _add_text("Filled in for you, or you can copy it from Sentry under "
						  "Settings > Project > SDK Setup > Client Keys (DSN).");
	_add_link("What is a DSN?", "https://docs.sentry.io/concepts/key-terms/dsn-explainer/");
}

#endif // TOOLS_ENABLED
