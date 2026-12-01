#pragma once

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <measured_backend.h>
#include <mooncake_ui/render/compositor.h>

namespace view {

inline uint64_t launcher_profile_us()
{
    using namespace std::chrono;
    return duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count();
}

inline int launcher_profile_drag_x(int center, uint32_t elapsed)
{
    constexpr int HalfDuration = 180;
    const int time             = std::min(elapsed, uint32_t{HalfDuration * 2});
    const int travel           = HalfDuration - std::abs(time - HalfDuration);
    return center + 135 - 270 * travel / HalfDuration;
}

class LauncherProfile {
public:
    explicit LauncherProfile(mcui::render::IDisplayBackend& display) : backend(display, launcher_profile_us)
    {
    }

    void BeginPhase()
    {
        _count = _idle = _errors = _overflow = 0;
        _last_present                        = 0;
    }

    void Record(const mcui::render::FrameStats& stats, uint64_t start, uint64_t recorded, uint64_t presented)
    {
        using mcui::render::RenderStatus;
        if (stats.status == RenderStatus::kIdle) {
            ++_idle;
            return;
        }
        if (stats.status != RenderStatus::kOk) {
            ++_errors;
            return;
        }
        if (_count == _samples.size()) {
            ++_overflow;
            return;
        }
        _samples[_count++] = {
            unsigned(recorded - start),
            unsigned(presented - recorded - backend.Elapsed()),
            unsigned(backend.Elapsed()),
            unsigned(backend.EndElapsed()),
            unsigned(presented - start),
            _last_present ? unsigned(presented - _last_present) : 0,
            stats.dirty_pixels,
            stats.replayed_pixels,
            unsigned(backend.BeginElapsed()),
            unsigned(backend.WaitElapsed()),
            unsigned(backend.PresentElapsed()),
            backend.Presents(),
            backend.Bytes(),
        };
        _last_present = presented;
    }

    void Report(const char* phase, unsigned round)
    {
        // Flush after motion so logging cannot inflate the measured frame intervals.
        for (unsigned i = 0; i < _count; ++i) {
            const auto& s = _samples[i];
            std::printf(
                "launcher_perf frame phase=%s round=%u record_us=%u compose_us=%u backend_us=%u "
                "flush_us=%u total_us=%u interval_us=%u dirty=%u replayed=%u "
                "begin_us=%u wait_surface_us=%u present_us=%u presents=%u bytes=%u\n",
                phase, round, s.record, s.compose, s.backend, s.flush, s.total, s.interval, s.dirty, s.replayed,
                s.begin, s.wait_surface, s.present, s.presents, s.bytes);
        }
        std::printf("launcher_perf phase phase=%s round=%u presented=%u idle=%u errors=%u overflow=%u\n", phase, round,
                    _count, _idle, _errors, _overflow);
    }

    display_probe::MeasuredBackend backend;

private:
    struct Sample {
        unsigned record, compose, backend, flush, total, interval, dirty, replayed;
        unsigned begin, wait_surface, present, presents, bytes;
    };
    std::array<Sample, 192> _samples{};
    uint64_t _last_present = 0;
    unsigned _count = 0, _idle = 0, _errors = 0, _overflow = 0;
};

}  // namespace view
