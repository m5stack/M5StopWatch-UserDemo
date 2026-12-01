/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include <array>
#include <memory>
#include <mooncake_ui/kit/builder.h>
#include <mooncake_ui/render/owned_surface.h>
#include <mooncake_ui/render/software_rasterizer.h>
#include <vector>

namespace view {

enum class SpinDirection { Counterclockwise, Clockwise, Random };

class WheelView {
public:
    WheelView(mcui::render::SoftwareRasterizer& rasterizer, const mcui::render::DisplayCaps& caps, int options);
    void record(mcui::render::Canvas& canvas, uint32_t now);
    bool startSpin(SpinDirection direction, uint32_t now);
    bool isSpinning() const
    {
        return _spinning;
    }

private:
    static constexpr int LabelWidth  = 36;
    static constexpr int LabelHeight = 27;
    struct Sector {
        std::array<mcui::render::PointF, 4> points{};
        mcui::render::Color color{};
        mcui::render::Matrix2D label_transform{};
        std::array<uint8_t, LabelWidth * LabelHeight> label{};
    };

    void recordFace(mcui::render::Canvas& canvas) const;

    const mcui::render::Rect _screen;
    const mcui::render::Point _center;
    const int _options;
    std::vector<Sector> _sectors;
    std::vector<uint32_t> _vector_scratch;
    mcui::render::OwnedSurface _face;
    bool _spinning            = false;
    float _rotation           = 0.0f;
    float _spin_start         = 0.0f;
    float _spin_target        = 0.0f;
    uint32_t _spin_started_at = 0;
    uint32_t _spin_duration   = 0;
};

class LuckyWheelView {
public:
    LuckyWheelView();
    void update();
    void startSpin(SpinDirection direction);

private:
    static constexpr int StripRows       = 16;
    static constexpr size_t CommandCount = 40;
    static constexpr size_t HitCount     = 2;

    bool drawSelection(mcui::render::Canvas& canvas, const mcui::core::InputEvent* input,
                       const mcui::core::GestureEvent* gesture, uint32_t dt);

    const mcui::render::DisplayCaps _caps;
    const mcui::render::Rect _screen;
    mcui::core::GestureRecognizer _gesture;
    mcui::render::Point _position{};
    bool _touch_down       = false;
    bool _wait_for_release = true;
    bool _needs_frame      = true;
    uint32_t _last_frame   = 0;
    uint32_t _frame        = 0;
    int _count_index       = 0;
    mcui::kit::RollerState _roller{};
    std::array<mcui::core::WidgetStateSlot, HitCount> _slots{};
    mcui::core::UiStateStore _state;
    std::array<std::array<mcui::core::HitEntry, HitCount>, 2> _hit_storage{};
    std::array<mcui::core::HitRegistry, 2> _hits;
    unsigned _active_hits = 0;
    std::vector<uint16_t> _strip;
    std::array<mcui::render::DrawCmd, CommandCount> _commands{};
    std::array<mcui::render::DrawCmd, CommandCount> _previous{};
    mcui::render::DisplayList _list;
    mcui::render::SoftwareRasterizer _rasterizer;
    mcui::render::Compositor _compositor;
    std::unique_ptr<WheelView> _wheel;
};

}  // namespace view
