#pragma once

#ifdef TOOLS_ENABLED

#include <godot_cpp/templates/vector.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>

// Components are parts of the SDK shipped as separate downloads, such as crash
// handlers. The packaged addon lists them in an index, generated from
// packaging/components.yaml.
namespace editor::sdk_components {

// A downloadable part of the SDK, as listed in the index.json, which is
// generated from packaging/components.yaml.
struct Component {
	godot::String id;
	godot::String title;
	godot::String description;
	godot::String kind;
	godot::String version;
	bool required = false;
	godot::String url;
	int64_t size = 0;
	godot::String sha256;
	// Project-relative paths of the component files.
	godot::PackedStringArray files;

	// Reads a component from parsed JSON: an index entry or an installed record.
	static Component from_json(const godot::Dictionary &p_parsed_json);
};

// Component definitions loaded from the addon's addons/sentry/components/index.json.
class ComponentIndex {
public:
	// Empty when there is no index, as in a development tree.
	static ComponentIndex load();

	// Returns all components in index order; empty if there is no index (as in a development tree).
	const godot::Vector<Component> &get_components() const { return components; }

	// Returns the component with the given id, or nullptr.
	const Component *find_by_id(const godot::String &p_id) const;

	// Returns the component that ships the project-relative path, or nullptr.
	const Component *find_by_file(const godot::String &p_path) const;

private:
	godot::Vector<Component> components;
};

} // namespace editor::sdk_components

#endif // TOOLS_ENABLED
