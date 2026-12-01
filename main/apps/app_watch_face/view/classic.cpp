/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 * SPDX-License-Identifier: MIT
 */
#include "watch_face.h"
#include <classic_dial.h>
#include <StopwatchButtonFont.h>
#include <ArcClockFont.h>
#include <array>
#include <cmath>

using namespace mcui::render;

namespace view {
namespace {

template <int Pivot, int Length, int Radius>
PathView handShape()
{
    constexpr float left    = -Pivot;
    constexpr float right   = Length - Pivot;
    constexpr float r       = Radius;
    constexpr float tangent = r * 0.55228475f;
    static constexpr std::array verbs{
        PathVerb::kMoveTo, PathVerb::kLineTo,  PathVerb::kCubicTo, PathVerb::kCubicTo,
        PathVerb::kLineTo, PathVerb::kCubicTo, PathVerb::kCubicTo, PathVerb::kClose,
    };
    static constexpr std::array points{
        PointF{left + r, -r},
        PointF{right - r, -r},
        PointF{right - r + tangent, -r},
        PointF{right, -tangent},
        PointF{right, 0},
        PointF{right, tangent},
        PointF{right - r + tangent, r},
        PointF{right - r, r},
        PointF{left + r, r},
        PointF{left + r - tangent, r},
        PointF{left, tangent},
        PointF{left, 0},
        PointF{left, -tangent},
        PointF{left + r - tangent, -r},
        PointF{left + r, -r},
    };
    return {verbs.data(), points.data(), verbs.size(), points.size()};
}

class ClassicWatchFace final : public WatchFace {
public:
    bool record(Canvas& canvas, const WatchFaceFrame& frame) override
    {
        const auto& time = frame.time;
        const Point center{int16_t(frame.screen.width / 2), int16_t(frame.screen.height / 2)};
        canvas.FillRect(1, frame.screen, Color::FromHex(0x000000));
        if (_mode == 0) {
            const auto& dial = stopwatch_assets::ClassicDial;
            canvas.BlitSurface(62, dial, {int16_t(center.x - dial.width / 2), int16_t(center.y - dial.height / 2)});
        }
        if (_mode != 2) {
            for (int i = 0; i < 60; ++i) {
                const bool hour   = i % 5 == 0;
                const float angle = (i * 6 - 90) * WatchFacePi / 180;
                canvas.Line(2 + i, watchFacePolar(center, hour ? 196 : 210, angle), watchFacePolar(center, 224, angle),
                            2, Color::FromHex(hour ? 0x6E6E6E : 0x454545));
            }
        }
        if (_mode == 0) {
            char clock[6] = {};
            formatWatchFaceTime(clock, time);
            for (auto& c : clock)
                if (c == '0') c = 'O';
            drawWatchFaceText(canvas, 63, {center.x, int16_t(center.y + 104)}, clock, ArcClockFont,
                              Color::FromHex(0xD9D9D9));
            drawWatchFaceText(canvas, 64, {center.x, int16_t(center.y + 138)}, WatchFaceWeekdays[time.tm_wday],
                              StopwatchButtonFont, Color::FromHex(0x717171));
            const auto date_x = int16_t(center.x + 125);
            canvas.RoundRect(65, {int16_t(date_x - 24), int16_t(center.y - 17), 48, 34}, 17, Color::FromHex(0x101010));
            char date[3] = {};
            std::strftime(date, sizeof(date), "%d", &time);
            for (auto& c : date)
                if (c == '0') c = 'O';
            drawWatchFaceText(canvas, 66, {date_x, center.y}, date, StopwatchButtonFont, Color::FromHex(0x8B8B8B));
        }

        const auto hand = [&](uint32_t id, PathView shape, Color color, double degrees) {
            const float angle    = std::round(degrees * 10.0) * WatchFacePi / 1800.0f;
            const auto transform = Matrix2D::Multiply(Matrix2D::Translate(center.x, center.y), Matrix2D::Rotate(angle));
            canvas.FillPath(id, shape, Paint::Solid(color), FillRule::kNonZero, transform);
        };
        const double minute  = time.tm_min + time.tm_sec / 60.0;
        constexpr auto white = Color::FromHex(0xFFFFFF);
        constexpr auto red   = Color::FromHex(0xFF454A);
        hand(67, handShape<12, 126, 7>(), white, (time.tm_hour % 12 + minute / 60.0) * 30 - 90);
        hand(68, handShape<19, 190, 4>(), white, minute * 6 - 90);
        hand(69, handShape<29, 240, 2>(), red, time.tm_sec * 6 - 90);
        constexpr int CapRadius = 7;
        canvas.RoundRect(70,
                         {int16_t(center.x - CapRadius), int16_t(center.y - CapRadius), 2 * CapRadius, 2 * CapRadius},
                         CapRadius, red);
        return false;
    }

    bool tap() override
    {
        _mode = (_mode + 1) % 3;
        return true;
    }

private:
    int _mode = 0;
};

}  // namespace

std::unique_ptr<WatchFace> makeClassicWatchFace()
{
    return std::make_unique<ClassicWatchFace>();
}

}  // namespace view
