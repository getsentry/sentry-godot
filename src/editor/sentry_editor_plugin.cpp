#include "sentry_editor_plugin.h"

#ifdef TOOLS_ENABLED

#include "editor/sdk_components/component_state.h"
#include "editor/sentry_editor_export_plugin_android.h"
#include "editor/sentry_editor_export_plugin_ios.h"
#include "editor/sentry_editor_export_plugin_macos.h"
#include "editor/sentry_editor_export_plugin_native.h"
#include "editor/sentry_editor_export_plugin_unix.h"
#include "editor/sentry_editor_export_plugin_web.h"
#include "editor/setup/setup_status.h"
#include "sentry/logging/print.h"

#include <godot_cpp/classes/display_server.hpp>
#include <godot_cpp/classes/editor_command_palette.hpp>
#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/classes/popup_menu.hpp>

namespace {

constexpr const char *TOOLS_SUBMENU = "Sentry";
constexpr const char *SETUP_COMMAND_KEY = "sentry/setup";
constexpr const char *COMPONENTS_COMMAND_KEY = "sentry/manage_components";

} // unnamed namespace

void SentryEditorPlugin::_add_tools_ui() {
	PopupMenu *submenu = memnew(PopupMenu);
	submenu->add_item("Setup...", TOOLS_MENU_SETUP);
	submenu->add_item("Manage Components...", TOOLS_MENU_COMPONENTS);
	submenu->connect("id_pressed", callable_mp(this, &SentryEditorPlugin::_on_tools_menu_id_pressed));
	add_tool_submenu_item(TOOLS_SUBMENU, submenu);

	EditorCommandPalette *palette = EditorInterface::get_singleton()->get_command_palette();
	palette->add_command("Sentry: Setup", SETUP_COMMAND_KEY, callable_mp(this, &SentryEditorPlugin::_show_setup));
	palette->add_command("Sentry: Manage Components", COMPONENTS_COMMAND_KEY, callable_mp(this, &SentryEditorPlugin::_show_component_manager));
}

void SentryEditorPlugin::_remove_tools_ui() {
	EditorCommandPalette *palette = EditorInterface::get_singleton()->get_command_palette();
	palette->remove_command(SETUP_COMMAND_KEY);
	palette->remove_command(COMPONENTS_COMMAND_KEY);
	remove_tool_menu_item(TOOLS_SUBMENU);

	if (_setup_dialog) {
		_setup_dialog->queue_free();
		_setup_dialog = nullptr;
	}
	if (_component_manager) {
		_component_manager->queue_free();
		_component_manager = nullptr;
	}
	if (_component_installer) {
		_component_installer->queue_free();
		_component_installer = nullptr;
	}
}

void SentryEditorPlugin::_on_tools_menu_id_pressed(int p_id) {
	switch (p_id) {
		case TOOLS_MENU_SETUP: {
			_show_setup();
		} break;
		case TOOLS_MENU_COMPONENTS: {
			_show_component_manager();
		} break;
	}
}

SentryComponentInstaller *SentryEditorPlugin::_get_component_installer() {
	if (!_component_installer) {
		_component_installer = memnew(SentryComponentInstaller);
		add_child(_component_installer);
	}
	return _component_installer;
}

void SentryEditorPlugin::_show_component_manager() {
	if (!_component_manager) {
		_component_manager = memnew(SentryComponentManager);
		_component_manager->set_installer(_get_component_installer());
		EditorInterface::get_singleton()->get_base_control()->add_child(_component_manager);
	}
	_component_manager->open();
}

SentrySetupDialog *SentryEditorPlugin::_get_setup_dialog() {
	if (!_setup_dialog) {
		_setup_dialog = memnew(SentrySetupDialog);
		_setup_dialog->set_installer(_get_component_installer());
		EditorInterface::get_singleton()->get_base_control()->add_child(_setup_dialog);
	}
	return _setup_dialog;
}

void SentryEditorPlugin::_show_setup() {
	_get_setup_dialog()->open_first_unfinished();
}

void SentryEditorPlugin::_show_setup_on_start() {
	if (DisplayServer::get_singleton()->get_name() == "headless" ||
			!editor::setup::should_show_setup_dialog() ||
			editor::setup::is_setup_complete()) {
		return;
	}
	_get_setup_dialog()->open(SentrySetupDialog::PAGE_WELCOME);
}

void SentryEditorPlugin::_warn_about_components() {
	using namespace editor::sdk_components;

	PackedStringArray problems;
	const ComponentIndex index = ComponentIndex::load();
	for (const Component &component : index.get_components()) {
		const ComponentState state = get_state(component);
		if (state == ComponentState::OUTDATED) {
			problems.push_back(vformat("%s (update required)", component.title));
		} else if (state == ComponentState::NOT_INSTALLED && component.required) {
			problems.push_back(vformat("%s (not installed)", component.title));
		}
	}
	if (!problems.is_empty()) {
		WARN_PRINT(vformat("Sentry: Components need attention: %s. Open Project > Tools > Sentry > Manage Components.",
				String(", ").join(problems)));
	}
}

void SentryEditorPlugin::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
			sentry::logging::print_debug("adding export plugins");

			if (_native_export_plugin.is_null()) {
				_native_export_plugin = Ref(memnew(SentryEditorExportPluginNative));
			}
			add_export_plugin(_native_export_plugin);

			if (_android_export_plugin.is_null()) {
				_android_export_plugin = Ref(memnew(SentryEditorExportPluginAndroid));
			}
			add_export_plugin(_android_export_plugin);

#ifndef WINDOWS_ENABLED
			if (_unix_export_plugin.is_null()) {
				_unix_export_plugin = Ref(memnew(SentryEditorExportPluginUnix));
			}
			add_export_plugin(_unix_export_plugin);
#endif

			if (_web_export_plugin.is_null()) {
				_web_export_plugin = Ref(memnew(SentryEditorExportPluginWeb));
			}
			add_export_plugin(_web_export_plugin);

			if (_ios_export_plugin.is_null()) {
				_ios_export_plugin = Ref(memnew(SentryEditorExportPluginIOS));
			}
			add_export_plugin(_ios_export_plugin);

			if (_macos_export_plugin.is_null()) {
				_macos_export_plugin = Ref(memnew(SentryEditorExportPluginMacOS));
			}
			add_export_plugin(_macos_export_plugin);

			_add_tools_ui();
			_warn_about_components();
			callable_mp(this, &SentryEditorPlugin::_show_setup_on_start).call_deferred();
		} break;

		case NOTIFICATION_EXIT_TREE: {
			_remove_tools_ui();

			if (_native_export_plugin.is_valid()) {
				remove_export_plugin(_native_export_plugin);
				_native_export_plugin.unref();
			}

			if (_android_export_plugin.is_valid()) {
				remove_export_plugin(_android_export_plugin);
				_android_export_plugin.unref();
			}

#ifndef WINDOWS_ENABLED
			if (_unix_export_plugin.is_valid()) {
				remove_export_plugin(_unix_export_plugin);
				_unix_export_plugin.unref();
			}
#endif

			if (_web_export_plugin.is_valid()) {
				remove_export_plugin(_web_export_plugin);
				_web_export_plugin.unref();
			}

			if (_ios_export_plugin.is_valid()) {
				remove_export_plugin(_ios_export_plugin);
				_ios_export_plugin.unref();
			}

			if (_macos_export_plugin.is_valid()) {
				remove_export_plugin(_macos_export_plugin);
				_macos_export_plugin.unref();
			}
		} break;
	}
}

#endif // TOOLS_ENABLED
