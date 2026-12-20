#include "rich_text_label.h"

#include "core/string/ustring.h"

#include <cstdio>

static size_t _next_utf8_character(const String &p_text, size_t p_pos) {
	size_t next = p_pos + 1;
	while (next < p_text.size() && ((unsigned char)p_text[next] & 0xC0) == 0x80) ++next;
	return std::min(next, p_text.size());
}

RichTextLabel::RichTextLabel() { set_size(Vector2(320, 180)); }

void RichTextLabel::set_text(const String &p_text) { if (text != p_text) { text = p_text; queue_redraw(); update_minimum_size(); } }
void RichTextLabel::append_text(const String &p_text) { text += p_text; queue_redraw(); update_minimum_size(); }
void RichTextLabel::clear() { set_text(""); }
void RichTextLabel::set_bbcode_enabled(bool p_enabled) { if (bbcode_enabled != p_enabled) { bbcode_enabled = p_enabled; queue_redraw(); update_minimum_size(); } }
void RichTextLabel::set_font_size(int p_size) { font_size = std::clamp(p_size, 4, 128); queue_redraw(); update_minimum_size(); }
void RichTextLabel::set_font_color(const Color &p_color) { font_color = p_color; queue_redraw(); }

std::vector<std::pair<String, Color>> RichTextLabel::_parse_runs() const {
	std::vector<std::pair<String, Color>> runs;
	Color color = font_color;
	std::vector<Color> color_stack;
	String run;
	auto flush = [&]() { if (!run.empty()) { runs.emplace_back(run, color); run.clear(); } };
	for (size_t i = 0; i < text.size();) {
		if (bbcode_enabled && text[i] == '[') {
			const size_t end = text.find(']', i + 1);
			if (end != String::npos) {
				const String tag = text.substr(i + 1, end - i - 1);
				if (tag == "br") { flush(); runs.emplace_back("\n", color); i = end + 1; continue; }
				if (tag == "/color") { flush(); if (!color_stack.empty()) { color = color_stack.back(); color_stack.pop_back(); } i = end + 1; continue; }
				if (tag.rfind("color=#", 0) == 0 && (tag.size() == 13 || tag.size() == 15)) {
					unsigned int value = 0;
					if (std::sscanf(tag.c_str() + 7, "%x", &value) == 1) {
						flush(); color_stack.push_back(color);
						if (tag.size() == 13) color = Color(((value >> 16) & 255) / 255.0f, ((value >> 8) & 255) / 255.0f, (value & 255) / 255.0f, 1);
						else color = Color(((value >> 24) & 255) / 255.0f, ((value >> 16) & 255) / 255.0f, ((value >> 8) & 255) / 255.0f, (value & 255) / 255.0f);
						i = end + 1; continue;
					}
				}
			}
		}
		run += text[i++];
	}
	flush();
	return runs;
}

String RichTextLabel::get_plain_text() const {
	String plain;
	for (const auto &run : _parse_runs()) plain += run.first;
	return plain;
}

Size2 RichTextLabel::get_minimum_size() const {
	Ref<Font> font = Font::get_default();
	const std::vector<std::pair<String, Color>> runs = _parse_runs();
	real_t max_width = 0, current_width = 0;
	int line_count = 1;
	for (const auto &run : runs) {
		for (size_t i = 0; i < run.first.size();) {
			if (run.first[i] == '\n') { max_width = std::max(max_width, current_width); current_width = 0; ++line_count; ++i; }
			else { const size_t next = _next_utf8_character(run.first, i); current_width += font->get_string_size(run.first.substr(i, next - i), font_size).x; i = next; }
		}
	}
	return Size2(std::max(max_width, current_width), font->get_height(font_size) * line_count);
}

void RichTextLabel::_notification(int p_what) {
	if (p_what != NOTIFICATION_DRAW) return;
	Ref<Font> font = get_theme_font("font", Font::get_default());
	const int size = get_theme_font_size("font_size", font_size);
	const real_t line_height = font->get_height(size);
	const real_t max_width = get_size().x;
	real_t x = 0, y = line_height;
	for (const auto &run : _parse_runs()) {
		String segment;
		auto flush = [&]() { if (!segment.empty()) { draw_string(font, Vector2(x, y), segment, size, run.second); x += font->get_string_size(segment, size).x; segment.clear(); } };
		for (size_t i = 0; i < run.first.size();) {
			if (run.first[i] == '\n') { flush(); x = 0; y += line_height; ++i; continue; }
			const size_t next = _next_utf8_character(run.first, i);
			const String glyph = run.first.substr(i, next - i);
			const real_t width = font->get_string_size(glyph, size).x;
			if (x > 0 && x + width > max_width) { flush(); x = 0; y += line_height; }
			segment += glyph;
			i = next;
		}
		flush();
	}
}

void RichTextLabel::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_text", "text"), &RichTextLabel::set_text);
	ClassDB::bind_method(D_METHOD("get_text"), &RichTextLabel::get_text);
	ClassDB::bind_method(D_METHOD("get_plain_text"), &RichTextLabel::get_plain_text);
	ClassDB::bind_method(D_METHOD("append_text", "text"), &RichTextLabel::append_text);
	ClassDB::bind_method(D_METHOD("clear"), &RichTextLabel::clear);
	ClassDB::bind_method(D_METHOD("set_bbcode_enabled", "enabled"), &RichTextLabel::set_bbcode_enabled);
	ClassDB::bind_method(D_METHOD("is_bbcode_enabled"), &RichTextLabel::is_bbcode_enabled);
	ClassDB::bind_method(D_METHOD("set_font_size", "size"), &RichTextLabel::set_font_size);
	ClassDB::bind_method(D_METHOD("get_font_size"), &RichTextLabel::get_font_size);
	ClassDB::bind_method(D_METHOD("set_font_color", "color"), &RichTextLabel::set_font_color);
	ClassDB::bind_method(D_METHOD("get_font_color"), &RichTextLabel::get_font_color);
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "text"), "set_text", "get_text");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "bbcode_enabled"), "set_bbcode_enabled", "is_bbcode_enabled");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "font_size", PROPERTY_HINT_RANGE, "4,128,1"), "set_font_size", "get_font_size");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "font_color"), "set_font_color", "get_font_color");
}
