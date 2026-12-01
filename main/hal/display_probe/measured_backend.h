#pragma once

#include <cstdint>
#include <mooncake_ui/render/display_backend.h>

namespace display_probe {

using ProbeClock = uint64_t (*)();

class MeasuredBackend final : public mcui::render::IDisplayBackend {
public:
    MeasuredBackend(IDisplayBackend& backend, ProbeClock clock) : backend_(backend), clock_(clock)
    {
    }

    mcui::render::DisplayCaps Caps() const override
    {
        return backend_.Caps();
    }
    void BeginFrame(const mcui::render::Rect& area) override
    {
        begin_elapsed_ += Measure([&] { backend_.BeginFrame(area); });
    }
    void WaitSurfaceReady(const mcui::render::Surface& surface) override
    {
        wait_elapsed_ += Measure([&] { backend_.WaitSurfaceReady(surface); });
    }
    void Present(const mcui::render::Rect& area, const mcui::render::Surface& surface) override
    {
        present_elapsed_ += Measure([&] { backend_.Present(area, surface); });
        ++presents_;
        bytes_ += area.Area() * mcui::render::BytesPerPixel(surface.format);
    }
    void EndFrame() override
    {
        end_elapsed_ += Measure([&] { backend_.EndFrame(); });
    }

    void Reset()
    {
        begin_elapsed_ = wait_elapsed_ = present_elapsed_ = end_elapsed_ = 0;
        presents_                                                        = 0;
        bytes_                                                           = 0;
    }
    uint64_t Elapsed() const
    {
        return begin_elapsed_ + wait_elapsed_ + present_elapsed_ + end_elapsed_;
    }
    uint64_t BeginElapsed() const
    {
        return begin_elapsed_;
    }
    uint64_t WaitElapsed() const
    {
        return wait_elapsed_;
    }
    uint64_t PresentElapsed() const
    {
        return present_elapsed_;
    }
    uint64_t EndElapsed() const
    {
        return end_elapsed_;
    }
    uint32_t Presents() const
    {
        return presents_;
    }
    uint32_t Bytes() const
    {
        return bytes_;
    }

private:
    template <typename Call>
    uint64_t Measure(Call call)
    {
        const auto start = clock_();
        call();
        return clock_() - start;
    }

    IDisplayBackend& backend_;
    ProbeClock clock_;
    uint64_t begin_elapsed_   = 0;
    uint64_t wait_elapsed_    = 0;
    uint64_t present_elapsed_ = 0;
    uint64_t end_elapsed_     = 0;
    uint32_t presents_        = 0;
    uint32_t bytes_           = 0;
};

}  // namespace display_probe
