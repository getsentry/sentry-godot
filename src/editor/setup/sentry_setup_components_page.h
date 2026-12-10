#pragma once

#ifdef TOOLS_ENABLED

#include "editor/sdk_components/sentry_component_list.h"
#include "editor/setup/sentry_setup_page.h"

#include <godot_cpp/templates/hash_map.hpp>

using namespace godot;

// Lets users select SDK components to install or update.
class SentrySetupComponentsPage : public SentrySetupPage {
	GDCLASS(SentrySetupComponentsPage, SentrySetupPage);

private:
	SentryComponentInstaller *_installer = nullptr;
	SentryComponentList *_list = nullptr;
	Button *_install_button = nullptr;
	Label *_manage_hint = nullptr;
	// Component ID => selection state after the user's last toggle in this editor session.
	HashMap<String, bool> _choices;

	// A locked component is always selected: it is either required or already installed.
	bool _is_locked(const editor::sdk_components::Component &p_component) const;
	bool _is_selected(const editor::sdk_components::Component &p_component) const;
	void _update_selection();

	void _on_selection_toggled(const String &p_id, bool p_selected);
	void _on_component_changed(const String &p_id);
	void _on_install_pressed();

protected:
	static void _bind_methods() {}
	void _notification(int p_what);

	virtual void _refresh() override;

public:
	virtual String get_title() const override { return "Install components"; }
	virtual bool is_required() const override { return true; }
	// Finished when every selected component is installed and current, or being installed.
	virtual bool is_finished() const override;

	void set_installer(SentryComponentInstaller *p_installer);

	SentrySetupComponentsPage();
};

#endif // TOOLS_ENABLED
