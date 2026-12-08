#include "http_download.h"

#ifdef TOOLS_ENABLED

#include "sentry/util/url.h"

#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/classes/editor_settings.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/http_client.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/classes/tls_options.hpp>

#include <initializer_list>

using namespace godot;
using editor::DownloadControl;
using editor::DownloadError;
using editor::DownloadResult;
using sentry::util::URLParts;

namespace {

constexpr int MAX_REDIRECTS = 5;
constexpr int POLL_INTERVAL_MSEC = 5;
// Gives up when the server sends nothing for this long.
constexpr uint64_t STALL_TIMEOUT_MSEC = 30000;
constexpr int READ_CHUNK_SIZE = 256 * 1024;

// Accepts only HTTP and HTTPS URLs with a host.
bool _parse_http_url(const String &p_url, URLParts &r_url) {
	return sentry::util::parse_url(p_url, r_url) == OK &&
			!r_url.host.is_empty() &&
			(r_url.scheme == "http" || r_url.scheme == "https");
}

// Polls the client while it is in one of the given states.
// Returns false when the server stays silent for too long, or the download is cancelled.
bool _poll_while(const Ref<HTTPClient> &p_client, std::initializer_list<HTTPClient::Status> p_statuses, const DownloadControl &p_control) {
	const auto is_waiting = [&]() {
		for (const HTTPClient::Status status : p_statuses) {
			if (p_client->get_status() == status) {
				return true;
			}
		}
		return false;
	};
	const uint64_t deadline = Time::get_singleton()->get_ticks_msec() + STALL_TIMEOUT_MSEC;
	while (is_waiting()) {
		p_client->poll();
		if (p_control.cancelled.load() || Time::get_singleton()->get_ticks_msec() > deadline) {
			return false;
		}
		OS::get_singleton()->delay_msec(POLL_INTERVAL_MSEC);
	}
	return true;
}

String _get_redirect_location(const Ref<HTTPClient> &p_client, const URLParts &p_from) {
	const Dictionary headers = p_client->get_response_headers_as_dictionary();
	for (const Variant &key : headers.keys()) {
		if (String(key).to_lower() != "location") {
			continue;
		}
		const String location = headers[key];
		if (location.begins_with("//")) {
			// "//host/path" names another host and keeps the scheme.
			return vformat("%s:%s", p_from.scheme, location);
		}
		if (location.begins_with("/")) {
			const String port = p_from.port == -1 ? String() : vformat(":%d", p_from.port);
			return vformat("%s://%s%s%s", p_from.scheme, p_from.host, port, location);
		}
		return location;
	}
	return String();
}

DownloadError _write_body(const Ref<HTTPClient> &p_client, const String &p_path, DownloadControl &p_control) {
	Ref<FileAccess> file = FileAccess::open(p_path, FileAccess::WRITE);
	if (file.is_null()) {
		return DownloadError::CANT_WRITE;
	}

	p_client->set_read_chunk_size(READ_CHUNK_SIZE);
	uint64_t deadline = Time::get_singleton()->get_ticks_msec() + STALL_TIMEOUT_MSEC;
	while (p_client->get_status() == HTTPClient::STATUS_BODY) {
		if (p_control.cancelled.load()) {
			return DownloadError::CANCELLED;
		}
		p_client->poll();
		const PackedByteArray chunk = p_client->read_response_body_chunk();
		if (chunk.is_empty()) {
			// No data has arrived yet.
			if (Time::get_singleton()->get_ticks_msec() > deadline) {
				return DownloadError::TIMED_OUT;
			}
			OS::get_singleton()->delay_msec(POLL_INTERVAL_MSEC);
			continue;
		}
		file->store_buffer(chunk);
		if (file->get_error() != OK) {
			return DownloadError::CANT_WRITE;
		}
		p_control.downloaded_bytes.fetch_add(chunk.size());
		deadline = Time::get_singleton()->get_ticks_msec() + STALL_TIMEOUT_MSEC;
	}
	return p_client->get_status() == HTTPClient::STATUS_CONNECTED
			? DownloadError::OK
			: DownloadError::CONNECTION_LOST;
}

} // unnamed namespace

namespace editor {

DownloadResult download_file_blocking(const String &p_url, const String &p_path, DownloadControl &p_control) {
	const Ref<EditorSettings> settings = EditorInterface::get_singleton()->get_editor_settings();
	const String proxy_host = settings->get_setting("network/http_proxy/host");
	const int proxy_port = settings->get_setting("network/http_proxy/port");

	String url = p_url;
	for (int redirects = 0; redirects <= MAX_REDIRECTS; redirects++) {
		URLParts target;
		if (!_parse_http_url(url, target)) {
			return { DownloadError::INVALID_URL };
		}

		Ref<HTTPClient> client;
		client.instantiate();
		client->set_http_proxy(proxy_host, proxy_port);
		client->set_https_proxy(proxy_host, proxy_port);
		const Ref<TLSOptions> tls_options = target.scheme == "https" ? TLSOptions::client() : Ref<TLSOptions>();
		if (client->connect_to_host(target.host, target.port, tls_options) != OK ||
				!_poll_while(client, { HTTPClient::STATUS_RESOLVING, HTTPClient::STATUS_CONNECTING }, p_control) ||
				client->get_status() != HTTPClient::STATUS_CONNECTED) {
			return { p_control.cancelled.load() ? DownloadError::CANCELLED : DownloadError::CANT_CONNECT };
		}

		const String request_target = (target.path.is_empty() ? String("/") : target.path) +
				(target.query.is_empty() ? String() : "?" + target.query);
		const PackedStringArray headers = { "User-Agent: sentry-godot", "Accept: */*" };
		if (client->request(HTTPClient::METHOD_GET, request_target, headers) != OK ||
				!_poll_while(client, { HTTPClient::STATUS_REQUESTING }, p_control) ||
				!client->has_response()) {
			return { p_control.cancelled.load() ? DownloadError::CANCELLED : DownloadError::NO_RESPONSE };
		}

		const int code = client->get_response_code();
		if (code == 301 || code == 302 || code == 303 || code == 307 || code == 308) {
			url = _get_redirect_location(client, target);
			continue;
		}
		if (code != 200) {
			return { DownloadError::HTTP_ERROR, code };
		}
		return { _write_body(client, p_path, p_control) };
	}
	return { DownloadError::TOO_MANY_REDIRECTS };
}

String download_error_string(const DownloadResult &p_result) {
	switch (p_result.error) {
		case DownloadError::OK:
			break;
		case DownloadError::CANCELLED:
			return "cancelled";
		case DownloadError::INVALID_URL:
			return "invalid URL";
		case DownloadError::CANT_CONNECT:
			return "cannot connect";
		case DownloadError::NO_RESPONSE:
			return "no response";
		case DownloadError::HTTP_ERROR:
			return "HTTP " + itos(p_result.http_status);
		case DownloadError::TOO_MANY_REDIRECTS:
			return "too many redirects";
		case DownloadError::CONNECTION_LOST:
			return "connection lost";
		case DownloadError::TIMED_OUT:
			return "timed out";
		case DownloadError::CANT_WRITE:
			return "cannot write the file";
	}
	return String();
}

} // namespace editor

#endif // TOOLS_ENABLED
