#pragma once

#include "core/input.hpp"

#include <cstdint>
#include <string_view>

namespace cs::core {

// Verified top-level game loop modes from Game (0x40F5F0).
enum class GameMode : std::int32_t {
    Quit = 0,
    Opening = 1, // 0x40F730
    Title = 2,   // 0x40F9B0
    Action = 3,  // 0x410400
};

// Verified Call_Escape (0x40DD70) return codes.
enum class EscapeResult : std::int32_t {
    Quit = 0,
    Resume = 1,
    ResetToOpening = 2,
};

class GameStateMachine {
public:
    static constexpr std::uint32_t kOpeningDurationTicks = 500; // 0x40F730
    static constexpr std::uint32_t kOpeningBlackTicks = 25;     // 500 ms at 50 Hz
    static constexpr std::uint32_t kTitleInputDelayTicks = 10;  // 0x40F9B0 line 196 (9 < local_11c)

    void reset_to_opening() noexcept;
    void set_title_default_cursor(int cursor) noexcept { title_default_cursor_ = (cursor != 0) ? 1 : 0; }
    void step(InputState& input, const ActionBindings& bindings) noexcept;

    [[nodiscard]] GameMode mode() const noexcept { return mode_; }
    [[nodiscard]] bool is_escape_open() const noexcept { return escape_overlay_; }
    [[nodiscard]] std::uint32_t opening_ticks() const noexcept { return opening_ticks_; }
    [[nodiscard]] int title_cursor() const noexcept { return title_cursor_; }
    [[nodiscard]] std::uint32_t mode_ticks() const noexcept { return mode_ticks_; }
    [[nodiscard]] bool entered_title_this_tick() const noexcept { return entered_title_this_tick_; }
    [[nodiscard]] bool entered_action_this_tick() const noexcept { return entered_action_this_tick_; }
    [[nodiscard]] bool title_cursor_moved_this_tick() const noexcept { return title_cursor_moved_this_tick_; }
    [[nodiscard]] std::string_view mode_name() const noexcept;

private:
    void enter_mode(GameMode next) noexcept;

    GameMode mode_ = GameMode::Opening;
    bool escape_overlay_ = false;
    std::uint32_t opening_ticks_ = 0;
    std::uint32_t opening_fade_ticks_ = 0;
    bool opening_finishing_ = false;
    int title_cursor_ = 0; // 0 = New, 1 = Load
    int title_default_cursor_ = 0;
    std::uint32_t mode_ticks_ = 0;
    bool entered_title_this_tick_ = false;
    bool entered_action_this_tick_ = false;
    bool title_cursor_moved_this_tick_ = false;
};

} // namespace cs::core
