#pragma once

#include "audio/organya.hpp"
#include "audio/pixtone.hpp"
#include "formats/pe_resources.hpp"

#include <memory>
#include <unordered_map>
#include <vector>

namespace cs::audio {

class AudioEngine {
public:
    AudioEngine();
    ~AudioEngine();

    AudioEngine(const AudioEngine&) = delete;
    AudioEngine& operator=(const AudioEngine&) = delete;

    /// Pure-CPU asset load & PixTone/WAVE100 synthesis (safe in headless smoke).
    bool load_assets(const formats::PeResourceArchive& pe);

    /// Initializes raylib AudioDevice, AudioStream (44.1kHz stereo), and Sound buffers.
    bool init_device();
    void shutdown();

    /// Refills raylib AudioStream when buffers are processed.
    void update();

    void change_music(int music_id);
    void fade_music();
    void recall_music();
    void play_sfx(int sfx_id, int mode = 1);

    [[nodiscard]] bool assets_loaded() const noexcept { return assets_loaded_; }
    [[nodiscard]] bool is_initialized() const noexcept { return device_initialized_; }
    [[nodiscard]] OrganyaSynth& organya() noexcept { return organya_; }
    [[nodiscard]] const OrganyaSynth& organya() const noexcept { return organya_; }
    [[nodiscard]] const std::unordered_map<int, std::vector<std::uint8_t>>& pixtone_pcm() const noexcept {
        return pixtone_pcm_;
    }

private:
    struct RaylibState;
    std::unique_ptr<RaylibState> rl_;

    bool assets_loaded_ = false;
    bool device_initialized_ = false;
    std::unordered_map<int, std::vector<std::uint8_t>> pixtone_pcm_;
    OrganyaSynth organya_;
};

} // namespace cs::audio
