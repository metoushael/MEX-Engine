#include "scene/animation/animation_player.h"
#include "scene/main/node.h"

#include <cassert>

int main() {
	Node root;
	AnimationPlayer player;
	root.add_child(&player);
	player.add_animation("event", 1.0f, false);
	Array arguments;
	arguments.push_back(Variant(String("event-fired")));
	player.track_insert_method_key("event", ".:set_name", 0.25f, arguments);
	player.play("event");
	player.advance(0.2);
	assert(root.get_name() != "event-fired");
	player.advance(0.1);
	assert(root.get_name() == "event-fired");
	root.remove_child(&player);
	return 0;
}
