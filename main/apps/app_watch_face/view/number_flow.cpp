/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "watch_face.h"
#include <WatchFaceNumberFont.h>
#include <algorithm>
#include <mooncake_ui/kit/builder.h>

using namespace mcui::render;
using namespace mcui::kit;

namespace view {
namespace {

constexpr int16_t PanelWidth  = 100;
constexpr int16_t PanelHeight = 132;
constexpr int16_t PanelGap    = 17;
constexpr int16_t RowWidth    = 3 * PanelWidth + 2 * PanelGap;
constexpr mcui::core::SpringConfig EntrySpring{.stiffness = 76.0f, .damping = 15.0f, .rest_epsilon = 0.02f};
constexpr mcui::core::SpringConfig DigitSpring{.stiffness = 210.0f, .damping = 23.0f, .rest_epsilon = 0.02f};

struct FaceColors {
    uint32_t backgroundColor;
    uint32_t panelColor;
    uint32_t timeColor;
    uint32_t dateColor;
};

constexpr std::array<FaceColors, 10> _themes = {
    FaceColors{0x000000, 0x1A1919, 0xFFFFFF, 0xA0A0A0},  //
    FaceColors{0xEEEEEE, 0xE4E3E3, 0x484848, 0x525252},  //
    FaceColors{0xC2EFEB, 0xB1E1DD, 0x566E6C, 0x6A938F},  //
    FaceColors{0xEEE0CB, 0xD9CAB2, 0x6A5E4D, 0x948063},  //
    FaceColors{0xB1CC74, 0xA4BD6B, 0x4B5E20, 0x668323},  //
    FaceColors{0x8A89C0, 0x8180B4, 0xDFDEFF, 0xCBCBFF},  //
    FaceColors{0xF26419, 0xF6722C, 0xFFEFE6, 0xFFD3BC},  //
    FaceColors{0xF2D7EE, 0xE9C9E5, 0x83627E, 0xA4789D},  //
    FaceColors{0x048A81, 0x05968C, 0xB1FFFA, 0x70CFC9},  //
    FaceColors{0x9DB4C0, 0x92A8B3, 0xECF8FF, 0xDCF3FF},  //
};

class NumberFlowWatchFace final : public WatchFace {
public:
    bool record(Canvas& canvas, const WatchFaceFrame& frame) override
    {
        const auto& screen = frame.screen;
        const auto& colors = _themes[_theme_index];
        canvas.FillRect(1, screen, Color::FromHex(colors.backgroundColor));
        const Rect row{int16_t((screen.width - RowWidth) / 2), int16_t((screen.height - PanelHeight) / 2 - 22),
                       RowWidth, PanelHeight};
        for (size_t i = 0; i < _states.size(); ++i) {
            const Rect panel{int16_t(row.x + int(i) * (PanelWidth + PanelGap)), row.y, PanelWidth, PanelHeight};
            canvas.RoundRect(2 + i, panel, 42, Color::FromHex(colors.panelColor));
        }

        const Theme theme{
            .text_primary = Color::FromHex(colors.timeColor), .title_font = &WatchFaceNumberFont, .title_scale = 1};
        const auto& time  = frame.time;
        const auto values = _show_zero ? std::array{0, 0, 0} : std::array{time.tm_hour, time.tm_min, time.tm_sec};
        // Time spent idle belongs to the previous value, so a new animation starts at dt = 0.
        const auto dt      = _digits_animating ? std::min(frame.dt_ms, uint32_t{40}) : 0;
        bool animating     = false;
        const auto& spring = _entering ? EntrySpring : DigitSpring;
        PageBuilder page({.canvas = &canvas, .viewport = row, .dt_ms = dt, .theme = &theme});
        page.HStack({.gap = PanelGap, .height = PanelHeight}, [&] {
            for (size_t i = 0; i < values.size(); ++i) {
                const auto result = page.NumberFlow({.id                 = mcui::core::WidgetId(10 + i),
                                                     .value              = double(values[i]),
                                                     .min_integer_digits = 2,
                                                     .align              = TextAlign::kCenter,
                                                     .stagger_ms         = 0,
                                                     .spring             = spring,
                                                     .state              = &_states[i],
                                                     .width              = PanelWidth,
                                                     .height             = PanelHeight,
                                                     .motion             = MotionMode::kEnabled});
                animating |= result.animating;
            }
        });
        const bool needs_frame = _show_zero || animating;
        _show_zero             = false;
        _digits_animating      = animating;
        _entering &= needs_frame && frame.elapsed_ms < 650;

        drawWatchFaceDate(canvas, 5, {int16_t(screen.width / 2), int16_t(screen.height / 2 + 76)}, time,
                          Color::FromHex(colors.dateColor));
        return needs_frame;
    }

    bool tap() override
    {
        _theme_index = (_theme_index + 1) % _themes.size();
        return true;
    }

private:
    std::array<NumberFlowState, 3> _states{};
    size_t _theme_index    = 0;
    bool _show_zero        = true;
    bool _digits_animating = false;
    bool _entering         = true;
};

}  // namespace

std::unique_ptr<WatchFace> makeNumberFlowWatchFace()
{
    return std::make_unique<NumberFlowWatchFace>();
}

}  // namespace view
