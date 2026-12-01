/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <hal/touch_contacts.h>
#include <mooncake_ui/render/canvas.h>

namespace view {

class TouchGrid {
public:
    TouchGrid(int center_x = 0, int center_y = 0) : _offset_x(center_x), _offset_y(center_y)
    {
    }
    bool update(const input::TouchContacts& contacts);
    void draw(mcui::render::Canvas& canvas, const mcui::render::Rect& area, bool dimmed) const;

private:
    input::TouchContacts _previous{};
    float _offset_x;
    float _offset_y;
    float _scale = 1;
};

}  // namespace view
