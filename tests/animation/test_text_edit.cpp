#include "scene/gui/text_edit.h"

#include <cassert>

int main() {
	TextEdit edit;
	edit.set_text("première ligne\ndeuxième ligne");
	assert(edit.get_text() == "première ligne\ndeuxième ligne");
	edit.set_placeholder("écrire ici");
	assert(edit.get_placeholder() == "écrire ici");
	edit.clear();
	assert(edit.get_text().empty());
	return 0;
}
