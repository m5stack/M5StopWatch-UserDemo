/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "view.h"
#include <apps/common/dialog_panel.h>
#include <UiCommissioner108.h>
#include <LauncherTitleFont.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <UiMontserrat24.h>
#include <UiMontserrat28.h>
#include <mooncake_log.h>
#include <new>

namespace {

using namespace mcui::core;
using namespace mcui::kit;
using namespace mcui::render;

constexpr auto Black               = Color::FromHex(0);
constexpr auto White               = Color::FromHex(0xffffff);
constexpr auto Green               = Color::FromHex(0x4ad78c);
constexpr auto DarkGreen           = Color::FromHex(0x0f5831);
constexpr auto Gray                = Color::FromHex(0x4c4c4c);
constexpr auto ScrollId            = HashId("settings-scroll");
constexpr auto SliderId            = HashId("settings-level");
constexpr auto OkId                = HashId("settings-ok");
constexpr auto WifiSwitchId        = HashId("settings-wifi-enabled");
constexpr auto TouchTestOkId       = HashId("settings-touch-test-ok");
constexpr int16_t ButtonWidth      = 374;
constexpr int16_t MenuButtonHeight = 119;
constexpr int16_t MenuCornerRadius = MenuButtonHeight / 2;
constexpr size_t MenuCapPixels     = size_t(MenuCornerRadius) * MenuButtonHeight;
constexpr int16_t SliderY          = 208;
constexpr int16_t SliderHeight     = 34;
constexpr int16_t SliderWidth      = ButtonWidth + SliderHeight;
constexpr int16_t PressOverflow    = 2;
constexpr int SliderPadding        = SliderHeight / 2;
constexpr int DragThreshold        = 10;
constexpr ScrollConfig MenuScroll{.deceleration = 6.0f, .min_velocity = 5.0f, .max_overscroll = 40.0f};

struct SettingsStyles {
    UiStateStore& state;
    const uint16_t* menu_caps;
    PixelFormat format;
};

std::unique_ptr<uint16_t[]> render_menu_caps(SoftwareRasterizer& rasterizer, PixelFormat format)
{
    auto pixels = std::unique_ptr<uint16_t[]>(new (std::nothrow) uint16_t[2 * MenuCapPixels]);
    if (!pixels) return {};

    constexpr Rect cap{0, 0, MenuCornerRadius, MenuButtonHeight};
    const Surface left{pixels.get(), cap.width, cap.height, cap.width, format};
    DrawCmd command{};
    DisplayList list(&command, 1);
    mcui::render::Canvas canvas(list, cap);
    canvas.RoundRect(1, {0, 0, ButtonWidth, MenuButtonHeight}, MenuCornerRadius, Gray);
    if (RenderToSurface(rasterizer, left, list, Black) != RenderStatus::kOk) return {};

    for (int y = 0; y < cap.height; ++y) {
        const auto* row = left.RowPtr(y);
        std::reverse_copy(row, row + cap.width, pixels.get() + MenuCapPixels + y * cap.width);
    }
    return pixels;
}

Rect centered_box(int16_t width, int y, int16_t w, int16_t h)
{
    return {int16_t(width / 2 - w / 2), int16_t(y), w, h};
}

Color shade(Color color, float pressure)
{
#ifdef ESP_PLATFORM
    constexpr int rounding = 128;
#else
    constexpr int rounding = 0;
#endif
    const int alpha  = std::lround(35 * pressure);
    const auto blend = [alpha](uint8_t ch) { return uint8_t((ch * (255 - alpha) + rounding) / 255); };
    return Color::FromRgb(blend(color.r), blend(color.g), blend(color.b));
}

void label(mcui::render::Canvas& canvas, uint32_t id, Rect rect, const char* text, const BitmapFont& font, Color color,
           bool centered)
{
    const auto size = font.MeasureText(text, 24);
    canvas.Text(id,
                {int16_t(centered ? rect.x + rect.width / 2 - size.width / 2 : rect.x),
                 int16_t(rect.y + rect.height / 2 - size.height / 2)},
                text, font, color);
}

void draw_label(mcui::render::Canvas& canvas, WidgetId id, const Rect& rect, const LabelProps& props, const Theme&,
                void*)
{
    const bool title = props.role == TextRole::kTitle;
    const Rect box   = title ? Rect{rect.x, rect.y, rect.width, LauncherTitleFont.line_height} : rect;
    label(canvas, id, box, props.text, title ? LauncherTitleFont : UiMontserrat24, White, title);
}

void draw_button(mcui::render::Canvas& canvas, WidgetId id, const Rect& rect, const ButtonProps& props,
                 const ClickableResult& state, const Theme&, void* user_data)
{
    const bool primary = props.variant == ButtonVariant::kPrimary;
    const auto& styles = *static_cast<const SettingsStyles*>(user_data);
    auto* slot         = styles.state.Find(id);
    const float target = state.pressed ? 1.0f : 0.0f;
    if (slot) slot->spring.SetTarget(target);
    const float pressure = slot ? std::clamp(slot->spring.value, 0.0f, 1.0f) : target;
    const int inset      = PressOverflow - std::lround(PressOverflow * pressure);
    const Rect box{int16_t(rect.x + inset), int16_t(rect.y + inset), int16_t(rect.width - 2 * inset),
                   int16_t(rect.height - 2 * inset)};
    const Color fill = shade(primary ? Green : Gray, pressure);
    if (primary) {
        canvas.RoundRect(SubDrawId(id, 0), box, box.height / 2, fill);
    } else {
        // Only the caps need antialiasing. Fill the opaque center in spans.
        const int16_t radius = std::min(60, box.height / 2);
        const int16_t right  = box.Right() - radius;
        canvas.FillRect(SubDrawId(id, 0), {int16_t(box.x + radius), box.y, int16_t(box.width - 2 * radius), box.height},
                        fill);
        if (styles.menu_caps && box.height == MenuButtonHeight && box.width == ButtonWidth && fill.r == Gray.r) {
            // The menu has a solid black background between buttons, including under the caps.
            constexpr int Stride = MenuCornerRadius * sizeof(uint16_t);
            const SurfaceView left{styles.menu_caps, radius, box.height, Stride, styles.format};
            const SurfaceView right_cap{styles.menu_caps + MenuCapPixels, radius, box.height, Stride, styles.format};
            canvas.BlitSurface(SubDrawId(id, 2), left, {box.x, box.y});
            canvas.BlitSurface(SubDrawId(id, 3), right_cap, {right, box.y});
        } else {
            canvas.PushClip({box.x, box.y, radius, box.height});
            canvas.RoundRect(SubDrawId(id, 2), box, radius, fill);
            canvas.PopClip();
            canvas.PushClip({right, box.y, radius, box.height});
            canvas.RoundRect(SubDrawId(id, 3), box, radius, fill);
            canvas.PopClip();
        }
    }
    label(canvas, SubDrawId(id, 1), rect, props.label, UiMontserrat28, shade(primary ? DarkGreen : White, pressure),
          true);
}

void draw_slider(mcui::render::Canvas& canvas, WidgetId id, const Rect& rect, const SliderProps&,
                 const RangeResult& state, const Theme&, void*)
{
    const Rect track{int16_t(rect.x + SliderPadding), int16_t(rect.y + 5), ButtonWidth, 24};
    canvas.RoundRect(SubDrawId(id, 0), track, 12, Color::FromHex(0x343434));
    const int16_t fill = int16_t(state.normalized * (track.width - 1));
    if (fill > 0) {
        canvas.RoundRect(SubDrawId(id, 1), {track.x, track.y, fill, track.height}, 12, Green);
    }
    canvas.RoundRect(SubDrawId(id, 2), {int16_t(track.x + fill - SliderPadding), rect.y, SliderHeight, SliderHeight},
                     SliderHeight / 2, White);
}

void draw_switch(mcui::render::Canvas& canvas, WidgetId id, const Rect& rect, const SwitchProps&,
                 const ToggleableResult& state, const Theme&, void*)
{
    constexpr auto off   = Color::FromHex(0x3a3a3a);
    constexpr auto on    = Color::FromHex(0x53bd65);
    const float position = state.visual_position;
    const auto blend     = [position](uint8_t from, uint8_t to) {
        return uint8_t(std::lround(std::lerp(float(from), float(to), position)));
    };
    const auto track     = Color::FromRgb(blend(off.r, on.r), blend(off.g, on.g), blend(off.b, on.b));
    const int16_t knob_x = rect.x + 3 + std::lround((rect.width - rect.height) * position);
    canvas.RoundRect(SubDrawId(id, 0), rect, rect.height / 2, track);
    canvas.RoundRect(SubDrawId(id, 1), {knob_x, int16_t(rect.y + 3), 38, 38}, 19, White);
}

}  // namespace

namespace view {

SettingsView::SettingsView()
    : _caps(GetHAL().getMooncakeDisplay().Caps()),
      _version(fmt::format("Version: {}", common::FirmwareVersion)),
      _gesture({_caps.width, _caps.height}, {.drag_threshold_px = DragThreshold}),
      _state(_slots.data(), _slots.size()),
      _hits{HitRegistry(_hit_storage[0].data(), HitCount), HitRegistry(_hit_storage[1].data(), HitCount)},
      _strip(_caps.width * StripRows),
      _list(_commands.data(), _commands.size()),
      _compositor(GetHAL().getMooncakeDisplay(), _rasterizer,
                  {.mode              = RenderMode::kPartialStrip,
                   .primary_surface   = {_strip.data(), _caps.width, StripRows, _caps.width, _caps.format},
                   .prev_cmd_storage  = _previous.data(),
                   .prev_cmd_capacity = _previous.size(),
                   // Scrolling moves most rows, but the static side margins need no redraw.
                   .dirty_config = {.full_frame_threshold_percent = 95}})
{
    _menu_caps = render_menu_caps(_rasterizer, _caps.format);
    render(nullptr, nullptr, 0);
}

void SettingsView::open(Page page)
{
    if (_page == Page::Menu) {
        if (const auto* slot = _state.Find(ScrollId)) {
            const auto& scroll = slot->scroll;
            _menu_scroll       = {.offset     = std::clamp(scroll.offset, scroll.min_offset, scroll.max_offset),
                                  .min_offset = scroll.min_offset,
                                  .max_offset = scroll.max_offset};
        }
    }
    _page = page;
    _scroll_indicator.reset();
    auto& hal = GetHAL();
    if (page == Page::Brightness) {
        _applied_level = hal.getBackLightBrightness();
        _level         = std::clamp(_applied_level, 10, 100);
    } else if (page == Page::Volume) {
        _applied_level = hal.getSpeakerVolume();
        _level         = std::clamp((_applied_level + 2) / 5 * 5, 0, 100);
    } else if (page == Page::Button) {
        _button_config = _applied_config = hal.getButtonConfig();
    } else if (page == Page::Wifi) {
        _wifi_status    = hal.getWifiStatus();
        _last_wifi_poll = hal.millis();
    } else if (page == Page::TouchTest) {
        _touch_grid      = TouchGrid(_caps.width / 2, _caps.height / 2);
        _touch_test_help = true;
        cancelTouch();
    }
    _state.Clear();
    if (page == Page::Menu) {
        _state.GetOrCreate(ScrollId)->scroll = _menu_scroll;
    }
    for (auto& hits : _hits) hits.Clear();
    _needs_frame = true;
}

void SettingsView::back()
{
    if (_page == Page::Menu) return;
    cancelTouch();
    open(Page::Menu);
}

void SettingsView::cancelTouch()
{
    if (isDateTime()) settleDateTime();
    _touch_down       = false;
    _wait_for_release = true;
    _slider_touch     = false;
    _slider_dragging  = false;
    _gesture.Reset();
    for (auto& slot : _slots) {
        slot.pressed      = false;
        slot.press_source = PressSource::kNone;
        if (slot.scroll.dragging || slot.scroll.active) slot.scroll.EndDrag(0);
    }
}

SettingsView::Action SettingsView::update()
{
    auto& hal      = GetHAL();
    const auto now = hal.millis();
    if (hal.refreshMooncakeFrameIfNeeded(_compositor)) {
        cancelTouch();
        _scroll_indicator.reset();
        _needs_frame = true;
    }
    if (_page == Page::About) {
        if (advanceAbout(now) || _needs_frame) {
            _needs_frame = false;
            render(nullptr, nullptr, 0);
        }
        return Action::None;
    }
    if (_page == Page::TouchTest && !_touch_test_help) {
        auto contacts = hal.getTouchContacts();
        if (_wait_for_release) {
            _wait_for_release = contacts[0].active() || contacts[1].active();
            contacts          = {};
        }
        _needs_frame |= _touch_grid.update(contacts);
        if (_needs_frame && now - _last_frame >= 16) {
            _last_frame  = now;
            _needs_frame = false;
            render(nullptr, nullptr, 0);
        }
        return Action::None;
    }

    if (_page == Page::Wifi && now - _last_wifi_poll >= 250) {
        _last_wifi_poll = now;
        auto status     = hal.getWifiStatus();
        if (status != _wifi_status) {
            _wifi_status = std::move(status);
            _needs_frame = true;
        }
    }

    const auto touch = hal.getTouchPoint();
    if (touch.num == 0) _wait_for_release = false;
    const bool down      = touch.num > 0 && !_wait_for_release;
    const Point position = down ? Point{int16_t(touch.x), int16_t(touch.y)} : _position;
    const bool pointer_changed =
        down != _touch_down || (down && (position.x != _position.x || position.y != _position.y));
    const uint32_t elapsed = now - _last_frame;
    const bool animating   = _state.HasActiveAnimations() || dateTimeAnimating() || _scroll_indicator.needsFrame(now);
    if (!pointer_changed && !_needs_frame && (!animating || elapsed < 16)) {
        return Action::None;
    }

    InputEvent input{
        down ? (_touch_down ? InputEventType::kPointerMove : InputEventType::kPointerDown) : InputEventType::kPointerUp,
        now, position};
    GestureEvent gestures[2]{};
    std::size_t gesture_count = 0;
    if (pointer_changed && (_page == Page::Menu || isDateTime())) {
        gesture_count = _gesture.ProcessPointer(input, gestures, std::size(gestures));
    }

    bool slider_released = false;
    if (pointer_changed && (_page == Page::Brightness || _page == Page::Volume)) {
        const auto slider = centered_box(_caps.width, SliderY, SliderWidth, SliderHeight);
        if (down && !_touch_down) {
            _slider_touch    = slider.Contains({position.x, position.y, 1, 1});
            _slider_dragging = false;
            _slider_start_x  = position.x;
        }
        if (_slider_touch) {
            slider_released = !down;
            _slider_dragging |= std::abs(position.x - _slider_start_x) >= DragThreshold;
            const int min = _page == Page::Brightness ? 10 : 0;
            const float fraction =
                !down || _slider_dragging
                    ? std::clamp(position.x - slider.x - SliderPadding, 0, ButtonWidth - 1) / float(ButtonWidth - 1)
                    : (_level - min) / (100 - min);
            input.pos.x = slider.x + std::lround(fraction * (slider.width - 1));
            input.pos.y = slider.y + slider.height / 2;
            // L3 stops capture on Up. Apply the final position first, including taps below the drag threshold.
            if (slider_released) input.type = InputEventType::kPointerMove;
        }
    }
    if (!down) _slider_touch = false;
    _touch_down  = down;
    _position    = position;
    _last_frame  = now;
    _needs_frame = false;
    const auto action =
        render(pointer_changed ? &input : nullptr,
               gesture_count && (_page != Page::Menu || gestures[0].type != GestureType::kTap) ? &gestures[0] : nullptr,
               std::min<uint32_t>(elapsed, 40));
    if (slider_released) {
        if (auto* slot = _state.Find(SliderId)) {
            slot->pressed      = false;
            slot->press_source = PressSource::kNone;
        }
    }
    return action;
}

SettingsView::Action SettingsView::render(const InputEvent* input, const GestureEvent* gesture, uint32_t dt)
{
    _list.Clear();
    const Rect screen{0, 0, _caps.width, _caps.height};
    mcui::render::Canvas canvas(_list, screen);
    if (_page == Page::About) {
        drawAbout(canvas, screen);
        _compositor.RenderFrame(_list);
        return Action::None;
    }
    if (_page == Page::TouchTest && !_touch_test_help) {
        drawTouchTest(canvas, screen);
        _compositor.RenderFrame(_list);
        return Action::None;
    }
    _state.BeginFrame(++_frame);
    Theme theme{.bg = Black, .gap = 0, .animate_widgets = true};
    SettingsStyles settings_styles{_state, _menu_caps.get(), _caps.format};
    const StyleHooks styles{.draw_label  = draw_label,
                            .draw_button = draw_button,
                            .draw_switch = draw_switch,
                            .draw_slider = draw_slider,
                            .user_data   = &settings_styles,
                            .draw_roller = drawDateTimeRoller};
    const bool was_animating = _state.HasActiveAnimations();
    _state.StepAll(dt, theme.motion_spring, MenuScroll);
    auto& next_hits = _hits[1 - _active_hits];
    next_hits.Clear();
    // The OK capsule extends below the screen. Keep its full layout and clip only the drawing.
    const Rect layout = _page == Page::Menu ? screen : Rect{0, 0, screen.width, 480};
    PageBuilder page({.canvas      = &canvas,
                      .viewport    = layout,
                      .state_store = &_state,
                      .prev_hits   = &_hits[_active_hits],
                      .next_hits   = &next_hits,
                      .input       = input,
                      .gesture     = gesture,
                      .dt_ms       = dt,
                      .theme       = &theme,
                      .styles      = &styles});
    page.ClearBackground();
    Action action       = Action::None;
    const Page previous = _page;
    if (_page == Page::Menu) {
        action = drawMenu(page);
        if (_page == Page::Menu && action == Action::None) {
            const auto* slot = _state.Find(ScrollId);
            _scroll_indicator.draw(_list, screen, ScrollId, slot ? &slot->scroll : nullptr, _last_frame);
        }
    } else if (isDateTime()) {
        drawDateTime(page, canvas, dt);
    } else if (_page == Page::Wifi) {
        if (drawWifi(page, canvas)) open(Page::Menu);
    } else if (_page == Page::TouchTest) {
        drawTouchTest(canvas, screen);
        canvas.SetLayer(1);
        const auto panel = drawDialogPanel(canvas, 1100, screen);
        label(canvas, 1101, {panel.x, int16_t(panel.y + 19), panel.width, 38}, "Touch Test", LauncherTitleFont, White,
              true);
        label(canvas, 1102, {panel.x, int16_t(panel.y + 59), panel.width, 29}, "Drag with one finger", UiMontserrat24,
              White, true);
        label(canvas, 1103, {panel.x, int16_t(panel.y + 90), panel.width, 29}, "Pinch with two fingers", UiMontserrat24,
              White, true);
        const Rect button = centered_box(screen.width, panel.y + 126, 148, 58);
        PageBuilder dialog({.canvas      = &canvas,
                            .viewport    = button,
                            .state_store = &_state,
                            .prev_hits   = &_hits[_active_hits],
                            .next_hits   = &next_hits,
                            .input       = input,
                            .dt_ms       = dt,
                            .z_layer     = 1,
                            .theme       = &theme,
                            .styles      = &styles});
        if (dialog.Button({.id = TouchTestOkId, .label = "OK", .width = button.width, .height = button.height})
                .clicked) {
            _touch_test_help = false;
            cancelTouch();
            _needs_frame = true;
        }
    } else {
        bool saved = drawDevice(page, canvas);
        applyDeviceSetting(false);
        if (saved) {
            applyDeviceSetting(true);
            open(Page::Menu);
        }
    }
    if (_page == previous) _active_hits = 1 - _active_hits;
    // ScrollView places children before updating the range at the end of the pass.
    if (was_animating && !_state.HasActiveAnimations()) _needs_frame = true;
    _compositor.RenderFrame(_list);
    return action;
}

SettingsView::Action SettingsView::drawMenu(PageBuilder& page)
{
    struct MenuGroup {
        const char* title;
        std::array<const char*, 4> items;
    };
    const std::array menu{
        MenuGroup{"Device", {"Brightness", "Volume", "Button", "Wi-Fi"}},
        MenuGroup{"Time & Date", {"Set Time", "Set Date", nullptr}},
        MenuGroup{"Firmware", {_version.c_str(), nullptr, nullptr}},
        MenuGroup{"Diagnostics", {GetHAL().supportsMultiTouch() ? "Touch Test" : nullptr, nullptr, nullptr}}};
    int selected = -1;
    page.ScrollView({.id = ScrollId, .gap = 0, .show_scrollbar = false, .scroll_config = MenuScroll}, [&] {
        page.Spacer(36);
        int item_id = 0;
        for (const auto& group : menu) {
            if (!group.items.front()) continue;
            page.Label({.text = group.title, .role = TextRole::kTitle, .height = 28});
            page.Spacer(24 - PressOverflow);
            for (const char* item : group.items) {
                if (!item) break;
                const int index = item_id++;
                page.HStack({.gap = 0, .height = MenuButtonHeight + 2 * PressOverflow}, [&] {
                    page.Spacer((_caps.width - ButtonWidth) / 2 - PressOverflow);
                    if (page.Button({.id     = WidgetId(10 + index),
                                     .label  = item,
                                     .width  = ButtonWidth + 2 * PressOverflow,
                                     .height = MenuButtonHeight + 2 * PressOverflow})
                            .clicked) {
                        selected = index;
                    }
                });
                page.Spacer(21 - 2 * PressOverflow);
            }
            page.Spacer(5 + PressOverflow);
        }
        // 72 px of original bottom padding, accounting for the final inter-row gap.
        page.Spacer(72 - 21 - 5);
    });

    switch (selected) {
        case 0:
            open(Page::Brightness);
            break;
        case 1:
            open(Page::Volume);
            break;
        case 2:
            open(Page::Button);
            break;
        case 3:
            open(Page::Wifi);
            break;
        case 4:
            return Action::SetTime;
        case 5:
            return Action::SetDate;
        case 6:
            return Action::Version;
        case 7:
            open(Page::TouchTest);
            break;
        default:
            break;
    }
    return Action::None;
}

void SettingsView::drawTouchTest(mcui::render::Canvas& canvas, const Rect& screen) const
{
    canvas.FillRect(1090, screen, Black);
    _touch_grid.draw(canvas, {0, 92, screen.width, int16_t(screen.height - 174)}, _touch_test_help);
    if (_touch_test_help) return;

    label(canvas, 1091, {0, 39, screen.width, 44}, "Touch Test", LauncherTitleFont, White, true);
    label(canvas, 1092, {0, int16_t(screen.height - 69), screen.width, 28}, "Left button to go back", UiMontserrat24,
          Color::FromHex(0xa8a8a8), true);
}

bool SettingsView::drawWifi(PageBuilder& page, Canvas& canvas)
{
    constexpr int16_t LabelWidth = 222;
    const auto enabled           = _wifi_status.enabled;
    page.Spacer(125);
    page.HStack({.gap = 0, .height = 44}, [&] {
        page.Spacer(_caps.width / 2 - 151);
        page.Label({.text = "Enable Wi-Fi", .width = LabelWidth, .height = 44});
        page.Switch({.id     = WifiSwitchId,
                     .value  = Binding<bool>::FromPointer(&_wifi_status.enabled),
                     .width  = 80,
                     .height = 44});
    });
    if (enabled != _wifi_status.enabled) {
        GetHAL().setWifiEnabled(_wifi_status.enabled);
        _wifi_status = GetHAL().getWifiStatus();
    }

    const char* headline = "Off";
    std::string_view detail;
    std::string_view address;
    switch (_wifi_status.mode) {
        case Hal::WifiMode::Off:
            break;
        case Hal::WifiMode::Connecting:
            headline = "Connecting";
            detail   = _wifi_status.ssid.empty() ? std::string_view(_wifi_status.message) : _wifi_status.ssid;
            break;
        case Hal::WifiMode::Connected:
            headline = "Connected";
            detail   = _wifi_status.ssid;
            address  = _wifi_status.ipAddress;
            break;
        case Hal::WifiMode::ConfigAp:
            headline = "Setup AP";
            detail   = _wifi_status.apSsid;
            address  = _wifi_status.apUrl;
            break;
        case Hal::WifiMode::BadgeAp:
            headline = "Badge AP active";
            break;
        case Hal::WifiMode::Error:
            headline = "Wi-Fi error";
            detail   = _wifi_status.message;
            break;
    }

    label(canvas, 1110, centered_box(_caps.width, 52, ButtonWidth, 40), "Wi-Fi", LauncherTitleFont, White, true);
    label(canvas, 1111, centered_box(_caps.width, 207, ButtonWidth, 34), headline, UiMontserrat28, White, true);
    const auto status_line = [&](uint32_t id, int y, std::string_view text) {
        constexpr int16_t MaxWidth = 350;
        const auto fits            = [](std::string_view value) {
            return value.size() <= 32 && UiMontserrat24.MeasureText(value.data(), value.size()).width <= MaxWidth;
        };
        std::string line;
        if (fits(text)) {
            line = text;
        } else {
            size_t cursor = 0;
            while (cursor < text.size()) {
                const auto start = cursor;
                DecodeUtf8Next(text.data(), text.size(), cursor);
                line.append(text.substr(start, cursor - start));
                if (!fits(line + "...")) {
                    line.resize(start);
                    break;
                }
            }
            line += "...";
        }
        const auto size = UiMontserrat24.MeasureText(line.c_str(), line.size());
        canvas.Text(id, {int16_t((_caps.width - size.width) / 2), int16_t(y)}, line.c_str(), UiMontserrat24,
                    Color::FromHex(0xd0d0d0));
    };
    if (!detail.empty()) status_line(1112, 248, detail);
    if (!address.empty()) status_line(1113, 283, address);
    page.Spacer(343 - PressOverflow - 169);
    return drawConfirm(page, "OK");
}

bool SettingsView::drawDevice(PageBuilder& page, mcui::render::Canvas& canvas)
{
    if (_page == Page::Button) {
        page.Spacer(125);
        for (auto row : {std::pair{"Button SFX", &_button_config.sfxEnabled},
                         std::pair{"Button Vibration", &_button_config.vibrateEnabled}}) {
            page.HStack({.gap = 0, .height = 44}, [&] {
                page.Spacer(_caps.width / 2 - 151);
                page.Label({.text = row.first, .width = 222, .height = 44});
                page.Switch({.id     = HashId(row.first),
                             .value  = Binding<bool>::FromPointer(row.second),
                             .width  = 80,
                             .height = 44});
            });
            if (row.second == &_button_config.sfxEnabled) page.Spacer(63);
        }
        page.Spacer(343 - PressOverflow - 276);
    } else {
        page.Spacer(SliderY);
        page.HStack({.gap = 0, .height = SliderHeight}, [&] {
            page.Spacer((_caps.width - SliderWidth) / 2);
            page.Slider({.id        = SliderId,
                         .value     = Binding<float>::FromPointer(&_level),
                         .min_value = _page == Page::Brightness ? 10.0f : 0.0f,
                         .max_value = 100.0f,
                         .step      = _page == Page::Brightness ? 1.0f : 5.0f,
                         .width     = SliderWidth,
                         .height    = SliderHeight,
                         .motion    = MotionMode::kDisabled});
        });
        char value[12]{};
        std::snprintf(value, sizeof(value), "%d", int(_level));
        label(canvas, 1, {0, 54, _caps.width, UiCommissioner108.line_height}, value, UiCommissioner108, White, true);
        page.Spacer(343 - PressOverflow - SliderY - SliderHeight);
    }

    return drawConfirm(page, "OK");
}

bool SettingsView::drawConfirm(PageBuilder& page, const char* label)
{
    bool clicked = false;
    page.HStack({.gap = 0, .height = 130 + 2 * PressOverflow}, [&] {
        page.Spacer((_caps.width - ButtonWidth) / 2 - PressOverflow);
        clicked = page.Button({.id      = OkId,
                               .label   = label,
                               .width   = ButtonWidth + 2 * PressOverflow,
                               .height  = 130 + 2 * PressOverflow,
                               .variant = ButtonVariant::kPrimary})
                      .clicked;
    });
    return clicked;
}

void SettingsView::applyDeviceSetting(bool save)
{
    auto& hal = GetHAL();
    if (_page == Page::Button) {
        if (save || _button_config.sfxEnabled != _applied_config.sfxEnabled ||
            _button_config.vibrateEnabled != _applied_config.vibrateEnabled) {
            hal.setButtonConfig(_button_config, save);
            _applied_config = _button_config;
        }
    } else if (save || _applied_level != int(_level)) {
        if (_page == Page::Brightness)
            hal.setBackLightBrightness(int(_level), save);
        else
            hal.setSpeakerVolume(int(_level), save);
        _applied_level = int(_level);
    }
}

}  // namespace view
