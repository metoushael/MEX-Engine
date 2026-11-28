// Export Android : fabrique un paquet .apk à partir du modèle « mex-jeu.apk ».
//
//   1. lecture du modèle (archive ZIP) ;
//   2. manifeste binaire (AndroidManifest.xml compilé par aapt2) : identifiant de l'application,
//      nom, version ;
//   3. icônes (res/mipmap-*/ic_launcher.png) et archive du jeu (assets/jeu.pck) ;
//   4. réécriture de l'archive, fichiers non compressés alignés sur 4 octets (comme zipalign) ;
//   5. signature « APK Signature Scheme v2 » (Android 7.0 et plus récents).
//
// Formats : « ZIP File Format Specification » (PKWARE APPNOTE) ; ResourceTypes.h du projet
// Android (chunks RES_XML_*, ResStringPool) ; « APK Signature Scheme v2 » (source.android.com).
#include "editor_export_tools.h"

#include "core/io/file_access.h"
#include "core/string/ustring.h"
#include "thirdparty/stb/stb_image.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace ExportTools {

namespace {

uint16_t rd16(const uint8_t *p) {
	return (uint16_t)(p[0] | (p[1] << 8));
}

uint32_t rd32(const uint8_t *p) {
	return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

void wr32(uint8_t *p, uint32_t v) {
	p[0] = (uint8_t)v;
	p[1] = (uint8_t)(v >> 8);
	p[2] = (uint8_t)(v >> 16);
	p[3] = (uint8_t)(v >> 24);
}

void put16(Bytes &out, uint32_t v) {
	out.push_back((uint8_t)v);
	out.push_back((uint8_t)(v >> 8));
}

void put32(Bytes &out, uint32_t v) {
	put16(out, v & 0xffff);
	put16(out, v >> 16);
}

void put64(Bytes &out, uint64_t v) {
	put32(out, (uint32_t)v);
	put32(out, (uint32_t)(v >> 32));
}

void put(Bytes &out, const Bytes &p_more) {
	out.insert(out.end(), p_more.begin(), p_more.end());
}

// Suite précédée de sa longueur sur 32 bits (brique de base de la signature v2).
Bytes prefixed(const Bytes &p_content) {
	Bytes out;
	put32(out, (uint32_t)p_content.size());
	put(out, p_content);
	return out;
}

// --- ZIP ---

struct Entry {
	String name;
	uint16_t method = 0; // 0 : rangé tel quel, 8 : compressé (deflate)
	uint32_t crc = 0;
	uint32_t uncompressed_size = 0;
	Bytes data; // tel qu'il est dans l'archive (compressé ou non)
};

bool read_zip(const Bytes &p_zip, std::vector<Entry> &r_entries, String &r_error) {
	if (p_zip.size() < 22) {
		r_error = "le fichier n'est pas une archive ZIP";
		return false;
	}
	size_t eocd = p_zip.size() - 22;
	for (;; eocd--) {
		if (rd32(&p_zip[eocd]) == 0x06054b50) {
			break;
		}
		if (eocd == 0 || p_zip.size() - eocd > 66000) {
			r_error = "le fichier n'est pas une archive ZIP";
			return false;
		}
	}
	const uint32_t count = rd16(&p_zip[eocd + 10]);
	size_t at = rd32(&p_zip[eocd + 16]);
	for (uint32_t i = 0; i < count; i++) {
		if (at + 46 > p_zip.size() || rd32(&p_zip[at]) != 0x02014b50) {
			r_error = "répertoire de l'archive abîmé";
			return false;
		}
		Entry entry;
		entry.method = rd16(&p_zip[at + 10]);
		entry.crc = rd32(&p_zip[at + 16]);
		const uint32_t compressed_size = rd32(&p_zip[at + 20]);
		entry.uncompressed_size = rd32(&p_zip[at + 24]);
		const uint32_t name_length = rd16(&p_zip[at + 28]);
		const uint32_t extra_length = rd16(&p_zip[at + 30]);
		const uint32_t comment_length = rd16(&p_zip[at + 32]);
		const size_t local = rd32(&p_zip[at + 42]);
		if (at + 46 + name_length > p_zip.size() || local + 30 > p_zip.size() || rd32(&p_zip[local]) != 0x04034b50) {
			r_error = "répertoire de l'archive abîmé";
			return false;
		}
		entry.name.assign((const char *)&p_zip[at + 46], name_length);
		const size_t data = local + 30 + rd16(&p_zip[local + 26]) + rd16(&p_zip[local + 28]);
		if (data + compressed_size > p_zip.size() || (entry.method != 0 && entry.method != 8)) {
			r_error = "fichier illisible dans l'archive : " + entry.name;
			return false;
		}
		entry.data.assign(p_zip.begin() + data, p_zip.begin() + data + compressed_size);
		r_entries.push_back(std::move(entry));
		at += 46 + name_length + extra_length + comment_length;
	}
	return true;
}

Entry *find_entry(std::vector<Entry> &p_entries, const String &p_name) {
	for (Entry &entry : p_entries) {
		if (entry.name == p_name) {
			return &entry;
		}
	}
	return nullptr;
}

// Range un fichier sans compression (remplace l'entrée du même nom, sinon l'ajoute).
void store_entry(std::vector<Entry> &p_entries, const String &p_name, const Bytes &p_data) {
	Entry *entry = find_entry(p_entries, p_name);
	if (!entry) {
		p_entries.emplace_back();
		entry = &p_entries.back();
		entry->name = p_name;
	}
	entry->method = 0;
	entry->crc = crc32(p_data.data(), p_data.size());
	entry->uncompressed_size = (uint32_t)p_data.size();
	entry->data = p_data;
}

// Écrit l'archive ; r_directory reçoit la position du répertoire central, r_end celle de la
// fin du répertoire (EOCD). Les fichiers non compressés commencent à un multiple de 4 octets.
Bytes write_zip(const std::vector<Entry> &p_entries, size_t &r_directory, size_t &r_end) {
	Bytes out;
	std::vector<uint32_t> offsets;
	for (const Entry &entry : p_entries) {
		offsets.push_back((uint32_t)out.size());
		const size_t data_at = out.size() + 30 + entry.name.size();
		const uint32_t padding = entry.method == 0 ? (uint32_t)((4 - data_at % 4) % 4) : 0;
		put32(out, 0x04034b50);
		put16(out, 20); // version nécessaire
		put16(out, 0x0800); // noms en UTF-8
		put16(out, entry.method);
		put16(out, 0); // heure
		put16(out, 0x21); // date : 1er janvier 1980
		put32(out, entry.crc);
		put32(out, (uint32_t)entry.data.size());
		put32(out, entry.uncompressed_size);
		put16(out, (uint32_t)entry.name.size());
		put16(out, padding);
		out.insert(out.end(), entry.name.begin(), entry.name.end());
		out.insert(out.end(), padding, 0);
		put(out, entry.data);
	}
	r_directory = out.size();
	for (size_t i = 0; i < p_entries.size(); i++) {
		const Entry &entry = p_entries[i];
		put32(out, 0x02014b50);
		put16(out, 20); // version de l'outil
		put16(out, 20); // version nécessaire
		put16(out, 0x0800);
		put16(out, entry.method);
		put16(out, 0);
		put16(out, 0x21);
		put32(out, entry.crc);
		put32(out, (uint32_t)entry.data.size());
		put32(out, entry.uncompressed_size);
		put16(out, (uint32_t)entry.name.size());
		put16(out, 0); // champ supplémentaire
		put16(out, 0); // commentaire
		put16(out, 0); // disque
		put16(out, 0); // attributs internes
		put32(out, 0); // attributs externes
		put32(out, offsets[i]);
		out.insert(out.end(), entry.name.begin(), entry.name.end());
	}
	r_end = out.size();
	put32(out, 0x06054b50);
	put16(out, 0);
	put16(out, 0);
	put16(out, (uint32_t)p_entries.size());
	put16(out, (uint32_t)p_entries.size());
	put32(out, (uint32_t)(r_end - r_directory));
	put32(out, (uint32_t)r_directory);
	put16(out, 0);
	return out;
}

// --- Manifeste binaire ---

const uint16_t CHUNK_XML = 0x0003;
const uint16_t CHUNK_STRING_POOL = 0x0001;
const uint16_t CHUNK_RESOURCE_MAP = 0x0180;
const uint16_t CHUNK_START_ELEMENT = 0x0102;
const uint32_t ATTR_VERSION_CODE = 0x0101021b;

std::u16string utf8_to_utf16(const String &p_text) {
	std::u16string out;
	for (size_t i = 0; i < p_text.size();) {
		const unsigned char c = (unsigned char)p_text[i];
		uint32_t code = c;
		int extra = 0;
		if (c >= 0xf0) {
			code = c & 0x07;
			extra = 3;
		} else if (c >= 0xe0) {
			code = c & 0x0f;
			extra = 2;
		} else if (c >= 0xc0) {
			code = c & 0x1f;
			extra = 1;
		}
		i++;
		for (int k = 0; k < extra && i < p_text.size(); k++, i++) {
			code = (code << 6) | ((unsigned char)p_text[i] & 0x3f);
		}
		if (code >= 0x10000) {
			code -= 0x10000;
			out += (char16_t)(0xd800 + (code >> 10));
			out += (char16_t)(0xdc00 + (code & 0x3ff));
		} else {
			out += (char16_t)code;
		}
	}
	return out;
}

String utf16_to_utf8(const std::u16string &p_text) {
	String out;
	for (size_t i = 0; i < p_text.size(); i++) {
		uint32_t code = p_text[i];
		if (code >= 0xd800 && code < 0xdc00 && i + 1 < p_text.size()) {
			code = 0x10000 + ((code - 0xd800) << 10) + (p_text[++i] - 0xdc00);
		}
		if (code < 0x80) {
			out += (char)code;
		} else if (code < 0x800) {
			out += (char)(0xc0 | (code >> 6));
			out += (char)(0x80 | (code & 0x3f));
		} else if (code < 0x10000) {
			out += (char)(0xe0 | (code >> 12));
			out += (char)(0x80 | ((code >> 6) & 0x3f));
			out += (char)(0x80 | (code & 0x3f));
		} else {
			out += (char)(0xf0 | (code >> 18));
			out += (char)(0x80 | ((code >> 12) & 0x3f));
			out += (char)(0x80 | ((code >> 6) & 0x3f));
			out += (char)(0x80 | (code & 0x3f));
		}
	}
	return out;
}

// Remplace des chaînes entières de la table des chaînes du manifeste, et la valeur de
// l'attribut android:versionCode. La table est réécrite en UTF-16 ; le reste du fichier est
// recopié tel quel (les éléments désignent les chaînes par leur numéro, qui ne change pas).
bool patch_manifest(const Bytes &p_manifest, const std::vector<std::pair<String, String>> &p_replacements, int p_version_code, Bytes &r_out, String &r_error) {
	const Bytes &in = p_manifest;
	if (in.size() < 36 || rd16(&in[0]) != CHUNK_XML || rd16(&in[8]) != CHUNK_STRING_POOL) {
		r_error = "manifeste du modèle illisible (AndroidManifest.xml)";
		return false;
	}
	const size_t pool = 8;
	const uint32_t pool_header = rd16(&in[pool + 2]);
	const uint32_t pool_size = rd32(&in[pool + 4]);
	const uint32_t string_count = rd32(&in[pool + 8]);
	const uint32_t style_count = rd32(&in[pool + 12]);
	const uint32_t flags = rd32(&in[pool + 16]);
	const uint32_t strings_start = rd32(&in[pool + 20]);
	if (pool + pool_size > in.size() || style_count != 0 || pool_header < 28 || pool + pool_header + 4 * (size_t)string_count > in.size()) {
		r_error = "table des chaînes du manifeste inattendue";
		return false;
	}
	const bool utf8 = (flags & 0x100) != 0;
	std::vector<std::u16string> strings;
	for (uint32_t i = 0; i < string_count; i++) {
		size_t at = pool + strings_start + rd32(&in[pool + pool_header + 4 * i]);
		if (at + 4 > pool + pool_size) {
			r_error = "table des chaînes du manifeste abîmée";
			return false;
		}
		if (utf8) {
			// Longueur en caractères puis en octets, chacune sur un ou deux octets.
			at += (in[at] & 0x80) ? 2 : 1;
			size_t length = in[at++];
			if (length & 0x80) {
				length = ((length & 0x7f) << 8) | in[at++];
			}
			if (at + length > pool + pool_size) {
				r_error = "table des chaînes du manifeste abîmée";
				return false;
			}
			strings.push_back(utf8_to_utf16(String((const char *)&in[at], length)));
		} else {
			size_t length = rd16(&in[at]);
			at += 2;
			if (length & 0x8000) {
				length = ((length & 0x7fff) << 16) | rd16(&in[at]);
				at += 2;
			}
			if (at + 2 * length > pool + pool_size) {
				r_error = "table des chaînes du manifeste abîmée";
				return false;
			}
			std::u16string text;
			for (size_t k = 0; k < length; k++) {
				text += (char16_t)rd16(&in[at + 2 * k]);
			}
			strings.push_back(text);
		}
	}
	for (const std::pair<String, String> &replacement : p_replacements) {
		const std::u16string from = utf8_to_utf16(replacement.first);
		bool found = false;
		for (std::u16string &text : strings) {
			if (text == from) {
				text = utf8_to_utf16(replacement.second);
				found = true;
			}
		}
		if (!found) {
			r_error = "repère « " + replacement.first + " » absent du manifeste : ce modèle Android n'est pas celui de MEX";
			return false;
		}
	}
	// Nouvelle table.
	Bytes data;
	std::vector<uint32_t> offsets;
	for (const std::u16string &text : strings) {
		offsets.push_back((uint32_t)data.size());
		if (text.size() >= 0x8000) {
			put16(data, 0x8000 | (uint32_t)(text.size() >> 16));
		}
		put16(data, (uint32_t)(text.size() & 0xffff));
		for (char16_t c : text) {
			put16(data, c);
		}
		put16(data, 0);
	}
	while (data.size() % 4) {
		data.push_back(0);
	}
	Bytes new_pool;
	put16(new_pool, CHUNK_STRING_POOL);
	put16(new_pool, 28);
	put32(new_pool, (uint32_t)(28 + 4 * offsets.size() + data.size()));
	put32(new_pool, (uint32_t)offsets.size());
	put32(new_pool, 0); // styles
	put32(new_pool, 0); // UTF-16, non triée
	put32(new_pool, (uint32_t)(28 + 4 * offsets.size()));
	put32(new_pool, 0);
	for (uint32_t offset : offsets) {
		put32(new_pool, offset);
	}
	put(new_pool, data);

	r_out.assign(in.begin(), in.begin() + 8);
	put(r_out, new_pool);
	const size_t rest = r_out.size();
	r_out.insert(r_out.end(), in.begin() + pool + pool_size, in.end());
	wr32(&r_out[4], (uint32_t)r_out.size());

	// android:versionCode : attribut désigné par son identifiant de ressource (table des
	// identifiants, parallèle au début de la table des chaînes) ou, à défaut, par son nom.
	std::vector<uint32_t> resource_ids;
	bool code_set = false;
	for (size_t at = rest; at + 8 <= r_out.size();) {
		const uint16_t type = rd16(&r_out[at]);
		const uint32_t header = rd16(&r_out[at + 2]);
		const uint32_t size = rd32(&r_out[at + 4]);
		if (size < 8 || at + size > r_out.size()) {
			break;
		}
		if (type == CHUNK_RESOURCE_MAP) {
			for (size_t k = at + header; k + 4 <= at + size; k += 4) {
				resource_ids.push_back(rd32(&r_out[k]));
			}
		} else if (type == CHUNK_START_ELEMENT && size >= header + 20) {
			const size_t ext = at + header;
			const uint32_t attribute_start = rd16(&r_out[ext + 8]);
			const uint32_t attribute_size = rd16(&r_out[ext + 10]);
			const uint32_t attribute_count = rd16(&r_out[ext + 12]);
			for (uint32_t k = 0; k < attribute_count && attribute_size >= 20; k++) {
				const size_t attribute = ext + attribute_start + (size_t)k * attribute_size;
				if (attribute + 20 > at + size) {
					break;
				}
				const uint32_t name = rd32(&r_out[attribute + 4]);
				const bool by_id = name < resource_ids.size() && resource_ids[name] == ATTR_VERSION_CODE;
				const bool by_name = name < strings.size() && resource_ids.empty() && utf16_to_utf8(strings[name]) == "versionCode";
				if (by_id || by_name) {
					r_out[attribute + 15] = 0x10; // entier décimal
					wr32(&r_out[attribute + 16], (uint32_t)p_version_code);
					wr32(&r_out[attribute + 8], 0xffffffffu); // pas de texte brut
					code_set = true;
				}
			}
		}
		at += size;
	}
	if (!code_set) {
		r_error = "attribut versionCode absent du manifeste du modèle";
		return false;
	}
	return true;
}

// --- Signature v2 ---

// Empreinte du paquet : chaque section (fichiers, répertoire central, fin du répertoire) est
// découpée en blocs d'un mébioctet ; empreinte de chaque bloc, puis empreinte des empreintes.
void apk_digest(const Bytes &p_apk, size_t p_directory, size_t p_end, uint8_t r_digest[32]) {
	const size_t chunk = 1 << 20;
	const std::pair<size_t, size_t> sections[3] = { { 0, p_directory }, { p_directory, p_end }, { p_end, p_apk.size() } };
	Bytes digests;
	uint32_t count = 0;
	for (const std::pair<size_t, size_t> &section : sections) {
		for (size_t at = section.first; at < section.second; at += chunk) {
			const size_t length = std::min(chunk, section.second - at);
			Bytes block;
			block.reserve(length + 5);
			block.push_back(0xa5);
			put32(block, (uint32_t)length);
			block.insert(block.end(), p_apk.begin() + at, p_apk.begin() + at + length);
			uint8_t hash[32];
			sha256(block.data(), block.size(), hash);
			digests.insert(digests.end(), hash, hash + 32);
			count++;
		}
	}
	Bytes top;
	top.push_back(0x5a);
	put32(top, count);
	put(top, digests);
	sha256(top.data(), top.size(), r_digest);
}

// Insère le bloc de signature entre les fichiers et le répertoire central.
Bytes sign_apk(const Bytes &p_apk, size_t p_directory, size_t p_end, const SigningKey &p_key) {
	const uint32_t ALGORITHM = 0x0103; // RSASSA-PKCS1-v1_5 avec SHA2-256
	uint8_t digest[32];
	apk_digest(p_apk, p_directory, p_end, digest);

	Bytes digest_record;
	put32(digest_record, ALGORITHM);
	put(digest_record, prefixed(Bytes(digest, digest + 32)));
	Bytes signed_data;
	put(signed_data, prefixed(prefixed(digest_record))); // empreintes
	put(signed_data, prefixed(prefixed(p_key.certificate))); // certificats
	put(signed_data, prefixed(Bytes())); // attributs supplémentaires

	const Bytes signature = rsa_sign_sha256(p_key, signed_data.data(), signed_data.size());
	Bytes signature_record;
	put32(signature_record, ALGORITHM);
	put(signature_record, prefixed(signature));

	Bytes signer;
	put(signer, prefixed(signed_data));
	put(signer, prefixed(prefixed(signature_record)));
	put(signer, prefixed(p_key.public_key));
	const Bytes value = prefixed(prefixed(signer)); // suite des signataires

	Bytes block;
	const uint64_t block_size = 8 + 4 + value.size() + 8 + 16; // sans le premier champ de taille
	put64(block, block_size);
	put64(block, 4 + value.size());
	put32(block, 0x7109871a); // identifiant du schéma v2
	put(block, value);
	put64(block, block_size);
	static const char magic[] = "APK Sig Block 42";
	block.insert(block.end(), magic, magic + 16);

	Bytes out(p_apk.begin(), p_apk.begin() + p_directory);
	put(out, block);
	out.insert(out.end(), p_apk.begin() + p_directory, p_apk.end());
	// La fin du répertoire désigne le répertoire central, qui a reculé.
	wr32(&out[p_end + block.size() + 16], (uint32_t)(p_directory + block.size()));
	return out;
}

} // namespace

bool is_valid_android_package(const String &p_package, String *r_reason) {
	String reason;
	int parts = 0;
	bool start = true;
	for (size_t i = 0; i <= p_package.size() && reason.empty(); i++) {
		const char c = i < p_package.size() ? p_package[i] : '.';
		if (c == '.') {
			if (start) {
				reason = "chaque partie doit contenir au moins une lettre (pas de point au début, à la fin, ni deux points de suite)";
			}
			parts++;
			start = true;
		} else if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
			start = false;
		} else if ((c >= '0' && c <= '9') || c == '_') {
			if (start) {
				reason = "chaque partie doit commencer par une lettre";
			}
		} else {
			reason = "seuls les lettres sans accent, les chiffres, « _ » et « . » sont permis";
		}
	}
	if (reason.empty() && parts < 2) {
		reason = "il faut au moins deux parties séparées par un point, comme « com.exemple.jeu »";
	}
	if (r_reason) {
		*r_reason = reason;
	}
	return reason.empty();
}

bool build_apk(const String &p_template, const String &p_output, const String &p_pack, const AndroidOptions &p_options, String &r_error) {
	String reason;
	if (!is_valid_android_package(p_options.package, &reason)) {
		r_error = "Identifiant de l'application « " + p_options.package + " » refusé : " + reason + ".";
		return false;
	}
	if (p_options.key.modulus.empty() || p_options.key.certificate.empty()) {
		r_error = "Clé de signature absente.";
		return false;
	}
	Error err = OK;
	const Bytes model = FileAccess::get_file_as_bytes(p_template, &err);
	if (err != OK || model.empty()) {
		r_error = "Modèle Android illisible : " + p_template;
		return false;
	}
	std::vector<Entry> entries;
	if (!read_zip(model, entries, reason)) {
		r_error = "Modèle Android illisible (" + reason + ") : " + p_template;
		return false;
	}
	Entry *manifest = find_entry(entries, "AndroidManifest.xml");
	if (!manifest || !find_entry(entries, "classes.dex")) {
		r_error = "Ce fichier n'est pas un modèle Android de MEX : " + p_template;
		return false;
	}
	Bytes manifest_data = manifest->data;
	if (manifest->method == 8) {
		// aapt2 range le manifeste compressé.
		int length = 0;
		char *raw = stbi_zlib_decode_noheader_malloc((const char *)manifest->data.data(), (int)manifest->data.size(), &length);
		if (!raw) {
			r_error = "Modèle Android : manifeste illisible.";
			return false;
		}
		manifest_data.assign((const uint8_t *)raw, (const uint8_t *)raw + length);
		free(raw);
	}
	// Signatures d'un paquet déjà signé : écartées (schéma v1).
	for (size_t i = entries.size(); i-- > 0;) {
		if (str_begins_with(entries[i].name, "META-INF/")) {
			entries.erase(entries.begin() + i);
		}
	}
	Bytes patched;
	const String label = p_options.label.empty() ? String("Jeu") : p_options.label;
	const String version_name = p_options.version_name.empty() ? String("1.0") : p_options.version_name;
	if (!patch_manifest(manifest_data, { { "org.metoushela.mex.modele", p_options.package }, { "MEX-NOM-DU-JEU", label }, { "MEX-VERSION-DU-JEU", version_name } }, std::max(1, p_options.version_code), patched, reason)) {
		r_error = "Modèle Android : " + reason + ".";
		return false;
	}
	store_entry(entries, "AndroidManifest.xml", patched);

	if (!p_options.icon.empty()) {
		static const std::pair<const char *, int> densities[] = { { "mdpi", 48 }, { "hdpi", 72 }, { "xhdpi", 96 }, { "xxhdpi", 144 }, { "xxxhdpi", 192 } };
		for (const std::pair<const char *, int> &density : densities) {
			// aapt2 ajoute « -v4 » au nom du dossier selon la version minimale visée.
			const String prefix = String("res/mipmap-") + density.first;
			for (Entry &entry : entries) {
				if (str_begins_with(entry.name, prefix + "-v4/ic_launcher.png") || entry.name == prefix + "/ic_launcher.png") {
					const Bytes png = encode_png(fit_square(p_options.icon, density.second));
					entry.method = 0;
					entry.crc = crc32(png.data(), png.size());
					entry.uncompressed_size = (uint32_t)png.size();
					entry.data = png;
				}
			}
		}
	}

	const Bytes pack = FileAccess::get_file_as_bytes(p_pack, &err);
	if (err != OK || pack.empty()) {
		r_error = "Archive du jeu illisible : " + p_pack;
		return false;
	}
	store_entry(entries, "assets/jeu.pck", pack);
	// Repère lu par le jeu au lancement : s'il a changé, l'archive est recopiée dans le
	// stockage de l'application (mise à jour du jeu).
	uint8_t hash[32];
	sha256(pack.data(), pack.size(), hash);
	String stamp = p_options.package + " " + version_name + " " + itos(p_options.version_code) + " " + itos((int64_t)pack.size()) + " ";
	for (uint8_t b : hash) {
		static const char *hex = "0123456789abcdef";
		stamp += hex[b >> 4];
		stamp += hex[b & 15];
	}
	store_entry(entries, "assets/jeu.repere", Bytes(stamp.begin(), stamp.end()));

	size_t directory = 0, end = 0;
	const Bytes unsigned_apk = write_zip(entries, directory, end);
	const Bytes apk = sign_apk(unsigned_apk, directory, end, p_options.key);
	if (FileAccess::write_bytes(p_output, apk) != OK) {
		r_error = "Impossible d'écrire : " + p_output;
		return false;
	}
	return true;
}

} // namespace ExportTools
