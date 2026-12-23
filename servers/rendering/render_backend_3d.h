// Interface interne des backends de rendu 3D (Legacy OpenGL 2.1/GLES2 et GL 4.5 PBR).
#pragma once

#include "servers/rendering_server_3d.h"

class RenderBackend3D {
public:
	virtual ~RenderBackend3D() = default;

	virtual void init(SDL_Renderer *p_renderer, int p_msaa, int p_shadow_size) = 0;
	virtual void finish() = 0;
	virtual bool is_available() const = 0;
	virtual bool is_gles() const = 0;
	virtual bool is_modern() const = 0;
	virtual String get_backend_name() const = 0;
	virtual String get_driver_info() const = 0;

	virtual RID texture_create(int p_width, int p_height, const uint8_t *p_rgba, bool p_linear, bool p_repeat, bool p_srgb) = 0;

	virtual RID mesh_create() = 0;
	virtual void mesh_set_data(RID p_mesh, const std::vector<RenderingServer3D::Vertex> &p_vertices, const std::vector<uint32_t> &p_indices, RenderingServer3D::Primitive p_primitive) = 0;
	virtual AABB mesh_get_aabb(RID p_mesh) const = 0;

	virtual RID material_create() = 0;
	virtual void material_set_data(RID p_material, const RenderingServer3D::MaterialData &p_data) = 0;

	virtual RID scenario_create() = 0;
	virtual void scenario_set_environment(RID p_scenario, const RenderingServer3D::EnvironmentData &p_environment) = 0;
	virtual void scenario_clear_environment(RID p_scenario) = 0;

	virtual RID instance_create(RID p_scenario) = 0;
	virtual void instance_set_mesh(RID p_instance, RID p_mesh) = 0;
	virtual void instance_set_material(RID p_instance, RID p_material) = 0;
	virtual void instance_set_transform(RID p_instance, const Transform3D &p_transform) = 0;
	virtual void instance_set_visible(RID p_instance, bool p_visible) = 0;
	virtual void instance_set_cast_shadows(RID p_instance, bool p_enabled) = 0;

	virtual RID light_create(RID p_scenario) = 0;
	virtual void light_set_data(RID p_light, const RenderingServer3D::LightData &p_data) = 0;
	virtual void light_set_transform(RID p_light, const Transform3D &p_transform) = 0;
	virtual void light_set_visible(RID p_light, bool p_visible) = 0;

	virtual RID viewport_create(int p_width, int p_height) = 0;
	virtual void viewport_set_size(RID p_viewport, int p_width, int p_height) = 0;
	virtual Size2 viewport_get_size(RID p_viewport) const = 0;
	virtual RID viewport_get_texture(RID p_viewport) const = 0;
	virtual void render(RID p_viewport, RID p_scenario, const RenderingServer3D::CameraData &p_camera, const RenderingServer3D::RenderExtras &p_extras) = 0;

	virtual void free_rid(RID p_rid) = 0;

	virtual void set_shadow_distance(float p_distance) = 0;
	virtual void reset_stats() = 0;
	virtual int get_stat_draw_calls() const = 0;
	virtual int get_stat_triangles() const = 0;
};
