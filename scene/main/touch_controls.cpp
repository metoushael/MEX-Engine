#include "touch_controls.h"

#include "core/config/project_settings.h"
#include "core/input/input.h"
#include "servers/rendering_server.h"

#include <algorithm>
#include <cmath>

namespace {

// Disque ou anneau anticrénelé, blanc, alpha multiplié par l'opacité.
std::vector<uint8_t> make_disc(int p_size, float p_inner, float p_fill_alpha, float p_ring_alpha, float p_opacity) {
	std::vector<uint8_t> rgba((size_t)p_size * p_size * 4, 255);
	const float center = (float)p_size * 0.5f;
	const float outer = center - 1.0f;
	const float inner = outer * p_inner;
	for (int y = 0; y < p_size; y++) {
		for (int x = 0; x < p_size; x++) {
			const float dx = (float)x + 0.5f - center, dy = (float)y + 0.5f - center;
			const float d = std::sqrt(dx * dx + dy * dy);
			const float edge = std::clamp(outer - d + 0.5f, 0.0f, 1.0f);
			const float ring = std::clamp(d - inner + 0.5f, 0.0f, 1.0f);
			const float alpha = edge * (p_fill_alpha + (p_ring_alpha - p_fill_alpha) * ring) * p_opacity;
			rgba[((size_t)y * p_size + x) * 4 + 3] = (uint8_t)std::clamp(alpha * 255.0f + 0.5f, 0.0f, 255.0f);
		}
	}
	return rgba;
}

// Lettres 5 x 7 pour l'étiquette des boutons (une ligne par rangée, bit de poids fort à gauche).
const uint8_t *glyph(char p_char) {
	static const uint8_t A[7] = { 0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 };
	static const uint8_t B[7] = { 0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E };
	static const uint8_t C[7] = { 0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E };
	static const uint8_t D[7] = { 0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E };
	static const uint8_t X[7] = { 0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11 };
	static const uint8_t Y[7] = { 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04 };
	static const uint8_t L[7] = { 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F };
	static const uint8_t R[7] = { 0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11 };
	static const uint8_t PLUS[7] = { 0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00 };
	switch (p_char) {
		case 'A': case 'a': return A;
		case 'B': case 'b': return B;
		case 'C': case 'c': return C;
		case 'D': case 'd': return D;
		case 'X': case 'x': return X;
		case 'Y': case 'y': return Y;
		case 'L': case 'l': return L;
		case 'R': case 'r': return R;
		case '+': return PLUS;
		default: return nullptr;
	}
}

void stamp_glyph(std::vector<uint8_t> &r_rgba, int p_size, char p_char, float p_opacity) {
	const uint8_t *rows = glyph(p_char);
	if (!rows) {
		return;
	}
	const int cell = std::max(p_size / 16, 1);
	const int left = (p_size - 5 * cell) / 2, top = (p_size - 7 * cell) / 2;
	for (int row = 0; row < 7; row++) {
		for (int column = 0; column < 5; column++) {
			if (!(rows[row] & (0x10 >> column))) {
				continue;
			}
			for (int y = 0; y < cell; y++) {
				for (int x = 0; x < cell; x++) {
					const size_t at = ((size_t)(top + row * cell + y) * p_size + (left + column * cell + x)) * 4;
					r_rgba[at + 3] = (uint8_t)std::clamp(p_opacity * 1.6f * 255.0f, 0.0f, 255.0f);
				}
			}
		}
	}
}

String setting_string(const String &p_key, const char *p_default) {
	const Variant value = GLOBAL_GET(p_key);
	return value.get_type() == Variant::NIL ? String(p_default) : value.as_string();
}

float setting_float(const String &p_key, float p_default) {
	const Variant value = GLOBAL_GET(p_key);
	return value.get_type() == Variant::NIL ? p_default : (float)value.as_float();
}

bool setting_bool(const String &p_key, bool p_default) {
	const Variant value = GLOBAL_GET(p_key);
	return value.get_type() == Variant::NIL ? p_default : value.as_bool();
}

} // namespace

const char *TouchControls::button_key(int p_index) {
	static const char *keys[BUTTON_COUNT] = { "button_a", "button_b", "button_c", "button_d" };
	return keys[std::clamp(p_index, 0, BUTTON_COUNT - 1)];
}

void TouchControls::_free_textures() {
	RenderingServer *rs = RenderingServer::get_singleton();
	if (!rs) {
		return;
	}
	if (ring_texture.is_valid()) {
		rs->free_rid(ring_texture);
	}
	if (knob_texture.is_valid()) {
		rs->free_rid(knob_texture);
	}
	for (RID &texture : button_textures) {
		if (texture.is_valid()) {
			rs->free_rid(texture);
		}
	}
	ring_texture = knob_texture = RID();
	button_textures.clear();
}

void TouchControls::clear() {
	for (Control &control : controls) {
		control.pointer = NO_POINTER;
		control.value = Vector2();
		_apply(control);
	}
	controls.clear();
	_free_textures();
	active = false;
	first_finger = NO_POINTER;
}

TouchControls::~TouchControls() {
	_free_textures();
}

void TouchControls::setup(const Size2 &p_screen) {
	clear();
	screen = p_screen;
	const String base = "mobile/touch_controls/";
	const String show = setting_string(base + "show", "auto");
	opacity = std::clamp(setting_float(base + "opacity", 0.55f), 0.05f, 1.0f);
	if (show == "never") {
		return;
	}
	auto add_stick = [&](const char *p_name, Kind p_kind, float p_x, float p_y, const char *const p_actions[4], bool p_mouse) {
		const String key = base + p_name + "/";
		if (!setting_bool(key + "enabled", false)) {
			return;
		}
		Control control;
		control.kind = p_kind;
		control.center = Vector2(setting_float(key + "x", p_x) * screen.x, setting_float(key + "y", p_y) * screen.y);
		control.radius = std::max(setting_float(key + "size", 0.30f) * screen.y * 0.5f, 8.0f);
		static const char *names[4] = { "action_left", "action_right", "action_up", "action_down" };
		for (int i = 0; i < 4; i++) {
			control.actions[i] = setting_string(key + names[i], p_actions[i]);
		}
		control.as_mouse = setting_string(key + "mode", p_mouse ? "mouse" : "actions") == "mouse";
		control.sensitivity = setting_float(key + "sensitivity", 12.0f);
		controls.push_back(control);
	};
	static const char *const left_actions[4] = { "ui_left", "ui_right", "ui_up", "ui_down" };
	static const char *const right_actions[4] = { "", "", "", "" };
	add_stick("left_stick", KIND_STICK_LEFT, 0.14f, 0.74f, left_actions, false);
	add_stick("right_stick", KIND_STICK_RIGHT, 0.86f, 0.74f, right_actions, true);
	static const float button_x[BUTTON_COUNT] = { 0.90f, 0.80f, 0.90f, 0.70f };
	static const float button_y[BUTTON_COUNT] = { 0.42f, 0.30f, 0.18f, 0.42f };
	static const char *button_label[BUTTON_COUNT] = { "A", "B", "X", "Y" };
	for (int i = 0; i < BUTTON_COUNT; i++) {
		const String key = base + button_key(i) + "/";
		if (!setting_bool(key + "enabled", false)) {
			continue;
		}
		Control control;
		control.kind = KIND_BUTTON;
		control.center = Vector2(setting_float(key + "x", button_x[i]) * screen.x, setting_float(key + "y", button_y[i]) * screen.y);
		control.radius = std::max(setting_float(key + "size", 0.14f) * screen.y * 0.5f, 8.0f);
		control.actions[0] = setting_string(key + "action", i == 0 ? "ui_accept" : "");
		control.label = setting_string(key + "label", button_label[i]);
		controls.push_back(control);
	}
	if (controls.empty()) {
		return;
	}
	active = true;
	// « auto » : visibles dès que l'appareil a un écran tactile (ou que la souris en tient lieu).
	visible = show == "always" || Input::get_singleton()->is_touchscreen_available();

	RenderingServer *rs = RenderingServer::get_singleton();
	const std::vector<uint8_t> ring = make_disc(128, 0.90f, 0.22f, 0.85f, opacity);
	const std::vector<uint8_t> knob = make_disc(96, 0.0f, 0.80f, 0.80f, opacity);
	ring_texture = rs->texture_create(128, 128, ring.data());
	knob_texture = rs->texture_create(96, 96, knob.data());
	for (const Control &control : controls) {
		if (control.kind != KIND_BUTTON) {
			button_textures.push_back(RID());
			continue;
		}
		std::vector<uint8_t> button = make_disc(128, 0.90f, 0.35f, 0.85f, opacity);
		if (!control.label.empty()) {
			stamp_glyph(button, 128, control.label[0], opacity);
		}
		button_textures.push_back(rs->texture_create(128, 128, button.data()));
	}
}

TouchControls::Control *TouchControls::_find(const Vector2 &p_position) {
	Control *best = nullptr;
	float best_distance = 0.0f;
	for (Control &control : controls) {
		// Zone de prise un peu plus large que le dessin : un pouce n'est pas précis.
		const float reach = control.radius * (control.kind == KIND_BUTTON ? 1.25f : 1.35f);
		const float distance = (p_position - control.center).length();
		if (distance <= reach && (!best || distance < best_distance)) {
			best = &control;
			best_distance = distance;
		}
	}
	return best;
}

void TouchControls::_apply(Control &p_control) {
	Input *input = Input::get_singleton();
	if (!input) {
		return;
	}
	if (p_control.kind == KIND_BUTTON) {
		if (p_control.actions[0].empty()) {
			return;
		}
		if (p_control.pointer != NO_POINTER) {
			input->action_press(p_control.actions[0]);
		} else {
			input->action_release(p_control.actions[0]);
		}
		return;
	}
	if (p_control.as_mouse) {
		return;
	}
	const float values[4] = { std::max(-p_control.value.x, 0.0f), std::max(p_control.value.x, 0.0f), std::max(-p_control.value.y, 0.0f), std::max(p_control.value.y, 0.0f) };
	for (int i = 0; i < 4; i++) {
		if (!p_control.actions[i].empty()) {
			input->action_set_axis_value(p_control.actions[i], values[i]);
		}
	}
}

bool TouchControls::_press(int p_pointer, const Vector2 &p_position) {
	Control *control = _find(p_position);
	if (!control) {
		return false;
	}
	if (control->pointer != NO_POINTER) {
		return true; // déjà tenue par un autre doigt : le toucher est absorbé
	}
	control->pointer = p_pointer;
	if (control->kind != KIND_BUTTON) {
		control->value = Vector2();
		_move(p_pointer, p_position);
	}
	_apply(*control);
	return true;
}

bool TouchControls::_move(int p_pointer, const Vector2 &p_position) {
	bool used = false;
	for (Control &control : controls) {
		if (control.pointer != p_pointer) {
			continue;
		}
		used = true;
		if (control.kind == KIND_BUTTON) {
			continue;
		}
		Vector2 offset = (p_position - control.center) / control.radius;
		const float length = offset.length();
		if (length > 1.0f) {
			offset = offset / length;
		}
		control.value = offset;
		_apply(control);
	}
	return used;
}

bool TouchControls::_release(int p_pointer) {
	bool used = false;
	for (Control &control : controls) {
		if (control.pointer != p_pointer) {
			continue;
		}
		used = true;
		control.pointer = NO_POINTER;
		control.value = Vector2();
		_apply(control);
	}
	return used;
}

bool TouchControls::handle_event(const Ref<InputEvent> &p_event) {
	if (!active || !visible || p_event.is_null()) {
		return false;
	}
	if (const InputEventScreenTouch *touch = Object::cast_to<InputEventScreenTouch>(p_event.ptr())) {
		const int pointer = touch->get_index();
		if (touch->is_pressed()) {
			bool any_down = false;
			for (const Control &control : controls) {
				any_down = any_down || control.pointer >= 0;
			}
			const bool used = _press(pointer, touch->get_position());
			if (first_finger == NO_POINTER && !any_down) {
				first_finger = used ? pointer : NO_POINTER - 1; // -1001 : premier doigt hors commande
			}
			return used;
		}
		const bool used = _release(pointer);
		if (pointer == first_finger || first_finger == NO_POINTER - 1) {
			first_finger = NO_POINTER;
		}
		return used;
	}
	if (const InputEventScreenDrag *drag = Object::cast_to<InputEventScreenDrag>(p_event.ptr())) {
		return _move(drag->get_index(), drag->get_position());
	}
	// Souris : sert de doigt sur ordinateur. Sur un appareil tactile, le système double le
	// premier doigt d'événements de souris ; ils sont absorbés quand ce doigt tient une commande.
	if (const InputEventMouseButton *button = Object::cast_to<InputEventMouseButton>(p_event.ptr())) {
		if (first_finger >= 0) {
			return true;
		}
		if (button->get_button_index() != 1) {
			return false;
		}
		return button->is_pressed() ? _press(MOUSE_POINTER, button->get_position()) : _release(MOUSE_POINTER);
	}
	if (const InputEventMouseMotion *motion = Object::cast_to<InputEventMouseMotion>(p_event.ptr())) {
		if (first_finger >= 0) {
			return true;
		}
		return _move(MOUSE_POINTER, motion->get_position());
	}
	return false;
}

void TouchControls::update(double p_delta, const std::function<void(const Ref<InputEvent> &)> &p_emit) {
	if (!active || !p_emit) {
		return;
	}
	for (Control &control : controls) {
		if (control.kind == KIND_BUTTON || !control.as_mouse || control.pointer == NO_POINTER) {
			continue;
		}
		const Vector2 relative = control.value * (control.sensitivity * (float)p_delta * 60.0f);
		if (relative.length() < 0.01f) {
			continue;
		}
		Ref<InputEventMouseMotion> motion;
		motion.instantiate();
		motion->set_position(screen * 0.5f);
		motion->set_relative(relative);
		p_emit(motion);
	}
}

void TouchControls::draw() {
	if (!active || !visible) {
		return;
	}
	RenderingServer *rs = RenderingServer::get_singleton();
	for (size_t i = 0; i < controls.size(); i++) {
		const Control &control = controls[i];
		const float r = control.radius;
		if (control.kind == KIND_BUTTON) {
			const float pressed = control.pointer != NO_POINTER ? 0.92f : 1.0f;
			rs->draw_texture_immediate(Rect2(control.center.x - r * pressed, control.center.y - r * pressed, r * 2.0f * pressed, r * 2.0f * pressed), button_textures[i]);
			continue;
		}
		rs->draw_texture_immediate(Rect2(control.center.x - r, control.center.y - r, r * 2.0f, r * 2.0f), ring_texture);
		const Vector2 knob = control.center + control.value * (r * 0.6f);
		const float k = r * 0.45f;
		rs->draw_texture_immediate(Rect2(knob.x - k, knob.y - k, k * 2.0f, k * 2.0f), knob_texture);
	}
}
