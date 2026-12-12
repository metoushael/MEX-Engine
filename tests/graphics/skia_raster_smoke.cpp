#include "skia_raster_bridge.h"

#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>

namespace {
int checks_run = 0;

#define CHECK(condition)                                                                       \
    do {                                                                                       \
        ++checks_run;                                                                          \
        if (!(condition)) {                                                                    \
            std::cerr << "ÉCHEC: " #condition " (ligne " << __LINE__ << ")\n";                \
            return 1;                                                                          \
        }                                                                                      \
    } while (false)

const uint8_t *pixel_at(const MexSkiaRasterPixelView &view, int x, int y) {
    return view.data + static_cast<size_t>(y) * view.row_bytes + static_cast<size_t>(x) * 4u;
}
} // namespace

int main() {
    MexSkiaRasterSurface *surface = nullptr;
    CHECK(mex_skia_raster_create(0, 12, &surface) == MEX_SKIA_RASTER_INVALID_ARGUMENT);
    CHECK(surface == nullptr);
    CHECK(mex_skia_raster_create(8192, 8192, &surface) == MEX_SKIA_RASTER_TOO_LARGE);
    CHECK(surface == nullptr);
    CHECK(mex_skia_raster_create(16, 12, nullptr) == MEX_SKIA_RASTER_INVALID_ARGUMENT);

    CHECK(mex_skia_raster_create(16, 12, &surface) == MEX_SKIA_RASTER_OK);
    CHECK(surface != nullptr);

    CHECK(mex_skia_raster_clear(surface, 0, 0, 0, 0) == MEX_SKIA_RASTER_OK);
    MexSkiaRasterPixelView view{};
    CHECK(mex_skia_raster_peek_pixels(surface, &view) == MEX_SKIA_RASTER_OK);
    CHECK(view.data != nullptr && view.width == 16 && view.height == 12);
    CHECK(view.alpha_mode == MEX_SKIA_RASTER_ALPHA_PREMULTIPLIED);
    CHECK(view.row_bytes >= static_cast<size_t>(view.width) * 4u);
    const uint8_t *transparent = pixel_at(view, 1, 1);
    CHECK(transparent[0] == 0 && transparent[1] == 0 && transparent[2] == 0 && transparent[3] == 0);

    CHECK(mex_skia_raster_fill_rect(surface, 4.0f, 3.0f, 5.0f, 4.0f,
                                    200, 100, 50, 128, 0) == MEX_SKIA_RASTER_OK);
    CHECK(mex_skia_raster_peek_pixels(surface, &view) == MEX_SKIA_RASTER_OK);
    const uint8_t *inside = pixel_at(view, 5, 4);
    CHECK(inside[0] == 100 && inside[1] == 50 && inside[2] == 25 && inside[3] == 128);
    const uint8_t *outside = pixel_at(view, 2, 2);
    CHECK(outside[0] == 0 && outside[1] == 0 && outside[2] == 0 && outside[3] == 0);

    CHECK(mex_skia_raster_clear(surface, 10, 20, 30, 255) == MEX_SKIA_RASTER_OK);
    CHECK(mex_skia_raster_fill_rect(surface, 4.0f, 3.0f, 5.0f, 4.0f,
                                    200, 100, 50, 128, 0) == MEX_SKIA_RASTER_OK);
    CHECK(mex_skia_raster_peek_pixels(surface, &view) == MEX_SKIA_RASTER_OK);
    const uint8_t *blended = pixel_at(view, 5, 4);
    CHECK(blended[0] == 105 && blended[1] == 60 && blended[2] == 40 && blended[3] == 255);

    CHECK(mex_skia_raster_fill_rect(surface, std::numeric_limits<float>::quiet_NaN(), 0.0f,
                                    1.0f, 1.0f, 1, 2, 3, 255, 0) ==
          MEX_SKIA_RASTER_INVALID_ARGUMENT);
    CHECK(mex_skia_raster_fill_rect(surface, 0.0f, 0.0f, -1.0f, 1.0f,
                                    1, 2, 3, 255, 0) == MEX_SKIA_RASTER_INVALID_ARGUMENT);
    CHECK(mex_skia_raster_fill_rect(surface, 0.0f, 0.0f, 1.0f, 1.0f,
                                    1, 2, 3, 255, 2) == MEX_SKIA_RASTER_INVALID_ARGUMENT);
    CHECK(mex_skia_raster_clear(nullptr, 0, 0, 0, 0) == MEX_SKIA_RASTER_INVALID_ARGUMENT);
    CHECK(mex_skia_raster_peek_pixels(nullptr, &view) == MEX_SKIA_RASTER_INVALID_ARGUMENT);
    CHECK(mex_skia_raster_peek_pixels(surface, nullptr) == MEX_SKIA_RASTER_INVALID_ARGUMENT);

    MexSkiaRasterSurface *straight_surface = nullptr;
    CHECK(mex_skia_raster_create_with_alpha(8, 8, MEX_SKIA_RASTER_ALPHA_STRAIGHT,
                                            &straight_surface) == MEX_SKIA_RASTER_OK);
    CHECK(mex_skia_raster_clear(straight_surface, 0, 0, 0, 0) == MEX_SKIA_RASTER_OK);
    CHECK(mex_skia_raster_fill_rect(straight_surface, 1.0f, 1.0f, 4.0f, 4.0f,
                                    200, 100, 50, 128, 0) == MEX_SKIA_RASTER_OK);
    MexSkiaRasterPixelView straight_view{};
    CHECK(mex_skia_raster_peek_pixels(straight_surface, &straight_view) == MEX_SKIA_RASTER_OK);
    CHECK(straight_view.alpha_mode == MEX_SKIA_RASTER_ALPHA_STRAIGHT);
    const uint8_t *straight_inside = pixel_at(straight_view, 2, 2);
    CHECK(straight_inside[0] == 200 && straight_inside[1] == 100 &&
          straight_inside[2] == 50 && straight_inside[3] == 128);
    mex_skia_raster_destroy(straight_surface);

    MexSkiaRasterSurface *invalid_alpha_surface = nullptr;
    CHECK(mex_skia_raster_create_with_alpha(8, 8, static_cast<MexSkiaRasterAlphaMode>(99),
                                            &invalid_alpha_surface) == MEX_SKIA_RASTER_INVALID_ARGUMENT);
    CHECK(invalid_alpha_surface == nullptr);

    mex_skia_raster_destroy(surface);
    mex_skia_raster_destroy(nullptr);
    std::cout << "Skia raster CPU : " << checks_run << " vérifications réussies.\n";
    return 0;
}
