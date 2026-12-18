#include "audio/audio.hpp"

#include "audio/audio_raii.hpp"

#include <raylib.h>

#include <array>
#include <cstdint>
#include <unordered_map>

namespace cs::audio {

namespace {
inline constexpr std::size_t kStreamBufferFrames = 2048;
}

struct AudioEngine::RaylibState {
  ScopedAudioDevice device;
  ScopedAudioStream stream;
  std::unordered_map<int, ScopedSound> sounds;
  std::array<std::int16_t, kStreamBufferFrames * 2> mix_buf{};
};

AudioEngine::AudioEngine() = default;

AudioEngine::~AudioEngine() {
  shutdown();
}

bool AudioEngine::load_assets(const std::filesystem::path& audio_dir) {
  pixtone_pcm_ = synthesize_all_builtin_pixtone();
  if (pixtone_pcm_.empty()) {
    return false;
  }
  if (!organya_.init(audio_dir, pixtone_pcm_)) {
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
  rl_->device = ScopedAudioDevice{true};
  SetAudioStreamBufferSizeDefault(static_cast<int>(kStreamBufferFrames));
  rl_->stream.reset(LoadAudioStream(kOrganyaSampleRate, 16, 2));
  if (rl_->stream.valid()) {
    PlayAudioStream(rl_->stream.get());
  }

  for (const auto& [sfx_id, pcm] : pixtone_pcm_) {
    if (pcm.empty()) {
      continue;
    }
    std::vector<std::uint8_t> pcm_copy = pcm;
    Wave wave{};
    wave.frameCount = static_cast<unsigned int>(pcm_copy.size());
    wave.sampleRate = kPixToneSampleRate;
    wave.sampleSize = 8;
    wave.channels = 1;
    wave.data = pcm_copy.data();
    ScopedSound snd{LoadSoundFromWave(wave)};
    if (snd.valid()) {
      rl_->sounds.emplace(sfx_id, std::move(snd));
    }
  }

  device_initialized_ = true;
  return true;
}

void AudioEngine::shutdown() {
  if (!device_initialized_) {
    return;
  }
  rl_.reset();
  device_initialized_ = false;
}

void AudioEngine::update() {
  if (!device_initialized_ || !rl_ || !rl_->stream.valid()) {
    return;
  }
  while (IsAudioStreamProcessed(rl_->stream.get())) {
    organya_.render_pcm(rl_->mix_buf, kOrganyaSampleRate);
    UpdateAudioStream(rl_->stream.get(), rl_->mix_buf.data(),
                      static_cast<int>(kStreamBufferFrames));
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
  if (it == rl_->sounds.end() || !it->second.valid()) {
    return;
  }
  if (mode == 0) {
    StopSound(it->second.get());
  } else {
    PlaySound(it->second.get());
  }
}

}  // namespace cs::audio
