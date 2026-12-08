#pragma once

#ifdef TOOLS_ENABLED

#include "editor/setup/sentry_setup_components_page.h"
#include "editor/setup/sentry_setup_page.h"

#include <godot_cpp/classes/accept_dialog.hpp>
#include <godot_cpp/classes/item_list.hpp>
#include <godot_cpp/classes/label.hpp>

using namespace godot;

// Walks the user through first-time SDK setup.
// Split into pages, listed on the left; any page can be opened from the list.
class SentrySetupDialog : public AcceptDialog {
	GDCLASS(SentrySetupDialog, AcceptDialog);

public:
	enum PageIndex {
		PAGE_WELCOME,
		PAGE_CONNECT,
		PAGE_FEATURES,
		PAGE_COMPONENTS,
		PAGE_NEXT_STEPS,
		PAGE_MAX,
	};

private:
	ItemList *_page_list = nullptr;
	Label *_heading = nullptr;
	VBoxContainer *_page_box = nullptr;
	Button *_back_button = nullptr;
	SentrySetupPage *_pages[PAGE_MAX] = {};
	SentrySetupComponentsPage *_components_page = nullptr;
	int _current = PAGE_WELCOME;
	bool _opened[PAGE_MAX] = {};

	bool _is_page_finished(int p_page) const;
	void _show_page(int p_page);
	void _update_page_list();
	void _update_buttons();

	void _on_next_pressed();
	void _on_back_pressed();
	void _on_page_selected(int p_index);

protected:
	static void _bind_methods() {}
	void _notification(int p_what);

public:
	void set_installer(SentryComponentInstaller *p_installer);

	void open(int p_page);
	// Opens the first step that is not finished, or Welcome when none is.
	void open_first_unfinished();

	SentrySetupDialog();
};

#endif // TOOLS_ENABLED
