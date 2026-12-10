#pragma once

#ifdef TOOLS_ENABLED

#include "editor/setup/sentry_setup_page.h"

#include <godot_cpp/classes/accept_dialog.hpp>
#include <godot_cpp/classes/item_list.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/texture_rect.hpp>

using namespace godot;

class SentryComponentInstaller;
class SentrySetupComponentsPage;
class SentrySetupFinishPage;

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
		PAGE_FINISH,
		PAGE_MAX,
	};

private:
	ItemList *_page_list = nullptr;
	TextureRect *_logo = nullptr;
	Label *_heading = nullptr;
	VBoxContainer *_page_box = nullptr;
	Button *_back_button = nullptr;
	SentrySetupPage *_pages[PAGE_MAX] = {};
	SentrySetupComponentsPage *_components_page = nullptr;
	SentrySetupFinishPage *_finish_page = nullptr;
	int _current = PAGE_WELCOME;

	void _show_page(int p_page);
	// Updates the page list and tells the finish page which required pages are unfinished.
	void _update_progress();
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

	// Opens the page shown last in this editor session, or Welcome.
	void open();

	SentrySetupDialog();
};

#endif // TOOLS_ENABLED
