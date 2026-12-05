#pragma once

#ifdef TOOLS_ENABLED

#include "editor/sdk_components/sentry_component_installer.h"
#include "editor/sdk_components/sentry_component_list.h"

#include <godot_cpp/classes/accept_dialog.hpp>
#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/editor_file_dialog.hpp>
#include <godot_cpp/classes/label.hpp>

using namespace godot;

// The dialog that lists the SDK components and lets the user install, update and remove them.
// The installer is not owned by the dialog and must outlive it.
class SentryComponentManager : public AcceptDialog {
	GDCLASS(SentryComponentManager, AcceptDialog);

private:
	SentryComponentInstaller *_installer = nullptr;
	SentryComponentList *_list = nullptr;
	Button *_install_from_file_button = nullptr;
	Label *_section_label = nullptr;
	EditorFileDialog *_choose_archive_dialog = nullptr;
	AcceptDialog *_archive_error_dialog = nullptr;

	void _show_choose_archive_dialog();
	void _on_archive_selected(const String &p_path);

protected:
	static void _bind_methods() {}

public:
	virtual void _ready() override;

	// Required before dialog is used.
	void set_installer(SentryComponentInstaller *p_installer);

	// Shows the dialog with the current state of the components.
	void open();

	SentryComponentManager();
};

#endif // TOOLS_ENABLED
