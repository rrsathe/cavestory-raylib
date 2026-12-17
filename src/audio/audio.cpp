#include "audio/audio.hpp"

#include <raylib.h>

#include <array>
#include <cstdint>
#include <cstring>
#include <unordered_map>

namespace cs::audio {

namespace {
inline constexpr std::size_t kStreamBufferFrames = 2048;
}

struct AudioEngine::RaylibState {
    AudioStream stream{};
    bool stream_loaded = false;
    std::unordered_map<int, Sound> sounds;
    std::array<std::int16_t, kStreamBufferFrames * 2> mix_buf{};
};

AudioEngine::AudioEngine() = default;

AudioEngine::~AudioEngine() {
    shutdown();
}

bool AudioEngine::load_assets(const formats::PeResourceArchive& pe) {
    if (!load_all_pixtone_from_exe(pe, pixtone_pcm_)) {
        return false;
    }
    if (!organya_.init(pe, pixtone_pcm_)) {
        return false;
    }
    assets_loaded_ = true;
    return true;
}

bool AudioEngine::init_device() {
    if (device_initialized_) {
        return true;
    }
    InitAudioDevice();
    if (!IsAudioDeviceReady()) {
        return false;
    }

    rl_ = std::make_unique<RaylibState>();
    SetAudioStreamBufferSizeDefault(static_cast<int>(kStreamBufferFrames));
    rl_->stream = LoadAudioStream(kOrganyaSampleRate, 16, 2);
    if (rl_->stream.buffer != nullptr) {
        rl_->stream_loaded = true;
        PlayAudioStream(rl_->stream);
    }

    for (const auto& [sfx_id, pcm] : pixtone_pcm_) {
        if (pcm.empty()) {
            continue;
        }
        Wave wave{};
        wave.frameCount = static_cast<unsigned int>(pcm.size());
        wave.sampleRate = kPixToneSampleRate;
        wave.sampleSize = 8;
        wave.channels = 1;
        wave.data = MemAlloc(static_cast<unsigned int>(pcm.size()));
        if (wave.data != nullptr) {
            std::memcpy(wave.data, pcm.data(), pcm.size());
            Sound snd = LoadSoundFromWave(wave);
            UnloadWave(wave);
            if (snd.frameCount > 0) {
                rl_->sounds[sfx_id] = snd;
            }
        }
    }

    device_initialized_ = true;
    return true;
}

void AudioEngine::shutdown() {
    if (!device_initialized_) {
        return;
    }
    if (rl_) {
        for (auto& [id, snd] : rl_->sounds) {
            (void)id;
            UnloadSound(snd);
        }
        rl_->sounds.clear();
        if (rl_->stream_loaded) {
            StopAudioStream(rl_->stream);
            UnloadAudioStream(rl_->stream);
            rl_->stream_loaded = false;
        }
        rl_.reset();
    }
    if (IsAudioDeviceReady()) {
        CloseAudioDevice();
    }
    device_initialized_ = false;
}

void AudioEngine::update() {
    if (!device_initialized_ || !rl_ || !rl_->stream_loaded) {
        return;
    }
    while (IsAudioStreamProcessed(rl_->stream)) {
        organya_.render_pcm(rl_->mix_buf.data(), kStreamBufferFrames, kOrganyaSampleRate);
        UpdateAudioStream(rl_->stream, rl_->mix_buf.data(), static_cast<int>(kStreamBufferFrames));
    }
}

void AudioEngine::change_music(int music_id) {
    organya_.load_track(music_id);
}

void AudioEngine::fade_music() {
    organya_.set_fadeout();
}

void AudioEngine::recall_music() {
    organya_.recall_previous();
}

void AudioEngine::play_sfx(int sfx_id, int mode) {
    if (!device_initialized_ || !rl_) {
        return;
    }
    const auto it = rl_->sounds.find(sfx_id);
    if (it == rl_->sounds.end()) {
        return;
    }
    if (mode == 0) {
        StopSound(it->second);
    } else {
        PlaySound(it->second);
    }
}

} // namespace cs::audio
