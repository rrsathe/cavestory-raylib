#include "audio/organya.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace cs::audio {
namespace {

struct OctWaveInfo {
    int wave_size;
    int oct_par;
    int oct_size;
};

// Verified from Doukutsu.exe .data 0x493708
constexpr std::array<OctWaveInfo, 8> kOctWave = {{
    {256, 1, 4},
    {256, 2, 8},
    {128, 4, 12},
    {128, 8, 16},
    {64, 16, 20},
    {32, 32, 24},
    {16, 64, 28},
    {8, 128, 32},
}};

// Verified from Doukutsu.exe .data 0x49374C
constexpr std::array<int, 12> kFreqTable = {
    262, 277, 294, 311, 330, 349, 370, 392, 415, 440, 466, 494
};

// Verified from Doukutsu.exe .data 0x493764
constexpr std::array<int, 13> kPanTable = {
    0, 43, 86, 129, 172, 215, 256, 297, 340, 383, 426, 469, 512
};

// Verified from Doukutsu.exe .data 0x4981E8 (42 entries)
constexpr std::array<std::string_view, kMusicTableCount> kMusicTable = {{
    "XXXX",     "WANPAKU",  "ANZEN",    "GAMEOVER", "GRAVITY",  "WEED",
    "MDOWN2",   "FIREEYE",  "VIVI",     "MURA",     "FANFALE1", "GINSUKE",
    "CEMETERY", "PLANT",    "KODOU",    "FANFALE3", "FANFALE2", "DR",
    "ESCAPE",   "JENKA",    "MAZE",     "ACCESS",   "IRONH",    "GRAND",
    "Curly",    "OSIDE",    "REQUIEM",  "WANPAK2",  "QUIET",    "LASTCAVE",
    "BALCONY",  "LASTBTL",  "LASTBT3",  "ENDING",   "ZONBIE",   "BDOWN",
    "HELL",     "JENKA2",   "MARINE",   "BALLOS",   "TOROKO",   "WHITE",
}};

std::uint16_t read_u16_le(const std::uint8_t* p) noexcept {
    return static_cast<std::uint16_t>(p[0]) | (static_cast<std::uint16_t>(p[1]) << 8);
}

std::int32_t read_i32_le(const std::uint8_t* p) noexcept {
    const std::uint32_t u = static_cast<std::uint32_t>(p[0]) |
                            (static_cast<std::uint32_t>(p[1]) << 8) |
                            (static_cast<std::uint32_t>(p[2]) << 16) |
                            (static_cast<std::uint32_t>(p[3]) << 24);
    return static_cast<std::int32_t>(u);
}

float ds_mb_to_gain(int mb) noexcept {
    if (mb <= -10000) {
        return 0.0f;
    }
    if (mb >= 0) {
        return 1.0f;
    }
    return static_cast<float>(std::pow(10.0, static_cast<double>(mb) / 2000.0));
}

void compute_stereo_gains(int volume, int master_vol, int pan, float& out_l, float& out_r) noexcept {
    const int vol_eff = (volume * master_vol) / 127;
    const int ds_vol = vol_eff * 8 - 0x7F8; // 0x41AD20 / 0x41B4D0
    const float gain = ds_mb_to_gain(ds_vol);

    const int pan_clamped = std::clamp(pan, 0, 12);
    const int ds_pan = (kPanTable[static_cast<std::size_t>(pan_clamped)] - 256) * 10; // 0x41AC70
    float gl = gain;
    float gr = gain;
    if (ds_pan < 0) {
        gr *= ds_mb_to_gain(ds_pan);
    } else if (ds_pan > 0) {
        gl *= ds_mb_to_gain(-ds_pan);
    }
    out_l = gl;
    out_r = gr;
}

} // namespace

std::span<const std::string_view> organya_music_table() {
    return kMusicTable;
}

bool parse_org_data(std::span<const std::uint8_t> bytes, OrgSong& out) {
    if (bytes.size() < 6 + 0x6C) {
        return false;
    }
    const std::string_view magic(reinterpret_cast<const char*>(bytes.data()), 6);
    if (magic == "Org-01") {
        out.version = 1;
    } else if (magic == "Org-02") {
        out.version = 2;
    } else {
        return false;
    }

    const std::uint8_t* hdr = bytes.data() + 6;
    out.wait_ms = read_u16_le(hdr + 0x00);
    if (out.wait_ms == 0) {
        out.wait_ms = 100;
    }
    out.line = hdr[0x02];
    out.dot = hdr[0x03];
    out.repeat_x = read_i32_le(hdr + 0x04);
    out.end_x = read_i32_le(hdr + 0x08);

    std::array<std::uint16_t, 16> note_counts{};
    for (std::size_t t = 0; t < 16; ++t) {
        const std::uint8_t* td = hdr + 0x0C + t * 6;
        out.tracks[t].freq = read_u16_le(td + 0);
        out.tracks[t].wave_no = td[2];
        out.tracks[t].pipi = (out.version == 1) ? 0 : td[3];
        note_counts[t] = read_u16_le(td + 4);
        out.tracks[t].notes.assign(note_counts[t], OrgNote{});
    }

    std::size_t pos = 6 + 0x6C;
    for (std::size_t t = 0; t < 16; ++t) {
        const std::size_t count = note_counts[t];
        if (count == 0) {
            continue;
        }
        const std::size_t needed = count * 8;
        if (pos + needed > bytes.size()) {
            return false;
        }
        auto& notes = out.tracks[t].notes;
        for (std::size_t i = 0; i < count; ++i) {
            notes[i].x = read_i32_le(bytes.data() + pos);
            pos += 4;
        }
        for (std::size_t i = 0; i < count; ++i) {
            notes[i].y = bytes[pos++];
        }
        for (std::size_t i = 0; i < count; ++i) {
            notes[i].length = bytes[pos++];
        }
        for (std::size_t i = 0; i < count; ++i) {
            notes[i].volume = bytes[pos++];
        }
        for (std::size_t i = 0; i < count; ++i) {
            notes[i].pan = bytes[pos++];
        }
    }
    return true;
}

bool OrganyaSynth::init(const formats::PeResourceArchive& pe,
                        const std::unordered_map<int, std::vector<std::uint8_t>>& pixtone_sfx) {
    std::lock_guard<std::mutex> lock(mutex_);
    pe_ = &pe;

    const auto wave100_entry = pe.find("WAVE", "WAVE100");
    if (!wave100_entry || wave100_entry->size < wave100_.size()) {
        return false;
    }
    const auto raw_wave = pe.read_payload(*wave100_entry);
    if (raw_wave.size() < wave100_.size()) {
        return false;
    }
    std::memcpy(wave100_.data(), raw_wave.data(), wave100_.size());

    for (int d = 0; d < 6; ++d) {
        const auto it = pixtone_sfx.find(150 + d);
        if (it != pixtone_sfx.end()) {
            drums_[static_cast<std::size_t>(d)] = it->second;
        } else {
            drums_[static_cast<std::size_t>(d)].clear();
        }
    }

    initialized_ = true;
    playing_ = false;
    current_music_id_ = 0;
    prev_music_id_ = 0;
    prev_tick_ = 0;
    master_vol_ = 100;
    fadeout_ = false;
    return true;
}

void OrganyaSynth::reset_voices_locked() {
    for (auto& m : melody_) {
        m = MelodyVoice{};
    }
    for (auto& d : drum_voices_) {
        d = DrumVoice{};
    }
}

bool OrganyaSynth::load_song_by_id_locked(int music_id, int start_tick) {
    if (!initialized_ || pe_ == nullptr) {
        return false;
    }
    if (music_id == 0) {
        playing_ = false;
        current_music_id_ = 0;
        reset_voices_locked();
        return true;
    }
    if (music_id < 0 || static_cast<std::size_t>(music_id) >= kMusicTable.size()) {
        return false;
    }
    const auto entry = pe_->find("ORG", kMusicTable[static_cast<std::size_t>(music_id)]);
    if (!entry) {
        return false;
    }
    const auto payload = pe_->read_payload(*entry);
    OrgSong parsed;
    if (!parse_org_data(payload, parsed)) {
        return false;
    }

    song_ = std::move(parsed);
    current_music_id_ = music_id;
    play_p_ = std::max(0, start_tick);
    master_vol_ = 100;
    fadeout_ = false;
    tick_sample_accum_ = 0.0;
    reset_voices_locked();

    for (std::size_t t = 0; t < 16; ++t) {
        std::size_t idx = 0;
        const auto& notes = song_.tracks[t].notes;
        while (idx < notes.size() && notes[idx].x < play_p_) {
            ++idx;
        }
        note_cursor_[t] = idx;
    }
    playing_ = true;
    return true;
}

bool OrganyaSynth::load_track(int music_id) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (music_id != 0 && music_id == current_music_id_ && playing_) {
        return true;
    }
    prev_tick_ = play_p_;
    prev_music_id_ = current_music_id_;
    return load_song_by_id_locked(music_id, 0);
}

void OrganyaSynth::set_fadeout() {
    std::lock_guard<std::mutex> lock(mutex_);
    fadeout_ = true;
}

void OrganyaSynth::recall_previous() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (prev_music_id_ <= 0) {
        return;
    }
    const int target_id = prev_music_id_;
    const int target_tick = prev_tick_;
    load_song_by_id_locked(target_id, target_tick);
}

void OrganyaSynth::step_org_tick_locked() {
    if (!playing_) {
        return;
    }

    if (fadeout_ && master_vol_ > 0) {
        master_vol_ = std::max(0, master_vol_ - 2);
    }

    // Melody tracks 0..7
    for (int t = 0; t < 8; ++t) {
        const auto& track = song_.tracks[static_cast<std::size_t>(t)];
        auto& v = melody_[static_cast<std::size_t>(t)];
        std::size_t& cur = note_cursor_[static_cast<std::size_t>(t)];

        while (cur < track.notes.size() && track.notes[cur].x == play_p_) {
            const auto& n = track.notes[cur];
            if (n.y != 0xFF) {
                const int oct = std::clamp(static_cast<int>(n.y) / 12, 0, 7);
                const int key12 = static_cast<int>(n.y) % 12;
                const auto& ow = kOctWave[static_cast<std::size_t>(oct)];
                const double freq_hz = static_cast<double>(
                    (ow.wave_size * kFreqTable[static_cast<std::size_t>(key12)] * ow.oct_par) / 8 +
                    (static_cast<int>(track.freq) - 1000));
                const bool same_note = v.active && v.key == n.y;
                v.key = n.y;
                v.octave = oct;
                v.wave_no = static_cast<std::uint8_t>(track.wave_no % 100);
                v.loop = (track.pipi == 0);
                v.freq_hz = std::max(100.0, freq_hz);
                if (!same_note) {
                    v.phase = 0.0;
                }
                v.active = true;
                v.remain_ticks = static_cast<int>(n.length);
            }
            if (n.pan != 0xFF) {
                v.pan = static_cast<int>(n.pan);
            }
            if (n.volume != 0xFF) {
                v.volume = static_cast<int>(n.volume);
            }
            ++cur;
        }

        if (v.remain_ticks == 0) {
            v.active = false;
            v.key = 0xFF;
        } else if (v.remain_ticks > 0) {
            --v.remain_ticks;
        }
    }

    // Drum tracks 8..13
    for (int t = 8; t < 16; ++t) {
        const auto& track = song_.tracks[static_cast<std::size_t>(t)];
        auto& dv = drum_voices_[static_cast<std::size_t>(t - 8)];
        std::size_t& cur = note_cursor_[static_cast<std::size_t>(t)];

        while (cur < track.notes.size() && track.notes[cur].x == play_p_) {
            const auto& n = track.notes[cur];
            if (n.y != 0xFF && (t - 8) < 6) {
                dv.drum_index = t - 8;
                dv.pos = 0.0;
                dv.freq_hz = static_cast<double>(static_cast<int>(n.y) * 800 + 100);
                dv.active = !drums_[static_cast<std::size_t>(dv.drum_index)].empty();
            }
            if (n.pan != 0xFF) {
                dv.pan = static_cast<int>(n.pan);
            }
            if (n.volume != 0xFF) {
                dv.volume = static_cast<int>(n.volume);
            }
            ++cur;
        }
    }

    ++play_p_;
    if (song_.end_x > 0 && play_p_ >= song_.end_x) {
        play_p_ = std::max(0, song_.repeat_x);
        for (std::size_t t = 0; t < 16; ++t) {
            std::size_t idx = 0;
            const auto& notes = song_.tracks[t].notes;
            while (idx < notes.size() && notes[idx].x < play_p_) {
                ++idx;
            }
            note_cursor_[t] = idx;
        }
    }
}

void OrganyaSynth::render_pcm(std::int16_t* interleaved_stereo,
                              std::size_t frame_count,
                              int sample_rate) {
    if (interleaved_stereo == nullptr || frame_count == 0 || sample_rate <= 0) {
        return;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    if (!initialized_ || !playing_) {
        std::fill_n(interleaved_stereo, frame_count * 2, std::int16_t{0});
        return;
    }

    const double samples_per_tick =
        (static_cast<double>(sample_rate) * static_cast<double>(song_.wait_ms)) / 1000.0;

    for (std::size_t f = 0; f < frame_count; ++f) {
        if (tick_sample_accum_ <= 0.0) {
            step_org_tick_locked();
            tick_sample_accum_ += samples_per_tick;
        }
        tick_sample_accum_ -= 1.0;

        float mix_l = 0.0f;
        float mix_r = 0.0f;

        for (int t = 0; t < 8; ++t) {
            auto& v = melody_[static_cast<std::size_t>(t)];
            if (!v.active) {
                continue;
            }
            const auto& ow = kOctWave[static_cast<std::size_t>(v.octave)];
            const int total_len = v.loop ? ow.wave_size : (ow.wave_size * ow.oct_size);
            const int idx_in_wave = static_cast<int>(v.phase);
            if (!v.loop && idx_in_wave >= total_len) {
                v.active = false;
                continue;
            }
            const int wrapped = idx_in_wave % ow.wave_size;
            const int w_idx = (wrapped * (256 / ow.wave_size)) & 0xFF;
            const std::int8_t s8 = wave100_[static_cast<std::size_t>(v.wave_no) * 256u +
                                            static_cast<std::size_t>(w_idx)];
            const float sample = static_cast<float>(s8) / 128.0f;

            float gl = 0.0f;
            float gr = 0.0f;
            compute_stereo_gains(v.volume, master_vol_, v.pan, gl, gr);
            mix_l += sample * gl;
            mix_r += sample * gr;

            v.phase += v.freq_hz / static_cast<double>(sample_rate);
            if (v.loop && v.phase >= static_cast<double>(ow.wave_size)) {
                v.phase = std::fmod(v.phase, static_cast<double>(ow.wave_size));
            }
        }

        for (int d = 0; d < 6; ++d) {
            auto& dv = drum_voices_[static_cast<std::size_t>(d)];
            if (!dv.active) {
                continue;
            }
            const auto& pcm = drums_[static_cast<std::size_t>(dv.drum_index)];
            const std::size_t idx = static_cast<std::size_t>(dv.pos);
            if (idx >= pcm.size()) {
                dv.active = false;
                continue;
            }
            const float sample = (static_cast<float>(pcm[idx]) - 128.0f) / 128.0f;
            float gl = 0.0f;
            float gr = 0.0f;
            compute_stereo_gains(dv.volume, master_vol_, dv.pan, gl, gr);
            mix_l += sample * gl;
            mix_r += sample * gr;

            dv.pos += dv.freq_hz / static_cast<double>(sample_rate);
            if (static_cast<std::size_t>(dv.pos) >= pcm.size()) {
                dv.active = false;
            }
        }

        constexpr float kMasterMixScale = 0.30f;
        const int out_l = std::clamp(static_cast<int>(mix_l * kMasterMixScale * 32767.0f), -32768, 32767);
        const int out_r = std::clamp(static_cast<int>(mix_r * kMasterMixScale * 32767.0f), -32768, 32767);
        interleaved_stereo[f * 2 + 0] = static_cast<std::int16_t>(out_l);
        interleaved_stereo[f * 2 + 1] = static_cast<std::int16_t>(out_r);
    }
}

} // namespace cs::audio
