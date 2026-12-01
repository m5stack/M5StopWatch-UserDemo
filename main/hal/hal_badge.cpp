/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"
#include "badge_image.h"
#include "utils/config_ap/config_ap.h"

#include <esp_heap_caps.h>
#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>
#include <sys/stat.h>
#include <unistd.h>

#include <mooncake_log.h>

static const std::string_view _tag = "HAL-Badge";

namespace {

constexpr const char* _badge_dir            = "/spiflash/badge";
constexpr const char* _active_slot_file     = "/spiflash/badge/active_slot.txt";
constexpr std::size_t _max_badge_slot_count = 6;
constexpr std::string_view _jpeg_extensions[]{"jpg", "jpeg"};

using namespace mcui::render;

class BadgeAllocator final : public IAllocator {
public:
    void* Allocate(const AllocRequest& request) override
    {
        const auto alignment = std::max(request.alignment, sizeof(void*));
        return heap_caps_aligned_alloc(alignment, request.bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    }

    void Deallocate(void* ptr, const AllocRequest&) override
    {
        heap_caps_free(ptr);
    }
};

BadgeAllocator badge_allocator;

std::string slot_image_path(std::size_t slot, std::string_view extension)
{
    char path[96] = {};
    snprintf(path, sizeof(path), "%s/slot_%u.%.*s", _badge_dir, static_cast<unsigned>(slot),
             static_cast<int>(extension.size()), extension.data());
    return std::string(path);
}

bool ensure_badge_dir()
{
    if (mkdir(_badge_dir, 0775) == 0 || errno == EEXIST) {
        return true;
    }

    mclog::tagError(_tag, "failed to create badge dir: {}, errno={}", _badge_dir, errno);
    return false;
}

bool write_text_file(const std::string& path, std::string_view text)
{
    FILE* file = fopen(path.c_str(), "wb");
    if (file == nullptr) {
        mclog::tagError(_tag, "failed to open file for write: {}", path);
        return false;
    }

    const size_t written = fwrite(text.data(), 1, text.size(), file);
    fclose(file);
    if (written != text.size()) {
        mclog::tagError(_tag, "failed to write file: {}", path);
        return false;
    }

    return true;
}

bool write_binary_file(const std::string& path, const std::vector<uint8_t>& data)
{
    FILE* file = fopen(path.c_str(), "wb");
    if (file == nullptr) {
        mclog::tagError(_tag, "failed to open file for write: {}", path);
        return false;
    }

    const size_t written = data.empty() ? 0 : fwrite(data.data(), 1, data.size(), file);
    fclose(file);
    if (written != data.size()) {
        mclog::tagError(_tag, "failed to write file: {}", path);
        return false;
    }

    return true;
}

std::string read_text_file(const std::string& path)
{
    FILE* file = fopen(path.c_str(), "rb");
    if (file == nullptr) {
        return {};
    }

    char buffer[32]   = {};
    const size_t size = fread(buffer, 1, sizeof(buffer) - 1, file);
    fclose(file);

    std::string text(buffer, size);
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r' || text.back() == ' ')) {
        text.pop_back();
    }
    return text;
}

std::size_t read_active_slot()
{
    const std::string text = read_text_file(_active_slot_file);
    if (text.empty()) {
        return 0;
    }

    const unsigned long slot = strtoul(text.c_str(), nullptr, 10);
    if (slot >= _max_badge_slot_count) {
        mclog::tagWarn(_tag, "invalid active badge slot: {}", slot);
        return 0;
    }

    return static_cast<std::size_t>(slot);
}

std::string find_slot_image(std::size_t slot)
{
    for (const auto extension : _jpeg_extensions) {
        std::string path = slot_image_path(slot, extension);
        if (access(path.c_str(), R_OK) == 0) {
            return path;
        }
    }

    return {};
}

bool read_binary_file(const std::string& path, std::vector<uint8_t>& data)
{
    FILE* file = fopen(path.c_str(), "rb");
    if (file == nullptr) {
        return false;
    }

    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return false;
    }
    const long size = ftell(file);
    if (size < 0) {
        fclose(file);
        return false;
    }
    rewind(file);

    data.resize(static_cast<std::size_t>(size));
    const size_t read_size = data.empty() ? 0 : fread(data.data(), 1, data.size(), file);
    fclose(file);
    return read_size == data.size();
}

bool is_slot_available(std::size_t slot)
{
    return !find_slot_image(slot).empty();
}

bool persist_active_slot(std::size_t slot)
{
    if (slot >= _max_badge_slot_count) {
        return false;
    }

    return write_text_file(_active_slot_file, std::to_string(slot));
}

bool clear_active_slot()
{
    if (unlink(_active_slot_file) == 0 || errno == ENOENT) {
        return true;
    }
    return false;
}

std::size_t find_first_available_slot()
{
    for (std::size_t slot = 0; slot < _max_badge_slot_count; ++slot) {
        if (is_slot_available(slot)) {
            return slot;
        }
    }

    return _max_badge_slot_count;
}

bool load_badge_slot(OwnedSurface& image, PixelFormat format, std::size_t slot)
{
    const std::string path = find_slot_image(slot);
    if (path.empty()) return false;
    const std::unique_ptr<FILE, decltype(&fclose)> file(fopen(path.c_str(), "rb"), fclose);
    if (!file) return false;

    const ReadStream stream{
        .read = +[](void* source, uint8_t* dst, std::size_t size) -> int32_t {
            auto* input      = static_cast<FILE*>(source);
            const auto bytes = fread(dst, 1, size, input);
            return ferror(input) ? -1 : static_cast<int32_t>(bytes);
        },
        .user_data = file.get(),
    };
    ImageInfo info{};
    if (ProbeJpegHeader(stream, info) != CodecStatus::kOk || std::fseek(file.get(), 0, SEEK_SET) != 0) {
        mclog::tagWarn(_tag, "invalid badge image header, slot={}", slot);
        return false;
    }

    const auto crop = badge::visible_image(info.width, info.height);
    OwnedSurface candidate;
    if (candidate.Create(badge_allocator, crop.width, crop.height, format, MemoryDomain::kPsramRequired) !=
        RenderStatus::kOk) {
        return false;
    }

    const auto scratch_bytes = JpegStreamDecoderScratchBytes(info.width);
    const std::unique_ptr<void, decltype(&heap_caps_free)> scratch(
        heap_caps_malloc(scratch_bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT), heap_caps_free);
    if (!scratch) return false;
    const auto status = badge::decode_jpeg(stream, {scratch.get(), scratch_bytes}, candidate.MutableSurface(), crop);
    if (status != CodecStatus::kOk) {
        mclog::tagWarn(_tag, "could not decode badge slot {}, status={}", slot, static_cast<int>(status));
        return false;
    }
    image = std::move(candidate);
    persist_active_slot(slot);
    mclog::tagInfo(_tag, "load badge image from {}, slot={}", path, slot);
    return true;
}

badge::config_ap::BadgeState make_badge_state()
{
    badge::config_ap::BadgeState state;
    state.slotCount  = _max_badge_slot_count;
    state.activeSlot = read_active_slot();
    state.slots.reserve(_max_badge_slot_count);

    for (std::size_t slot = 0; slot < _max_badge_slot_count; ++slot) {
        const bool has_image = is_slot_available(slot);
        state.slots.push_back({
            .slot     = slot,
            .hasImage = has_image,
            .isActive = has_image && slot == state.activeSlot,
        });
    }

    return state;
}

bool get_badge_image(std::size_t slot, std::vector<uint8_t>& image, std::string& message)
{
    if (slot >= _max_badge_slot_count) {
        message = "invalid badge slot";
        return false;
    }

    const std::string path = find_slot_image(slot);
    if (path.empty()) {
        message = "badge image not found";
        return false;
    }

    if (!read_binary_file(path, image)) {
        message = "failed to read image file";
        return false;
    }

    return true;
}

bool set_active_badge_slot(std::size_t slot, std::string& message)
{
    if (slot >= _max_badge_slot_count) {
        message = "invalid badge slot";
        return false;
    }
    if (!is_slot_available(slot)) {
        message = "badge image not found";
        return false;
    }
    if (!persist_active_slot(slot)) {
        message = "failed to update active slot";
        return false;
    }

    message = "active slot updated";
    return true;
}

bool delete_badge_slot(std::size_t slot, std::string& message)
{
    if (slot >= _max_badge_slot_count) {
        message = "invalid badge slot";
        return false;
    }

    bool deleted = false;
    for (const auto extension : _jpeg_extensions) {
        const std::string path = slot_image_path(slot, extension);
        if (unlink(path.c_str()) == 0) {
            deleted = true;
        }
    }

    if (!deleted) {
        message = "badge image not found";
        return false;
    }

    if (read_active_slot() == slot) {
        const std::size_t next_slot = find_first_available_slot();
        if (next_slot < _max_badge_slot_count) {
            persist_active_slot(next_slot);
        } else {
            clear_active_slot();
        }
    }

    message = "badge image deleted";
    return true;
}

bool save_badge_upload(const badge::config_ap::UploadRequest& request, std::string& message)
{
    if (request.slot >= _max_badge_slot_count) {
        message = "invalid badge slot";
        return false;
    }
    if (request.data.empty()) {
        message = "empty upload body";
        return false;
    }
    ImageInfo info{};
    if (ProbeJpegHeader(request.data.data(), request.data.size(), info) != CodecStatus::kOk) {
        message = "only baseline JPEG images are supported";
        return false;
    }
    if (!ensure_badge_dir()) {
        message = "failed to create badge directory";
        return false;
    }

    const std::string final_path = slot_image_path(request.slot, _jpeg_extensions[0]);
    const std::string temp_path  = final_path + ".tmp";
    if (!write_binary_file(temp_path, request.data)) {
        message = "failed to store image";
        return false;
    }

    if (unlink(final_path.c_str()) != 0 && errno != ENOENT) {
        unlink(temp_path.c_str());
        message = "failed to replace existing image";
        return false;
    }

    if (rename(temp_path.c_str(), final_path.c_str()) != 0) {
        unlink(temp_path.c_str());
        message = "failed to finalize image";
        return false;
    }

    if (!persist_active_slot(request.slot)) {
        message = "failed to store active slot";
        return false;
    }

    mclog::tagInfo(_tag, "badge image saved, slot={}, path={}", request.slot, final_path);
    message = "upload success";
    return true;
}

}  // namespace

bool Hal::loadBadgeImage(OwnedSurface& image, PixelFormat format, int direction)
{
    const int active = read_active_slot();
    const int slots  = _max_badge_slot_count;
    if (direction == 0 && load_badge_slot(image, format, active)) return true;

    for (int step = 0; step < slots; ++step) {
        // On open select the saved slot then scan from the beginning. A/B wrap from the saved slot.
        const int slot = direction == 0 ? step : (active + direction * (step + 1) + slots) % slots;
        if (slot == active && direction == 0) continue;
        if (load_badge_slot(image, format, slot)) return true;
    }

    image.Destroy();
    return false;
}

void Hal::startBadgeEditModeViaAp(std::function<void(std::string_view)> onLog)
{
    mclog::tagInfo(_tag, "start badge edit mode via AP");

    if (!ensure_badge_dir()) {
        if (onLog) {
            onLog("Failed to create badge storage directory");
        }
        return;
    }

    wifi_enter_badge_ap();
    badge::config_ap::run(onLog, {
                                     .onUpload    = save_badge_upload,
                                     .onGetState  = make_badge_state,
                                     .onGetImage  = get_badge_image,
                                     .onSetActive = set_active_badge_slot,
                                     .onDelete    = delete_badge_slot,
                                 });
    wifi_exit_badge_ap();
}
