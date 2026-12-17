#include "core/game_mode.hpp"

namespace cs::core {

void GameStateMachine::reset_to_opening() noexcept {
    escape_overlay_ = false;
    enter_mode(GameMode::Opening);
}

void GameStateMachine::enter_mode(GameMode next) noexcept {
    mode_ = next;
    mode_ticks_ = 0;
    opening_ticks_ = 0;
    opening_fade_ticks_ = 0;
    opening_finishing_ = false;
    if (next == GameMode::Title) {
        title_cursor_ = title_default_cursor_;
        entered_title_this_tick_ = true;
    } else if (next == GameMode::Action) {
        entered_action_this_tick_ = true;
    }
}

void GameStateMachine::step(InputState& input, const ActionBindings& bindings) noexcept {
    entered_title_this_tick_ = false;
    entered_action_this_tick_ = false;
    title_cursor_moved_this_tick_ = false;

    if (mode_ == GameMode::Quit) {
        return;
    }

    if (escape_overlay_) {
        if ((input.triggered & KeyMask::kEscape) != 0) {
            escape_overlay_ = false;
            mode_ = GameMode::Quit;
            input.clear_triggers();
            return;
        }
        if ((input.triggered & KeyMask::kF1) != 0) {
            escape_overlay_ = false;
            input.clear_triggers();
            return;
        }
        if ((input.triggered & KeyMask::kF2) != 0) {
            reset_to_opening();
            input.clear_triggers();
            return;
        }
        return;
    }

    switch (mode_) {
    case GameMode::Opening:
        if ((input.held & KeyMask::kEscape) != 0) {
            escape_overlay_ = true;
            input.clear_triggers();
            return;
        }
        if (!opening_finishing_) {
            if (opening_ticks_ < kOpeningDurationTicks && (input.held & bindings.ok) == 0) {
                ++opening_ticks_;
                ++mode_ticks_;
            } else {
                opening_finishing_ = true;
                opening_fade_ticks_ = 0;
            }
        } else {
            ++opening_fade_ticks_;
            if (opening_fade_ticks_ >= kOpeningBlackTicks) {
                enter_mode(GameMode::Title);
            }
        }
        break;

    case GameMode::Title:
        if ((input.held & KeyMask::kEscape) != 0) {
            escape_overlay_ = true;
            input.clear_triggers();
            return;
        }
        if ((input.triggered & (bindings.up | bindings.down)) != 0) {
            title_cursor_ = (title_cursor_ == 0) ? 1 : 0;
            title_cursor_moved_this_tick_ = true;
        }
        if (mode_ticks_ >= kTitleInputDelayTicks && (input.triggered & bindings.ok) != 0) {
            enter_mode(GameMode::Action);
            return;
        }
        ++mode_ticks_;
        break;

    case GameMode::Action:
        if ((input.triggered & KeyMask::kEscape) != 0) {
            escape_overlay_ = true;
            input.clear_triggers();
            return;
        }
        ++mode_ticks_;
        break;

    case GameMode::Quit:
        break;
    }
}

std::string_view GameStateMachine::mode_name() const noexcept {
    switch (mode_) {
    case GameMode::Quit:
        return "Quit";
    case GameMode::Opening:
        return "Opening";
    case GameMode::Title:
        return "Title";
    case GameMode::Action:
        return "Action";
    default:
        return "Unknown";
    }
}

} // namespace cs::core
