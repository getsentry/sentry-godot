#pragma once

#ifdef TOOLS_ENABLED

#include "editor/sdk_components/sentry_component_list.h"
#include "editor/setup/sentry_setup_page.h"

#include <godot_cpp/classes/accept_dialog.hpp>
#include <godot_cpp/classes/editor_file_dialog.hpp>
#include <godot_cpp/classes/menu_button.hpp>
#include <godot_cpp/templates/hash_map.hpp>

using namespace godot;

// Lets users select SDK components to install.
class SentrySetupComponentsPage : public SentrySetupPage {
	GDCLASS(SentrySetupComponentsPage, SentrySetupPage);

private:
	enum InstallMenuItem {
		INSTALL_FROM_FILE,
	};

	SentryComponentInstaller *_installer = nullptr;
	SentryComponentList *_list = nullptr;
	Button *_install_button = nullptr;
	MenuButton *_install_menu = nullptr;
	EditorFileDialog *_choose_archive_dialog = nullptr;
	AcceptDialog *_archive_error_dialog = nullptr;
	Label *_manage_hint = nullptr;
	// Component ID => selection state after the user's last toggle in this editor session.
	HashMap<String, bool> _choices;

	// A locked component is always selected: it's either required or already installed.
	bool _is_locked(const editor::sdk_components::Component &p_component) const;
	bool _is_selected(const editor::sdk_components::Component &p_component) const;
	void _update_selection();

	void _on_selection_toggled(const String &p_id, bool p_selected);
	void _on_component_changed(const String &p_id);
	void _on_install_pressed();
	void _on_install_menu_id_pressed(int p_id);
	void _on_archive_selected(const String &p_path);

protected:
	static void _bind_methods() {}
	void _notification(int p_what);

	virtual void _refresh() override;

public:
	virtual String get_title() const override { return "Install components"; }
	virtual bool is_required() const override { return true; }
	virtual bool is_finished() const override;

	void set_installer(SentryComponentInstaller *p_installer);

	SentrySetupComponentsPage();
};

#endif // TOOLS_ENABLED
