#include "setup_status.h"

#ifdef TOOLS_ENABLED

#include "editor/sdk_components/component_index.h"
#include "editor/sdk_components/component_state.h"
#include "editor/setup/setup_features.h"
#include "sentry/engine_lifecycle/engine_lifecycle.h"

#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/classes/reg_ex.hpp>
#include <godot_cpp/classes/reg_ex_match.hpp>

using namespace godot;
using namespace editor::sdk_components;
using namespace editor::setup;

namespace {

Ref<RegEx> _dsn_pattern;

void _clear_dsn_pattern() {
	_dsn_pattern.unref();
}

constexpr const char *SHOW_ON_START_SETTING = "sentry/editor/show_setup_on_start";

// TODO: SentryOptions could expose the project setting key for each option
//       so the editor plugin code could reuse it.
constexpr const char *DSN_SETTING = "sentry/options/dsn";

// Checks the DSN format only.
bool _is_valid_dsn(const String &p_dsn) {
	if (_dsn_pattern.is_null()) {
		_dsn_pattern = RegEx::create_from_string(R"(\Ahttps?://[^@/\s?#]+@[^@/\s?#]+/(?:[^\s?#]*/)?[0-9]+\z)");
		sentry::engine_lifecycle::add_module_termination_callback(callable_mp_static(&_clear_dsn_pattern));
	}
	return _dsn_pattern->search(p_dsn).is_valid();
}

// Returns true if all installed components are up to date and all components required by
// the SDK or an enabled feature are installed.
bool _are_components_ready() {
	const ComponentIndex index = ComponentIndex::load();
	for (const Component &component : index.get_components()) {
		const ComponentState state = get_state(component);
		const bool wanted = component.required ||
				state != ComponentState::NOT_INSTALLED ||
				find_enabled_feature_needing(component.id) != FEATURE_NONE;
		if (wanted && state != ComponentState::INSTALLED) {
			return false;
		}
	}
	return true;
}

} // unnamed namespace

namespace editor::setup {

bool is_show_on_start_enabled() {
	ProjectSettings *settings = ProjectSettings::get_singleton();
	const bool show_on_start = settings->get_setting(SHOW_ON_START_SETTING, true);
	if (settings->has_setting(SHOW_ON_START_SETTING)) {
		// Restore the internal flag after loading.
		settings->set_as_internal(SHOW_ON_START_SETTING, true);
	}
	return show_on_start;
}

void set_show_on_start_enabled(bool p_show) {
	ProjectSettings *settings = ProjectSettings::get_singleton();
	settings->set_setting(SHOW_ON_START_SETTING, p_show);
	settings->set_as_internal(SHOW_ON_START_SETTING, true);
	settings->save();
}

bool is_sentry_project_connected() {
	return _is_valid_dsn(get_dsn());
}

String get_dsn() {
	return String(ProjectSettings::get_singleton()->get_setting(DSN_SETTING, String())).strip_edges();
}

bool save_dsn(const String &p_dsn) {
	const String previous_dsn = get_dsn();
	if (p_dsn == previous_dsn) {
		return true;
	}
	ProjectSettings *settings = ProjectSettings::get_singleton();
	settings->set_setting(DSN_SETTING, p_dsn);
	if (settings->save() != OK) {
		settings->set_setting(DSN_SETTING, previous_dsn);
		return false;
	}
	return true;
}

bool is_setup_complete() {
	return is_sentry_project_connected() && _are_components_ready();
}

} // namespace editor::setup

#endif // TOOLS_ENABLED
