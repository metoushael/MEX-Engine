// Documentation intégrée à l'éditeur (Aide > Documentation, ou F1) : le tutoriel, le manuel,
// le guide de MexScript et la référence des classes, sans connexion.
//
// - Tutoriel, manuel et guide sont les fichiers docs/tutoriel.md, README.md et
//   docs/mexscript.md, incorporés à l'exécutable avec leurs captures d'écran
//   (cmake/embarquer_doc.cmake) et lus par editor_doc_markdown.cpp.
// - La référence des classes est lue dans le moteur lui-même (ClassDB) : la page d'une
//   classe décrit donc toujours la version en cours d'exécution.
#include "editor_node.h"

#include "core/object/class_db.h"
#include "core/string/ustring.h"
#include "editor_code_tools.h"
#include "editor_doc_markdown.h"
#include "editor_ui.h"
#include "modules/mexscript/mexscript.h"

#include "imgui.h"
#include "misc/cpp/imgui_stdlib.h"

#include <SDL.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <map>
#include <unordered_set>

namespace {

// Présentation de chaque classe, en une phrase.
const std::map<String, const char *> &descriptions() {
	static const std::map<String, const char *> table = {
		{ "Object", "Base de toutes les classes : propriétés, méthodes appelables par leur nom, signaux." },
		{ "RefCounted", "Objet libéré automatiquement quand plus rien ne le référence." },
		{ "Resource", "Donnée chargée depuis un fichier (image, son, scène, script...) et partagée entre les nœuds." },
		{ "Script", "Code attaché à un objet." },
		{ "MexScript", "Script écrit en MexScript (fichier .mx)." },
		{ "InputEvent", "Événement d'entrée reçu par _input() : touche, souris, écran tactile, manette." },
		{ "InputEventKey", "Touche du clavier pressée ou relâchée." },
		{ "InputEventMouse", "Base des événements de souris : position dans la fenêtre." },
		{ "InputEventMouseButton", "Bouton ou molette de la souris." },
		{ "InputEventMouseMotion", "Déplacement de la souris." },
		{ "InputEventScreenTouch", "Doigt posé sur l'écran tactile, ou relevé." },
		{ "InputEventScreenDrag", "Doigt qui glisse sur l'écran tactile." },
		{ "InputEventJoypadButton", "Bouton de manette." },
		{ "InputEventJoypadMotion", "Axe de manette (stick, gâchette)." },
		{ "Engine", "Singleton : cadence, échelle du temps, version du moteur." },
		{ "OS", "Singleton : système d'exploitation, fenêtre, presse-papiers, dossiers." },
		{ "ProjectSettings", "Singleton : réglages du projet (fichier project.mex)." },
		{ "InputMap", "Singleton : actions du jeu et touches, boutons ou axes qui les déclenchent." },
		{ "Input", "Singleton : état du clavier, de la souris, des manettes et de l'écran tactile." },
		{ "TranslationServer", "Singleton : langue courante et traductions chargées ; voir tr()." },
		{ "Performance", "Singleton : mesures (images par seconde, nœuds, appels de dessin)." },
		{ "AStar2D", "Recherche du plus court chemin dans un graphe de points 2D." },
		{ "AStarGrid2D", "Recherche du plus court chemin sur une grille." },
		{ "StreamPeerTCP", "Connexion TCP : envoi et réception d'octets et de textes." },
		{ "TCPServer", "Serveur TCP : attend et accepte des connexions." },
		{ "PacketPeerUDP", "Envoi et réception de paquets UDP." },
		{ "JSONSingleton", "Singleton JSON : JSON.stringify() et JSON.parse_string()." },
		{ "Node", "Brique de base d'une scène : un nom, un parent, des enfants, _ready() et _process()." },
		{ "SceneTree", "Arbre des nœuds du jeu en cours : changement de scène, pause, groupes, minuteries." },
		{ "SceneTreeTimer", "Minuterie à usage unique créée par get_tree().create_timer()." },
		{ "CanvasItem", "Base de tout ce qui se dessine en 2D : visibilité, couleur, ordre, dessin personnalisé." },
		{ "CanvasLayer", "Calque 2D indépendant de la caméra : interface, fond." },
		{ "Timer", "Minuterie : émet timeout après un délai, une fois ou en boucle." },
		{ "AnimationPlayer", "Joue des animations : propriétés qui changent au fil du temps selon des pistes." },
		{ "Texture2D", "Image utilisable par les sprites, l'interface et les matériaux." },
		{ "Font", "Police de caractères (fichier .ttf ou .otf)." },
		{ "PackedScene", "Scène enregistrée (fichier .scn) ; instantiate() en crée une copie." },
		{ "Shape2D", "Base des formes de collision 2D." },
		{ "RectangleShape2D", "Forme de collision rectangulaire." },
		{ "CircleShape2D", "Forme de collision circulaire." },
		{ "CapsuleShape2D", "Forme de collision en capsule." },
		{ "ConvexPolygonShape2D", "Forme de collision : polygone convexe." },
		{ "Theme", "Apparence partagée des contrôles : couleurs, polices, marges." },
		{ "Tween", "Animation créée en script : fait glisser une propriété vers une valeur." },
		{ "Tweener", "Base des étapes d'un Tween." },
		{ "PropertyTweener", "Étape de Tween : interpole une propriété." },
		{ "IntervalTweener", "Étape de Tween : attente." },
		{ "CallbackTweener", "Étape de Tween : appel d'une fonction." },
		{ "MethodTweener", "Étape de Tween : appelle une méthode avec une valeur interpolée." },
		{ "Shader", "Programme de dessin (GLSL simplifié) exécuté par la carte graphique." },
		{ "CanvasItemMaterial", "Matériau 2D : mode de fusion." },
		{ "ShaderMaterial", "Matériau piloté par un Shader et ses paramètres." },
		{ "AudioEffect", "Base des effets appliqués à un bus audio." },
		{ "AudioStream", "Base des sons." },
		{ "AudioStreamWAV", "Son au format WAV." },
		{ "AudioStreamOggVorbis", "Son au format Ogg Vorbis." },
		{ "AudioStreamMP3", "Son au format MP3." },
		{ "AudioServer", "Singleton : bus audio, volumes, effets." },
		{ "Shape3D", "Base des formes de collision 3D." },
		{ "Mesh", "Base des maillages 3D." },
		{ "PrimitiveMesh", "Base des maillages générés : boîte, sphère, cylindre..." },
		{ "ArrayMesh", "Maillage construit à partir de tableaux de sommets (modèles glTF)." },
		{ "Material", "Base des matériaux." },
		{ "StandardMaterial3D", "Matériau 3D : couleur, texture, métal, rugosité, émission." },
		{ "Environment", "Ciel, lumière ambiante et brouillard d'une scène 3D." },
		{ "Node2D", "Nœud 2D : position, rotation, échelle." },
		{ "Marker2D", "Repère 2D invisible en jeu : point d'apparition, cible." },
		{ "Sprite2D", "Affiche une image, entière ou découpée en cases." },
		{ "AnimatedSprite2D", "Sprite animé image par image." },
		{ "TouchScreenButton", "Bouton pour écran tactile, qui déclenche une action." },
		{ "VirtualJoystick", "Stick virtuel pour écran tactile." },
		{ "CPUParticles2D", "Particules 2D : fumée, étincelles, pluie." },
		{ "CanvasModulate", "Teinte toute la scène 2D (nuit, ambiance)." },
		{ "PointLight2D", "Lumière 2D." },
		{ "LightOccluder2D", "Obstacle qui projette une ombre sous les lumières 2D." },
		{ "Camera2D", "Caméra 2D : suit un nœud, zoom, limites, lissage." },
		{ "TileMap", "Niveau construit avec des tuiles, avec collisions." },
		{ "CollisionObject2D", "Base des objets 2D qui portent des formes de collision." },
		{ "PhysicsBody2D", "Base des corps physiques 2D." },
		{ "StaticBody2D", "Corps 2D immobile : sol, mur." },
		{ "CharacterBody2D", "Corps 2D déplacé par le script avec move_and_slide() : personnage." },
		{ "RigidBody2D", "Corps 2D soumis à la gravité et aux chocs." },
		{ "Area2D", "Zone 2D qui détecte ce qui y entre et en sort." },
		{ "CollisionShape2D", "Donne une forme de collision à son parent." },
		{ "RayCast2D", "Rayon 2D : détecte le premier objet rencontré." },
		{ "Node3D", "Nœud 3D : position, rotation, échelle." },
		{ "Marker3D", "Repère 3D invisible en jeu." },
		{ "MeshInstance3D", "Affiche un maillage 3D." },
		{ "Camera3D", "Caméra 3D : perspective ou orthogonale." },
		{ "Light3D", "Base des lumières 3D." },
		{ "DirectionalLight3D", "Lumière du soleil, avec ombres." },
		{ "OmniLight3D", "Lumière ponctuelle qui éclaire dans toutes les directions." },
		{ "SpotLight3D", "Projecteur." },
		{ "WorldEnvironment", "Applique un Environment à la scène 3D." },
		{ "CollisionObject3D", "Base des objets 3D qui portent des formes de collision." },
		{ "PhysicsBody3D", "Base des corps physiques 3D." },
		{ "StaticBody3D", "Corps 3D immobile." },
		{ "CharacterBody3D", "Corps 3D déplacé par le script avec move_and_slide()." },
		{ "RigidBody3D", "Corps 3D soumis à la gravité et aux chocs." },
		{ "Area3D", "Zone 3D qui détecte ce qui y entre et en sort." },
		{ "CollisionShape3D", "Donne une forme de collision 3D à son parent." },
		{ "RayCast3D", "Rayon 3D." },
		{ "Skeleton3D", "Squelette d'un modèle 3D animé." },
		{ "BoneAttachment3D", "Suit un os du Skeleton3D parent (arme dans une main)." },
		{ "Control", "Base de l'interface : ancres, taille minimale, focus, thème." },
		{ "Label", "Texte." },
		{ "Button", "Bouton : émet pressed." },
		{ "ColorRect", "Rectangle de couleur." },
		{ "Panel", "Fond de panneau." },
		{ "TextureRect", "Image dans l'interface." },
		{ "ProgressBar", "Barre de progression." },
		{ "LineEdit", "Champ de saisie d'une ligne." },
		{ "Container", "Base des conteneurs, qui placent leurs enfants." },
		{ "BoxContainer", "Base des conteneurs en ligne ou en colonne." },
		{ "VBoxContainer", "Place ses enfants en colonne." },
		{ "HBoxContainer", "Place ses enfants en ligne." },
		{ "MarginContainer", "Ajoute des marges autour de ses enfants." },
		{ "CenterContainer", "Centre ses enfants." },
		{ "GridContainer", "Place ses enfants en grille." },
		{ "ScrollContainer", "Fait défiler un contenu plus grand que lui." },
		{ "TabContainer", "Onglets : un enfant visible à la fois." },
		{ "CheckBox", "Case à cocher." },
		{ "TextureButton", "Bouton dessiné avec des images." },
		{ "Slider", "Base des curseurs." },
		{ "OptionButton", "Liste déroulante." },
		{ "ItemList", "Liste d'éléments sélectionnables." },
		{ "NinePatchRect", "Image étirée en gardant ses bords intacts." },
		{ "AudioStreamPlayer", "Joue un son." },
		{ "AudioStreamPlayer2D", "Joue un son placé dans l'espace 2D." },
		{ "AudioStreamPlayer3D", "Joue un son placé dans l'espace 3D." },
		{ "AudioListener3D", "Point d'écoute des sons 3D." },
	};
	return table;
}

bool matches(const String &p_text, const String &p_filter) {
	return p_filter.empty() || str_to_lower(p_text).find(p_filter) != String::npos;
}

// Page d'accueil : le sommaire de la documentation.
const char *HOME_TEXT = R"MEXDOC(# Documentation de MEX

Toute la documentation est dans l'éditeur : elle s'affiche sans connexion à Internet et
décrit la version que vous utilisez.

- **[Tutoriel : votre premier jeu](docs/tutoriel.md)** — pas à pas, avec des captures
  d'écran : créer un projet, placer des nœuds, écrire un script, lancer le jeu.
- **[Manuel](README.md)** — l'éditeur, les paramètres du projet, l'interface de jeu, les
  manettes, l'animation, le son, la 3D, l'export des jeux, MEX Agent.
- **[Guide de MexScript](docs/mexscript.md)** — le langage de script : variables, fonctions,
  conditions et boucles, signaux, accès aux nœuds, fonctions intégrées.
- **[Lua, JavaScript, Python et C#](docs/langages.md)** — écrire les scripts dans ces
  langages, avec les outils installés sur l'ordinateur.
- **[Référence des classes](classe:Node)** — chaque classe du moteur, avec ses propriétés,
  ses méthodes, ses signaux et ses constantes.

Le champ de recherche, en haut à gauche, cherche à la fois dans le texte de toutes les pages
et dans les noms de classes, de propriétés, de méthodes et de signaux.

| Raccourci | Effet |
| --- | --- |
| `F1` | Ouvre la documentation ; sur un nœud sélectionné ou un nom de classe dans un script, ouvre la page de cette classe |
| `Alt+Gauche`, `Alt+Droite` | Page précédente, page suivante de l'historique |
| Clic sur une image | L'affiche en grand ; un second clic ou `Échap` la referme |
| Clic droit dans une page | Copie le texte de la page |
)MEXDOC";

struct DocGroup {
	const char *name;
	const char *file;
	const char *icon;
};
const DocGroup GROUPS[] = {
	{ "Tutoriel", "docs/tutoriel.md", ICON_ROCKET },
	{ "Manuel", "README.md", ICON_FILE_TEXT },
	{ "MexScript", "docs/mexscript.md", ICON_FILE_SCRIPT },
	{ "Autres langages", "docs/langages.md", ICON_FILE_SCRIPT },
};

// Ce qui est affiché : une page (page >= 0) ou la classe class_name.
struct DocEntry {
	int page = -1;
	String class_name;
	bool operator==(const DocEntry &p_other) const { return page == p_other.page && class_name == p_other.class_name; }
};

struct SearchHit {
	int page = -1;
	int block = -1; // premier bloc qui contient le texte cherché ; -1 : le titre
	int count = 0;
	String excerpt;
};

struct DocState {
	DocMarkdown::Book book;
	bool loaded = false;
	DocEntry current;
	std::vector<DocEntry> history;
	int history_pos = -1;
	String pending_anchor; // sous-titre à amener en haut de la page
	int pending_block = -1; // bloc à amener en haut de la page (résultat de recherche)
	bool scroll_top = false;
	bool reveal = false; // déplier l'arbre jusqu'à l'élément courant
	String zoom; // image affichée en grand
	bool zoom_focus = false;
	String search_key;
	std::vector<SearchHit> hits;
	const DocMarkdown::Span *hovered_span = nullptr; // lien survolé à l'image précédente
	float test_scroll = -1.0f;
};

DocState &state() {
	static DocState doc_state;
	return doc_state;
}

void load_book() {
	DocState &s = state();
	if (s.loaded) {
		return;
	}
	s.loaded = true;
	s.book.add_file("accueil", "", HOME_TEXT);
	for (const DocGroup &group : GROUPS) {
		s.book.add_file(group.file, group.name, DocMarkdown::file_text(group.file));
	}
}

void go(const DocEntry &p_entry, const String &p_anchor = String(), int p_block = -1) {
	DocState &s = state();
	if (!(p_entry == s.current) || s.history.empty()) {
		s.history.resize((size_t)(s.history_pos + 1));
		s.history.push_back(p_entry);
		s.history_pos = (int)s.history.size() - 1;
		s.current = p_entry;
	}
	s.pending_anchor = p_anchor;
	s.pending_block = p_block;
	s.scroll_top = p_anchor.empty() && p_block < 0;
	s.reveal = true;
}

void go_page(int p_page, const String &p_anchor = String(), int p_block = -1) {
	DocEntry entry;
	entry.page = p_page;
	go(entry, p_anchor, p_block);
}

void go_class(const String &p_class) {
	DocEntry entry;
	entry.class_name = p_class;
	go(entry);
}

void go_history(int p_step) {
	DocState &s = state();
	const int target = s.history_pos + p_step;
	if (target < 0 || target >= (int)s.history.size()) {
		return;
	}
	s.history_pos = target;
	s.current = s.history[(size_t)target];
	s.pending_anchor.clear();
	s.pending_block = -1;
	s.scroll_top = true;
	s.reveal = true;
}

// Suit un lien d'une page : autre page, classe, image en grand ou adresse Internet.
void follow_link(const String &p_from_file, const String &p_href) {
	DocState &s = state();
	if (str_begins_with(p_href, "classe:")) {
		const String name = p_href.substr(7);
		if (ClassDB::class_exists(name)) {
			go_class(name);
		}
		return;
	}
	const DocMarkdown::Link link = s.book.resolve(p_from_file, p_href);
	if (link.kind == DocMarkdown::Link::PAGE) {
		go_page(link.page, link.anchor);
	} else if (link.kind == DocMarkdown::Link::IMAGE) {
		s.zoom = link.target;
		s.zoom_focus = true;
	} else if (link.kind == DocMarkdown::Link::URL) {
		if (SDL_OpenURL(link.target.c_str()) != 0) {
			print_error("Impossible d'ouvrir l'adresse : " + link.target);
		}
	}
}

// --- Dessin du texte -----------------------------------------------------------------

struct Painter {
	ImDrawList *draw_list = nullptr;
	ImFont *font_text = nullptr;
	ImFont *font_mono = nullptr;
	float size = 16.0f;
	ImU32 text = 0, dim = 0, strong = 0, link = 0, code_text = 0, code_background = 0;
	bool interactive = false; // la souris est sur la page
	String clicked; // lien cliqué pendant cette image
	const DocMarkdown::Span *hovered = nullptr;
	String tooltip;
};

bool glued_space(const char *p_space, const char *p_begin, const char *p_end) {
	// En français, l'espace qui précède « : ; ? ! » et les guillemets ne sépare pas les mots.
	const char *next = p_space + 1;
	if (next < p_end) {
		if ((*next == ':' || *next == ';' || *next == '?' || *next == '!') && (next + 1 == p_end || next[1] == ' ')) {
			return true;
		}
		if (next + 1 < p_end && (unsigned char)next[0] == 0xc2 && (unsigned char)next[1] == 0xbb) {
			return true; // »
		}
	}
	if (p_space - p_begin >= 2 && (unsigned char)p_space[-2] == 0xc2 && (unsigned char)p_space[-1] == 0xab) {
		return true; // «
	}
	return false;
}

// Écrit des morceaux de texte de styles différents en revenant à la ligne à p_width.
// Rend la hauteur occupée.
float flow(Painter &p_painter, const DocMarkdown::Spans &p_spans, const ImVec2 &p_origin, float p_width, float p_size, ImU32 p_color, bool p_bold = false) {
	ImDrawList *dl = p_painter.draw_list;
	const float line_height = std::floor(p_size * 1.5f);
	const ImVec2 clip_min = dl->GetClipRectMin();
	const ImVec2 clip_max = dl->GetClipRectMax();
	const float bold_shift = std::max(0.5f, p_size * 0.035f);
	float x = 0.0f;
	float y = 0.0f;
	bool any = false;
	for (const DocMarkdown::Span &span : p_spans) {
		const bool code = span.style & DocMarkdown::Span::CODE;
		const bool bold = p_bold || (span.style & DocMarkdown::Span::BOLD);
		const bool italic = span.style & DocMarkdown::Span::ITALIC;
		ImFont *font = code && p_painter.font_mono ? p_painter.font_mono : p_painter.font_text;
		const float size = code ? std::floor(p_size * 0.95f) : p_size;
		String target = span.link;
		if (target.empty() && code && ClassDB::class_exists(span.text)) {
			target = "classe:" + span.text; // un nom de classe mène à sa page
		}
		const bool is_link = !target.empty();
		const bool highlighted = is_link && p_painter.hovered == &span;
		ImU32 color = p_color;
		if (!span.link.empty()) {
			color = p_painter.link;
		} else if (code) {
			color = highlighted ? p_painter.link : p_painter.code_text;
		} else if (bold) {
			color = p_painter.strong;
		}
		const float space = font->CalcTextSizeA(size, FLT_MAX, 0.0f, " ").x;
		const char *begin = span.text.c_str();
		const char *end = begin + span.text.size();
		const char *cursor = begin;
		bool previous_word = false; // un mot de ce morceau précède sur la même ligne
		while (cursor < end) {
			if (*cursor == ' ') {
				if (x > 0.0f) {
					x += space;
				}
				cursor++;
				continue;
			}
			const char *word_end = cursor;
			while (word_end < end) {
				if (*word_end == ' ') {
					if (!code && glued_space(word_end, begin, end)) {
						word_end++;
						continue;
					}
					break;
				}
				word_end++;
			}
			float width = font->CalcTextSizeA(size, FLT_MAX, 0.0f, cursor, word_end).x;
			if (x > 0.0f && x + width > p_width) {
				x = 0.0f;
				y += line_height;
				previous_word = false;
			}
			// Mot plus long que la ligne (adresse, chemin) : coupé à la largeur.
			while (width > p_width && word_end - cursor > 1) {
				const char *cut = cursor;
				while (cut < word_end) {
					const char *next = cut + 1;
					while (next < word_end && ((unsigned char)*next & 0xc0) == 0x80) {
						next++;
					}
					if (font->CalcTextSizeA(size, FLT_MAX, 0.0f, cursor, next).x > p_width && cut > cursor) {
						break;
					}
					cut = next;
				}
				if (cut >= word_end) {
					break;
				}
				const ImVec2 pos(p_origin.x, p_origin.y + y + (line_height - size) * 0.5f);
				if (pos.y + line_height >= clip_min.y && pos.y <= clip_max.y) {
					dl->AddText(font, size, pos, color, cursor, cut);
				}
				y += line_height;
				cursor = cut;
				width = font->CalcTextSizeA(size, FLT_MAX, 0.0f, cursor, word_end).x;
			}
			const ImVec2 pos(p_origin.x + x, p_origin.y + y + (line_height - size) * 0.5f);
			const ImVec2 row_min(pos.x - (previous_word ? space : 0.0f), p_origin.y + y);
			const ImVec2 row_max(pos.x + width, p_origin.y + y + line_height);
			if (row_max.y >= clip_min.y && row_min.y <= clip_max.y) {
				if (code) {
					// Le fond d'un mot rejoint celui du mot précédent sans recouvrir ses lettres.
					const float pad = std::floor(p_size * 0.2f);
					dl->AddRectFilled(ImVec2(previous_word ? row_min.x : row_min.x - pad, pos.y - 1.0f), ImVec2(row_max.x + pad, pos.y + size + 2.0f), p_painter.code_background, previous_word ? 0.0f : 3.0f);
				}
				const int first_vertex = dl->VtxBuffer.Size;
				dl->AddText(font, size, pos, color, cursor, word_end);
				if (bold) {
					dl->AddText(font, size, ImVec2(pos.x + bold_shift, pos.y), color, cursor, word_end);
				}
				if (italic) {
					// Pas de police italique : les lettres sont penchées.
					const float baseline = pos.y + size * 0.8f;
					for (int v = first_vertex; v < dl->VtxBuffer.Size; v++) {
						dl->VtxBuffer[v].pos.x += (baseline - dl->VtxBuffer[v].pos.y) * 0.18f;
					}
				}
				if (is_link) {
					if (highlighted || !span.link.empty()) {
						const float underline = pos.y + size + 1.0f;
						ImVec4 line_color = ImGui::ColorConvertU32ToFloat4(p_painter.link);
						line_color.w *= highlighted ? 1.0f : 0.35f;
						dl->AddLine(ImVec2(row_min.x, underline), ImVec2(row_max.x, underline), ImGui::ColorConvertFloat4ToU32(line_color));
					}
					if (p_painter.interactive && ImGui::IsMouseHoveringRect(row_min, row_max)) {
						state().hovered_span = &span;
						ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
						if (!span.link.empty() && span.link.find("://") != String::npos) {
							p_painter.tooltip = span.link;
						}
						if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
							p_painter.clicked = target;
						}
					}
				}
			}
			x += width;
			cursor = word_end;
			previous_word = true;
			any = true;
		}
	}
	return any ? y + line_height : 0.0f;
}

uint32_t rgb_of(const Color &p_color) {
	return ((uint32_t)std::lround(std::clamp(p_color.r, 0.0f, 1.0f) * 255.0f) << 16) | ((uint32_t)std::lround(std::clamp(p_color.g, 0.0f, 1.0f) * 255.0f) << 8) | (uint32_t)std::lround(std::clamp(p_color.b, 0.0f, 1.0f) * 255.0f);
}

ImU32 u32_of(uint32_t p_rgb) {
	return IM_COL32((p_rgb >> 16) & 0xff, (p_rgb >> 8) & 0xff, p_rgb & 0xff, 255);
}

// Couleur de chaque octet d'un bloc de code.
std::vector<ImU32> color_code(const String &p_code, const String &p_language, const CodeTools::Theme &p_theme) {
	std::vector<ImU32> colors(p_code.size(), u32_of(p_theme.text));
	const auto paint = [&](size_t p_from, size_t p_to, uint32_t p_rgb) {
		for (size_t i = p_from; i < p_to && i < colors.size(); i++) {
			colors[i] = u32_of(p_rgb);
		}
	};
	if (p_language == "gdscript" || p_language == "mexscript" || p_language == "mx") {
		static const std::unordered_set<std::string> declarations = { "var", "const", "func", "signal", "enum", "class", "extends", "static", "int", "float", "bool", "String", "void", "Variant", "Array", "Dictionary", "Callable" };
		std::vector<size_t> line_start = { 0 };
		for (size_t i = 0; i < p_code.size(); i++) {
			if (p_code[i] == '\n') {
				line_start.push_back(i + 1);
			}
		}
		const std::vector<CodeTools::Token> tokens = CodeTools::tokenize(p_code);
		for (size_t t = 0; t < tokens.size(); t++) {
			const CodeTools::Token &token = tokens[t];
			if (token.line < 0 || token.line >= (int)line_start.size() || token.end_line >= (int)line_start.size()) {
				continue;
			}
			const size_t from = line_start[(size_t)token.line] + (size_t)token.column;
			const size_t to = line_start[(size_t)token.end_line] + (size_t)token.end_column;
			switch (token.kind) {
				case CodeTools::Token::COMMENT:
					paint(from, to, p_theme.comment);
					break;
				case CodeTools::Token::STRING:
					paint(from, to, p_theme.string);
					break;
				case CodeTools::Token::NUMBER:
					paint(from, to, p_theme.number);
					break;
				case CodeTools::Token::ANNOTATION:
				case CodeTools::Token::NODEPATH:
					paint(from, to, p_theme.annotation);
					break;
				case CodeTools::Token::SYMBOL:
					paint(from, to, p_theme.punctuation);
					break;
				case CodeTools::Token::IDENT:
					if (declarations.count(token.text)) {
						paint(from, to, p_theme.declaration);
					} else if (CodeTools::is_keyword(token.text)) {
						paint(from, to, p_theme.keyword);
					} else if (ClassDB::class_exists(token.text) || mexscript_find_builtin(token.text)) {
						paint(from, to, p_theme.identifier);
					}
					break;
			}
		}
		return colors;
	}
	// Autres langages : seuls les commentaires sont distingués.
	std::vector<const char *> markers;
	if (p_language == "sh" || p_language == "bash" || p_language == "ini" || p_language == "yaml" || p_language == "python" || p_language == "cmake") {
		markers.push_back("#");
	}
	if (p_language == "ini") {
		markers.push_back(";");
	}
	if (p_language == "glsl" || p_language == "cpp" || p_language == "c" || p_language == "js" || p_language == "javascript" || p_language == "csharp") {
		markers.push_back("//");
	}
	if (p_language == "lua") {
		markers.push_back("--");
	}
	if (p_language == "bat") {
		markers.push_back("rem ");
		markers.push_back("::");
	}
	size_t start = 0;
	while (start < p_code.size()) {
		size_t end = p_code.find('\n', start);
		if (end == String::npos) {
			end = p_code.size();
		}
		size_t first = start;
		while (first < end && (p_code[first] == ' ' || p_code[first] == '\t')) {
			first++;
		}
		for (const char *marker : markers) {
			if (p_code.compare(first, strlen(marker), marker) == 0) {
				paint(first, end, p_theme.comment);
			}
		}
		start = end + 1;
	}
	return colors;
}

} // namespace

// ---------------------------------------------------------------------------
// Ouverture
// ---------------------------------------------------------------------------
void EditorNode::_open_doc(const String &p_class) {
	load_book();
	doc_open = true;
	doc_focus = true;
	if (!p_class.empty() && ClassDB::class_exists(p_class)) {
		doc_class = p_class;
		go_class(p_class);
	} else if (state().history.empty()) {
		go_page(0);
	}
}

void EditorNode::_open_doc_page(const String &p_file, const String &p_anchor) {
	load_book();
	doc_open = true;
	doc_focus = true;
	const int page = state().book.find(p_file, p_anchor);
	if (page >= 0) {
		go_page(page, p_anchor == state().book.pages[(size_t)page].anchor ? String() : p_anchor);
	} else if (state().history.empty()) {
		go_page(0);
	}
}

// Texture d'une image incorporée ; p_half : réduite de moitié (une capture affichée plus
// petite que nature reste ainsi lisible). Référence vide si l'image manque.
Ref<Texture2D> EditorNode::_doc_texture(const String &p_path, bool p_half) {
	const String key = p_path + (p_half ? "@2" : "");
	const auto found = doc_textures.find(key);
	if (found != doc_textures.end()) {
		return found->second;
	}
	Ref<Texture2D> full, half;
	if (const MexDocFile *file = DocMarkdown::find_file(p_path)) {
		Ref<Texture2D> decoded;
		decoded.instantiate();
		if (decoded->load_from_memory(file->data, file->size) == OK) {
			const int w = decoded->get_width();
			const int h = decoded->get_height();
			const std::vector<uint8_t> rgba = decoded->get_rgba();
			full = Texture2D::create_from_rgba(w, h, rgba.data(), RenderingServer::TEXTURE_FILTER_LINEAR);
			const int hw = std::max(w / 2, 1);
			const int hh = std::max(h / 2, 1);
			std::vector<uint8_t> small((size_t)hw * (size_t)hh * 4);
			for (int y = 0; y < hh; y++) {
				for (int x = 0; x < hw; x++) {
					for (int c = 0; c < 4; c++) {
						int sum = 0;
						for (int dy = 0; dy < 2; dy++) {
							for (int dx = 0; dx < 2; dx++) {
								const int sx = std::min(x * 2 + dx, w - 1);
								const int sy = std::min(y * 2 + dy, h - 1);
								sum += rgba[((size_t)sy * (size_t)w + (size_t)sx) * 4 + (size_t)c];
							}
						}
						small[((size_t)y * (size_t)hw + (size_t)x) * 4 + (size_t)c] = (uint8_t)((sum + 2) / 4);
					}
				}
			}
			half = Texture2D::create_from_rgba(hw, hh, small.data(), RenderingServer::TEXTURE_FILTER_LINEAR);
		} else {
			print_error("Documentation : image illisible : " + p_path);
		}
	}
	doc_textures[p_path] = full;
	doc_textures[p_path + "@2"] = half;
	return p_half ? half : full;
}

// Scénarios de test : « doc <action> [argument] ».
void EditorNode::_doc_test_command(const String &p_action, const String &p_argument) {
	DocState &s = state();
	if (p_action == "ouvrir") {
		_open_doc(p_argument);
	} else if (p_action == "page") {
		// « doc page docs/tutoriel.md [ancre] »
		const std::vector<String> parts = str_split(p_argument, " ", false);
		_open_doc_page(parts.empty() ? String("accueil") : parts[0], parts.size() > 1 ? parts[1] : String());
	} else if (p_action == "chercher") {
		_open_doc();
		doc_filter = p_argument;
	} else if (p_action == "defiler") {
		s.test_scroll = (float)atof(p_argument.c_str());
	} else if (p_action == "zoom") {
		s.zoom = p_argument;
		s.zoom_focus = true;
	} else if (p_action == "retour") {
		go_history(-1);
	} else if (p_action == "fermer") {
		doc_open = false;
	} else if (p_action == "etat") {
		String title = s.current.page >= 0 ? s.book.pages[(size_t)s.current.page].group + " / " + s.book.pages[(size_t)s.current.page].title : "Classe " + s.current.class_name;
		print_line("DOC " + title + " | historique " + itos(s.history_pos + 1) + "/" + itos((int64_t)s.history.size()) + " | pages " + itos((int64_t)s.book.pages.size()) + " | résultats " + itos((int64_t)s.hits.size()));
	}
}

// ---------------------------------------------------------------------------
// Fenêtre
// ---------------------------------------------------------------------------
void EditorNode::_draw_doc() {
	if (!doc_open) {
		return;
	}
	load_book();
	DocState &s = state();
	using EditorUI::col;
	const ImGuiViewport *viewport = ImGui::GetMainViewport();
	// Centrée sous la barre du haut (menu de l'éditeur ou en-tête du gestionnaire de projets) :
	// cette barre sert à déplacer la fenêtre de MEX et porte ses boutons, la documentation ne
	// doit pas s'ouvrir dessus.
	const float top = project_loaded ? ES(10) : ES(72); // WorkPos est déjà sous le menu de l'éditeur
	const float margin = ES(8);
	const ImVec2 room(viewport->WorkSize.x - margin * 2, viewport->WorkSize.y - top - margin * 2);
	const ImVec2 size(std::max(std::min(ES(1160), room.x), 1.0f), std::max(std::min(ES(740), room.y), 1.0f));
	ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + (viewport->WorkSize.x - size.x) * 0.5f, viewport->WorkPos.y + top + margin + (room.y - size.y) * 0.5f), ImGuiCond_Appearing);
	ImGui::SetNextWindowSize(size, ImGuiCond_Appearing);
	if (doc_focus) {
		ImGui::SetNextWindowFocus();
		doc_focus = false;
	}
	if (!ImGui::Begin(ICON_HELP "  Documentation###Doc", &doc_open, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings)) {
		ImGui::End();
		return;
	}
	if (s.history.empty()) {
		go_page(0);
	}
	if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !ImGui::GetIO().WantTextInput) {
		if (ImGui::IsKeyChordPressed(ImGuiMod_Alt | ImGuiKey_LeftArrow)) {
			go_history(-1);
		}
		if (ImGui::IsKeyChordPressed(ImGuiMod_Alt | ImGuiKey_RightArrow)) {
			go_history(1);
		}
	}
	_draw_doc_navigation();
	ImGui::SameLine();
	ImGui::BeginGroup();
	// --- Barre : historique, accueil, emplacement ---
	{
		ImGui::BeginDisabled(s.history_pos <= 0);
		if (ImGui::Button(ICON_ARROW_LEFT "##precedent")) {
			go_history(-1);
		}
		ImGui::EndDisabled();
		ImGui::SetItemTooltip("Page précédente de l'historique (Alt+Gauche)");
		ImGui::SameLine();
		ImGui::BeginDisabled(s.history_pos + 1 >= (int)s.history.size());
		if (ImGui::Button(ICON_ARROW_RIGHT "##suivant")) {
			go_history(1);
		}
		ImGui::EndDisabled();
		ImGui::SetItemTooltip("Page suivante de l'historique (Alt+Droite)");
		ImGui::SameLine();
		if (ImGui::Button(ICON_HOME "##accueil")) {
			go_page(0);
		}
		ImGui::SetItemTooltip("Sommaire de la documentation");
		ImGui::SameLine();
		ImGui::AlignTextToFramePadding();
		if (s.current.page >= 0) {
			const DocMarkdown::Page &page = s.book.pages[(size_t)s.current.page];
			if (page.group.empty()) {
				ImGui::TextDisabled("Sommaire");
			} else {
				ImGui::TextDisabled("%s  " ICON_CHEVRON_RIGHT "  %s", page.group.c_str(), page.title.c_str());
			}
		} else {
			ImGui::TextDisabled("Classes  " ICON_CHEVRON_RIGHT "  %s", s.current.class_name.c_str());
		}
	}
	if (s.current.page >= 0) {
		_draw_doc_page();
	} else {
		_draw_doc_class();
	}
	ImGui::EndGroup();
	ImGui::End();

	// --- Image en grand ---
	if (!s.zoom.empty()) {
		Ref<Texture2D> texture = _doc_texture(s.zoom, false);
		if (texture.is_null()) {
			s.zoom.clear();
		} else {
			ImGui::SetNextWindowPos(viewport->Pos);
			ImGui::SetNextWindowSize(viewport->Size);
			if (s.zoom_focus) {
				ImGui::SetNextWindowFocus();
			}
			ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.0f, 0.0f, 0.0f, 0.86f));
			ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
			ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
			ImGui::Begin("###DocZoom", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking);
			ImGui::PopStyleVar(2);
			ImGui::PopStyleColor();
			const float margin = ES(28);
			const float fit = std::min({ (viewport->Size.x - margin * 2) / (float)texture->get_width(), (viewport->Size.y - margin * 2) / (float)texture->get_height(), EditorUI::scale });
			const ImVec2 size((float)texture->get_width() * fit, (float)texture->get_height() * fit);
			const ImVec2 pos(viewport->Pos.x + (viewport->Size.x - size.x) * 0.5f, viewport->Pos.y + (viewport->Size.y - size.y) * 0.5f);
			ImDrawList *dl = ImGui::GetWindowDrawList();
			dl->AddImage((ImTextureID)(intptr_t)RenderingServer::get_singleton()->texture_get_native(texture->get_rid()), pos, ImVec2(pos.x + size.x, pos.y + size.y));
			dl->AddRect(pos, ImVec2(pos.x + size.x, pos.y + size.y), EditorUI::u32(palette.border));
			const char *hint = "Cliquez ou appuyez sur Échap pour fermer";
			dl->AddText(ImVec2(viewport->Pos.x + (viewport->Size.x - ImGui::CalcTextSize(hint).x) * 0.5f, viewport->Pos.y + viewport->Size.y - ES(22)), IM_COL32(255, 255, 255, 170), hint);
			const bool close = !s.zoom_focus && (ImGui::IsMouseClicked(ImGuiMouseButton_Left) || ImGui::IsKeyPressed(ImGuiKey_Escape) || !ImGui::IsWindowFocused());
			s.zoom_focus = false;
			ImGui::End();
			if (close) {
				s.zoom.clear();
			}
		}
	}
}

// ---------------------------------------------------------------------------
// Colonne de gauche : recherche et sommaire
// ---------------------------------------------------------------------------
void EditorNode::_draw_doc_navigation() {
	DocState &s = state();
	using EditorUI::col;
	std::vector<String> classes;
	ClassDB::get_class_list(&classes);
	std::sort(classes.begin(), classes.end());
	const String filter = str_to_lower(str_strip(doc_filter));

	ImGui::BeginChild("##sommaire", ImVec2(ES(280), 0), ImGuiChildFlags_Borders);
	ImGui::SetNextItemWidth(-FLT_MIN);
	ImGui::InputTextWithHint("##filtre", ICON_SEARCH "  Chercher dans la documentation", &doc_filter);
	ImGui::Separator();
	ImGui::BeginChild("##liste");
	const bool reveal = s.reveal;
	s.reveal = false;
	if (filter.empty()) {
		// --- Sommaire ---
		const DocMarkdown::Page *current_page = s.current.page >= 0 ? &s.book.pages[(size_t)s.current.page] : nullptr;
		if (ImGui::Selectable(ICON_HOME "  Sommaire", s.current.page == 0)) {
			go_page(0);
		}
		for (const DocGroup &group : GROUPS) {
			if (reveal && current_page && current_page->group == group.name) {
				ImGui::SetNextItemOpen(true);
			}
			const bool tutorial = String(group.name) == "Tutoriel";
			const bool opened = ImGui::TreeNodeEx(group.name, ImGuiTreeNodeFlags_SpanAvailWidth | (tutorial ? ImGuiTreeNodeFlags_DefaultOpen : 0), "%s  %s", group.icon, group.name);
			if (!opened) {
				continue;
			}
			for (size_t i = 0; i < s.book.pages.size(); i++) {
				const DocMarkdown::Page &page = s.book.pages[i];
				if (page.group != group.name) {
					continue;
				}
				const bool selected = s.current.page == (int)i;
				ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
				if (page.sections.empty()) {
					flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
				}
				if (selected) {
					flags |= ImGuiTreeNodeFlags_Selected;
					if (reveal) {
						ImGui::SetScrollHereY(0.3f);
					}
				}
				ImGui::PushID((int)i);
				const bool page_opened = ImGui::TreeNodeEx("##page", flags, "%s", page.title.c_str());
				if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) {
					go_page((int)i);
					s.reveal = false; // l'arbre ne bouge pas sous la souris
				}
				if (page_opened && !page.sections.empty()) {
					for (const DocMarkdown::Section &section : page.sections) {
						if (section.level > 3) {
							continue;
						}
						ImGui::PushStyleColor(ImGuiCol_Text, col(palette.text_dim));
						ImGui::TreeNodeEx(section.anchor.c_str(), ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_SpanAvailWidth, "%s", section.title.c_str());
						ImGui::PopStyleColor();
						if (ImGui::IsItemClicked()) {
							go_page((int)i, section.anchor);
							s.reveal = false;
						}
					}
					ImGui::TreePop();
				}
				ImGui::PopID();
			}
			ImGui::TreePop();
		}
		// --- Classes : arbre d'héritage ---
		if (reveal && s.current.page < 0) {
			ImGui::SetNextItemOpen(true);
		}
		if (ImGui::TreeNodeEx("##classes", ImGuiTreeNodeFlags_SpanAvailWidth, ICON_NODE "  Classes")) {
			std::map<String, std::vector<String>> children;
			std::vector<String> roots;
			for (const String &name : classes) {
				const String parent = ClassDB::get_parent_class(name);
				if (parent.empty()) {
					roots.push_back(name);
				} else {
					children[parent].push_back(name);
				}
			}
			const String current_class = s.current.page < 0 ? s.current.class_name : String();
			std::function<void(const String &)> draw_class = [&](const String &p_name) {
				const auto found = children.find(p_name);
				ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
				if (found == children.end()) {
					flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
				}
				if (p_name == current_class) {
					flags |= ImGuiTreeNodeFlags_Selected;
					if (reveal) {
						ImGui::SetScrollHereY(0.3f);
					}
				}
				if (p_name == "Object" || p_name == "Node") {
					ImGui::SetNextItemOpen(true, ImGuiCond_Once);
				}
				if (reveal && !current_class.empty() && ClassDB::is_parent_class(current_class, p_name)) {
					ImGui::SetNextItemOpen(true);
				}
				const bool opened = ImGui::TreeNodeEx(p_name.c_str(), flags);
				if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) {
					go_class(p_name);
					s.reveal = false;
				}
				if (opened && found != children.end()) {
					for (const String &child : found->second) {
						draw_class(child);
					}
					ImGui::TreePop();
				}
			};
			for (const String &root : roots) {
				draw_class(root);
			}
			ImGui::TreePop();
		}
	} else {
		// --- Recherche : pages dont le texte correspond, puis classes et membres ---
		const String folded = DocMarkdown::fold(str_strip(doc_filter));
		if (folded != s.search_key) {
			s.search_key = folded;
			s.hits.clear();
			for (size_t i = 0; i < s.book.pages.size(); i++) {
				const DocMarkdown::Page &page = s.book.pages[i];
				if (page.search_text.find(folded) == String::npos) {
					continue;
				}
				SearchHit hit;
				hit.page = (int)i;
				for (size_t at = page.search_text.find(folded); at != String::npos; at = page.search_text.find(folded, at + folded.size())) {
					hit.count++;
				}
				if (DocMarkdown::fold(page.title).find(folded) == String::npos) {
					for (size_t b = 0; b < page.blocks.size(); b++) {
						const DocMarkdown::Block &block = page.blocks[b];
						String text = DocMarkdown::plain_text(block.spans);
						if (block.kind == DocMarkdown::Block::CODE) {
							text = block.text;
						}
						for (const std::vector<DocMarkdown::Spans> &row : block.rows) {
							for (const DocMarkdown::Spans &cell : row) {
								text += DocMarkdown::plain_text(cell) + "  ";
							}
						}
						const String folded_text = DocMarkdown::fold(text);
						const size_t at = folded_text.find(folded);
						if (at == String::npos) {
							continue;
						}
						hit.block = (int)b;
						// Extrait : autour du mot trouvé. Le texte replié peut être plus court que
						// l'original (« œ » -> « oe » est rare) : la position est approchée.
						size_t from = at > 30 ? at - 30 : 0;
						while (from > 0 && from < text.size() && ((unsigned char)text[from] & 0xc0) == 0x80) {
							from--;
						}
						size_t to = std::min(text.size(), from + 90);
						while (to < text.size() && ((unsigned char)text[to] & 0xc0) == 0x80) {
							to++;
						}
						hit.excerpt = (from > 0 ? "..." : "") + str_replace(text.substr(from, to - from), "\n", " ") + (to < text.size() ? "..." : "");
						break;
					}
				}
				s.hits.push_back(hit);
			}
			// Les pages qui citent le plus souvent le texte d'abord ; un titre qui correspond passe devant.
			std::stable_sort(s.hits.begin(), s.hits.end(), [](const SearchHit &p_a, const SearchHit &p_b) {
				if ((p_a.block < 0) != (p_b.block < 0)) {
					return p_a.block < 0;
				}
				return p_a.count > p_b.count;
			});
		}
		int shown = 0;
		if (!s.hits.empty()) {
			ImGui::TextDisabled("Pages");
		}
		for (size_t h = 0; h < s.hits.size(); h++) {
			const SearchHit &hit = s.hits[h];
			const DocMarkdown::Page &page = s.book.pages[(size_t)hit.page];
			ImGui::PushID((int)h);
			const ImVec2 row = ImGui::GetCursorScreenPos();
			const float row_height = ImGui::GetTextLineHeight() * (hit.excerpt.empty() ? 1.0f : 2.0f) + ImGui::GetStyle().ItemSpacing.y;
			if (ImGui::Selectable("##resultat", s.current.page == hit.page, 0, ImVec2(0, row_height))) {
				go_page(hit.page, String(), hit.block);
			}
			ImDrawList *dl = ImGui::GetWindowDrawList();
			const float right = row.x + ImGui::GetContentRegionAvail().x;
			dl->PushClipRect(row, ImVec2(right, row.y + row_height), true);
			const String title = page.group.empty() ? page.title : page.group + " : " + page.title;
			dl->AddText(ImVec2(row.x + ES(4), row.y), EditorUI::u32(palette.text), title.c_str());
			if (!hit.excerpt.empty()) {
				dl->AddText(ImVec2(row.x + ES(4), row.y + ImGui::GetTextLineHeight()), EditorUI::u32(palette.text_dim), hit.excerpt.c_str());
			}
			dl->PopClipRect();
			ImGui::SetItemTooltip("%s\n%d occurrence(s)%s%s", title.c_str(), hit.count, hit.excerpt.empty() ? "" : "\n", hit.excerpt.c_str());
			ImGui::PopID();
			shown++;
		}
		bool class_title = false;
		for (const String &name : classes) {
			String member;
			bool found = matches(name, filter);
			if (!found) {
				if (ClassInfo *info = ClassDB::get_class_info(name)) {
					for (const PropertyInfo &property : info->property_list) {
						if (!(property.usage & (PROPERTY_USAGE_GROUP | PROPERTY_USAGE_CATEGORY)) && matches(property.name, filter)) {
							member = property.name;
							break;
						}
					}
					if (member.empty()) {
						for (const auto &method : info->methods) {
							if (matches(method.first, filter)) {
								member = method.first + "()";
								break;
							}
						}
					}
					if (member.empty()) {
						for (const MethodInfo &signal : info->signals) {
							if (matches(signal.name, filter)) {
								member = signal.name;
								break;
							}
						}
					}
					found = !member.empty();
				}
			}
			if (!found) {
				continue;
			}
			if (!class_title) {
				class_title = true;
				if (shown > 0) {
					ImGui::Spacing();
				}
				ImGui::TextDisabled("Classes");
			}
			shown++;
			if (ImGui::Selectable(name.c_str(), s.current.page < 0 && name == s.current.class_name)) {
				go_class(name);
			}
			if (!member.empty()) {
				ImGui::SameLine();
				ImGui::TextDisabled("%s", member.c_str());
			}
		}
		if (shown == 0) {
			ImGui::TextDisabled("Aucun résultat.");
		}
	}
	ImGui::EndChild();
	ImGui::EndChild();
}

// ---------------------------------------------------------------------------
// Page de texte (tutoriel, manuel, guide)
// ---------------------------------------------------------------------------
void EditorNode::_draw_doc_page() {
	DocState &s = state();
	using DocMarkdown::Block;
	const int page_index = s.current.page;
	const DocMarkdown::Page &page = s.book.pages[(size_t)page_index];
	const CodeTools::Theme *found_theme = CodeTools::find_theme(palette.dark ? "MEX Nuit" : "MEX Clair");
	CodeTools::Theme theme = found_theme ? *found_theme : CodeTools::get_themes()[0];
	theme.background = rgb_of(palette.bg_dark);

	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(ES(22), ES(14)));
	ImGui::BeginChild("##page", ImVec2(0, 0), ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding);
	ImGui::PopStyleVar();
	if (s.scroll_top) {
		ImGui::SetScrollY(0.0f);
		s.scroll_top = false;
	}
	if (s.test_scroll >= 0.0f) {
		ImGui::SetScrollY(s.test_scroll);
		s.test_scroll = -1.0f;
	}
	Painter painter;
	painter.draw_list = ImGui::GetWindowDrawList();
	painter.font_text = ImGui::GetFont();
	painter.font_mono = font_mono;
	painter.size = ImGui::GetFontSize();
	painter.text = EditorUI::u32(palette.text, 0.92f);
	painter.dim = EditorUI::u32(palette.text_dim);
	painter.strong = EditorUI::u32(palette.text);
	painter.link = EditorUI::u32(palette.info);
	painter.code_text = EditorUI::u32(palette.text);
	painter.code_background = EditorUI::u32(palette.dark ? palette.bg_light : palette.bg_dark, palette.dark ? 0.9f : 1.0f);
	painter.interactive = ImGui::IsWindowHovered() && s.zoom.empty();
	painter.hovered = s.hovered_span;
	s.hovered_span = nullptr;

	const float base = painter.size;
	const float column = std::min(ImGui::GetContentRegionAvail().x, ES(860));
	const float paragraph_gap = std::floor(base * 0.55f);
	const float step = ES(22); // retrait d'un niveau de liste
	Block::Kind previous = Block::PARAGRAPH;

	for (size_t b = 0; b < page.blocks.size(); b++) {
		const Block &block = page.blocks[b];
		const float indent = (float)block.indent * step;
		const float width = std::max(column - indent, ES(120));
		if (s.pending_block == (int)b) {
			ImGui::SetScrollHereY(0.15f);
			s.pending_block = -1;
		}
		ImGui::PushID((int)b);
		switch (block.kind) {
			case Block::HEADING: {
				static const float scales[] = { 1.75f, 1.75f, 1.32f, 1.14f, 1.05f, 1.0f };
				const float size = std::floor(base * scales[std::clamp(block.level, 1, 6) - 1]);
				if (b > 0) {
					ImGui::Dummy(ImVec2(0, block.level <= 2 ? base * 0.4f : base * 0.9f));
				}
				if (!s.pending_anchor.empty() && block.info == s.pending_anchor) {
					ImGui::SetScrollHereY(0.0f);
					s.pending_anchor.clear();
				}
				const ImVec2 origin = ImGui::GetCursorScreenPos();
				const float height = flow(painter, block.spans, origin, column, size, block.level <= 2 ? EditorUI::u32(palette.accent) : EditorUI::u32(palette.text), block.level > 2);
				ImGui::Dummy(ImVec2(column, height));
				if (block.level <= 2) {
					const ImVec2 line = ImGui::GetCursorScreenPos();
					painter.draw_list->AddLine(ImVec2(line.x, line.y), ImVec2(line.x + column, line.y), EditorUI::u32(palette.border));
					ImGui::Dummy(ImVec2(0, base * 0.45f));
				}
			} break;
			case Block::PARAGRAPH: {
				const ImVec2 origin = ImGui::GetCursorScreenPos();
				const float height = flow(painter, block.spans, ImVec2(origin.x + indent, origin.y), width, base, painter.text);
				ImGui::Dummy(ImVec2(column, height + paragraph_gap));
			} break;
			case Block::LIST_ITEM: {
				const ImVec2 origin = ImGui::GetCursorScreenPos();
				const float left = origin.x + indent;
				const float line_height = std::floor(base * 1.5f);
				if (block.ordered) {
					const String number = itos(block.number) + ".";
					painter.draw_list->AddText(ImVec2(left + step - ES(6) - ImGui::CalcTextSize(number.c_str()).x, origin.y + (line_height - base) * 0.5f), EditorUI::u32(palette.accent), number.c_str());
				} else {
					painter.draw_list->AddCircleFilled(ImVec2(left + step * 0.45f, origin.y + line_height * 0.5f), std::max(2.0f, base * 0.14f), EditorUI::u32(block.indent > 0 ? palette.text_dim : palette.accent));
				}
				const float height = flow(painter, block.spans, ImVec2(left + step, origin.y), std::max(width - step, ES(120)), base, painter.text);
				// Les éléments d'une même liste se suivent de près.
				const bool last = b + 1 >= page.blocks.size() || (page.blocks[b + 1].kind != Block::LIST_ITEM && page.blocks[b + 1].indent == 0);
				ImGui::Dummy(ImVec2(column, std::max(height, line_height) + (last ? paragraph_gap : std::floor(base * 0.2f))));
			} break;
			case Block::QUOTE: {
				const ImVec2 origin = ImGui::GetCursorScreenPos();
				const float pad = ES(12);
				const float height = flow(painter, block.spans, ImVec2(origin.x + indent + pad, origin.y + ES(2)), width - pad, base, painter.dim);
				painter.draw_list->AddRectFilled(ImVec2(origin.x + indent, origin.y), ImVec2(origin.x + indent + ES(3), origin.y + height + ES(4)), EditorUI::u32(palette.accent, 0.7f));
				ImGui::Dummy(ImVec2(column, height + ES(4) + paragraph_gap));
			} break;
			case Block::RULE: {
				const ImVec2 origin = ImGui::GetCursorScreenPos();
				painter.draw_list->AddLine(ImVec2(origin.x, origin.y + ES(4)), ImVec2(origin.x + column, origin.y + ES(4)), EditorUI::u32(palette.border));
				ImGui::Dummy(ImVec2(column, ES(8) + paragraph_gap));
			} break;
			case Block::IMAGE: {
				const DocMarkdown::Link link = s.book.resolve(page.file, block.text);
				Ref<Texture2D> full = link.kind == DocMarkdown::Link::IMAGE ? _doc_texture(link.target, false) : Ref<Texture2D>();
				if (full.is_null()) {
					ImGui::TextDisabled("[image : %s]", block.info.c_str());
					break;
				}
				// À sa taille (à l'échelle de l'interface) si elle tient, sinon à la largeur de la colonne.
				const float natural = (float)full->get_width() * EditorUI::scale;
				const float shown = std::min(natural, width);
				const float ratio = shown / (float)full->get_width();
				const ImVec2 size(std::floor(shown), std::floor((float)full->get_height() * ratio));
				Ref<Texture2D> texture = ratio <= 0.75f ? _doc_texture(link.target, true) : full;
				if (texture.is_null()) {
					texture = full;
				}
				if (previous == Block::IMAGE) {
					ImGui::Dummy(ImVec2(0, ES(2)));
				}
				const ImVec2 origin = ImGui::GetCursorScreenPos();
				const ImVec2 pos(origin.x + indent, origin.y);
				ImGui::SetCursorScreenPos(pos);
				if (ImGui::InvisibleButton("##image", size)) {
					s.zoom = link.target;
					s.zoom_focus = true;
				}
				const bool hovered = ImGui::IsItemHovered();
				if (ImGui::IsItemVisible()) {
					painter.draw_list->AddImage((ImTextureID)(intptr_t)RenderingServer::get_singleton()->texture_get_native(texture->get_rid()), pos, ImVec2(pos.x + size.x, pos.y + size.y));
					painter.draw_list->AddRect(pos, ImVec2(pos.x + size.x, pos.y + size.y), EditorUI::u32(hovered ? palette.accent : palette.border), 2.0f);
				}
				if (hovered) {
					ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
					if (ratio < 0.98f) {
						ImGui::SetTooltip("Cliquez pour agrandir");
					}
				}
				if (!block.info.empty()) {
					const ImVec2 caption = ImGui::GetCursorScreenPos();
					DocMarkdown::Spans spans(1);
					spans[0].text = block.info;
					spans[0].style = DocMarkdown::Span::ITALIC;
					const float height = flow(painter, spans, ImVec2(caption.x + indent, caption.y), width, std::floor(base * 0.92f), painter.dim);
					ImGui::Dummy(ImVec2(column, height));
				}
				ImGui::Dummy(ImVec2(0, paragraph_gap));
			} break;
			case Block::CODE: {
				ImFont *mono = font_mono ? font_mono : painter.font_text;
				const float size = std::floor(base * 0.95f);
				const float line_height = std::floor(size * 1.38f);
				const float pad = ES(10);
				String code = block.text;
				while (!code.empty() && code.back() == '\n') {
					code.pop_back();
				}
				const std::vector<ImU32> colors = color_code(code, block.info, theme);
				// Lignes et largeur.
				std::vector<std::pair<size_t, size_t>> lines;
				float widest = 0.0f;
				for (size_t start = 0; start <= code.size();) {
					size_t end = code.find('\n', start);
					if (end == String::npos) {
						end = code.size();
					}
					lines.push_back({ start, end });
					widest = std::max(widest, mono->CalcTextSizeA(size, FLT_MAX, 0.0f, code.c_str() + start, code.c_str() + end).x);
					start = end + 1;
				}
				const bool scrolls = widest + pad * 2 > width;
				const float height = (float)lines.size() * line_height + pad * 2 + (scrolls ? ImGui::GetStyle().ScrollbarSize : 0.0f);
				const ImVec2 origin = ImGui::GetCursorScreenPos();
				ImGui::SetCursorScreenPos(ImVec2(origin.x + indent, origin.y));
				ImGui::PushStyleColor(ImGuiCol_ChildBg, ImGui::ColorConvertU32ToFloat4(u32_of(theme.background)));
				ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
				const bool code_visible = ImGui::BeginChild("##code", ImVec2(width, height), ImGuiChildFlags_Borders, scrolls ? ImGuiWindowFlags_HorizontalScrollbar : (ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse));
				ImGui::PopStyleVar();
				ImGui::PopStyleColor();
				if (code_visible) {
					ImDrawList *dl = ImGui::GetWindowDrawList();
					const ImVec2 start = ImGui::GetCursorScreenPos();
					for (size_t l = 0; l < lines.size(); l++) {
						float x = start.x + pad;
						const float y = start.y + pad + (float)l * line_height + (line_height - size) * 0.5f;
						// Par suites d'octets de même couleur.
						size_t from = lines[l].first;
						while (from < lines[l].second) {
							size_t to = from + 1;
							while (to < lines[l].second && (colors[to] == colors[from] || ((unsigned char)code[to] & 0xc0) == 0x80)) {
								to++;
							}
							dl->AddText(mono, size, ImVec2(x, y), colors[from], code.c_str() + from, code.c_str() + to);
							x += mono->CalcTextSizeA(size, FLT_MAX, 0.0f, code.c_str() + from, code.c_str() + to).x;
							from = to;
						}
					}
				}
				ImGui::Dummy(ImVec2(widest + pad * 2, (float)lines.size() * line_height + pad * 2 - 2.0f));
				const bool hovered = ImGui::IsWindowHovered();
				ImGui::EndChild();
				// Bouton « Copier », dans l'angle, quand la souris est sur le bloc.
				if (hovered || ImGui::IsMouseHoveringRect(ImVec2(origin.x + indent, origin.y), ImVec2(origin.x + indent + width, origin.y + height))) {
					const ImVec2 after = ImGui::GetCursorScreenPos();
					const float button = ImGui::GetFrameHeight();
					ImGui::SetCursorScreenPos(ImVec2(origin.x + indent + width - button - ES(6), origin.y + ES(5)));
					if (ImGui::Button(ICON_COPY "##copier", ImVec2(button, button))) {
						ImGui::SetClipboardText(code.c_str());
					}
					ImGui::SetItemTooltip("Copier ce code");
					ImGui::SetCursorScreenPos(after);
				}
				ImGui::Dummy(ImVec2(0, paragraph_gap - ImGui::GetStyle().ItemSpacing.y));
			} break;
			case Block::TABLE: {
				if (block.rows.empty() || block.rows[0].empty()) {
					break;
				}
				const int columns = (int)block.rows[0].size();
				// Largeur de chaque colonne : selon son texte le plus long, dans des bornes.
				std::vector<float> weights((size_t)columns, 6.0f);
				for (const std::vector<DocMarkdown::Spans> &row : block.rows) {
					for (int c = 0; c < columns && c < (int)row.size(); c++) {
						weights[(size_t)c] = std::max(weights[(size_t)c], std::min((float)DocMarkdown::plain_text(row[(size_t)c]).size(), 46.0f));
					}
				}
				const ImVec2 origin = ImGui::GetCursorScreenPos();
				ImGui::SetCursorScreenPos(ImVec2(origin.x + indent, origin.y));
				ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(ES(8), ES(5)));
				if (ImGui::BeginTable("##tableau", columns, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp, ImVec2(width, 0))) {
					for (int c = 0; c < columns; c++) {
						ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthStretch, weights[(size_t)c]);
					}
					for (size_t r = 0; r < block.rows.size(); r++) {
						ImGui::TableNextRow();
						if (r == 0) {
							ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, EditorUI::u32(palette.bg_light));
						}
						for (int c = 0; c < columns; c++) {
							ImGui::TableNextColumn();
							painter.draw_list = ImGui::GetWindowDrawList();
							const ImVec2 cell = ImGui::GetCursorScreenPos();
							const float cell_width = std::max(ImGui::GetContentRegionAvail().x, ES(30));
							const float height = flow(painter, block.rows[r][(size_t)c], cell, cell_width, base, painter.text, r == 0);
							ImGui::Dummy(ImVec2(cell_width, std::max(height, base)));
						}
					}
					ImGui::EndTable();
				}
				ImGui::PopStyleVar();
				painter.draw_list = ImGui::GetWindowDrawList();
				ImGui::Dummy(ImVec2(0, paragraph_gap));
			} break;
		}
		previous = block.kind;
		ImGui::PopID();
	}

	// --- Page précédente, page suivante (dans le même fichier) ---
	if (!page.group.empty()) {
		ImGui::Dummy(ImVec2(0, base));
		const ImVec2 line = ImGui::GetCursorScreenPos();
		painter.draw_list->AddLine(line, ImVec2(line.x + column, line.y), EditorUI::u32(palette.border));
		ImGui::Dummy(ImVec2(0, base * 0.4f));
		const int before = page_index > 0 && s.book.pages[(size_t)page_index - 1].file == page.file ? page_index - 1 : -1;
		const int after = page_index + 1 < (int)s.book.pages.size() && s.book.pages[(size_t)page_index + 1].file == page.file ? page_index + 1 : -1;
		if (before >= 0) {
			if (ImGui::Button((String(ICON_ARROW_LEFT "  ") + s.book.pages[(size_t)before].title + "##avant").c_str())) {
				go_page(before);
			}
		}
		if (after >= 0) {
			const String label = s.book.pages[(size_t)after].title + "  " ICON_ARROW_RIGHT "##apres";
			const float label_width = ImGui::CalcTextSize(label.c_str(), nullptr, true).x + ImGui::GetStyle().FramePadding.x * 2;
			if (before >= 0) {
				ImGui::SameLine();
			}
			// Aligné sur le bord droit de la colonne de texte, s'il reste de la place.
			ImGui::SetCursorPosX(std::max(ImGui::GetCursorPosX(), ImGui::GetCursorStartPos().x + column - label_width));
			if (ImGui::Button(label.c_str())) {
				go_page(after);
			}
		}
	}
	ImGui::Dummy(ImVec2(0, base));

	if (!painter.tooltip.empty()) {
		ImGui::SetTooltip("%s", painter.tooltip.c_str());
	}
	if (!painter.clicked.empty()) {
		follow_link(page.file, painter.clicked);
	}
	// Clic droit : copier le texte de la page.
	if (ImGui::BeginPopupContextWindow("##page_menu")) {
		if (ImGui::MenuItem(ICON_COPY "  Copier le texte de la page")) {
			String text;
			for (const Block &block : page.blocks) {
				if (block.kind == Block::CODE) {
					text += block.text + "\n";
				} else if (block.kind == Block::TABLE) {
					for (const std::vector<DocMarkdown::Spans> &row : block.rows) {
						for (size_t c = 0; c < row.size(); c++) {
							text += (c ? "\t" : "") + DocMarkdown::plain_text(row[c]);
						}
						text += "\n";
					}
					text += "\n";
				} else if (block.kind == Block::LIST_ITEM) {
					text += (block.ordered ? itos(block.number) + ". " : String("- ")) + DocMarkdown::plain_text(block.spans) + "\n";
				} else if (block.kind != Block::IMAGE && block.kind != Block::RULE) {
					text += DocMarkdown::plain_text(block.spans) + "\n\n";
				}
			}
			ImGui::SetClipboardText(text.c_str());
		}
		ImGui::EndPopup();
	}
	ImGui::EndChild();
}

// ---------------------------------------------------------------------------
// Page d'une classe
// ---------------------------------------------------------------------------
void EditorNode::_draw_doc_class() {
	DocState &s = state();
	using EditorUI::col;
	std::vector<String> classes;
	ClassDB::get_class_list(&classes);
	std::sort(classes.begin(), classes.end());
	if (s.current.class_name.empty() || !ClassDB::class_exists(s.current.class_name)) {
		s.current.class_name = "Node";
	}
	ImGui::BeginChild("##page_classe", ImVec2(0, 0), ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding);
	if (s.scroll_top) {
		ImGui::SetScrollY(0.0f);
		s.scroll_top = false;
	}
	const String shown_class = s.current.class_name; // un clic sur un lien change la classe pendant le dessin
	String clicked_class;
	ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.5f);
	ImGui::TextColored(col(palette.accent), "%s", shown_class.c_str());
	ImGui::PopFont();
	const auto link = [&](const String &p_name) {
		ImGui::PushStyleColor(ImGuiCol_Text, col(palette.info));
		ImGui::TextUnformatted(p_name.c_str());
		ImGui::PopStyleColor();
		if (ImGui::IsItemHovered()) {
			ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
		}
		if (ImGui::IsItemClicked()) {
			clicked_class = p_name;
		}
	};
	// Chaîne d'héritage.
	{
		String parent = ClassDB::get_parent_class(shown_class);
		if (!parent.empty()) {
			ImGui::TextDisabled("Hérite de");
			while (!parent.empty()) {
				ImGui::SameLine();
				link(parent);
				parent = ClassDB::get_parent_class(parent);
				if (!parent.empty()) {
					ImGui::SameLine();
					ImGui::TextDisabled("<");
				}
			}
		}
		std::vector<String> heirs;
		for (const String &name : classes) {
			if (ClassDB::get_parent_class(name) == shown_class) {
				heirs.push_back(name);
			}
		}
		if (!heirs.empty()) {
			ImGui::TextDisabled("Héritée par");
			const float right = ImGui::GetWindowPos().x + ImGui::GetWindowWidth() - ES(24);
			for (const String &heir : heirs) {
				ImGui::SameLine();
				if (ImGui::GetCursorScreenPos().x + ImGui::CalcTextSize(heir.c_str()).x > right) {
					ImGui::NewLine();
				}
				link(heir);
			}
		}
	}
	ImGui::Spacing();
	const auto description = descriptions().find(shown_class);
	if (description != descriptions().end()) {
		ImGui::PushTextWrapPos(0.0f);
		ImGui::TextUnformatted(description->second);
		ImGui::PopTextWrapPos();
	}
	if (!ClassDB::can_instantiate(shown_class)) {
		ImGui::TextDisabled("Classe de base ou singleton : elle ne se crée pas avec .new().");
	}
	// Pages du manuel et du guide qui citent cette classe.
	{
		const String needle = DocMarkdown::fold(shown_class);
		std::vector<int> cited;
		for (size_t i = 0; i < s.book.pages.size() && cited.size() < 6; i++) {
			const String &text = s.book.pages[i].search_text;
			for (size_t at = text.find(needle); at != String::npos; at = text.find(needle, at + 1)) {
				// Le nom entier : « Node » ne doit pas compter « Node2D ».
				const bool start_ok = at == 0 || !(isalnum((unsigned char)text[at - 1]) || text[at - 1] == '_');
				const size_t end = at + needle.size();
				const bool end_ok = end >= text.size() || !(isalnum((unsigned char)text[end]) || text[end] == '_');
				if (start_ok && end_ok) {
					cited.push_back((int)i);
					break;
				}
			}
		}
		if (!cited.empty()) {
			ImGui::Spacing();
			ImGui::TextDisabled("Citée dans");
			const float right = ImGui::GetWindowPos().x + ImGui::GetWindowWidth() - ES(24);
			for (int index : cited) {
				const DocMarkdown::Page &cited_page = s.book.pages[(size_t)index];
				const String label = cited_page.group + " : " + cited_page.title;
				ImGui::SameLine();
				if (ImGui::GetCursorScreenPos().x + ImGui::CalcTextSize(label.c_str()).x > right) {
					ImGui::NewLine();
				}
				ImGui::PushID(index);
				ImGui::PushStyleColor(ImGuiCol_Text, col(palette.info));
				ImGui::TextUnformatted(label.c_str());
				ImGui::PopStyleColor();
				if (ImGui::IsItemHovered()) {
					ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
				}
				if (ImGui::IsItemClicked()) {
					// Sur le premier passage qui cite la classe.
					int target_block = -1;
					for (size_t b = 0; b < cited_page.blocks.size() && target_block < 0; b++) {
						const DocMarkdown::Block &block = cited_page.blocks[b];
						String text = DocMarkdown::plain_text(block.spans) + " " + (block.kind == DocMarkdown::Block::CODE ? block.text : String());
						for (const std::vector<DocMarkdown::Spans> &row : block.rows) {
							for (const DocMarkdown::Spans &cell : row) {
								text += DocMarkdown::plain_text(cell) + " ";
							}
						}
						if (text.find(shown_class) != String::npos) {
							target_block = (int)b;
						}
					}
					go_page(index, String(), target_block);
				}
				ImGui::PopID();
			}
		}
	}
	ImGui::Spacing();

	const auto members = [&](const String &p_class, bool p_inherited) {
		ClassInfo *info = ClassDB::get_class_info(p_class);
		if (!info) {
			return;
		}
		ImGui::PushID(p_class.c_str());
		std::vector<const PropertyInfo *> properties;
		for (const PropertyInfo &property : info->property_list) {
			if (!(property.usage & (PROPERTY_USAGE_GROUP | PROPERTY_USAGE_CATEGORY))) {
				properties.push_back(&property);
			}
		}
		if (!properties.empty()) {
			ImGui::SeparatorText(p_inherited ? "Propriétés héritées" : "Propriétés");
			if (ImGui::BeginTable("##proprietes", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
				ImGui::TableSetupColumn("##type", ImGuiTableColumnFlags_WidthStretch, 1.0f);
				ImGui::TableSetupColumn("##nom", ImGuiTableColumnFlags_WidthStretch, 1.6f);
				ImGui::TableSetupColumn("##valeurs", ImGuiTableColumnFlags_WidthStretch, 2.4f);
				for (const PropertyInfo *property : properties) {
					ImGui::TableNextRow();
					ImGui::TableNextColumn();
					ImGui::TextColored(col(palette.info), "%s", Variant::get_type_name(property->type).c_str());
					ImGui::TableNextColumn();
					if (font_mono) {
						ImGui::PushFont(font_mono, 0.0f);
					}
					ImGui::TextUnformatted(property->name.c_str());
					if (font_mono) {
						ImGui::PopFont();
					}
					ImGui::TableNextColumn();
					if (!property->hint_string.empty()) {
						ImGui::TextDisabled("%s", property->hint_string.size() > 90 ? (property->hint_string.substr(0, 90) + "...").c_str() : property->hint_string.c_str());
					}
				}
				ImGui::EndTable();
			}
		}
		std::vector<String> methods;
		for (const auto &method : info->methods) {
			const MethodBind *bind = method.second;
			methods.push_back(method.first + "(" + (bind ? bind->get_signature() : String()) + ")");
		}
		std::sort(methods.begin(), methods.end());
		if (!methods.empty()) {
			ImGui::SeparatorText(p_inherited ? "Méthodes héritées" : "Méthodes");
			if (font_mono) {
				ImGui::PushFont(font_mono, 0.0f);
			}
			if (ImGui::BeginTable("##methodes", ImGui::GetContentRegionAvail().x > ES(520) ? 2 : 1)) {
				for (const String &method : methods) {
					ImGui::TableNextColumn();
					// Une signature longue passe à la ligne au lieu d'être coupée par la colonne.
					ImGui::PushTextWrapPos(0.0f);
					ImGui::TextUnformatted(method.c_str());
					ImGui::PopTextWrapPos();
				}
				ImGui::EndTable();
			}
			if (font_mono) {
				ImGui::PopFont();
			}
		}
		if (!info->signals.empty()) {
			ImGui::SeparatorText(p_inherited ? "Signaux hérités" : "Signaux");
			for (const MethodInfo &signal : info->signals) {
				String text = signal.name + "(";
				for (size_t i = 0; i < signal.arguments.size(); i++) {
					text += (i ? ", " : "") + signal.arguments[i].name;
				}
				text += ")";
				ImGui::TextColored(col(palette.success), ICON_SIGNAL);
				ImGui::SameLine();
				ImGui::TextUnformatted(text.c_str());
			}
		}
		if (!info->constants.empty()) {
			std::vector<std::pair<long long, String>> constants;
			for (const auto &constant : info->constants) {
				constants.push_back({ (long long)constant.second, constant.first });
			}
			std::sort(constants.begin(), constants.end());
			ImGui::SeparatorText(p_inherited ? "Constantes héritées" : "Constantes");
			if (ImGui::BeginTable("##constantes", ImGui::GetContentRegionAvail().x > ES(520) ? 2 : 1)) {
				for (const auto &constant : constants) {
					ImGui::TableNextColumn();
					ImGui::Text("%s = %lld", constant.second.c_str(), constant.first);
				}
				ImGui::EndTable();
			}
		}
		if (properties.empty() && methods.empty() && info->signals.empty() && info->constants.empty() && !p_inherited) {
			ImGui::TextDisabled("Cette classe n'ajoute aucun membre à ceux dont elle hérite.");
		}
		ImGui::PopID();
	};
	members(shown_class, false);
	// Membres hérités, classe par classe, repliés.
	for (String parent = ClassDB::get_parent_class(shown_class); !parent.empty(); parent = ClassDB::get_parent_class(parent)) {
		ImGui::Spacing();
		if (ImGui::CollapsingHeader((String("Hérité de ") + parent + "###herite_" + parent).c_str())) {
			ImGui::Indent(ES(8));
			members(parent, true);
			ImGui::Unindent(ES(8));
		}
	}
	ImGui::Spacing();
	EditorUI::hint("Ces listes sont lues dans le moteur en cours d'exécution. Le manuel et le guide de MexScript, dans le sommaire à gauche, donnent les explications et les exemples.");
	ImGui::EndChild();
	if (!clicked_class.empty()) {
		go_class(clicked_class);
	}
}
