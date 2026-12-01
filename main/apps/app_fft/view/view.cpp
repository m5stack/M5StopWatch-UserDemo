/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "view.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <hal/hal.h>
#include <FftUnitFont.h>
#include <UiMontserrat28.h>
#include <mooncake_ui/render/canvas.h>

namespace {

using namespace mcui::render;

constexpr auto BackgroundColor = Color::FromHex(0x1F1528);
constexpr auto DiscColor       = Color::FromHex(0xF8C6E7);
constexpr auto FrequencyColor  = Color::FromHex(0xAE5D92);
constexpr auto UnitColor       = Color::FromHex(0xD586BA);
constexpr auto QuietBar        = Color::FromHex(0xC19BFF);
constexpr auto MidBar          = Color::FromHex(0xE97AE0);
constexpr auto LoudBar         = Color::FromHex(0xFF66BC);

constexpr int MaxColorRadius = 156;
constexpr int BandsPerGroup  = 5;
constexpr int AngleStep      = 180 / view::FftView::BandCount;
constexpr std::array<int, 4> BandWidths{20, 8, 4, 2};
constexpr std::array<int, 10> Variations{994, 285, 553, 11, 792, 707, 966, 641, 852, 827};
constexpr std::array BarPath{PathVerb::kMoveTo, PathVerb::kLineTo, PathVerb::kLineTo, PathVerb::kLineTo,
                             PathVerb::kClose};

// Match the original display cadence and color interpolation on each target.
#ifdef ESP_PLATFORM
constexpr uint32_t RefreshMs   = 33;
constexpr int ColorMixRounding = 128;
#else
constexpr uint32_t RefreshMs   = 16;
constexpr int ColorMixRounding = 0;
#endif

int fixed_sine(int degrees)
{
    constexpr double radians_per_degree = 3.14159265358979323846 / 180.0;
    return std::lround(std::sin(degrees * radians_per_degree) * 32768.0);
}

int scale_trig(int component, int radius)
{
    return (component * radius + 16383) >> 15;
}

Color mix_color(Color from, Color to, int progress)
{
    const auto mix = [progress](uint8_t a, uint8_t b) {
        return uint8_t((a * (255 - progress) + b * progress + ColorMixRounding) / 255);
    };
    return {mix(from.r, to.r), mix(from.g, to.g), mix(from.b, to.b), 255};
}

Color bar_color(int radius)
{
    if (radius > MaxColorRadius) return LoudBar;
    if (radius > 100) return mix_color(MidBar, LoudBar, (radius - 100) * 255 / (MaxColorRadius - 100));
    return mix_color(QuietBar, MidBar, std::max(0, radius - 80) * 255 / 20);
}

void draw_centered_label(mcui::render::Canvas& canvas, uint32_t id, Rect disc, int y_offset, const char* text,
                         const BitmapFont& font, Color color)
{
    const auto size = font.MeasureText(text, 16);
    canvas.Text(id,
                {int16_t(disc.x + disc.width / 2 - size.width / 2),
                 int16_t(disc.y + disc.height / 2 - size.height / 2 + y_offset)},
                text, font, color);
}

}  // namespace

namespace view {

FftView::FftView()
    : _caps(GetHAL().getMooncakeDisplay().Caps()),
      _strip(_caps.width * StripRows),
      _vector_scratch(_caps.width + 256),
      _list(_commands.data(), _commands.size()),
      _compositor(GetHAL().getMooncakeDisplay(), _rasterizer,
                  {.mode              = RenderMode::kPartialStrip,
                   .primary_surface   = {_strip.data(), _caps.width, StripRows, _caps.width, _caps.format},
                   .prev_cmd_storage  = _previous.data(),
                   .prev_cmd_capacity = _previous.size(),
                   .clear_color       = BackgroundColor})
{
    _radii.fill(RestRadius);
    _rasterizer.SetVectorScratch({_vector_scratch.data(), _vector_scratch.size() * sizeof(float)});
}

void FftView::update(const SpectrumBands& bands, float peak_frequency_hz)
{
    if (GetHAL().refreshMooncakeFrameIfNeeded(_compositor)) {
        _touch_down  = false;
        _needs_frame = true;
    }
    const Rect screen{0, 0, _caps.width, _caps.height};
    const auto touch = GetHAL().getTouchPoint();
    if (touch.num > 0) {
        _touch_down = screen.Contains({int16_t(touch.x), int16_t(touch.y), 1, 1});
    } else if (_touch_down) {
        _touch_down  = false;
        _show_labels = !_show_labels;
        _needs_frame = true;
    }

    for (std::size_t i = 0; i < BandCount; ++i) {
        const float target   = std::clamp(bands[i], 0.0f, 1.0f);
        const float delta    = target - _display_bands[i];
        const float movement = delta * (delta > 0.0f ? 0.60f : 0.36f);
        _display_bands[i] += movement;
        _redraw_spectrum |= std::fabs(movement) > 0.0015f;
    }

    updateReducedBands();
    updateMotion();

    const float pulse = std::clamp(_reduced_bands[0] * 0.08f + _reduced_bands[1] * 0.025f, 0.0f, 0.1f);
    _disc_scale += (1.0f + pulse - _disc_scale) * 0.40f;
    const int disc_size = std::lround(DiscSize * _disc_scale);
    _needs_frame |= _disc_size != disc_size;
    _disc_size = disc_size;

    std::array<char, 16> frequency{};
    std::snprintf(frequency.data(), frequency.size(), "%.0f", std::max(0.0f, peak_frequency_hz));
    _needs_frame |= _show_labels && _frequency != frequency;
    _frequency = frequency;

    // Sample on each App update. Coalesce display work to the legacy refresh cadence.
    const uint32_t now     = GetHAL().millis();
    const uint32_t elapsed = now - _last_frame_ms;
    if ((_needs_frame || _redraw_spectrum) && elapsed >= RefreshMs) {
        render();
        _last_frame_ms = now - elapsed % RefreshMs;
    }
}

void FftView::updateReducedBands()
{
    for (std::size_t band = 0; band < ReducedBandCount; ++band) {
        float weighted_sum = 0.0f;
        float weight_sum   = 0.0f;
        for (int i = 0; i < BandsPerGroup; ++i) {
            const float weight = 1.0f - float(i) / (BandsPerGroup - 1) * 0.35f;
            weighted_sum += _display_bands[band * BandsPerGroup + i] * weight;
            weight_sum += weight;
        }
        _reduced_bands[band] = weighted_sum / weight_sum;
    }
}

void FftView::updateMotion()
{
    _blend += 0.035f;
    if (_blend >= 1.0f) {
        _blend -= 1.0f;
        _variation = (_variation + 1) % Variations.size();
    }

    if (_bass_cooldown > 0) --_bass_cooldown;
    const float bass = _reduced_bands[0];
    if (bass > 0.84f && _bass_cooldown == 0) {
        _bass_cooldown = 14;
        if (++_bass_hits == 3) {
            _bass_hits = 0;
            _variation = (_variation + 1) % Variations.size();
        }
    }
    if (bass < 0.12f) _rotation = (_rotation + 1) % BandCount;
}

void FftView::updateRadii()
{
    static const auto envelope = [] {
        std::array<std::array<int, BandCount>, ReducedBandCount> result{};
        for (std::size_t band = 0; band < ReducedBandCount; ++band) {
            const int width = BandWidths[band];
            for (int i = 0; i < width; ++i) {
                const int index     = (int(band) * BandsPerGroup - width / 2 + i + int(BandCount)) % BandCount;
                result[band][index] = scale_trig(fixed_sine(i * 360 / width + 270), 180) + 180;
            }
        }
        return result;
    }();

    std::array<int, BandCount> profile;
    profile.fill(RestRadius);
    for (std::size_t band = 0; band < ReducedBandCount; ++band) {
        const int amplitude = (MaxColorRadius - RestRadius) * std::clamp(_reduced_bands[band], 0.0f, 1.0f);
        for (std::size_t i = 0; i < BandCount; ++i) {
            profile[i] += (amplitude * envelope[band][i]) >> 9;
        }
    }

    const int offset      = Variations[_variation] + _rotation;
    const int next_offset = Variations[(_variation + 1) % Variations.size()] + _rotation;
    for (std::size_t i = 0; i < BandCount; ++i) {
        const int start = profile[(i + offset) % BandCount];
        const int end   = profile[(i + next_offset) % BandCount];
        _radii[i]       = start + (end - start) * _blend;
    }
}

void FftView::render()
{
    if (_redraw_spectrum) updateRadii();

    static const auto directions = [] {
        std::array<std::array<int, 4>, BandCount> result{};
        for (std::size_t i = 0; i < BandCount; ++i) {
            const int a = int(i) * AngleStep + 91;
            const int b = int(i) * AngleStep + 90 + AngleStep - 1;
            result[i]   = {fixed_sine(a + 90), fixed_sine(a), fixed_sine(b + 90), fixed_sine(b)};
        }
        return result;
    }();

    const Rect screen{0, 0, _caps.width, _caps.height};
    const float cx = screen.width / 2;
    const float cy = screen.height / 2;
    _list.Clear();
    mcui::render::Canvas canvas(_list, screen);
    canvas.FillRect(1, screen, BackgroundColor);
    for (std::size_t i = 0; i < BandCount; ++i) {
        const int radius      = _radii[i];
        const auto& direction = directions[i];
        const float x1        = scale_trig(direction[0], radius);
        const float y1        = scale_trig(direction[1], radius);
        const float x2        = scale_trig(direction[2], radius);
        const float y2        = scale_trig(direction[3], radius);
        // The opaque disc hides the triangle tips. Stop well inside its minimum radius.
        const float inner = 64.0f / radius;
        const auto paint  = Paint::Solid(bar_color(radius));
        for (std::size_t side = 0; side < 2; ++side) {
            const float sign        = side == 0 ? 1.0f : -1.0f;
            const std::size_t index = i * 2 + side;
            auto& points            = _vertices[index];
            points                  = {{{cx + sign * x1, cy + y1},
                                        {cx + sign * x2, cy + y2},
                                        {cx + sign * x2 * inner, cy + y2 * inner},
                                        {cx + sign * x1 * inner, cy + y1 * inner}}};
            const PathView path{BarPath.data(), points.data(), uint16_t(BarPath.size()), uint16_t(points.size())};
            canvas.FillPath(2 + index, path, paint, FillRule::kNonZero, Matrix2D::Identity(), radius);
        }
    }

    const Rect disc{int16_t(screen.width / 2 - _disc_size / 2), int16_t(screen.height / 2 - _disc_size / 2),
                    int16_t(_disc_size), int16_t(_disc_size)};
    canvas.RoundRect(CommandCount - 2, disc, _disc_size / 2, DiscColor);
    if (_show_labels) {
        draw_centered_label(canvas, CommandCount - 1, disc, -4, _frequency.data(), UiMontserrat28, FrequencyColor);
        draw_centered_label(canvas, CommandCount, disc, 24, "Hz", FftUnitFont, UnitColor);
    }
    const auto stats = _compositor.RenderFrame(_list);
    _needs_frame     = stats.status != RenderStatus::kOk && stats.status != RenderStatus::kIdle;
    _redraw_spectrum = false;
}

}  // namespace view
