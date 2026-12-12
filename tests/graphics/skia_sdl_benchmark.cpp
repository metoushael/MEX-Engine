#include "skia_raster_bridge.h"

#include <SDL.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {
using Clock = std::chrono::steady_clock;
constexpr uint8_t kBackgroundR = 24;
constexpr uint8_t kBackgroundG = 32;
constexpr uint8_t kBackgroundB = 48;
constexpr int kShapeCount = 128;
constexpr int kWarmupFrames = 3;

struct Size {
    int width;
    int height;
};

struct Shape {
    float x;
    float y;
    float width;
    float height;
    uint8_t red;
    uint8_t green;
    uint8_t blue;
    uint8_t alpha;
};

struct RendererContext {
    SDL_Window *window = nullptr;
    SDL_Renderer *renderer = nullptr;
    SDL_Surface *surface = nullptr;
    std::string label;
    int output_width = 0;
    int output_height = 0;

    RendererContext() = default;
    RendererContext(const RendererContext &) = delete;
    RendererContext &operator=(const RendererContext &) = delete;

    RendererContext(RendererContext &&other) noexcept {
        *this = std::move(other);
    }

    RendererContext &operator=(RendererContext &&other) noexcept {
        if (this != &other) {
            reset();
            window = other.window;
            renderer = other.renderer;
            surface = other.surface;
            label = std::move(other.label);
            output_width = other.output_width;
            output_height = other.output_height;
            other.window = nullptr;
            other.renderer = nullptr;
            other.surface = nullptr;
        }
        return *this;
    }

    ~RendererContext() { reset(); }

    void reset() noexcept {
        if (renderer) {
            SDL_DestroyRenderer(renderer);
            renderer = nullptr;
        }
        if (window) {
            SDL_DestroyWindow(window);
            window = nullptr;
        }
        if (surface) {
            SDL_FreeSurface(surface);
            surface = nullptr;
        }
    }
};

struct Stats {
    double mean_ms = 0.0;
    double median_ms = 0.0;
    double p95_ms = 0.0;
};

struct AlphaResult {
    bool readable = false;
    bool straight_ok = false;
    bool direct_straight_ok = false;
    bool custom_supported = false;
    bool custom_ok = false;
    int raw_premul_delta = -1;
    int straight_delta = -1;
    int direct_straight_delta = -1;
    int custom_delta = -1;
};

void require(bool condition, const std::string &message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

std::vector<Shape> make_scene(int width, int height) {
    std::vector<Shape> shapes;
    shapes.reserve(kShapeCount);
    const int rect_w = std::max(6, width / 18);
    const int rect_h = std::max(6, height / 12);
    const int max_x = std::max(1, width - rect_w - 1);
    const int max_y = std::max(1, height - rect_h - 1);
    for (int i = 0; i < kShapeCount; ++i) {
        const int x = (i * 73 + i * i * 7) % max_x;
        const int y = (i * 47 + i * i * 11) % max_y;
        shapes.push_back(Shape{
            static_cast<float>(x), static_cast<float>(y),
            static_cast<float>(rect_w), static_cast<float>(rect_h),
            static_cast<uint8_t>((i * 47 + 29) & 0xff),
            static_cast<uint8_t>((i * 79 + 61) & 0xff),
            static_cast<uint8_t>((i * 31 + 97) & 0xff),
            static_cast<uint8_t>(72 + (i * 29) % 160)
        });
    }
    return shapes;
}

void draw_skia_scene(MexSkiaRasterSurface *surface, const std::vector<Shape> &shapes) {
    require(mex_skia_raster_clear(surface, 0, 0, 0, 0) == MEX_SKIA_RASTER_OK,
            "Skia clear failed");
    for (const Shape &shape : shapes) {
        const MexSkiaRasterStatus status = mex_skia_raster_fill_rect(
            surface, shape.x, shape.y, shape.width, shape.height,
            shape.red, shape.green, shape.blue, shape.alpha, 0);
        require(status == MEX_SKIA_RASTER_OK, "Skia fill_rect failed");
    }
}

void unpremultiply_rgba(const MexSkiaRasterPixelView &view, std::vector<uint8_t> &straight) {
    require(view.data && view.width > 0 && view.height > 0 &&
                view.row_bytes >= static_cast<size_t>(view.width) * 4u &&
                view.alpha_mode == MEX_SKIA_RASTER_ALPHA_PREMULTIPLIED,
            "Expected a valid premultiplied Skia pixel view");
    const size_t output_pitch = static_cast<size_t>(view.width) * 4u;
    require(straight.size() >= output_pitch * static_cast<size_t>(view.height),
            "Straight-alpha staging buffer is too small");
    for (int y = 0; y < view.height; ++y) {
        const uint8_t *src = view.data + static_cast<size_t>(y) * view.row_bytes;
        uint8_t *dst = straight.data() + static_cast<size_t>(y) * output_pitch;
        for (int x = 0; x < view.width; ++x) {
            const uint8_t alpha = src[x * 4 + 3];
            for (int channel = 0; channel < 3; ++channel) {
                if (alpha == 0) {
                    dst[x * 4 + channel] = 0;
                } else {
                    const unsigned value =
                        (static_cast<unsigned>(src[x * 4 + channel]) * 255u + alpha / 2u) / alpha;
                    dst[x * 4 + channel] = static_cast<uint8_t>(std::min(value, 255u));
                }
            }
            dst[x * 4 + 3] = alpha;
        }
    }
}

void copy_to_locked_texture(SDL_Texture *texture, const uint8_t *pixels,
                            int width, int height, size_t source_pitch) {
    void *locked_pixels = nullptr;
    int locked_pitch = 0;
    require(SDL_LockTexture(texture, nullptr, &locked_pixels, &locked_pitch) == 0,
            std::string("SDL_LockTexture failed: ") + SDL_GetError());
    const size_t row_bytes = static_cast<size_t>(width) * 4u;
    if (!locked_pixels || locked_pitch < static_cast<int>(row_bytes)) {
        SDL_UnlockTexture(texture);
        throw std::runtime_error("SDL_LockTexture returned an invalid pitch");
    }
    uint8_t *destination = static_cast<uint8_t *>(locked_pixels);
    for (int y = 0; y < height; ++y) {
        std::memcpy(destination + static_cast<size_t>(y) * locked_pitch,
                    pixels + static_cast<size_t>(y) * source_pitch, row_bytes);
    }
    SDL_UnlockTexture(texture);
}

void render_copy_and_present(SDL_Renderer *renderer, SDL_Texture *texture) {
    require(SDL_SetRenderDrawColor(renderer, kBackgroundR, kBackgroundG, kBackgroundB, 255) == 0,
            std::string("SDL_SetRenderDrawColor failed: ") + SDL_GetError());
    require(SDL_RenderClear(renderer) == 0,
            std::string("SDL_RenderClear failed: ") + SDL_GetError());
    require(SDL_RenderCopy(renderer, texture, nullptr, nullptr) == 0,
            std::string("SDL_RenderCopy failed: ") + SDL_GetError());
    SDL_RenderPresent(renderer);
}

void render_geometry_scene(SDL_Renderer *renderer, const std::vector<Shape> &shapes) {
    require(SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND) == 0,
            std::string("SDL_SetRenderDrawBlendMode failed: ") + SDL_GetError());
    require(SDL_SetRenderDrawColor(renderer, kBackgroundR, kBackgroundG, kBackgroundB, 255) == 0,
            std::string("SDL_SetRenderDrawColor failed: ") + SDL_GetError());
    require(SDL_RenderClear(renderer) == 0,
            std::string("SDL_RenderClear failed: ") + SDL_GetError());

    constexpr int indices[6] = {0, 1, 2, 0, 2, 3};
    for (const Shape &shape : shapes) {
        SDL_Vertex vertices[4]{};
        vertices[0].position = {shape.x, shape.y};
        vertices[1].position = {shape.x + shape.width, shape.y};
        vertices[2].position = {shape.x + shape.width, shape.y + shape.height};
        vertices[3].position = {shape.x, shape.y + shape.height};
        const SDL_Color color = {shape.red, shape.green, shape.blue, shape.alpha};
        for (SDL_Vertex &vertex : vertices) {
            vertex.color = color;
        }
        require(SDL_RenderGeometry(renderer, nullptr, vertices, 4, indices, 6) == 0,
                std::string("SDL_RenderGeometry failed: ") + SDL_GetError());
    }
    SDL_RenderPresent(renderer);
}

template <typename Function>
Stats measure(int frame_count, Function function) {
    for (int i = 0; i < kWarmupFrames; ++i) {
        function();
    }
    std::vector<double> samples;
    samples.reserve(static_cast<size_t>(frame_count));
    for (int i = 0; i < frame_count; ++i) {
        const auto start = Clock::now();
        function();
        const auto end = Clock::now();
        samples.push_back(std::chrono::duration<double, std::milli>(end - start).count());
    }
    std::vector<double> sorted = samples;
    std::sort(sorted.begin(), sorted.end());
    const size_t p95_index = std::min(sorted.size() - 1,
        static_cast<size_t>(std::ceil(sorted.size() * 0.95)) - 1u);
    const double sum = std::accumulate(samples.begin(), samples.end(), 0.0);
    return Stats{sum / samples.size(), sorted[sorted.size() / 2], sorted[p95_index]};
}

void print_result(const std::string &backend, int width, int height,
                  const std::string &mode, int frames, size_t bytes_per_frame,
                  const Stats &stats) {
    const double mib = static_cast<double>(bytes_per_frame) / (1024.0 * 1024.0);
    const double mib_per_second = stats.mean_ms > 0.0 ? mib * 1000.0 / stats.mean_ms : 0.0;
    std::cout << backend << ',' << width << ',' << height << ',' << mode << ',' << frames << ','
              << std::fixed << std::setprecision(3) << stats.mean_ms << ','
              << stats.median_ms << ',' << stats.p95_ms << ','
              << std::setprecision(2) << mib << ',' << mib_per_second << '\n';
}

int max_channel_delta(const std::array<uint8_t, 4> &a, const std::array<uint8_t, 4> &b) {
    int maximum = 0;
    for (size_t i = 0; i < a.size(); ++i) {
        maximum = std::max(maximum, std::abs(static_cast<int>(a[i]) - static_cast<int>(b[i])));
    }
    return maximum;
}

bool render_alpha_sample(SDL_Renderer *renderer, SDL_Texture *texture,
                         SDL_BlendMode blend_mode, const uint8_t *pixels, int pitch,
                         std::array<uint8_t, 4> &out_pixel) {
    const SDL_Rect destination = {0, 0, 64, 64};
    if (SDL_SetTextureBlendMode(texture, blend_mode) != 0 ||
        SDL_UpdateTexture(texture, nullptr, pixels, pitch) != 0 ||
        SDL_SetRenderDrawColor(renderer, 20, 40, 60, 255) != 0 ||
        SDL_RenderClear(renderer) != 0 ||
        SDL_RenderCopy(renderer, texture, nullptr, &destination) != 0) {
        return false;
    }
    const SDL_Rect sample = {16, 16, 1, 1};
    return SDL_RenderReadPixels(renderer, &sample, SDL_PIXELFORMAT_RGBA32,
                                out_pixel.data(), 4) == 0;
}

AlphaResult check_alpha(SDL_Renderer *renderer) {
    AlphaResult result;
    MexSkiaRasterSurface *raw_surface = nullptr;
    if (mex_skia_raster_create(64, 64, &raw_surface) != MEX_SKIA_RASTER_OK || !raw_surface) {
        return result;
    }
    struct SurfaceGuard {
        MexSkiaRasterSurface *surface;
        ~SurfaceGuard() { mex_skia_raster_destroy(surface); }
    } surface_guard{raw_surface};
    MexSkiaRasterSurface *straight_surface = nullptr;
    if (mex_skia_raster_create_with_alpha(64, 64, MEX_SKIA_RASTER_ALPHA_STRAIGHT,
                                          &straight_surface) != MEX_SKIA_RASTER_OK || !straight_surface) {
        return result;
    }
    SurfaceGuard straight_surface_guard{straight_surface};

    if (mex_skia_raster_clear(raw_surface, 0, 0, 0, 0) != MEX_SKIA_RASTER_OK ||
        mex_skia_raster_fill_rect(raw_surface, 8, 8, 48, 48, 200, 100, 50, 128, 0) != MEX_SKIA_RASTER_OK) {
        return result;
    }
    MexSkiaRasterPixelView view{};
    if (mex_skia_raster_peek_pixels(raw_surface, &view) != MEX_SKIA_RASTER_OK || !view.data) {
        return result;
    }
    std::vector<uint8_t> straight(64u * 64u * 4u);
    unpremultiply_rgba(view, straight);
    if (mex_skia_raster_clear(straight_surface, 0, 0, 0, 0) != MEX_SKIA_RASTER_OK ||
        mex_skia_raster_fill_rect(straight_surface, 8, 8, 48, 48,
                                  200, 100, 50, 128, 0) != MEX_SKIA_RASTER_OK) {
        return result;
    }
    MexSkiaRasterPixelView direct_view{};
    if (mex_skia_raster_peek_pixels(straight_surface, &direct_view) != MEX_SKIA_RASTER_OK ||
        !direct_view.data || direct_view.alpha_mode != MEX_SKIA_RASTER_ALPHA_STRAIGHT) {
        return result;
    }

    constexpr int indices[6] = {0, 1, 2, 0, 2, 3};
    SDL_Vertex vertices[4]{};
    vertices[0].position = {8, 8};
    vertices[1].position = {56, 8};
    vertices[2].position = {56, 56};
    vertices[3].position = {8, 56};
    const SDL_Color color = {200, 100, 50, 128};
    for (SDL_Vertex &vertex : vertices) {
        vertex.color = color;
    }
    if (SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND) != 0 ||
        SDL_SetRenderDrawColor(renderer, 20, 40, 60, 255) != 0 ||
        SDL_RenderClear(renderer) != 0 ||
        SDL_RenderGeometry(renderer, nullptr, vertices, 4, indices, 6) != 0) {
        return result;
    }
    std::array<uint8_t, 4> reference{};
    const SDL_Rect sample = {16, 16, 1, 1};
    if (SDL_RenderReadPixels(renderer, &sample, SDL_PIXELFORMAT_RGBA32,
                             reference.data(), 4) != 0) {
        return result;
    }

    SDL_Texture *texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32,
                                             SDL_TEXTUREACCESS_STREAMING, 64, 64);
    if (!texture) {
        return result;
    }
    struct TextureGuard {
        SDL_Texture *texture;
        ~TextureGuard() { SDL_DestroyTexture(texture); }
    } texture_guard{texture};
    SDL_SetTextureScaleMode(texture, SDL_ScaleModeNearest);

    std::array<uint8_t, 4> pixel{};
    if (!render_alpha_sample(renderer, texture, SDL_BLENDMODE_BLEND,
                             view.data, static_cast<int>(view.row_bytes), pixel)) {
        return result;
    }
    result.raw_premul_delta = max_channel_delta(reference, pixel);

    if (!render_alpha_sample(renderer, texture, SDL_BLENDMODE_BLEND,
                             straight.data(), 64 * 4, pixel)) {
        return result;
    }
    result.straight_delta = max_channel_delta(reference, pixel);
    result.straight_ok = result.straight_delta <= 3;
    if (!render_alpha_sample(renderer, texture, SDL_BLENDMODE_BLEND,
                             direct_view.data, static_cast<int>(direct_view.row_bytes), pixel)) {
        return result;
    }
    result.direct_straight_delta = max_channel_delta(reference, pixel);
    result.direct_straight_ok = result.direct_straight_delta <= 3;
    result.readable = true;

    const SDL_BlendMode premul_blend = SDL_ComposeCustomBlendMode(
        SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD,
        SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD);
    if (premul_blend != SDL_BLENDMODE_INVALID &&
        SDL_SetTextureBlendMode(texture, premul_blend) == 0) {
        result.custom_supported = true;
        if (render_alpha_sample(renderer, texture, premul_blend,
                                view.data, static_cast<int>(view.row_bytes), pixel)) {
            result.custom_delta = max_channel_delta(reference, pixel);
            result.custom_ok = result.custom_delta <= 3;
        }
    }
    return result;
}

RendererContext create_window_renderer(const Size &size, bool accelerated) {
    RendererContext context;
    context.label = accelerated ? "accelerated" : "software-window";
    context.window = SDL_CreateWindow("MEX Skia/SDL benchmark",
                                      SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
                                      size.width, size.height, SDL_WINDOW_HIDDEN);
    if (!context.window) {
        throw std::runtime_error(std::string("SDL_CreateWindow failed: ") + SDL_GetError());
    }
    const Uint32 flags = accelerated
        ? static_cast<Uint32>(SDL_RENDERER_ACCELERATED | SDL_RENDERER_TARGETTEXTURE)
        : static_cast<Uint32>(SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
    if (!SDL_SetHint(SDL_HINT_RENDER_DRIVER, accelerated ? "opengl" : "software")) {
        // The renderer flags remain authoritative if SDL ignores this hint.
    }
    context.renderer = SDL_CreateRenderer(context.window, -1, flags);
    if (!context.renderer) {
        const std::string error = SDL_GetError();
        SDL_DestroyWindow(context.window);
        context.window = nullptr;
        throw std::runtime_error("SDL_CreateRenderer failed: " + error);
    }
    SDL_RendererInfo info{};
    require(SDL_GetRendererInfo(context.renderer, &info) == 0,
            std::string("SDL_GetRendererInfo failed: ") + SDL_GetError());
    if (accelerated && !(info.flags & SDL_RENDERER_ACCELERATED)) {
        SDL_DestroyRenderer(context.renderer);
        SDL_DestroyWindow(context.window);
        context.renderer = nullptr;
        context.window = nullptr;
        throw std::runtime_error(std::string("Renderer '") + (info.name ? info.name : "?") + "' is not accelerated");
    }
    require(SDL_GetRendererOutputSize(context.renderer, &context.output_width,
                                      &context.output_height) == 0,
            std::string("SDL_GetRendererOutputSize failed: ") + SDL_GetError());
    require(context.output_width == size.width && context.output_height == size.height,
            "Renderer output size differs from requested benchmark size");
    context.label += ":";
    context.label += info.name ? info.name : "unknown";
    std::cerr << "Backend " << context.label << " " << size.width << "x" << size.height
              << " flags=0x" << std::hex << info.flags << std::dec
              << " video=" << (SDL_GetCurrentVideoDriver() ? SDL_GetCurrentVideoDriver() : "?") << '\n';
    if (info.name && (std::strcmp(info.name, "opengl") == 0 ||
                      std::strcmp(info.name, "opengles2") == 0)) {
        SDL_SetRenderDrawColor(context.renderer, 0, 0, 0, 255);
        SDL_RenderClear(context.renderer);
        SDL_RenderPresent(context.renderer);
        using GetStringFn = const unsigned char *(SDLCALL *)(unsigned int);
        const auto get_string = reinterpret_cast<GetStringFn>(SDL_GL_GetProcAddress("glGetString"));
        if (get_string && SDL_GL_GetCurrentContext()) {
            const unsigned char *gl_renderer = get_string(0x1F01); // GL_RENDERER
            const unsigned char *gl_version = get_string(0x1F02); // GL_VERSION
            std::cerr << "GL_RENDERER=" << (gl_renderer ? reinterpret_cast<const char *>(gl_renderer) : "?")
                      << " GL_VERSION=" << (gl_version ? reinterpret_cast<const char *>(gl_version) : "?") << '\n';
        }
    }
    return context;
}

RendererContext create_software_surface_renderer(const Size &size) {
    RendererContext context;
    context.label = "software-surface";
    context.surface = SDL_CreateRGBSurfaceWithFormat(0, size.width, size.height, 32,
                                                      SDL_PIXELFORMAT_RGBA32);
    if (!context.surface) {
        throw std::runtime_error(std::string("SDL_CreateRGBSurfaceWithFormat failed: ") + SDL_GetError());
    }
    context.renderer = SDL_CreateSoftwareRenderer(context.surface);
    if (!context.renderer) {
        const std::string error = SDL_GetError();
        SDL_FreeSurface(context.surface);
        context.surface = nullptr;
        throw std::runtime_error("SDL_CreateSoftwareRenderer failed: " + error);
    }
    SDL_RendererInfo info{};
    require(SDL_GetRendererInfo(context.renderer, &info) == 0,
            std::string("SDL_GetRendererInfo failed: ") + SDL_GetError());
    require(SDL_GetRendererOutputSize(context.renderer, &context.output_width,
                                      &context.output_height) == 0,
            std::string("SDL_GetRendererOutputSize failed: ") + SDL_GetError());
    context.label += ":";
    context.label += info.name ? info.name : "unknown";
    std::cerr << "Backend " << context.label << " " << size.width << "x" << size.height
              << " flags=0x" << std::hex << info.flags << std::dec << " (off-screen)\n";
    return context;
}

void benchmark_size(RendererContext &context, const Size &size, int frames) {
    SDL_Renderer *renderer = context.renderer;
    std::vector<Shape> shapes = make_scene(size.width, size.height);

    MexSkiaRasterSurface *raw_surface = nullptr;
    require(mex_skia_raster_create(size.width, size.height, &raw_surface) == MEX_SKIA_RASTER_OK && raw_surface,
            "Skia raster surface allocation failed");
    struct SurfaceGuard {
        MexSkiaRasterSurface *surface;
        ~SurfaceGuard() { mex_skia_raster_destroy(surface); }
    } surface_guard{raw_surface};
    MexSkiaRasterSurface *straight_surface = nullptr;
    require(mex_skia_raster_create_with_alpha(size.width, size.height,
                                              MEX_SKIA_RASTER_ALPHA_STRAIGHT,
                                              &straight_surface) == MEX_SKIA_RASTER_OK && straight_surface,
            "Skia straight-alpha raster surface allocation failed");
    SurfaceGuard straight_surface_guard{straight_surface};

    const size_t row_bytes = static_cast<size_t>(size.width) * 4u;
    std::vector<uint8_t> straight(row_bytes * static_cast<size_t>(size.height));
    SDL_Texture *texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32,
                                             SDL_TEXTUREACCESS_STREAMING,
                                             size.width, size.height);
    require(texture != nullptr, std::string("SDL streaming texture creation failed: ") + SDL_GetError());
    struct TextureGuard {
        SDL_Texture *texture;
        ~TextureGuard() { SDL_DestroyTexture(texture); }
    } texture_guard{texture};
    require(SDL_SetTextureScaleMode(texture, SDL_ScaleModeNearest) == 0,
            std::string("SDL_SetTextureScaleMode failed: ") + SDL_GetError());

    const AlphaResult alpha = check_alpha(renderer);
    if (!alpha.readable) {
        std::cerr << "ALPHA," << context.label << ",unavailable,SDL_RenderReadPixels or texture path failed\n";
    } else {
        std::cerr << "ALPHA," << context.label << ",premul_to_straight_conversion,delta=" << alpha.straight_delta
                  << "," << (alpha.straight_ok ? "PASS" : "FAIL") << '\n';
        std::cerr << "ALPHA," << context.label << ",direct_straight_raster,delta=" << alpha.direct_straight_delta
                  << "," << (alpha.direct_straight_ok ? "PASS" : "FAIL") << '\n';
        std::cerr << "ALPHA," << context.label << ",premul_as_straight,delta=" << alpha.raw_premul_delta
                  << ",expected_mismatch\n";
        std::cerr << "ALPHA," << context.label << ",premul_custom,"
                  << (alpha.custom_supported ? (alpha.custom_ok ? "PASS" : "FAIL") : "unsupported");
        if (alpha.custom_supported) {
            std::cerr << ",delta=" << alpha.custom_delta;
        }
        std::cerr << '\n';
        require(alpha.straight_ok && alpha.direct_straight_ok,
                "Straight-alpha Skia output failed SDL blend equivalence check");
    }

    // Restore the texture's standard MEX blend mode before the streaming-path tests.
    require(SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND) == 0,
            std::string("SDL_SetTextureBlendMode failed: ") + SDL_GetError());

    draw_skia_scene(raw_surface, shapes);
    MexSkiaRasterPixelView view{};
    require(mex_skia_raster_peek_pixels(raw_surface, &view) == MEX_SKIA_RASTER_OK && view.data,
            "Skia pixel view unavailable");
    unpremultiply_rgba(view, straight);

    draw_skia_scene(straight_surface, shapes);
    MexSkiaRasterPixelView straight_view{};
    require(mex_skia_raster_peek_pixels(straight_surface, &straight_view) == MEX_SKIA_RASTER_OK &&
                straight_view.data && straight_view.alpha_mode == MEX_SKIA_RASTER_ALPHA_STRAIGHT,
            "Skia straight-alpha pixel view unavailable");

    // Draw-only costs: these deliberately omit SDL transfer/presentation.
    print_result(context.label, size.width, size.height, "skia_raster_premultiplied_only", frames, 0,
        measure(frames, [&]() { draw_skia_scene(raw_surface, shapes); }));
    require(mex_skia_raster_peek_pixels(raw_surface, &view) == MEX_SKIA_RASTER_OK && view.data,
            "Skia premultiplied pixel view unavailable after raster measurement");
    print_result(context.label, size.width, size.height, "skia_raster_straight_only", frames, 0,
        measure(frames, [&]() { draw_skia_scene(straight_surface, shapes); }));
    require(mex_skia_raster_peek_pixels(straight_surface, &straight_view) == MEX_SKIA_RASTER_OK &&
                straight_view.data && straight_view.alpha_mode == MEX_SKIA_RASTER_ALPHA_STRAIGHT,
            "Skia straight-alpha pixel view unavailable after raster measurement");
    print_result(context.label, size.width, size.height, "unpremultiply_only", frames, 0,
        measure(frames, [&]() { unpremultiply_rgba(view, straight); }));

    // Transfer-call costs only; end-to-end rows below also consume the uploaded texture.
    const int pitch = static_cast<int>(row_bytes);
    print_result(context.label, size.width, size.height, "sdl_update_only_straight", frames, row_bytes * size.height,
        measure(frames, [&]() {
            require(SDL_UpdateTexture(texture, nullptr, straight.data(), pitch) == 0,
                    std::string("SDL_UpdateTexture failed: ") + SDL_GetError());
        }));
    print_result(context.label, size.width, size.height, "sdl_lock_copy_only_straight_staging", frames, row_bytes * size.height,
        measure(frames, [&]() {
            copy_to_locked_texture(texture, straight.data(), size.width, size.height, row_bytes);
        }));
    print_result(context.label, size.width, size.height, "sdl_update_only_skia_straight", frames, row_bytes * size.height,
        measure(frames, [&]() {
            require(SDL_UpdateTexture(texture, nullptr, straight_view.data,
                                      static_cast<int>(straight_view.row_bytes)) == 0,
                    std::string("SDL_UpdateTexture failed: ") + SDL_GetError());
        }));
    print_result(context.label, size.width, size.height, "sdl_lock_copy_only_skia_straight", frames, row_bytes * size.height,
        measure(frames, [&]() {
            copy_to_locked_texture(texture, straight_view.data, size.width, size.height,
                                   straight_view.row_bytes);
        }));

    print_result(context.label, size.width, size.height, "sdl_geometry_128_rects_present", frames, 0,
        measure(frames, [&]() { render_geometry_scene(renderer, shapes); }));

    print_result(context.label, size.width, size.height, "skia_premul_converted_update_present", frames, row_bytes * size.height,
        measure(frames, [&]() {
            draw_skia_scene(raw_surface, shapes);
            MexSkiaRasterPixelView current{};
            require(mex_skia_raster_peek_pixels(raw_surface, &current) == MEX_SKIA_RASTER_OK,
                    "Skia pixel view unavailable during update pipeline");
            unpremultiply_rgba(current, straight);
            require(SDL_UpdateTexture(texture, nullptr, straight.data(), pitch) == 0,
                    std::string("SDL_UpdateTexture failed: ") + SDL_GetError());
            render_copy_and_present(renderer, texture);
        }));
    print_result(context.label, size.width, size.height, "skia_lock_premul_converted_straight_present", frames, row_bytes * size.height,
        measure(frames, [&]() {
            draw_skia_scene(raw_surface, shapes);
            MexSkiaRasterPixelView current{};
            require(mex_skia_raster_peek_pixels(raw_surface, &current) == MEX_SKIA_RASTER_OK,
                    "Skia pixel view unavailable during lock pipeline");
            unpremultiply_rgba(current, straight);
            copy_to_locked_texture(texture, straight.data(), size.width, size.height, row_bytes);
            render_copy_and_present(renderer, texture);
        }));

    print_result(context.label, size.width, size.height, "skia_straight_update_present", frames, row_bytes * size.height,
        measure(frames, [&]() {
            draw_skia_scene(straight_surface, shapes);
            MexSkiaRasterPixelView current{};
            require(mex_skia_raster_peek_pixels(straight_surface, &current) == MEX_SKIA_RASTER_OK &&
                        current.alpha_mode == MEX_SKIA_RASTER_ALPHA_STRAIGHT,
                    "Skia straight-alpha pixel view unavailable during update pipeline");
            require(SDL_UpdateTexture(texture, nullptr, current.data,
                                      static_cast<int>(current.row_bytes)) == 0,
                    std::string("SDL_UpdateTexture failed: ") + SDL_GetError());
            render_copy_and_present(renderer, texture);
        }));
    print_result(context.label, size.width, size.height, "skia_straight_lock_present", frames, row_bytes * size.height,
        measure(frames, [&]() {
            draw_skia_scene(straight_surface, shapes);
            MexSkiaRasterPixelView current{};
            require(mex_skia_raster_peek_pixels(straight_surface, &current) == MEX_SKIA_RASTER_OK &&
                        current.alpha_mode == MEX_SKIA_RASTER_ALPHA_STRAIGHT,
                    "Skia straight-alpha pixel view unavailable during lock pipeline");
            copy_to_locked_texture(texture, current.data, size.width, size.height, current.row_bytes);
            render_copy_and_present(renderer, texture);
        }));

    const SDL_BlendMode premul_blend = SDL_ComposeCustomBlendMode(
        SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD,
        SDL_BLENDFACTOR_ONE, SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_BLENDOPERATION_ADD);
    if (alpha.custom_supported && alpha.custom_ok && premul_blend != SDL_BLENDMODE_INVALID &&
        SDL_SetTextureBlendMode(texture, premul_blend) == 0) {
        print_result(context.label, size.width, size.height, "skia_update_premul_custom_present", frames, row_bytes * size.height,
            measure(frames, [&]() {
                draw_skia_scene(raw_surface, shapes);
                MexSkiaRasterPixelView current{};
                require(mex_skia_raster_peek_pixels(raw_surface, &current) == MEX_SKIA_RASTER_OK,
                        "Skia pixel view unavailable during custom-blend pipeline");
                require(SDL_UpdateTexture(texture, nullptr, current.data,
                                          static_cast<int>(current.row_bytes)) == 0,
                        std::string("SDL_UpdateTexture failed: ") + SDL_GetError());
                render_copy_and_present(renderer, texture);
            }));
        print_result(context.label, size.width, size.height, "skia_lock_premul_custom_present", frames, row_bytes * size.height,
            measure(frames, [&]() {
                draw_skia_scene(raw_surface, shapes);
                MexSkiaRasterPixelView current{};
                require(mex_skia_raster_peek_pixels(raw_surface, &current) == MEX_SKIA_RASTER_OK,
                        "Skia pixel view unavailable during custom-blend pipeline");
                copy_to_locked_texture(texture, current.data, size.width, size.height, current.row_bytes);
                render_copy_and_present(renderer, texture);
            }));
    }
}

int frames_for_size(int base_frames, const Size &size) {
    const double reference_pixels = 960.0 * 540.0;
    const double pixels = static_cast<double>(size.width) * size.height;
    return std::max(5, static_cast<int>(std::lround(base_frames * std::sqrt(reference_pixels / pixels))));
}
} // namespace

int main(int argc, char **argv) {
    int base_frames = 20;
    bool try_accelerated = true;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--software-only") {
            try_accelerated = false;
        } else if (arg == "--frames" && i + 1 < argc) {
            base_frames = std::max(5, std::atoi(argv[++i]));
        } else if (arg == "--help" || arg == "-h") {
            std::cout << "Usage: mex-skia-sdl-benchmark [--frames N] [--software-only]\n";
            return 0;
        } else {
            std::cerr << "Unknown argument: " << arg << '\n';
            return 2;
        }
    }

    const bool video_ready = SDL_Init(SDL_INIT_VIDEO) == 0;
    if (!video_ready) {
        std::cerr << "SDL video init unavailable: " << SDL_GetError()
                  << "; trying the off-screen software renderer only.\n";
    }

    std::cout << "# benchmark=Skia CPU raster vs SDL streaming upload / SDL_RenderGeometry\n"
              << "# SDL=" << SDL_MAJOR_VERSION << '.' << SDL_MINOR_VERSION << '.' << SDL_PATCHLEVEL
              << ", shapes=" << kShapeCount << ", warmup=" << kWarmupFrames << '\n';
    std::cout << "backend,width,height,mode,frames,mean_ms,median_ms,p95_ms,transfer_MiB,MiB_per_s\n";

    const std::array<Size, 3> sizes = {{{960, 540}, {1920, 1080}, {3840, 2160}}};
    bool success = true;
    for (const Size &size : sizes) {
        const int frames = frames_for_size(base_frames, size);
        try {
            RendererContext software;
            try {
                software = create_window_renderer(size, false);
            } catch (const std::exception &window_error) {
                std::cerr << "Software window renderer unavailable for " << size.width << 'x' << size.height
                          << ": " << window_error.what() << "; trying an off-screen software renderer.\n";
                software = create_software_surface_renderer(size);
            }
            benchmark_size(software, size, frames);
        } catch (const std::exception &error) {
            std::cerr << "Software benchmark failed at " << size.width << 'x' << size.height
                      << ": " << error.what() << '\n';
            success = false;
        }

        if (try_accelerated && video_ready) {
            try {
                RendererContext accelerated = create_window_renderer(size, true);
                benchmark_size(accelerated, size, frames);
            } catch (const std::exception &error) {
                std::cerr << "Accelerated renderer skipped at " << size.width << 'x' << size.height
                          << ": " << error.what() << '\n';
            }
        }
    }

    SDL_Quit();
    return success ? 0 : 1;
}
