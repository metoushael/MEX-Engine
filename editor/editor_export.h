// Export d'un jeu : préréglages (export_presets.cfg), modèles d'exécutable par système,
// archive .pck à part ou incorporée à l'exécutable, paquet .app pour macOS.
//
// L'organisation reprend celle de Godot Engine (editor/export/ : EditorExportPreset,
// EditorExportPlatformPC::export_project, save_pack avec « embed »), dont le format de
// export_presets.cfg est aussi repris. Godot Engine est publié sous licence MIT : voir
// thirdparty/godot/LICENSE.txt.
//
// Ce fichier ne dépend pas de l'interface de l'éditeur : il sert aussi à l'export en ligne
// de commande (mex --path <projet> --export "<préréglage>").
#pragma once

#include "core/typedefs.h"

#include <vector>

struct ExportPreset {
	String name;
	String platform; // « Windows Desktop », « Linux », « macOS », « Web », « Android » (noms de Godot)
	// Exécutable produit (ou paquet .app), relatif au dossier du projet ou absolu.
	String export_path;
	// Listes séparées par des virgules, avec « * » et « ? » : « *.psd, brouillons/* ».
	String include_filter;
	String exclude_filter;
	String custom_template; // vide : modèle trouvé automatiquement
	bool embed_pck = false; // archive incorporée à l'exécutable (un seul fichier à distribuer)
	String bundle_identifier; // macOS, Android : identifiant de l'application, « com.exemple.jeu »
	// Identité du jeu exporté. Vide : valeur des paramètres du projet (nom, version, icône,
	// société, droits d'auteur) ; un préréglage peut ainsi porter un autre nom ou une autre icône.
	String app_name;
	String app_version; // « 1.2.0 »
	String app_icon; // image PNG ou JPEG : « res://... » ou chemin complet
	String company;
	String copyright;
	String description; // Windows : « Description du fichier »
	// Android
	int version_code = 1; // numéro entier, à augmenter à chaque mise à jour publiée
	String keystore; // fichier PEM (clé privée RSA et certificat) ; vide : clé de mise au point
};

class EditorExport {
public:
	static const char *PRESETS_FILE; // « export_presets.cfg », à la racine du projet

	static std::vector<String> get_platforms();
	static String get_host_platform();
	// Préréglage neuf pour ce système, avec un chemin d'export par défaut.
	static ExportPreset make_preset(const String &p_platform, const String &p_game_name);

	static std::vector<ExportPreset> load_presets(const String &p_project_dir);
	static Error save_presets(const String &p_project_dir, const std::vector<ExportPreset> &p_presets);

	// Exécutable « mex-jeu » du système visé ; vide s'il est introuvable. Cherché dans
	// templates/<système>/ à côté de l'éditeur, puis dans le dossier de préférences
	// (export_templates/<système>/), puis à côté de l'éditeur si le système est le même.
	static String find_template(const String &p_platform);
	// Version inscrite dans un modèle d'export (repère « MEX-MODELE-VERSION ») ; vide si le
	// fichier n'en porte pas (modèle antérieur à MEX 0.16).
	static String get_template_version(const String &p_path);
	// Vrai si ce modèle peut servir à cet éditeur ; sinon r_reason dit pourquoi.
	static bool check_template_version(const String &p_platform, const String &p_path, String &r_reason);
	// Modèles écartés par la dernière recherche (autre version), pour le message d'erreur.
	static String get_rejected_templates(const String &p_platform);
	// Paquet de modèles d'exportation (« .tpz », archive ZIP) : installation dans le dossier de
	// préférences (export_templates/<système>/), suppression, état de chaque système.
	struct TemplateInfo {
		String platform;
		String path; // vide : modèle absent
		String origin; // d'où vient le modèle trouvé
	};
	static String get_installed_templates_dir();
	static String get_installed_templates_version();
	static bool install_template_package(const String &p_package, String &r_message);
	static bool remove_installed_templates(String &r_message);
	static std::vector<TemplateInfo> get_template_report();
	// Page HTML d'un jeu exporté pour le web (repères « @...@ » remplacés à l'export).
	static const char *get_web_shell();
	static const char *get_web_platform();
	static const char *get_android_platform();
	// Identité effective d'un préréglage : ses champs, complétés par les paramètres du projet.
	static String get_effective_name(const ExportPreset &p_preset);
	static String get_effective_version(const ExportPreset &p_preset);
	// Chemin complet de l'image d'icône ; vide s'il n'y en a pas (l'icône de MEX est gardée).
	static String get_effective_icon(const String &p_project_dir, const ExportPreset &p_preset);
	// Adresse « file:// » de la page produite par un préréglage web en un seul fichier ; vide
	// si elle n'a pas encore été exportée.
	static String get_web_page_url(const String &p_project_dir, const ExportPreset &p_preset);
	// Modèles incorporés à l'exécutable de l'éditeur : l'éditeur se distribue alors en un seul
	// fichier. Chaque modèle est ajouté à la fin du fichier, suivi de sa taille (uint64), de
	// l'identifiant du système sur 32 octets (« windows-x86_64 »...) et de 4 octets « MEXT ».
	static bool embed_templates(const String &p_editor, const String &p_output, const std::vector<std::pair<String, String>> &p_templates, String &r_message);
	// Identifiants des modèles incorporés à cet exécutable.
	static std::vector<String> get_embedded_templates(const String &p_executable);
	// Extrait un modèle incorporé dans le dossier de préférences ; renvoie son chemin, ou vide.
	static String extract_embedded_template(const String &p_platform);
	// Dossier attendu pour le modèle d'un système, à côté de l'éditeur (pour l'aide).
	static String get_template_hint(const String &p_platform);

	// « * » et « ? », sans tenir compte de la casse ; essayé sur le chemin et sur le nom.
	static bool match_filter(const String &p_path, const String &p_filter_list);

	static bool export_preset(const String &p_project_dir, const ExportPreset &p_preset, String &r_message);
};
