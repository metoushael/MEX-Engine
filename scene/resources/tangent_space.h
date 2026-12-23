// Calcul CPU de l'espace tangent (Mikktspace, convention glTF 2.0).
// Sans dépendance GPU : utilisable dans les tests unitaires sans fenêtre ni OpenGL.
#pragma once

#include "core/math/vector2.h"
#include "core/math/vector3.h"

#include <cstdint>
#include <vector>

// Construit un vecteur unitaire orthogonal à la normale donnée (repli pour UV absents/dégénérés).
Vector3 make_orthogonal_tangent(const Vector3 &p_normal);

// Calcule une tangente unitaire et un signe d'orientation (+1 ou -1) par sommet existant,
// sans dupliquer ni réordonner les sommets. bitangent = sign * cross(normal, tangent).
void compute_tangents(
		const std::vector<Vector3> &p_positions,
		const std::vector<Vector3> &p_normals,
		const std::vector<Vector2> &p_uvs,
		const std::vector<uint32_t> &p_indices,
		std::vector<Vector3> &r_tangents,
		std::vector<float> &r_signs);
