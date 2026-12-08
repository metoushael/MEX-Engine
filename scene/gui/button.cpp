#include "button.h"

#include <cmath>
#include <vector>

#include "core/input/input_event.h"
#include "core/input/keyboard.h"
#include "scene/main/scene_tree.h"

namespace {
// Contour d'un rectangle aux coins arrondis, pour remplissage et bordure.
std::vector<Vector2> rounded_rect_points(const Rect2 &p_rect, real_t p_radius) {
	Rect2 r = p_rect.abs();
	real_t rad = Math::clamp<real_t>(p_radius, 0.0f, std::min(r.size.x, r.size.y) * 0.5f);
	const real_t rx = r.position.x, ry = r.position.y;
	const real_t x1 = rx + r.size.x, y1 = ry + r.size.y;
	if (rad <= 0.0f) {
		return { Vector2(rx, ry), Vector2(x1, ry), Vector2(x1, y1), Vector2(rx, y1) };
	}
	const int seg = 8; // segments par quart de cercle.
	std::vector<Vector2> pts;
	pts.reserve((seg + 1) * 4);
	// Traversée sens trigo (sens des aiguilles d'une montre en écran) : bord supérieur,
	// puis les quatre coins, puis les autres bords.
	pts.push_back(Vector2(rx + rad, ry)); // départ : bord supérieur, après le coin supérieur gauche.
	for (int i = 1; i < seg; i++) { // coin supérieur droit.
		real_t a = -Math_PI * 0.5f + Math_TAU * (real_t)i / seg;
		pts.push_back(Vector2(x1 - rad + rad * std::cos(a), ry + rad + rad * std::sin(a)));
	}
	pts.push_back(Vector2(x1, ry + rad));
	pts.push_back(Vector2(x1, y1 - rad)); // bord droit.
	for (int i = 1; i < seg; i++) { // coin inférieur droit.
		real_t a = 0.0f + Math_TAU * (real_t)i / seg;
		pts.push_back(Vector2(x1 - rad + rad * std::cos(a), y1 - rad + rad * std::sin(a)));
	}
	pts.push_back(Vector2(x1 - rad, y1));
	pts.push_back(Vector2(rx + rad, y1)); // bord inférieur.
	for (int i = 1; i < seg; i++) { // coin inférieur gauche.
		real_t a = Math_PI * 0.5f + Math_TAU * (real_t)i / seg;
		pts.push_back(Vector2(rx + rad + rad * std::cos(a), y1 - rad + rad * std::sin(a)));
	}
	pts.push_back(Vector2(rx, y1 - rad));
	pts.push_back(Vector2(rx, ry + rad)); // bord gauche.
	for (int i = 1; i < seg; i++) { // coin supérieur gauche.
		real_t a = Math_PI + Math_TAU * (real_t)i / seg;
		pts.push_back(Vector2(rx + rad + rad * std::cos(a), ry + rad + rad * std::sin(a)));
	}
	return pts;
}
} // namespace

Button::Button() {
	set_size(Vector2(120, 36));
	set_focus_mode(FOCUS_ALL);
}

Size2 Button::get_minimum_size() const {
	Ref<Font> f = get_theme_font("font", font);
	Size2 min = f->get_string_size(atr(text), get_theme_font_size("font_size", font_size)) + Size2(16, 8);
	if (icon.is_valid()) {
		// Icône à gauche du texte : sa largeur + espacement.
		min.x += icon->get_size().x + 8.0f;
	}
	return min;
}

void Button::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
			set_process_input(!get_tree()->is_edit_mode());
		} break;
		case NOTIFICATION_EXIT_TREE: {
			hovered = false;
			pressing = false;
		} break;
		case NOTIFICATION_VISIBILITY_CHANGED: {
			if (!is_visible()) {
				hovered = false;
				pressing = false;
			}
		} break;
		case NOTIFICATION_DRAW: {
			if (_draw_custom()) {
				break;
			}
			const Size2 size = get_size();
			const Rect2 rect(Vector2(), size);
			const Color color_normal = get_theme_color("color_normal", this->color_normal);
			const Color color_hover = get_theme_color("color_hover", this->color_hover);
			const Color color_pressed = get_theme_color("color_pressed", this->color_pressed);
			const Color font_color = get_theme_color("font_color", this->font_color);
			const Color border_col = get_theme_color("border_color", this->border_color);
			const int font_size = get_theme_font_size("font_size", this->font_size);
			const real_t radius = Math::clamp<real_t>((real_t)corner_radius, 0.0f, std::min(size.x, size.y) * 0.5f);
			Color bg = color_normal;
			if (disabled) {
				bg = Color(color_normal.r * 0.7f, color_normal.g * 0.7f, color_normal.b * 0.7f, color_normal.a * 0.7f);
			} else if (pressing || toggled_on) {
				bg = color_pressed;
			} else if (hovered) {
				bg = color_hover;
			}
			// Fond arrondi (sauf mode plat).
			if (!flat) {
				draw_colored_polygon(rounded_rect_points(rect, radius), bg);
			}
			// Bordure arrondie personnalisable.
			if (border_width > 0 && border_col.a > 0.001f) {
				draw_polyline(rounded_rect_points(rect, radius), border_col, (real_t)Math::clamp(border_width, 1, 8), true);
			}
			// Indicateur de focus arrondi.
			if (has_focus()) {
				const real_t fr = std::max(0.0f, radius - 1.0f);
				draw_polyline(rounded_rect_points(Rect2(Vector2(1, 1), size - Vector2(2, 2)), fr),
					get_theme_color("focus_color", Color(0.45f, 0.65f, 1.0f, 0.95f)), 2.0f, true);
			}

			// Icône à gauche + texte centré dans la zone restante.
			Ref<Font> f = get_theme_font("font", font);
			const String text = atr(this->text);
			Size2 text_size = f->get_string_size(text, font_size);
			real_t text_area_x = 0.0f;
			if (icon.is_valid()) {
				Size2 ic = icon->get_size();
				draw_texture_rect(icon, Rect2(Vector2(8.0f, (size.y - ic.y) * 0.5f), ic), Color(1, 1, 1, disabled ? 0.4f : 1.0f));
				text_area_x = ic.x + 8.0f;
			}
			const real_t avail_w = std::max(0.0f, size.x - text_area_x - 16.0f);
			Vector2 pos(text_area_x + (avail_w - text_size.x) * 0.5f, (size.y - text_size.y) * 0.5f);
			Color fc = font_color;
			if (disabled) {
				fc.a *= 0.5f;
			}
			draw_string(f, pos, text, font_size, fc);
			_draw_extra();
		} break;
	}
}

void Button::input(const Ref<InputEvent> &p_event) {
	if (disabled || !is_visible_in_tree()) {
		return;
	}
	if (InputEventKey *key = Object::cast_to<InputEventKey>(p_event.ptr())) {
		// Entrée ou Espace : comme un clic, pour le bouton qui a le focus.
		if (has_focus() && key->is_pressed() && !key->is_echo() && (key->get_keycode() == KEY_ENTER || key->get_keycode() == KEY_SPACE)) {
			get_tree()->set_input_as_handled();
			_activate();
		}
		return;
	}
	if (Object::cast_to<InputEventJoypadButton>(p_event.ptr())) {
		// Bouton A de la manette : comme Entrée.
		if (has_focus() && get_ui_keycode(p_event) == KEY_ENTER) {
			get_tree()->set_input_as_handled();
			_activate();
		}
		return;
	}
	if (InputEventMouseMotion *motion = Object::cast_to<InputEventMouseMotion>(p_event.ptr())) {
		bool inside = _hit(motion->get_position());
		if (inside != hovered) {
			hovered = inside;
			notification(hovered ? NOTIFICATION_MOUSE_ENTER : NOTIFICATION_MOUSE_EXIT);
			emit_signal(hovered ? "mouse_entered" : "mouse_exited");
			queue_redraw();
		}
		return;
	}
	InputEventMouseButton *mb = Object::cast_to<InputEventMouseButton>(p_event.ptr());
	if (!mb || mb->get_button_index() != MOUSE_BUTTON_LEFT) {
		return;
	}
	const bool inside = _hit(mb->get_position());
	if (mb->is_pressed()) {
		if (inside) {
			pressing = true;
			grab_focus();
			queue_redraw();
			get_tree()->set_input_as_handled();
			emit_signal("button_down");
		}
	} else if (pressing) {
		pressing = false;
		queue_redraw();
		const ObjectID self_id = get_instance_id();
		emit_signal("button_up");
		if (!ObjectDB::get_instance(self_id)) {
			return;
		}
		if (inside) {
			get_tree()->set_input_as_handled();
			_activate();
		}
	}
}

void Button::_activate() {
	const ObjectID self_id = get_instance_id();
	if (toggle_mode) {
		toggled_on = !toggled_on;
		queue_redraw();
		emit_signal("toggled", toggled_on);
		if (!ObjectDB::get_instance(self_id)) {
			return;
		}
	}
	emit_signal("pressed");
}

void Button::set_text(const String &p_text) {
	text = p_text;
	queue_redraw();
	update_minimum_size();
}

void Button::set_font(const Ref<Font> &p_font) {
	font = p_font;
	queue_redraw();
	update_minimum_size();
}

void Button::set_font_size(int p_size) {
	font_size = Math::clamp(p_size, 4, 256);
	queue_redraw();
	update_minimum_size();
}

void Button::set_disabled(bool p_disabled) {
	disabled = p_disabled;
	if (disabled) {
		hovered = false;
		pressing = false;
	}
	queue_redraw();
}

void Button::set_pressed(bool p_pressed) {
	if (toggle_mode && toggled_on != p_pressed) {
		toggled_on = p_pressed;
		queue_redraw();
	}
}

void Button::set_color_normal(const Color &p_color) {
	color_normal = p_color;
	queue_redraw();
}

void Button::set_color_hover(const Color &p_color) {
	color_hover = p_color;
	queue_redraw();
}

void Button::set_color_pressed(const Color &p_color) {
	color_pressed = p_color;
	queue_redraw();
}

void Button::set_font_color(const Color &p_color) {
	font_color = p_color;
	queue_redraw();
}

void Button::set_border_color(const Color &p_color) {
	border_color = p_color;
	queue_redraw();
}

void Button::set_icon(const Ref<Texture2D> &p_icon) {
	icon = p_icon;
	queue_redraw();
	update_minimum_size();
}

void Button::set_corner_radius(int p_radius) {
	corner_radius = Math::clamp(p_radius, 0, 256);
	queue_redraw();
}

void Button::set_border_width(int p_width) {
	border_width = Math::clamp(p_width, 0, 8);
	queue_redraw();
}

void Button::set_flat(bool p_flat) {
	flat = p_flat;
	queue_redraw();
}

void Button::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_text", "text"), &Button::set_text);
	ClassDB::bind_method(D_METHOD("get_text"), &Button::get_text);
	ClassDB::bind_method(D_METHOD("set_font", "font"), &Button::set_font);
	ClassDB::bind_method(D_METHOD("get_font"), &Button::get_font);
	ClassDB::bind_method(D_METHOD("set_font_size", "size"), &Button::set_font_size);
	ClassDB::bind_method(D_METHOD("get_font_size"), &Button::get_font_size);
	ClassDB::bind_method(D_METHOD("set_disabled", "disabled"), &Button::set_disabled);
	ClassDB::bind_method(D_METHOD("is_disabled"), &Button::is_disabled);
	ClassDB::bind_method(D_METHOD("set_toggle_mode", "enabled"), &Button::set_toggle_mode);
	ClassDB::bind_method(D_METHOD("is_toggle_mode"), &Button::is_toggle_mode);
	ClassDB::bind_method(D_METHOD("set_pressed", "pressed"), &Button::set_pressed);
	ClassDB::bind_method(D_METHOD("is_pressed"), &Button::is_pressed);
	ClassDB::bind_method(D_METHOD("is_hovered"), &Button::is_hovered);
	ClassDB::bind_method(D_METHOD("set_color_normal", "color"), &Button::set_color_normal);
	ClassDB::bind_method(D_METHOD("get_color_normal"), &Button::get_color_normal);
	ClassDB::bind_method(D_METHOD("set_color_hover", "color"), &Button::set_color_hover);
	ClassDB::bind_method(D_METHOD("get_color_hover"), &Button::get_color_hover);
	ClassDB::bind_method(D_METHOD("set_color_pressed", "color"), &Button::set_color_pressed);
	ClassDB::bind_method(D_METHOD("get_color_pressed"), &Button::get_color_pressed);
	ClassDB::bind_method(D_METHOD("set_font_color", "color"), &Button::set_font_color);
	ClassDB::bind_method(D_METHOD("get_font_color"), &Button::get_font_color);
	ClassDB::bind_method(D_METHOD("set_border_color", "color"), &Button::set_border_color);
	ClassDB::bind_method(D_METHOD("get_border_color"), &Button::get_border_color);
	ClassDB::bind_method(D_METHOD("set_icon", "icon"), &Button::set_icon);
	ClassDB::bind_method(D_METHOD("get_icon"), &Button::get_icon);
	ClassDB::bind_method(D_METHOD("set_corner_radius", "radius"), &Button::set_corner_radius);
	ClassDB::bind_method(D_METHOD("get_corner_radius"), &Button::get_corner_radius);
	ClassDB::bind_method(D_METHOD("set_border_width", "width"), &Button::set_border_width);
	ClassDB::bind_method(D_METHOD("get_border_width"), &Button::get_border_width);
	ClassDB::bind_method(D_METHOD("set_flat", "flat"), &Button::set_flat);
	ClassDB::bind_method(D_METHOD("is_flat"), &Button::is_flat);

	ADD_GROUP("Button");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "text"), "set_text", "get_text");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "font", PROPERTY_HINT_RESOURCE_TYPE, "Font"), "set_font", "get_font");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "font_size", PROPERTY_HINT_RANGE, "4,256,1"), "set_font_size", "get_font_size");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "disabled"), "set_disabled", "is_disabled");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "toggle_mode"), "set_toggle_mode", "is_toggle_mode");
	ADD_GROUP("Colors");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "color_normal"), "set_color_normal", "get_color_normal");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "color_hover"), "set_color_hover", "get_color_hover");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "color_pressed"), "set_color_pressed", "get_color_pressed");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "font_color"), "set_font_color", "get_font_color");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "border_color"), "set_border_color", "get_border_color");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "icon", PROPERTY_HINT_RESOURCE_TYPE, "Texture2D"), "set_icon", "get_icon");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "corner_radius", PROPERTY_HINT_RANGE, "0,256,1"), "set_corner_radius", "get_corner_radius");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "border_width", PROPERTY_HINT_RANGE, "0,8,1"), "set_border_width", "get_border_width");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "flat"), "set_flat", "is_flat");

	ADD_SIGNAL(MethodInfo("pressed"));
	ADD_SIGNAL(MethodInfo("button_down"));
	ADD_SIGNAL(MethodInfo("button_up"));
	ADD_SIGNAL(MethodInfo("toggled", PropertyInfo(Variant::BOOL, "toggled_on")));
	ADD_SIGNAL(MethodInfo("mouse_entered"));
	ADD_SIGNAL(MethodInfo("mouse_exited"));
}
