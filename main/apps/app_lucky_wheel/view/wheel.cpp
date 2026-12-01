/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "view.h"
#include "wheel_pointer_shape.h"
#include <LauncherTitleFont.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <mooncake_log.h>
#include <mooncake_ui/render/std_allocator.h>
#include <numbers>
#include <apps/common/random.h>
#if defined(ESP_PLATFORM)
#include <esp_heap_caps.h>
#endif

namespace view {
namespace {

using namespace mcui::render;
constexpr float RadiansPerDegree     = std::numbers::pi_v<float> / 180.0f;
constexpr int SectorReach            = 520;  // Covers the viewport even midway between two vertices 90° apart.
constexpr int LabelTop               = 180;
constexpr size_t PointerScratchWords = 1024;
constexpr int SpinMinimumMs          = 2400;
constexpr int SpinMaximumMs          = 3600;
constexpr int SpinMinimumTurns       = 4;
constexpr int SpinMaximumTurns       = 7;
constexpr float SectorEdgeSafeRatio  = 0.22f;
constexpr float SectorEdgeSafeMax    = 8.0f;
constexpr auto Background            = Color::FromHex(0x202020);
constexpr std::array SectorColors{
    Color::FromHex(0x4ad78c), Color::FromHex(0x7ac4f5), Color::FromHex(0xf4ca63),
    Color::FromHex(0xd194ea), Color::FromHex(0xff77a0),
};
constexpr PathVerb SectorVerbs[]{PathVerb::kMoveTo, PathVerb::kLineTo, PathVerb::kLineTo, PathVerb::kLineTo,
                                 PathVerb::kClose};

#if defined(ESP_PLATFORM)
class WheelAllocator final : public IAllocator {
public:
    void* Allocate(const AllocRequest& request) override
    {
        const size_t alignment = std::max(request.alignment, sizeof(void*));
        return heap_caps_aligned_alloc(alignment, request.bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    }

    void Deallocate(void* ptr, const AllocRequest&) override
    {
        heap_caps_free(ptr);
    }
};
#else
using WheelAllocator = StdHeapAllocator;
#endif

std::vector<int> build_color_order(int optionCount)
{
    std::vector<int> order;
    order.reserve(optionCount);

    std::array<int, SectorColors.size()> usage = {};

    for (int i = 0; i < optionCount; ++i) {
        int best_index = 0;
        int best_score = -1000000;

        for (int color_index = 0; color_index < static_cast<int>(SectorColors.size()); ++color_index) {
            if (!order.empty() && order.back() == color_index) {
                continue;
            }

            if (i == optionCount - 1 && !order.empty() && order.front() == color_index) {
                continue;
            }

            int score = -usage[color_index] * 100;

            if (i > 0) {
                int prev              = order.back();
                int circular_distance = std::abs(color_index - prev);
                circular_distance =
                    std::min(circular_distance, static_cast<int>(SectorColors.size()) - circular_distance);
                score += circular_distance * 10;
            }

            if (score > best_score) {
                best_score = score;
                best_index = color_index;
            }
        }

        order.push_back(best_index);
        usage[best_index]++;
    }

    return order;
}

float normalize_degrees(float degrees)
{
    float normalized = std::fmod(degrees, 360.0f);
    if (normalized < 0.0f) {
        normalized += 360.0f;
    }
    return normalized;
}

float compute_signed_spin_target(float current_deg, float target_deg, int full_turns, SpinDirection direction)
{
    float current_norm = normalize_degrees(current_deg);
    float target_norm  = normalize_degrees(target_deg);

    if (direction == SpinDirection::Clockwise) {
        float delta = normalize_degrees(target_norm - current_norm);
        return current_deg + static_cast<float>(full_turns * 360) + delta;
    }

    float delta = normalize_degrees(current_norm - target_norm);
    return current_deg - static_cast<float>(full_turns * 360) - delta;
}

PointF sectorEdge(Point center, float degrees)
{
    const auto angle = degrees * RadiansPerDegree;
    return {center.x + SectorReach * std::cos(angle), center.y + SectorReach * std::sin(angle)};
}

Matrix2D rotateAbout(Point center, float degrees, float x, float y)
{
    return Matrix2D::Multiply(
        Matrix2D::Translate(center.x, center.y),
        Matrix2D::Multiply(Matrix2D::Rotate(degrees * RadiansPerDegree), Matrix2D::Translate(x, y)));
}

Color labelColor(Color color)
{
    constexpr int Shadow = 0x4c;
    return Color::FromRgb(std::abs(color.r - Shadow), std::abs(color.g - Shadow), std::abs(color.b - Shadow));
}

}  // namespace

WheelView::WheelView(SoftwareRasterizer& rasterizer, const DisplayCaps& caps, int options)
    : _screen{0, 0, caps.width, caps.height},
      _center{int16_t(caps.width / 2), int16_t(caps.height / 2)},
      _options(std::clamp(options, 2, 18)),
      _sectors(_options),
      _vector_scratch(8192)
{
    static_assert(LauncherTitleFont.line_height == LabelHeight);
    const auto order = build_color_order(_options);
    DrawCmd label_command;
    DisplayList label_list(&label_command, 1);
    const Rect label_bounds{0, 0, LabelWidth, LabelHeight};
    for (int i = 0; i < _options; ++i) {
        auto& sector            = _sectors[i];
        const int start         = 270 + 360 * i / _options;
        const int end           = 270 + 360 * (i + 1) / _options;
        sector.color            = SectorColors[order[i]];
        sector.points           = {PointF{float(_center.x), float(_center.y)}, sectorEdge(_center, start),
                                   sectorEdge(_center, (start + end) * 0.5f), sectorEdge(_center, end)};
        const int label_degrees = 180 + 360 * (2 * i + 1) / (2 * _options);
        sector.label_transform  = rotateAbout(_center, label_degrees, -LabelWidth / 2, LabelTop);

        char number[12];
        std::snprintf(number, sizeof(number), "%d", i + 1);
        const auto size = LauncherTitleFont.MeasureText(number, sizeof(number));
        label_list.Clear();
        Canvas label(label_list, label_bounds);
        label.Text(1, {int16_t((LabelWidth - size.width) / 2), 0}, number, LauncherTitleFont, Color::FromHex(0xffffff));
        RenderToSurface(rasterizer, Surface::FromAlpha8(sector.label.data(), LabelWidth, LabelHeight, LabelWidth),
                        label_list);
    }

    rasterizer.SetVectorScratch({_vector_scratch.data(), _vector_scratch.size() * sizeof(_vector_scratch[0])});
    static WheelAllocator allocator;
    if (_face.Create(allocator, caps.width, caps.height, caps.format) != RenderStatus::kOk) return;
    std::vector<DrawCmd> commands(1 + 2 * _options);
    DisplayList list(commands.data(), commands.size());
    Canvas canvas(list, _screen);
    recordFace(canvas);
    if (_face.RenderTo(rasterizer, list) != RenderStatus::kOk) {
        _face.Destroy();
        mclog::tagWarn("LuckyWheel", "static face render failed, using live draw");
        return;
    }
    std::vector<uint32_t> pointer_scratch(PointerScratchWords);
    _vector_scratch.swap(pointer_scratch);
    rasterizer.SetVectorScratch({_vector_scratch.data(), _vector_scratch.size() * sizeof(_vector_scratch[0])});
    std::vector<Sector>().swap(_sectors);
}

void WheelView::recordFace(Canvas& canvas) const
{
    canvas.FillRect(1, _screen, Background);
    for (int i = 0; i < _options; ++i) {
        const auto& sector = _sectors[i];
        canvas.FillPath(2 + i,
                        {SectorVerbs, sector.points.data(), std::size(SectorVerbs), uint16_t(sector.points.size())},
                        Paint::Solid(sector.color));
    }
    for (int i = 0; i < _options; ++i) {
        const auto& sector = _sectors[i];
        const auto label   = SurfaceView::FromAlpha8(sector.label.data(), LabelWidth, LabelHeight, LabelWidth);
        canvas.AlphaMaskTransform(20 + i, label, sector.label_transform, labelColor(sector.color));
    }
}

void WheelView::record(Canvas& canvas, uint32_t now)
{
    if (_spinning) {
        const auto elapsed = now - _spin_started_at;
        if (elapsed >= _spin_duration) {
            _rotation = normalize_degrees(_spin_target);
            _spinning = false;
        } else {
            const float t        = float(elapsed) / _spin_duration;
            const float progress = 1 - std::pow(1 - t, 3);
            _rotation            = std::lerp(_spin_start, _spin_target, progress);
        }
    }

    if (_face.Valid()) {
        canvas.BlitSurface(1, _face.View(), {0, 0}, _face.Version());
    } else {
        recordFace(canvas);
    }
    const float angle = std::round(normalize_degrees(_rotation) * 10.0f) * 0.1f;
    recordWheelPointerShape(canvas, _center, rotateAbout(_center, angle, 0, 0));
}

bool WheelView::startSpin(SpinDirection direction, uint32_t now)
{
    if (_spinning) return false;
    auto& random = app::Random::instance();
    if (direction == SpinDirection::Random) {
        direction = random.integer(0, 1) == 0 ? SpinDirection::Counterclockwise : SpinDirection::Clockwise;
    }
    const int sector       = random.integer(0, _options - 1);
    const int turns        = random.integer(SpinMinimumTurns, SpinMaximumTurns);
    const float width      = 360.0f / _options;
    const float center     = width * (sector + 0.5f);
    const float safe       = std::min(SectorEdgeSafeMax, width * SectorEdgeSafeRatio);
    const float half_range = width * 0.5f - safe;
    const float offset     = random.real(-half_range, half_range);

    _spin_start      = _rotation;
    _spin_target     = compute_signed_spin_target(_spin_start, center + offset, turns, direction);
    _spin_started_at = now;
    _spin_duration   = random.integer(SpinMinimumMs, SpinMaximumMs);
    _spinning        = true;
    return true;
}

}  // namespace view
