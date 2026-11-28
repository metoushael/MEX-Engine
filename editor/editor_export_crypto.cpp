// SHA-256, grands entiers, RSA, DER / PEM, création de clé et de certificat : ce qu'il faut pour
// signer un paquet Android sans outil externe. Voir editor_export_tools.h.
//
// Références : FIPS 180-4 (SHA-256), RFC 8017 (RSA, PKCS#1 v1.5), RFC 5280 (X.509), ITU-T X.690
// (DER), Handbook of Applied Cryptography ch. 14 (multiplication de Montgomery), ch. 4
// (essai de primalité de Miller-Rabin).
#ifdef _WIN32
#define _CRT_RAND_S // rand_s : à définir avant tout en-tête du système
#endif
#include "editor_export_tools.h"

#include "core/string/ustring.h"
#include "editor/editor_export_debug_key.gen.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <ctime>
#include <random>

#include <cstdio>
#include <cstdlib>

namespace ExportTools {

// --- SHA-256 ---------------------------------------------------------------

namespace {

const uint32_t SHA_K[64] = {
	0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
	0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
	0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
	0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
};

inline uint32_t rotr(uint32_t x, int n) {
	return (x >> n) | (x << (32 - n));
}

struct Sha256 {
	uint32_t h[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
	uint8_t block[64];
	size_t used = 0;
	uint64_t total = 0;

	void compress(const uint8_t *p) {
		uint32_t w[64];
		for (int i = 0; i < 16; i++) {
			w[i] = ((uint32_t)p[i * 4] << 24) | ((uint32_t)p[i * 4 + 1] << 16) | ((uint32_t)p[i * 4 + 2] << 8) | p[i * 4 + 3];
		}
		for (int i = 16; i < 64; i++) {
			const uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
			const uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
			w[i] = w[i - 16] + s0 + w[i - 7] + s1;
		}
		uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], k = h[7];
		for (int i = 0; i < 64; i++) {
			const uint32_t t1 = k + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) + ((e & f) ^ (~e & g)) + SHA_K[i] + w[i];
			const uint32_t t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
			k = g;
			g = f;
			f = e;
			e = d + t1;
			d = c;
			c = b;
			b = a;
			a = t1 + t2;
		}
		h[0] += a;
		h[1] += b;
		h[2] += c;
		h[3] += d;
		h[4] += e;
		h[5] += f;
		h[6] += g;
		h[7] += k;
	}

	void update(const uint8_t *p_data, size_t p_size) {
		total += p_size;
		while (p_size > 0) {
			if (used == 0 && p_size >= 64) {
				compress(p_data);
				p_data += 64;
				p_size -= 64;
				continue;
			}
			const size_t n = std::min(p_size, sizeof(block) - used);
			memcpy(block + used, p_data, n);
			used += n;
			p_data += n;
			p_size -= n;
			if (used == 64) {
				compress(block);
				used = 0;
			}
		}
	}

	void finish(uint8_t r_hash[32]) {
		const uint64_t bits = total * 8;
		const uint8_t one = 0x80, zero = 0;
		update(&one, 1);
		while (used != 56) {
			update(&zero, 1);
		}
		uint8_t length[8];
		for (int i = 0; i < 8; i++) {
			length[i] = (uint8_t)(bits >> (56 - 8 * i));
		}
		update(length, 8);
		for (int i = 0; i < 8; i++) {
			r_hash[i * 4] = (uint8_t)(h[i] >> 24);
			r_hash[i * 4 + 1] = (uint8_t)(h[i] >> 16);
			r_hash[i * 4 + 2] = (uint8_t)(h[i] >> 8);
			r_hash[i * 4 + 3] = (uint8_t)h[i];
		}
	}
};

} // namespace

void sha256(const uint8_t *p_data, size_t p_size, uint8_t r_hash[32]) {
	Sha256 state;
	state.update(p_data, p_size);
	state.finish(r_hash);
}

// --- Grands entiers (positifs), mots de 32 bits, poids faible d'abord ---------

namespace {

typedef std::vector<uint32_t> Big;

void trim(Big &a) {
	while (!a.empty() && a.back() == 0) {
		a.pop_back();
	}
}

Big big_from_bytes(const uint8_t *p, size_t n) {
	Big a((n + 3) / 4, 0);
	for (size_t i = 0; i < n; i++) {
		a[i / 4] |= (uint32_t)p[n - 1 - i] << (8 * (i % 4));
	}
	trim(a);
	return a;
}

Bytes big_to_bytes(const Big &a, size_t p_length = 0) {
	size_t n = a.size() * 4;
	while (n > 0 && ((a[(n - 1) / 4] >> (8 * ((n - 1) % 4))) & 0xff) == 0) {
		n--;
	}
	const size_t length = p_length > 0 ? p_length : std::max<size_t>(n, 1);
	Bytes out(length, 0);
	for (size_t i = 0; i < n && i < length; i++) {
		out[length - 1 - i] = (uint8_t)(a[i / 4] >> (8 * (i % 4)));
	}
	return out;
}

int big_cmp(const Big &a, const Big &b) {
	if (a.size() != b.size()) {
		return a.size() < b.size() ? -1 : 1;
	}
	for (size_t i = a.size(); i-- > 0;) {
		if (a[i] != b[i]) {
			return a[i] < b[i] ? -1 : 1;
		}
	}
	return 0;
}

int big_bits(const Big &a) {
	if (a.empty()) {
		return 0;
	}
	int bits = (int)a.size() * 32;
	for (uint32_t top = a.back(); !(top & 0x80000000u); top <<= 1) {
		bits--;
	}
	return bits;
}

bool big_bit(const Big &a, int i) {
	return (size_t)(i / 32) < a.size() && ((a[i / 32] >> (i % 32)) & 1);
}

Big big_add(const Big &a, const Big &b) {
	Big out(std::max(a.size(), b.size()) + 1, 0);
	uint64_t carry = 0;
	for (size_t i = 0; i < out.size(); i++) {
		carry += (uint64_t)(i < a.size() ? a[i] : 0) + (i < b.size() ? b[i] : 0);
		out[i] = (uint32_t)carry;
		carry >>= 32;
	}
	trim(out);
	return out;
}

// a - b, avec a >= b.
Big big_sub(const Big &a, const Big &b) {
	Big out(a.size(), 0);
	int64_t borrow = 0;
	for (size_t i = 0; i < a.size(); i++) {
		int64_t v = (int64_t)a[i] - (i < b.size() ? b[i] : 0) - borrow;
		borrow = v < 0;
		out[i] = (uint32_t)(v + (borrow ? ((int64_t)1 << 32) : 0));
	}
	trim(out);
	return out;
}

Big big_mul(const Big &a, const Big &b) {
	if (a.empty() || b.empty()) {
		return Big();
	}
	Big out(a.size() + b.size(), 0);
	for (size_t i = 0; i < a.size(); i++) {
		uint64_t carry = 0;
		for (size_t j = 0; j < b.size(); j++) {
			carry += (uint64_t)a[i] * b[j] + out[i + j];
			out[i + j] = (uint32_t)carry;
			carry >>= 32;
		}
		out[i + b.size()] = (uint32_t)carry;
	}
	trim(out);
	return out;
}

Big big_small(uint32_t v) {
	Big a;
	if (v) {
		a.push_back(v);
	}
	return a;
}

// Division par un petit nombre : quotient dans a, reste renvoyé.
uint32_t big_divmod_small(Big &a, uint32_t d) {
	uint64_t rem = 0;
	for (size_t i = a.size(); i-- > 0;) {
		const uint64_t cur = (rem << 32) | a[i];
		a[i] = (uint32_t)(cur / d);
		rem = cur % d;
	}
	trim(a);
	return (uint32_t)rem;
}

uint32_t big_mod_small(const Big &a, uint32_t d) {
	uint64_t rem = 0;
	for (size_t i = a.size(); i-- > 0;) {
		rem = ((rem << 32) | a[i]) % d;
	}
	return (uint32_t)rem;
}

// a mod m, bit à bit (lent mais simple ; sert seulement à la création d'une clé).
Big big_mod(const Big &a, const Big &m) {
	Big rem;
	for (int i = big_bits(a); i-- > 0;) {
		// rem = rem * 2 + bit
		uint32_t carry = big_bit(a, i) ? 1 : 0;
		for (size_t j = 0; j < rem.size(); j++) {
			const uint32_t next = rem[j] >> 31;
			rem[j] = (rem[j] << 1) | carry;
			carry = next;
		}
		if (carry) {
			rem.push_back(carry);
		}
		if (big_cmp(rem, m) >= 0) {
			rem = big_sub(rem, m);
		}
	}
	return rem;
}

// Multiplication de Montgomery (module impair), tous les nombres sur k mots.
struct Montgomery {
	Big n;
	size_t k = 0;
	uint32_t n0 = 0; // -n^-1 mod 2^32
	Big r1; // R mod n
	Big r2; // R^2 mod n

	explicit Montgomery(const Big &p_modulus) {
		n = p_modulus;
		k = n.size();
		uint32_t x = n[0];
		for (int i = 0; i < 5; i++) {
			x *= 2 - n[0] * x; // méthode de Newton : inverse modulo 2^32
		}
		n0 = (uint32_t)(0 - x);
		// R mod n puis R^2 mod n par doublements successifs.
		Big v = big_small(1);
		for (size_t i = 0; i < 64 * k; i++) {
			v = big_add(v, v);
			if (big_cmp(v, n) >= 0) {
				v = big_sub(v, n);
			}
			if (i + 1 == 32 * k) {
				r1 = v;
			}
		}
		r2 = v;
		r1.resize(k, 0);
		r2.resize(k, 0);
	}

	Big mul(const Big &a, const Big &b) const {
		Big t(k + 2, 0);
		for (size_t i = 0; i < k; i++) {
			uint64_t carry = 0;
			const uint64_t bi = b[i];
			for (size_t j = 0; j < k; j++) {
				carry += (uint64_t)t[j] + a[j] * bi;
				t[j] = (uint32_t)carry;
				carry >>= 32;
			}
			carry += t[k];
			t[k] = (uint32_t)carry;
			t[k + 1] = (uint32_t)(carry >> 32);
			const uint64_t m = (uint32_t)(t[0] * n0);
			carry = (uint64_t)t[0] + m * n[0];
			carry >>= 32;
			for (size_t j = 1; j < k; j++) {
				carry += (uint64_t)t[j] + m * n[j];
				t[j - 1] = (uint32_t)carry;
				carry >>= 32;
			}
			carry += t[k];
			t[k - 1] = (uint32_t)carry;
			t[k] = t[k + 1] + (uint32_t)(carry >> 32);
		}
		// Résultat < 2n : une soustraction au plus.
		bool greater = t[k] != 0;
		if (!greater) {
			greater = true;
			for (size_t i = k; i-- > 0;) {
				if (t[i] != n[i]) {
					greater = t[i] > n[i];
					break;
				}
			}
		}
		if (greater) {
			int64_t borrow = 0;
			for (size_t i = 0; i < k; i++) {
				int64_t v = (int64_t)t[i] - n[i] - borrow;
				borrow = v < 0;
				t[i] = (uint32_t)(v + (borrow ? ((int64_t)1 << 32) : 0));
			}
		}
		t.resize(k);
		return t;
	}

	// base^exponent mod n ; base < n.
	Big pow(const Big &p_base, const Big &p_exponent) const {
		Big base = p_base;
		base.resize(k, 0);
		const Big x = mul(base, r2);
		Big acc = r1;
		for (int i = big_bits(p_exponent); i-- > 0;) {
			acc = mul(acc, acc);
			if (big_bit(p_exponent, i)) {
				acc = mul(acc, x);
			}
		}
		Big one(k, 0);
		one[0] = 1;
		acc = mul(acc, one);
		trim(acc);
		return acc;
	}
};

// --- Hasard ---

// Générateur : SHA-256 d'une graine tirée du système (rand_s sous Windows, /dev/urandom
// ailleurs), de l'horloge et d'un compteur.
struct Random {
	uint8_t seed[32];
	uint64_t counter = 0;
	uint8_t pool[32];
	size_t left = 0;

	Random() {
		Sha256 state;
#ifdef _WIN32
		for (int i = 0; i < 16; i++) {
			unsigned int value = 0;
			rand_s(&value);
			state.update((const uint8_t *)&value, sizeof(value));
		}
#else
		if (FILE *file = fopen("/dev/urandom", "rb")) {
			uint8_t buffer[64];
			const size_t read = fread(buffer, 1, sizeof(buffer), file);
			fclose(file);
			state.update(buffer, read);
		}
#endif
		std::random_device device;
		for (int i = 0; i < 16; i++) {
			const unsigned int value = device();
			state.update((const uint8_t *)&value, sizeof(value));
		}
		const int64_t now = (int64_t)std::chrono::high_resolution_clock::now().time_since_epoch().count();
		state.update((const uint8_t *)&now, sizeof(now));
		const void *address = this;
		state.update((const uint8_t *)&address, sizeof(address));
		state.finish(seed);
	}

	uint8_t byte() {
		if (left == 0) {
			Sha256 state;
			state.update(seed, sizeof(seed));
			state.update((const uint8_t *)&counter, sizeof(counter));
			counter++;
			state.finish(pool);
			left = sizeof(pool);
		}
		return pool[--left];
	}

	Big bits(int p_bits) {
		Bytes bytes((p_bits + 7) / 8);
		for (uint8_t &b : bytes) {
			b = byte();
		}
		if (p_bits % 8) {
			bytes[0] &= (uint8_t)((1 << (p_bits % 8)) - 1);
		}
		return big_from_bytes(bytes.data(), bytes.size());
	}
};

bool is_probable_prime(const Big &n, Random &rng, int p_rounds) {
	static const uint32_t small[] = { 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53, 59, 61, 67, 71, 73, 79, 83, 89, 97, 101, 103, 107, 109, 113, 127, 131, 137, 139, 149, 151, 157, 163, 167, 173, 179, 181, 191, 193, 197, 199, 211, 223, 227, 229, 233, 239, 241, 251, 257, 263, 269, 271, 277, 281, 283, 293, 307, 311, 313, 317, 331, 337, 347, 349, 353, 359, 367, 373, 379, 383, 389, 397, 401, 409, 419, 421, 431, 433, 439, 443, 449, 457, 461, 463, 467, 479, 487, 491, 499, 503, 509, 521, 523, 541 };
	for (uint32_t p : small) {
		if (big_mod_small(n, p) == 0) {
			return false;
		}
	}
	// n - 1 = d * 2^s
	const Big n1 = big_sub(n, big_small(1));
	int s = 0;
	while (!big_bit(n1, s)) {
		s++;
	}
	Big d(n1.size(), 0);
	for (int i = s; i < big_bits(n1); i++) {
		if (big_bit(n1, i)) {
			d[(i - s) / 32] |= 1u << ((i - s) % 32);
		}
	}
	trim(d);
	const Montgomery mont(n);
	const Big two = big_small(2);
	for (int round = 0; round < p_rounds; round++) {
		Big a = rng.bits(big_bits(n) - 2);
		if (big_cmp(a, two) < 0) {
			a = two;
		}
		Big x = mont.pow(a, d);
		if (big_cmp(x, big_small(1)) == 0 || big_cmp(x, n1) == 0) {
			continue;
		}
		bool composite = true;
		for (int i = 1; i < s && composite; i++) {
			x = mont.pow(x, two);
			if (big_cmp(x, n1) == 0) {
				composite = false;
			}
		}
		if (composite) {
			return false;
		}
	}
	return true;
}

// Nombre premier de p_bits bits, les deux bits de tête à 1 (le produit de deux tels nombres
// a exactement 2 * p_bits bits), et p - 1 premier avec e = 65537.
Big random_prime(int p_bits, Random &rng) {
	for (;;) {
		Big p = rng.bits(p_bits);
		p.resize((p_bits + 31) / 32, 0);
		p[0] |= 1;
		p[(p_bits - 1) / 32] |= 1u << ((p_bits - 1) % 32);
		p[(p_bits - 2) / 32] |= 1u << ((p_bits - 2) % 32);
		if (big_mod_small(p, 65537) == 1) {
			continue;
		}
		if (is_probable_prime(p, rng, 8)) {
			return p;
		}
	}
}

// --- DER ---

struct Der {
	uint8_t tag = 0;
	const uint8_t *start = nullptr; // début de l'élément (étiquette comprise)
	const uint8_t *value = nullptr;
	size_t length = 0;
	const uint8_t *end() const { return value + length; }
	size_t total() const { return (size_t)(value - start) + length; }
};

bool der_read(const uint8_t *p, const uint8_t *p_end, Der &r) {
	if (p_end - p < 2) {
		return false;
	}
	r.start = p;
	r.tag = *p++;
	size_t length = *p++;
	if (length & 0x80) {
		const int count = (int)(length & 0x7f);
		if (count < 1 || count > 4 || p_end - p < count) {
			return false;
		}
		length = 0;
		for (int i = 0; i < count; i++) {
			length = (length << 8) | *p++;
		}
	}
	if ((size_t)(p_end - p) < length) {
		return false;
	}
	r.value = p;
	r.length = length;
	return true;
}

void der_length(Bytes &out, size_t p_length) {
	if (p_length < 0x80) {
		out.push_back((uint8_t)p_length);
	} else if (p_length < 0x100) {
		out.push_back(0x81);
		out.push_back((uint8_t)p_length);
	} else {
		out.push_back(0x82);
		out.push_back((uint8_t)(p_length >> 8));
		out.push_back((uint8_t)p_length);
	}
}

Bytes der_wrap(uint8_t p_tag, const Bytes &p_content) {
	Bytes out;
	out.push_back(p_tag);
	der_length(out, p_content.size());
	out.insert(out.end(), p_content.begin(), p_content.end());
	return out;
}

Bytes der_integer(const Big &p_value) {
	Bytes bytes = big_to_bytes(p_value);
	if (bytes[0] & 0x80) {
		bytes.insert(bytes.begin(), 0); // positif
	}
	return der_wrap(0x02, bytes);
}

void append(Bytes &out, const Bytes &p_more) {
	out.insert(out.end(), p_more.begin(), p_more.end());
}

Bytes der_sequence(std::initializer_list<Bytes> p_items, uint8_t p_tag = 0x30) {
	Bytes content;
	for (const Bytes &item : p_items) {
		append(content, item);
	}
	return der_wrap(p_tag, content);
}

// --- PEM ---

const char *B64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

Bytes base64_decode(const String &p_text) {
	Bytes out;
	uint32_t acc = 0;
	int bits = 0;
	for (char c : p_text) {
		const char *at = c ? strchr(B64, c) : nullptr;
		if (!at) {
			continue; // retours à la ligne, « = »
		}
		acc = (acc << 6) | (uint32_t)(at - B64);
		bits += 6;
		if (bits >= 8) {
			bits -= 8;
			out.push_back((uint8_t)(acc >> bits));
		}
	}
	return out;
}

String base64_lines(const Bytes &p_data) {
	String out;
	int column = 0;
	for (size_t i = 0; i < p_data.size(); i += 3) {
		const uint32_t a = p_data[i];
		const uint32_t b = i + 1 < p_data.size() ? p_data[i + 1] : 0;
		const uint32_t c = i + 2 < p_data.size() ? p_data[i + 2] : 0;
		const uint32_t triple = (a << 16) | (b << 8) | c;
		out += B64[(triple >> 18) & 63];
		out += B64[(triple >> 12) & 63];
		out += i + 1 < p_data.size() ? B64[(triple >> 6) & 63] : '=';
		out += i + 2 < p_data.size() ? B64[triple & 63] : '=';
		column += 4;
		if (column >= 64) {
			out += '\n';
			column = 0;
		}
	}
	if (column > 0) {
		out += '\n';
	}
	return out;
}

// Contenu du premier bloc « -----BEGIN <nom>----- » du texte ; vide s'il n'y en a pas.
Bytes pem_block(const String &p_text, const String &p_name) {
	const String begin = "-----BEGIN " + p_name + "-----";
	const String end = "-----END " + p_name + "-----";
	const size_t a = p_text.find(begin);
	if (a == String::npos) {
		return Bytes();
	}
	const size_t b = p_text.find(end, a);
	if (b == String::npos) {
		return Bytes();
	}
	return base64_decode(p_text.substr(a + begin.size(), b - a - begin.size()));
}

// RSAPrivateKey (PKCS#1) : SEQUENCE { version, n, e, d, ... }.
bool parse_rsa_private_key(const uint8_t *p, size_t p_size, SigningKey &r_key) {
	Der sequence;
	if (!der_read(p, p + p_size, sequence) || sequence.tag != 0x30) {
		return false;
	}
	const uint8_t *at = sequence.value;
	Der items[4];
	for (Der &item : items) {
		if (!der_read(at, sequence.end(), item) || item.tag != 0x02) {
			return false;
		}
		at = item.end();
	}
	r_key.modulus = big_to_bytes(big_from_bytes(items[1].value, items[1].length));
	r_key.private_exponent = big_to_bytes(big_from_bytes(items[3].value, items[3].length));
	return r_key.modulus.size() >= 128;
}

const uint8_t OID_RSA[] = { 0x06, 0x09, 0x2a, 0x86, 0x48, 0x86, 0xf7, 0x0d, 0x01, 0x01, 0x01 }; // rsaEncryption
const uint8_t OID_SHA256_RSA[] = { 0x06, 0x09, 0x2a, 0x86, 0x48, 0x86, 0xf7, 0x0d, 0x01, 0x01, 0x0b }; // sha256WithRSAEncryption

Bytes bytes_of(const uint8_t *p, size_t n) {
	return Bytes(p, p + n);
}

// EMSA-PKCS1-v1_5 avec SHA-256, puis m^d mod n.
Bytes rsa_sign(const Bytes &p_modulus, const Bytes &p_exponent, const uint8_t *p_data, size_t p_size) {
	static const uint8_t prefix[] = { 0x30, 0x31, 0x30, 0x0d, 0x06, 0x09, 0x60, 0x86, 0x48, 0x01, 0x65, 0x03, 0x04, 0x02, 0x01, 0x05, 0x00, 0x04, 0x20 };
	const size_t k = p_modulus.size();
	Bytes em(k, 0xff);
	em[0] = 0x00;
	em[1] = 0x01;
	em[k - 32 - sizeof(prefix) - 1] = 0x00;
	memcpy(&em[k - 32 - sizeof(prefix)], prefix, sizeof(prefix));
	sha256(p_data, p_size, &em[k - 32]);
	const Big n = big_from_bytes(p_modulus.data(), p_modulus.size());
	const Montgomery mont(n);
	const Big signature = mont.pow(big_from_bytes(em.data(), em.size()), big_from_bytes(p_exponent.data(), p_exponent.size()));
	return big_to_bytes(signature, k);
}

} // namespace

bool load_signing_key(const String &p_key_pem, const String &p_certificate_pem, SigningKey &r_key, String &r_error) {
	r_key = SigningKey();
	Bytes key = pem_block(p_key_pem, "RSA PRIVATE KEY");
	if (key.empty()) {
		// PKCS#8 : SEQUENCE { version, SEQUENCE { OID, NULL }, OCTET STRING { RSAPrivateKey } }.
		const Bytes wrapped = pem_block(p_key_pem, "PRIVATE KEY");
		Der sequence, version, algorithm, octets;
		if (!wrapped.empty() && der_read(wrapped.data(), wrapped.data() + wrapped.size(), sequence) && sequence.tag == 0x30 &&
				der_read(sequence.value, sequence.end(), version) && der_read(version.end(), sequence.end(), algorithm) &&
				der_read(algorithm.end(), sequence.end(), octets) && octets.tag == 0x04) {
			if (algorithm.length < sizeof(OID_RSA) || memcmp(algorithm.value, OID_RSA, sizeof(OID_RSA)) != 0) {
				r_error = "La clé n'est pas une clé RSA (seul RSA est pris en charge).";
				return false;
			}
			key = bytes_of(octets.value, octets.length);
		}
	}
	if (key.empty()) {
		r_error = p_key_pem.find("ENCRYPTED") != String::npos ? "La clé est protégée par un mot de passe : enregistrez-la sans mot de passe (openssl rsa -in cle.pem -out cle-sans-mot-de-passe.pem)." : "Clé privée introuvable : il faut un bloc « -----BEGIN RSA PRIVATE KEY----- » ou « -----BEGIN PRIVATE KEY----- » (format PEM).";
		return false;
	}
	if (!parse_rsa_private_key(key.data(), key.size(), r_key)) {
		r_error = "Clé privée RSA illisible, ou de moins de 1024 bits.";
		return false;
	}
	r_key.certificate = pem_block(p_certificate_pem, "CERTIFICATE");
	if (r_key.certificate.empty()) {
		r_key.certificate = pem_block(p_key_pem, "CERTIFICATE");
	}
	if (r_key.certificate.empty()) {
		r_error = "Certificat introuvable : il faut un bloc « -----BEGIN CERTIFICATE----- » (format PEM).";
		return false;
	}
	// Certificate : SEQUENCE { tbs SEQUENCE { [0] version, série, algorithme, émetteur, validité,
	// sujet, SubjectPublicKeyInfo ... } ... }
	Der certificate, tbs, item;
	const uint8_t *end = r_key.certificate.data() + r_key.certificate.size();
	bool ok = der_read(r_key.certificate.data(), end, certificate) && certificate.tag == 0x30 && der_read(certificate.value, certificate.end(), tbs) && tbs.tag == 0x30;
	const uint8_t *at = ok ? tbs.value : nullptr;
	if (ok && der_read(at, tbs.end(), item) && item.tag == 0xa0) {
		at = item.end(); // version explicite
	}
	for (int i = 0; ok && i < 5; i++) { // série, algorithme, émetteur, validité, sujet
		ok = der_read(at, tbs.end(), item);
		at = ok ? item.end() : at;
	}
	ok = ok && der_read(at, tbs.end(), item) && item.tag == 0x30;
	if (!ok) {
		r_error = "Certificat illisible.";
		return false;
	}
	r_key.public_key = bytes_of(item.start, item.total());
	// La clé publique du certificat doit être celle de la clé privée : le module y figure.
	if (std::search(r_key.public_key.begin(), r_key.public_key.end(), r_key.modulus.begin(), r_key.modulus.end()) == r_key.public_key.end()) {
		r_error = "Le certificat ne correspond pas à la clé privée.";
		return false;
	}
	return true;
}

bool load_debug_key(SigningKey &r_key, String &r_error) {
	return load_signing_key(MEX_ANDROID_DEBUG_KEY, MEX_ANDROID_DEBUG_CERT, r_key, r_error);
}

Bytes rsa_sign_sha256(const SigningKey &p_key, const uint8_t *p_data, size_t p_size) {
	return rsa_sign(p_key.modulus, p_key.private_exponent, p_data, p_size);
}

String certificate_fingerprint(const SigningKey &p_key) {
	uint8_t hash[32];
	sha256(p_key.certificate.data(), p_key.certificate.size(), hash);
	static const char *hex = "0123456789abcdef";
	String out;
	for (uint8_t b : hash) {
		out += hex[b >> 4];
		out += hex[b & 15];
	}
	return out;
}

bool create_signing_key(const String &p_common_name, const String &p_organization, String &r_pem, String &r_error) {
	Random rng;
	const Big e = big_small(65537);
	const Big one = big_small(1);
	Big p, q, n;
	do {
		p = random_prime(1024, rng);
		q = random_prime(1024, rng);
		if (big_cmp(p, q) < 0) {
			std::swap(p, q);
		}
		n = big_mul(p, q);
	} while (big_cmp(p, q) == 0 || big_bits(n) != 2048);
	const Big p1 = big_sub(p, one);
	const Big q1 = big_sub(q, one);
	const Big phi = big_mul(p1, q1);
	// d = (1 + k * phi) / e, avec k tel que la division tombe juste : k = -phi^-1 mod e.
	const uint32_t phi_mod = big_mod_small(phi, 65537);
	uint32_t inverse = 1; // phi_mod^(e-2) mod e (e est premier)
	{
		uint64_t base = phi_mod, acc = 1;
		for (uint32_t exponent = 65535; exponent; exponent >>= 1) {
			if (exponent & 1) {
				acc = acc * base % 65537;
			}
			base = base * base % 65537;
		}
		inverse = (uint32_t)acc;
	}
	const uint32_t k = (65537 - inverse) % 65537;
	Big d = big_add(big_mul(phi, big_small(k)), one);
	if (big_divmod_small(d, 65537) != 0) {
		r_error = "Création de la clé : calcul de l'exposant privé impossible.";
		return false;
	}
	const Big dp = big_mod(d, p1);
	const Big dq = big_mod(d, q1);
	const Big qinv = Montgomery(p).pow(big_mod(q, p), big_sub(p, big_small(2))); // q^(p-2) mod p
	// Contrôle : (m^e)^d = m.
	{
		const Montgomery mont(n);
		const Big m = big_small(0x4d4558);
		if (big_cmp(mont.pow(mont.pow(m, e), d), m) != 0) {
			r_error = "Création de la clé : la clé produite ne passe pas le contrôle.";
			return false;
		}
	}
	const Bytes private_key = der_sequence({ der_integer(Big()), der_integer(n), der_integer(e), der_integer(d), der_integer(p), der_integer(q), der_integer(dp), der_integer(dq), der_integer(qinv) });

	// Certificat X.509 v3 auto-signé.
	const Bytes null = { 0x05, 0x00 };
	const Bytes algorithm = der_sequence({ bytes_of(OID_SHA256_RSA, sizeof(OID_SHA256_RSA)), null });
	auto name_part = [](uint8_t p_oid, const String &p_text) {
		const Bytes oid = { 0x06, 0x03, 0x55, 0x04, p_oid };
		return der_sequence({ der_sequence({ oid, der_wrap(0x0c, Bytes(p_text.begin(), p_text.end())) }) }, 0x31); // UTF8String
	};
	Bytes name_content;
	append(name_content, name_part(0x03, p_common_name.empty() ? String("MEX") : p_common_name)); // CN
	if (!p_organization.empty()) {
		append(name_content, name_part(0x0a, p_organization)); // O
	}
	const Bytes name = der_wrap(0x30, name_content);
	auto time_text = [](time_t p_time) {
		struct tm parts;
#ifdef _WIN32
		gmtime_s(&parts, &p_time);
#else
		gmtime_r(&p_time, &parts);
#endif
		char buffer[32];
		snprintf(buffer, sizeof(buffer), "%04d%02d%02d%02d%02d%02dZ", parts.tm_year + 1900, parts.tm_mon + 1, parts.tm_mday, parts.tm_hour, parts.tm_min, parts.tm_sec);
		const String text = buffer;
		// UTCTime (deux chiffres d'année) jusqu'en 2049, GeneralizedTime ensuite (RFC 5280).
		return parts.tm_year + 1900 < 2050 ? der_wrap(0x17, Bytes(text.begin() + 2, text.end())) : der_wrap(0x18, Bytes(text.begin(), text.end()));
	};
	const time_t now = time(nullptr);
	const Bytes validity = der_sequence({ time_text(now - 86400), time_text(now + (time_t)30 * 365 * 86400) });
	Bytes rsa_public = der_sequence({ der_integer(n), der_integer(e) });
	rsa_public.insert(rsa_public.begin(), 0); // BIT STRING : aucun bit inutilisé
	const Bytes spki = der_sequence({ der_sequence({ bytes_of(OID_RSA, sizeof(OID_RSA)), null }), der_wrap(0x03, rsa_public) });
	Big serial = rng.bits(63);
	if (serial.empty()) {
		serial = one;
	}
	const Bytes version = { 0xa0, 0x03, 0x02, 0x01, 0x02 }; // v3
	const Bytes tbs = der_sequence({ version, der_integer(serial), algorithm, name, validity, name, spki });
	const Bytes n_bytes = big_to_bytes(n, 256);
	Bytes signature = rsa_sign(n_bytes, big_to_bytes(d), tbs.data(), tbs.size());
	signature.insert(signature.begin(), 0);
	const Bytes certificate = der_sequence({ tbs, algorithm, der_wrap(0x03, signature) });

	r_pem = "-----BEGIN RSA PRIVATE KEY-----\n" + base64_lines(private_key) + "-----END RSA PRIVATE KEY-----\n-----BEGIN CERTIFICATE-----\n" + base64_lines(certificate) + "-----END CERTIFICATE-----\n";
	SigningKey check;
	return load_signing_key(r_pem, r_pem, check, r_error);
}

} // namespace ExportTools
