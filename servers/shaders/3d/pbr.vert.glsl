#version 450 core

layout(location = 0) in vec3 a_pos;
layout(location = 1) in vec3 a_normal;
layout(location = 2) in vec2 a_uv;
layout(location = 3) in vec4 a_color;
layout(location = 4) in vec4 a_tangent; // xyz = tangent unitaire, w = signe (+1/-1)

uniform mat4 u_model;
uniform mat4 u_view_proj;
uniform mat3 u_normal_matrix;
uniform mat4 u_light_vp;

out vec3 v_world_pos;
out vec3 v_world_normal;
out vec4 v_world_tangent;
out vec2 v_uv;
out vec4 v_color;
out vec4 v_light_pos;

void main() {
	vec4 world = u_model * vec4(a_pos, 1.0);
	v_world_pos = world.xyz;
	v_world_normal = normalize(u_normal_matrix * a_normal);
	vec3 t = u_normal_matrix * a_tangent.xyz;
	float tlen = length(t);
	v_world_tangent = vec4(tlen > 1e-6 ? t / tlen : vec3(1.0, 0.0, 0.0), a_tangent.w);
	v_uv = a_uv;
	v_color = a_color;
	v_light_pos = u_light_vp * world;
	gl_Position = u_view_proj * world;
}
