#pragma once

#include <raylib.h>

#include <utility>

namespace cs::audio {

/// Non-copyable, movable RAII wrapper for raylib AudioDevice (Rule of Five).
class ScopedAudioDevice {
 public:
  ScopedAudioDevice() noexcept = default;
  explicit ScopedAudioDevice(bool active) noexcept : active_(active) {}
  ~ScopedAudioDevice() noexcept { reset(); }

  ScopedAudioDevice(const ScopedAudioDevice&) = delete;
  ScopedAudioDevice& operator=(const ScopedAudioDevice&) = delete;

  ScopedAudioDevice(ScopedAudioDevice&& other) noexcept
      : active_(std::exchange(other.active_, false)) {}

  ScopedAudioDevice& operator=(ScopedAudioDevice&& other) noexcept {
    if (this != &other) {
      reset();
      active_ = std::exchange(other.active_, false);
    }
    return *this;
  }

  void reset(bool next = false) noexcept {
    if (active_ && IsAudioDeviceReady()) {
      CloseAudioDevice();
    }
    active_ = next;
  }

  [[nodiscard]] bool active() const noexcept { return active_; }

 private:
  bool active_ = false;
};

/// Non-copyable, movable RAII wrapper for raylib AudioStream (Rule of Five).
class ScopedAudioStream {
 public:
  ScopedAudioStream() noexcept = default;
  explicit ScopedAudioStream(AudioStream stream) noexcept : stream_(stream) {}
  ~ScopedAudioStream() noexcept { reset(); }

  ScopedAudioStream(const ScopedAudioStream&) = delete;
  ScopedAudioStream& operator=(const ScopedAudioStream&) = delete;

  ScopedAudioStream(ScopedAudioStream&& other) noexcept
      : stream_(std::exchange(other.stream_, AudioStream{})) {}

  ScopedAudioStream& operator=(ScopedAudioStream&& other) noexcept {
    if (this != &other) {
      reset();
      stream_ = std::exchange(other.stream_, AudioStream{});
    }
    return *this;
  }

  void reset(AudioStream next = AudioStream{}) noexcept {
    if (stream_.buffer != nullptr) {
      StopAudioStream(stream_);
      UnloadAudioStream(stream_);
    }
    stream_ = next;
  }

  [[nodiscard]] bool valid() const noexcept {
    return stream_.buffer != nullptr;
  }
  [[nodiscard]] const AudioStream& get() const noexcept { return stream_; }

 private:
  AudioStream stream_{};
};

/// Non-copyable, movable RAII wrapper for raylib Sound (Rule of Five).
class ScopedSound {
 public:
  ScopedSound() noexcept = default;
  explicit ScopedSound(Sound sound) noexcept : sound_(sound) {}
  ~ScopedSound() noexcept { reset(); }

  ScopedSound(const ScopedSound&) = delete;
  ScopedSound& operator=(const ScopedSound&) = delete;

  ScopedSound(ScopedSound&& other) noexcept
      : sound_(std::exchange(other.sound_, Sound{})) {}

  ScopedSound& operator=(ScopedSound&& other) noexcept {
    if (this != &other) {
      reset();
      sound_ = std::exchange(other.sound_, Sound{});
    }
    return *this;
  }

  void reset(Sound next = Sound{}) noexcept {
    if (sound_.frameCount > 0) {
      UnloadSound(sound_);
    }
    sound_ = next;
  }

  [[nodiscard]] bool valid() const noexcept { return sound_.frameCount > 0; }
  [[nodiscard]] const Sound& get() const noexcept { return sound_; }

 private:
  Sound sound_{};
};

}  // namespace cs::audio
