#pragma once

#ifdef TOOLS_ENABLED

#include "editor/sdk_components/sentry_component_manager.h"

#include <godot_cpp/classes/editor_export_plugin.hpp>
#include <godot_cpp/classes/editor_plugin.hpp>

using namespace godot;

class SentryEditorPlugin : public EditorPlugin {
	GDCLASS(SentryEditorPlugin, EditorPlugin);

private:
	Ref<EditorExportPlugin> _native_export_plugin;
	Ref<EditorExportPlugin> _android_export_plugin;
	Ref<EditorExportPlugin> _unix_export_plugin;
	Ref<EditorExportPlugin> _web_export_plugin;
	Ref<EditorExportPlugin> _ios_export_plugin;
	Ref<EditorExportPlugin> _macos_export_plugin;

	SentryComponentInstaller *_component_installer = nullptr;
	SentryComponentManager *_component_manager = nullptr;

	void _add_components_ui();
	void _remove_components_ui();
	void _show_component_manager();
	void _warn_about_components();

protected:
	static void _bind_methods() {}
	void _notification(int p_what);

public:
};

#endif // TOOLS_ENABLED
