#pragma once

#include "round_screen_mask.h"
#include "measured_backend.h"
#include <array>
#include <cstdint>
#include <cstdio>
#include <mooncake_ui/render/canvas.h>
#include <mooncake_ui/render/compositor.h>
#include <mooncake_ui/render/software_rasterizer.h>

namespace display_probe {

class DisplayProbe {
public:
    DisplayProbe(mcui::render::IDisplayBackend& backend, ProbeClock clock, mcui::render::Surface first,
                 mcui::render::Surface second = {})
        : clock_(clock),
          started_(clock()),
          window_start_(started_),
          backend_(backend, clock),
          screen_{0, 0, backend.Caps().width, backend.Caps().height},
          list_(current_.data(), current_.size()),
          compositor_(backend_, rasterizer_,
                      {.mode              = mcui::render::RenderMode::kPartialStrip,
                       .primary_surface   = first,
                       .secondary_surface = second,
                       .prev_cmd_storage  = previous_.data(),
                       .prev_cmd_capacity = previous_.size()})
    {
    }

    bool Update()
    {
        using mcui::render::RenderStatus;
        const auto now   = clock_();
        const auto ms    = (now - started_) / 1000;
        const auto phase = static_cast<unsigned>((ms / 3000) % PhaseNames.size());
        if (phase != phase_) {
            phase_ = phase;
            ResetWindow(now);
        }

        backend_.Reset();
        if (!DrawScene(ms)) return false;
        const auto stats = compositor_.RenderFrame(list_);
        const auto end   = clock_();
        if (stats.status == RenderStatus::kOk) {
            ++window_.presented;
            window_.full += stats.full_frame;
            window_.render_us += end - now - backend_.Elapsed();
            window_.display_us += backend_.Elapsed();
            window_.dirty_pixels += stats.dirty_pixels;
            window_.pushed_bytes += backend_.Bytes();
        } else if (stats.status == RenderStatus::kIdle) {
            ++window_.idle;
        } else {
            std::printf("display_probe render_status=%u\n", static_cast<unsigned>(stats.status));
            return false;
        }

        if (end - window_start_ >= 1000000) {
            Report(end - window_start_);
            ResetWindow(end);
        }
        return true;
    }

private:
    inline static constexpr std::array PhaseNames{"static", "local", "full"};

    struct Window {
        unsigned presented    = 0;
        unsigned idle         = 0;
        unsigned full         = 0;
        uint64_t render_us    = 0;
        uint64_t display_us   = 0;
        uint64_t dirty_pixels = 0;
        uint64_t pushed_bytes = 0;
    };

    bool DrawScene(uint64_t ms)
    {
        using namespace mcui::render;
        const auto center = static_cast<int16_t>(screen_.width / 2);
        unsigned step     = 0;
        auto backdrop     = Color::FromHex(0x111923);
        if (phase_ == 1) {
            step = static_cast<unsigned>((ms / 10) % 192);
        } else if (phase_ == 2) {
            step             = full_animation_step_++;
            const auto ramp  = step % 22;
            const auto level = ramp <= 11 ? ramp : 22 - ramp;
            backdrop         = Color{24, static_cast<uint8_t>(32 + 4 * level), 72};
        }
        const auto marker = static_cast<int16_t>(center - 96 + static_cast<int>(step % 192));

        list_.Clear();
        Canvas canvas(list_, screen_);
        return canvas.Clear(1, backdrop) &&
               canvas.Arc(2, {center, ScreenHeight / 2}, 224, 2, 0, 3600, Color::FromHex(0x9FAAB9)) &&
               canvas.FillRect(3, {static_cast<int16_t>(center - 120), 167, 80, 132}, Color::FromHex(0xFF0000)) &&
               canvas.FillRect(4, {static_cast<int16_t>(center - 40), 167, 80, 132}, Color::FromHex(0x00FF00)) &&
               canvas.FillRect(5, {static_cast<int16_t>(center + 40), 167, 80, 132}, Color::FromHex(0x0000FF)) &&
               canvas.RoundRect(6, {marker, 328, 18, 18}, 9, Color::FromHex(0xFFFFFF));
    }

    void ResetWindow(uint64_t time)
    {
        window_start_ = time;
        window_       = {};
    }

    void Report(uint64_t span) const
    {
        const double count = window_.presented == 0 ? 1.0 : window_.presented;
        std::printf(
            "display_probe phase=%s presented_fps=%.1f frames=%u full_frames=%u idle=%u render_ms=%.3f "
            "display_cpu_ms=%.3f dirty_pixels=%.1f pushed_bytes=%.1f\n",
            PhaseNames[phase_], 1000000.0 * window_.presented / span, window_.presented, window_.full, window_.idle,
            window_.render_us / count / 1000.0, window_.display_us / count / 1000.0, window_.dirty_pixels / count,
            window_.pushed_bytes / count);
    }

    ProbeClock clock_;
    uint64_t started_;
    uint64_t window_start_;
    MeasuredBackend backend_;
    mcui::render::Rect screen_;
    std::array<mcui::render::DrawCmd, 8> current_{};
    std::array<mcui::render::DrawCmd, 8> previous_{};
    mcui::render::SoftwareRasterizer rasterizer_;
    mcui::render::DisplayList list_;
    mcui::render::Compositor compositor_;
    unsigned phase_               = 0;
    unsigned full_animation_step_ = 0;
    Window window_{};
};

}  // namespace display_probe
