#include "audio/audio.hpp"

namespace cs::audio {

bool AudioEngine::init() {
    initialized_ = true;
    return true;
}

void AudioEngine::shutdown() {
    initialized_ = false;
}

bool AudioEngine::is_initialized() const {
    return initialized_;
}

} // namespace cs::audio
