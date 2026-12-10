// Tells how far the project has come through Sentry setup.

#pragma once

#ifdef TOOLS_ENABLED

#include <godot_cpp/variant/string.hpp>

namespace editor::setup {

bool is_show_on_start_enabled();
void set_show_on_start_enabled(bool p_show);

// Whether the project settings hold a valid DSN.
bool is_sentry_project_connected();
// Returns the DSN in the project settings, without surrounding whitespace.
godot::String get_dsn();
// Saves the DSN to the project settings. Returns false if saving failed.
bool save_dsn(const godot::String &p_dsn);

// Returns true if all installed components are up to date and all components required by
// the SDK or an enabled feature are installed.
bool are_components_ready();

// Whether the required setup steps are done, judged from the project alone.
bool is_setup_complete();

} // namespace editor::setup

#endif // TOOLS_ENABLED
