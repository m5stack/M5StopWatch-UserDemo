/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "view.h"
#include <UiCommissioner108.h>
#include <cstdio>
#include <AboutFont10.h>
#include <AboutFont14.h>
#include <mooncake_log.h>
#include <apps/common/random.h>

namespace {

constexpr int16_t PanelWidth = 466;
constexpr auto White         = mcui::render::Color::FromHex(0xffffff);
constexpr auto Blue          = mcui::render::Color::FromHex(0x0078d7);

}  // namespace

namespace view {

void SettingsView::openAbout()
{
    mclog::tagInfo("Setup-About", "start about worker");
    open(Page::About);
    _about_progress      = 0;
    _pending_burst_steps = 0;
    _next_progress_tick  = GetHAL().millis();
    render(nullptr, nullptr, 0);
}

bool SettingsView::advanceAbout(uint32_t now)
{
    if (static_cast<int32_t>(now - _next_progress_tick) < 0) return false;

    auto& random = app::Random::instance();
    if (_pending_burst_steps == 0) {
        _pending_burst_steps = random.integer(1, 5);
    }
    _about_progress += random.integer(1, 8);
    --_pending_burst_steps;
    _next_progress_tick = now + (_pending_burst_steps > 0 ? random.integer(60, 180) : random.integer(700, 2600));
    return true;
}

void SettingsView::drawAbout(mcui::render::Canvas& canvas, const mcui::render::Rect& screen) const
{
    const int16_t left = screen.width / 2 - PanelWidth / 2;
    canvas.FillRect(100, screen, Blue);
    canvas.Text(101, {int16_t(left + 80), 80}, ":(", UiCommissioner108, White);
    canvas.AlphaMask(102, {int16_t(left + 82 + AboutFont14TextOffset.x), int16_t(216 + AboutFont14TextOffset.y)},
                     AboutFont14Text, White);

    char progress[24]{};
    std::snprintf(progress, sizeof(progress), "%u%% Complete", static_cast<unsigned>(_about_progress));
    canvas.Text(103, {int16_t(left + 82), 293}, progress, AboutFont14, White);
    canvas.AlphaMask(104, {int16_t(left + 82 + AboutFont10TextOffset.x), int16_t(336 + AboutFont10TextOffset.y)},
                     AboutFont10Text, White);
}

}  // namespace view
