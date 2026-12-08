#pragma once

#ifdef TOOLS_ENABLED

#include "editor/sdk_components/component_index.h"
#include "editor/sdk_components/sentry_component_installer.h"

#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/link_button.hpp>
#include <godot_cpp/classes/progress_bar.hpp>
#include <godot_cpp/classes/scroll_container.hpp>
#include <godot_cpp/classes/v_box_container.hpp>

using namespace godot;

// A UI control that lists the components from the index, one card each,
// with a button to install, update or remove the component.
class SentryComponentList : public ScrollContainer {
	GDCLASS(SentryComponentList, ScrollContainer);

private:
	struct Card {
		editor::sdk_components::Component component;
		Label *state = nullptr;
		ProgressBar *progress = nullptr;
		Button *remove = nullptr;
		Button *action = nullptr;
		Label *footer = nullptr;
		Label *error = nullptr;
		LinkButton *error_link = nullptr;
	};

	SentryComponentInstaller *_installer = nullptr;
	VBoxContainer *_cards_box = nullptr;
	Vector<Card> _cards;
	Ref<StyleBox> _card_style;

	void _add_card(const editor::sdk_components::Component &p_component);
	void _update_card(const Card &p_card);
	const Card *_find_card(const String &p_id) const;
	void _on_action_pressed(const String &p_id);
	void _on_remove_pressed(const String &p_id);
	void _on_component_changed(const String &p_id);

protected:
	static void _bind_methods() {}
	void _notification(int p_what);

public:
	virtual void _process(double p_delta) override;

	void set_installer(SentryComponentInstaller *p_installer);

	void refresh();

	SentryComponentList();
};

#endif // TOOLS_ENABLED
