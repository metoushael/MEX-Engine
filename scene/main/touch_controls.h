// Commandes tactiles réglées dans les paramètres du projet (onglet « Mobile ») : deux sticks
// et quatre boutons dessinés par-dessus le jeu, sans ajouter de nœud à la scène. Les nœuds
// VirtualJoystick et TouchScreenButton restent disponibles pour une interface sur mesure.
#pragma once

#include "core/input/input_event.h"
#include "core/math/vector2.h"
#include "servers/rendering_server.h"

#include <functional>
#include <vector>

class TouchControls {
public:
	enum Kind {
		KIND_STICK_LEFT,
		KIND_STICK_RIGHT,
		KIND_BUTTON,
	};
	struct Control {
		Kind kind = KIND_BUTTON;
		Vector2 center; // en pixels de la résolution du jeu
		float radius = 40.0f;
		String actions[4]; // sticks : gauche, droite, haut, bas ; bouton : [0]
		bool as_mouse = false; // stick droit : déplace la souris (caméra) au lieu d'actions
		float sensitivity = 12.0f;
		String label;
		int pointer = NO_POINTER; // doigt qui tient la commande
		Vector2 value; // sticks : -1 à 1
		Vector2 grab_offset;
	};
	// Nombre de boutons réglables (button_a à button_d).
	static const int BUTTON_COUNT = 4;
	static const char *button_key(int p_index); // "button_a"...

private:
	static const int NO_POINTER = -1000;
	static const int MOUSE_POINTER = -1;
	std::vector<Control> controls;
	Size2 screen;
	bool active = false;
	bool visible = false;
	float opacity = 0.55f;
	int first_finger = NO_POINTER;
	RID ring_texture, knob_texture;
	std::vector<RID> button_textures;

	Control *_find(const Vector2 &p_position);
	bool _press(int p_pointer, const Vector2 &p_position);
	bool _move(int p_pointer, const Vector2 &p_position);
	bool _release(int p_pointer);
	void _apply(Control &p_control);
	void _free_textures();

public:
	// Lit les paramètres « mobile/touch_controls/... » ; p_screen : résolution logique du jeu.
	void setup(const Size2 &p_screen);
	void clear();
	bool is_active() const { return active; }
	// Vrai si l'événement a été absorbé par une commande (il ne doit pas atteindre le jeu).
	bool handle_event(const Ref<InputEvent> &p_event);
	// Chaque image : le stick « souris » produit ses déplacements.
	void update(double p_delta, const std::function<void(const Ref<InputEvent> &)> &p_emit);
	void draw();
	const std::vector<Control> &get_controls() const { return controls; }

	~TouchControls();
};
