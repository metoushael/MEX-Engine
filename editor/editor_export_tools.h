// Outils de l'export, sans dépendance à l'interface de l'éditeur :
//   - images : lecture, réduction, écriture PNG, fichiers .ico (Windows) et .icns (macOS) ;
//   - Windows : icône et informations de version inscrites dans l'exécutable exporté ;
//   - Android : paquet .apk (manifeste, icônes, archive du jeu) et sa signature (schéma v2) ;
//   - signature : SHA-256, RSA, clés et certificats au format PEM.
// Tout est écrit ici, sans bibliothèque ni outil externe : exporter pour Android ne demande
// ni JDK, ni SDK Android, ni OpenSSL sur l'ordinateur.
#pragma once

#include "core/typedefs.h"

#include <cstdint>
#include <vector>

namespace ExportTools {

typedef std::vector<uint8_t> Bytes;

// --- Images (RGBA, 8 bits par composante) ---
struct Image {
	int width = 0;
	int height = 0;
	Bytes rgba;
	bool empty() const { return width <= 0 || height <= 0; }
};
bool load_image(const String &p_path, Image &r_image); // PNG, JPEG, BMP...
bool load_image_from_memory(const uint8_t *p_data, size_t p_size, Image &r_image);
// Réduction ou agrandissement dans un carré, image centrée, proportions gardées.
Image fit_square(const Image &p_image, int p_size);
Bytes encode_png(const Image &p_image);
Bytes make_ico(const Image &p_image); // 16 à 256 pixels
Bytes make_icns(const Image &p_image); // 128 à 1024 pixels

uint32_t crc32(const uint8_t *p_data, size_t p_size, uint32_t p_crc = 0);
void sha256(const uint8_t *p_data, size_t p_size, uint8_t r_hash[32]);

// --- Windows : ressources de l'exécutable ---
struct WindowsInfo {
	Bytes icon; // fichier .ico ; vide : icône du modèle gardée
	String file_version; // « 1.2.3 » ; quatre nombres au plus
	String product_name;
	String file_description;
	String company;
	String copyright;
	String original_filename;
};
// Ajoute à l'exécutable une section de ressources neuve (icône, version) ; les autres
// ressources du modèle sont recopiées. À faire avant d'incorporer l'archive du jeu.
bool set_windows_resources(const String &p_executable, const WindowsInfo &p_info, String &r_error);
// Lit les ressources d'un exécutable (pour les essais) : nombre d'images d'icône, version.
bool read_windows_resources(const String &p_executable, int &r_icon_images, String &r_product_name, String &r_file_version, String &r_error);

// --- Signature ---
struct SigningKey {
	Bytes modulus; // n, gros-boutiste
	Bytes private_exponent; // d
	Bytes certificate; // X.509, DER
	Bytes public_key; // SubjectPublicKeyInfo du certificat, DER
};
// Clé privée RSA (« BEGIN RSA PRIVATE KEY » ou « BEGIN PRIVATE KEY ») et certificat
// (« BEGIN CERTIFICATE »), dans un seul texte PEM ou dans deux.
bool load_signing_key(const String &p_key_pem, const String &p_certificate_pem, SigningKey &r_key, String &r_error);
bool load_debug_key(SigningKey &r_key, String &r_error);
// Crée une clé RSA de 2048 bits et son certificat auto-signé (valable 30 ans) ; le texte
// produit contient les deux, au format PEM, lisible aussi par OpenSSL.
bool create_signing_key(const String &p_common_name, const String &p_organization, String &r_pem, String &r_error);
// Signature RSA PKCS#1 v1.5 avec SHA-256.
Bytes rsa_sign_sha256(const SigningKey &p_key, const uint8_t *p_data, size_t p_size);
// Empreinte SHA-256 du certificat, en hexadécimal (celle qu'affichent keytool et apksigner).
String certificate_fingerprint(const SigningKey &p_key);

// --- Android ---
struct AndroidOptions {
	String package; // « com.exemple.jeu »
	String label; // nom affiché sous l'icône
	String version_name; // « 1.0 »
	int version_code = 1; // entier, à augmenter à chaque mise à jour
	Image icon; // vide : icône du modèle (MEX)
	SigningKey key;
};
// Vrai si le texte est un identifiant d'application Android valable.
bool is_valid_android_package(const String &p_package, String *r_reason = nullptr);
// Fabrique le paquet : modèle + archive du jeu + manifeste et icônes modifiés, aligné, signé.
bool build_apk(const String &p_template, const String &p_output, const String &p_pack, const AndroidOptions &p_options, String &r_error);

} // namespace ExportTools
