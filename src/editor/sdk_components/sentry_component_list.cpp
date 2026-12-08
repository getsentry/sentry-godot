#include "sentry_component_list.h"

#ifdef TOOLS_ENABLED

#include "editor/sdk_components/component_state.h"

#include <godot_cpp/classes/editor_interface.hpp>
#include <godot_cpp/classes/h_box_container.hpp>
#include <godot_cpp/classes/margin_container.hpp>
#include <godot_cpp/classes/panel_container.hpp>
#include <godot_cpp/classes/style_box_flat.hpp>

using namespace editor::sdk_components;

void SentryComponentList::_add_card(const Component &p_component) {
	const float scale = EditorInterface::get_singleton()->get_editor_scale();

	PanelContainer *panel = memnew(PanelContainer);
	panel->add_theme_stylebox_override("panel", _card_style);
	_cards_box->add_child(panel);

	VBoxContainer *content = memnew(VBoxContainer);
	panel->add_child(content);

	HBoxContainer *header = memnew(HBoxContainer);
	content->add_child(header);

	Card card;
	card.component = p_component;

	if (_selection_mode) {
		card.select = memnew(CheckBox);
		card.select->connect("toggled", callable_mp(this, &SentryComponentList::_on_select_toggled).bind(p_component.id));
		header->add_child(card.select);
	}

	Label *title = memnew(Label);
	title->set_text(p_component.title);
	title->add_theme_font_override("font", get_theme_font("bold", "EditorFonts"));
	header->add_child(title);

	card.state = memnew(Label);
	header->add_child(card.state);

	if (p_component.required) {
		Label *required_tag = memnew(Label);
		required_tag->set_text("Required");
		required_tag->add_theme_color_override("font_color", get_theme_color("font_disabled_color", "Editor"));
		header->add_child(required_tag);
	}

	if (_selection_mode) {
		card.note = memnew(Label);
		header->add_child(card.note);
	}

	Control *header_spacer = memnew(Control);
	header_spacer->set_h_size_flags(SIZE_EXPAND_FILL);
	header->add_child(header_spacer);

	card.progress = memnew(ProgressBar);
	card.progress->set_max(1.0);
	card.progress->set_step(0.01);
	card.progress->set_custom_minimum_size(Vector2(120, 0) * scale);
	card.progress->set_v_size_flags(SIZE_SHRINK_CENTER);
	header->add_child(card.progress);

	card.remove = memnew(Button);
	card.remove->set_text("Remove");
	card.remove->set_custom_minimum_size(Vector2(80, 0) * scale);
	card.remove->connect("pressed", callable_mp(this, &SentryComponentList::_on_remove_pressed).bind(p_component.id));
	header->add_child(card.remove);

	card.action = memnew(Button);
	card.action->set_custom_minimum_size(Vector2(80, 0) * scale);
	card.action->connect("pressed", callable_mp(this, &SentryComponentList::_on_action_pressed).bind(p_component.id));
	header->add_child(card.action);

	Label *description = memnew(Label);
	description->set_text(p_component.description);
	description->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
	content->add_child(description);

	card.footer = memnew(Label);
	card.footer->add_theme_color_override("font_color", get_theme_color("font_disabled_color", "Editor"));
	content->add_child(card.footer);

	card.error = memnew(Label);
	card.error->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
	card.error->add_theme_color_override("font_color", get_theme_color("error_color", "Editor"));
	content->add_child(card.error);

	card.error_link = memnew(LinkButton);
	card.error_link->set_text("Download in browser");
	card.error_link->set_h_size_flags(SIZE_SHRINK_BEGIN);
	// Align the link with the labels, which the editor theme pads.
	MarginContainer *link_margin = memnew(MarginContainer);
	link_margin->add_theme_constant_override("margin_left",
			get_theme_stylebox("normal", "Label")->get_margin(SIDE_LEFT));
	link_margin->add_child(card.error_link);
	content->add_child(link_margin);

	_cards.push_back(card);
	_update_card(card);
}

void SentryComponentList::_update_card(const Card &p_card) {
	const Component &component = p_card.component;
	const ComponentState state = get_state(component);
	const Ref<SentryComponentInstallJob> job = _installer
			? _installer->get_job(component.id)
			: Ref<SentryComponentInstallJob>();

	String state_text;
	String state_color;
	String action_text;
	bool can_remove = true;
	if (job.is_valid()) {
		switch (job->get_phase()) {
			case SentryComponentInstallJob::Phase::DOWNLOADING: {
				state_text = "Downloading...";
			} break;
			case SentryComponentInstallJob::Phase::VERIFYING: {
				state_text = "Verifying...";
			} break;
			case SentryComponentInstallJob::Phase::INSTALLING: {
				state_text = "Installing...";
			} break;
			case SentryComponentInstallJob::Phase::CANCELLING: {
				state_text = "Cancelling...";
			} break;
			case SentryComponentInstallJob::Phase::FINISHED: {
				// Not shown: the installer drops a job when it finishes.
			} break;
		}
		action_text = "Cancel";
	} else {
		switch (state) {
			case ComponentState::INSTALLED: {
				state_text = "Installed";
				state_color = "success_color";
				action_text = "Remove";
				can_remove = !component.required;
			} break;
			case ComponentState::OUTDATED: {
				state_text = "Update required";
				state_color = "warning_color";
				action_text = "Update";
			} break;
			case ComponentState::NOT_INSTALLED: {
				state_text = "Not installed";
				state_color = component.required ? "error_color" : "font_disabled_color";
				action_text = "Install";
			} break;
		}
	}

	p_card.state->set_text(state_text);
	if (state_color.is_empty()) {
		p_card.state->remove_theme_color_override("font_color");
	} else {
		p_card.state->add_theme_color_override("font_color", get_theme_color(state_color, "Editor"));
	}

	p_card.progress->set_visible(job.is_valid() && job->get_phase() == SentryComponentInstallJob::Phase::DOWNLOADING);
	if (job.is_valid()) {
		p_card.progress->set_value(job->get_download_progress());
	}

	// An outdated component can be removed without updating it first.
	p_card.remove->set_visible(!_selection_mode && job.is_null() && state == ComponentState::OUTDATED && !component.required);

	// In selection mode, only a running job can be acted on, to cancel it.
	p_card.action->set_visible(!_selection_mode || job.is_valid());
	p_card.action->set_text(action_text);
	p_card.action->set_disabled(job.is_valid() ? !job->can_cancel() : !can_remove);
	p_card.action->set_tooltip_text(can_remove ? String() : "The SDK requires this component, so it cannot be removed.");

	String footer = vformat("Version %s  |  %s", component.version, String::humanize_size(component.size));
	if (state == ComponentState::OUTDATED) {
		footer += vformat("  |  Installed: %s", get_installed_component(component.id).version);
	}
	p_card.footer->set_text(footer);

	const String error = _installer ? _installer->get_error(component.id) : String();
	p_card.error->set_text(error);
	p_card.error->set_visible(!error.is_empty());

	const String failed_url = _installer ? _installer->get_failed_url(component.id) : String();
	p_card.error_link->set_uri(failed_url);
	p_card.error_link->set_tooltip_text(failed_url);
	Object::cast_to<Control>(p_card.error_link->get_parent())->set_visible(!failed_url.is_empty());
}

const SentryComponentList::Card *SentryComponentList::_find_card(const String &p_id) const {
	for (const Card &card : _cards) {
		if (card.component.id == p_id) {
			return &card;
		}
	}
	return nullptr;
}

void SentryComponentList::_on_action_pressed(const String &p_id) {
	ERR_FAIL_NULL(_installer);
	const Card *card = _find_card(p_id);
	ERR_FAIL_NULL(card);

	if (_installer->get_job(p_id).is_valid()) {
		_installer->cancel(p_id);
	} else if (get_state(card->component) == ComponentState::INSTALLED) {
		_installer->remove(p_id);
	} else {
		_installer->download_and_install(p_id);
	}
}

void SentryComponentList::_on_remove_pressed(const String &p_id) {
	ERR_FAIL_NULL(_installer);
	_installer->remove(p_id);
}

void SentryComponentList::_on_component_changed(const String &p_id) {
	const Card *card = _find_card(p_id);
	if (card) {
		_update_card(*card);
	}
}

void SentryComponentList::_on_select_toggled(bool p_pressed, const String &p_id) {
	emit_signal("selection_toggled", p_id, p_pressed);
}

void SentryComponentList::set_selection(const String &p_id, bool p_selected, bool p_locked, const String &p_note) {
	const Card *card = _find_card(p_id);
	ERR_FAIL_NULL(card);
	ERR_FAIL_NULL(card->select);
	card->select->set_pressed_no_signal(p_selected);
	card->select->set_disabled(p_locked);
	card->note->set_text(p_note);
	card->note->add_theme_color_override("font_color", get_theme_color(p_selected ? "font_disabled_color" : "warning_color", "Editor"));
}

void SentryComponentList::_process(double p_delta) {
	if (!_installer || !is_visible_in_tree()) {
		return;
	}
	for (const Card &card : _cards) {
		if (_installer->get_job(card.component.id).is_valid()) {
			_update_card(card);
		}
	}
}

void SentryComponentList::set_installer(SentryComponentInstaller *p_installer) {
	_installer = p_installer;
	_installer->connect("component_changed", callable_mp(this, &SentryComponentList::_on_component_changed));
}

void SentryComponentList::_bind_methods() {
	ADD_SIGNAL(MethodInfo("selection_toggled", PropertyInfo(Variant::STRING, "id"), PropertyInfo(Variant::BOOL, "selected")));
}

void SentryComponentList::_notification(int p_what) {
	if (p_what == NOTIFICATION_THEME_CHANGED) {
		// Rebuilt from the new theme on the next refresh.
		_card_style.unref();
	}
}

void SentryComponentList::refresh() {
	_cards.clear();
	while (_cards_box->get_child_count() > 0) {
		Node *child = _cards_box->get_child(0);
		_cards_box->remove_child(child);
		child->queue_free();
	}

	if (_card_style.is_null()) {
		const float scale = EditorInterface::get_singleton()->get_editor_scale();
		Ref<StyleBoxFlat> style;
		style.instantiate();
		style->set_bg_color(get_theme_color("dark_color_2", "Editor"));
		style->set_corner_radius_all(4 * scale);
		style->set_content_margin_all(10 * scale);
		// The editor theme pads labels on the left; match it on the right, where the buttons are.
		style->set_content_margin(SIDE_RIGHT, 10 * scale + get_theme_stylebox("normal", "Label")->get_margin(SIDE_LEFT));
		_card_style = style;
	}

	const ComponentIndex index = ComponentIndex::load();
	if (index.get_components().is_empty()) {
		Label *placeholder = memnew(Label);
		placeholder->set_text("No components to manage: this build of the Sentry SDK has no component index.");
		placeholder->set_autowrap_mode(TextServer::AUTOWRAP_WORD_SMART);
		placeholder->set_horizontal_alignment(HORIZONTAL_ALIGNMENT_CENTER);
		placeholder->set_vertical_alignment(VERTICAL_ALIGNMENT_CENTER);
		placeholder->set_v_size_flags(SIZE_EXPAND_FILL);
		_cards_box->add_child(placeholder);
		return;
	}

	for (const Component &component : index.get_components()) {
		_add_card(component);
	}
}

SentryComponentList::SentryComponentList() {
	set_horizontal_scroll_mode(SCROLL_MODE_DISABLED);

	_cards_box = memnew(VBoxContainer);
	_cards_box->set_h_size_flags(SIZE_EXPAND_FILL);
	_cards_box->set_v_size_flags(SIZE_EXPAND_FILL);
	add_child(_cards_box);
}

#endif // TOOLS_ENABLED
