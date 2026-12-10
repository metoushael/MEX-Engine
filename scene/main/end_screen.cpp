#include "end_screen.h"

#include "scene/gui/label.h"
#include "scene/gui/panel.h"
#include "scene/main/scene_tree.h"

// ---------------------------------------------------------------------------
// EndScreenButton : un Button qui émet son action au pressage.
// ---------------------------------------------------------------------------
EndScreenButton::EndScreenButton() {
	// Style MEX UI par défaut : fond surface, texte clair.
	set_color_normal(Color(0.16, 0.18, 0.26, 1.0));
	set_color_hover(Color(0.24, 0.27, 0.38, 1.0));
	set_color_pressed(Color(0.30, 0.34, 0.50, 1.0));
	set_font_color(Color(0.96, 0.97, 0.99, 1.0));
}

void EndScreenButton::_activate() {
	Button::_activate();
	if (!action.empty()) {
		emit_signal("action_declenchee", action);
	}
}

void EndScreenButton::_bind_methods() {
	Button::_bind_methods();

	ClassDB::bind_method(D_METHOD("set_action", "action"), &EndScreenButton::set_action);
	ClassDB::bind_method(D_METHOD("get_action"), &EndScreenButton::get_action);

	ADD_PROPERTY(PropertyInfo(Variant::STRING, "action", PROPERTY_HINT_NONE, "Nom de l'action déclenchée (signal/fonction)"), "set_action", "get_action");
}

// ---------------------------------------------------------------------------
// EndScreen : fond, titre, sous-titre. Les boutons sont ajoutés manuellement.
// ---------------------------------------------------------------------------
EndScreen::EndScreen() {
	set_layer(10);
}

void EndScreen::set_titre(const String &p_titre) {
	if (titre == p_titre) {
		return;
	}
	titre = p_titre;
	if (label_titre != nullptr) {
		label_titre->set_text(titre);
	}
}

void EndScreen::set_sous_titre(const String &p_sous) {
	if (sous_titre == p_sous) {
		return;
	}
	sous_titre = p_sous;
	if (label_sous != nullptr) {
		label_sous->set_text(sous_titre);
	}
}

void EndScreen::set_couleur_fond(const Color &p_couleur) {
	couleur_fond = p_couleur;
	if (fond_rect != nullptr) {
		fond_rect->set_color(couleur_fond);
	}
}

void EndScreen::set_image_fond(const Ref<Texture2D> &p_image) {
	image_fond = p_image;
	_reconstruire();
}

void EndScreen::set_fond_blur(bool p_blur) {
	fond_blur = p_blur;
	_reconstruire();
}

void EndScreen::_reconstruire() {
	// Supprime l'ancien fond.
	if (fond_image != nullptr) {
		remove_child(fond_image);
		memdelete(fond_image);
		fond_image = nullptr;
	}
	if (fond_rect != nullptr) {
		remove_child(fond_rect);
		memdelete(fond_rect);
		fond_rect = nullptr;
	}

	// Fond : image ou couleur, occupant toute la surface.
	if (image_fond.is_valid()) {
		fond_image = memnew(TextureRect);
		fond_image->set_texture(image_fond);
		fond_image->set_stretch_mode(TextureRect::STRETCH_SCALE);
		fond_image->set_position(Vector2(0, 0));
		add_child(fond_image);
		// Effet « glass » : teinte sombre sur l'image de fond.
		if (fond_blur) {
			fond_rect = memnew(ColorRect);
			fond_rect->set_color(Color(0.04, 0.05, 0.09, 0.55));
			fond_rect->set_position(Vector2(0, 0));
			add_child(fond_rect);
		}
	} else {
		fond_rect = memnew(ColorRect);
		fond_rect->set_color(couleur_fond);
		fond_rect->set_position(Vector2(0, 0));
		add_child(fond_rect);
	}
}

void EndScreen::_notification(int p_what) {
	if (p_what == NOTIFICATION_READY) {
		_reconstruire();

		const Size2 vp = get_tree()->get_viewport_size();

		label_titre = memnew(Label);
		label_titre->set_text(titre);
		label_titre->set_font_size(46);
		label_titre->set_font_color(Color(1.0, 0.72, 0.25, 1.0));
		label_titre->set_horizontal_alignment(Label::ALIGN_CENTER);
		label_titre->set_vertical_alignment(Label::VALIGN_CENTER);
		label_titre->set_position(Vector2(0, vp.y * 0.30));
		label_titre->set_size(vp);
		add_child(label_titre);

		label_sous = memnew(Label);
		label_sous->set_text(sous_titre);
		label_sous->set_font_size(20);
		label_sous->set_font_color(Color(0.78, 0.80, 0.86, 1.0));
		label_sous->set_horizontal_alignment(Label::ALIGN_CENTER);
		label_sous->set_vertical_alignment(Label::VALIGN_CENTER);
		label_sous->set_position(Vector2(0, vp.y * 0.30 + 56));
		label_sous->set_size(vp);
		add_child(label_sous);
	}
}

void EndScreen::_bind_methods() {
	CanvasLayer::_bind_methods();

	ClassDB::bind_method(D_METHOD("set_titre", "titre"), &EndScreen::set_titre);
	ClassDB::bind_method(D_METHOD("get_titre"), &EndScreen::get_titre);
	ClassDB::bind_method(D_METHOD("set_sous_titre", "sous_titre"), &EndScreen::set_sous_titre);
	ClassDB::bind_method(D_METHOD("get_sous_titre"), &EndScreen::get_sous_titre);
	ClassDB::bind_method(D_METHOD("set_couleur_fond", "couleur"), &EndScreen::set_couleur_fond);
	ClassDB::bind_method(D_METHOD("get_couleur_fond"), &EndScreen::get_couleur_fond);
	ClassDB::bind_method(D_METHOD("set_image_fond", "image"), &EndScreen::set_image_fond);
	ClassDB::bind_method(D_METHOD("get_image_fond"), &EndScreen::get_image_fond);
	ClassDB::bind_method(D_METHOD("set_fond_blur", "blur"), &EndScreen::set_fond_blur);
	ClassDB::bind_method(D_METHOD("is_fond_blur"), &EndScreen::is_fond_blur);

	ADD_GROUP("Écran de fin");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "titre"), "set_titre", "get_titre");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "sous_titre"), "set_sous_titre", "get_sous_titre");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "couleur_fond"), "set_couleur_fond", "get_couleur_fond");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "image_fond", PROPERTY_HINT_RESOURCE_TYPE, "Texture2D"), "set_image_fond", "get_image_fond");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "fond_blur"), "set_fond_blur", "is_fond_blur");
}
