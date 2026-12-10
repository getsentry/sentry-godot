#pragma once

#ifdef TOOLS_ENABLED

#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/link_button.hpp>
#include <godot_cpp/classes/rich_text_label.hpp>
#include <godot_cpp/classes/v_box_container.hpp>

using namespace godot;

// A page of the setup dialog.
// A page with a task is finished when the task is; others are finished once opened.
class SentrySetupPage : public VBoxContainer {
	GDCLASS(SentrySetupPage, VBoxContainer);

private:
	Vector<Label *> _section_titles;
	Vector<RichTextLabel *> _rich_texts;
	bool _opened = false;

protected:
	static void _bind_methods();
	void _notification(int p_what);

	// Updates the page from the project before it is shown.
	virtual void _refresh() {}
	// Call when whether the page is finished may have changed.
	void _emit_status_changed() { emit_signal("status_changed"); }

	void _add_section_title(const String &p_title, Container *p_parent = nullptr);
	// Adds a label that wraps to the page width.
	Label *_add_text(const String &p_text);
	// Adds a BBCode label that wraps to the page width and opens its links in the browser.
	RichTextLabel *_add_rich_text(const String &p_bbcode);
	LinkButton *_add_link(const String &p_text, const String &p_uri);
	// Adds a control lined up with the labels, which the editor theme pads.
	void _add_aligned(Control *p_control);

public:
	virtual String get_title() const { return String(); }
	// Setup is complete when every required page is finished.
	virtual bool is_required() const { return false; }
	// A page that asks for nothing is finished once opened.
	virtual bool is_finished() const { return _opened; }

	// Called when the dialog shows the page.
	void open();
};

#endif // TOOLS_ENABLED
