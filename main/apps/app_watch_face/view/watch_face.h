/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 * SPDX-License-Identifier: MIT
 */
#pragma once
#include <mooncake_ui/render/canvas.h>
#include <mooncake_ui/render/compositor.h>
#include <mooncake_ui/render/software_rasterizer.h>
#include <array>
#include <ctime>
#include <cstdlib>
#include <memory>
#include <vector>

namespace view {

struct WatchFaceFrame {
    const std::tm& time;
    mcui::render::Rect screen;
    uint32_t elapsed_ms;
    uint32_t dt_ms;
};

class WatchFace {
public:
    virtual ~WatchFace()                                                           = default;
    virtual bool record(mcui::render::Canvas& canvas, const WatchFaceFrame& frame) = 0;
    virtual bool tap()
    {
        return false;
    }
    virtual bool longPress()
    {
        return false;
    }
    virtual bool needsRedraw(uint32_t) const
    {
        return false;
    }
};

std::unique_ptr<WatchFace> makeClassicWatchFace();
std::unique_ptr<WatchFace> makeNumberFlowWatchFace();
std::unique_ptr<WatchFace> makeBigNumberWatchFace();
std::unique_ptr<WatchFace> makeSimpleWatchFace();
std::unique_ptr<WatchFace> makeMeridianWatchFace(const mcui::render::DisplayCaps& caps);

inline constexpr std::array<const char*, 7> WatchFaceWeekdays{"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
inline constexpr float WatchFacePi = 3.14159265f;

void formatWatchFaceTime(char (&text)[6], const std::tm& time);
void drawWatchFaceDate(mcui::render::Canvas& canvas, uint32_t id, mcui::render::Point center, const std::tm& time,
                       mcui::render::Color color);
void drawWatchFaceText(mcui::render::Canvas& canvas, uint32_t id, mcui::render::Point center, const char* text,
                       const mcui::render::BitmapFont& font, mcui::render::Color color);
mcui::render::Point watchFacePolar(mcui::render::Point center, float radius, float radians);

class WatchFaceManager {
public:
    WatchFaceManager();

    void update();
    void goNext();
    void goPrevious();

private:
    static constexpr int16_t StripRows         = 16;
    static constexpr size_t CommandCount       = 80;
    static constexpr size_t VectorScratchWords = 1024;
    static constexpr int FaceCount             = 5;

    const mcui::render::DisplayCaps _caps;
    std::vector<uint16_t> _strip;
    std::array<mcui::render::DrawCmd, CommandCount> _commands{};
    std::array<mcui::render::DrawCmd, CommandCount> _previous{};
    std::array<uint32_t, VectorScratchWords> _vector_scratch{};
    mcui::render::DisplayList _list;
    mcui::render::SoftwareRasterizer _rasterizer;
    mcui::render::Compositor _compositor;
    std::unique_ptr<uint16_t, decltype(&std::free)> _rotation_pixels{nullptr, std::free};
    bool _rotation_allocation_failed = false;
    bool _rotation_source_valid      = false;
    uint32_t _rotation_version       = 0;
    uint32_t _orientation_polled_at  = 0;
    float _orientation_x             = 0;
    float _orientation_y             = -1;
    float _orientation               = 0;
    float _rendered_orientation      = 0;
    float _gesture_orientation       = 0;
    bool _orientation_initialized    = false;
    std::unique_ptr<WatchFace> _face;
    std::unique_ptr<WatchFace> _inactive_meridian;
    std::tm _time{};
    std::time_t _second    = -1;
    uint32_t _entered_at   = 0;
    uint32_t _last_frame   = 0;
    uint32_t _pressed_at   = 0;
    int _current_index     = 0;
    int _next_index        = 0;
    bool _animating        = false;
    bool _pressed          = false;
    bool _wait_for_release = true;
    bool _moved            = false;
    bool _long_press       = false;
    mcui::render::Point _start{};
    mcui::render::Point _last{};

    void updateOrientation(uint32_t now);
    bool prepareRotationSurface();
    bool updateGesture(bool pressed, mcui::render::Point point, uint32_t now);
    void switchFace(int index, uint32_t now);
};

}  // namespace view
