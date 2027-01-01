// RichTextLabel : affichage multiligne de texte avec balises couleur et retours [br].
#pragma once

#include "scene/gui/control.h"
#include "scene/resources/font.h"

class RichTextLabel : public Control {
	GDCLASS(RichTextLabel, Control)
	String text;
	bool bbcode_enabled = true;
	int font_size = 16;
	Color font_color = Color(1, 1, 1, 1);
	std::vector<std::pair<String, Color>> _parse_runs() const;

protected:
	void _notification(int p_what);
	static void _bind_methods();

public:
	RichTextLabel();
	void set_text(const String &p_text);
	String get_text() const { return text; }
	String get_plain_text() const;
	void append_text(const String &p_text);
	void clear();
	void set_bbcode_enabled(bool p_enabled);
	bool is_bbcode_enabled() const { return bbcode_enabled; }
	void set_font_size(int p_size);
	int get_font_size() const { return font_size; }
	void set_font_color(const Color &p_color);
	Color get_font_color() const { return font_color; }
	virtual Size2 get_minimum_size() const override;
};
