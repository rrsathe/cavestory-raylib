#include "core/timing.hpp"

#include <thread>

namespace cs::core {

FixedStepClock::FixedStepClock()
    : start_(std::chrono::steady_clock::now()) {}

void FixedStepClock::reset(std::uint32_t now_ms) noexcept {
    last_tick_ms_ = now_ms;
    initialized_ = true;
}

std::uint32_t FixedStepClock::advance_step(std::uint32_t now_ms) noexcept {
    if (!initialized_) {
        last_tick_ms_ = now_ms;
        initialized_ = true;
        return 0;
    }

    const std::uint32_t next_tick_ms = last_tick_ms_ + kTickPeriodMs;
    if (now_ms < next_tick_ms) {
        return next_tick_ms - now_ms;
    }

    if (now_ms < last_tick_ms_ + kResyncThresholdMs) {
        last_tick_ms_ += kTickPeriodMs;
    } else {
        last_tick_ms_ = now_ms;
    }
    return 0;
}

void FixedStepClock::wait_for_next_tick() {
    while (advance_step(elapsed_ms()) > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

int FixedStepClock::record_frame_and_get_fps(std::uint32_t now_ms) noexcept {
    if (!fps_initialized_) {
        fps_window_start_ms_ = now_ms;
        fps_initialized_ = true;
    }

    ++fps_frame_count_;
    if (fps_window_start_ms_ + 1000u <= now_ms) {
        fps_window_start_ms_ += 1000u;
        current_fps_ = fps_frame_count_;
        fps_frame_count_ = 0;
    }
    return current_fps_;
}

std::uint32_t FixedStepClock::elapsed_ms() const noexcept {
    const auto delta = std::chrono::steady_clock::now() - start_;
    return static_cast<std::uint32_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(delta).count());
}

} // namespace cs::core
