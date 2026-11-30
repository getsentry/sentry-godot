#include "component_index.h"

#ifdef TOOLS_ENABLED

#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/json.hpp>
#include <godot_cpp/core/error_macros.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>

using namespace godot;

namespace {

constexpr const char *INDEX_PATH = "res://addons/sentry/components/index.json";

} // unnamed namespace

namespace editor::sdk_components {

ComponentIndex ComponentIndex::load() {
	ComponentIndex index;
	if (!FileAccess::file_exists(INDEX_PATH)) {
		return index;
	}

	const Variant parsed = JSON::parse_string(FileAccess::get_file_as_string(INDEX_PATH));
	const Variant entries = parsed.get_type() == Variant::DICTIONARY ? Dictionary(parsed).get("components", Variant()) : Variant();
	ERR_FAIL_COND_V_MSG(entries.get_type() != Variant::ARRAY, index, vformat("Sentry: Invalid component index at \"%s\".", INDEX_PATH));

	for (const Variant &entry : Array(entries)) {
		if (entry.get_type() != Variant::DICTIONARY) {
			continue;
		}
		const Dictionary dict = entry;
		Component component;
		component.id = dict.get("id", "");
		component.title = dict.get("title", "");
		component.description = dict.get("description", "");
		component.kind = dict.get("kind", "");
		component.version = dict.get("version", "");
		component.required = dict.get("required", false);
		component.url = dict.get("url", "");
		component.size = dict.get("size", 0);
		component.sha256 = dict.get("sha256", "");
		component.files = dict.get("files", PackedStringArray());
		if (!component.id.is_empty()) {
			index.components.push_back(component);
		}
	}
	return index;
}

const Component *ComponentIndex::find_by_file(const String &p_path) const {
	for (const Component &component : components) {
		if (component.files.has(p_path)) {
			return &component;
		}
	}
	return nullptr;
}

} // namespace editor::sdk_components

#endif // TOOLS_ENABLED
