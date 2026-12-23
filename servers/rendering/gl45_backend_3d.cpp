#include "gl45_backend_3d.h"

#include "core/math/srgb.h"
#include "embedded_shaders.h"
#include "servers/rendering/gl_api_45.h"

#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>

namespace {

using gl::GLboolean;
using gl::GLenum;
using gl::GLfloat;
using gl::GLint;
using gl::GLsizei;
using gl::GLsizeiptr;
using gl::GLuint;

constexpr GLenum GL_VERTEX_SHADER = 0x8B31;
constexpr GLenum GL_FRAGMENT_SHADER = 0x8B30;
constexpr GLenum GL_COMPILE_STATUS = 0x8B81;
constexpr GLenum GL_LINK_STATUS = 0x8B82;
constexpr GLenum GL_TEXTURE_MIN_FILTER = 0x2801;
constexpr GLenum GL_TEXTURE_MAG_FILTER = 0x2800;
constexpr GLenum GL_TEXTURE_WRAP_S = 0x2802;
constexpr GLenum GL_TEXTURE_WRAP_T = 0x2803;
constexpr GLint GL_LINEAR = 0x2601;
constexpr GLint GL_NEAREST = 0x2600;
constexpr GLint GL_REPEAT = 0x2901;
constexpr GLboolean GL_FALSE = 0;
constexpr GLenum GL_NONE = 0;
constexpr GLenum GL_RENDERER = 0x1F01;
constexpr gl::GLbitfield GL_COLOR_BUFFER_BIT = 0x00004000;
constexpr gl::GLbitfield GL_DEPTH_BUFFER_BIT = 0x00000100;

constexpr int kMaxLights = 16;

struct GPUVertex {
	float px, py, pz;
	float nx, ny, nz;
	float u, v;
	float r, g, b, a;
	float tx, ty, tz, tw;
};

struct LineVertex {
	float x, y, z;
	float r, g, b, a;
};

struct Mat4 {
	float m[16];
	static Mat4 from_projection(const Projection &p) {
		Mat4 out;
		std::memcpy(out.m, p.m, sizeof(out.m));
		return out;
	}
	static Mat4 from_transform(const Transform3D &t) {
		Mat4 out;
		out.m[0] = static_cast<float>(t.basis.rows[0].x);
		out.m[1] = static_cast<float>(t.basis.rows[1].x);
		out.m[2] = static_cast<float>(t.basis.rows[2].x);
		out.m[3] = 0.0f;
		out.m[4] = static_cast<float>(t.basis.rows[0].y);
		out.m[5] = static_cast<float>(t.basis.rows[1].y);
		out.m[6] = static_cast<float>(t.basis.rows[2].y);
		out.m[7] = 0.0f;
		out.m[8] = static_cast<float>(t.basis.rows[0].z);
		out.m[9] = static_cast<float>(t.basis.rows[1].z);
		out.m[10] = static_cast<float>(t.basis.rows[2].z);
		out.m[11] = 0.0f;
		out.m[12] = static_cast<float>(t.origin.x);
		out.m[13] = static_cast<float>(t.origin.y);
		out.m[14] = static_cast<float>(t.origin.z);
		out.m[15] = 1.0f;
		return out;
	}
};

static Mat4 mul_mat4(const Mat4 &a, const Mat4 &b) {
	Mat4 r;
	for (int c = 0; c < 4; c++) {
		for (int row = 0; row < 4; row++) {
			float sum = 0.0f;
			for (int k = 0; k < 4; k++) {
				sum += a.m[k * 4 + row] * b.m[c * 4 + k];
			}
			r.m[c * 4 + row] = sum;
		}
	}
	return r;
}

static void normal_matrix_from_transform(const Transform3D &t, float out[9]) {
	Basis b = t.basis.inverse().transposed();
	out[0] = static_cast<float>(b.rows[0].x);
	out[1] = static_cast<float>(b.rows[1].x);
	out[2] = static_cast<float>(b.rows[2].x);
	out[3] = static_cast<float>(b.rows[0].y);
	out[4] = static_cast<float>(b.rows[1].y);
	out[5] = static_cast<float>(b.rows[2].y);
	out[6] = static_cast<float>(b.rows[0].z);
	out[7] = static_cast<float>(b.rows[1].z);
	out[8] = static_cast<float>(b.rows[2].z);
}

static GLuint compile_shader(GLenum p_type, const char *p_src, const char *p_label) {
	GLuint sh = gl::CreateShader(p_type);
	gl::ShaderSource(sh, 1, &p_src, nullptr);
	gl::CompileShader(sh);
	GLint ok = 0;
	gl::GetShaderiv(sh, GL_COMPILE_STATUS, &ok);
	if (!ok) {
		char log[2048];
		gl::GetShaderInfoLog(sh, sizeof(log), nullptr, log);
		print_error(String("Erreur compilation shader GL 4.5 (") + p_label + ") : " + log);
		gl::DeleteShader(sh);
		return 0;
	}
	return sh;
}

static GLuint link_program(const char *p_vs, const char *p_fs, const char *p_label) {
	GLuint vs = compile_shader(GL_VERTEX_SHADER, p_vs, p_label);
	GLuint fs = compile_shader(GL_FRAGMENT_SHADER, p_fs, p_label);
	if (!vs || !fs) {
		if (vs) {
			gl::DeleteShader(vs);
		}
		if (fs) {
			gl::DeleteShader(fs);
		}
		return 0;
	}
	GLuint prog = gl::CreateProgram();
	gl::AttachShader(prog, vs);
	gl::AttachShader(prog, fs);
	gl::LinkProgram(prog);
	gl::DeleteShader(vs);
	gl::DeleteShader(fs);
	GLint ok = 0;
	gl::GetProgramiv(prog, GL_LINK_STATUS, &ok);
	if (!ok) {
		char log[2048];
		gl::GetProgramInfoLog(prog, sizeof(log), nullptr, log);
		print_error(String("Erreur linkage programme GL 4.5 (") + p_label + ") : " + log);
		gl::DeleteProgram(prog);
		return 0;
	}
	return prog;
}

struct TextureEntry {
	GLuint id = 0;
};

struct MeshEntry {
	GLuint vao = 0;
	GLuint vbo = 0;
	GLuint ebo = 0;
	GLsizei index_count = 0;
	RenderingServer3D::Primitive primitive = RenderingServer3D::PRIMITIVE_TRIANGLES;
	AABB aabb;
};

struct MaterialEntry {
	RenderingServer3D::MaterialData data;
};

struct InstanceEntry {
	RID scenario;
	RID mesh;
	RID material;
	Transform3D transform;
	bool visible = true;
	bool cast_shadows = true;
};

struct LightEntry {
	RID scenario;
	RenderingServer3D::LightData data;
	Transform3D transform;
	bool visible = true;
};

struct ScenarioEntry {
	bool has_environment = false;
	RenderingServer3D::EnvironmentData environment;
	std::vector<RID> instances;
	std::vector<RID> lights;
};

struct ViewportEntry {
	int width = 1;
	int height = 1;
	GLuint hdr_fbo = 0;
	GLuint hdr_color = 0;
	GLuint hdr_depth = 0;
	GLuint out_fbo = 0;
	GLuint out_color = 0;
	RID texture_2d;
};

} // namespace

struct GL45Backend3D::Impl {
	SDL_Renderer *renderer = nullptr;
	bool available = false;
	int major = 0;
	int minor = 0;
	int shadow_size = 2048;
	float shadow_distance = 40.0f;
	String driver_info;

	GLuint pbr_prog = 0;
	GLuint shadow_prog = 0;
	GLuint sky_prog = 0;
	GLuint tonemap_prog = 0;
	GLuint lines_prog = 0;

	GLuint empty_vao = 0;
	GLuint lines_vao = 0;
	GLuint lines_vbo = 0;

	GLuint shadow_fbo = 0;
	GLuint shadow_tex = 0;

	uint64_t next_id = 1;
	std::map<uint64_t, TextureEntry> textures;
	std::map<uint64_t, MeshEntry> meshes;
	std::map<uint64_t, MaterialEntry> materials;
	std::map<uint64_t, ScenarioEntry> scenarios;
	std::map<uint64_t, InstanceEntry> instances;
	std::map<uint64_t, LightEntry> lights;
	std::map<uint64_t, ViewportEntry> viewports;

	int stat_draw_calls = 0;
	int stat_triangles = 0;

	RID alloc_rid() { return RID(next_id++); }

	void destroy_viewport_gl(ViewportEntry &v) {
		if (v.hdr_fbo) {
			gl::DeleteFramebuffers(1, &v.hdr_fbo);
			v.hdr_fbo = 0;
		}
		if (v.hdr_color) {
			gl::DeleteTextures(1, &v.hdr_color);
			v.hdr_color = 0;
		}
		if (v.hdr_depth) {
			gl::DeleteTextures(1, &v.hdr_depth);
			v.hdr_depth = 0;
		}
		if (v.out_fbo) {
			gl::DeleteFramebuffers(1, &v.out_fbo);
			v.out_fbo = 0;
		}
		if (v.texture_2d.is_valid()) {
			if (RenderingServer::get_singleton()) {
				RenderingServer::get_singleton()->free_rid(v.texture_2d);
			}
			v.texture_2d = RID();
			v.out_color = 0; // propriété de la SDL_Texture
		} else if (v.out_color) {
			gl::DeleteTextures(1, &v.out_color);
			v.out_color = 0;
		}
	}

	bool create_viewport_gl(ViewportEntry &v) {
		destroy_viewport_gl(v);
		v.width = std::max(1, v.width);
		v.height = std::max(1, v.height);

		// Cible HDR RGBA16F + profondeur 24 bits.
		gl::GenTextures(1, &v.hdr_color);
		gl::BindTexture(GL45::kTexture2D, v.hdr_color);
		gl::TexImage2D(GL45::kTexture2D, 0, GL45::kRGBA16F, v.width, v.height, 0, GL45::kRGBA, GL45::kHalfFloat, nullptr);
		gl::TexParameteri(GL45::kTexture2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		gl::TexParameteri(GL45::kTexture2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		gl::TexParameteri(GL45::kTexture2D, GL_TEXTURE_WRAP_S, GL45::kClampToEdge);
		gl::TexParameteri(GL45::kTexture2D, GL_TEXTURE_WRAP_T, GL45::kClampToEdge);

		gl::GenTextures(1, &v.hdr_depth);
		gl::BindTexture(GL45::kTexture2D, v.hdr_depth);
		gl::TexImage2D(GL45::kTexture2D, 0, GL45::kDepthComponent24, v.width, v.height, 0, GL45::kDepthComponent, GL45::kUnsignedInt, nullptr);
		gl::TexParameteri(GL45::kTexture2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		gl::TexParameteri(GL45::kTexture2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

		gl::GenFramebuffers(1, &v.hdr_fbo);
		gl::BindFramebuffer(GL45::kFramebuffer, v.hdr_fbo);
		gl::FramebufferTexture2D(GL45::kFramebuffer, GL45::kColorAttachment0, GL45::kTexture2D, v.hdr_color, 0);
		gl::FramebufferTexture2D(GL45::kFramebuffer, GL45::kDepthAttachment, GL45::kTexture2D, v.hdr_depth, 0);
		const bool hdr_ok = gl::CheckFramebufferStatus(GL45::kFramebuffer) == GL45::kFramebufferComplete;

		// Cible LDR RGBA8 liée à la texture 2D SDL pour la composition à l'écran.
		constexpr GLenum kTextureBinding2D = 0x8069;
		RenderingServer *rs = RenderingServer::get_singleton();
		if (rs && renderer) {
			v.texture_2d = rs->texture_create_target(v.width, v.height);
			if (v.texture_2d.is_valid()) {
				SDL_Texture *native = rs->texture_get_native(v.texture_2d);
				SDL_RenderFlush(renderer);
				GLint bound = 0;
				if (native && SDL_GL_BindTexture(native, nullptr, nullptr) == 0) {
					gl::GetIntegerv(kTextureBinding2D, &bound);
					SDL_GL_UnbindTexture(native);
				}
				if (bound > 0) {
					v.out_color = static_cast<GLuint>(bound);
				} else {
					rs->free_rid(v.texture_2d);
					v.texture_2d = RID();
				}
			}
		}
		if (!v.out_color) {
			gl::GenTextures(1, &v.out_color);
			gl::BindTexture(GL45::kTexture2D, v.out_color);
			gl::TexImage2D(GL45::kTexture2D, 0, GL45::kRGBA, v.width, v.height, 0, GL45::kRGBA, GL45::kUnsignedByte, nullptr);
			gl::TexParameteri(GL45::kTexture2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
			gl::TexParameteri(GL45::kTexture2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
			gl::TexParameteri(GL45::kTexture2D, GL_TEXTURE_WRAP_S, GL45::kClampToEdge);
			gl::TexParameteri(GL45::kTexture2D, GL_TEXTURE_WRAP_T, GL45::kClampToEdge);
		}

		gl::GenFramebuffers(1, &v.out_fbo);
		gl::BindFramebuffer(GL45::kFramebuffer, v.out_fbo);
		gl::FramebufferTexture2D(GL45::kFramebuffer, GL45::kColorAttachment0, GL45::kTexture2D, v.out_color, 0);
		const bool out_ok = gl::CheckFramebufferStatus(GL45::kFramebuffer) == GL45::kFramebufferComplete;

		gl::BindFramebuffer(GL45::kFramebuffer, 0);
		return hdr_ok && out_ok;
	}

	void draw_lines(const std::vector<RenderingServer3D::Line> *p_lines, const Mat4 &p_vp, bool p_depth_test) {
		if (!p_lines || p_lines->empty() || !lines_prog) {
			return;
		}
		std::vector<LineVertex> verts;
		verts.reserve(p_lines->size() * 2);
		for (const auto &ln : *p_lines) {
			verts.push_back({ (float)ln.from.x, (float)ln.from.y, (float)ln.from.z, ln.color.r, ln.color.g, ln.color.b, ln.color.a });
			verts.push_back({ (float)ln.to.x, (float)ln.to.y, (float)ln.to.z, ln.color.r, ln.color.g, ln.color.b, ln.color.a });
		}
		if (p_depth_test) {
			gl::Enable(GL45::kDepthTest);
		} else {
			gl::Disable(GL45::kDepthTest);
		}
		gl::Enable(GL45::kBlend);
		gl::BlendFunc(GL45::kSrcAlpha, GL45::kOneMinusSrcAlpha);
		gl::UseProgram(lines_prog);
		gl::UniformMatrix4fv(gl::GetUniformLocation(lines_prog, "u_view_proj"), 1, GL_FALSE, p_vp.m);
		GL45::BindVertexArray(lines_vao);
		gl::BindBuffer(GL45::kArrayBuffer, lines_vbo);
		gl::BufferData(GL45::kArrayBuffer, static_cast<GLsizeiptr>(verts.size() * sizeof(LineVertex)), verts.data(), GL45::kDynamicDraw);
		gl::DrawArrays(GL45::kLines, 0, static_cast<GLsizei>(verts.size()));
		stat_draw_calls++;
	}
};

GL45Backend3D::GL45Backend3D() : impl(new Impl()) {}

GL45Backend3D::~GL45Backend3D() {
	finish();
	delete impl;
}

void GL45Backend3D::init(SDL_Renderer *p_renderer, int /*p_msaa*/, int p_shadow_size) {
	impl->renderer = p_renderer;
	impl->shadow_size = std::max(256, p_shadow_size);
	impl->available = false;

	if (!GL45::load(impl->major, impl->minor)) {
		return;
	}

	impl->pbr_prog = link_program(EmbeddedShaders::pbr_vert_glsl, EmbeddedShaders::pbr_frag_glsl, "pbr");
	impl->shadow_prog = link_program(EmbeddedShaders::shadow_vert_glsl, EmbeddedShaders::shadow_frag_glsl, "shadow");
	impl->sky_prog = link_program(EmbeddedShaders::sky_vert_glsl, EmbeddedShaders::sky_frag_glsl, "sky");
	impl->tonemap_prog = link_program(EmbeddedShaders::tonemap_vert_glsl, EmbeddedShaders::tonemap_frag_glsl, "tonemap");
	impl->lines_prog = link_program(EmbeddedShaders::lines_vert_glsl, EmbeddedShaders::lines_frag_glsl, "lines");

	if (!impl->pbr_prog || !impl->shadow_prog || !impl->sky_prog || !impl->tonemap_prog || !impl->lines_prog) {
		finish();
		return;
	}

	GL45::GenVertexArrays(1, &impl->empty_vao);
	GL45::GenVertexArrays(1, &impl->lines_vao);
	gl::GenBuffers(1, &impl->lines_vbo);
	GL45::BindVertexArray(impl->lines_vao);
	gl::BindBuffer(GL45::kArrayBuffer, impl->lines_vbo);
	gl::EnableVertexAttribArray(0);
	gl::VertexAttribPointer(0, 3, GL45::kFloat, GL_FALSE, sizeof(LineVertex), reinterpret_cast<void *>(0));
	gl::EnableVertexAttribArray(1);
	gl::VertexAttribPointer(1, 4, GL45::kFloat, GL_FALSE, sizeof(LineVertex), reinterpret_cast<void *>(offsetof(LineVertex, r)));
	GL45::BindVertexArray(0);

	// Shadow map directionnelle.
	gl::GenTextures(1, &impl->shadow_tex);
	gl::BindTexture(GL45::kTexture2D, impl->shadow_tex);
	gl::TexImage2D(GL45::kTexture2D, 0, GL45::kDepthComponent24, impl->shadow_size, impl->shadow_size, 0, GL45::kDepthComponent, GL45::kUnsignedInt, nullptr);
	gl::TexParameteri(GL45::kTexture2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	gl::TexParameteri(GL45::kTexture2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	gl::TexParameteri(GL45::kTexture2D, GL_TEXTURE_WRAP_S, GL45::kClampToEdge);
	gl::TexParameteri(GL45::kTexture2D, GL_TEXTURE_WRAP_T, GL45::kClampToEdge);
	gl::TexParameteri(GL45::kTexture2D, GL45::kTextureCompareMode, GL45::kCompareRefToTexture);
	gl::TexParameteri(GL45::kTexture2D, GL45::kTextureCompareFunc, GL45::kLequal);

	gl::GenFramebuffers(1, &impl->shadow_fbo);
	gl::BindFramebuffer(GL45::kFramebuffer, impl->shadow_fbo);
	gl::FramebufferTexture2D(GL45::kFramebuffer, GL45::kDepthAttachment, GL45::kTexture2D, impl->shadow_tex, 0);
	const GLenum none = GL_NONE;
	GL45::DrawBuffers(1, &none);
	gl::BindFramebuffer(GL45::kFramebuffer, 0);

	const char *renderer_str = reinterpret_cast<const char *>(gl::GetString(GL_RENDERER));
	impl->driver_info = String("OpenGL ") + std::to_string(impl->major) + "." + std::to_string(impl->minor) + " PBR (GL45) — " + (renderer_str ? renderer_str : "");
	impl->available = true;
}

void GL45Backend3D::finish() {
	for (auto &kv : impl->viewports) {
		impl->destroy_viewport_gl(kv.second);
	}
	impl->viewports.clear();
	for (auto &kv : impl->meshes) {
		if (kv.second.vao) {
			GL45::DeleteVertexArrays(1, &kv.second.vao);
		}
		if (kv.second.vbo) {
			gl::DeleteBuffers(1, &kv.second.vbo);
		}
		if (kv.second.ebo) {
			gl::DeleteBuffers(1, &kv.second.ebo);
		}
	}
	impl->meshes.clear();
	for (auto &kv : impl->textures) {
		if (kv.second.id) {
			gl::DeleteTextures(1, &kv.second.id);
		}
	}
	impl->textures.clear();
	impl->materials.clear();
	impl->instances.clear();
	impl->lights.clear();
	impl->scenarios.clear();

	if (impl->shadow_fbo) {
		gl::DeleteFramebuffers(1, &impl->shadow_fbo);
		impl->shadow_fbo = 0;
	}
	if (impl->shadow_tex) {
		gl::DeleteTextures(1, &impl->shadow_tex);
		impl->shadow_tex = 0;
	}
	if (impl->lines_vao) {
		GL45::DeleteVertexArrays(1, &impl->lines_vao);
		impl->lines_vao = 0;
	}
	if (impl->lines_vbo) {
		gl::DeleteBuffers(1, &impl->lines_vbo);
		impl->lines_vbo = 0;
	}
	if (impl->empty_vao) {
		GL45::DeleteVertexArrays(1, &impl->empty_vao);
		impl->empty_vao = 0;
	}
	for (GLuint *p : { &impl->pbr_prog, &impl->shadow_prog, &impl->sky_prog, &impl->tonemap_prog, &impl->lines_prog }) {
		if (*p) {
			gl::DeleteProgram(*p);
			*p = 0;
		}
	}
	impl->available = false;
}

bool GL45Backend3D::is_available() const { return impl->available; }
String GL45Backend3D::get_driver_info() const { return impl->driver_info; }

RID GL45Backend3D::texture_create(int p_width, int p_height, const uint8_t *p_rgba, bool p_linear, bool p_repeat, bool p_srgb) {
	if (!impl->available || p_width <= 0 || p_height <= 0 || !p_rgba) {
		return RID();
	}
	GLuint tex = 0;
	gl::GenTextures(1, &tex);
	gl::BindTexture(GL45::kTexture2D, tex);
	const GLenum internal_fmt = p_srgb ? GL45::kSRGB8Alpha8 : GL45::kRGBA;
	gl::TexImage2D(GL45::kTexture2D, 0, internal_fmt, p_width, p_height, 0, GL45::kRGBA, GL45::kUnsignedByte, p_rgba);
	gl::GenerateMipmap(GL45::kTexture2D);
	gl::TexParameteri(GL45::kTexture2D, GL_TEXTURE_MIN_FILTER, p_linear ? GL45::kLinearMipmapLinear : GL_NEAREST);
	gl::TexParameteri(GL45::kTexture2D, GL_TEXTURE_MAG_FILTER, p_linear ? GL_LINEAR : GL_NEAREST);
	gl::TexParameteri(GL45::kTexture2D, GL_TEXTURE_WRAP_S, p_repeat ? GL_REPEAT : GL45::kClampToEdge);
	gl::TexParameteri(GL45::kTexture2D, GL_TEXTURE_WRAP_T, p_repeat ? GL_REPEAT : GL45::kClampToEdge);
	gl::BindTexture(GL45::kTexture2D, 0);

	RID rid = impl->alloc_rid();
	impl->textures[rid.id] = { tex };
	return rid;
}

RID GL45Backend3D::mesh_create() {
	RID rid = impl->alloc_rid();
	impl->meshes[rid.id] = MeshEntry();
	return rid;
}

void GL45Backend3D::mesh_set_data(RID p_mesh, const std::vector<RenderingServer3D::Vertex> &p_vertices, const std::vector<uint32_t> &p_indices, RenderingServer3D::Primitive p_primitive) {
	auto it = impl->meshes.find(p_mesh.id);
	if (it == impl->meshes.end() || !impl->available) {
		return;
	}
	MeshEntry &m = it->second;
	m.primitive = p_primitive;
	m.index_count = static_cast<GLsizei>(p_indices.size());
	m.aabb = AABB();
	if (!p_vertices.empty()) {
		m.aabb = AABB(p_vertices[0].position, Vector3());
		for (const auto &v : p_vertices) {
			m.aabb.expand_to(v.position);
		}
	}
	if (!m.vao) {
		GL45::GenVertexArrays(1, &m.vao);
		gl::GenBuffers(1, &m.vbo);
		gl::GenBuffers(1, &m.ebo);
	}
	std::vector<GPUVertex> gpu(p_vertices.size());
	for (size_t i = 0; i < p_vertices.size(); i++) {
		const auto &v = p_vertices[i];
		gpu[i] = {
			(float)v.position.x, (float)v.position.y, (float)v.position.z,
			(float)v.normal.x, (float)v.normal.y, (float)v.normal.z,
			(float)v.uv.x, (float)v.uv.y,
			v.color.r, v.color.g, v.color.b, v.color.a,
			(float)v.tangent.x, (float)v.tangent.y, (float)v.tangent.z, v.tangent_sign
		};
	}
	GL45::BindVertexArray(m.vao);
	gl::BindBuffer(GL45::kArrayBuffer, m.vbo);
	gl::BufferData(GL45::kArrayBuffer, static_cast<GLsizeiptr>(gpu.size() * sizeof(GPUVertex)), gpu.data(), GL45::kStaticDraw);
	gl::BindBuffer(GL45::kElementArrayBuffer, m.ebo);
	gl::BufferData(GL45::kElementArrayBuffer, static_cast<GLsizeiptr>(p_indices.size() * sizeof(uint32_t)), p_indices.data(), GL45::kStaticDraw);
	gl::EnableVertexAttribArray(0);
	gl::VertexAttribPointer(0, 3, GL45::kFloat, GL_FALSE, sizeof(GPUVertex), reinterpret_cast<void *>(offsetof(GPUVertex, px)));
	gl::EnableVertexAttribArray(1);
	gl::VertexAttribPointer(1, 3, GL45::kFloat, GL_FALSE, sizeof(GPUVertex), reinterpret_cast<void *>(offsetof(GPUVertex, nx)));
	gl::EnableVertexAttribArray(2);
	gl::VertexAttribPointer(2, 2, GL45::kFloat, GL_FALSE, sizeof(GPUVertex), reinterpret_cast<void *>(offsetof(GPUVertex, u)));
	gl::EnableVertexAttribArray(3);
	gl::VertexAttribPointer(3, 4, GL45::kFloat, GL_FALSE, sizeof(GPUVertex), reinterpret_cast<void *>(offsetof(GPUVertex, r)));
	gl::EnableVertexAttribArray(4);
	gl::VertexAttribPointer(4, 4, GL45::kFloat, GL_FALSE, sizeof(GPUVertex), reinterpret_cast<void *>(offsetof(GPUVertex, tx)));
	GL45::BindVertexArray(0);
}

AABB GL45Backend3D::mesh_get_aabb(RID p_mesh) const {
	auto it = impl->meshes.find(p_mesh.id);
	return it != impl->meshes.end() ? it->second.aabb : AABB();
}

RID GL45Backend3D::material_create() {
	RID rid = impl->alloc_rid();
	impl->materials[rid.id] = MaterialEntry();
	return rid;
}

void GL45Backend3D::material_set_data(RID p_material, const RenderingServer3D::MaterialData &p_data) {
	auto it = impl->materials.find(p_material.id);
	if (it != impl->materials.end()) {
		it->second.data = p_data;
	}
}

RID GL45Backend3D::scenario_create() {
	RID rid = impl->alloc_rid();
	impl->scenarios[rid.id] = ScenarioEntry();
	return rid;
}

void GL45Backend3D::scenario_set_environment(RID p_scenario, const RenderingServer3D::EnvironmentData &p_environment) {
	auto it = impl->scenarios.find(p_scenario.id);
	if (it != impl->scenarios.end()) {
		it->second.has_environment = true;
		it->second.environment = p_environment;
	}
}

void GL45Backend3D::scenario_clear_environment(RID p_scenario) {
	auto it = impl->scenarios.find(p_scenario.id);
	if (it != impl->scenarios.end()) {
		it->second.has_environment = false;
	}
}

RID GL45Backend3D::instance_create(RID p_scenario) {
	RID rid = impl->alloc_rid();
	InstanceEntry e;
	e.scenario = p_scenario;
	impl->instances[rid.id] = e;
	auto sc = impl->scenarios.find(p_scenario.id);
	if (sc != impl->scenarios.end()) {
		sc->second.instances.push_back(rid);
	}
	return rid;
}

void GL45Backend3D::instance_set_mesh(RID p_instance, RID p_mesh) {
	auto it = impl->instances.find(p_instance.id);
	if (it != impl->instances.end()) {
		it->second.mesh = p_mesh;
	}
}

void GL45Backend3D::instance_set_material(RID p_instance, RID p_material) {
	auto it = impl->instances.find(p_instance.id);
	if (it != impl->instances.end()) {
		it->second.material = p_material;
	}
}

void GL45Backend3D::instance_set_transform(RID p_instance, const Transform3D &p_transform) {
	auto it = impl->instances.find(p_instance.id);
	if (it != impl->instances.end()) {
		it->second.transform = p_transform;
	}
}

void GL45Backend3D::instance_set_visible(RID p_instance, bool p_visible) {
	auto it = impl->instances.find(p_instance.id);
	if (it != impl->instances.end()) {
		it->second.visible = p_visible;
	}
}

void GL45Backend3D::instance_set_cast_shadows(RID p_instance, bool p_enabled) {
	auto it = impl->instances.find(p_instance.id);
	if (it != impl->instances.end()) {
		it->second.cast_shadows = p_enabled;
	}
}

RID GL45Backend3D::light_create(RID p_scenario) {
	RID rid = impl->alloc_rid();
	LightEntry e;
	e.scenario = p_scenario;
	impl->lights[rid.id] = e;
	auto sc = impl->scenarios.find(p_scenario.id);
	if (sc != impl->scenarios.end()) {
		sc->second.lights.push_back(rid);
	}
	return rid;
}

void GL45Backend3D::light_set_data(RID p_light, const RenderingServer3D::LightData &p_data) {
	auto it = impl->lights.find(p_light.id);
	if (it != impl->lights.end()) {
		it->second.data = p_data;
	}
}

void GL45Backend3D::light_set_transform(RID p_light, const Transform3D &p_transform) {
	auto it = impl->lights.find(p_light.id);
	if (it != impl->lights.end()) {
		it->second.transform = p_transform;
	}
}

void GL45Backend3D::light_set_visible(RID p_light, bool p_visible) {
	auto it = impl->lights.find(p_light.id);
	if (it != impl->lights.end()) {
		it->second.visible = p_visible;
	}
}

RID GL45Backend3D::viewport_create(int p_width, int p_height) {
	RID rid = impl->alloc_rid();
	ViewportEntry v;
	v.width = std::max(1, p_width);
	v.height = std::max(1, p_height);
	if (impl->available) {
		impl->create_viewport_gl(v);
	}
	impl->viewports[rid.id] = v;
	return rid;
}

void GL45Backend3D::viewport_set_size(RID p_viewport, int p_width, int p_height) {
	auto it = impl->viewports.find(p_viewport.id);
	if (it == impl->viewports.end()) {
		return;
	}
	const int w = std::max(1, p_width);
	const int h = std::max(1, p_height);
	if (it->second.width == w && it->second.height == h) {
		return;
	}
	it->second.width = w;
	it->second.height = h;
	if (impl->available) {
		impl->create_viewport_gl(it->second);
	}
}

Size2 GL45Backend3D::viewport_get_size(RID p_viewport) const {
	auto it = impl->viewports.find(p_viewport.id);
	return it != impl->viewports.end() ? Size2((real_t)it->second.width, (real_t)it->second.height) : Size2();
}

RID GL45Backend3D::viewport_get_texture(RID p_viewport) const {
	auto it = impl->viewports.find(p_viewport.id);
	return it != impl->viewports.end() ? it->second.texture_2d : RID();
}

void GL45Backend3D::render(RID p_viewport, RID p_scenario, const RenderingServer3D::CameraData &p_camera, const RenderingServer3D::RenderExtras &p_extras) {
	if (!impl->available) {
		return;
	}
	auto vit = impl->viewports.find(p_viewport.id);
	auto sit = impl->scenarios.find(p_scenario.id);
	if (vit == impl->viewports.end() || sit == impl->scenarios.end()) {
		return;
	}
	reset_stats();
	ViewportEntry &vp = vit->second;
	const ScenarioEntry &sc = sit->second;
	const RenderingServer3D::EnvironmentData env = p_extras.use_environment && sc.has_environment ? sc.environment : RenderingServer3D::EnvironmentData();

	const float aspect = static_cast<float>(vp.width) / static_cast<float>(std::max(1, vp.height));
	const Mat4 proj = Mat4::from_projection(p_camera.get_projection(aspect));
	const Mat4 view = Mat4::from_transform(p_camera.transform.affine_inverse());
	const Mat4 view_proj = mul_mat4(proj, view);

	// 1) Collecte des lumières (couleurs converties sRGB -> linéaire).
	int light_count = 0;
	int l_types[kMaxLights] = {};
	float l_pos[kMaxLights * 3] = {};
	float l_dir[kMaxLights * 3] = {};
	float l_col[kMaxLights * 3] = {};
	float l_range[kMaxLights] = {};
	float l_att[kMaxLights] = {};
	float l_spot[kMaxLights] = {};
	int l_shadow[kMaxLights] = {};

	bool has_shadow = false;
	Mat4 light_vp = Mat4::from_transform(Transform3D());
	for (RID lrid : sc.lights) {
		if (light_count >= kMaxLights) {
			break;
		}
		auto lit = impl->lights.find(lrid.id);
		if (lit == impl->lights.end() || !lit->second.visible) {
			continue;
		}
		const LightEntry &le = lit->second;
		const Vector3 fwd = le.transform.basis.xform(Vector3(0, 0, -1)).normalized();
		const Vector3 lin = ColorSpace::srgb_to_linear(le.data.color, le.data.energy);
		l_types[light_count] = static_cast<int>(le.data.type);
		l_pos[light_count * 3 + 0] = static_cast<float>(le.transform.origin.x);
		l_pos[light_count * 3 + 1] = static_cast<float>(le.transform.origin.y);
		l_pos[light_count * 3 + 2] = static_cast<float>(le.transform.origin.z);
		l_dir[light_count * 3 + 0] = static_cast<float>(fwd.x);
		l_dir[light_count * 3 + 1] = static_cast<float>(fwd.y);
		l_dir[light_count * 3 + 2] = static_cast<float>(fwd.z);
		l_col[light_count * 3 + 0] = static_cast<float>(lin.x);
		l_col[light_count * 3 + 1] = static_cast<float>(lin.y);
		l_col[light_count * 3 + 2] = static_cast<float>(lin.z);
		l_range[light_count] = le.data.range;
		l_att[light_count] = le.data.attenuation;
		l_spot[light_count] = std::cos(le.data.spot_angle * 3.14159265f / 180.0f);
		l_shadow[light_count] = (le.data.type == RenderingServer3D::LIGHT_DIRECTIONAL && le.data.shadow && !has_shadow) ? 1 : 0;
		if (l_shadow[light_count]) {
			has_shadow = true;
			const float d = impl->shadow_distance;
			const Projection ortho = Projection::orthographic(-d, d, -d, d, -d * 2.0f, d * 2.0f);
			const Transform3D lv = Transform3D(le.transform.basis, p_camera.transform.origin);
			light_vp = mul_mat4(Mat4::from_projection(ortho), Mat4::from_transform(lv.affine_inverse()));
		}
		light_count++;
	}

	// 2) Passe d'ombre directionnelle.
	if (has_shadow && impl->shadow_fbo) {
		gl::BindFramebuffer(GL45::kFramebuffer, impl->shadow_fbo);
		gl::Viewport(0, 0, impl->shadow_size, impl->shadow_size);
		gl::Enable(GL45::kDepthTest);
		gl::Disable(GL45::kBlend);
		gl::Clear(GL_DEPTH_BUFFER_BIT);
		gl::UseProgram(impl->shadow_prog);
		gl::UniformMatrix4fv(gl::GetUniformLocation(impl->shadow_prog, "u_light_vp"), 1, GL_FALSE, light_vp.m);
		const GLint loc_model = gl::GetUniformLocation(impl->shadow_prog, "u_model");
		for (RID irid : sc.instances) {
			auto iit = impl->instances.find(irid.id);
			if (iit == impl->instances.end() || !iit->second.visible || !iit->second.cast_shadows) {
				continue;
			}
			auto mit = impl->meshes.find(iit->second.mesh.id);
			if (mit == impl->meshes.end() || !mit->second.vao || mit->second.index_count <= 0) {
				continue;
			}
			const Mat4 model = Mat4::from_transform(iit->second.transform);
			gl::UniformMatrix4fv(loc_model, 1, GL_FALSE, model.m);
			GL45::BindVertexArray(mit->second.vao);
			gl::DrawElements(GL45::kTriangles, mit->second.index_count, GL45::kUnsignedInt, nullptr);
		}
	}

	// 3) Passe principale HDR (RGBA16F).
	gl::BindFramebuffer(GL45::kFramebuffer, vp.hdr_fbo);
	gl::Viewport(0, 0, vp.width, vp.height);
	const Color bg_srgb = p_extras.use_environment ? env.background_color : p_extras.fallback_background;
	const Vector3 bg_lin = ColorSpace::srgb_to_linear(bg_srgb);
	gl::ClearColor(static_cast<float>(bg_lin.x), static_cast<float>(bg_lin.y), static_cast<float>(bg_lin.z), 1.0f);
	gl::Clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

	const Vector3 sky_top = ColorSpace::srgb_to_linear(env.sky_top_color);
	const Vector3 sky_hor = ColorSpace::srgb_to_linear(env.sky_horizon_color);
	const Vector3 ground = ColorSpace::srgb_to_linear(env.ground_color);
	const Vector3 amb = ColorSpace::srgb_to_linear(env.ambient_color);
	const Vector3 fog = ColorSpace::srgb_to_linear(env.fog_color);

	gl::UseProgram(impl->pbr_prog);
	gl::UniformMatrix4fv(gl::GetUniformLocation(impl->pbr_prog, "u_view_proj"), 1, GL_FALSE, view_proj.m);
	gl::UniformMatrix4fv(gl::GetUniformLocation(impl->pbr_prog, "u_light_vp"), 1, GL_FALSE, light_vp.m);
	gl::Uniform3f(gl::GetUniformLocation(impl->pbr_prog, "u_camera_pos"), (float)p_camera.transform.origin.x, (float)p_camera.transform.origin.y, (float)p_camera.transform.origin.z);
	gl::Uniform3f(gl::GetUniformLocation(impl->pbr_prog, "u_ambient_color"), (float)amb.x, (float)amb.y, (float)amb.z);
	gl::Uniform1f(gl::GetUniformLocation(impl->pbr_prog, "u_ambient_energy"), env.ambient_energy);
	gl::Uniform3f(gl::GetUniformLocation(impl->pbr_prog, "u_sky_top"), (float)sky_top.x, (float)sky_top.y, (float)sky_top.z);
	gl::Uniform3f(gl::GetUniformLocation(impl->pbr_prog, "u_sky_horizon"), (float)sky_hor.x, (float)sky_hor.y, (float)sky_hor.z);
	gl::Uniform3f(gl::GetUniformLocation(impl->pbr_prog, "u_ground_color"), (float)ground.x, (float)ground.y, (float)ground.z);
	gl::Uniform1i(gl::GetUniformLocation(impl->pbr_prog, "u_fog_enabled"), env.fog_enabled ? 1 : 0);
	gl::Uniform3f(gl::GetUniformLocation(impl->pbr_prog, "u_fog_color"), (float)fog.x, (float)fog.y, (float)fog.z);
	gl::Uniform1f(gl::GetUniformLocation(impl->pbr_prog, "u_fog_density"), env.fog_density);
	gl::Uniform1i(gl::GetUniformLocation(impl->pbr_prog, "u_shadow_enabled"), has_shadow ? 1 : 0);
	gl::Uniform2f(gl::GetUniformLocation(impl->pbr_prog, "u_shadow_texel_size"), 1.0f / impl->shadow_size, 1.0f / impl->shadow_size);
	gl::Uniform1f(gl::GetUniformLocation(impl->pbr_prog, "u_shadow_distance"), impl->shadow_distance);

	gl::Uniform1i(gl::GetUniformLocation(impl->pbr_prog, "u_light_count"), light_count);
	GL45::Uniform1iv(gl::GetUniformLocation(impl->pbr_prog, "u_light_type"), kMaxLights, l_types);
	GL45::Uniform3fv(gl::GetUniformLocation(impl->pbr_prog, "u_light_pos"), kMaxLights, l_pos);
	GL45::Uniform3fv(gl::GetUniformLocation(impl->pbr_prog, "u_light_dir"), kMaxLights, l_dir);
	GL45::Uniform3fv(gl::GetUniformLocation(impl->pbr_prog, "u_light_color"), kMaxLights, l_col);
	GL45::Uniform1fv(gl::GetUniformLocation(impl->pbr_prog, "u_light_range"), kMaxLights, l_range);
	GL45::Uniform1fv(gl::GetUniformLocation(impl->pbr_prog, "u_light_attenuation"), kMaxLights, l_att);
	GL45::Uniform1fv(gl::GetUniformLocation(impl->pbr_prog, "u_light_spot_cos"), kMaxLights, l_spot);
	GL45::Uniform1iv(gl::GetUniformLocation(impl->pbr_prog, "u_light_shadow"), kMaxLights, l_shadow);

	gl::ActiveTexture(GL45::kTexture0 + 5);
	gl::BindTexture(GL45::kTexture2D, impl->shadow_tex);

	gl::Enable(GL45::kDepthTest);
	gl::DepthFunc(GL45::kLequal);

	auto bind_tex_slot = [&](int slot, RID rid) -> int {
		auto tit = impl->textures.find(rid.id);
		gl::ActiveTexture(GL45::kTexture0 + slot);
		if (tit != impl->textures.end() && tit->second.id) {
			gl::BindTexture(GL45::kTexture2D, tit->second.id);
			return 1;
		}
		gl::BindTexture(GL45::kTexture2D, 0);
		return 0;
	};

	const RenderingServer3D::MaterialData default_mat;
	for (RID irid : sc.instances) {
		auto iit = impl->instances.find(irid.id);
		if (iit == impl->instances.end() || !iit->second.visible) {
			continue;
		}
		auto mit = impl->meshes.find(iit->second.mesh.id);
		if (mit == impl->meshes.end() || !mit->second.vao || mit->second.index_count <= 0) {
			continue;
		}
		auto matit = impl->materials.find(iit->second.material.id);
		const RenderingServer3D::MaterialData &mat = matit != impl->materials.end() ? matit->second.data : default_mat;

		const Mat4 model = Mat4::from_transform(iit->second.transform);
		float nmat[9];
		normal_matrix_from_transform(iit->second.transform, nmat);
		const Vector3 alb = ColorSpace::srgb_to_linear(mat.albedo);
		const Vector3 emi = ColorSpace::srgb_to_linear(mat.emission);

		gl::UniformMatrix4fv(gl::GetUniformLocation(impl->pbr_prog, "u_model"), 1, GL_FALSE, model.m);
		gl::UniformMatrix3fv(gl::GetUniformLocation(impl->pbr_prog, "u_normal_matrix"), 1, GL_FALSE, nmat);
		gl::Uniform4f(gl::GetUniformLocation(impl->pbr_prog, "u_albedo"), (float)alb.x, (float)alb.y, (float)alb.z, mat.albedo.a);
		gl::Uniform2f(gl::GetUniformLocation(impl->pbr_prog, "u_uv_scale"), (float)mat.uv_scale.x, (float)mat.uv_scale.y);
		gl::Uniform1f(gl::GetUniformLocation(impl->pbr_prog, "u_metallic"), mat.metallic);
		gl::Uniform1f(gl::GetUniformLocation(impl->pbr_prog, "u_roughness"), mat.roughness);
		gl::Uniform1f(gl::GetUniformLocation(impl->pbr_prog, "u_normal_scale"), mat.normal_scale);
		gl::Uniform1f(gl::GetUniformLocation(impl->pbr_prog, "u_occlusion_strength"), mat.occlusion_strength);
		gl::Uniform3f(gl::GetUniformLocation(impl->pbr_prog, "u_emission"), (float)emi.x, (float)emi.y, (float)emi.z);
		gl::Uniform1f(gl::GetUniformLocation(impl->pbr_prog, "u_emission_energy"), mat.emission_energy);
		gl::Uniform1i(gl::GetUniformLocation(impl->pbr_prog, "u_alpha_mode"), static_cast<int>(mat.alpha_mode));
		gl::Uniform1f(gl::GetUniformLocation(impl->pbr_prog, "u_alpha_scissor"), mat.alpha_scissor_threshold);
		gl::Uniform1i(gl::GetUniformLocation(impl->pbr_prog, "u_unshaded"), mat.unshaded ? 1 : 0);

		gl::Uniform1i(gl::GetUniformLocation(impl->pbr_prog, "u_has_albedo_tex"), bind_tex_slot(0, mat.albedo_texture));
		gl::Uniform1i(gl::GetUniformLocation(impl->pbr_prog, "u_has_mr_tex"), bind_tex_slot(1, mat.metallic_roughness_texture));
		gl::Uniform1i(gl::GetUniformLocation(impl->pbr_prog, "u_has_normal_tex"), bind_tex_slot(2, mat.normal_texture));
		gl::Uniform1i(gl::GetUniformLocation(impl->pbr_prog, "u_has_occlusion_tex"), bind_tex_slot(3, mat.occlusion_texture));
		gl::Uniform1i(gl::GetUniformLocation(impl->pbr_prog, "u_has_emission_tex"), bind_tex_slot(4, mat.emission_texture));

		if (mat.cull == RenderingServer3D::CULL_DISABLED) {
			gl::Disable(GL45::kCullFace);
		} else {
			gl::Enable(GL45::kCullFace);
			gl::CullFace(mat.cull == RenderingServer3D::CULL_FRONT ? GL45::kFront : GL45::kBack);
		}
		if (mat.transparent || mat.alpha_mode == RenderingServer3D::ALPHA_BLEND) {
			gl::Enable(GL45::kBlend);
			gl::BlendFunc(GL45::kSrcAlpha, GL45::kOneMinusSrcAlpha);
		} else {
			gl::Disable(GL45::kBlend);
		}

		GL45::BindVertexArray(mit->second.vao);
		gl::DrawElements(mit->second.primitive == RenderingServer3D::PRIMITIVE_LINES ? GL45::kLines : GL45::kTriangles, mit->second.index_count, GL45::kUnsignedInt, nullptr);
		impl->stat_draw_calls++;
		impl->stat_triangles += mit->second.index_count / 3;
	}

	impl->draw_lines(p_extras.lines, view_proj, true);
	impl->draw_lines(p_extras.overlay_lines, view_proj, false);

	// 4) Passe tone mapping ACES HDR -> LDR RGBA8.
	gl::BindFramebuffer(GL45::kFramebuffer, vp.out_fbo);
	gl::Viewport(0, 0, vp.width, vp.height);
	gl::Disable(GL45::kDepthTest);
	gl::Disable(GL45::kBlend);
	gl::UseProgram(impl->tonemap_prog);
	gl::ActiveTexture(GL45::kTexture0);
	gl::BindTexture(GL45::kTexture2D, vp.hdr_color);
	gl::Uniform1f(gl::GetUniformLocation(impl->tonemap_prog, "u_exposure"), 1.0f);
	GL45::BindVertexArray(impl->empty_vao);
	gl::DrawArrays(GL45::kTriangles, 0, 3);

	GL45::BindVertexArray(0);
	gl::BindFramebuffer(GL45::kFramebuffer, 0);
}

void GL45Backend3D::free_rid(RID p_rid) {
	const uint64_t id = p_rid.id;
	if (auto it = impl->textures.find(id); it != impl->textures.end()) {
		if (it->second.id) {
			gl::DeleteTextures(1, &it->second.id);
		}
		impl->textures.erase(it);
		return;
	}
	if (auto it = impl->meshes.find(id); it != impl->meshes.end()) {
		if (it->second.vao) {
			GL45::DeleteVertexArrays(1, &it->second.vao);
		}
		if (it->second.vbo) {
			gl::DeleteBuffers(1, &it->second.vbo);
		}
		if (it->second.ebo) {
			gl::DeleteBuffers(1, &it->second.ebo);
		}
		impl->meshes.erase(it);
		return;
	}
	if (impl->materials.erase(id)) {
		return;
	}
	if (impl->instances.erase(id)) {
		return;
	}
	if (impl->lights.erase(id)) {
		return;
	}
	if (impl->scenarios.erase(id)) {
		return;
	}
	if (auto it = impl->viewports.find(id); it != impl->viewports.end()) {
		impl->destroy_viewport_gl(it->second);
		impl->viewports.erase(it);
	}
}

void GL45Backend3D::set_shadow_distance(float p_distance) { impl->shadow_distance = std::max(1.0f, p_distance); }
void GL45Backend3D::reset_stats() {
	impl->stat_draw_calls = 0;
	impl->stat_triangles = 0;
}
int GL45Backend3D::get_stat_draw_calls() const { return impl->stat_draw_calls; }
int GL45Backend3D::get_stat_triangles() const { return impl->stat_triangles; }
