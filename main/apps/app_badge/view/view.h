/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <mooncake_ui/core/behaviors.h>
#include <mooncake_ui/render/owned_surface.h>
#include <mooncake_ui/render/software_rasterizer.h>
#include <mutex>
#include <string_view>
#include <vector>

namespace view {

class BadgeView {
public:
    BadgeView();

    void loadImage(int direction = 0);
    bool update();
    void showEditorMessage(std::string_view message);

private:
    static constexpr int StripRows            = 16;
    static constexpr std::size_t CommandCount = 26;

    void render(bool editor = false, std::string_view message = {});

    const mcui::render::DisplayCaps _caps;
    mcui::core::GestureRecognizer _gesture;
    mcui::render::Point _touch{};
    bool _touch_down = false;
    bool _confirming = false;
    std::array<mcui::core::WidgetStateSlot, 2> _buttons{};
    std::array<int, 2> _press_progress{};
    uint32_t _last_update   = 0;
    bool _has_image         = false;
    uint32_t _image_version = 0;
    // AP setup and HTTP callbacks may both report status during the session.
    std::mutex _editor_mutex;

    mcui::render::OwnedSurface _image;
    std::vector<uint16_t> _strip;
    std::array<mcui::render::DrawCmd, CommandCount> _commands{};
    std::array<mcui::render::DrawCmd, CommandCount> _previous{};
    mcui::render::DisplayList _list;
    mcui::render::SoftwareRasterizer _rasterizer;
    mcui::render::Compositor _compositor;
};

}  // namespace view
