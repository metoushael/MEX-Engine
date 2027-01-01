// Paramètres du projet : onglets « Démarrage », « Mobile » et « Personnalisés ».
#include "editor_node.h"

#include "core/config/project_settings.h"
#include "core/input/input.h"
#include "core/io/file_access.h"
#include "core/string/ustring.h"
#include "editor_i18n.h"
#include "editor_ui.h"

#include "imgui.h"
#include "misc/cpp/imgui_stdlib.h"

#include <algorithm>
#include <cmath>

namespace {

using EditorUI::col;
using EditorUI::u32;

// Liste déroulante de valeurs fixes : p_values[i] est écrit dans le réglage, p_labels[i] affiché.
bool _combo_setting(const char *p_label, const String &p_key, const char *const *p_values, const char *const *p_labels, int p_count, float p_width) {
	ProjectSettings *ps = ProjectSettings::get_singleton();
	const String current = ps->get_setting(p_key).as_string();
	int index = 0;
	for (int i = 0; i < p_count; i++) {
		if (current == p_values[i]) {
			index = i;
		}
	}
	bool changed = false;
	ImGui::SetNextItemWidth(p_width);
	if (ImGui::BeginCombo(p_label, p_labels[index])) {
		for (int i = 0; i < p_count; i++) {
			if (ImGui::Selectable(p_labels[i], i == index)) {
				ps->set_setting(p_key, Variant(String(p_values[i])));
				changed = true;
			}
		}
		ImGui::EndCombo();
	}
	return changed;
}

bool _float_setting(const char *p_label, const String &p_key, float p_min, float p_max, const char *p_format, float p_width) {
	ProjectSettings *ps = ProjectSettings::get_singleton();
	float value = (float)ps->get_setting(p_key).as_float();
	ImGui::SetNextItemWidth(p_width);
	if (ImGui::SliderFloat(p_label, &value, p_min, p_max, p_format)) {
		ps->set_setting(p_key, Variant((double)std::clamp(value, p_min, p_max)));
		return true;
	}
	return false;
}

bool _bool_setting(const char *p_label, const String &p_key) {
	ProjectSettings *ps = ProjectSettings::get_singleton();
	bool value = ps->get_setting(p_key).as_bool();
	if (ImGui::Checkbox(p_label, &value)) {
		ps->set_setting(p_key, Variant(value));
		return true;
	}
	return false;
}

// Liste déroulante des actions du projet (Paramètres du projet > Contrôles).
bool _action_setting(const char *p_label, const String &p_key, float p_width) {
	ProjectSettings *ps = ProjectSettings::get_singleton();
	const String current = ps->get_setting(p_key).as_string();
	bool changed = false;
	ImGui::SetNextItemWidth(p_width);
	if (ImGui::BeginCombo(p_label, current.empty() ? "<aucune>" : current.c_str())) {
		if (ImGui::Selectable("<aucune>", current.empty())) {
			ps->set_setting(p_key, Variant(String()));
			changed = true;
		}
		const Array actions = InputMap::get_singleton()->get_actions();
		std::vector<String> names;
		for (int i = 0; i < actions.size(); i++) {
			names.push_back(actions[i].as_string());
		}
		std::sort(names.begin(), names.end());
		for (const String &name : names) {
			if (ImGui::Selectable(name.c_str(), name == current)) {
				ps->set_setting(p_key, Variant(name));
				changed = true;
			}
		}
		ImGui::EndCombo();
	}
	return changed;
}

} // namespace

// ---------------------------------------------------------------------------
// Démarrage : écran affiché au lancement du jeu
// ---------------------------------------------------------------------------
void EditorNode::_draw_settings_boot_tab(bool &r_changed) {
	ProjectSettings *ps = ProjectSettings::get_singleton();
	ImGui::PushTextWrapPos(0.0f);
	ImGui::TextDisabled("L'écran de démarrage s'affiche un instant au lancement du jeu, avant la première scène : le logo de MEX, ou votre image.");
	ImGui::PopTextWrapPos();
	ImGui::Spacing();
	r_changed |= _bool_setting("Afficher l'écran de démarrage", "application/boot_splash/show");
	ImGui::SetItemTooltip("Décoché : le jeu ouvre directement sa première scène.");
	const bool shown = ps->get_setting("application/boot_splash/show").as_bool();
	ImGui::BeginDisabled(!shown);
	{
		std::string image = ps->get_setting("application/boot_splash/image").as_string();
		ImGui::SetNextItemWidth(ES(340));
		if (ImGui::InputTextWithHint("Image", "Vide : logo de MEX", &image)) {
			ps->set_setting("application/boot_splash/image", Variant(String(image)));
			r_changed = true;
		}
		ImGui::SetItemTooltip("Image affichée au centre de l'écran, par exemple res://demarrage.png.\nVide : le logo de MEX.");
		if (ImGui::Button(ICON_FOLDER_OPEN "  Choisir dans le projet...##boot")) {
			_open_file_dialog("Image de l'écran de démarrage", { "png", "jpg", "jpeg", "bmp", "tga" }, false, [this](const String &p_path) {
				ProjectSettings::get_singleton()->set_setting("application/boot_splash/image", Variant(p_path));
				ProjectSettings::get_singleton()->save();
			});
		}
		ImGui::SameLine();
		if (ImGui::Button(ICON_DOWNLOAD "  Importer de l'ordinateur...##boot")) {
			_import_image_setting("application/boot_splash/image");
		}
		ImGui::SameLine();
		ImGui::BeginDisabled(image.empty());
		if (ImGui::Button(ICON_UNDO "  Logo de MEX##boot")) {
			ps->set_setting("application/boot_splash/image", Variant(String()));
			r_changed = true;
		}
		ImGui::EndDisabled();
	}
	Color background = ps->get_setting("application/boot_splash/bg_color").as_color();
	{
		float rgb[3] = { background.r, background.g, background.b };
		ImGui::SetNextItemWidth(ES(340));
		if (ImGui::ColorEdit3("Couleur du fond##boot", rgb)) {
			background = Color(rgb[0], rgb[1], rgb[2], 1.0f);
			ps->set_setting("application/boot_splash/bg_color", Variant(background));
			r_changed = true;
		}
	}
	{
		int time = (int)ps->get_setting("application/boot_splash/minimum_display_time").as_int();
		ImGui::SetNextItemWidth(ES(340));
		if (ImGui::SliderInt("Durée d'affichage", &time, 0, 6000, "%d ms")) {
			ps->set_setting("application/boot_splash/minimum_display_time", Variant((int64_t)std::clamp(time, 0, 10000)));
			r_changed = true;
		}
		ImGui::SetItemTooltip("Temps pendant lequel l'écran reste affiché (en millisecondes).\nLe jeu se charge pendant ce temps.");
	}
	// Aperçu, aux proportions du jeu.
	ImGui::Spacing();
	ImGui::TextDisabled("Aperçu");
	const float aspect = std::max(0.3f, (float)GLOBAL_GET("display/width").as_int() / std::max(1.0f, (float)GLOBAL_GET("display/height").as_int()));
	const float height = ES(190);
	const float width = std::min(height * aspect, ImGui::GetContentRegionAvail().x);
	const ImVec2 pos = ImGui::GetCursorScreenPos();
	ImGui::Dummy(ImVec2(width, height));
	ImDrawList *dl = ImGui::GetWindowDrawList();
	dl->AddRectFilled(pos, ImVec2(pos.x + width, pos.y + height), u32(background), ES(4));
	dl->AddRect(pos, ImVec2(pos.x + width, pos.y + height), u32(palette.border), ES(4));
	const String image = ps->get_setting("application/boot_splash/image").as_string();
	const float box = height * 0.5f;
	const Vector2 box_min(pos.x + (width - box) * 0.5f, pos.y + (height - box) * 0.5f);
	if (image.empty() || !FileAccess::exists(image) || !_draw_preview(image, box_min, box_min + Vector2(box, box))) {
		// Le logo de MEX tel qu'il apparaît dans le jeu (symbole et mot, sur fond sombre ou clair).
		const bool dark_before = palette.dark;
		palette.dark = background.r * 0.3f + background.g * 0.59f + background.b * 0.11f < 0.5f;
		const float symbol_h = height * 0.34f;
		_draw_brand_stacked(dl, pos.x + width * 0.5f, pos.y + (height - symbol_h * 1.47f) * 0.5f, symbol_h);
		palette.dark = dark_before;
	}
	ImGui::EndDisabled();
	ImGui::Spacing();
	ImGui::TextDisabled("Depuis l'éditeur : Éditeur > Préférences > Fenêtre du jeu permet de le passer pendant le travail.");
}

// ---------------------------------------------------------------------------
// Mobile : orientation, écran, commandes tactiles à l'écran
// ---------------------------------------------------------------------------
void EditorNode::_draw_settings_mobile_tab(bool &r_changed) {
	ProjectSettings *ps = ProjectSettings::get_singleton();
	const float field_w = ES(300);
	ImGui::SeparatorText("Écran");
	{
		static const char *values[] = { "landscape", "portrait", "sensor_landscape", "sensor_portrait", "sensor" };
		static const char *labels[] = { "Paysage", "Portrait", "Paysage, dans les deux sens", "Portrait, dans les deux sens", "Suit la position de l'appareil" };
		r_changed |= _combo_setting("Orientation", "mobile/orientation", values, labels, 5, field_w);
		ImGui::SetItemTooltip("Sens de l'écran sur téléphone et tablette (export Android).");
	}
	r_changed |= _bool_setting("Garder l'écran allumé", "mobile/keep_screen_on");
	ImGui::SetItemTooltip("L'appareil ne se met pas en veille pendant le jeu.");
	r_changed |= _bool_setting("Plein écran immersif", "mobile/immersive");
	ImGui::SetItemTooltip("Masque la barre d'état et les boutons du système (Android).");
	r_changed |= _bool_setting("Simuler l'écran tactile avec la souris", "input_devices/pointing/emulate_touch_from_mouse");
	ImGui::SetItemTooltip("Pour essayer les commandes tactiles sur un ordinateur : le clic gauche agit comme un doigt.");

	ImGui::SeparatorText("Commandes tactiles à l'écran");
	ImGui::PushTextWrapPos(0.0f);
	ImGui::TextDisabled("Des manettes et des boutons dessinés par-dessus le jeu, sans rien ajouter aux scènes. Chacun déclenche une action du projet (onglet Contrôles) : le même script sert au clavier, à la manette et au tactile.");
	ImGui::PopTextWrapPos();
	{
		static const char *values[] = { "auto", "always", "never" };
		static const char *labels[] = { "Sur écran tactile seulement", "Toujours (aussi sur ordinateur)", "Jamais" };
		r_changed |= _combo_setting("Affichage", "mobile/touch_controls/show", values, labels, 3, field_w);
	}
	r_changed |= _float_setting("Opacité", "mobile/touch_controls/opacity", 0.1f, 1.0f, "%.2f", field_w);

	struct Item {
		const char *key;
		const char *name;
		bool stick;
	};
	static const Item items[] = {
		{ "left_stick", "Manette gauche", true }, { "right_stick", "Manette droite", true },
		{ "button_a", "Bouton A", false }, { "button_b", "Bouton B", false }, { "button_c", "Bouton C", false }, { "button_d", "Bouton D", false },
	};
	static int selected = 0;

	// --- Disposition : un écran miniature, chaque commande se déplace à la souris ---
	ImGui::Spacing();
	ImGui::TextDisabled("Disposition (glissez une commande pour la placer)");
	const float game_w = std::max(1.0f, (float)GLOBAL_GET("display/width").as_int()), game_h = std::max(1.0f, (float)GLOBAL_GET("display/height").as_int());
	const String orientation = ps->get_setting("mobile/orientation").as_string();
	float aspect = game_w / game_h;
	if ((orientation == "portrait" || orientation == "sensor_portrait") && aspect > 1.0f) {
		aspect = 1.0f / aspect;
	}
	float screen_h = ES(230);
	float screen_w = screen_h * aspect;
	if (screen_w > ImGui::GetContentRegionAvail().x) {
		screen_w = ImGui::GetContentRegionAvail().x;
		screen_h = screen_w / aspect;
	}
	const ImVec2 origin = ImGui::GetCursorScreenPos();
	ImDrawList *dl = ImGui::GetWindowDrawList();
	dl->AddRectFilled(origin, ImVec2(origin.x + screen_w, origin.y + screen_h), u32(palette.bg_dark), ES(8));
	dl->AddRect(origin, ImVec2(origin.x + screen_w, origin.y + screen_h), u32(palette.border), ES(8), 0, 2.0f);
	for (int i = 0; i < 6; i++) {
		const String key = String("mobile/touch_controls/") + items[i].key + "/";
		const bool enabled = ps->get_setting(key + "enabled").as_bool();
		float x = (float)ps->get_setting(key + "x").as_float(), y = (float)ps->get_setting(key + "y").as_float();
		const float radius = std::max(ES(6), (float)ps->get_setting(key + "size").as_float() * screen_h * 0.5f);
		const ImVec2 center(origin.x + x * screen_w, origin.y + y * screen_h);
		ImGui::SetCursorScreenPos(ImVec2(center.x - radius, center.y - radius));
		ImGui::PushID(i);
		ImGui::InvisibleButton("##handle", ImVec2(radius * 2.0f, radius * 2.0f));
		if (ImGui::IsItemActivated()) {
			selected = i;
		}
		if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 1.0f)) {
			x = std::clamp(x + ImGui::GetIO().MouseDelta.x / screen_w, 0.0f, 1.0f);
			y = std::clamp(y + ImGui::GetIO().MouseDelta.y / screen_h, 0.0f, 1.0f);
			ps->set_setting(key + "x", Variant((double)std::round(x * 1000.0f) / 1000.0));
			ps->set_setting(key + "y", Variant((double)std::round(y * 1000.0f) / 1000.0));
		}
		if (ImGui::IsItemDeactivated()) {
			r_changed = true; // enregistré quand la commande est lâchée
		}
		const bool hovered = ImGui::IsItemHovered();
		ImGui::SetItemTooltip("%s%s", EditorI18n::tr(items[i].name).c_str(), enabled ? "" : EditorI18n::tr("  (désactivée)").c_str());
		ImGui::PopID();
		const Color color = i == selected ? palette.accent : palette.text;
		const float alpha = enabled ? 0.85f : 0.22f;
		dl->AddCircleFilled(center, radius, u32(color, enabled ? 0.16f : 0.05f), 40);
		dl->AddCircle(center, radius, u32(color, hovered ? 1.0f : alpha), 40, i == selected ? 2.5f : 1.5f);
		if (items[i].stick) {
			dl->AddCircleFilled(center, radius * 0.42f, u32(color, alpha * 0.6f), 28);
		} else {
			const String label = ps->get_setting(key + "label").as_string();
			const ImVec2 text = ImGui::CalcTextSize(label.c_str());
			dl->AddText(ImVec2(center.x - text.x * 0.5f, center.y - text.y * 0.5f), u32(color, alpha), label.c_str());
		}
	}
	ImGui::SetCursorScreenPos(ImVec2(origin.x, origin.y + screen_h + ImGui::GetStyle().ItemSpacing.y));
	ImGui::Dummy(ImVec2(screen_w, 0.0f));

	// --- Réglages de la commande choisie ---
	ImGui::SetNextItemWidth(field_w);
	if (ImGui::BeginCombo("Commande", items[selected].name)) {
		for (int i = 0; i < 6; i++) {
			const bool enabled = ps->get_setting(String("mobile/touch_controls/") + items[i].key + "/enabled").as_bool();
			const String label = EditorI18n::tr(items[i].name) + (enabled ? String("   ") + ICON_CHECK : String());
			if (ImGui::Selectable(label.c_str(), i == selected)) {
				selected = i;
			}
		}
		ImGui::EndCombo();
	}
	const Item &item = items[selected];
	const String key = String("mobile/touch_controls/") + item.key + "/";
	ImGui::PushID(item.key);
	r_changed |= _bool_setting("Activée", key + "enabled");
	ImGui::BeginDisabled(!ps->get_setting(key + "enabled").as_bool());
	r_changed |= _float_setting("Taille", key + "size", 0.05f, 0.6f, "%.2f", field_w);
	ImGui::SetItemTooltip("Diamètre, en fraction de la hauteur de l'écran.");
	if (item.stick) {
		static const char *values[] = { "actions", "mouse" };
		static const char *labels[] = { "Déplacement (quatre actions)", "Regard (comme la souris)" };
		r_changed |= _combo_setting("Rôle", key + "mode", values, labels, 2, field_w);
		ImGui::SetItemTooltip("Déplacement : la manette appuie sur quatre actions, avec leur intensité (Input.get_vector).\nRegard : elle déplace la souris, comme pour tourner la caméra d'un jeu en vue subjective.");
		if (ps->get_setting(key + "mode").as_string() == "mouse") {
			r_changed |= _float_setting("Sensibilité", key + "sensitivity", 1.0f, 40.0f, "%.1f", field_w);
		} else {
			r_changed |= _action_setting("Action vers la gauche", key + "action_left", field_w);
			r_changed |= _action_setting("Action vers la droite", key + "action_right", field_w);
			r_changed |= _action_setting("Action vers le haut", key + "action_up", field_w);
			r_changed |= _action_setting("Action vers le bas", key + "action_down", field_w);
		}
	} else {
		std::string label = ps->get_setting(key + "label").as_string();
		ImGui::SetNextItemWidth(field_w);
		if (ImGui::InputText("Texte du bouton", &label)) {
			ps->set_setting(key + "label", Variant(String(label)));
			r_changed = true;
		}
		r_changed |= _action_setting("Action déclenchée", key + "action", field_w);
	}
	ImGui::EndDisabled();
	ImGui::PopID();
	ImGui::Spacing();
	if (ImGui::Button(ICON_ROCKET "  Jeu de plateforme : manette + saut")) {
		// Préréglage courant : déplacement à gauche, un bouton d'action à droite.
		ps->set_setting("mobile/touch_controls/left_stick/enabled", Variant(true));
		ps->set_setting("mobile/touch_controls/left_stick/mode", Variant(String("actions")));
		ps->set_setting("mobile/touch_controls/right_stick/enabled", Variant(false));
		ps->set_setting("mobile/touch_controls/button_a/enabled", Variant(true));
		r_changed = true;
	}
	ImGui::SetItemTooltip("Active la manette gauche (déplacement) et le bouton A.");
	ImGui::SameLine();
	if (ImGui::Button(ICON_ROCKET "  Vue subjective : deux manettes")) {
		ps->set_setting("mobile/touch_controls/left_stick/enabled", Variant(true));
		ps->set_setting("mobile/touch_controls/left_stick/mode", Variant(String("actions")));
		ps->set_setting("mobile/touch_controls/right_stick/enabled", Variant(true));
		ps->set_setting("mobile/touch_controls/right_stick/mode", Variant(String("mouse")));
		ps->set_setting("mobile/touch_controls/button_a/enabled", Variant(true));
		ps->set_setting("mobile/touch_controls/button_b/enabled", Variant(true));
		r_changed = true;
	}
	ImGui::SetItemTooltip("Manette gauche pour avancer, manette droite pour regarder, boutons A et B.");
	ImGui::TextDisabled("Pour essayer sur l'ordinateur : Affichage « Toujours », puis F5.");
}

// ---------------------------------------------------------------------------
// Personnalisés : réglages propres au jeu, lus par les scripts
// ---------------------------------------------------------------------------
void EditorNode::_draw_settings_custom_tab(bool &r_changed) {
	ProjectSettings *ps = ProjectSettings::get_singleton();
	static std::string new_name;
	static int new_type = 0;
	static String message;
	ImGui::PushTextWrapPos(0.0f);
	ImGui::TextDisabled("Vos propres réglages, enregistrés dans project.mex et lus par les scripts : nombre de vies, vitesse, mode de difficulté, adresse d'un serveur...");
	ImGui::TextDisabled("En script : ProjectSettings.get_setting(\"jeu/vies\", 3)");
	ImGui::PopTextWrapPos();
	ImGui::Spacing();

	// Sections réservées au moteur : un réglage personnalisé ne peut pas s'y glisser.
	static const char *reserved[] = { "application", "display", "rendering", "physics", "debug", "input", "input_devices", "autoload", "mobile", "audio", "internationalization", "export", "editor" };
	auto is_custom = [&](const String &p_key) {
		if (ps->has_default(p_key)) {
			return false;
		}
		const String section = p_key.substr(0, p_key.find('/'));
		for (const char *name : reserved) {
			if (section == name) {
				return false;
			}
		}
		return p_key.find('/') != String::npos;
	};

	ImGui::SetNextItemWidth(ES(220));
	ImGui::InputTextWithHint("##custom_name", "jeu/nom_du_reglage", &new_name);
	ImGui::SameLine();
	ImGui::SetNextItemWidth(ES(150));
	ImGui::Combo("##custom_type", &new_type, "Texte\0Nombre entier\0Nombre décimal\0Oui / Non\0Couleur\0");
	ImGui::SameLine();
	if (ImGui::Button(ICON_PLUS "  Ajouter##custom")) {
		String name = str_strip(new_name);
		if (!name.empty() && name.find('/') == String::npos) {
			name = "jeu/" + name; // section par défaut
		}
		bool valid = !name.empty();
		for (char c : name) {
			valid = valid && (std::isalnum((unsigned char)c) || c == '_' || c == '/');
		}
		if (!valid || name.back() == '/' || name[0] == '/') {
			message = "Nom invalide : des lettres sans accent, des chiffres et « _ », sous la forme section/nom.";
		} else if (!is_custom(name)) {
			message = "Ce nom est réservé au moteur : choisissez une autre section (par exemple jeu/...).";
		} else if (ps->has_setting(name)) {
			message = "Ce réglage existe déjà.";
		} else {
			const Variant values[] = { Variant(String()), Variant((int64_t)0), Variant(0.0), Variant(false), Variant(Color(1, 1, 1, 1)) };
			ps->set_setting(name, values[std::clamp(new_type, 0, 4)]);
			r_changed = true;
			new_name.clear();
			message.clear();
		}
	}
	if (!message.empty()) {
		ImGui::TextColored(col(palette.warning), "%s", message.c_str());
	}
	ImGui::Spacing();

	std::vector<String> keys;
	for (const auto &entry : ps->get_all_settings()) {
		if (is_custom(entry.first)) {
			keys.push_back(entry.first);
		}
	}
	if (keys.empty()) {
		ImGui::TextDisabled("Aucun réglage personnalisé pour l'instant.");
		return;
	}
	String erase;
	if (ImGui::BeginTable("##custom_settings", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp)) {
		ImGui::TableSetupColumn("Nom", ImGuiTableColumnFlags_WidthStretch, 0.45f);
		ImGui::TableSetupColumn("Valeur", ImGuiTableColumnFlags_WidthStretch, 0.55f);
		ImGui::TableSetupColumn("##actions", ImGuiTableColumnFlags_WidthFixed, ES(64));
		ImGui::TableHeadersRow();
		for (const String &key : keys) {
			ImGui::PushID(key.c_str());
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(key.c_str());
			ImGui::TableNextColumn();
			ImGui::SetNextItemWidth(-FLT_MIN);
			const Variant value = ps->get_setting(key);
			switch (value.get_type()) {
				case Variant::BOOL: {
					bool v = value.as_bool();
					if (ImGui::Checkbox("##v", &v)) {
						ps->set_setting(key, Variant(v));
						r_changed = true;
					}
				} break;
				case Variant::INT: {
					int v = (int)value.as_int();
					if (ImGui::InputInt("##v", &v, 0, 0)) {
						ps->set_setting(key, Variant((int64_t)v));
						r_changed = true;
					}
				} break;
				case Variant::FLOAT: {
					double v = value.as_float();
					if (ImGui::InputDouble("##v", &v, 0, 0, "%.4g")) {
						ps->set_setting(key, Variant(v));
						r_changed = true;
					}
				} break;
				case Variant::COLOR: {
					const Color c = value.as_color();
					float v[4] = { c.r, c.g, c.b, c.a };
					if (ImGui::ColorEdit4("##v", v)) {
						ps->set_setting(key, Variant(Color(v[0], v[1], v[2], v[3])));
						r_changed = true;
					}
				} break;
				case Variant::STRING: {
					std::string v = value.as_string();
					if (ImGui::InputText("##v", &v)) {
						ps->set_setting(key, Variant(String(v)));
						r_changed = true;
					}
				} break;
				default:
					ImGui::TextDisabled("%s", value.as_string().c_str());
					break;
			}
			ImGui::TableNextColumn();
			if (ImGui::SmallButton(ICON_COPY)) {
				const String code = "ProjectSettings.get_setting(\"" + key + "\")";
				ImGui::SetClipboardText(code.c_str());
			}
			ImGui::SetItemTooltip("Copier le code qui lit ce réglage");
			ImGui::SameLine();
			if (ImGui::SmallButton(ICON_TRASH)) {
				erase = key;
			}
			ImGui::SetItemTooltip("Supprimer ce réglage");
			ImGui::PopID();
		}
		ImGui::EndTable();
	}
	if (!erase.empty()) {
		ps->erase_setting(erase);
		r_changed = true;
	}
}
