#version 450 core

const float PI = 3.14159265359;
const float GLTF_UV_PLAIN = -1000.0;
const int MAX_LIGHTS = 16;

in vec3 v_world_pos;
in vec3 v_world_normal;
in vec4 v_world_tangent;
in vec2 v_uv;
in vec4 v_color;
in vec4 v_light_pos;

// Matériau (albedo, émission, brouillard et couleurs de lumière déjà convertis en linéaire côté CPU)
uniform vec4 u_albedo;
uniform vec2 u_uv_scale;
uniform float u_metallic;
uniform float u_roughness;
uniform float u_normal_scale;
uniform float u_occlusion_strength;
uniform vec3 u_emission;
uniform float u_emission_energy;
uniform int u_alpha_mode; // 0 = OPAQUE, 1 = MASK, 2 = BLEND
uniform float u_alpha_scissor;
uniform int u_unshaded;
uniform int u_has_albedo_tex;
uniform int u_has_mr_tex;
uniform int u_has_normal_tex;
uniform int u_has_occlusion_tex;
uniform int u_has_emission_tex;

layout(binding = 0) uniform sampler2D u_albedo_tex;
layout(binding = 1) uniform sampler2D u_mr_tex;
layout(binding = 2) uniform sampler2D u_normal_tex;
layout(binding = 3) uniform sampler2D u_occlusion_tex;
layout(binding = 4) uniform sampler2D u_emission_tex;
layout(binding = 5) uniform sampler2DShadow u_shadow_map;

// Scène & environnement (couleurs en linéaire)
uniform vec3 u_camera_pos;
uniform vec3 u_ambient_color;
uniform float u_ambient_energy;
uniform vec3 u_sky_top;
uniform vec3 u_sky_horizon;
uniform vec3 u_ground_color;
uniform int u_fog_enabled;
uniform vec3 u_fog_color;
uniform float u_fog_density;

// Ombre directionnelle
uniform int u_shadow_enabled;
uniform vec2 u_shadow_texel_size;
uniform float u_shadow_distance;

// Lumières (0 = directionnelle, 1 = omni, 2 = spot)
uniform int u_light_count;
uniform int u_light_type[MAX_LIGHTS];
uniform vec3 u_light_pos[MAX_LIGHTS];
uniform vec3 u_light_dir[MAX_LIGHTS];
uniform vec3 u_light_color[MAX_LIGHTS]; // déjà multiplié par energy (en linéaire)
uniform float u_light_range[MAX_LIGHTS];
uniform float u_light_attenuation[MAX_LIGHTS];
uniform float u_light_spot_cos[MAX_LIGHTS];
uniform int u_light_shadow[MAX_LIGHTS];

layout(location = 0) out vec4 o_color;

float DistributionGGX(float NdotH, float alpha) {
	float a2 = alpha * alpha;
	float denom = NdotH * NdotH * (a2 - 1.0) + 1.0;
	return a2 / max(PI * denom * denom, 1e-6);
}

float GeometrySchlickGGX(float NdotX, float roughness) {
	float r = roughness + 1.0;
	float k = (r * r) / 8.0;
	return NdotX / max(NdotX * (1.0 - k) + k, 1e-6);
}

float GeometrySmith(float NdotV, float NdotL, float roughness) {
	return GeometrySchlickGGX(NdotV, roughness) * GeometrySchlickGGX(NdotL, roughness);
}

vec3 FresnelSchlick(float cosTheta, vec3 F0) {
	return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

vec3 FresnelSchlickRoughness(float cosTheta, vec3 F0, float roughness) {
	return F0 + (max(vec3(1.0 - roughness), F0) - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

// Environnement procédural analytique (IBL minimal sans texture externe).
vec3 eval_procedural_env(vec3 dir, float roughness) {
	float t = clamp(dir.y, -1.0, 1.0);
	vec3 sky = t >= 0.0
		? mix(u_sky_horizon, u_sky_top, pow(t, 0.6))
		: mix(u_sky_horizon, u_ground_color, pow(-t, 0.6));
	vec3 avg = mix(u_ground_color, mix(u_sky_horizon, u_sky_top, 0.5), 0.65);
	return mix(sky, avg, clamp(roughness * roughness, 0.0, 1.0));
}

float compute_shadow(vec4 light_pos, float NdotL) {
	if (u_shadow_enabled == 0) {
		return 1.0;
	}
	float dist = length(v_world_pos - u_camera_pos);
	if (dist > u_shadow_distance) {
		return 1.0;
	}
	vec3 proj = light_pos.xyz / max(light_pos.w, 1e-6);
	proj = proj * 0.5 + 0.5;
	if (proj.x < 0.0 || proj.x > 1.0 || proj.y < 0.0 || proj.y > 1.0 || proj.z > 1.0) {
		return 1.0;
	}
	float bias = max(0.0025 * (1.0 - NdotL), 0.0006);
	float sum = 0.0;
	for (int x = -1; x <= 1; x++) {
		for (int y = -1; y <= 1; y++) {
			vec2 uv = proj.xy + vec2(float(x), float(y)) * u_shadow_texel_size;
			sum += texture(u_shadow_map, vec3(uv, proj.z - bias));
		}
	}
	return sum / 9.0;
}

void main() {
	bool plain_gltf = v_uv.x < GLTF_UV_PLAIN * 0.5;
	vec2 uv = v_uv * u_uv_scale;

	vec4 base = u_albedo * v_color;
	if (u_has_albedo_tex != 0 && !plain_gltf) {
		base *= texture(u_albedo_tex, uv);
	}
	if (u_alpha_mode == 1 && base.a < u_alpha_scissor) {
		discard;
	}

	vec3 emission = u_emission * u_emission_energy;
	if (plain_gltf && v_uv.y > 0.0) {
		emission = base.rgb * v_uv.y;
	} else if (u_has_emission_tex != 0 && !plain_gltf) {
		emission *= texture(u_emission_tex, uv).rgb;
	}

	if (u_unshaded != 0) {
		vec3 col = base.rgb + emission;
		if (u_fog_enabled != 0) {
			float d = length(v_world_pos - u_camera_pos);
			float f = clamp(1.0 - exp(-u_fog_density * d), 0.0, 1.0);
			col = mix(col, u_fog_color, f);
		}
		o_color = vec4(col, base.a);
		return;
	}

	float metallic = u_metallic;
	float roughness = u_roughness;
	if (u_has_mr_tex != 0 && !plain_gltf) {
		vec3 mr = texture(u_mr_tex, uv).rgb;
		roughness *= mr.g;
		metallic *= mr.b;
	}
	metallic = clamp(metallic, 0.0, 1.0);
	roughness = clamp(roughness, 0.04, 1.0);
	float alpha = roughness * roughness;

	float ao = 1.0;
	if (u_has_occlusion_tex != 0 && !plain_gltf) {
		float sampled_ao = texture(u_occlusion_tex, uv).r;
		ao = mix(1.0, sampled_ao, clamp(u_occlusion_strength, 0.0, 1.0));
	}

	vec3 N = normalize(v_world_normal);
	if (!gl_FrontFacing) {
		N = -N;
	}
	if (u_has_normal_tex != 0 && !plain_gltf) {
		vec3 T = v_world_tangent.xyz - N * dot(v_world_tangent.xyz, N);
		float tlen = length(T);
		if (tlen > 1e-5) {
			T /= tlen;
			vec3 B = v_world_tangent.w * cross(N, T);
			vec3 tn = texture(u_normal_tex, uv).xyz * 2.0 - 1.0;
			tn.xy *= u_normal_scale;
			N = normalize(T * tn.x + B * tn.y + N * tn.z);
		}
	}

	vec3 V = normalize(u_camera_pos - v_world_pos);
	float NdotV = max(dot(N, V), 1e-4);
	vec3 F0 = mix(vec3(0.04), base.rgb, metallic);

	vec3 Lo = vec3(0.0);
	for (int i = 0; i < u_light_count && i < MAX_LIGHTS; i++) {
		vec3 L;
		float attenuation = 1.0;
		if (u_light_type[i] == 0) {
			L = normalize(-u_light_dir[i]);
		} else {
			vec3 to_light = u_light_pos[i] - v_world_pos;
			float dist = length(to_light);
			if (dist >= u_light_range || dist < 1e-5) {
				continue;
			}
			L = to_light / dist;
			float ratio = clamp(1.0 - dist / max(u_light_range, 1e-4), 0.0, 1.0);
			attenuation = pow(ratio, max(u_light_attenuation[i], 0.1));
			if (u_light_type[i] == 2) {
				float theta = dot(-L, normalize(u_light_dir[i]));
				float cone = smoothstep(u_light_spot_cos[i], min(u_light_spot_cos[i] + 0.1, 1.0), theta);
				attenuation *= cone;
			}
		}
		float NdotL = max(dot(N, L), 0.0);
		if (NdotL <= 0.0) {
			continue;
		}
		float shadow = (u_light_type[i] == 0 && u_light_shadow[i] != 0) ? compute_shadow(v_light_pos, NdotL) : 1.0;
		vec3 H = normalize(V + L);
		float NdotH = max(dot(N, H), 0.0);
		float HdotV = max(dot(H, V), 0.0);

		float D = DistributionGGX(NdotH, alpha);
		float G = GeometrySmith(NdotV, NdotL, roughness);
		vec3 F = FresnelSchlick(HdotV, F0);

		vec3 spec = (D * G * F) / max(4.0 * NdotV * NdotL, 1e-5);
		vec3 kD = (vec3(1.0) - F) * (1.0 - metallic);
		vec3 diff = kD * base.rgb / PI;

		Lo += (diff + spec) * u_light_color[i] * attenuation * NdotL * shadow;
	}

	// IBL minimal analytique (irradiance diffuse + spéculaire reflété filtré par rugosité).
	vec3 F_ibl = FresnelSchlickRoughness(NdotV, F0, roughness);
	vec3 kD_ibl = (vec3(1.0) - F_ibl) * (1.0 - metallic);
	vec3 irradiance = eval_procedural_env(N, 1.0) * u_ambient_color * u_ambient_energy;
	vec3 diffuse_ibl = irradiance * base.rgb * kD_ibl;
	vec3 R = reflect(-V, N);
	vec3 prefiltered = eval_procedural_env(R, roughness) * u_ambient_color * u_ambient_energy;
	vec3 spec_ibl = prefiltered * F_ibl * (1.0 - roughness * 0.5);
	vec3 ambient = (diffuse_ibl + spec_ibl) * ao;

	vec3 color = ambient + Lo + emission;

	if (u_fog_enabled != 0) {
		float d = length(v_world_pos - u_camera_pos);
		float f = clamp(1.0 - exp(-u_fog_density * d), 0.0, 1.0);
		color = mix(color, u_fog_color, f);
	}

	o_color = vec4(color, base.a);
}
