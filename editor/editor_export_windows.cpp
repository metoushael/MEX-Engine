// Images de l'export (lecture, réduction, PNG, .ico, .icns) et ressources d'un exécutable
// Windows (icône, informations de version). Voir editor_export_tools.h.
//
// Formats : « PE Format » (learn.microsoft.com, sections .rsrc, IMAGE_RESOURCE_DIRECTORY),
// VS_VERSIONINFO, GRPICONDIR ; PNG (RFC 2083), zlib (RFC 1950), deflate (RFC 1951) ; ICNS.
#include "editor_export_tools.h"

#include "core/io/file_access.h"
#include "core/string/ustring.h"
#include "thirdparty/stb/stb_image.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>

namespace ExportTools {

namespace {

uint16_t rd16(const uint8_t *p) {
	return (uint16_t)(p[0] | (p[1] << 8));
}

uint32_t rd32(const uint8_t *p) {
	return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

void wr16(uint8_t *p, uint32_t v) {
	p[0] = (uint8_t)v;
	p[1] = (uint8_t)(v >> 8);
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

void put32be(Bytes &out, uint32_t v) {
	out.push_back((uint8_t)(v >> 24));
	out.push_back((uint8_t)(v >> 16));
	out.push_back((uint8_t)(v >> 8));
	out.push_back((uint8_t)v);
}

void pad4(Bytes &out) {
	while (out.size() % 4) {
		out.push_back(0);
	}
}

size_t align_up(size_t p_value, size_t p_alignment) {
	return p_alignment ? (p_value + p_alignment - 1) / p_alignment * p_alignment : p_value;
}

} // namespace

uint32_t crc32(const uint8_t *p_data, size_t p_size, uint32_t p_crc) {
	static uint32_t table[256];
	static bool ready = false;
	if (!ready) {
		for (uint32_t i = 0; i < 256; i++) {
			uint32_t c = i;
			for (int k = 0; k < 8; k++) {
				c = (c & 1) ? 0xedb88320u ^ (c >> 1) : c >> 1;
			}
			table[i] = c;
		}
		ready = true;
	}
	uint32_t c = p_crc ^ 0xffffffffu;
	for (size_t i = 0; i < p_size; i++) {
		c = table[(c ^ p_data[i]) & 0xff] ^ (c >> 8);
	}
	return c ^ 0xffffffffu;
}

// --- Images ----------------------------------------------------------------

bool load_image_from_memory(const uint8_t *p_data, size_t p_size, Image &r_image) {
	int w = 0, h = 0, components = 0;
	stbi_uc *decoded = stbi_load_from_memory(p_data, (int)p_size, &w, &h, &components, 4);
	if (!decoded) {
		return false;
	}
	r_image.width = w;
	r_image.height = h;
	r_image.rgba.assign(decoded, decoded + (size_t)w * h * 4);
	stbi_image_free(decoded);
	return true;
}

bool load_image(const String &p_path, Image &r_image) {
	Error err = OK;
	const Bytes data = FileAccess::get_file_as_bytes(p_path, &err);
	return err == OK && !data.empty() && load_image_from_memory(data.data(), data.size(), r_image);
}

Image fit_square(const Image &p_image, int p_size) {
	Image out;
	out.width = out.height = p_size;
	out.rgba.assign((size_t)p_size * p_size * 4, 0);
	if (p_image.empty()) {
		return out;
	}
	const float scale = std::min((float)p_size / p_image.width, (float)p_size / p_image.height);
	const int w = std::max(1, (int)std::lround(p_image.width * scale));
	const int h = std::max(1, (int)std::lround(p_image.height * scale));
	const int ox = (p_size - w) / 2, oy = (p_size - h) / 2;
	// Chaque pixel d'arrivée est la moyenne (pondérée par l'opacité) de la zone qu'il couvre
	// dans l'image de départ : net en réduction ; en agrandissement, plus proche voisin.
	for (int y = 0; y < h; y++) {
		const int y0 = (int)((int64_t)y * p_image.height / h);
		const int y1 = std::max(y0 + 1, (int)((int64_t)(y + 1) * p_image.height / h));
		for (int x = 0; x < w; x++) {
			const int x0 = (int)((int64_t)x * p_image.width / w);
			const int x1 = std::max(x0 + 1, (int)((int64_t)(x + 1) * p_image.width / w));
			uint64_t sum[4] = { 0, 0, 0, 0 };
			uint32_t count = 0;
			for (int sy = y0; sy < y1 && sy < p_image.height; sy++) {
				const uint8_t *row = &p_image.rgba[((size_t)sy * p_image.width + x0) * 4];
				for (int sx = x0; sx < x1 && sx < p_image.width; sx++, row += 4) {
					sum[0] += (uint32_t)row[0] * row[3];
					sum[1] += (uint32_t)row[1] * row[3];
					sum[2] += (uint32_t)row[2] * row[3];
					sum[3] += row[3];
					count++;
				}
			}
			uint8_t *pixel = &out.rgba[((size_t)(y + oy) * p_size + x + ox) * 4];
			if (count && sum[3]) {
				pixel[0] = (uint8_t)(sum[0] / sum[3]);
				pixel[1] = (uint8_t)(sum[1] / sum[3]);
				pixel[2] = (uint8_t)(sum[2] / sum[3]);
				pixel[3] = (uint8_t)(sum[3] / count);
			}
		}
	}
	return out;
}

namespace {

// Compression deflate à tables fixes, recherche de répétitions par table de hachage : un
// PNG d'icône y perd peu face à zlib, et le code reste court.
struct BitWriter {
	Bytes &out;
	uint32_t acc = 0;
	int count = 0;
	explicit BitWriter(Bytes &p_out) :
			out(p_out) {}
	void bits(uint32_t p_value, int p_count) { // poids faible d'abord
		acc |= p_value << count;
		count += p_count;
		while (count >= 8) {
			out.push_back((uint8_t)acc);
			acc >>= 8;
			count -= 8;
		}
	}
	void code(uint32_t p_code, int p_length) { // code de Huffman : poids fort d'abord
		uint32_t reversed = 0;
		for (int i = 0; i < p_length; i++) {
			reversed |= ((p_code >> i) & 1) << (p_length - 1 - i);
		}
		bits(reversed, p_length);
	}
	void literal(int p_value) { // littéral ou longueur, tables fixes
		if (p_value < 144) {
			code(0x30 + p_value, 8);
		} else if (p_value < 256) {
			code(0x190 + p_value - 144, 9);
		} else if (p_value < 280) {
			code(p_value - 256, 7);
		} else {
			code(0xc0 + p_value - 280, 8);
		}
	}
	void flush() {
		if (count > 0) {
			out.push_back((uint8_t)acc);
			acc = 0;
			count = 0;
		}
	}
};

Bytes zlib_compress(const Bytes &p_data) {
	static const int LENGTH_BASE[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
	static const int LENGTH_EXTRA[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
	static const int DIST_BASE[30] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
	static const int DIST_EXTRA[30] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };
	Bytes out = { 0x78, 0x01 };
	BitWriter writer(out);
	writer.bits(1, 1); // dernier bloc
	writer.bits(1, 2); // tables fixes
	const size_t n = p_data.size();
	std::vector<int32_t> head(1 << 15, -1);
	size_t i = 0;
	while (i < n) {
		size_t best = 0, distance = 0;
		if (i + 3 <= n) {
			const uint32_t key = ((uint32_t)p_data[i] * 2654435761u ^ (uint32_t)p_data[i + 1] * 40503u ^ (uint32_t)p_data[i + 2] * 97u) & 0x7fff;
			const int32_t candidate = head[key];
			head[key] = (int32_t)i;
			if (candidate >= 0 && i - (size_t)candidate <= 32768) {
				size_t length = 0;
				while (length < 258 && i + length < n && p_data[(size_t)candidate + length] == p_data[i + length]) {
					length++;
				}
				if (length >= 3) {
					best = length;
					distance = i - (size_t)candidate;
				}
			}
		}
		if (best == 0) {
			writer.literal(p_data[i]);
			i++;
			continue;
		}
		int symbol = 28;
		while (LENGTH_BASE[symbol] > (int)best) {
			symbol--;
		}
		writer.literal(257 + symbol);
		writer.bits((uint32_t)(best - LENGTH_BASE[symbol]), LENGTH_EXTRA[symbol]);
		int dsymbol = 29;
		while (DIST_BASE[dsymbol] > (int)distance) {
			dsymbol--;
		}
		writer.code((uint32_t)dsymbol, 5);
		writer.bits((uint32_t)(distance - DIST_BASE[dsymbol]), DIST_EXTRA[dsymbol]);
		i += best;
	}
	writer.literal(256); // fin de bloc
	writer.flush();
	uint32_t a = 1, b = 0; // Adler-32
	for (uint8_t byte : p_data) {
		a = (a + byte) % 65521;
		b = (b + a) % 65521;
	}
	put32be(out, (b << 16) | a);
	return out;
}

void png_chunk(Bytes &out, const char *p_type, const Bytes &p_data) {
	put32be(out, (uint32_t)p_data.size());
	Bytes body(p_type, p_type + 4);
	body.insert(body.end(), p_data.begin(), p_data.end());
	out.insert(out.end(), body.begin(), body.end());
	put32be(out, crc32(body.data(), body.size()));
}

} // namespace

Bytes encode_png(const Image &p_image) {
	Bytes out = { 0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a };
	Bytes header;
	put32be(header, (uint32_t)p_image.width);
	put32be(header, (uint32_t)p_image.height);
	header.push_back(8); // bits par composante
	header.push_back(6); // RGBA
	header.push_back(0);
	header.push_back(0);
	header.push_back(0);
	png_chunk(out, "IHDR", header);
	// Filtre « Sub » sur chaque ligne (différence avec le pixel de gauche) : les aplats et les
	// dégradés se compressent mieux.
	const size_t stride = (size_t)p_image.width * 4;
	Bytes raw;
	raw.reserve((stride + 1) * p_image.height);
	for (int y = 0; y < p_image.height; y++) {
		const uint8_t *row = &p_image.rgba[y * stride];
		raw.push_back(1);
		for (size_t x = 0; x < stride; x++) {
			raw.push_back((uint8_t)(row[x] - (x >= 4 ? row[x - 4] : 0)));
		}
	}
	png_chunk(out, "IDAT", zlib_compress(raw));
	png_chunk(out, "IEND", Bytes());
	return out;
}

Bytes make_ico(const Image &p_image) {
	static const int sizes[] = { 16, 24, 32, 48, 64, 128, 256 };
	const int count = (int)(sizeof(sizes) / sizeof(sizes[0]));
	std::vector<Bytes> images;
	for (int size : sizes) {
		images.push_back(encode_png(fit_square(p_image, size)));
	}
	Bytes out;
	put16(out, 0);
	put16(out, 1); // icône
	put16(out, (uint32_t)count);
	uint32_t offset = 6 + 16 * (uint32_t)count;
	for (int i = 0; i < count; i++) {
		out.push_back((uint8_t)(sizes[i] >= 256 ? 0 : sizes[i]));
		out.push_back((uint8_t)(sizes[i] >= 256 ? 0 : sizes[i]));
		out.push_back(0); // palette
		out.push_back(0);
		put16(out, 1); // plans
		put16(out, 32); // bits par pixel
		put32(out, (uint32_t)images[i].size());
		put32(out, offset);
		offset += (uint32_t)images[i].size();
	}
	for (const Bytes &image : images) {
		out.insert(out.end(), image.begin(), image.end());
	}
	return out;
}

Bytes make_icns(const Image &p_image) {
	static const std::pair<const char *, int> kinds[] = { { "ic07", 128 }, { "ic08", 256 }, { "ic09", 512 }, { "ic10", 1024 } };
	Bytes body;
	for (const std::pair<const char *, int> &kind : kinds) {
		const Bytes png = encode_png(fit_square(p_image, kind.second));
		body.insert(body.end(), kind.first, kind.first + 4);
		put32be(body, (uint32_t)png.size() + 8);
		body.insert(body.end(), png.begin(), png.end());
	}
	Bytes out = { 'i', 'c', 'n', 's' };
	put32be(out, (uint32_t)body.size() + 8);
	out.insert(out.end(), body.begin(), body.end());
	return out;
}

// --- Exécutable Windows -----------------------------------------------------

namespace {

const uint32_t RT_ICON = 3;
const uint32_t RT_GROUP_ICON = 14;
const uint32_t RT_VERSION = 16;

struct PeFile {
	size_t coff = 0; // en-tête COFF (après « PE\0\0 »)
	size_t optional = 0;
	size_t sections = 0; // table des sections
	uint32_t section_count = 0;
	size_t directories = 0; // table des répertoires de données
	bool pe32_plus = false;
};

bool parse_pe(const Bytes &p_file, PeFile &r_pe, String &r_error) {
	if (p_file.size() < 0x100 || p_file[0] != 'M' || p_file[1] != 'Z') {
		r_error = "ce n'est pas un exécutable Windows";
		return false;
	}
	const size_t pe = rd32(&p_file[0x3c]);
	if (pe + 24 + 240 > p_file.size() || rd32(&p_file[pe]) != 0x00004550) {
		r_error = "en-tête d'exécutable Windows absent";
		return false;
	}
	r_pe.coff = pe + 4;
	r_pe.section_count = rd16(&p_file[r_pe.coff + 2]);
	const uint32_t optional_size = rd16(&p_file[r_pe.coff + 16]);
	r_pe.optional = r_pe.coff + 20;
	const uint16_t magic = rd16(&p_file[r_pe.optional]);
	if (magic != 0x20b && magic != 0x10b) {
		r_error = "format d'exécutable Windows inconnu";
		return false;
	}
	r_pe.pe32_plus = magic == 0x20b;
	r_pe.directories = r_pe.optional + (r_pe.pe32_plus ? 112 : 96);
	r_pe.sections = r_pe.optional + optional_size;
	if (r_pe.sections + 40 * (size_t)r_pe.section_count > p_file.size() || rd32(&p_file[r_pe.directories - 4]) < 3) {
		r_error = "en-tête d'exécutable Windows abîmé";
		return false;
	}
	return true;
}

// Position dans le fichier d'une adresse relative (RVA) ; 0 si elle n'est dans aucune section.
size_t rva_to_offset(const Bytes &p_file, const PeFile &p_pe, uint32_t p_rva) {
	for (uint32_t i = 0; i < p_pe.section_count; i++) {
		const uint8_t *section = &p_file[p_pe.sections + 40 * (size_t)i];
		const uint32_t address = rd32(section + 12);
		const uint32_t raw_size = rd32(section + 16);
		if (p_rva >= address && p_rva < address + raw_size) {
			return rd32(section + 20) + (p_rva - address);
		}
	}
	return 0;
}

// Une ressource : type, nom, langue (numéros ; les noms en texte ne sont pas pris en charge,
// les modèles de MEX n'en ont pas), contenu.
struct Resource {
	uint32_t type = 0;
	uint32_t name = 0;
	uint32_t language = 0;
	Bytes data;
};

void read_resources(const Bytes &p_file, const PeFile &p_pe, std::vector<Resource> &r_resources) {
	const uint32_t rva = rd32(&p_file[p_pe.directories + 16]);
	const uint32_t size = rd32(&p_file[p_pe.directories + 20]);
	const size_t base = rva ? rva_to_offset(p_file, p_pe, rva) : 0;
	if (!base || !size || base + 16 > p_file.size()) {
		return;
	}
	const size_t limit = std::min(p_file.size(), base + (size_t)size);
	auto entries = [&](size_t p_directory) {
		std::vector<std::pair<uint32_t, uint32_t>> out;
		if (p_directory + 16 > limit) {
			return out;
		}
		const uint32_t named = rd16(&p_file[p_directory + 12]);
		const uint32_t total = named + rd16(&p_file[p_directory + 14]);
		for (uint32_t i = named; i < total && p_directory + 16 + 8 * (size_t)(i + 1) <= limit; i++) {
			out.push_back({ rd32(&p_file[p_directory + 16 + 8 * (size_t)i]), rd32(&p_file[p_directory + 20 + 8 * (size_t)i]) });
		}
		return out;
	};
	for (const std::pair<uint32_t, uint32_t> &type : entries(base)) {
		if (!(type.second & 0x80000000u)) {
			continue;
		}
		for (const std::pair<uint32_t, uint32_t> &name : entries(base + (type.second & 0x7fffffffu))) {
			if (!(name.second & 0x80000000u)) {
				continue;
			}
			for (const std::pair<uint32_t, uint32_t> &language : entries(base + (name.second & 0x7fffffffu))) {
				const size_t leaf = base + language.second;
				if ((language.second & 0x80000000u) || leaf + 16 > limit) {
					continue;
				}
				const size_t data = rva_to_offset(p_file, p_pe, rd32(&p_file[leaf]));
				const uint32_t length = rd32(&p_file[leaf + 4]);
				if (!data || data + length > p_file.size()) {
					continue;
				}
				Resource resource;
				resource.type = type.first;
				resource.name = name.first;
				resource.language = language.first;
				resource.data.assign(p_file.begin() + data, p_file.begin() + data + length);
				r_resources.push_back(std::move(resource));
			}
		}
	}
}

// Section de ressources complète, pour une section placée à l'adresse p_rva.
Bytes build_resource_section(const std::vector<Resource> &p_resources, uint32_t p_rva) {
	// type -> nom -> langue -> ressource (std::map : numéros croissants, comme l'exige le format).
	std::map<uint32_t, std::map<uint32_t, std::map<uint32_t, const Resource *>>> tree;
	size_t name_count = 0, leaf_count = 0;
	for (const Resource &resource : p_resources) {
		tree[resource.type][resource.name][resource.language] = &resource;
	}
	for (const auto &type : tree) {
		name_count += type.second.size();
		for (const auto &name : type.second) {
			leaf_count += name.second.size();
		}
	}
	// Taille de l'arbre : un répertoire racine, un par type, un par nom ; puis les feuilles.
	const size_t directories_size = (16 + 8 * tree.size()) + (16 * tree.size() + 8 * name_count) + (16 * name_count + 8 * leaf_count);
	const size_t leaves_at = directories_size;
	size_t data_at = leaves_at + 16 * leaf_count;
	Bytes out(data_at, 0);
	auto directory = [&](size_t p_at, size_t p_count) {
		wr16(&out[p_at + 14], (uint32_t)p_count); // entrées désignées par un numéro
	};
	size_t type_dir = 16 + 8 * tree.size(); // prochain répertoire de type
	size_t name_dir = type_dir + 16 * tree.size() + 8 * name_count; // prochain répertoire de nom
	size_t leaf = leaves_at;
	directory(0, tree.size());
	size_t type_index = 0;
	for (const auto &type : tree) {
		wr32(&out[16 + 8 * type_index], type.first);
		wr32(&out[20 + 8 * type_index], 0x80000000u | (uint32_t)type_dir);
		type_index++;
		directory(type_dir, type.second.size());
		size_t name_index = 0;
		const size_t this_type = type_dir;
		type_dir += 16 + 8 * type.second.size();
		for (const auto &name : type.second) {
			wr32(&out[this_type + 16 + 8 * name_index], name.first);
			wr32(&out[this_type + 20 + 8 * name_index], 0x80000000u | (uint32_t)name_dir);
			name_index++;
			directory(name_dir, name.second.size());
			size_t language_index = 0;
			const size_t this_name = name_dir;
			name_dir += 16 + 8 * name.second.size();
			for (const auto &language : name.second) {
				wr32(&out[this_name + 16 + 8 * language_index], language.first);
				wr32(&out[this_name + 20 + 8 * language_index], (uint32_t)leaf);
				language_index++;
				const Bytes &data = language.second->data;
				wr32(&out[leaf], p_rva + (uint32_t)out.size());
				wr32(&out[leaf + 4], (uint32_t)data.size());
				leaf += 16;
				out.insert(out.end(), data.begin(), data.end());
				pad4(out);
			}
		}
	}
	return out;
}

void put_utf16(Bytes &out, const String &p_text) {
	for (size_t i = 0; i < p_text.size();) {
		const unsigned char c = (unsigned char)p_text[i];
		uint32_t code = c;
		int extra = c >= 0xf0 ? 3 : (c >= 0xe0 ? 2 : (c >= 0xc0 ? 1 : 0));
		if (extra == 3) {
			code = c & 0x07;
		} else if (extra == 2) {
			code = c & 0x0f;
		} else if (extra == 1) {
			code = c & 0x1f;
		}
		i++;
		for (int k = 0; k < extra && i < p_text.size(); k++, i++) {
			code = (code << 6) | ((unsigned char)p_text[i] & 0x3f);
		}
		if (code >= 0x10000) {
			code -= 0x10000;
			put16(out, 0xd800 + (code >> 10));
			put16(out, 0xdc00 + (code & 0x3ff));
		} else {
			put16(out, code);
		}
	}
	put16(out, 0);
}

// Bloc de VS_VERSIONINFO : longueur, longueur de la valeur, type, clé, valeur, enfants.
Bytes version_block(const String &p_key, const Bytes &p_value, uint32_t p_value_length, bool p_text, const Bytes &p_children) {
	Bytes out;
	put16(out, 0);
	put16(out, p_value_length);
	put16(out, p_text ? 1 : 0);
	put_utf16(out, p_key);
	pad4(out);
	out.insert(out.end(), p_value.begin(), p_value.end());
	pad4(out);
	out.insert(out.end(), p_children.begin(), p_children.end());
	wr16(&out[0], (uint32_t)out.size());
	pad4(out);
	return out;
}

Bytes build_version_info(const WindowsInfo &p_info) {
	uint32_t numbers[4] = { 0, 0, 0, 0 };
	{
		int index = 0;
		bool digits = false;
		for (char c : p_info.file_version) {
			if (c >= '0' && c <= '9') {
				numbers[index] = std::min<uint32_t>(65535, numbers[index] * 10 + (uint32_t)(c - '0'));
				digits = true;
			} else if (c == '.' && digits && index < 3) {
				index++;
				digits = false;
			} else {
				break;
			}
		}
	}
	Bytes fixed;
	put32(fixed, 0xfeef04bd);
	put32(fixed, 0x00010000);
	for (int i = 0; i < 2; i++) { // version du fichier, puis du produit
		put32(fixed, (numbers[0] << 16) | numbers[1]);
		put32(fixed, (numbers[2] << 16) | numbers[3]);
	}
	put32(fixed, 0x3f); // masque des drapeaux
	put32(fixed, 0);
	put32(fixed, 0x00040004); // VOS_NT_WINDOWS32
	put32(fixed, 1); // VFT_APP
	put32(fixed, 0);
	put32(fixed, 0);
	put32(fixed, 0);

	Bytes strings;
	auto text = [&](const char *p_key, const String &p_value) {
		if (p_value.empty()) {
			return;
		}
		Bytes value;
		put_utf16(value, p_value);
		const Bytes block = version_block(p_key, value, (uint32_t)(value.size() / 2), true, Bytes());
		strings.insert(strings.end(), block.begin(), block.end());
	};
	const String version = p_info.file_version.empty() ? String("1.0") : p_info.file_version;
	text("CompanyName", p_info.company);
	text("FileDescription", p_info.file_description.empty() ? p_info.product_name : p_info.file_description);
	text("FileVersion", version);
	text("LegalCopyright", p_info.copyright);
	text("OriginalFilename", p_info.original_filename);
	text("ProductName", p_info.product_name);
	text("ProductVersion", version);
	const Bytes table = version_block("040C04B0", Bytes(), 0, true, strings); // français, Unicode
	const Bytes string_info = version_block("StringFileInfo", Bytes(), 0, true, table);
	Bytes translation;
	put16(translation, 0x040c);
	put16(translation, 0x04b0);
	const Bytes var = version_block("Translation", translation, 4, false, Bytes());
	const Bytes var_info = version_block("VarFileInfo", Bytes(), 0, true, var);
	Bytes children = string_info;
	children.insert(children.end(), var_info.begin(), var_info.end());
	return version_block("VS_VERSION_INFO", fixed, (uint32_t)fixed.size(), false, children);
}

} // namespace

bool set_windows_resources(const String &p_executable, const WindowsInfo &p_info, String &r_error) {
	Error err = OK;
	Bytes file = FileAccess::get_file_as_bytes(p_executable, &err);
	PeFile pe;
	if (err != OK || !parse_pe(file, pe, r_error)) {
		if (r_error.empty()) {
			r_error = "exécutable illisible";
		}
		return false;
	}
	std::vector<Resource> old_resources, resources;
	read_resources(file, pe, old_resources);
	const bool new_icon = p_info.icon.size() > 6 && rd16(&p_info.icon[2]) == 1;
	for (const Resource &resource : old_resources) {
		const bool icon = resource.type == RT_ICON || resource.type == RT_GROUP_ICON;
		if ((icon && new_icon) || resource.type == RT_VERSION) {
			continue; // remplacée
		}
		resources.push_back(resource);
	}
	if (new_icon) {
		const uint32_t count = rd16(&p_info.icon[4]);
		Bytes group;
		put16(group, 0);
		put16(group, 1);
		put16(group, count);
		for (uint32_t i = 0; i < count; i++) {
			const size_t entry = 6 + 16 * (size_t)i;
			if (entry + 16 > p_info.icon.size()) {
				r_error = "fichier d'icône abîmé";
				return false;
			}
			const uint32_t size = rd32(&p_info.icon[entry + 8]);
			const uint32_t offset = rd32(&p_info.icon[entry + 12]);
			if ((size_t)offset + size > p_info.icon.size()) {
				r_error = "fichier d'icône abîmé";
				return false;
			}
			Resource image;
			image.type = RT_ICON;
			image.name = i + 1;
			image.language = 0x040c;
			image.data.assign(p_info.icon.begin() + offset, p_info.icon.begin() + offset + size);
			resources.push_back(image);
			group.insert(group.end(), p_info.icon.begin() + entry, p_info.icon.begin() + entry + 12); // dimensions, plans, bits, taille
			put16(group, i + 1); // numéro de la ressource RT_ICON
		}
		Resource group_resource;
		group_resource.type = RT_GROUP_ICON;
		group_resource.name = 1;
		group_resource.language = 0x040c;
		group_resource.data = group;
		resources.push_back(group_resource);
	}
	Resource version;
	version.type = RT_VERSION;
	version.name = 1;
	version.language = 0x040c;
	version.data = build_version_info(p_info);
	resources.push_back(version);

	// Nouvelle section à la fin du fichier et de l'image en mémoire : l'ancienne section de
	// ressources reste en place, inutilisée (la déplacer obligerait à déplacer les suivantes).
	const size_t header_end = pe.sections + 40 * (size_t)pe.section_count;
	const uint32_t section_alignment = rd32(&file[pe.optional + 32]);
	const uint32_t file_alignment = rd32(&file[pe.optional + 36]);
	const uint32_t headers_size = rd32(&file[pe.optional + 60]);
	uint32_t next_rva = 0;
	size_t first_raw = file.size();
	for (uint32_t i = 0; i < pe.section_count; i++) {
		const uint8_t *section = &file[pe.sections + 40 * (size_t)i];
		next_rva = std::max(next_rva, rd32(section + 12) + std::max(rd32(section + 8), rd32(section + 16)));
		if (rd32(section + 20)) {
			first_raw = std::min<size_t>(first_raw, rd32(section + 20));
		}
	}
	if (header_end + 40 > std::min<size_t>(headers_size, first_raw) || !section_alignment || !file_alignment) {
		r_error = "plus de place dans l'en-tête de l'exécutable pour une section de ressources";
		return false;
	}
	next_rva = (uint32_t)align_up(next_rva, section_alignment);
	const Bytes section_data = build_resource_section(resources, next_rva);
	const size_t raw_at = align_up(file.size(), file_alignment);
	const size_t raw_size = align_up(section_data.size(), file_alignment);
	file.resize(raw_at + raw_size, 0);
	memcpy(&file[raw_at], section_data.data(), section_data.size());
	uint8_t *header = &file[header_end];
	memset(header, 0, 40);
	memcpy(header, ".rsrc", 5);
	wr32(header + 8, (uint32_t)section_data.size()); // taille en mémoire
	wr32(header + 12, next_rva);
	wr32(header + 16, (uint32_t)raw_size);
	wr32(header + 20, (uint32_t)raw_at);
	wr32(header + 36, 0x40000040); // données initialisées, lecture seule
	// L'ancienne section garde ses données mais change de nom : un seul « .rsrc ».
	for (uint32_t i = 0; i < pe.section_count; i++) {
		uint8_t *section = &file[pe.sections + 40 * (size_t)i];
		if (memcmp(section, ".rsrc\0\0\0", 8) == 0) {
			memcpy(section, ".rsrc0\0\0", 8);
		}
	}
	wr16(&file[pe.coff + 2], pe.section_count + 1);
	wr32(&file[pe.optional + 56], (uint32_t)align_up(next_rva + section_data.size(), section_alignment)); // SizeOfImage
	wr32(&file[pe.optional + 8], rd32(&file[pe.optional + 8]) + (uint32_t)raw_size); // SizeOfInitializedData
	wr32(&file[pe.optional + 64], 0); // somme de contrôle : non exigée pour un programme
	wr32(&file[pe.directories + 16], next_rva);
	wr32(&file[pe.directories + 20], (uint32_t)section_data.size());
	if (FileAccess::write_bytes(p_executable, file) != OK) {
		r_error = "écriture impossible";
		return false;
	}
	return true;
}

bool read_windows_resources(const String &p_executable, int &r_icon_images, String &r_product_name, String &r_file_version, String &r_error) {
	Error err = OK;
	const Bytes file = FileAccess::get_file_as_bytes(p_executable, &err);
	PeFile pe;
	if (err != OK || !parse_pe(file, pe, r_error)) {
		return false;
	}
	std::vector<Resource> resources;
	read_resources(file, pe, resources);
	r_icon_images = 0;
	r_product_name = String();
	r_file_version = String();
	// Valeur d'une clé de la table de chaînes : texte UTF-16 qui suit la clé (alignée sur 4).
	auto find_text = [](const Bytes &p_data, const char *p_key) {
		Bytes key;
		put_utf16(key, p_key);
		const auto at = std::search(p_data.begin(), p_data.end(), key.begin(), key.end());
		String out;
		if (at == p_data.end()) {
			return out;
		}
		size_t i = (size_t)(at - p_data.begin()) + key.size();
		i = (i + 3) & ~(size_t)3;
		for (; i + 1 < p_data.size() && (p_data[i] || p_data[i + 1]); i += 2) {
			const uint32_t code = rd16(&p_data[i]);
			if (code < 0x80) {
				out += (char)code;
			} else if (code < 0x800) {
				out += (char)(0xc0 | (code >> 6));
				out += (char)(0x80 | (code & 0x3f));
			} else {
				out += (char)(0xe0 | (code >> 12));
				out += (char)(0x80 | ((code >> 6) & 0x3f));
				out += (char)(0x80 | (code & 0x3f));
			}
		}
		return out;
	};
	for (const Resource &resource : resources) {
		if (resource.type == RT_ICON) {
			r_icon_images++;
		} else if (resource.type == RT_VERSION) {
			r_product_name = find_text(resource.data, "ProductName");
			r_file_version = find_text(resource.data, "FileVersion");
		}
	}
	return true;
}

} // namespace ExportTools
