#pragma once

#include "round_screen_mask.h"
#include <mooncake_ui/render/display_backend.h>

namespace display_probe {

class FullFrameSync {
public:
    virtual ~FullFrameSync()        = default;
    virtual void WaitForEdge()      = 0;
    virtual void FrameTransferred() = 0;
};

template <typename Device>
class DmaStripBackend final : public mcui::render::IDisplayBackend {
public:
    DmaStripBackend(Device& device, const RoundScreenMask& mask, const uint16_t* first, const uint16_t* second,
                    FullFrameSync* sync = nullptr)
        : device_(device), mask_(mask), first_(first), second_(second), sync_(sync)
    {
        device_.setSwapBytes(false);
    }

    DmaStripBackend(const DmaStripBackend&)            = delete;
    DmaStripBackend& operator=(const DmaStripBackend&) = delete;
    ~DmaStripBackend() override
    {
        Close();
    }

    mcui::render::DisplayCaps Caps() const override
    {
        return {PanelWidth, ScreenHeight, 2, 2, mcui::render::PixelFormat::kRgb565Swapped, &mask_};
    }

    void BeginFrame(const mcui::render::Rect& area) override
    {
        Close();
        wait_for_edge_ = sync_ && area.Contains({0, 0, PanelWidth, ScreenHeight});
        device_.startWrite();
        transaction_open_ = true;
    }

    void WaitSurfaceReady(const mcui::render::Surface& surface) override
    {
        if (in_flight_ && surface.BytesData() == reinterpret_cast<const uint8_t*>(in_flight_)) {
            WaitPending();
        }
    }

    void Present(const mcui::render::Rect& area, const mcui::render::Surface& source) override
    {
        using namespace mcui::render;
        const auto* pixels = reinterpret_cast<const uint16_t*>(source.BytesData());
        const Rect screen{0, 0, PanelWidth, ScreenHeight};
        if (failed_ || !transaction_open_ || !screen.Contains(area) || area.height > StripRows ||
            ((area.x | area.y | area.width | area.height) & 1) || !source.Valid() ||
            source.format != PixelFormat::kRgb565Swapped || source.width != area.width ||
            source.height != area.height || source.EffectiveStrideBytes() != area.width * 2 ||
            (pixels != first_ && pixels != second_) || pixels == in_flight_) {
            failed_ = true;
            return;
        }

        if (wait_for_edge_) {
            sync_->WaitForEdge();
            wait_for_edge_      = false;
            synchronized_frame_ = true;
        }
        // The next CO5300 window waits for the previous transfer before changing CS.
        device_.pushImageDMA(area.x, area.y, area.width, area.height, pixels);
        in_flight_ = pixels;
    }

    void EndFrame() override
    {
        if (failed_) Close();
    }

    void ReleaseCompletedFrame()
    {
        if (transaction_open_ && (!in_flight_ || !device_.dmaBusy())) Close();
    }

    bool Failed() const
    {
        return failed_;
    }

private:
    void WaitPending()
    {
        if (!in_flight_) return;
        device_.waitDMA();
        in_flight_ = nullptr;
    }

    void Close()
    {
        if (!transaction_open_) return;
        WaitPending();
        device_.endWrite();
        transaction_open_ = false;
        if (synchronized_frame_) {
            sync_->FrameTransferred();
            synchronized_frame_ = false;
        }
    }

    Device& device_;
    const RoundScreenMask& mask_;
    const uint16_t* first_;
    const uint16_t* second_;
    FullFrameSync* sync_;
    const uint16_t* in_flight_ = nullptr;
    bool transaction_open_     = false;
    bool failed_               = false;
    bool wait_for_edge_        = false;
    bool synchronized_frame_   = false;
};

}  // namespace display_probe
