// Backend de rendu 3D moderne OpenGL 4.5 (PBR métallique-rugosité, tangentes, IBL analytique,
// cible HDR RGBA16F, tone mapping ACES, ombres PCF).
#pragma once

#include "servers/rendering/render_backend_3d.h"

class GL45Backend3D : public RenderBackend3D {
	struct Impl;
	Impl *impl = nullptr;

public:
	GL45Backend3D();
	~GL45Backend3D() override;

	void init(SDL_Renderer *p_renderer, int p_msaa, int p_shadow_size) override;
	void finish() override;
	bool is_available() const override;
	bool is_gles() const override { return false; }
	bool is_modern() const override { return true; }
	String get_backend_name() const override { return "gl45"; }
	String get_driver_info() const override;

	RID texture_create(int p_width, int p_height, const uint8_t *p_rgba, bool p_linear, bool p_repeat, bool p_srgb) override;

	RID mesh_create() override;
	void mesh_set_data(RID p_mesh, const std::vector<RenderingServer3D::Vertex> &p_vertices, const std::vector<uint32_t> &p_indices, RenderingServer3D::Primitive p_primitive) override;
	AABB mesh_get_aabb(RID p_mesh) const override;

	RID material_create() override;
	void material_set_data(RID p_material, const RenderingServer3D::MaterialData &p_data) override;

	RID scenario_create() override;
	void scenario_set_environment(RID p_scenario, const RenderingServer3D::EnvironmentData &p_environment) override;
	void scenario_clear_environment(RID p_scenario) override;

	RID instance_create(RID p_scenario) override;
	void instance_set_mesh(RID p_instance, RID p_mesh) override;
	void instance_set_material(RID p_instance, RID p_material) override;
	void instance_set_transform(RID p_instance, const Transform3D &p_transform) override;
	void instance_set_visible(RID p_instance, bool p_visible) override;
	void instance_set_cast_shadows(RID p_instance, bool p_enabled) override;

	RID light_create(RID p_scenario) override;
	void light_set_data(RID p_light, const RenderingServer3D::LightData &p_data) override;
	void light_set_transform(RID p_light, const Transform3D &p_transform) override;
	void light_set_visible(RID p_light, bool p_visible) override;

	RID viewport_create(int p_width, int p_height) override;
	void viewport_set_size(RID p_viewport, int p_width, int p_height) override;
	Size2 viewport_get_size(RID p_viewport) const override;
	RID viewport_get_texture(RID p_viewport) const override;
	void render(RID p_viewport, RID p_scenario, const RenderingServer3D::CameraData &p_camera, const RenderingServer3D::RenderExtras &p_extras) override;

	void free_rid(RID p_rid) override;

	void set_shadow_distance(float p_distance) override;
	void reset_stats() override;
	int get_stat_draw_calls() const override;
	int get_stat_triangles() const override;
};
