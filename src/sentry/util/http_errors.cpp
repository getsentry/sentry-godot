#include "http_errors.h"

#include <godot_cpp/classes/http_request.hpp>

using namespace godot;

namespace sentry::util {

const char *http_request_error(int64_t p_result) {
	switch (p_result) {
		case HTTPRequest::RESULT_CHUNKED_BODY_SIZE_MISMATCH:
			return "chunked_body_size_mismatch";
		case HTTPRequest::RESULT_CANT_CONNECT:
			return "cant_connect";
		case HTTPRequest::RESULT_CANT_RESOLVE:
			return "cant_resolve";
		case HTTPRequest::RESULT_CONNECTION_ERROR:
			return "connection_error";
		case HTTPRequest::RESULT_TLS_HANDSHAKE_ERROR:
			return "tls_handshake_error";
		case HTTPRequest::RESULT_NO_RESPONSE:
			return "no_response";
		case HTTPRequest::RESULT_BODY_SIZE_LIMIT_EXCEEDED:
			return "body_size_limit_exceeded";
		case HTTPRequest::RESULT_BODY_DECOMPRESS_FAILED:
			return "body_decompress_failed";
		case HTTPRequest::RESULT_REQUEST_FAILED:
			return "request_failed";
		case HTTPRequest::RESULT_DOWNLOAD_FILE_CANT_OPEN:
			return "download_file_cant_open";
		case HTTPRequest::RESULT_DOWNLOAD_FILE_WRITE_ERROR:
			return "download_file_write_error";
		case HTTPRequest::RESULT_REDIRECT_LIMIT_REACHED:
			return "redirect_limit_reached";
		case HTTPRequest::RESULT_TIMEOUT:
			return "timeout";
		default:
			return "unknown";
	}
}

} // namespace sentry::util
