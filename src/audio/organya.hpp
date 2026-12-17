#pragma once

#include "formats/pe_resources.hpp"

#include <array>
#include <cstdint>
#include <mutex>
#include <span>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace cs::audio {

inline constexpr int kOrganyaSampleRate = 44100;
inline constexpr std::size_t kMusicTableCount = 42; // 0x4981E8

struct OrgNote {
    std::int32_t x = 0;
    std::uint8_t y = 0xFF;
    std::uint8_t length = 0;
    std::uint8_t volume = 0xFF;
    std::uint8_t pan = 0xFF;
};

struct OrgTrack {
    std::uint16_t freq = 1000;
    std::uint8_t wave_no = 0;
    std::uint8_t pipi = 0;
    std::vector<OrgNote> notes;
};

struct OrgSong {
    int version = 2; // 1 = Org-01, 2 = Org-02
    std::uint16_t wait_ms = 100;
    std::uint8_t line = 4;
    std::uint8_t dot = 4;
    std::int32_t repeat_x = 0;
    std::int32_t end_x = 0;
    std::array<OrgTrack, 16> tracks{};
};

/// Returns the 42-entry gMusicTable from Doukutsu.exe (0x4981E8).
std::span<const std::string_view> organya_music_table();

/// Parses an Org-01 or Org-02 binary resource into OrgSong.
bool parse_org_data(std::span<const std::uint8_t> bytes, OrgSong& out);

class OrganyaSynth {
public:
    bool init(const formats::PeResourceArchive& pe,
              const std::unordered_map<int, std::vector<std::uint8_t>>& pixtone_sfx);

    bool load_track(int music_id);
    void set_fadeout();
    void recall_previous();

    void render_pcm(std::int16_t* interleaved_stereo,
                    std::size_t frame_count,
                    int sample_rate = kOrganyaSampleRate);

    [[nodiscard]] int current_music_id() const noexcept { return current_music_id_; }
    [[nodiscard]] int current_tick() const noexcept { return play_p_; }
    [[nodiscard]] int master_volume() const noexcept { return master_vol_; }
    [[nodiscard]] bool is_playing() const noexcept { return playing_; }

private:
    struct MelodyVoice {
        bool active = false;
        bool loop = true;
        std::uint8_t key = 0xFF;
        int octave = 0;
        std::uint8_t wave_no = 0;
        int remain_ticks = 0;
        double phase = 0.0;
        double freq_hz = 0.0;
        int volume = 200;
        int pan = 6;
    };

    struct DrumVoice {
        bool active = false;
        int drum_index = 0; // 0..5 -> SFX 150..155
        double pos = 0.0;
        double freq_hz = 22050.0;
        int volume = 200;
        int pan = 6;
    };

    void reset_voices_locked();
    void step_org_tick_locked();
    bool load_song_by_id_locked(int music_id, int start_tick);

    const formats::PeResourceArchive* pe_ = nullptr;
    std::array<std::int8_t, 25600> wave100_{}; // 100 x 256 signed 8-bit waves
    std::array<std::vector<std::uint8_t>, 6> drums_{};

    std::mutex mutex_;
    bool initialized_ = false;
    bool playing_ = false;
    bool fadeout_ = false;
    int master_vol_ = 100;
    int current_music_id_ = 0;
    int prev_music_id_ = 0;
    int prev_tick_ = 0;

    OrgSong song_{};
    int play_p_ = 0;
    std::array<std::size_t, 16> note_cursor_{};
    double tick_sample_accum_ = 0.0;

    std::array<MelodyVoice, 8> melody_{};
    std::array<DrumVoice, 8> drum_voices_{};
};

} // namespace cs::audio
