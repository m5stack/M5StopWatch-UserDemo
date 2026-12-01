/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <mooncake_ui/render/compositor.h>
#include <mooncake_ui/render/software_rasterizer.h>
#include <vector>

namespace view {

class FftView {
public:
    static constexpr std::size_t BandCount = 20;
    using SpectrumBands                    = std::array<float, BandCount>;

    FftView();
    void update(const SpectrumBands& bands, float peak_frequency_hz);

private:
    static constexpr std::size_t ReducedBandCount = 4;
    static constexpr std::size_t CommandCount     = BandCount * 2 + 4;
    static constexpr int StripRows                = 16;
    static constexpr int DiscSize                 = 137;
    static constexpr int RestRadius               = 82;

    void updateReducedBands();
    void updateMotion();
    void updateRadii();
    void render();

    SpectrumBands _display_bands{};
    std::array<float, ReducedBandCount> _reduced_bands{};
    std::array<int, BandCount> _radii;
    int _rotation          = 0;
    std::size_t _variation = 0;
    int _bass_hits         = 0;
    int _bass_cooldown     = 0;
    float _blend           = 0.0f;
    float _disc_scale      = 1.0f;
    int _disc_size         = DiscSize;
    std::array<char, 16> _frequency{};
    bool _show_labels       = true;
    bool _touch_down        = false;
    bool _redraw_spectrum   = false;
    bool _needs_frame       = true;
    uint32_t _last_frame_ms = 0;

    const mcui::render::DisplayCaps _caps;
    std::vector<uint16_t> _strip;
    // Prepare() reserves one float of coverage per viewport column plus four straight edges.
    std::vector<float> _vector_scratch;
    std::array<std::array<mcui::render::PointF, 4>, BandCount * 2> _vertices{};
    std::array<mcui::render::DrawCmd, CommandCount> _commands{};
    std::array<mcui::render::DrawCmd, CommandCount> _previous{};
    mcui::render::DisplayList _list;
    mcui::render::SoftwareRasterizer _rasterizer;
    mcui::render::Compositor _compositor;
};

}  // namespace view
