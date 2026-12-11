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

	void _show_settings_save_error(const String &p_message = "Could not save this change in Project Settings.");
	virtual void _refresh() {}
	void _emit_status_changed() { emit_signal("status_changed"); }

	// Starts a section with a heading.
	void _add_section_title(const String &p_title, Container *p_parent = nullptr);
	// Adds a paragraph of plain text.
	Label *_add_text(const String &p_text);
	// Adds formatted text with optional inline links.
	RichTextLabel *_add_rich_text(const String &p_bbcode);
	// Adds a standalone link.
	LinkButton *_add_link(const String &p_text, const String &p_uri);
	// Aligns a control with the page text.
	void _add_aligned(Control *p_control);

public:
	virtual String get_title() const { return String(); }
	// Whether this page must be finished to complete setup.
	virtual bool is_required() const { return false; }
	// Whether the user has completed this setup step.
	// By default, opening a page marks it as finished.
	virtual bool is_finished() const { return _opened; }

	// Called when the dialog shows the page.
	void open();
};

#endif // TOOLS_ENABLED
