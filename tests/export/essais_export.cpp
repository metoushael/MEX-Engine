// Essais des outils d'export (editor/editor_export_tools.h), sans éditeur ni outil externe :
// SHA-256, CRC-32, signature RSA, création de clé, images PNG / ICO / ICNS, identifiants
// Android. Programme « mex-essais-export » ; code de sortie 0 si tout passe.
//
//     build/rel/bin/mex-essais-export
//
// Avec des arguments, il sert aussi à contrôler un export à la main :
//     --cle <sortie.pem>                               crée une clé de signature
//     --exe <modèle.exe> <sortie.exe> [icône.png]      inscrit icône et version, puis les relit
//     --apk <modèle.apk> <sortie.apk> <jeu.pck> [clé.pem] [icône.png]   fabrique un paquet Android
#include "editor/editor_export_tools.h"

#include "core/io/file_access.h"
#include "core/string/ustring.h"

#include <cstdio>
#include <cstring>

using namespace ExportTools;

namespace {

int passed = 0;
int failed = 0;

void check(bool p_ok, const String &p_name, const String &p_detail = String()) {
	if (p_ok) {
		passed++;
		return;
	}
	failed++;
	printf("ÉCHEC  %s%s%s\n", p_name.c_str(), p_detail.empty() ? "" : " : ", p_detail.c_str());
}

String hex(const uint8_t *p_data, size_t p_size) {
	static const char *digits = "0123456789abcdef";
	String out;
	for (size_t i = 0; i < p_size; i++) {
		out += digits[p_data[i] >> 4];
		out += digits[p_data[i] & 15];
	}
	return out;
}

String sha_hex(const String &p_text) {
	uint8_t hash[32];
	sha256((const uint8_t *)p_text.data(), p_text.size(), hash);
	return hex(hash, 32);
}

Image gradient(int p_width, int p_height) {
	Image image;
	image.width = p_width;
	image.height = p_height;
	image.rgba.resize((size_t)p_width * p_height * 4);
	for (int y = 0; y < p_height; y++) {
		for (int x = 0; x < p_width; x++) {
			uint8_t *pixel = &image.rgba[((size_t)y * p_width + x) * 4];
			pixel[0] = (uint8_t)(x * 255 / std::max(1, p_width - 1));
			pixel[1] = (uint8_t)(y * 255 / std::max(1, p_height - 1));
			pixel[2] = (uint8_t)((x * 7 + y * 13) & 0xff);
			pixel[3] = (uint8_t)((x + y) % 5 == 0 ? 128 : 255);
		}
	}
	return image;
}

} // namespace

int main(int argc, char **argv) {
	if (argc >= 3 && String(argv[1]) == "--cle") {
		String pem, reason;
		if (!create_signing_key("Essai MEX", "MEX", pem, reason) || FileAccess::write_string(argv[2], pem) != OK) {
			printf("Clé non créée : %s\n", reason.c_str());
			return 1;
		}
		SigningKey key;
		load_signing_key(pem, pem, key, reason);
		printf("Clé créée : %s\nEmpreinte SHA-256 du certificat : %s\n", argv[2], certificate_fingerprint(key).c_str());
		return 0;
	}
	if (argc >= 4 && String(argv[1]) == "--exe") {
		if (FileAccess::copy(argv[2], argv[3]) != OK) {
			printf("Copie impossible : %s\n", argv[2]);
			return 1;
		}
		WindowsInfo info;
		Image icon;
		if (argc >= 5 && load_image(argv[4], icon)) {
			info.icon = make_ico(icon);
		}
		info.file_version = "1.2.3";
		info.product_name = "Jeu d'essai é";
		info.company = "Société d'essai";
		info.copyright = "© 2026 Essai";
		info.original_filename = path_get_file(argv[3]);
		String reason, product, version;
		int images = 0;
		if (!set_windows_resources(argv[3], info, reason) || !read_windows_resources(argv[3], images, product, version, reason)) {
			printf("Ressources non inscrites : %s\n", reason.c_str());
			return 1;
		}
		printf("Ressources inscrites : %d images d'icône, produit « %s », version « %s »\n", images, product.c_str(), version.c_str());
		return product == info.product_name && version == "1.2.3" && (info.icon.empty() || images == 7) ? 0 : 1;
	}
	if (argc >= 5 && String(argv[1]) == "--apk") {
		AndroidOptions options;
		options.package = "org.exemple.essai";
		options.label = "Essai d'été";
		options.version_name = "2.5";
		options.version_code = 42;
		String reason;
		bool key_ok = false;
		if (argc >= 6 && String(argv[5]) != "-") {
			const String pem = FileAccess::get_file_as_string(argv[5]);
			key_ok = load_signing_key(pem, pem, options.key, reason);
		} else {
			key_ok = load_debug_key(options.key, reason);
		}
		if (argc >= 7) {
			load_image(argv[6], options.icon);
		}
		if (!key_ok || !build_apk(argv[2], argv[3], argv[4], options, reason)) {
			printf("Paquet non fabriqué : %s\n", reason.c_str());
			return 1;
		}
		printf("Paquet fabriqué : %s\n", argv[3]);
		return 0;
	}

	// --- SHA-256 (FIPS 180-4, exemples de l'annexe) et CRC-32 ---
	check(sha_hex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855", "sha256 : texte vide");
	check(sha_hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "sha256 : abc");
	check(sha_hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1", "sha256 : deux blocs");
	check(sha_hex(String(1000000, 'a')) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0", "sha256 : un million de a");
	check(crc32((const uint8_t *)"123456789", 9) == 0xcbf43926u, "crc32 : 123456789");

	// --- Signature RSA : clé de mise au point, résultat comparé à celui d'OpenSSL ---
	{
		SigningKey key;
		String reason;
		check(load_debug_key(key, reason), "clé de mise au point lisible", reason);
		check(key.modulus.size() == 256 && !key.public_key.empty() && !key.certificate.empty(), "clé de mise au point : 2048 bits, certificat, clé publique");
		const Bytes signature = rsa_sign_sha256(key, (const uint8_t *)"MEX", 3);
		// printf 'MEX' | openssl dgst -sha256 -sign debug.key (32 premiers octets)
		check(signature.size() == 256 && hex(signature.data(), 32) == "52241368d838dcf9397202c2c2a9fcccdfbeff2f72c20121cd7b09fc8feb23ce", "signature RSA identique à celle d'OpenSSL", hex(signature.data(), 32));
		check(certificate_fingerprint(key).size() == 64, "empreinte du certificat");
		SigningKey other;
		check(!load_signing_key("-----BEGIN RSA PRIVATE KEY-----\nAAAA\n-----END RSA PRIVATE KEY-----\n", "", other, reason), "clé abîmée refusée");
		check(!load_signing_key("rien", "rien", other, reason) && !reason.empty(), "texte sans clé refusé");
	}

	// --- Création d'une clé : relue, et capable de signer ---
	{
		String pem, reason;
		check(create_signing_key("Essai", "MEX", pem, reason), "clé créée", reason);
		SigningKey key;
		check(load_signing_key(pem, pem, key, reason), "clé créée relue", reason);
		check(key.modulus.size() == 256 && (key.modulus[0] & 0x80), "clé créée : 2048 bits exactement");
		check(rsa_sign_sha256(key, (const uint8_t *)"MEX", 3).size() == 256, "clé créée : signature");
		String pem2;
		check(create_signing_key("Essai", "MEX", pem2, reason) && pem2 != pem, "deux clés créées sont différentes");
	}

	// --- Images ---
	{
		const Image source = gradient(64, 48);
		const Bytes png = encode_png(source);
		Image back;
		check(load_image_from_memory(png.data(), png.size(), back), "PNG relu");
		check(back.width == 64 && back.height == 48 && back.rgba == source.rgba, "PNG : pixels identiques après relecture");
		Image flat;
		flat.width = flat.height = 256;
		flat.rgba.assign(256 * 256 * 4, 200);
		const Bytes flat_png = encode_png(flat);
		check(flat_png.size() < 8000, "PNG : un aplat est bien compressé", itos((int64_t)flat_png.size()) + " octets");
		check(load_image_from_memory(flat_png.data(), flat_png.size(), back) && back.rgba == flat.rgba, "PNG : aplat relu");

		Image wide;
		wide.width = 100;
		wide.height = 50;
		wide.rgba.assign(100 * 50 * 4, 255);
		const Image square = fit_square(wide, 32);
		check(square.width == 32 && square.height == 32, "carré : dimensions");
		check(square.rgba[(16 * 32 + 16) * 4 + 3] == 255 && square.rgba[3] == 0 && square.rgba[(31 * 32 + 16) * 4 + 3] == 0, "carré : image centrée, bords transparents");

		const Bytes ico = make_ico(source);
		check(ico.size() > 6 + 7 * 16 && ico[2] == 1 && ico[4] == 7, "ICO : sept tailles");
		bool all = true;
		for (int i = 0; i < 7 && ico.size() > 6 + 7 * 16; i++) {
			const uint8_t *entry = &ico[6 + 16 * i];
			const uint32_t size = entry[8] | (entry[9] << 8) | (entry[10] << 16) | ((uint32_t)entry[11] << 24);
			const uint32_t offset = entry[12] | (entry[13] << 8) | (entry[14] << 16) | ((uint32_t)entry[15] << 24);
			Image image;
			all = all && offset + size <= ico.size() && load_image_from_memory(&ico[offset], size, image) && image.width == (entry[0] ? entry[0] : 256);
		}
		check(all, "ICO : chaque image se relit, à la bonne taille");
		const Bytes icns = make_icns(source);
		check(icns.size() > 8 && memcmp(icns.data(), "icns", 4) == 0 && (((size_t)icns[4] << 24) | (icns[5] << 16) | (icns[6] << 8) | icns[7]) == icns.size(), "ICNS : en-tête et longueur");
	}

	// --- Identifiants Android ---
	{
		check(is_valid_android_package("com.exemple.jeu"), "identifiant : com.exemple.jeu accepté");
		check(is_valid_android_package("cd.metoushela.la_crypte2"), "identifiant : chiffres et tiret bas acceptés");
		check(!is_valid_android_package("jeu"), "identifiant : une seule partie refusée");
		check(!is_valid_android_package("com.exemple.2jeu"), "identifiant : partie qui commence par un chiffre refusée");
		check(!is_valid_android_package("com.exemple.mon-jeu"), "identifiant : tiret refusé");
		check(!is_valid_android_package("com..jeu") && !is_valid_android_package(".com.jeu") && !is_valid_android_package("com.jeu."), "identifiant : parties vides refusées");
		check(!is_valid_android_package("com.exemple.été"), "identifiant : accents refusés");
		String reason;
		is_valid_android_package("com.exemple.mon jeu", &reason);
		check(!reason.empty(), "identifiant : la raison du refus est donnée");
	}

	printf("%d essais réussis, %d échecs\n", passed, failed);
	return failed == 0 ? 0 : 1;
}
