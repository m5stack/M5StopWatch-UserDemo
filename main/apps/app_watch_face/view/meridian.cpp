/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 * SPDX-License-Identifier: MIT
 */
#include "watch_face.h"
#include <UiMontserrat28.h>
#include <mooncake_ui/render/owned_surface.h>
#include <mooncake_ui/render/std_allocator.h>
#if defined(ESP_PLATFORM)
#include <esp_heap_caps.h>
#endif
#include <algorithm>
#include <cmath>

using namespace mcui::render;

namespace view {
namespace {

// Round Meridian dial from MooncakeUI's examples/l1_showcase/pages/page_minimal_clock.h.
constexpr Color Ink         = Color::FromHex(0x202721);
constexpr Color Red         = Color::FromHex(0xB33124);
constexpr Color Backdrop    = Color::FromHex(0xCDD2CB);
constexpr Color DialFace    = Color::FromHex(0xEDF0E7);
constexpr float CircleKappa = 0.55228475f;
constexpr PathVerb CircleVerbs[]{PathVerb::kMoveTo,  PathVerb::kCubicTo, PathVerb::kCubicTo,
                                 PathVerb::kCubicTo, PathVerb::kCubicTo, PathVerb::kClose};
constexpr PointF CirclePoints[]{
    {1, 0},  {1, CircleKappa},   {CircleKappa, 1},   {0, 1},  {-CircleKappa, 1}, {-1, CircleKappa},
    {-1, 0}, {-1, -CircleKappa}, {-CircleKappa, -1}, {0, -1}, {CircleKappa, -1}, {1, -CircleKappa},
    {1, 0},
};
constexpr PathView Circle{CircleVerbs, CirclePoints, 6, 13};
#if defined(ESP_PLATFORM)
class DialAllocator final : public IAllocator {
public:
    void* Allocate(const AllocRequest& request) override
    {
        const auto alignment = std::max(request.alignment, sizeof(void*));
        return heap_caps_aligned_alloc(alignment, request.bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    }

    void Deallocate(void* ptr, const AllocRequest&) override
    {
        heap_caps_free(ptr);
    }
};
#else
using DialAllocator = StdHeapAllocator;
#endif

class MeridianWatchFace final : public WatchFace {
public:
    explicit MeridianWatchFace(const DisplayCaps& caps)
        : _bounds{0, 0, caps.width, caps.height},
          _center{int16_t(caps.width / 2), int16_t(caps.height / 2)},
          _scale(std::min(caps.width, caps.height) / 240.0f),
          _radius(115 * _scale)
    {
        if (_dial.Create(_allocation, caps.width, caps.height, caps.format) != RenderStatus::kOk) return;
        std::vector<uint32_t> scratch(8192);
        std::vector<DrawCmd> commands(72);
        DisplayList list(commands.data(), commands.size());
        SoftwareRasterizer raster;
        raster.SetVectorScratch({scratch.data(), scratch.size() * sizeof(scratch[0])});
        Canvas canvas(list, _bounds);

        const float edge = 80.0f / 114.3f;
        const LinearGradient bezel{
            .p0         = {-edge, -edge},
            .p1         = {edge, edge},
            .stops      = {{0, Color::FromHex(0xF9FBF5)},
                           {.47f, Color::FromHex(0x979F96)},
                           {.54f, Color::FromHex(0xF4F5EE)},
                           {1, Color::FromHex(0xA4ABA3)}},
            .stop_count = 4,
        };
        canvas.FillRect(1, _bounds, Backdrop);
        disk(canvas, 2, _radius + _scale, Paint::Solid(Color::FromHex(0x929E98)));
        disk(canvas, 3, _radius - .7f * _scale, Paint::Linear(&bezel), true);
        disk(canvas, 4, _radius - 4 * _scale, Paint::Solid(DialFace));
        recordMarkings(canvas);
        if (_dial.RenderTo(raster, list) != RenderStatus::kOk) _dial.Destroy();
    }

    bool record(Canvas& canvas, const WatchFaceFrame& frame) override
    {
        if (_dial.Valid()) {
            canvas.BlitSurface(1, _dial.View(), {}, _dial.Version());
        } else {
            canvas.FillRect(1, _bounds, Backdrop);
            roundDial(canvas, 2, _radius + _scale, Color::FromHex(0xA4ABA3));
            roundDial(canvas, 4, _radius - 4 * _scale, DialFace);
            recordMarkings(canvas);
        }

        const double minute = frame.time.tm_min + frame.time.tm_sec / 60.0;
        const auto angle    = [](float revolution) { return (revolution * 2.0f - .5f) * WatchFacePi; };
        const auto hour     = angle((frame.time.tm_hour % 12 + minute / 60.0) / 12.0);
        const auto min      = angle(minute / 60.0);
        const auto sec      = angle(frame.time.tm_sec / 60.0f);
        const Point shadow{_center.x, int16_t(_center.y + pixel(1))};
        canvas.Line(72, shadow, watchFacePolar(shadow, _radius * .47f, hour), pixel(6), Color::FromHex(0x111C17, 0x58));
        canvas.Line(73, _center, watchFacePolar(_center, _radius * .47f, hour), pixel(5.3f), Ink);
        canvas.Line(74, shadow, watchFacePolar(shadow, _radius * .68f, min), pixel(4.7f),
                    Color::FromHex(0x111C17, 0x43));
        canvas.Line(75, _center, watchFacePolar(_center, _radius * .68f, min), pixel(4), Ink);
        canvas.Line(76, watchFacePolar(_center, -17 * _scale, sec), watchFacePolar(_center, _radius * .76f, sec),
                    pixel(1.3f), Red);
        roundDial(canvas, 77, 4.3f * _scale, Ink);
        roundDial(canvas, 78, 2.1f * _scale, Color::FromHex(0xD7D8D2));
        return false;
    }

private:
    int16_t pixel(float value) const
    {
        return int16_t(std::lround(value * _scale));
    }

    void disk(Canvas& canvas, uint32_t id, float radius, const Paint& paint, bool dither = false) const
    {
        canvas.FillPath(id, Circle, paint, FillRule::kNonZero,
                        Matrix2D::Multiply(Matrix2D::Translate(_center.x, _center.y), Matrix2D::Scale(radius, radius)),
                        0, BlendMode::kSrcOver, 255, dither);
    }

    void roundDial(Canvas& canvas, uint32_t id, float radius, Color color) const
    {
        const auto r = static_cast<int>(std::lround(radius));
        canvas.RoundRect(id, {int16_t(_center.x - r), int16_t(_center.y - r), int16_t(2 * r), int16_t(2 * r)}, r,
                         color);
    }

    void recordMarkings(Canvas& canvas) const
    {
        canvas.Arc(5, _center, int16_t(_radius - 6 * _scale), pixel(.6f), 0, 3600, Color::FromHex(0x929C93));
        for (int i = 0; i < 60; ++i) {
            const bool main   = i % 5 == 0;
            const float angle = (i * 6 - 90) * WatchFacePi / 180;
            canvas.Line(6 + i, watchFacePolar(_center, _radius - 10 * _scale, angle),
                        watchFacePolar(_center, _radius - (main ? 20 : 14) * _scale, angle), pixel(main ? 1.5f : .75f),
                        main ? Ink : Color::FromHex(0x677469));
        }
        const auto label = [&](uint32_t id, int x, int y, const char* text) {
            drawWatchFaceText(canvas, id, {int16_t(_center.x + pixel(x)), int16_t(_center.y + pixel(y))}, text,
                              UiMontserrat28, Ink);
        };
        label(67, 0, -77, "12");
        label(68, 75, 0, "3");
        label(69, 0, 77, "6");
        label(70, -75, 0, "9");
    }

    const Rect _bounds;
    const Point _center;
    const float _scale;
    const float _radius;
    DialAllocator _allocation;
    OwnedSurface _dial;
};

}  // namespace

std::unique_ptr<WatchFace> makeMeridianWatchFace(const DisplayCaps& caps)
{
    return std::make_unique<MeridianWatchFace>(caps);
}

}  // namespace view
