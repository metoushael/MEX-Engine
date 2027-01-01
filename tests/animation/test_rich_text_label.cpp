#include "scene/gui/rich_text_label.h"

#include <cassert>

int main() {
	RichTextLabel label;
	label.set_text("Bonjour [color=#ff0000]monde[/color][br]MEX");
	assert(label.get_plain_text() == "Bonjour monde\nMEX");
	label.set_bbcode_enabled(false);
	assert(label.get_plain_text() == "Bonjour [color=#ff0000]monde[/color][br]MEX");
	label.clear();
	assert(label.get_plain_text().empty());
	return 0;
}
