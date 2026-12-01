/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "watch_face.h"
#include <UiCommissioner108.h>
#include <WatchFaceTipsFont.h>
#include <mooncake_ui/core/animator.h>
#include <cmath>

using namespace mcui::render;

namespace view {
namespace {

constexpr uint32_t TipsDurationMs = 3000;
constexpr mcui::core::SpringConfig OrbitSpring{.stiffness = 305.0f, .damping = 20.9f, .rest_epsilon = 0.03f};

struct Theme {
    uint32_t backgroundColor;
    uint32_t ballColor;
    uint32_t timeColor;
    uint32_t dateColor;
};

constexpr std::array<Theme, 10> _themes = {
    Theme{0x000000, 0xA0A0A0, 0xFFFFFF, 0xA0A0A0},  //
    Theme{0xEEEEEE, 0x525252, 0x484848, 0x525252},  //
    Theme{0xC2EFEB, 0x6A938F, 0x566E6C, 0x6A938F},  //
    Theme{0xEEE0CB, 0x948063, 0x6A5E4D, 0x948063},  //
    Theme{0xB1CC74, 0x668323, 0x4B5E20, 0x668323},  //
    Theme{0x8A89C0, 0xCBCBFF, 0xDFDEFF, 0xCBCBFF},  //
    Theme{0xF26419, 0xFFD3BC, 0xFFEFE6, 0xFFD3BC},  //
    Theme{0xF2D7EE, 0xA4789D, 0x83627E, 0xA4789D},  //
    Theme{0x048A81, 0x70CFC9, 0xB1FFFA, 0x70CFC9},  //
    Theme{0x9DB4C0, 0xDCF3FF, 0xECF8FF, 0xDCF3FF},  //
};

class SimpleWatchFace final : public WatchFace {
public:
    bool record(Canvas& canvas, const WatchFaceFrame& frame) override
    {
        const auto& screen = frame.screen;
        const Point center{int16_t(screen.width / 2), int16_t(screen.height / 2)};
        const auto& colors = _themes[_theme_index];

        _orbit.Step(frame.dt_ms, OrbitSpring);
        if (_second != frame.time.tm_sec) {
            if (!_orbit.active && std::abs(_orbit.target) >= 360.0f) {
                _orbit.SnapTo(std::fmod(_orbit.target, 360.0f));
            }
            const float next   = frame.time.tm_sec * 6.0f;
            const float target = _second < 0 ? next : _orbit.target + std::remainder(next - _orbit.target, 360.0f);
            _orbit.SetTarget(target);
            _second = frame.time.tm_sec;
        }

        canvas.FillRect(1, screen, Color::FromHex(colors.backgroundColor));
        char clock[6] = {};
        formatWatchFaceTime(clock, frame.time);
        drawWatchFaceText(canvas, 2, {center.x, int16_t(center.y - 24)}, clock, UiCommissioner108,
                          Color::FromHex(colors.timeColor));
        drawWatchFaceDate(canvas, 3, {center.x, int16_t(center.y + 57)}, frame.time, Color::FromHex(colors.dateColor));

        _tips_visible = frame.elapsed_ms < TipsDurationMs;
        if (_tips_visible) {
            const int half_line = WatchFaceTipsFont.line_height / 2;
            drawWatchFaceText(canvas, 4, {center.x, int16_t(center.y + 130 - half_line)}, "Long press",
                              WatchFaceTipsFont, Color::FromHex(0xEAE48D));
            drawWatchFaceText(canvas, 5, {center.x, int16_t(center.y + 130 + half_line)}, "to toggle second dot",
                              WatchFaceTipsFont, Color::FromHex(0xEAE48D));
        }
        if (_show_ball) {
            const auto ball = watchFacePolar(center, 214, (_orbit.value - 90.0f) * WatchFacePi / 180.0f);
            canvas.RoundRect(6, {int16_t(ball.x - 7), int16_t(ball.y - 7), 14, 14}, 7,
                             Color::FromHex(colors.ballColor));
        }
        return _show_ball && _orbit.active;
    }

    bool needsRedraw(uint32_t elapsed_ms) const override
    {
        return _tips_visible && elapsed_ms >= TipsDurationMs;
    }

    bool tap() override
    {
        _theme_index = (_theme_index + 1) % _themes.size();
        return true;
    }

    bool longPress() override
    {
        _show_ball = !_show_ball;
        return true;
    }

private:
    mcui::core::SpringState _orbit{};
    int _second         = -1;
    size_t _theme_index = 0;
    bool _tips_visible  = false;
    bool _show_ball     = true;
};

}  // namespace

std::unique_ptr<WatchFace> makeSimpleWatchFace()
{
    return std::make_unique<SimpleWatchFace>();
}

}  // namespace view
