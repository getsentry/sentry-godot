#include "sentry_editor_plugin.h"

#ifdef TOOLS_ENABLED

#include "editor/sdk_components/component_state.h"
#include "editor/sentry_editor_export_plugin_android.h"
#include "editor/sentry_editor_export_plugin_ios.h"
#include "editor/sentry_editor_export_plugin_macos.h"
#include "editor/sentry_editor_export_plugin_native.h"
#include "editor/sentry_editor_export_plugin_unix.h"
#include "editor/sentry_editor_export_plugin_web.h"
#include "sentry/logging/print.h"

#include <godot_cpp/classes/editor_command_palette.hpp>
#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/popup_menu.hpp>
#include <godot_cpp/classes/v_box_container.hpp>

namespace {

constexpr const char *TOOLS_SUBMENU = "Sentry";
constexpr const char *COMPONENTS_COMMAND_KEY = "sentry/manage_components";

} // unnamed namespace

void SentryEditorPlugin::_add_components_ui() {
	const Callable show_dialog = callable_mp(this, &SentryEditorPlugin::_show_components_dialog);

	PopupMenu *submenu = memnew(PopupMenu);
	submenu->add_item("Manage Components...");
	submenu->connect("id_pressed", show_dialog.unbind(1));
	add_tool_submenu_item(TOOLS_SUBMENU, submenu);

	EditorInterface::get_singleton()->get_command_palette()->add_command(
			"Sentry: Manage Components", COMPONENTS_COMMAND_KEY, show_dialog);
}

void SentryEditorPlugin::_remove_components_ui() {
	EditorInterface::get_singleton()->get_command_palette()->remove_command(COMPONENTS_COMMAND_KEY);
	remove_tool_menu_item(TOOLS_SUBMENU);

	if (_components_dialog) {
		_components_dialog->queue_free();
		_components_dialog = nullptr;
		_component_list = nullptr;
		_choose_archive_dialog = nullptr;
		_archive_error_dialog = nullptr;
	}
	if (_component_installer) {
		_component_installer->queue_free();
		_component_installer = nullptr;
	}
}

void SentryEditorPlugin::_show_components_dialog() {
	if (!_components_dialog) {
		_component_installer = memnew(SentryComponentInstaller);
		add_child(_component_installer);

		_component_list = memnew(SentryComponentList);
		_component_list->set_installer(_component_installer);

		_components_dialog = memnew(AcceptDialog);
		_components_dialog->set_title("Sentry Components");
		_components_dialog->set_ok_button_text("Close");

		Button *archive_button = memnew(Button);
		archive_button->set_text("Install from File...");
		archive_button->set_tooltip_text("Install a component from an archive downloaded in the browser.");
		archive_button->set_h_size_flags(Control::SIZE_EXPAND | Control::SIZE_SHRINK_END);
		archive_button->connect("pressed", callable_mp(this, &SentryEditorPlugin::_show_archive_dialog));

		HBoxContainer *toolbar = memnew(HBoxContainer);
		toolbar->add_child(archive_button);

		Label *section_label = memnew(Label);
		section_label->set_text("SDK Components");
		section_label->add_theme_font_override("font",
				EditorInterface::get_singleton()->get_base_control()->get_theme_font("bold", "EditorFonts"));

		_component_list->set_v_size_flags(Control::SIZE_EXPAND_FILL);

		VBoxContainer *content = memnew(VBoxContainer);
		content->add_child(toolbar);
		content->add_child(section_label);
		content->add_child(_component_list);
		_components_dialog->add_child(content);
		EditorInterface::get_singleton()->get_base_control()->add_child(_components_dialog);

		_choose_archive_dialog = memnew(EditorFileDialog);
		_choose_archive_dialog->set_access(EditorFileDialog::ACCESS_FILESYSTEM);
		_choose_archive_dialog->set_file_mode(EditorFileDialog::FILE_MODE_OPEN_FILE);
		_choose_archive_dialog->add_filter("*.zip", "Sentry SDK component archive");
		_components_dialog->add_child(_choose_archive_dialog);
		_choose_archive_dialog->connect("file_selected", callable_mp(this, &SentryEditorPlugin::_on_archive_selected));

		_archive_error_dialog = memnew(AcceptDialog);
		_archive_error_dialog->set_title("Sentry Components");
		_components_dialog->add_child(_archive_error_dialog);
	}

	_component_list->refresh();
	const float scale = EditorInterface::get_singleton()->get_editor_scale();
	_components_dialog->popup_centered_clamped(Vector2i(640, 480) * scale, 0.8);
}

void SentryEditorPlugin::_show_archive_dialog() {
	const float scale = EditorInterface::get_singleton()->get_editor_scale();
	_choose_archive_dialog->popup_centered_clamped(Vector2i(800, 600) * scale, 0.8);
}

void SentryEditorPlugin::_on_archive_selected(const String &p_path) {
	const String error = _component_installer->install_from_archive(p_path);
	if (!error.is_empty()) {
		_archive_error_dialog->set_text(error);
		// Without this, the dialog opens at its previous size instead of fitting the text.
		_archive_error_dialog->reset_size();
		_archive_error_dialog->popup_centered();
	}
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

			_add_components_ui();
			_warn_about_components();
		} break;

		case NOTIFICATION_EXIT_TREE: {
			_remove_components_ui();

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
