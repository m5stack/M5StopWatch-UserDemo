/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "view.h"
#include <LauncherTitleFont.h>
#include <hal/hal.h>
#include <UiMontserrat28.h>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace view {
namespace {

using namespace mcui::core;
using namespace mcui::kit;
using namespace mcui::render;

constexpr int16_t RollerHeight  = 164;
constexpr int16_t RowHeight     = 46;
constexpr int16_t ControlWidth  = 374;
constexpr int16_t ButtonHeight  = 130;
constexpr int16_t PressOverflow = 2;
constexpr Color Background      = Color::FromHex(0x3b3b3b);
constexpr Color White           = Color::FromHex(0xffffff);
constexpr Color Ok              = Color::FromHex(0x4ad78c);
constexpr Color OkText          = Color::FromHex(0x0f5831);
constexpr std::array Options{"2",  "3",  "4",  "5",  "6",  "7",  "8",  "9", "10",
                             "11", "12", "13", "14", "15", "16", "17", "18"};

void centerText(Canvas& canvas, uint32_t id, int x, int y, const char* text, const BitmapFont& font, Color color)
{
    const auto size = font.MeasureText(text, std::strlen(text));
    canvas.Text(id, {int16_t(x - size.width / 2), int16_t(y)}, text, font, color);
}

void drawRoller(Canvas& canvas, WidgetId id, const Rect& bounds, const RollerProps& props, const RollerResult& state,
                const Theme&, void*)
{
    canvas.RoundRect(SubDrawId(id, 0), bounds, 52, Color::FromHex(0x4c4c4c));
    const int center_y = bounds.y + bounds.height / 2;
    const int center_x = bounds.x + bounds.width / 2;
    canvas.FillRect(SubDrawId(id, 1), {bounds.x, int16_t(center_y - 23), bounds.width, 47}, Color::FromHex(0x737373));

    const int row = int(std::floor(state.visual_index));
    for (int i = std::max(0, row - 2); i < std::min(int(props.option_count), row + 4); ++i) {
        const int y =
            center_y + std::lround((i - state.visual_index) * props.item_height) - UiMontserrat28.line_height / 2;
        if (y + UiMontserrat28.line_height <= bounds.y || y >= bounds.Bottom()) continue;
        centerText(canvas, SubDrawId(id, 2 + i), center_x, y, props.options[i], UiMontserrat28, White);
    }
}

void drawOk(Canvas& canvas, WidgetId id, const Rect& bounds, const ButtonProps& props, const ClickableResult& state,
            const Theme&, void*)
{
    const int inset = state.pressed ? 0 : PressOverflow;
    const Rect box{int16_t(bounds.x + inset), int16_t(bounds.y + inset), int16_t(bounds.width - 2 * inset),
                   int16_t(bounds.height - 2 * inset)};
    canvas.RoundRect(SubDrawId(id, 0), box, box.height / 2, Ok);
    centerText(canvas, SubDrawId(id, 1), bounds.x + bounds.width / 2,
               bounds.y + (bounds.height - UiMontserrat28.line_height) / 2, props.label, UiMontserrat28, OkText);
}

int centeredIndex(const RollerState& roller)
{
    return std::clamp(int(std::lround(roller.visual_offset / RowHeight)), 0, int(Options.size()) - 1);
}

}  // namespace

LuckyWheelView::LuckyWheelView()
    : _caps(GetHAL().getMooncakeDisplay().Caps()),
      _screen{0, 0, _caps.width, _caps.height},
      _gesture({_caps.width, _caps.height}, {.drag_threshold_px = 10}),
      _state(_slots.data(), _slots.size()),
      _hits{HitRegistry(_hit_storage[0].data(), HitCount), HitRegistry(_hit_storage[1].data(), HitCount)},
      _strip(size_t(_caps.width) * StripRows),
      _list(_commands.data(), _commands.size()),
      _compositor(GetHAL().getMooncakeDisplay(), _rasterizer,
                  {.mode              = RenderMode::kPartialStrip,
                   .primary_surface   = {_strip.data(), _caps.width, StripRows, _caps.width, _caps.format},
                   .prev_cmd_storage  = _previous.data(),
                   .prev_cmd_capacity = _previous.size()})
{
}

void LuckyWheelView::startSpin(SpinDirection direction)
{
    if (_wheel && _wheel->startSpin(direction, GetHAL().millis())) _needs_frame = true;
}

void LuckyWheelView::update()
{
    auto& hal      = GetHAL();
    const auto now = hal.millis();
    if (hal.refreshMooncakeFrameIfNeeded(_compositor)) {
        _gesture.Reset();
        _state.Clear();
        _touch_down       = false;
        _wait_for_release = true;
        if (!_wheel && _roller.IsActive()) {
            if (!_roller.has_target) _count_index = centeredIndex(_roller);
            _roller.SnapTo(_count_index, RowHeight);
        }
        _needs_frame = true;
    }
    const auto touch = hal.getTouchPoint();
    if (touch.num == 0) _wait_for_release = false;
    const bool down      = touch.num > 0 && !_wait_for_release;
    const Point position = down ? Point{int16_t(touch.x), int16_t(touch.y)} : _position;
    const bool changed   = down != _touch_down || (down && (position.x != _position.x || position.y != _position.y));
    const auto dt        = now - _last_frame;
    const bool animating = _wheel ? _wheel->isSpinning() : _roller.IsActive() && !_roller.dragging;
    if (!_needs_frame && !changed && (!animating || dt < 16)) return;

    const InputEvent input{
        down ? (_touch_down ? InputEventType::kPointerMove : InputEventType::kPointerDown) : InputEventType::kPointerUp,
        now, position};
    GestureEvent gestures[2]{};
    const auto count = changed ? _gesture.ProcessPointer(input, gestures, std::size(gestures)) : 0;
    _touch_down      = down;
    _position        = position;
    _last_frame      = now;
    _needs_frame     = false;

    _list.Clear();
    Canvas canvas(_list, _screen);
    if (_wheel) {
        if (count && gestures[0].type == GestureType::kTap) _wheel->startSpin(SpinDirection::Random, now);
        _wheel->record(canvas, now);
    } else if (drawSelection(canvas, changed ? &input : nullptr, count ? &gestures[0] : nullptr,
                             std::min(dt, uint32_t{40}))) {
        if (_roller.IsActive() && !_roller.has_target) _count_index = centeredIndex(_roller);
        _wheel = std::make_unique<WheelView>(_rasterizer, _caps, _count_index + 2);
        _list.Clear();
        _wheel->record(canvas, now);
    }
    _compositor.RenderFrame(_list);
}

bool LuckyWheelView::drawSelection(Canvas& canvas, const InputEvent* input, const GestureEvent* gesture, uint32_t dt)
{
    constexpr int16_t WheelPanelHeight = 466;
    constexpr int16_t RollerTop        = 138;
    constexpr int16_t ButtonTop        = 343;
    const auto top                     = (_caps.height - WheelPanelHeight) / 2;
    const int left                     = (_caps.width - ControlWidth) / 2;
    const Theme theme{.bg = Background, .gap = 0, .animate_widgets = true};
    const StyleHooks styles{.draw_button = drawOk, .draw_roller = drawRoller};
    _state.BeginFrame(++_frame);
    auto& next = _hits[1 - _active_hits];
    next.Clear();
    const Rect layout{0, 0, _caps.width, int16_t(top + ButtonTop + ButtonHeight + PressOverflow)};
    PageBuilder page({.canvas      = &canvas,
                      .viewport    = layout,
                      .state_store = &_state,
                      .prev_hits   = &_hits[_active_hits],
                      .next_hits   = &next,
                      .input       = input,
                      .gesture     = gesture,
                      .dt_ms       = dt,
                      .theme       = &theme,
                      .styles      = &styles});
    page.ClearBackground();
    centerText(canvas, 1, _caps.width / 2, top + 75, "Number of Options", LauncherTitleFont, White);

    page.Spacer(top + RollerTop);
    page.HStack({.gap = 0, .height = RollerHeight}, [&] {
        page.Spacer(left);
        page.Roller({.id           = 2,
                     .options      = Options.data(),
                     .option_count = Options.size(),
                     .selected     = Binding<int>::FromPointer(&_count_index),
                     .state        = &_roller,
                     .visible_rows = 5,
                     .item_height  = RowHeight,
                     .width        = ControlWidth,
                     .height       = RollerHeight});
    });

    bool confirmed = false;
    page.Spacer(ButtonTop - RollerTop - RollerHeight - PressOverflow);
    page.HStack({.gap = 0, .height = ButtonHeight + 2 * PressOverflow}, [&] {
        page.Spacer(left - PressOverflow);
        confirmed = page.Button({.id     = 3,
                                 .label  = "OK",
                                 .width  = ControlWidth + 2 * PressOverflow,
                                 .height = ButtonHeight + 2 * PressOverflow})
                        .clicked;
    });
    _active_hits = 1 - _active_hits;
    return confirmed;
}

}  // namespace view
