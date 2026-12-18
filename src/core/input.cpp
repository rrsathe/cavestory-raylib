#include "core/input.hpp"

namespace cs::core {

ActionBindings build_action_bindings(const ConfigData& cfg,
                                     bool weapon_swap_reverse) {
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

}  // namespace cs::core
