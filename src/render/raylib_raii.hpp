#pragma once

#include <raylib.h>

#include <utility>

namespace cs::render {

/// Non-copyable, movable RAII wrapper for raylib Texture2D (Rule of Five).
class ScopedTexture2D {
 public:
  ScopedTexture2D() noexcept = default;
  explicit ScopedTexture2D(Texture2D tex) noexcept : tex_(tex) {}
  ~ScopedTexture2D() noexcept { reset(); }

  ScopedTexture2D(const ScopedTexture2D&) = delete;
  ScopedTexture2D& operator=(const ScopedTexture2D&) = delete;

  ScopedTexture2D(ScopedTexture2D&& other) noexcept
      : tex_(std::exchange(other.tex_, Texture2D{})) {}

  ScopedTexture2D& operator=(ScopedTexture2D&& other) noexcept {
    if (this != &other) {
      reset();
      tex_ = std::exchange(other.tex_, Texture2D{});
    }
    return *this;
  }

  void reset(Texture2D next = Texture2D{}) noexcept {
    if (tex_.id != 0) {
      UnloadTexture(tex_);
    }
    tex_ = next;
  }

  [[nodiscard]] bool valid() const noexcept { return tex_.id != 0; }
  [[nodiscard]] const Texture2D& get() const noexcept { return tex_; }

 private:
  Texture2D tex_{};
};

/// Non-copyable, movable RAII wrapper for raylib RenderTexture2D (Rule of Five).
class ScopedRenderTexture2D {
 public:
  ScopedRenderTexture2D() noexcept = default;
  explicit ScopedRenderTexture2D(RenderTexture2D rt) noexcept : rt_(rt) {}
  ~ScopedRenderTexture2D() noexcept { reset(); }

  ScopedRenderTexture2D(const ScopedRenderTexture2D&) = delete;
  ScopedRenderTexture2D& operator=(const ScopedRenderTexture2D&) = delete;

  ScopedRenderTexture2D(ScopedRenderTexture2D&& other) noexcept
      : rt_(std::exchange(other.rt_, RenderTexture2D{})) {}

  ScopedRenderTexture2D& operator=(ScopedRenderTexture2D&& other) noexcept {
    if (this != &other) {
      reset();
      rt_ = std::exchange(other.rt_, RenderTexture2D{});
    }
    return *this;
  }

  void reset(RenderTexture2D next = RenderTexture2D{}) noexcept {
    if (rt_.id != 0) {
      UnloadRenderTexture(rt_);
    }
    rt_ = next;
  }

  [[nodiscard]] bool valid() const noexcept { return rt_.id != 0; }
  [[nodiscard]] const RenderTexture2D& get() const noexcept { return rt_; }

 private:
  RenderTexture2D rt_{};
};

/// Non-copyable, movable RAII wrapper for raylib Window lifecycle (Rule of Five).
class ScopedWindow {
 public:
  ScopedWindow() noexcept = default;
  explicit ScopedWindow(bool active) noexcept : active_(active) {}
  ~ScopedWindow() noexcept { reset(); }

  ScopedWindow(const ScopedWindow&) = delete;
  ScopedWindow& operator=(const ScopedWindow&) = delete;

  ScopedWindow(ScopedWindow&& other) noexcept
      : active_(std::exchange(other.active_, false)) {}

  ScopedWindow& operator=(ScopedWindow&& other) noexcept {
    if (this != &other) {
      reset();
      active_ = std::exchange(other.active_, false);
    }
    return *this;
  }

  void reset(bool next = false) noexcept {
    if (active_) {
      CloseWindow();
    }
    active_ = next;
  }

  [[nodiscard]] bool active() const noexcept { return active_; }

 private:
  bool active_ = false;
};

}  // namespace cs::render
