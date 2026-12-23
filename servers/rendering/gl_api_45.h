// Fonctions OpenGL 4.5 (et 3.x+) chargées à la demande par SDL_GL_GetProcAddress.
// Séparé de servers/gl_api.h pour préserver le chemin OpenGL 2.1 / GLES2 existant.
#pragma once

#include "servers/gl_api.h"

#ifdef _WIN32
#define MEX_GL45_API __stdcall
#else
#define MEX_GL45_API
#endif

namespace GL45 {

using GLenum = gl::GLenum;
using GLuint = gl::GLuint;
using GLint = gl::GLint;
using GLsizei = gl::GLsizei;
using GLfloat = gl::GLfloat;
using GLboolean = gl::GLboolean;
using GLbitfield = gl::GLbitfield;

// Constantes GL 3.0–4.5 absentes de servers/gl_api.h (vérifiées dans les en-têtes SDL_opengl).
constexpr GLenum kMajorVersion = 0x821B;
constexpr GLenum kMinorVersion = 0x821C;
constexpr GLenum kRGBA16F = 0x881A;
constexpr GLenum kSRGB8Alpha8 = 0x8C43;
constexpr GLenum kTextureCubeMap = 0x8513;
constexpr GLenum kTextureCubeMapSeamless = 0x884F;
constexpr GLenum kVertexArrayBinding = 0x85B5;
constexpr GLenum kReadFramebufferBinding = 0x8CAA;
constexpr GLenum kCompareRefToTexture = 0x884E;
constexpr GLenum kTextureCompareMode = 0x884C;
constexpr GLenum kTextureCompareFunc = 0x884D;
constexpr GLenum kHalfFloat = 0x140B;
constexpr GLenum kClampToEdge = 0x812F;
constexpr GLenum kClampToBorder = 0x812D;
constexpr GLenum kTextureBorderColor = 0x1004;
constexpr GLenum kLinearMipmapLinear = 0x2703;
constexpr GLenum kFramebufferSRGB = 0x8DB9;
constexpr GLenum kDepthComponent24 = 0x81A6;
constexpr GLenum kColorAttachment0 = 0x8CE0;
constexpr GLenum kDepthAttachment = 0x8D00;
constexpr GLenum kFramebuffer = 0x8D40;
constexpr GLenum kDrawFramebuffer = 0x8CA9;
constexpr GLenum kReadFramebuffer = 0x8CA8;
constexpr GLenum kFramebufferComplete = 0x8CD5;
constexpr GLenum kArrayBuffer = 0x8892;
constexpr GLenum kElementArrayBuffer = 0x8893;
constexpr GLenum kStaticDraw = 0x88E4;
constexpr GLenum kDynamicDraw = 0x88E8;
constexpr GLenum kBlend = 0x0BE2;
constexpr GLenum kSrcAlpha = 0x0302;
constexpr GLenum kOneMinusSrcAlpha = 0x0303;
constexpr GLenum kCullFace = 0x0B44;
constexpr GLenum kBack = 0x0405;
constexpr GLenum kFront = 0x0404;
constexpr GLenum kDepthTest = 0x0B71;
constexpr GLenum kLequal = 0x0203;
constexpr GLenum kTexture0 = 0x84C0;
constexpr GLenum kTexture2D = 0x0DE1;
constexpr GLenum kRGBA = 0x1908;
constexpr GLenum kDepthComponent = 0x1902;
constexpr GLenum kUnsignedByte = 0x1401;
constexpr GLenum kUnsignedInt = 0x1405;
constexpr GLenum kFloat = 0x1406;
constexpr GLenum kTriangles = 0x0004;
constexpr GLenum kLines = 0x0001;

// Pointeurs de fonctions supplémentaires non présents dans servers/gl_api.h.
extern void(MEX_GL45_API *GenVertexArrays)(GLsizei n, GLuint *arrays);
extern void(MEX_GL45_API *DeleteVertexArrays)(GLsizei n, const GLuint *arrays);
extern void(MEX_GL45_API *BindVertexArray)(GLuint array);
extern void(MEX_GL45_API *Uniform1iv)(GLint location, GLsizei count, const GLint *value);
extern void(MEX_GL45_API *Uniform1fv)(GLint location, GLsizei count, const GLfloat *value);
extern void(MEX_GL45_API *Uniform3fv)(GLint location, GLsizei count, const GLfloat *value);
extern void(MEX_GL45_API *TexImage2DMultisample)(GLenum target, GLsizei samples, GLenum internalformat, GLsizei width, GLsizei height, GLboolean fixedsamplelocations);
extern void(MEX_GL45_API *DrawBuffers)(GLsizei n, const GLenum *bufs);

// Retourne true si le contexte OpenGL courant est >= 4.5 avec les entry points requis.
bool load(int &r_major, int &r_minor);
bool is_loaded();

} // namespace GL45
