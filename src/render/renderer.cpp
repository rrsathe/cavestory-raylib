#include "render/renderer.hpp"

#include "core/game_mode.hpp"
#include "render/raylib_raii.hpp"
#include "render/stage_scene.hpp"

#include <raylib.h>

#include <algorithm>
#include <cstdio>

namespace cs::render {

std::string_view raylib_version() noexcept {
  return RAYLIB_VERSION;
}

struct Renderer::Impl {
  PresenterConfig config{};
  ScopedWindow window;
  ScopedRenderTexture2D target;
  bool initialized = false;
};

Renderer::Renderer() : impl_(std::make_unique<Impl>()) {}

Renderer::~Renderer() {
  shutdown();
}

bool Renderer::init(const PresenterConfig& config) {
  if (impl_->initialized) {
    return true;
  }

  impl_->config = config;
  SetConfigFlags(FLAG_WINDOW_RESIZABLE);
  InitWindow(config.internal_width * config.window_scale,
             config.internal_height * config.window_scale,
             config.title.c_str());
  impl_->window = ScopedWindow{true};
  // Let Cave Story's Escape menu (Call_Escape 0x40DD70) own ESC instead of raylib's exit key.
  SetExitKey(KEY_NULL);

  if (config.fullscreen) {
    ToggleFullscreen();
  }

  impl_->target.reset(
      LoadRenderTexture(config.internal_width, config.internal_height));
  if (!impl_->target.valid()) {
    impl_->window.reset();
    return false;
  }
  SetTextureFilter(impl_->target.get().texture, TEXTURE_FILTER_POINT);
  impl_->initialized = true;
  return true;
}

void Renderer::shutdown() {
  if (!impl_ || !impl_->initialized) {
    return;
  }
  impl_->target.reset();
  impl_->window.reset();
  impl_->initialized = false;
}

void Renderer::begin_frame() {
  BeginTextureMode(impl_->target.get());
  ClearBackground(BLACK);
}

void Renderer::end_frame() {
  EndTextureMode();

  const float screen_w = static_cast<float>(GetScreenWidth());
  const float screen_h = static_cast<float>(GetScreenHeight());
  const float target_w = static_cast<float>(impl_->config.internal_width);
  const float target_h = static_cast<float>(impl_->config.internal_height);

  const float scale = std::min(screen_w / target_w, screen_h / target_h);
  const float draw_w = target_w * scale;
  const float draw_h = target_h * scale;
  const float draw_x = (screen_w - draw_w) * 0.5f;
  const float draw_y = (screen_h - draw_h) * 0.5f;

  const Rectangle src{0.0f, 0.0f, target_w, -target_h};
  const Rectangle dst{draw_x, draw_y, draw_w, draw_h};

  BeginDrawing();
  ClearBackground(BLACK);
  DrawTexturePro(impl_->target.get().texture, src, dst, Vector2{0.0f, 0.0f},
                 0.0f, WHITE);
  EndDrawing();
}

void Renderer::render_frame(const core::GameStateMachine& gsm,
                            const StageScene* scene, const sim::World* world,
                            int fps, std::uint32_t held_keys,
                            const std::string& config_summary) {
  begin_frame();

  if (gsm.mode() == core::GameMode::Action && scene != nullptr &&
      world != nullptr) {
    scene->draw(*world, impl_->config.internal_width,
                impl_->config.internal_height, fps);
  } else if (gsm.mode() == core::GameMode::Title && scene != nullptr) {
    scene->draw_title(gsm);
  } else {
    const std::string mode_str(gsm.mode_name());
    DrawText("cavestory-raylib  [Milestone 1]", 10, 10, 10, RAYWHITE);
    DrawText(config_summary.c_str(), 10, 26, 10, LIGHTGRAY);

    char line[128];
    std::snprintf(line, sizeof(line), "Mode: %s  Tick: %u  FPS: %d",
                  mode_str.c_str(), static_cast<unsigned>(gsm.mode_ticks()),
                  fps);
    DrawText(line, 10, 44, 10, GREEN);

    std::snprintf(line, sizeof(line), "gKey: 0x%08X",
                  static_cast<unsigned>(held_keys));
    DrawText(line, 10, 60, 10, SKYBLUE);

    if (gsm.mode() == core::GameMode::Title) {
      DrawText(gsm.title_cursor() == 0 ? "> New Game" : "  New Game", 110, 120,
               10, YELLOW);
      DrawText(gsm.title_cursor() == 1 ? "> Load Game" : "  Load Game", 110,
               136, 10, YELLOW);
      DrawText("Press Z to enter Stage", 84, 170, 10, LIGHTGRAY);
    }
  }

  if (gsm.is_escape_open()) {
    DrawRectangle(64, 88, 192, 64, Color{16, 16, 32, 240});
    DrawRectangleLines(64, 88, 192, 64, RAYWHITE);
    DrawText("ESC: Quit", 80, 100, 10, RED);
    DrawText("F1:  Resume", 80, 116, 10, RAYWHITE);
    DrawText("F2:  Reset to Opening", 80, 132, 10, YELLOW);
  }

  end_frame();
}

bool Renderer::should_close() const {
  return WindowShouldClose();
}

}  // namespace cs::render
