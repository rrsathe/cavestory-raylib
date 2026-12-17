#pragma once

namespace cs::audio {

class AudioEngine {
public:
    bool init();
    void shutdown();
    bool is_initialized() const;

private:
    bool initialized_ = false;
};

} // namespace cs::audio
