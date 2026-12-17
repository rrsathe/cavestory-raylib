#pragma once

#include <cstdint>
#include <memory>
#include <string>

namespace cs::core {
class GameStateMachine;
}

namespace cs::sim {
class World;
}

namespace cs::render {

class StageScene;

// Verified internal resolution from DirectDraw setup (0x40B450: 0x140 x 0xF0).
inline constexpr int kInternalWidth = 320;
inline constexpr int kInternalHeight = 240;

struct PresenterConfig {
    int internal_width = kInternalWidth;
    int internal_height = kInternalHeight;
    int window_scale = 2;
    bool fullscreen = false;
    std::string title = "Cave Story ~ Doukutsu Monogatari"; // 0x48EFD0
};

class Renderer {
public:
    Renderer();
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    bool init(const PresenterConfig& config);
    void shutdown();

    void begin_frame();
    void end_frame();
    void render_frame(const core::GameStateMachine& gsm,
                      const StageScene* scene,
                      const sim::World* world,
                      int fps,
                      std::uint32_t held_keys,
                      const std::string& config_summary);

    bool should_close() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace cs::render
