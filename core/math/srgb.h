// Conversions exactes sRGB <-> linéaire (norme IEC 61966-2-1).
#pragma once

#include "core/math/color.h"
#include "core/math/vector3.h"

#include <algorithm>
#include <cmath>

namespace ColorSpace {

inline float srgb_to_linear_channel(float p_c) {
	const float c = std::max(p_c, 0.0f);
	return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
}

inline float linear_to_srgb_channel(float p_c) {
	const float c = std::max(p_c, 0.0f);
	return c <= 0.0031308f ? c * 12.92f : 1.055f * std::pow(c, 1.0f / 2.4f) - 0.055f;
}

inline Vector3 srgb_to_linear(const Color &p_color, float p_scale = 1.0f) {
	return Vector3(
				   srgb_to_linear_channel(p_color.r),
				   srgb_to_linear_channel(p_color.g),
				   srgb_to_linear_channel(p_color.b)) *
			p_scale;
}

inline Color linear_to_srgb(const Vector3 &p_linear, float p_alpha = 1.0f) {
	return Color(
			linear_to_srgb_channel(p_linear.x),
			linear_to_srgb_channel(p_linear.y),
			linear_to_srgb_channel(p_linear.z),
			p_alpha);
}

} // namespace ColorSpace
