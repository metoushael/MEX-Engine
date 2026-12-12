#include "skia_raster_bridge.h"

#include "include/core/SkCanvas.h"
#include "include/core/SkColor.h"
#include "include/core/SkImageInfo.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPixmap.h"
#include "include/core/SkRefCnt.h"
#include "include/core/SkSurface.h"

#include <cmath>
#include <cstdint>
#include <new>
#include <utility>

struct MexSkiaRasterSurface {
    sk_sp<SkSurface> surface;
};

namespace {
constexpr std::uint64_t kMaxRasterBytes = 64ull * 1024ull * 1024ull;

SkColor make_color(uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha) noexcept {
    return SkColorSetARGB(alpha, red, green, blue);
}
} // namespace

extern "C" MexSkiaRasterStatus mex_skia_raster_create_with_alpha(
    int width, int height, MexSkiaRasterAlphaMode alpha_mode,
    MexSkiaRasterSurface **out_surface) noexcept {
    if (!out_surface) {
        return MEX_SKIA_RASTER_INVALID_ARGUMENT;
    }
    *out_surface = nullptr;

    if (width <= 0 || height <= 0 ||
        (alpha_mode != MEX_SKIA_RASTER_ALPHA_PREMULTIPLIED &&
         alpha_mode != MEX_SKIA_RASTER_ALPHA_STRAIGHT)) {
        return MEX_SKIA_RASTER_INVALID_ARGUMENT;
    }

    const std::uint64_t row_bytes = static_cast<std::uint64_t>(width) * 4ull;
    if (row_bytes > kMaxRasterBytes ||
        static_cast<std::uint64_t>(height) > kMaxRasterBytes / row_bytes) {
        return MEX_SKIA_RASTER_TOO_LARGE;
    }

    const SkAlphaType skia_alpha = alpha_mode == MEX_SKIA_RASTER_ALPHA_PREMULTIPLIED
        ? kPremul_SkAlphaType : kUnpremul_SkAlphaType;
    const SkImageInfo info = SkImageInfo::Make(width, height, kRGBA_8888_SkColorType, skia_alpha);
    sk_sp<SkSurface> raster_surface = SkSurfaces::Raster(info);
    if (!raster_surface) {
        return MEX_SKIA_RASTER_ALLOCATION_FAILED;
    }

    MexSkiaRasterSurface *wrapper =
        new (std::nothrow) MexSkiaRasterSurface{std::move(raster_surface)};
    if (!wrapper) {
        return MEX_SKIA_RASTER_ALLOCATION_FAILED;
    }

    *out_surface = wrapper;
    return MEX_SKIA_RASTER_OK;
}

extern "C" MexSkiaRasterStatus mex_skia_raster_create(
    int width, int height, MexSkiaRasterSurface **out_surface) noexcept {
    return mex_skia_raster_create_with_alpha(
        width, height, MEX_SKIA_RASTER_ALPHA_PREMULTIPLIED, out_surface);
}

extern "C" void mex_skia_raster_destroy(MexSkiaRasterSurface *surface) noexcept {
    delete surface;
}

extern "C" MexSkiaRasterStatus mex_skia_raster_clear(
    MexSkiaRasterSurface *surface, uint8_t red, uint8_t green, uint8_t blue,
    uint8_t alpha) noexcept {
    if (!surface || !surface->surface) {
        return MEX_SKIA_RASTER_INVALID_ARGUMENT;
    }
    surface->surface->getCanvas()->clear(make_color(red, green, blue, alpha));
    return MEX_SKIA_RASTER_OK;
}

extern "C" MexSkiaRasterStatus mex_skia_raster_fill_rect(
    MexSkiaRasterSurface *surface, float x, float y, float width, float height,
    uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha,
    int antialias) noexcept {
    if (!surface || !surface->surface || !std::isfinite(x) || !std::isfinite(y) ||
        !std::isfinite(width) || !std::isfinite(height) || width < 0.0f ||
        height < 0.0f || (antialias != 0 && antialias != 1)) {
        return MEX_SKIA_RASTER_INVALID_ARGUMENT;
    }

    SkPaint paint;
    paint.setAntiAlias(antialias != 0);
    paint.setColor(make_color(red, green, blue, alpha));
    surface->surface->getCanvas()->drawRect(SkRect::MakeXYWH(x, y, width, height), paint);
    return MEX_SKIA_RASTER_OK;
}

extern "C" MexSkiaRasterStatus mex_skia_raster_peek_pixels(
    const MexSkiaRasterSurface *surface, MexSkiaRasterPixelView *out_view) noexcept {
    if (!out_view) {
        return MEX_SKIA_RASTER_INVALID_ARGUMENT;
    }
    *out_view = MexSkiaRasterPixelView{nullptr, 0, 0, 0, MEX_SKIA_RASTER_ALPHA_PREMULTIPLIED};

    if (!surface || !surface->surface) {
        return MEX_SKIA_RASTER_INVALID_ARGUMENT;
    }

    SkPixmap pixmap;
    if (!surface->surface->peekPixels(&pixmap) || !pixmap.addr()) {
        return MEX_SKIA_RASTER_PIXELS_UNAVAILABLE;
    }
    if (pixmap.alphaType() == kPremul_SkAlphaType) {
        out_view->alpha_mode = MEX_SKIA_RASTER_ALPHA_PREMULTIPLIED;
    } else if (pixmap.alphaType() == kUnpremul_SkAlphaType) {
        out_view->alpha_mode = MEX_SKIA_RASTER_ALPHA_STRAIGHT;
    } else {
        return MEX_SKIA_RASTER_PIXELS_UNAVAILABLE;
    }

    out_view->data = static_cast<const uint8_t *>(pixmap.addr());
    out_view->width = pixmap.width();
    out_view->height = pixmap.height();
    out_view->row_bytes = pixmap.rowBytes();
    return MEX_SKIA_RASTER_OK;
}
