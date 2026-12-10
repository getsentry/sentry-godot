#include "editor_utils.h"

#ifdef TOOLS_ENABLED

#include <godot_cpp/classes/accept_dialog.hpp>

namespace editor {

void show_alert(godot::Node *p_parent, const godot::String &p_title, const godot::String &p_message) {
	ERR_FAIL_NULL(p_parent);
	godot::AcceptDialog *alert = memnew(godot::AcceptDialog);
	alert->set_title(p_title);
	alert->set_text(p_message);
	p_parent->add_child(alert);
	alert->popup_centered();
	alert->connect("visibility_changed", godot::Callable(alert, "queue_free"), godot::Object::CONNECT_ONE_SHOT);
}

} // namespace editor

#endif // TOOLS_ENABLED
