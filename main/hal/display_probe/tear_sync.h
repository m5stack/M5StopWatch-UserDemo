#pragma once

#include "dma_strip_backend.h"
#include <array>
#include <atomic>
#include <cstdio>
#include <driver/gpio.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

namespace display_probe {

class TearSync final : public FullFrameSync {
public:
    explicit TearSync(gpio_num_t pin) : pin_(pin)
    {
    }
    TearSync(const TearSync&)            = delete;
    TearSync& operator=(const TearSync&) = delete;

    ~TearSync() override
    {
        if (attached_) gpio_isr_handler_remove(pin_);
    }

    esp_err_t Attach()
    {
        signal_ = xSemaphoreCreateBinaryStatic(&storage_);
        if (!signal_) return ESP_ERR_NO_MEM;
        const auto service = gpio_install_isr_service(0);
        if (service != ESP_OK && service != ESP_ERR_INVALID_STATE) return service;
        if (const auto status = gpio_set_intr_type(pin_, GPIO_INTR_POSEDGE); status != ESP_OK) return status;
        const auto status = gpio_isr_handler_add(pin_, Notify, this);
        attached_         = status == ESP_OK;
        sample_started_   = esp_timer_get_time();
        return status;
    }

    void WaitForEdge() override
    {
        xSemaphoreTake(signal_, 0);
        const auto started = esp_timer_get_time();
        if (xSemaphoreTake(signal_, pdMS_TO_TICKS(25)) == pdTRUE) {
            ++matched_;
        } else {
            ++timeouts_;
        }
        transfer_started_ = esp_timer_get_time();
        wait_us_ += transfer_started_ - started;
    }

    void FrameTransferred() override
    {
        transfer_us_ += esp_timer_get_time() - transfer_started_;
        ++transferred_;
    }

    void Report()
    {
        if (!attached_) return;
        const auto now  = esp_timer_get_time();
        const auto span = now - sample_started_;
        if (span < 1000000) return;

        const auto edges = edges_.load(std::memory_order_relaxed);
        const auto waits = matched_ + timeouts_;
        std::printf("display_probe_te edge_hz=%.2f matched=%u timeouts=%u wait_ms=%.3f frame_span_ms=%.3f\n",
                    1000000.0 * (edges - last_edges_) / span, matched_, timeouts_,
                    waits ? wait_us_ / (1000.0 * waits) : 0.0,
                    transferred_ ? transfer_us_ / (1000.0 * transferred_) : 0.0);
        sample_started_ = now;
        last_edges_     = edges;
        matched_ = timeouts_ = transferred_ = 0;
        wait_us_ = transfer_us_ = 0;
    }

private:
    static void Notify(void* context)
    {
        auto& sync = *static_cast<TearSync*>(context);
        sync.edges_.fetch_add(1, std::memory_order_relaxed);
        BaseType_t wake = pdFALSE;
        xSemaphoreGiveFromISR(sync.signal_, &wake);
        if (wake) portYIELD_FROM_ISR();
    }

    gpio_num_t pin_;
    StaticSemaphore_t storage_{};
    SemaphoreHandle_t signal_ = nullptr;
    bool attached_            = false;
    std::atomic<uint32_t> edges_{0};
    uint32_t last_edges_      = 0;
    unsigned matched_         = 0;
    unsigned timeouts_        = 0;
    unsigned transferred_     = 0;
    int64_t sample_started_   = 0;
    int64_t transfer_started_ = 0;
    int64_t wait_us_          = 0;
    int64_t transfer_us_      = 0;
};

}  // namespace display_probe
