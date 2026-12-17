#include "core/input.hpp"

#include <raylib.h>

namespace cs::core {

ActionBindings build_action_bindings(const ConfigData& cfg, bool weapon_swap_reverse) {
    ActionBindings b;

    if (cfg.attack_button_mode == AttackButtonMode::XJumpZShot) {
        b.jump = KeyMask::kX;
        b.shot = KeyMask::kZ;
    } else {
        b.jump = KeyMask::kZ;
        b.shot = KeyMask::kX;
    }

    if (cfg.ok_button_mode == OkButtonMode::ShotIsOk) {
        b.ok = b.shot;
        b.cancel = b.jump;
    } else {
        b.ok = b.jump;
        b.cancel = b.shot;
    }

    if (weapon_swap_reverse) {
        b.arms_next = KeyMask::kA;
        b.arms_prev = KeyMask::kS;
    } else {
        b.arms_next = KeyMask::kS;
        b.arms_prev = KeyMask::kA;
    }

    if (cfg.move_button_mode == MoveButtonMode::CommaPeriodSlash) {
        b.left = KeyMask::kComma;
        b.up = KeyMask::kAltUp;
        b.right = KeyMask::kSlash;
        b.down = KeyMask::kPeriod;
    } else {
        b.left = KeyMask::kLeft;
        b.up = KeyMask::kUp;
        b.right = KeyMask::kRight;
        b.down = KeyMask::kDown;
    }

    for (std::size_t i = 0; i < kJoystickButtonCount; ++i) {
        switch (cfg.joystick_button[i]) {
        case static_cast<std::int32_t>(JoystickAction::Jump):
            b.joystick_buttons[i] = b.jump;
            break;
        case static_cast<std::int32_t>(JoystickAction::Shot):
            b.joystick_buttons[i] = b.shot;
            break;
        case static_cast<std::int32_t>(JoystickAction::ArmsNext):
            b.joystick_buttons[i] = b.arms_next;
            break;
        case static_cast<std::int32_t>(JoystickAction::Item):
            b.joystick_buttons[i] = b.item;
            break;
        case static_cast<std::int32_t>(JoystickAction::Map):
            b.joystick_buttons[i] = b.map;
            break;
        case static_cast<std::int32_t>(JoystickAction::ArmsPrev):
            b.joystick_buttons[i] = b.arms_prev;
            break;
        default:
            b.joystick_buttons[i] = 0;
            break;
        }
    }

    return b;
}

void InputState::update_triggers() noexcept {
    triggered = held & (held ^ prev_held);
    prev_held = held;
}

void InputState::clear_triggers() noexcept {
    triggered = 0;
}

void InputState::poll_raylib(const ActionBindings& bindings, bool joystick_enabled) {
    std::uint32_t mask = 0;

    if (IsKeyDown(KEY_LEFT))  mask |= KeyMask::kLeft;
    if (IsKeyDown(KEY_RIGHT)) mask |= KeyMask::kRight;
    if (IsKeyDown(KEY_UP))    mask |= KeyMask::kUp;
    if (IsKeyDown(KEY_DOWN))  mask |= KeyMask::kDown;
    if (IsKeyDown(KEY_W))     mask |= KeyMask::kMap;
    if (IsKeyDown(KEY_X))     mask |= KeyMask::kX;
    if (IsKeyDown(KEY_Z))     mask |= KeyMask::kZ;
    if (IsKeyDown(KEY_S))     mask |= KeyMask::kS;
    if (IsKeyDown(KEY_A))     mask |= KeyMask::kA;
    if (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) mask |= KeyMask::kShift;
    if (IsKeyDown(KEY_F1))     mask |= KeyMask::kF1;
    if (IsKeyDown(KEY_F2))     mask |= KeyMask::kF2;
    if (IsKeyDown(KEY_Q))      mask |= KeyMask::kItem;
    if (IsKeyDown(KEY_ESCAPE)) mask |= KeyMask::kEscape;
    if (IsKeyDown(KEY_COMMA))  mask |= KeyMask::kComma;
    if (IsKeyDown(KEY_PERIOD)) mask |= KeyMask::kPeriod;
    if (IsKeyDown(KEY_SLASH))  mask |= KeyMask::kSlash;
    if (IsKeyDown(KEY_L))      mask |= KeyMask::kL;
    if (IsKeyDown(KEY_EQUAL) || IsKeyDown(KEY_SEMICOLON)) mask |= KeyMask::kPlus;

    if (joystick_enabled && IsGamepadAvailable(0)) {
        const float axis_x = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_X);
        const float axis_y = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_Y);
        if (axis_x < -0.5f || IsGamepadButtonDown(0, GAMEPAD_BUTTON_LEFT_FACE_LEFT))  mask |= bindings.left;
        if (axis_x > 0.5f  || IsGamepadButtonDown(0, GAMEPAD_BUTTON_LEFT_FACE_RIGHT)) mask |= bindings.right;
        if (axis_y < -0.5f || IsGamepadButtonDown(0, GAMEPAD_BUTTON_LEFT_FACE_UP))    mask |= bindings.up;
        if (axis_y > 0.5f  || IsGamepadButtonDown(0, GAMEPAD_BUTTON_LEFT_FACE_DOWN))  mask |= bindings.down;

        const std::array<int, kJoystickButtonCount> pad_buttons = {
            GAMEPAD_BUTTON_RIGHT_FACE_DOWN,
            GAMEPAD_BUTTON_RIGHT_FACE_RIGHT,
            GAMEPAD_BUTTON_RIGHT_FACE_LEFT,
            GAMEPAD_BUTTON_RIGHT_FACE_UP,
            GAMEPAD_BUTTON_LEFT_TRIGGER_1,
            GAMEPAD_BUTTON_RIGHT_TRIGGER_1,
            GAMEPAD_BUTTON_MIDDLE_LEFT,
            GAMEPAD_BUTTON_MIDDLE_RIGHT,
        };
        for (std::size_t i = 0; i < kJoystickButtonCount; ++i) {
            if (IsGamepadButtonDown(0, pad_buttons[i])) {
                mask |= bindings.joystick_buttons[i];
            }
        }
    }

    held = mask;
}

} // namespace cs::core
