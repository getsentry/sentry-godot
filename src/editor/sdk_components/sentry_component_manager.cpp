#include "sentry_component_manager.h"

#ifdef TOOLS_ENABLED

#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/v_box_container.hpp>

void SentryComponentManager::_show_choose_archive_dialog() {
	const float scale = EditorInterface::get_singleton()->get_editor_scale();
	_choose_archive_dialog->popup_centered_clamped(Vector2i(800, 600) * scale, 0.8);
}

void SentryComponentManager::_on_archive_selected(const String &p_path) {
	const String error = _installer->install_from_archive(p_path);
	if (!error.is_empty()) {
		_archive_error_dialog->set_text(error);
		_archive_error_dialog->reset_size();
		_archive_error_dialog->popup_centered();
	}
}

void SentryComponentManager::set_installer(SentryComponentInstaller *p_installer) {
	_installer = p_installer;
	_list->set_installer(p_installer);
}

void SentryComponentManager::open() {
	_list->refresh();
	const float scale = EditorInterface::get_singleton()->get_editor_scale();
	popup_centered_clamped(Vector2i(800, 600) * scale, 0.8);
}

void SentryComponentManager::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_READY: {
			_install_from_file_button->connect("pressed", callable_mp(this, &SentryComponentManager::_show_choose_archive_dialog));
			_choose_archive_dialog->connect("file_selected", callable_mp(this, &SentryComponentManager::_on_archive_selected));
		} break;
		case NOTIFICATION_THEME_CHANGED: {
			_section_label->add_theme_font_override("font", get_theme_font("bold", "EditorFonts"));
		} break;
	}
}

SentryComponentManager::SentryComponentManager() {
	set_title("Sentry Components");
	set_ok_button_text("Close");

	VBoxContainer *content = memnew(VBoxContainer);
	add_child(content);

	HBoxContainer *toolbar = memnew(HBoxContainer);
	content->add_child(toolbar);

	_section_label = memnew(Label);
	_section_label->set_text("SDK Components");
	_section_label->set_h_size_flags(Control::SIZE_EXPAND_FILL);
	toolbar->add_child(_section_label);

	_install_from_file_button = memnew(Button);
	_install_from_file_button->set_text("Install from File...");
	_install_from_file_button->set_tooltip_text("Install a component from an archive downloaded in the browser.");
	toolbar->add_child(_install_from_file_button);

	Control *spacer = memnew(Control);
	spacer->set_custom_minimum_size(Vector2(0, 4) * EditorInterface::get_singleton()->get_editor_scale());
	content->add_child(spacer);

	_list = memnew(SentryComponentList);
	_list->set_v_size_flags(Control::SIZE_EXPAND_FILL);
	content->add_child(_list);

	_choose_archive_dialog = memnew(EditorFileDialog);
	_choose_archive_dialog->set_access(EditorFileDialog::ACCESS_FILESYSTEM);
	_choose_archive_dialog->set_file_mode(EditorFileDialog::FILE_MODE_OPEN_FILE);
	_choose_archive_dialog->add_filter("*.zip", "Sentry SDK component archive");
	add_child(_choose_archive_dialog);

	_archive_error_dialog = memnew(AcceptDialog);
	_archive_error_dialog->set_title("Sentry Components");
	add_child(_archive_error_dialog);
}

#endif // TOOLS_ENABLED
