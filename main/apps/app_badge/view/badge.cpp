/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "view.h"

#include <algorithm>
#include <hal/hal.h>
#include <UiMontserrat24.h>
#include <LauncherTitleFont.h>
#include <mooncake_ui/render/canvas.h>

namespace {

using namespace mcui::render;

constexpr auto Black            = Color::FromHex(0x000000);
constexpr auto White            = Color::FromHex(0xffffff);
constexpr auto Hint             = Color::FromHex(0xd9d9d9);
constexpr auto Panel            = Color::FromHex(0x2b2b2b);
constexpr auto Border           = Color::FromHex(0x6a6a6a);
constexpr auto Confirm          = Color::FromHex(0x4ad78c);
constexpr auto ConfirmText      = Color::FromHex(0x0f5831);
constexpr auto Cancel           = Color::FromHex(0x515151);
constexpr int16_t LabelWidth    = 320;
constexpr int PressTransitionMs = 80;
constexpr std::size_t TextBytes = sizeof(DrawCmd::payload.text.text) - 1;
constexpr std::size_t MaxLines  = 8;

Rect centered(Rect parent, int16_t width, int16_t height, int x_offset = 0, int y_offset = 0)
{
    return {int16_t(parent.x + parent.width / 2 - width / 2 + x_offset),
            int16_t(parent.y + parent.height / 2 - height / 2 + y_offset), width, height};
}

Rect dialog_bounds(Rect screen)
{
    return centered(screen, 404, 202);
}

Rect button_bounds(Rect dialog, bool confirm)
{
    return centered(dialog, 148, 63, confirm ? -92 : 92, 36);
}

Color pressed_color(Color color, int press_ms)
{
    const int alpha  = press_ms * 35 / PressTransitionMs;
    const auto shade = [alpha](uint8_t channel) { return uint8_t((channel * (255 - alpha) + 127) / 255); };
    return Color::FromRgb(shade(color.r), shade(color.g), shade(color.b));
}

void draw_button(mcui::render::Canvas& canvas, uint32_t id, Rect box, Color color, int press_ms)
{
    const int grow     = (press_ms * 2 + PressTransitionMs / 2) / PressTransitionMs;
    const auto pressed = centered(box, box.width + 2 * grow, box.height + 2 * grow);
    canvas.RoundRect(id, pressed, pressed.height / 2, pressed_color(color, press_ms));
}

int text_width(std::string_view text, const BitmapFont& font)
{
    return font.MeasureText(text.data(), text.size()).width;
}

void draw_label(mcui::render::Canvas& canvas, uint32_t id, Rect box, const char* text, Color color)
{
    const auto width  = text_width(text, UiMontserrat24);
    const auto bounds = centered(box, width, UiMontserrat24.line_height);
    canvas.Text(id, {bounds.x, bounds.y}, text, UiMontserrat24, color);
}

std::size_t line_length(std::string_view text)
{
    const auto newline   = text.find('\n');
    const auto paragraph = text.substr(0, newline);
    if (text_width(paragraph, UiMontserrat24) <= LabelWidth) return paragraph.size();

    std::size_t fit        = 0;
    std::size_t last_space = 0;
    while (fit < paragraph.size() && text_width(paragraph.substr(0, fit + 1), UiMontserrat24) <= LabelWidth) {
        if (paragraph[fit] == ' ') last_space = fit;
        ++fit;
    }
    // The original label includes the wrap space in its centered line width.
    return last_space > 0 ? last_space + 1 : fit;
}

void draw_message(mcui::render::Canvas& canvas, Rect screen, std::string_view message, Color color)
{
    std::array<std::string_view, MaxLines> lines{};
    std::size_t count = 0;
    while (!message.empty() && count < lines.size()) {
        const auto length = line_length(message);
        lines[count++]    = message.substr(0, length);
        message.remove_prefix(length);
        if (!message.empty() && (message.front() == ' ' || message.front() == '\n')) {
            message.remove_prefix(1);
        }
    }
    const auto box = centered(screen, LabelWidth, UiMontserrat24.line_height * count);
    uint32_t id    = 10;
    for (std::size_t line = 0; line < count; ++line) {
        auto text   = lines[line];
        int x       = screen.width / 2 - text_width(text, UiMontserrat24) / 2;
        const int y = box.y + line * UiMontserrat24.line_height;
        while (!text.empty()) {
            const auto slice = text.substr(0, TextBytes);
            std::array<char, TextBytes + 1> chunk{};
            slice.copy(chunk.data(), slice.size());
            canvas.Text(id++, {int16_t(x), int16_t(y)}, chunk.data(), UiMontserrat24, color);
            x += text_width(slice, UiMontserrat24);
            text.remove_prefix(slice.size());
        }
    }
}

}  // namespace

namespace view {

BadgeView::BadgeView()
    : _caps(GetHAL().getMooncakeDisplay().Caps()),
      _gesture({_caps.width, _caps.height}, {.drag_threshold_px = 10, .long_press_ms = 400}),
      _strip(_caps.width * StripRows),
      _list(_commands.data(), _commands.size()),
      _compositor(GetHAL().getMooncakeDisplay(), _rasterizer,
                  {.mode              = RenderMode::kPartialStrip,
                   .primary_surface   = {_strip.data(), _caps.width, StripRows, _caps.width, _caps.format},
                   .prev_cmd_storage  = _previous.data(),
                   .prev_cmd_capacity = _previous.size()})
{
}

void BadgeView::loadImage(int direction)
{
    _has_image = GetHAL().loadBadgeImage(_image, _caps.format, direction);
    ++_image_version;
    render();
}

bool BadgeView::update()
{
    using namespace mcui::core;

    if (GetHAL().refreshMooncakeFrameIfNeeded(_compositor)) {
        _touch_down = false;
        _gesture.Reset();
        _buttons        = {};
        _press_progress = {};
        render();
    }
    const auto touch     = GetHAL().getTouchPoint();
    const Point point    = touch.num > 0 ? Point{int16_t(touch.x), int16_t(touch.y)} : _touch;
    const auto now       = GetHAL().millis();
    const bool has_input = touch.num > 0 || _touch_down;
    const auto type      = touch.num == 0 ? InputEventType::kPointerUp
                           : _touch_down  ? InputEventType::kPointerMove
                                          : InputEventType::kPointerDown;
    const InputEvent input{type, now, point};
    _touch       = point;
    _touch_down  = touch.num > 0;
    const int dt = std::min<uint32_t>(now - _last_update, PressTransitionMs);
    _last_update = now;

    if (!_confirming) {
        if (has_input) _gesture.ProcessPointer(input, nullptr, 0);
        // At the threshold Tick emits progress followed by the long-press event.
        GestureEvent events[2]{};
        if (_gesture.Tick(now, events, std::size(events)) == 2 && events[1].type == GestureType::kLongPress) {
            _gesture.Reset();
            _confirming = true;
            render();
        }
        return false;
    }

    bool repaint      = false;
    const Rect dialog = dialog_bounds({0, 0, _caps.width, _caps.height});
    for (std::size_t i = 0; i < _buttons.size(); ++i) {
        const bool edit   = i == 0;
        const auto bounds = button_bounds(dialog, edit);
        auto button_input = input;
        if (type == InputEventType::kPointerMove && !bounds.Contains({point.x, point.y, 1, 1})) {
            button_input.type = InputEventType::kPointerUp;
        }
        const auto tapped = UpdateClickable({.id = WidgetId(i + 1), .bounds = bounds}, &_buttons[i],
                                            has_input ? &button_input : nullptr, nullptr, 0, false);
        if (tapped.clicked) {
            _confirming     = false;
            _buttons        = {};
            _press_progress = {};
            if (!edit) render();
            return edit;
        }
        const int next = std::clamp(_press_progress[i] + (tapped.pressed ? dt : -dt), 0, PressTransitionMs);
        repaint |= next != _press_progress[i];
        _press_progress[i] = next;
    }
    if (repaint) render();
    return false;
}

void BadgeView::showEditorMessage(std::string_view message)
{
    const std::lock_guard lock(_editor_mutex);
    render(true, message);
}

void BadgeView::render(bool editor, std::string_view message)
{
    const Rect screen{0, 0, _caps.width, _caps.height};
    _list.Clear();
    mcui::render::Canvas canvas(_list, screen);
    canvas.FillRect(1, screen, editor ? Panel : Black);
    if (editor) {
        draw_message(canvas, screen, message, White);
    } else {
        if (_has_image) {
            const auto image  = _image.View();
            const auto bounds = centered(screen, image.width, image.height);
            canvas.BlitSurface(2, image, {bounds.x, bounds.y}, _image_version);
        } else {
            draw_message(canvas, screen, "Tap and hold to change image", Hint);
        }

        if (_confirming) {
            const auto dialog = dialog_bounds(screen);
            const auto edit   = button_bounds(dialog, true);
            const auto cancel = button_bounds(dialog, false);
            canvas.RoundRect(3, dialog, 58, Panel, 3, Border);
            canvas.Text(4, {int16_t(dialog.x + 52), int16_t(dialog.y + 43)}, "Enter badge edit?", LauncherTitleFont,
                        White);
            draw_button(canvas, 5, edit, Confirm, _press_progress[0]);
            draw_button(canvas, 6, cancel, Cancel, _press_progress[1]);
            draw_label(canvas, 7, edit, "Edit", pressed_color(ConfirmText, _press_progress[0]));
            draw_label(canvas, 8, cancel, "Cancel", pressed_color(White, _press_progress[1]));
        }
    }
    _compositor.RenderFrame(_list);
}

}  // namespace view
