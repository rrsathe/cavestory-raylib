#include "render/input_raylib.hpp"

#include <raylib.h>

#include <array>

namespace cs::render {

std::uint32_t poll_raylib_keys(const core::ActionBindings& bindings,
                               bool joystick_enabled) {
  std::uint32_t mask = 0;

  if (IsKeyDown(KEY_LEFT)) {
    mask |= core::KeyMask::kLeft;
  }
  if (IsKeyDown(KEY_RIGHT)) {
    mask |= core::KeyMask::kRight;
  }
  if (IsKeyDown(KEY_UP)) {
    mask |= core::KeyMask::kUp;
  }
  if (IsKeyDown(KEY_DOWN)) {
    mask |= core::KeyMask::kDown;
  }
  if (IsKeyDown(KEY_W)) {
    mask |= core::KeyMask::kMap;
  }
  if (IsKeyDown(KEY_X)) {
    mask |= core::KeyMask::kX;
  }
  if (IsKeyDown(KEY_Z)) {
    mask |= core::KeyMask::kZ;
  }
  if (IsKeyDown(KEY_S)) {
    mask |= core::KeyMask::kS;
  }
  if (IsKeyDown(KEY_A)) {
    mask |= core::KeyMask::kA;
  }
  if (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) {
    mask |= core::KeyMask::kShift;
  }
  if (IsKeyDown(KEY_F1)) {
    mask |= core::KeyMask::kF1;
  }
  if (IsKeyDown(KEY_F2)) {
    mask |= core::KeyMask::kF2;
  }
  if (IsKeyDown(KEY_Q)) {
    mask |= core::KeyMask::kItem;
  }
  if (IsKeyDown(KEY_ESCAPE)) {
    mask |= core::KeyMask::kEscape;
  }
  if (IsKeyDown(KEY_COMMA)) {
    mask |= core::KeyMask::kComma;
  }
  if (IsKeyDown(KEY_PERIOD)) {
    mask |= core::KeyMask::kPeriod;
  }
  if (IsKeyDown(KEY_SLASH)) {
    mask |= core::KeyMask::kSlash;
  }
  if (IsKeyDown(KEY_L)) {
    mask |= core::KeyMask::kL;
  }
  if (IsKeyDown(KEY_EQUAL) || IsKeyDown(KEY_SEMICOLON)) {
    mask |= core::KeyMask::kPlus;
  }

  if (joystick_enabled && IsGamepadAvailable(0)) {
    const float axis_x = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_X);
    const float axis_y = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_Y);
    if (axis_x < -0.5f ||
        IsGamepadButtonDown(0, GAMEPAD_BUTTON_LEFT_FACE_LEFT)) {
      mask |= bindings.left;
    }
    if (axis_x > 0.5f ||
        IsGamepadButtonDown(0, GAMEPAD_BUTTON_LEFT_FACE_RIGHT)) {
      mask |= bindings.right;
    }
    if (axis_y < -0.5f || IsGamepadButtonDown(0, GAMEPAD_BUTTON_LEFT_FACE_UP)) {
      mask |= bindings.up;
    }
    if (axis_y > 0.5f ||
        IsGamepadButtonDown(0, GAMEPAD_BUTTON_LEFT_FACE_DOWN)) {
      mask |= bindings.down;
    }

    const std::array<int, core::kJoystickButtonCount> pad_buttons = {
        GAMEPAD_BUTTON_RIGHT_FACE_DOWN, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT,
        GAMEPAD_BUTTON_RIGHT_FACE_LEFT, GAMEPAD_BUTTON_RIGHT_FACE_UP,
        GAMEPAD_BUTTON_LEFT_TRIGGER_1,  GAMEPAD_BUTTON_RIGHT_TRIGGER_1,
        GAMEPAD_BUTTON_MIDDLE_LEFT,     GAMEPAD_BUTTON_MIDDLE_RIGHT,
    };
    for (std::size_t i = 0; i < core::kJoystickButtonCount; ++i) {
      if (IsGamepadButtonDown(0, pad_buttons[i])) {
        mask |= bindings.joystick_buttons[i];
      }
    }
  }

  return mask;
}

}  // namespace cs::render
