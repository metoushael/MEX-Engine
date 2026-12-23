#version 450 core

const vec2 POS[3] = vec2[3](
	vec2(-1.0, -1.0),
	vec2( 3.0, -1.0),
	vec2(-1.0,  3.0)
);

uniform mat4 u_inv_view_proj;
out vec3 v_dir;

void main() {
	vec2 p = POS[gl_VertexID];
	vec4 far_pt = u_inv_view_proj * vec4(p, 1.0, 1.0);
	v_dir = far_pt.xyz / max(far_pt.w, 1e-6);
	gl_Position = vec4(p, 0.9999, 1.0);
}
