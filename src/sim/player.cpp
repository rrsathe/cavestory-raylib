#include "sim/player.hpp"

#include <algorithm>

namespace cs::sim {

void Player::init() {
    cond = PlayerCond::kAlive;
    flag = 0;
    direct = 2;
    up = false;
    down = false;

    x = 0;
    y = 0;
    xm = 0;
    ym = 0;
    tgt_x = 0;
    tgt_y = 0;
    index_x = 0;
    index_y = 0;

    hit = PlayerRect{0xA00, 0x1000, 0xA00, 0x1000};
    view = PlayerRect{0x1000, 0x1000, 0x1000, 0x1000};

    ani_no = 0;
    ani_wait = 0;
    shock = 0;
    life = 3;
    max_life = 3;
    life_br = 3;
    life_br_wait = 0;
    air = 1000;
    air_get = 0;
    star = 0;
    equip = 0;
    ques = false;
    unit = 0;

    src_x = 0;
    src_y = 16;
    src_w = 16;
    src_h = 16;
}

void Player::set_position(std::int32_t new_x, std::int32_t new_y) {
    x = new_x;
    y = new_y;
    tgt_x = new_x;
    tgt_y = new_y;
    index_x = 0;
    index_y = 0;
}

void Player::reset_flags() noexcept {
    flag = 0;
}

void Player::act(bool allow_input,
                 std::uint32_t held_keys,
                 std::uint32_t triggered_keys,
                 const core::ActionBindings& bindings,
                 std::uint32_t game_flags) {
    if ((cond & PlayerCond::kAlive) == 0) {
        return;
    }

    if (shock != 0) {
        --shock;
    }

    if ((cond & PlayerCond::kHidden) != 0) {
        return;
    }

    // Exact dry vs. water constants from ActMyChar_Normal (0x4156C0).
    std::int32_t max_dash = 0x32C;
    std::int32_t gravity1 = 0x50;
    std::int32_t gravity2 = 0x20;
    std::int32_t jump = 0x500;
    std::int32_t dash1 = 0x55;
    std::int32_t dash2 = 0x20;
    std::int32_t resist = 0x33;

    if ((flag & TileFlag::kWater) != 0) {
        max_dash = 0x196;
        gravity1 = 0x28;
        gravity2 = 0x10;
        jump = 0x280;
        dash1 = 0x2A;
        dash2 = 0x10;
        resist = 0x19;
    }

    ques = false;

    const bool on_ground_or_slope =
        (flag & (TileFlag::kHitBottom | TileFlag::kHitSlopeRight | TileFlag::kHitSlopeLeft)) != 0;

    if (!on_ground_or_slope) {
        if (allow_input) {
            if ((held_keys & bindings.left) != 0 && xm > -max_dash) {
                xm -= dash2;
            }
            if ((held_keys & bindings.right) != 0 && xm < max_dash) {
                xm += dash2;
            }
            if ((held_keys & bindings.left) != 0) {
                direct = 0;
            }
            if ((held_keys & bindings.right) != 0) {
                direct = 2;
            }
        }
    } else {
        if (allow_input) {
            if (triggered_keys == bindings.down &&
                held_keys == bindings.down &&
                (cond & PlayerCond::kInteract) == 0 &&
                (game_flags & 4u) == 0) {
                cond |= PlayerCond::kInteract;
                ques = true;
            } else if (held_keys != bindings.down) {
                if ((held_keys & bindings.left) != 0 && xm > -max_dash) {
                    xm -= dash1;
                }
                if ((held_keys & bindings.right) != 0 && xm < max_dash) {
                    xm += dash1;
                }
                if ((held_keys & bindings.left) != 0) {
                    direct = 0;
                }
                if ((held_keys & bindings.right) != 0) {
                    direct = 2;
                }
            }
        }

        if ((cond & PlayerCond::kWalkSound) == 0) { // bit 0x20 in original
            if (xm < 0) {
                if (xm > -resist) {
                    xm = 0;
                } else {
                    xm += resist;
                }
            }
            if (xm > 0) {
                if (xm < resist) {
                    xm = 0;
                } else {
                    xm -= resist;
                }
            }
        }
    }

    if (allow_input) {
        up = (held_keys & bindings.up) != 0;
        down = ((held_keys & bindings.down) != 0) &&
               ((flag & TileFlag::kHitBottom) == 0);

        if ((triggered_keys & bindings.jump) != 0 &&
            on_ground_or_slope &&
            (flag & TileFlag::kWindUp) == 0) {
            ym = -jump;
        }
    }

    if (allow_input &&
        (held_keys & (bindings.left | bindings.right | bindings.up | bindings.jump | bindings.shot)) != 0) {
        cond &= static_cast<std::uint8_t>(~PlayerCond::kInteract);
    }

    // Wind currents (0x4156C0 lines 204-215).
    if ((flag & TileFlag::kWindLeft) != 0)  xm -= 0x88;
    if ((flag & TileFlag::kWindUp) != 0)    ym -= 0x80;
    if ((flag & TileFlag::kWindRight) != 0) xm += 0x88;
    if ((flag & TileFlag::kWindDown) != 0)  ym += 0x55;

    // Gravity (variable jump hold vs. normal).
    if ((flag & TileFlag::kWindUp) == 0 &&
        ym < 0 &&
        allow_input &&
        (held_keys & bindings.jump) != 0) {
        ym += gravity2;
    } else {
        ym += gravity1;
    }

    // Slope adhesion (0x4156C0 lines 273-290).
    if (!allow_input || (triggered_keys & bindings.jump) == 0) {
        if ((flag & TileFlag::kHitSlopeRight) != 0 && xm < 0) {
            ym = -xm;
        }
        if ((flag & TileFlag::kHitSlopeLeft) != 0 && xm > 0) {
            ym = xm;
        }
        if ((flag & TileFlag::kHitBottom) != 0 && (flag & TileFlag::kSlopeFloor4) != 0 && xm < 0) {
            ym = 0x400;
        }
        if ((flag & TileFlag::kHitBottom) != 0 && (flag & TileFlag::kSlopeFloor1) != 0 && xm > 0) {
            ym = 0x400;
        }
        if ((flag & TileFlag::kHitBottom) != 0 &&
            (flag & TileFlag::kSlopeFloor2) != 0 &&
            (flag & TileFlag::kSlopeFloor3) != 0) {
            ym = 0x400;
        }
    }

    // Velocity clamp (0x4156C0 lines 291-318).
    const std::int32_t max_move =
        ((flag & TileFlag::kWater) != 0 && (flag & 0xF000u) == 0) ? 0x2FF : 0x5FF;
    xm = std::clamp(xm, -max_move, max_move);
    ym = std::clamp(ym, -max_move, max_move);

    // Camera lead targets (0x4156C0 lines 361-396).
    if (direct == 0) {
        index_x = std::max(index_x - 0x200, -0x8000);
    } else {
        index_x = std::min(index_x + 0x200, 0x8000);
    }

    if ((held_keys & bindings.up) != 0 && allow_input) {
        index_y = std::max(index_y - 0x200, -0x8000);
    } else if ((held_keys & bindings.down) != 0 && allow_input) {
        index_y = std::min(index_y + 0x200, 0x8000);
    } else {
        if (index_y > 0x200) index_y -= 0x200;
        if (index_y < -0x200) index_y += 0x200;
    }

    tgt_x = x + index_x;
    tgt_y = y + index_y;

    // Position integration (0x4156C0 lines 397-400).
    if (xm > resist || xm < -resist) {
        x += xm;
    }
    y += ym;

    // Underwater air counter (0x4156C0 / PutMyAir 0x41A350).
    if ((flag & TileFlag::kWater) != 0 && (equip & 0x10u) == 0) {
        if ((cond & PlayerCond::kAlive) != 0 && air > 0) {
            --air;
        }
        air_get = 60;
    } else {
        air = 1000;
        if (air_get > 0) {
            --air_get;
        }
    }
}

void Player::animate(bool allow_input,
                     std::uint32_t held_keys,
                     const core::ActionBindings& bindings) {
    if ((cond & PlayerCond::kHidden) != 0) {
        return;
    }

    if ((flag & TileFlag::kHitBottom) == 0) {
        if (up) {
            ani_no = 6;
        } else if (down) {
            ani_no = 10;
        } else if (ym > 0) {
            ani_no = 1;
        } else {
            ani_no = 3;
        }
    } else if ((cond & PlayerCond::kInteract) != 0) {
        ani_no = 11;
    } else if (allow_input && (held_keys & (bindings.left | bindings.right)) != 0) {
        const bool looking_up = (held_keys & bindings.up) != 0;
        cond |= PlayerCond::kWalkSound;
        ++ani_wait;
        if (ani_wait > 4) {
            ani_wait = 0;
            ++ani_no;
        }
        if (looking_up) {
            if (ani_no < 6 || ani_no > 9) {
                ani_no = 6;
            }
        } else {
            if (ani_no < 1 || ani_no > 4) {
                ani_no = 1;
            }
        }
    } else {
        cond &= static_cast<std::uint8_t>(~PlayerCond::kWalkSound);
        ani_no = (allow_input && (held_keys & bindings.up) != 0) ? 5 : 0;
    }

    // Verified sprite rects from AnimationMyChar (0x414BF0).
    static constexpr int kFrameX[12] = {0, 16, 0, 32, 0, 48, 64, 48, 80, 48, 96, 112};
    const int idx = std::clamp(ani_no, 0, 11);
    src_x = kFrameX[idx];
    src_y = (direct == 0) ? 0 : 16;
    src_w = 16;
    src_h = 16;
}

bool Player::damage(std::int32_t amount, bool& out_died) {
    out_died = false;
    if (shock != 0 || amount <= 0) {
        return false;
    }

    cond &= static_cast<std::uint8_t>(~PlayerCond::kInteract);
    shock = 128; // 0x80 ticks (0x419910)
    ym = -0x400;

    life -= amount;
    if (life <= 0) {
        life = 0;
        cond = 0;
        out_died = true;
    }
    return true;
}

void Player::add_life(std::int32_t amount) {
    life = std::min(life + amount, max_life);
}

void Player::add_max_life(std::int32_t amount) {
    max_life += amount;
    if (max_life > 232) {
        max_life = 232;
    }
    life += amount;
    if (life > max_life) {
        life = max_life;
    }
}

} // namespace cs::sim
