#pragma once

#ifdef TOOLS_ENABLED

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/variant/string.hpp>

namespace editor {

void show_alert(godot::Node *p_parent, const godot::String &p_title, const godot::String &p_message);

} // namespace editor

#endif // TOOLS_ENABLED
