// Tests CPU purs du calcul de tangentes MikkTSpace (sans OpenGL ni fenêtre).
#include "scene/resources/tangent_space.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

static void check_orthonormal(const std::vector<Vector3> &normals, const std::vector<Vector3> &tangents, const std::vector<float> &signs) {
	assert(tangents.size() == normals.size());
	assert(signs.size() == normals.size());
	for (size_t i = 0; i < normals.size(); i++) {
		const Vector3 n = normals[i].normalized();
		const Vector3 t = tangents[i];
		assert(std::isfinite(t.x) && std::isfinite(t.y) && std::isfinite(t.z));
		assert(std::fabs(t.length() - 1.0f) < 1e-3f);
		assert(std::fabs(n.dot(t)) < 1e-3f);
		assert(signs[i] == 1.0f || signs[i] == -1.0f);
	}
}

int main() {
	// 1. Quad plan standard avec UV directs.
	{
		std::vector<Vector3> pos = {
			Vector3(0, 0, 0), Vector3(1, 0, 0),
			Vector3(1, 1, 0), Vector3(0, 1, 0)
		};
		std::vector<Vector3> nrm(4, Vector3(0, 0, 1));
		std::vector<Vector2> uv = {
			Vector2(0, 0), Vector2(1, 0),
			Vector2(1, 1), Vector2(0, 1)
		};
		std::vector<uint32_t> idx = { 0, 1, 2, 0, 2, 3 };
		std::vector<Vector3> tan;
		std::vector<float> signs;
		compute_tangents(pos, nrm, uv, idx, tan, signs);
		check_orthonormal(nrm, tan, signs);
		// U croît selon +X : la tangente doit pointer vers +X.
		assert(tan[0].x > 0.99f);
	}

	// 2. Quad avec UV absents (doit produire un repère de repli valide).
	{
		std::vector<Vector3> pos = { Vector3(0, 0, 0), Vector3(1, 0, 0), Vector3(0, 1, 0) };
		std::vector<Vector3> nrm(3, Vector3(0, 0, 1));
		std::vector<Vector2> uv;
		std::vector<uint32_t> idx = { 0, 1, 2 };
		std::vector<Vector3> tan;
		std::vector<float> signs;
		compute_tangents(pos, nrm, uv, idx, tan, signs);
		check_orthonormal(nrm, tan, signs);
	}

	// 3. Quad avec UV dégénérés (aire UV nulle).
	{
		std::vector<Vector3> pos = { Vector3(0, 0, 0), Vector3(1, 0, 0), Vector3(0, 1, 0) };
		std::vector<Vector3> nrm(3, Vector3(0, 1, 0));
		std::vector<Vector2> uv = { Vector2(0, 0), Vector2(0, 0), Vector2(0, 0) };
		std::vector<uint32_t> idx = { 0, 1, 2 };
		std::vector<Vector3> tan;
		std::vector<float> signs;
		compute_tangents(pos, nrm, uv, idx, tan, signs);
		check_orthonormal(nrm, tan, signs);
	}

	// 4. Maillage vide.
	{
		std::vector<Vector3> pos, nrm, tan;
		std::vector<Vector2> uv;
		std::vector<uint32_t> idx;
		std::vector<float> signs;
		compute_tangents(pos, nrm, uv, idx, tan, signs);
		assert(tan.empty() && signs.empty());
	}

	std::printf("test_tangents: OK\n");
	return 0;
}
