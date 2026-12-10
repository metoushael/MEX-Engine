// Écran de fin (end screen) : un CanvasLayer configurable qui affiche le fond,
// le titre et le sous-titre, et qui contient des boutons EndScreenButton que le
// développeur place, déplace et personnalise librement dans l'éditeur.
//
// Chaque EndScreenButton émet « action_declenchee(action) » quand il est pressé :
// le script du jeu se connecte à ce signal (ou à « pressed ») pour réagir.
// Cela répond à la demande : les boutons de l'écran de fin ne sont plus tous
// identiques — on les place où l'on veut, on les stylise, on définit leur action.
#pragma once

#include "scene/gui/button.h"
#include "scene/gui/label.h"
#include "scene/gui/panel.h"
#include "scene/main/canvas_layer.h"

// Bouton d'écran de fin : un Button avec un texte, des couleurs personnalisables
// et une « action » (un nom de signal ou de fonction) émise au pressage.
class EndScreenButton : public Button {
	GDCLASS(EndScreenButton, Button)

	String action = "";

protected:
	static void _bind_methods();
	virtual void _activate() override;

public:
	void set_action(const String &p_action) { action = p_action; }
	String get_action() const { return action; }

	EndScreenButton();
};

// Écran de fin : fond (couleur ou image), titre, sous-titre. Les boutons sont des
// EndScreenButton ajoutés manuellement ; ils sont édités comme n'importe quel nœud.
class EndScreen : public CanvasLayer {
	GDCLASS(EndScreen, CanvasLayer)

	String titre = "";
	String sous_titre = "";
	Color couleur_fond = Color(0.05, 0.06, 0.10, 1.0);
	Ref<Texture2D> image_fond;
	bool fond_blur = true; // flou d'arrière-plan (effet MEX UI)

	ColorRect *fond_rect = nullptr;
	TextureRect *fond_image = nullptr;
	Label *label_titre = nullptr;
	Label *label_sous = nullptr;

	void _reconstruire();

protected:
	void _notification(int p_what);
	static void _bind_methods();

public:
	void set_titre(const String &p_titre);
	String get_titre() const { return titre; }
	void set_sous_titre(const String &p_sous);
	String get_sous_titre() const { return sous_titre; }
	void set_couleur_fond(const Color &p_couleur);
	Color get_couleur_fond() const { return couleur_fond; }
	void set_image_fond(const Ref<Texture2D> &p_image);
	Ref<Texture2D> get_image_fond() const { return image_fond; }
	void set_fond_blur(bool p_blur);
	bool is_fond_blur() const { return fond_blur; }

	EndScreen();
};
