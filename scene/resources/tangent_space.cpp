#include "tangent_space.h"

#include "thirdparty/mikktspace/mikktspace.h"

#include <cmath>

Vector3 make_orthogonal_tangent(const Vector3 &p_normal) {
	Vector3 n = p_normal;
	if (n.length_squared() < 1e-12f || !std::isfinite(n.x) || !std::isfinite(n.y) || !std::isfinite(n.z)) {
		n = Vector3(0, 1, 0);
	} else {
		n = n.normalized();
	}
	const Vector3 axis = std::fabs(n.x) < 0.9f ? Vector3(1, 0, 0) : Vector3(0, 1, 0);
	Vector3 t = axis - n * n.dot(axis);
	return t.length_squared() > 1e-12f ? t.normalized() : Vector3(1, 0, 0);
}

namespace {

struct MikkUserData {
	const std::vector<Vector3> *positions = nullptr;
	const std::vector<Vector3> *normals = nullptr;
	const std::vector<Vector2> *uvs = nullptr;
	const std::vector<uint32_t> *indices = nullptr;
	int num_faces = 0;
	std::vector<Vector3> corner_tangents;
	std::vector<float> corner_signs;
};

static int _mikk_get_num_faces(const SMikkTSpaceContext *p_ctx) {
	return static_cast<const MikkUserData *>(p_ctx->m_pUserData)->num_faces;
}

static int _mikk_get_num_verts_of_face(const SMikkTSpaceContext *, int) {
	return 3;
}

static uint32_t _mikk_index(const MikkUserData *p_data, int p_face, int p_vert) {
	const size_t k = static_cast<size_t>(p_face) * 3 + static_cast<size_t>(p_vert);
	return (*p_data->indices)[k];
}

static void _mikk_get_position(const SMikkTSpaceContext *p_ctx, float p_out[], int p_face, int p_vert) {
	const MikkUserData *data = static_cast<const MikkUserData *>(p_ctx->m_pUserData);
	const uint32_t idx = _mikk_index(data, p_face, p_vert);
	const Vector3 &p = (*data->positions)[idx];
	p_out[0] = static_cast<float>(p.x);
	p_out[1] = static_cast<float>(p.y);
	p_out[2] = static_cast<float>(p.z);
}

static void _mikk_get_normal(const SMikkTSpaceContext *p_ctx, float p_out[], int p_face, int p_vert) {
	const MikkUserData *data = static_cast<const MikkUserData *>(p_ctx->m_pUserData);
	const uint32_t idx = _mikk_index(data, p_face, p_vert);
	Vector3 n = idx < data->normals->size() ? (*data->normals)[idx] : Vector3(0, 1, 0);
	if (n.length_squared() < 1e-12f) {
		n = Vector3(0, 1, 0);
	} else {
		n = n.normalized();
	}
	p_out[0] = static_cast<float>(n.x);
	p_out[1] = static_cast<float>(n.y);
	p_out[2] = static_cast<float>(n.z);
}

static void _mikk_get_texcoord(const SMikkTSpaceContext *p_ctx, float p_out[], int p_face, int p_vert) {
	const MikkUserData *data = static_cast<const MikkUserData *>(p_ctx->m_pUserData);
	const uint32_t idx = _mikk_index(data, p_face, p_vert);
	const Vector2 uv = idx < data->uvs->size() ? (*data->uvs)[idx] : Vector2(0, 0);
	p_out[0] = static_cast<float>(uv.x);
	p_out[1] = static_cast<float>(uv.y);
}

static void _mikk_set_tspace_basic(const SMikkTSpaceContext *p_ctx, const float p_tangent[], float p_sign, int p_face, int p_vert) {
	MikkUserData *data = static_cast<MikkUserData *>(p_ctx->m_pUserData);
	const size_t k = static_cast<size_t>(p_face) * 3 + static_cast<size_t>(p_vert);
	data->corner_tangents[k] = Vector3(p_tangent[0], p_tangent[1], p_tangent[2]);
	data->corner_signs[k] = p_sign >= 0.0f ? 1.0f : -1.0f;
}

} // namespace

void compute_tangents(
		const std::vector<Vector3> &p_positions,
		const std::vector<Vector3> &p_normals,
		const std::vector<Vector2> &p_uvs,
		const std::vector<uint32_t> &p_indices,
		std::vector<Vector3> &r_tangents,
		std::vector<float> &r_signs) {
	const size_t count = p_positions.size();
	r_tangents.assign(count, Vector3(0, 0, 0));
	r_signs.assign(count, 1.0f);
	if (count == 0) {
		return;
	}

	const size_t num_faces = p_indices.size() / 3;
	bool indices_valid = num_faces > 0;
	if (indices_valid) {
		for (size_t i = 0; i < num_faces * 3; i++) {
			if (p_indices[i] >= count) {
				indices_valid = false;
				break;
			}
		}
	}

	if (indices_valid && p_uvs.size() >= count) {
		MikkUserData user;
		user.positions = &p_positions;
		user.normals = &p_normals;
		user.uvs = &p_uvs;
		user.indices = &p_indices;
		user.num_faces = static_cast<int>(num_faces);
		user.corner_tangents.assign(num_faces * 3, Vector3(0, 0, 0));
		user.corner_signs.assign(num_faces * 3, 1.0f);

		SMikkTSpaceInterface iface = {};
		iface.m_getNumFaces = _mikk_get_num_faces;
		iface.m_getNumVerticesOfFace = _mikk_get_num_verts_of_face;
		iface.m_getPosition = _mikk_get_position;
		iface.m_getNormal = _mikk_get_normal;
		iface.m_getTexCoord = _mikk_get_texcoord;
		iface.m_setTSpaceBasic = _mikk_set_tspace_basic;

		SMikkTSpaceContext ctx = {};
		ctx.m_pInterface = &iface;
		ctx.m_pUserData = &user;

		if (genTangSpaceDefault(&ctx)) {
			// Sélection déterministe d'un coin non dégénéré par sommet existant,
			// sans moyenner des repères opposés (qui pourraient s'annuler en vecteur nul).
			std::vector<uint8_t> filled(count, 0);
			for (size_t f = 0; f < num_faces; f++) {
				const uint32_t i0 = p_indices[f * 3 + 0];
				const uint32_t i1 = p_indices[f * 3 + 1];
				const uint32_t i2 = p_indices[f * 3 + 2];
				const Vector2 du1 = p_uvs[i1] - p_uvs[i0];
				const Vector2 du2 = p_uvs[i2] - p_uvs[i0];
				const float uv_area = std::fabs(static_cast<float>(du1.x * du2.y - du2.x * du1.y));
				if (uv_area <= 1e-12f) {
					continue;
				}
				for (size_t v = 0; v < 3; v++) {
					const size_t k = f * 3 + v;
					const uint32_t idx = p_indices[k];
					if (!filled[idx] && user.corner_tangents[k].length_squared() > 1e-8f) {
						r_tangents[idx] = user.corner_tangents[k];
						r_signs[idx] = user.corner_signs[k];
						filled[idx] = 1;
					}
				}
			}
		}
	}

	// Orthogonalisation finale et repli pour les sommets sans UV ou à UV dégénérés.
	for (size_t i = 0; i < count; i++) {
		Vector3 n = i < p_normals.size() ? p_normals[i] : Vector3(0, 1, 0);
		if (n.length_squared() < 1e-12f || !std::isfinite(n.x) || !std::isfinite(n.y) || !std::isfinite(n.z)) {
			n = Vector3(0, 1, 0);
		} else {
			n = n.normalized();
		}
		Vector3 t = r_tangents[i];
		t = t - n * t.dot(n);
		if (t.length_squared() < 1e-8f || !std::isfinite(t.x) || !std::isfinite(t.y) || !std::isfinite(t.z)) {
			r_tangents[i] = make_orthogonal_tangent(n);
			r_signs[i] = 1.0f;
		} else {
			r_tangents[i] = t.normalized();
		}
	}
}
