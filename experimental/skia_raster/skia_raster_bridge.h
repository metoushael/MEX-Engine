#ifndef MEX_SKIA_RASTER_BRIDGE_H
#define MEX_SKIA_RASTER_BRIDGE_H

/*
 * Experimental C ABI between MEX's C++17 code and a separately-built Skia
 * raster bridge. Pixel views are RGBA8 and remain valid only until the next
 * draw/clear on the surface or its destroy. The view reports its alpha mode.
 */
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
#define MEX_SKIA_RASTER_NOEXCEPT noexcept
extern "C" {
#else
#define MEX_SKIA_RASTER_NOEXCEPT
#endif

typedef struct MexSkiaRasterSurface MexSkiaRasterSurface;

typedef enum MexSkiaRasterAlphaMode {
    MEX_SKIA_RASTER_ALPHA_PREMULTIPLIED = 0,
    MEX_SKIA_RASTER_ALPHA_STRAIGHT = 1
} MexSkiaRasterAlphaMode;

typedef enum MexSkiaRasterStatus {
    MEX_SKIA_RASTER_OK = 0,
    MEX_SKIA_RASTER_INVALID_ARGUMENT = 1,
    MEX_SKIA_RASTER_TOO_LARGE = 2,
    MEX_SKIA_RASTER_ALLOCATION_FAILED = 3,
    MEX_SKIA_RASTER_PIXELS_UNAVAILABLE = 4
} MexSkiaRasterStatus;

typedef struct MexSkiaRasterPixelView {
    const uint8_t *data;
    int width;
    int height;
    size_t row_bytes;
    MexSkiaRasterAlphaMode alpha_mode;
} MexSkiaRasterPixelView;

/* The prototype refuses surfaces that would require more than 64 MiB of RGBA pixels. */
MexSkiaRasterStatus mex_skia_raster_create(int width, int height,
                                           MexSkiaRasterSurface **out_surface) MEX_SKIA_RASTER_NOEXCEPT;
MexSkiaRasterStatus mex_skia_raster_create_with_alpha(int width, int height,
                                                      MexSkiaRasterAlphaMode alpha_mode,
                                                      MexSkiaRasterSurface **out_surface) MEX_SKIA_RASTER_NOEXCEPT;
void mex_skia_raster_destroy(MexSkiaRasterSurface *surface) MEX_SKIA_RASTER_NOEXCEPT;

/* create() selects premultiplied alpha; create_with_alpha() also permits straight-alpha output. */
/* Input colors to clear/fill_rect are always straight-alpha RGBA bytes. */
MexSkiaRasterStatus mex_skia_raster_clear(MexSkiaRasterSurface *surface,
                                          uint8_t red, uint8_t green, uint8_t blue,
                                          uint8_t alpha) MEX_SKIA_RASTER_NOEXCEPT;
MexSkiaRasterStatus mex_skia_raster_fill_rect(MexSkiaRasterSurface *surface,
                                              float x, float y, float width, float height,
                                              uint8_t red, uint8_t green, uint8_t blue,
                                              uint8_t alpha, int antialias) MEX_SKIA_RASTER_NOEXCEPT;
MexSkiaRasterStatus mex_skia_raster_peek_pixels(const MexSkiaRasterSurface *surface,
                                                MexSkiaRasterPixelView *out_view) MEX_SKIA_RASTER_NOEXCEPT;

#ifdef __cplusplus
}
#endif

#undef MEX_SKIA_RASTER_NOEXCEPT
#endif /* MEX_SKIA_RASTER_BRIDGE_H */
