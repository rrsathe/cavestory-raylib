#include "sim/map_collision.hpp"

namespace cs::sim {
namespace {

std::uint32_t judge_hit_block(Player& p,
                              int tx,
                              int ty,
                              std::uint32_t held_keys,
                              const core::ActionBindings& bindings) {
    std::uint32_t hit = 0;

    // Left wall push (0x416E30 lines 22-34)
    if (p.y - p.hit.top < (ty * 16 + 4) * 512 &&
        p.y + p.hit.bottom > (ty * 16 - 4) * 512 &&
        p.x - p.hit.back < (tx * 16 + 8) * 512 &&
        p.x - p.hit.back > tx * 8192) {
        p.x = (tx * 16 + 8) * 512 + p.hit.back;
        if (p.xm < -0x180) p.xm = -0x180;
        if ((held_keys & bindings.left) == 0 && p.xm < 0) p.xm = 0;
        hit |= TileFlag::kHitLeft;
    }

    // Right wall push (0x416E30 lines 35-47)
    if (p.y - p.hit.top < (ty * 16 + 4) * 512 &&
        p.y + p.hit.bottom > (ty * 16 - 4) * 512 &&
        p.x + p.hit.back > (tx * 16 - 8) * 512 &&
        p.x + p.hit.back < tx * 8192) {
        p.x = (tx * 16 - 8) * 512 - p.hit.back;
        if (p.xm > 0x180) p.xm = 0x180;
        if ((held_keys & bindings.right) == 0 && p.xm > 0) p.xm = 0;
        hit |= TileFlag::kHitRight;
    }

    // Ceiling push (0x416E30 lines 48-60)
    if (p.x - p.hit.back < (tx * 16 + 5) * 512 &&
        p.x + p.hit.back > (tx * 16 - 5) * 512 &&
        p.y - p.hit.top < (ty * 16 + 8) * 512 &&
        p.y - p.hit.top > ty * 8192) {
        p.y = (ty * 16 + 8) * 512 + p.hit.top;
        if (p.ym < 0) p.ym = 0;
        hit |= TileFlag::kHitTop;
    }

    // Floor push (0x416E30 lines 61-73)
    if (p.x - p.hit.back < (tx * 16 + 5) * 512 &&
        p.x + p.hit.back > (tx * 16 - 5) * 512 &&
        p.y + p.hit.bottom > (ty * 16 - 8) * 512 &&
        p.y + p.hit.bottom < ty * 8192) {
        p.y = (ty * 16 - 8) * 512 - p.hit.bottom;
        if (p.ym > 0) p.ym = 0;
        hit |= TileFlag::kHitBottom;
    }

    return hit;
}

std::uint32_t judge_hit_triangle_ceil(Player& p, int tx, int ty, int offset_sub, bool right_up) {
    if (p.x >= (tx * 16 + 8) * 512 || p.x <= (tx * 16 - 8) * 512) {
        return 0;
    }
    const std::int32_t dx = p.x - tx * 8192;
    const std::int32_t slope_y = right_up
        ? (ty * 8192 + dx / 2 + offset_sub)
        : (ty * 8192 - dx / 2 + offset_sub);

    if (p.y - p.hit.top < slope_y && p.y + p.hit.bottom > (ty * 16 - 8) * 512) {
        p.y = slope_y + p.hit.top;
        if (p.ym < 0) p.ym = 0;
        return TileFlag::kHitTop;
    }
    return 0;
}

std::uint32_t judge_hit_triangle_floor(Player& p,
                                       int tx,
                                       int ty,
                                       int offset_sub,
                                       bool right_down,
                                       std::uint32_t slope_flag,
                                       std::uint32_t contact_extra) {
    std::uint32_t hit = slope_flag;
    if (p.x >= (tx * 16 + 8) * 512 || p.x <= (tx * 16 - 8) * 512) {
        return hit;
    }
    const std::int32_t dx = p.x - tx * 8192;
    const std::int32_t slope_y = right_down
        ? (ty * 8192 + dx / 2 + offset_sub)
        : (ty * 8192 - dx / 2 + offset_sub);

    if (p.y + p.hit.bottom > slope_y && p.y - p.hit.top < (ty * 16 + 8) * 512) {
        p.y = slope_y - p.hit.bottom;
        if (p.ym > 0) p.ym = 0;
        hit |= TileFlag::kHitBottom | contact_extra;
    }
    return hit;
}

std::uint32_t judge_hit_water(const Player& p, int tx, int ty) {
    if (p.x - p.hit.back < (tx * 16 + 5) * 512 &&
        p.x + p.hit.back > (tx * 16 - 5) * 512 &&
        p.y - p.hit.top < (ty * 16 + 5) * 512 &&
        p.y + p.hit.bottom > ty * 8192) {
        return TileFlag::kWater;
    }
    return 0;
}

std::uint32_t judge_hit_spike(const Player& p, int tx, int ty, std::uint32_t ret_flag) {
    if (p.x - 0x800 < (tx * 16 + 4) * 512 &&
        p.x + 0x800 > (tx * 16 - 4) * 512 &&
        p.y - 0x800 < (ty * 16 + 3) * 512 &&
        p.y + 0x800 > (ty * 16 - 3) * 512) {
        return ret_flag;
    }
    return 0;
}

std::uint32_t judge_hit_wind(const Player& p, int tx, int ty, std::uint32_t wind_flag) {
    if (p.x - p.hit.back < (tx * 16 + 6) * 512 &&
        p.x + p.hit.back > (tx * 16 - 6) * 512 &&
        p.y - p.hit.top < (ty * 16 + 6) * 512 &&
        p.y + p.hit.bottom > (ty * 16 - 6) * 512) {
        return wind_flag;
    }
    return 0;
}

} // namespace

void hit_my_char_map(Player& player,
                     const formats::PxmMap& map,
                     const formats::PxaAttributes& pxa,
                     std::uint32_t held_keys,
                     const core::ActionBindings& bindings) {
    const int base_x = player.x / kTileSubpixel;
    const int base_y = player.y / kTileSubpixel;

    static constexpr int kDx[4] = {0, 1, 0, 1};
    static constexpr int kDy[4] = {0, 0, 1, 1};

    for (int i = 0; i < 4; ++i) {
        const int tx = base_x + kDx[i];
        const int ty = base_y + kDy[i];
        const std::uint8_t attr = pxa.attribute_at(map, tx, ty);

        switch (attr) {
        case 0x02:
        case 0x60:
            player.flag |= judge_hit_water(player, tx, ty);
            break;
        case 0x05:
        case 0x41:
        case 0x43:
        case 0x46:
            player.flag |= judge_hit_block(player, tx, ty, held_keys, bindings);
            break;
        case 0x61:
            player.flag |= judge_hit_block(player, tx, ty, held_keys, bindings);
            player.flag |= judge_hit_water(player, tx, ty);
            break;
        case 0x42:
            player.flag |= judge_hit_spike(player, tx, ty, TileFlag::kSpike);
            break;
        case 0x62:
            player.flag |= judge_hit_spike(player, tx, ty, TileFlag::kSpike | TileFlag::kWater | TileFlag::kBloodWater);
            break;

        // Ceiling slopes 0x50..0x53 & underwater 0x70..0x73
        case 0x50:
            player.flag |= judge_hit_triangle_ceil(player, tx, ty, 0x800, false);
            break;
        case 0x51:
            player.flag |= judge_hit_triangle_ceil(player, tx, ty, -0x800, false);
            break;
        case 0x52:
            player.flag |= judge_hit_triangle_ceil(player, tx, ty, -0x800, true);
            break;
        case 0x53:
            player.flag |= judge_hit_triangle_ceil(player, tx, ty, 0x800, true);
            break;
        case 0x70:
            player.flag |= judge_hit_triangle_ceil(player, tx, ty, 0x800, false);
            player.flag |= judge_hit_water(player, tx, ty);
            break;
        case 0x71:
            player.flag |= judge_hit_triangle_ceil(player, tx, ty, -0x800, false);
            player.flag |= judge_hit_water(player, tx, ty);
            break;
        case 0x72:
            player.flag |= judge_hit_triangle_ceil(player, tx, ty, -0x800, true);
            player.flag |= judge_hit_water(player, tx, ty);
            break;
        case 0x73:
            player.flag |= judge_hit_triangle_ceil(player, tx, ty, 0x800, true);
            player.flag |= judge_hit_water(player, tx, ty);
            break;

        // Floor slopes 0x54..0x57 & underwater 0x74..0x77
        case 0x54:
            player.flag |= judge_hit_triangle_floor(player, tx, ty, -0x800, true, TileFlag::kSlopeFloor1, TileFlag::kHitSlopeLeft);
            break;
        case 0x55:
            player.flag |= judge_hit_triangle_floor(player, tx, ty, 0x800, true, TileFlag::kSlopeFloor2, TileFlag::kHitSlopeLeft);
            break;
        case 0x56:
            player.flag |= judge_hit_triangle_floor(player, tx, ty, 0x800, false, TileFlag::kSlopeFloor3, TileFlag::kHitSlopeRight);
            break;
        case 0x57:
            player.flag |= judge_hit_triangle_floor(player, tx, ty, -0x800, false, TileFlag::kSlopeFloor4, TileFlag::kHitSlopeRight);
            break;
        case 0x74:
            player.flag |= judge_hit_triangle_floor(player, tx, ty, -0x800, true, TileFlag::kSlopeFloor1, TileFlag::kHitSlopeLeft);
            player.flag |= judge_hit_water(player, tx, ty);
            break;
        case 0x75:
            player.flag |= judge_hit_triangle_floor(player, tx, ty, 0x800, true, TileFlag::kSlopeFloor2, TileFlag::kHitSlopeLeft);
            player.flag |= judge_hit_water(player, tx, ty);
            break;
        case 0x76:
            player.flag |= judge_hit_triangle_floor(player, tx, ty, 0x800, false, TileFlag::kSlopeFloor3, TileFlag::kHitSlopeRight);
            player.flag |= judge_hit_water(player, tx, ty);
            break;
        case 0x77:
            player.flag |= judge_hit_triangle_floor(player, tx, ty, -0x800, false, TileFlag::kSlopeFloor4, TileFlag::kHitSlopeRight);
            player.flag |= judge_hit_water(player, tx, ty);
            break;

        // Wind currents 0x80..0x83 & underwater 0xA0..0xA3
        case 0x80:
            player.flag |= judge_hit_wind(player, tx, ty, TileFlag::kWindLeft);
            break;
        case 0x81:
            player.flag |= judge_hit_wind(player, tx, ty, TileFlag::kWindUp);
            break;
        case 0x82:
            player.flag |= judge_hit_wind(player, tx, ty, TileFlag::kWindRight);
            break;
        case 0x83:
            player.flag |= judge_hit_wind(player, tx, ty, TileFlag::kWindDown);
            break;
        case 0xA0:
            player.flag |= judge_hit_wind(player, tx, ty, TileFlag::kWindLeft) | judge_hit_water(player, tx, ty);
            break;
        case 0xA1:
            player.flag |= judge_hit_wind(player, tx, ty, TileFlag::kWindUp) | judge_hit_water(player, tx, ty);
            break;
        case 0xA2:
            player.flag |= judge_hit_wind(player, tx, ty, TileFlag::kWindRight) | judge_hit_water(player, tx, ty);
            break;
        case 0xA3:
            player.flag |= judge_hit_wind(player, tx, ty, TileFlag::kWindDown) | judge_hit_water(player, tx, ty);
            break;
        default:
            break;
        }
    }
}

void hit_box_map(std::int32_t& x,
                 std::int32_t& y,
                 std::int32_t& xm,
                 std::int32_t& ym,
                 const PlayerRect& hit,
                 std::uint32_t& flag,
                 const formats::PxmMap& map,
                 const formats::PxaAttributes& pxa,
                 bool ignore_solid) {
    flag = 0;
    if (ignore_solid) {
        return;
    }

    const int base_x = x / kTileSubpixel;
    const int base_y = y / kTileSubpixel;

    static constexpr int kDx[4] = {0, 1, 0, 1};
    static constexpr int kDy[4] = {0, 0, 1, 1};

    for (int i = 0; i < 4; ++i) {
        const int tx = base_x + kDx[i];
        const int ty = base_y + kDy[i];
        const std::uint8_t attr = pxa.attribute_at(map, tx, ty);
        if (attr == 0x05 || attr == 0x41 || attr == 0x43 || attr == 0x44 || attr == 0x46 || attr == 0x61) {
            // Left wall
            if (y - hit.top < (ty * 16 + 4) * 512 &&
                y + hit.bottom > (ty * 16 - 4) * 512 &&
                x - hit.back < (tx * 16 + 8) * 512 &&
                x - hit.back > tx * 8192) {
                x = (tx * 16 + 8) * 512 + hit.back;
                if (xm < 0) xm = 0;
                flag |= TileFlag::kHitLeft;
            }
            // Right wall
            if (y - hit.top < (ty * 16 + 4) * 512 &&
                y + hit.bottom > (ty * 16 - 4) * 512 &&
                x + hit.back > (tx * 16 - 8) * 512 &&
                x + hit.back < tx * 8192) {
                x = (tx * 16 - 8) * 512 - hit.back;
                if (xm > 0) xm = 0;
                flag |= TileFlag::kHitRight;
            }
            // Ceiling
            if (x - hit.back < (tx * 16 + 5) * 512 &&
                x + hit.back > (tx * 16 - 5) * 512 &&
                y - hit.top < (ty * 16 + 8) * 512 &&
                y - hit.top > ty * 8192) {
                y = (ty * 16 + 8) * 512 + hit.top;
                if (ym < 0) ym = 0;
                flag |= TileFlag::kHitTop;
            }
            // Floor
            if (x - hit.back < (tx * 16 + 5) * 512 &&
                x + hit.back > (tx * 16 - 5) * 512 &&
                y + hit.bottom > (ty * 16 - 8) * 512 &&
                y + hit.bottom < ty * 8192) {
                y = (ty * 16 - 8) * 512 - hit.bottom;
                if (ym > 0) ym = 0;
                flag |= TileFlag::kHitBottom;
            }
        }
    }
}

} // namespace cs::sim
