/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "view.h"

#include <go_home_guide.h>
#include <hal/hal.h>
#include <memory>
#include <mooncake_ui/render/canvas.h>
#include <mooncake_ui/render/compositor.h>
#include <mooncake_ui/render/software_rasterizer.h>
#include <new>

bool view::draw_launcher_guide()
{
    using namespace mcui::render;
    constexpr int16_t StripRows = 16;
    auto& backend               = GetHAL().getMooncakeDisplay();
    const auto caps             = backend.Caps();
    auto pixels                 = std::unique_ptr<uint16_t[]>(new (std::nothrow) uint16_t[caps.width * StripRows]);
    if (!pixels) return false;

    DrawCmd command{};
    DisplayList list(&command, 1);
    Canvas canvas(list, {0, 0, caps.width, caps.height});
    const auto& image = stopwatch_assets::go_home_guide;
    if (!canvas.BlitSurface(1, image,
                            {int16_t((caps.width - image.width) / 2), int16_t((caps.height - image.height) / 2)})) {
        return false;
    }

    SoftwareRasterizer rasterizer;
    Compositor compositor(backend, rasterizer,
                          {
                              .mode            = RenderMode::kPartialStrip,
                              .primary_surface = {pixels.get(), caps.width, StripRows, caps.width, caps.format},
                          });
    return compositor.RenderFrame(list).status == RenderStatus::kOk;
}
