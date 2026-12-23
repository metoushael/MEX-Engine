#include "gl_api_45.h"

#include <SDL.h>

namespace GL45 {

void(MEX_GL45_API *GenVertexArrays)(GLsizei, GLuint *) = nullptr;
void(MEX_GL45_API *DeleteVertexArrays)(GLsizei, const GLuint *) = nullptr;
void(MEX_GL45_API *BindVertexArray)(GLuint) = nullptr;
void(MEX_GL45_API *Uniform1iv)(GLint, GLsizei, const GLint *) = nullptr;
void(MEX_GL45_API *Uniform1fv)(GLint, GLsizei, const GLfloat *) = nullptr;
void(MEX_GL45_API *Uniform3fv)(GLint, GLsizei, const GLfloat *) = nullptr;
void(MEX_GL45_API *TexImage2DMultisample)(GLenum, GLsizei, GLenum, GLsizei, GLsizei, GLboolean) = nullptr;
void(MEX_GL45_API *DrawBuffers)(GLsizei, const GLenum *) = nullptr;

static bool g_loaded = false;

template <typename T>
static bool load_fn(T &r_fn, const char *p_name) {
	r_fn = reinterpret_cast<T>(SDL_GL_GetProcAddress(p_name));
	return r_fn != nullptr;
}

bool load(int &r_major, int &r_minor) {
	r_major = 0;
	r_minor = 0;
	g_loaded = false;

	if (gl::load() != nullptr) {
		return false;
	}
	gl::GetIntegerv(kMajorVersion, &r_major);
	gl::GetIntegerv(kMinorVersion, &r_minor);
	if (gl::GetError() != 0) {
		r_major = 2;
		r_minor = 1;
		return false;
	}

	bool ok = true;
	ok &= load_fn(GenVertexArrays, "glGenVertexArrays");
	ok &= load_fn(DeleteVertexArrays, "glDeleteVertexArrays");
	ok &= load_fn(BindVertexArray, "glBindVertexArray");
	ok &= load_fn(Uniform1iv, "glUniform1iv");
	ok &= load_fn(Uniform1fv, "glUniform1fv");
	ok &= load_fn(Uniform3fv, "glUniform3fv");
	ok &= load_fn(DrawBuffers, "glDrawBuffers");
	ok &= gl::UniformMatrix3fv != nullptr;
	ok &= gl::GenerateMipmap != nullptr;
	ok &= gl::FramebufferTexture2D != nullptr;
	ok &= gl::GenFramebuffers != nullptr;
	ok &= gl::DeleteFramebuffers != nullptr;
	ok &= gl::BindFramebuffer != nullptr;
	ok &= gl::CheckFramebufferStatus != nullptr;

	// Optionnel (utilisé si présent)
	load_fn(TexImage2DMultisample, "glTexImage2DMultisample");

	g_loaded = ok && (r_major > 4 || (r_major == 4 && r_minor >= 5));
	return g_loaded;
}

bool is_loaded() {
	return g_loaded;
}

} // namespace GL45
