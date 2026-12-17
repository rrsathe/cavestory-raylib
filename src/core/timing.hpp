#pragma once

#include <chrono>
#include <cstdint>

namespace cs::core {

// Verified frame pacing constants from Flip_SystemTask (0x40B340) & CountFramePerSecound (0x4123A0).
inline constexpr std::uint32_t kTickPeriodMs = 20;      // 0x14 ms -> 50.0 Hz
inline constexpr std::uint32_t kResyncThresholdMs = 100; // Catch-up clamp
inline constexpr int kTargetFps = 50;

class FixedStepClock {
public:
    FixedStepClock();

    /// Resets clock origin to `now_ms`.
    void reset(std::uint32_t now_ms) noexcept;

    /// Checks if `now_ms` has reached the next 20 ms tick.
    /// Returns 0 if a step should run (and advances internal `last_tick_ms_`),
    /// or the remaining milliseconds to wait if not yet due.
    [[nodiscard]] std::uint32_t advance_step(std::uint32_t now_ms) noexcept;

    /// Blocks using Sleep(1)-equivalent until the next 20 ms tick.
    void wait_for_next_tick();

    /// Records a presented frame and returns the 1-second windowed FPS (0x4123A0).
    [[nodiscard]] int record_frame_and_get_fps(std::uint32_t now_ms) noexcept;

    /// Returns elapsed milliseconds since clock construction.
    [[nodiscard]] std::uint32_t elapsed_ms() const noexcept;

private:
    std::chrono::steady_clock::time_point start_;
    std::uint32_t last_tick_ms_ = 0;
    bool initialized_ = false;

    std::uint32_t fps_window_start_ms_ = 0;
    int fps_frame_count_ = 0;
    int current_fps_ = 0;
    bool fps_initialized_ = false;
};

} // namespace cs::core
