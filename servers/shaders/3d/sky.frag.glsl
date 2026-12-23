#version 450 core

in vec3 v_dir;
uniform vec3 u_camera_pos;
uniform vec3 u_sky_top;
uniform vec3 u_sky_horizon;
uniform vec3 u_ground_color;

layout(location = 0) out vec4 o_color;

void main() {
	vec3 d = normalize(v_dir - u_camera_pos);
	float t = clamp(d.y, -1.0, 1.0);
	vec3 col = t >= 0.0
		? mix(u_sky_horizon, u_sky_top, pow(t, 0.6))
		: mix(u_sky_horizon, u_ground_color, pow(-t, 0.6));
	o_color = vec4(col, 1.0);
}
