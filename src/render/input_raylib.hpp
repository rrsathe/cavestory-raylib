#pragma once

#include "core/input.hpp"

#include <cstdint>

namespace cs::render {

/// Polls raylib keyboard (and optional gamepad 0) into a gKey bitmask.
[[nodiscard]] std::uint32_t poll_raylib_keys(
    const core::ActionBindings& bindings, bool joystick_enabled);

}  // namespace cs::render
