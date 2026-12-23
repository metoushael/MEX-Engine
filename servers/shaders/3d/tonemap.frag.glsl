#version 450 core

in vec2 v_uv;
layout(binding = 0) uniform sampler2D u_hdr_tex;
uniform float u_exposure;

layout(location = 0) out vec4 o_color;

vec3 aces_fitted(vec3 x) {
	const float a = 2.51;
	const float b = 0.03;
	const float c = 2.43;
	const float d = 0.59;
	const float e = 0.14;
	return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

vec3 linear_to_srgb(vec3 c) {
	vec3 lo = c * 12.92;
	vec3 hi = 1.055 * pow(max(c, vec3(0.0)), vec3(1.0 / 2.4)) - 0.055;
	return mix(lo, hi, step(vec3(0.0031308), c));
}

void main() {
	vec4 hdr = texture(u_hdr_tex, v_uv);
	vec3 mapped = aces_fitted(max(hdr.rgb, vec3(0.0)) * u_exposure);
	o_color = vec4(linear_to_srgb(mapped), clamp(hdr.a, 0.0, 1.0));
}
