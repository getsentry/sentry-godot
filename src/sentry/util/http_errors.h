#pragma once

#include <cstdint>

namespace sentry::util {

// Names an HTTPRequest::Result error in snake_case, such as "cant_connect".
// Returns "unknown" for a value that is not an error result.
const char *http_request_error(int64_t p_result);

} // namespace sentry::util
