// TextEdit : zone de saisie multiligne UTF-8, avec navigation et édition au clavier.
#pragma once

#include "scene/gui/control.h"

class TextEdit : public Control {
	GDCLASS(TextEdit, Control)
	String text;
	String placeholder;
	int caret = 0; // offset UTF-8 ; insertion et suppression préservent les caractères
	int font_size = 16;
	Color font_color = Color(1, 1, 1);
	Color bg_color = Color(0.10f, 0.11f, 0.14f, 0.9f);
	int _previous_boundary(int p_pos) const;
	int _next_boundary(int p_pos) const;
	void _set_text(const String &p_text, int p_caret);

protected:
	void _notification(int p_what);
	static void _bind_methods();

public:
	void set_text(const String &p_text);
	String get_text() const { return text; }
	void set_placeholder(const String &p_text);
	String get_placeholder() const { return placeholder; }
	void set_font_size(int p_size);
	int get_font_size() const { return font_size; }
	void set_font_color(const Color &p_color);
	Color get_font_color() const { return font_color; }
	void set_bg_color(const Color &p_color);
	Color get_bg_color() const { return bg_color; }
	void clear() { set_text(""); }
	virtual void input(const Ref<InputEvent> &p_event) override;
	virtual Size2 get_minimum_size() const override;
	TextEdit();
	virtual bool _can_focus() const override { return true; }
};
