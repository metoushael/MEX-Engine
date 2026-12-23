// Tests CPU purs des conversions sRGB <-> linéaire et des propriétés PBR de StandardMaterial3D.
#include "core/math/srgb.h"
#include "scene/resources/material.h"

#include <cassert>
#include <cmath>
#include <cstdio>

static bool near(float a, float b, float eps = 1e-4f) {
	return std::fabs(a - b) <= eps;
}

int main() {
	// 1. sRGB <-> linéaire : bornes et valeur médiane IEC 61966-2-1.
	assert(near(ColorSpace::srgb_to_linear_channel(0.0f), 0.0f));
	assert(near(ColorSpace::srgb_to_linear_channel(1.0f), 1.0f));
	assert(near(ColorSpace::linear_to_srgb_channel(0.0f), 0.0f));
	assert(near(ColorSpace::linear_to_srgb_channel(1.0f), 1.0f));

	const float samples[] = { 0.01f, 0.04045f, 0.1f, 0.5f, 0.7353f, 0.9f, 1.0f };
	for (float s : samples) {
		const float lin = ColorSpace::srgb_to_linear_channel(s);
		const float back = ColorSpace::linear_to_srgb_channel(lin);
		assert(near(s, back, 1e-4f));
	}
	// sRGB 0.5 doit valoir ~0.214 en linéaire (jamais 0.5).
	assert(near(ColorSpace::srgb_to_linear_channel(0.5f), 0.214041f, 1e-4f));

	// 2. Propriétés PBR de StandardMaterial3D (sans serveur GL).
	Ref<StandardMaterial3D> mat;
	mat.instantiate();
	mat->set_metallic(1.5f);
	assert(near(static_cast<float>(mat->get_metallic()), 1.0f));
	mat->set_metallic(-0.2f);
	assert(near(static_cast<float>(mat->get_metallic()), 0.0f));

	mat->set_roughness(0.35f);
	assert(near(static_cast<float>(mat->get_roughness()), 0.35f));

	mat->set_normal_scale(1.8f);
	assert(near(static_cast<float>(mat->get_normal_scale()), 1.8f));

	mat->set_occlusion_strength(0.6f);
	assert(near(static_cast<float>(mat->get_occlusion_strength()), 0.6f));

	mat->set_alpha_mode(StandardMaterial3D::ALPHA_MASK);
	assert(mat->get_alpha_mode() == StandardMaterial3D::ALPHA_MASK);
	mat->set_alpha_scissor_threshold(0.42f);
	assert(near(static_cast<float>(mat->get_alpha_scissor_threshold()), 0.42f));

	std::printf("test_pbr_material: OK\n");
	return 0;
}
