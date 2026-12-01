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

Component Component::from_json(const Dictionary &p_parsed_json) {
	Component component;
	component.id = p_parsed_json.get("id", "");
	component.title = p_parsed_json.get("title", "");
	component.description = p_parsed_json.get("description", "");
	component.kind = p_parsed_json.get("kind", "");
	component.version = p_parsed_json.get("version", "");
	component.required = p_parsed_json.get("required", false);
	component.url = p_parsed_json.get("url", "");
	component.size = p_parsed_json.get("size", 0);
	component.sha256 = p_parsed_json.get("sha256", "");
	component.files = p_parsed_json.get("files", PackedStringArray());
	return component;
}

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
		const Component component = Component::from_json(entry);
		if (!component.id.is_empty()) {
			index.components.push_back(component);
		}
	}
	return index;
}

const Component *ComponentIndex::find_by_id(const String &p_id) const {
	for (const Component &component : components) {
		if (component.id == p_id) {
			return &component;
		}
	}
	return nullptr;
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
