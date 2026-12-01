/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include "touch_grid.h"

#include <array>
#include <apps/common/round_scroll_indicator.h>
#include <hal/hal.h>
#include <mooncake_ui/kit/builder.h>
#include <mooncake_ui/render/compositor.h>
#include <mooncake_ui/render/software_rasterizer.h>
#include <memory>
#include <string>
#include <vector>

namespace view {

class SettingsView {
public:
    enum class Action { None, SetTime, SetDate, Version };

    SettingsView();
    Action update();
    void back();
    void openAbout();
    void openDateTime(Action action);

private:
    enum class Page { Menu, Brightness, Volume, Button, Wifi, About, Time, YearMonth, Day, TouchTest };
    static constexpr int16_t StripRows = 16;
    static constexpr int CommandCount  = 48;
    static constexpr int HitCount      = 10;

    void open(Page page);
    void cancelTouch();
    Action render(const mcui::core::InputEvent* input, const mcui::core::GestureEvent* gesture, uint32_t dt);
    Action drawMenu(mcui::kit::PageBuilder& page);
    bool drawDevice(mcui::kit::PageBuilder& page, mcui::render::Canvas& canvas);
    bool drawWifi(mcui::kit::PageBuilder& page, mcui::render::Canvas& canvas);
    bool drawConfirm(mcui::kit::PageBuilder& page, const char* label);
    void drawTouchTest(mcui::render::Canvas& canvas, const mcui::render::Rect& screen) const;
    void drawDateTime(mcui::kit::PageBuilder& page, mcui::render::Canvas& canvas, uint32_t dt);
    void drawDateTimePreview(mcui::render::Canvas& canvas, const std::array<int, 3>& indices, uint32_t dt);
    bool isDateTime() const;
    bool dateTimeAnimating() const;
    void settleDateTime();
    DateYmd selectedDate() const;
    void clampDateDay();
    static void drawDateTimeRoller(mcui::render::Canvas& canvas, mcui::core::WidgetId id,
                                   const mcui::render::Rect& bounds, const mcui::kit::RollerProps& props,
                                   const mcui::kit::RollerResult& result, const mcui::kit::Theme&, void*);
    void applyDeviceSetting(bool save);
    bool advanceAbout(uint32_t now);
    void drawAbout(mcui::render::Canvas& canvas, const mcui::render::Rect& screen) const;

    const mcui::render::DisplayCaps _caps;
    const std::string _version;
    mcui::core::GestureRecognizer _gesture;
    mcui::render::Point _position{};
    bool _touch_down        = false;
    bool _wait_for_release  = false;
    bool _slider_touch      = false;
    bool _slider_dragging   = false;
    int16_t _slider_start_x = 0;
    bool _needs_frame       = true;
    uint32_t _last_frame    = 0;
    uint32_t _frame         = 0;
    Page _page              = Page::Menu;
    mcui::core::ScrollState _menu_scroll{};
    RoundScrollIndicator _scroll_indicator;
    float _level       = 0;
    int _applied_level = 0;
    Hal::WifiStatus _wifi_status;
    uint32_t _last_wifi_poll = 0;
    Hal::ButtonConfig _button_config{};
    Hal::ButtonConfig _applied_config{};
    uint32_t _about_progress     = 0;
    uint32_t _next_progress_tick = 0;
    int _pending_burst_steps     = 0;
    std::array<int, 3> _date_time_values{};
    std::array<mcui::kit::RollerState, 3> _rollers{};
    std::array<mcui::kit::NumberFlowState, 3> _date_time_preview{};
    bool _date_time_save_failed = false;
    TouchGrid _touch_grid;
    bool _touch_test_help = false;

    std::array<mcui::core::WidgetStateSlot, HitCount> _slots{};
    mcui::core::UiStateStore _state;
    std::array<std::array<mcui::core::HitEntry, HitCount>, 2> _hit_storage{};
    std::array<mcui::core::HitRegistry, 2> _hits;
    unsigned _active_hits = 0;

    std::vector<uint16_t> _strip;
    std::unique_ptr<uint16_t[]> _menu_caps;
    std::array<mcui::render::DrawCmd, CommandCount> _commands{};
    std::array<mcui::render::DrawCmd, CommandCount> _previous{};
    mcui::render::DisplayList _list;
    mcui::render::SoftwareRasterizer _rasterizer;
    mcui::render::Compositor _compositor;
};

}  // namespace view
