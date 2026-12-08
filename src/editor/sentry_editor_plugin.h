#pragma once

#ifdef TOOLS_ENABLED

#include "editor/sdk_components/sentry_component_manager.h"
#include "editor/setup/sentry_setup_dialog.h"

#include <godot_cpp/classes/editor_export_plugin.hpp>
#include <godot_cpp/classes/editor_plugin.hpp>

using namespace godot;

class SentryEditorPlugin : public EditorPlugin {
	GDCLASS(SentryEditorPlugin, EditorPlugin);

private:
	enum ToolsMenu {
		TOOLS_MENU_SETUP,
		TOOLS_MENU_COMPONENTS,
	};

	Ref<EditorExportPlugin> _native_export_plugin;
	Ref<EditorExportPlugin> _android_export_plugin;
	Ref<EditorExportPlugin> _unix_export_plugin;
	Ref<EditorExportPlugin> _web_export_plugin;
	Ref<EditorExportPlugin> _ios_export_plugin;
	Ref<EditorExportPlugin> _macos_export_plugin;

	SentryComponentInstaller *_component_installer = nullptr;
	SentryComponentManager *_component_manager = nullptr;
	SentrySetupDialog *_setup_dialog = nullptr;

	void _add_tools_ui();
	void _remove_tools_ui();
	void _on_tools_menu_id_pressed(int p_id);
	SentryComponentInstaller *_get_component_installer();
	void _show_component_manager();
	SentrySetupDialog *_get_setup_dialog();
	void _show_setup();
	void _show_setup_on_start();
	void _warn_about_components();

protected:
	static void _bind_methods() {}
	void _notification(int p_what);

public:
};

#endif // TOOLS_ENABLED
