#include "setup_status.h"

#ifdef TOOLS_ENABLED

#include "sentry/engine_lifecycle/engine_lifecycle.h"

#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/classes/reg_ex.hpp>
#include <godot_cpp/classes/reg_ex_match.hpp>

using namespace godot;

namespace {

Ref<RegEx> _dsn_pattern;

void _clear_dsn_pattern() {
	_dsn_pattern.unref();
}

constexpr const char *SHOW_ON_START_SETTING = "sentry/editor/show_setup_on_start";

// TODO: SentryOptions could expose the project setting key for each option
//       so the editor plugin code could reuse it.
constexpr const char *DSN_SETTING = "sentry/options/dsn";

} // unnamed namespace

namespace editor::setup {

bool is_valid_dsn(const String &p_dsn) {
	if (_dsn_pattern.is_null()) {
		_dsn_pattern = RegEx::create_from_string(R"(\Ahttps?://[^@/\s?#]+@[^@/\s?#]+/(?:[^\s?#]*/)?[0-9]+\z)");
		sentry::engine_lifecycle::add_module_termination_callback(callable_mp_static(&_clear_dsn_pattern));
	}
	return _dsn_pattern->search(p_dsn).is_valid();
}

bool is_auto_open_enabled() {
	ProjectSettings *settings = ProjectSettings::get_singleton();
	const bool show_on_start = settings->get_setting(SHOW_ON_START_SETTING, true);
	if (settings->has_setting(SHOW_ON_START_SETTING)) {
		// Restore the internal flag after loading.
		settings->set_as_internal(SHOW_ON_START_SETTING, true);
	}
	return show_on_start;
}

bool set_auto_open_enabled(bool p_enabled) {
	if (!save_project_setting(SHOW_ON_START_SETTING, p_enabled)) {
		return false;
	}
	ProjectSettings::get_singleton()->set_as_internal(SHOW_ON_START_SETTING, true);
	return true;
}

bool is_sentry_project_connected() {
	return is_valid_dsn(get_dsn());
}

String get_dsn() {
	return String(ProjectSettings::get_singleton()->get_setting(DSN_SETTING, String())).strip_edges();
}

bool save_dsn(const String &p_dsn) {
	return p_dsn == get_dsn() || save_project_setting(DSN_SETTING, p_dsn);
}

bool save_project_setting(const String &p_name, const Variant &p_value) {
	ProjectSettings *settings = ProjectSettings::get_singleton();
	const Variant previous = settings->get_setting(p_name);
	if (p_value == previous) {
		return true;
	}
	settings->set_setting(p_name, p_value);
	if (settings->save() != OK) {
		settings->set_setting(p_name, previous);
		return false;
	}
	return true;
}

} // namespace editor::setup

#endif // TOOLS_ENABLED
