#include "text_edit.h"

#include "core/input/keyboard.h"
#include "core/string/ustring.h"
#include "scene/main/scene_tree.h"
#include "scene/resources/font.h"

TextEdit::TextEdit() {
	set_size(Vector2(320, 180));
	set_focus_mode(FOCUS_ALL);
}

int TextEdit::_previous_boundary(int p_pos) const {
	int pos = std::max(0, p_pos - 1);
	while (pos > 0 && ((unsigned char)text[pos] & 0xC0) == 0x80) --pos;
	return pos;
}

int TextEdit::_next_boundary(int p_pos) const {
	int pos = std::min((int)text.size(), p_pos + 1);
	while (pos < (int)text.size() && ((unsigned char)text[pos] & 0xC0) == 0x80) ++pos;
	return pos;
}

void TextEdit::_set_text(const String &p_text, int p_caret) {
	if (text == p_text && caret == p_caret) return;
	text = p_text;
	caret = std::clamp(p_caret, 0, (int)text.size());
	queue_redraw();
	emit_signal("text_changed", text);
}

void TextEdit::set_text(const String &p_text) { _set_text(p_text, (int)p_text.size()); }
void TextEdit::set_placeholder(const String &p_text) { placeholder = p_text; queue_redraw(); }
void TextEdit::set_font_size(int p_size) { font_size = std::clamp(p_size, 4, 128); update_minimum_size(); queue_redraw(); }
void TextEdit::set_font_color(const Color &p_color) { font_color = p_color; queue_redraw(); }
void TextEdit::set_bg_color(const Color &p_color) { bg_color = p_color; queue_redraw(); }
Size2 TextEdit::get_minimum_size() const { return Size2(80, Font::get_default()->get_height(font_size) * 3 + 12); }

void TextEdit::_notification(int p_what) {
	if (p_what == NOTIFICATION_DRAW) {
		const Size2 size = get_size();
		const int fs = get_theme_font_size("font_size", font_size);
		const Color fg = get_theme_color("font_color", font_color);
		draw_rect(Rect2(Vector2(), size), get_theme_color("bg_color", bg_color), true);
		draw_rect(Rect2(Vector2(), size), Color(1, 1, 1, 0.25f), false, 1.0f);
		Ref<Font> font = Font::get_default();
		const real_t line_h = font->get_height(fs);
		const std::vector<String> lines = str_split(text, "\n", true);
		const real_t pad = 6;
		real_t y = pad;
		int byte_pos = 0;
		bool caret_drawn = false;
		for (const String &line : lines) {
			const real_t baseline = y + line_h;
			const int line_end = byte_pos + (int)line.size();
			if (text.empty() && !placeholder.empty()) draw_string(font, Vector2(pad, baseline), placeholder, fs, Color(fg.r, fg.g, fg.b, fg.a * 0.4f));
			else draw_string(font, Vector2(pad, baseline), line, fs, fg);
			if (has_focus() && caret >= byte_pos && caret <= line_end) {
				const real_t x = pad + font->get_string_size(text.substr(byte_pos, caret - byte_pos), fs).x;
				draw_line(Vector2(x, y), Vector2(x, baseline), fg, 1.0f);
				caret_drawn = true;
			}
			byte_pos = line_end + (byte_pos < (int)text.size() ? 1 : 0);
			y += line_h;
			if (y > size.y) break;
		}
		if (has_focus() && !caret_drawn && y <= size.y) draw_line(Vector2(pad, y), Vector2(pad, y + line_h), fg, 1.0f);
	}
}

void TextEdit::input(const Ref<InputEvent> &p_event) {
	if (!is_visible_in_tree()) return;
	InputEventMouseButton *mouse = Object::cast_to<InputEventMouseButton>(p_event.ptr());
	if (mouse && mouse->get_button_index() == MOUSE_BUTTON_LEFT && mouse->is_pressed()) {
		if (_hit(mouse->get_position())) { grab_focus(); if (get_tree()) get_tree()->set_input_as_handled(); }
		else release_focus();
		return;
	}
	InputEventKey *key = Object::cast_to<InputEventKey>(p_event.ptr());
	if (!key || !has_focus() || !key->is_pressed()) return;
	if (key->get_keycode() == KEY_TAB) return;
	if (get_tree()) get_tree()->set_input_as_handled();
	const String typed = key->get_text();
	if (!typed.empty()) {
		String inserted;
		for (char c : typed) if ((unsigned char)c >= 32 || c == '\n' || c == '\t') inserted += c;
		if (inserted.empty()) return;
		String updated = text;
		updated.insert(caret, inserted);
		_set_text(updated, caret + (int)inserted.size());
		return;
	}
	int next_caret = caret;
	String updated = text;
	switch (key->get_keycode()) {
		case KEY_LEFT: next_caret = _previous_boundary(caret); break;
		case KEY_RIGHT: next_caret = _next_boundary(caret); break;
		case KEY_HOME: { const size_t n = text.rfind('\n', caret ? caret - 1 : 0); next_caret = n == String::npos ? 0 : (int)n + 1; } break;
		case KEY_END: { const size_t n = text.find('\n', caret); next_caret = n == String::npos ? (int)text.size() : (int)n; } break;
		case KEY_BACKSPACE: if (caret > 0) { const int prev = _previous_boundary(caret); updated.erase(prev, caret - prev); next_caret = prev; } break;
		case KEY_DELETE: if (caret < (int)text.size()) updated.erase(caret, _next_boundary(caret) - caret); break;
		case KEY_ENTER: updated.insert(caret, "\n"); next_caret = caret + 1; break;
		case KEY_ESCAPE: release_focus(); return;
		default: return;
	}
	_set_text(updated, next_caret);
}

void TextEdit::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_text", "text"), &TextEdit::set_text);
	ClassDB::bind_method(D_METHOD("get_text"), &TextEdit::get_text);
	ClassDB::bind_method(D_METHOD("set_placeholder", "text"), &TextEdit::set_placeholder);
	ClassDB::bind_method(D_METHOD("get_placeholder"), &TextEdit::get_placeholder);
	ClassDB::bind_method(D_METHOD("set_font_size", "size"), &TextEdit::set_font_size);
	ClassDB::bind_method(D_METHOD("get_font_size"), &TextEdit::get_font_size);
	ClassDB::bind_method(D_METHOD("set_font_color", "color"), &TextEdit::set_font_color);
	ClassDB::bind_method(D_METHOD("get_font_color"), &TextEdit::get_font_color);
	ClassDB::bind_method(D_METHOD("set_bg_color", "color"), &TextEdit::set_bg_color);
	ClassDB::bind_method(D_METHOD("get_bg_color"), &TextEdit::get_bg_color);
	ClassDB::bind_method(D_METHOD("clear"), &TextEdit::clear);
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "text"), "set_text", "get_text");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "placeholder_text"), "set_placeholder", "get_placeholder");
	ADD_SIGNAL(MethodInfo("text_changed", PropertyInfo(Variant::STRING, "new_text")));
}
