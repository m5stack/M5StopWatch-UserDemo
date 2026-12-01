/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "touch_grid.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace view {
namespace {

using namespace mcui::render;

constexpr float GridStep           = 48;
constexpr float MinScale           = 0.5f;
constexpr float MaxScale           = 4;
constexpr int MajorStep            = 4;
constexpr uint32_t FirstGridLineId = 1000;

}  // namespace

bool TouchGrid::update(const input::TouchContacts& contacts)
{
    if (_previous == contacts) return false;
    const auto previous = std::exchange(_previous, contacts);
    if (previous[0].active() != contacts[0].active() || previous[1].active() != contacts[1].active()) return false;

    if (contacts[0].active() && contacts[1].active()) {
        const auto distance = [](const input::TouchContacts& points) {
            return std::hypot(float(points[1].x - points[0].x), float(points[1].y - points[0].y));
        };
        const float next_scale = std::clamp(
            _scale * std::max(1.0f, distance(contacts)) / std::max(1.0f, distance(previous)), MinScale, MaxScale);
        const float factor = next_scale / _scale;
        const float old_x  = (previous[0].x + previous[1].x) * 0.5f;
        const float old_y  = (previous[0].y + previous[1].y) * 0.5f;
        // Keep the same grid location under the moving midpoint.
        _offset_x = (contacts[0].x + contacts[1].x) * 0.5f + (_offset_x - old_x) * factor;
        _offset_y = (contacts[0].y + contacts[1].y) * 0.5f + (_offset_y - old_y) * factor;
        _scale    = next_scale;
    } else {
        const size_t id = contacts[0].active() ? 0 : 1;
        _offset_x += contacts[id].x - previous[id].x;
        _offset_y += contacts[id].y - previous[id].y;
    }

    const float period = GridStep * MajorStep * _scale;
    _offset_x          = std::fmod(_offset_x, period);
    _offset_y          = std::fmod(_offset_y, period);
    return true;
}

void TouchGrid::draw(Canvas& canvas, const Rect& area, bool dimmed) const
{
    const auto minor = Color::FromHex(dimmed ? 0x171717 : 0x383838);
    const auto major = Color::FromHex(dimmed ? 0x232323 : 0x626262);
    const float step = GridStep * _scale;
    uint32_t id      = FirstGridLineId;
    const auto lines = [&](bool vertical, float origin, int begin, int end) {
        for (int index = std::ceil((begin - origin) / step);; ++index) {
            const int16_t at = std::lround(origin + index * step);
            if (at >= end) break;
            const bool is_major = index % MajorStep == 0;
            const int16_t width = is_major ? 2 : 1;
            const Rect line     = vertical ? Rect{at, area.y, width, area.height} : Rect{area.x, at, area.width, width};
            canvas.FillRect(id++, line, is_major ? major : minor);
        }
    };
    canvas.PushClip(area);
    lines(true, _offset_x, area.x, area.Right());
    lines(false, _offset_y, area.y, area.Bottom());
    canvas.PopClip();
}

}  // namespace view
