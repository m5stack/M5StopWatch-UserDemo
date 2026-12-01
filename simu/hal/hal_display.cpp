/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"
#include "mooncake_display.h"
#include "boot_logo.h"
#include "display_probe.h"
#include "round_screen_mask.h"
#include <m5gfx_backend.h>
#include <mooncake_log.h>
#include <M5GFX.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <vector>
#include <memory>

static const std::string_view _tag = "HAL-Display";

namespace {

class StopWatchSimulatorPanel : public lgfx::Panel_sdl {
public:
    StopWatchSimulatorPanel(int width, int height) : _round_mask(width * height)
    {
        const float radius = height / 2.0F;
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const float dx       = x + 0.5F - width / 2.0F;
                const float dy       = y + 0.5F - radius;
                const float coverage = std::clamp(std::sqrt(dx * dx + dy * dy) - radius + 0.5F, 0.0F, 1.0F);
                const auto alpha     = static_cast<uint32_t>(std::lround(coverage * 255));
                // Panel_sdl expects RGBA in the frame overlay.
                _round_mask[y * width + x] = 0x27272700U | alpha;
            }
        }
        setFrameImage(_round_mask.data(), width, height, 0, 0);
    }

    // SDL reads the framebuffer on its event thread. Hold its recursive mutex
    // across the entire frame so it cannot sample the clear or partial redraw.
    void beginFrame()
    {
        SDL_LockMutex(_sdl_mutex);
    }
    void endFrame()
    {
        SDL_UnlockMutex(_sdl_mutex);
    }

private:
    std::vector<uint32_t> _round_mask;
};

}  // namespace

static M5GFX _display;

namespace {

StopWatchSimulatorPanel* init_display_panel()
{
    mclog::tagInfo(_tag, "display init");

    constexpr int width  = display_probe::SimulatorWidth;
    constexpr int height = display_probe::ScreenHeight;

    auto panel  = new StopWatchSimulatorPanel(width, height);
    auto config = panel->config();

    config.memory_width  = width;
    config.panel_width   = width;
    config.memory_height = height;
    config.panel_height  = height;
    config.bus_shared    = false;

    panel->config(config);
    panel->setWindowTitle("M5GFX Simulator");
    panel->setScaling(1, 1);

    auto touch = new lgfx::Touch_sdl();
    {
        auto cfg       = touch->config();
        cfg.x_min      = 0;
        cfg.x_max      = width - 1;
        cfg.y_min      = 0;
        cfg.y_max      = height - 1;
        cfg.bus_shared = false;
        touch->config(cfg);
        panel->touch(touch);
        //    float affine[6] = { 1, 0, 0, 0, 1, 0 };
        //    panel->setCalibrateAffine(affine);
    }

    return _display.init(panel) ? panel : nullptr;
}

class SdlProbeBackend final : public mcui::backend::M5GfxBackend<M5GFX> {
public:
    SdlProbeBackend(StopWatchSimulatorPanel& panel, const display_probe::RoundScreenMask& mask)
        : M5GfxBackend(_display, {.use_dma = false, .mask = &mask}), panel_(panel)
    {
    }

    void BeginFrame(const mcui::render::Rect& area) override
    {
        panel_.beginFrame();
        M5GfxBackend::BeginFrame(area);
    }

    void EndFrame() override
    {
        M5GfxBackend::EndFrame();
        panel_.endFrame();
    }

private:
    StopWatchSimulatorPanel& panel_;
};

}  // namespace

namespace display_probe {

int RunSdl(bool* running)
{
    if (auto* panel = init_display_panel()) {
        static std::array<uint16_t, SimulatorWidth * StripRows> pixels{};
        const RoundScreenMask mask(SimulatorWidth);
        SdlProbeBackend backend(*panel, mask);
        DisplayProbe probe(backend,
                           []() -> uint64_t {
                               using namespace std::chrono;
                               return duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count();
                           },
                           {pixels.data(), SimulatorWidth, StripRows, SimulatorWidth, backend.Caps().format});

        while (*running) {
            if (!probe.Update()) break;
            SDL_Delay(1);
        }
        if (!*running) return 0;
    }

    mclog::tagError(_tag, "display probe failed");
    SDL_Event quit{};
    quit.type = SDL_QUIT;
    SDL_PushEvent(&quit);
    return 1;
}

}  // namespace display_probe

void Hal::display_init()
{
    init_display_panel();
}

LGFX_Device& Hal::getDisplay()
{
    return _display;
}

void Hal::beginDisplayFrame()
{
    _display.waitDisplay();
    static_cast<StopWatchSimulatorPanel*>(_display.getPanel())->beginFrame();
    _display.startWrite();
}

void Hal::presentDisplayFrame()
{
    _display.endWrite();
    static_cast<StopWatchSimulatorPanel*>(_display.getPanel())->endFrame();
    _display.display();
}

void Hal::setBackLightBrightness(int brightness, bool saveToSettings)
{
    _bl_brightness = std::clamp(brightness, 0, 100);
    mclog::tagInfo(_tag, "set backlight brightness: {}, saveToSettings: {}", _bl_brightness, saveToSettings);
}

int Hal::getBackLightBrightness(bool loadFromSettings)
{
    return _bl_brightness;
}

Hal::TouchPoint Hal::getTouchPoint()
{
    TouchPoint tp;
    lgfx::touch_point_t touch_tp;
    auto ret = _display.getTouch(&touch_tp);
    if (ret > 0) {
        tp.num = ret;
        tp.x   = touch_tp.x;
        tp.y   = touch_tp.y;
    }
    return tp;
}

void Hal::showBootLogo()
{
    const auto started = millis();
    if (boot_logo::Show(*this, common::FirmwareVersion.data())) {
        mclog::tagInfo(_tag, "boot logo presented in {} ms", millis() - started);
    } else {
        mclog::tagError(_tag, "boot logo rendering failed");
    }
    getDisplay().setAutoDisplay(false);
}
