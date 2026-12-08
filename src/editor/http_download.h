#pragma once

#ifdef TOOLS_ENABLED

#include <godot_cpp/variant/string.hpp>

#include <atomic>

namespace editor {

// Lets another thread follow and cancel a download.
struct DownloadControl {
	std::atomic<bool> cancelled{ false };
	std::atomic<int64_t> downloaded_bytes{ 0 };
};

enum class DownloadError {
	OK,
	CANCELLED,
	INVALID_URL,
	CANT_CONNECT,
	NO_RESPONSE,
	HTTP_ERROR,
	TOO_MANY_REDIRECTS,
	CONNECTION_LOST,
	TIMED_OUT,
	CANT_WRITE,
};

struct DownloadResult {
	DownloadError error = DownloadError::OK;
	// The response status when the error is HTTP_ERROR, otherwise 0.
	int http_status = 0;
};

// Downloads a file over HTTP or HTTPS, following redirects and using the proxy from the editor settings.
// Blocks the calling thread until the file is written, the download fails or it is cancelled.
DownloadResult download_file_blocking(const godot::String &p_url, const godot::String &p_path, DownloadControl &p_control);

// Names the error for the user, such as "timed out" or "HTTP 404"; empty for OK.
godot::String download_error_string(const DownloadResult &p_result);

} // namespace editor

#endif // TOOLS_ENABLED
