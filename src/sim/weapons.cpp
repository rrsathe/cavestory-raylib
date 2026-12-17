#include "sim/weapons.hpp"

#include "sim/map_collision.hpp"

#include <algorithm>

namespace cs::sim {
namespace {

// Verified gArmsLevelTable (0x493660): 14 weapons x 3 levels.
constexpr int kArmsLevelTable[14][3] = {
    {0, 0, 100},
    {30, 40, 16},
    {10, 20, 10}, // Polar Star
    {10, 20, 20},
    {30, 40, 10},
    {10, 20, 10},
    {10, 20, 30},
    {10, 20, 5},
    {10, 20, 100},
    {30, 60, 0},
    {30, 60, 10},
    {10, 20, 100},
    {1, 1, 1},
    {40, 60, 200},
};

struct PolStarSpec {
    int bullet_code;
    int damage;
    int life_count;
};

constexpr PolStarSpec kPolStarSpecs[3] = {
    {4, 1, 8},
    {5, 2, 12},
    {6, 4, 16},
};

} // namespace

void WeaponSystem::clear() {
    slots_.fill(WeaponSlot{});
    selected_ = 0;
    bullets_.fill(Bullet{});
    empty_cooldown_ = 0;
}

bool WeaponSystem::add_weapon(std::int32_t code, std::int32_t max_ammo) {
    for (auto& s : slots_) {
        if (s.code == code) {
            s.max_ammo += max_ammo;
            s.ammo += max_ammo;
            if (s.ammo > s.max_ammo) s.ammo = s.max_ammo;
            return true;
        }
    }
    for (auto& s : slots_) {
        if (s.code == 0) {
            s.code = code;
            s.level = 1;
            s.exp = 0;
            s.max_ammo = max_ammo;
            s.ammo = max_ammo;
            return true;
        }
    }
    return false;
}

bool WeaponSystem::remove_weapon(std::int32_t code) {
    for (std::size_t i = 0; i < kMaxWeapons; ++i) {
        if (slots_[i].code == code) {
            for (std::size_t j = i; j + 1 < kMaxWeapons; ++j) {
                slots_[j] = slots_[j + 1];
            }
            slots_.back() = WeaponSlot{};
            if (selected_ >= kMaxWeapons || slots_[selected_].code == 0) {
                selected_ = 0;
            }
            return true;
        }
    }
    return false;
}

bool WeaponSystem::has_weapon(std::int32_t code) const noexcept {
    for (const auto& s : slots_) {
        if (s.code == code) return true;
    }
    return false;
}

void WeaponSystem::refill_all_ammo() {
    for (auto& s : slots_) {
        if (s.code != 0) {
            s.ammo = s.max_ammo;
        }
    }
}

void WeaponSystem::rotate_next() {
    for (std::size_t step = 1; step < kMaxWeapons; ++step) {
        const std::size_t idx = (selected_ + step) % kMaxWeapons;
        if (slots_[idx].code != 0) {
            selected_ = idx;
            return;
        }
    }
}

void WeaponSystem::rotate_prev() {
    for (std::size_t step = 1; step < kMaxWeapons; ++step) {
        const std::size_t idx = (selected_ + kMaxWeapons - step) % kMaxWeapons;
        if (slots_[idx].code != 0) {
            selected_ = idx;
            return;
        }
    }
}

void WeaponSystem::select_slot(std::size_t slot) noexcept {
    if (slot < kMaxWeapons && slots_[slot].code != 0) {
        selected_ = slot;
    }
}

void WeaponSystem::set_slots_and_selected(const std::array<WeaponSlot, kMaxWeapons>& slots,
                                          std::size_t selected) noexcept {
    slots_ = slots;
    bullets_.fill(Bullet{});
    empty_cooldown_ = 0;
    if (selected < kMaxWeapons && slots_[selected].code != 0) {
        selected_ = selected;
    } else {
        selected_ = 0;
    }
}

int WeaponSystem::exp_for_next_level(std::int32_t code, std::int32_t level) const noexcept {
    if (code < 0 || code >= 14 || level < 1 || level > 3) {
        return 100;
    }
    return kArmsLevelTable[code][level - 1];
}

void WeaponSystem::add_exp(std::int32_t amount) {
    WeaponSlot& w = slots_[selected_];
    if (w.code <= 0 || w.code >= 14) {
        return;
    }
    w.exp += amount;
    if (w.level == 3) {
        const int cap = exp_for_next_level(w.code, 3);
        if (w.exp >= cap) {
            w.exp = cap;
        }
    } else {
        while (w.level < 3) {
            const int req = exp_for_next_level(w.code, w.level);
            if (w.exp >= req) {
                ++w.level;
                w.exp = 0;
            } else {
                break;
            }
        }
    }
}

void WeaponSystem::lose_exp(std::int32_t amount) {
    WeaponSlot& w = slots_[selected_];
    if (w.code <= 0 || w.code >= 14) {
        return;
    }
    w.exp -= amount;
    while (w.exp < 0) {
        if (w.level > 1) {
            --w.level;
            w.exp += exp_for_next_level(w.code, w.level);
        } else {
            w.exp = 0;
            break;
        }
    }
}

const WeaponSlot* WeaponSystem::current_weapon() const noexcept {
    if (slots_[selected_].code == 0) {
        return nullptr;
    }
    return &slots_[selected_];
}

bool WeaponSystem::try_shoot(const Player& player,
                             std::uint32_t triggered_keys,
                             const core::ActionBindings& bindings) {
    if (empty_cooldown_ > 0) {
        --empty_cooldown_;
    }
    if ((player.cond & PlayerCond::kHidden) != 0) {
        return false;
    }
    if ((triggered_keys & bindings.shot) == 0) {
        return false;
    }
    const WeaponSlot* w = current_weapon();
    if (!w) {
        return false;
    }

    if (w->code == 2) { // Polar Star (0x41DE60)
        int active_count = 0;
        for (const auto& b : bullets_) {
            if (b.active && (b.code == 4 || b.code == 5 || b.code == 6)) {
                ++active_count;
            }
        }
        if (active_count >= 2) {
            return false;
        }

        const int lvl = std::clamp(w->level, 1, 3);
        const PolStarSpec& spec = kPolStarSpecs[lvl - 1];

        for (auto& b : bullets_) {
            if (!b.active) {
                b = Bullet{};
                b.active = true;
                b.code = spec.bullet_code;
                b.bbits = 0x20u;
                b.damage = spec.damage;
                b.life = 1;
                b.life_count = spec.life_count;
                b.enemy_xl = 6 * kSubpixel;
                b.enemy_yl = 6 * kSubpixel;
                b.block_xl = 2 * kSubpixel;
                b.block_yl = 2 * kSubpixel;

                if (player.up) {
                    b.direct = 1;
                    b.x = player.x + (player.direct == 0 ? -0x200 : 0x200);
                    b.y = player.y - 0x1000;
                } else if (player.down) {
                    b.direct = 3;
                    b.x = player.x + (player.direct == 0 ? -0x200 : 0x200);
                    b.y = player.y + 0x1000;
                } else if (player.direct == 0) {
                    b.direct = 0;
                    b.x = player.x - 0xC00;
                    b.y = player.y + 0x600;
                } else {
                    b.direct = 2;
                    b.x = player.x + 0xC00;
                    b.y = player.y + 0x600;
                }
                return true;
            }
        }
    }

    return false;
}

void WeaponSystem::update_bullets(const formats::PxmMap& map,
                                  const formats::PxaAttributes& pxa) {
    for (auto& b : bullets_) {
        if (!b.active) {
            continue;
        }
        if (b.life < 1) {
            b.active = false;
            continue;
        }

        // ActBullet_PolStar (0x4047B0)
        if (b.code == 4 || b.code == 5 || b.code == 6) {
            ++b.count1;
            if (b.count1 > b.life_count) {
                b.active = false;
                continue;
            }
            if (b.act_no == 0) {
                b.act_no = 1;
                switch (b.direct) {
                case 0: b.xm = -0x1000; break;
                case 1: b.ym = -0x1000; break;
                case 2: b.xm = 0x1000; break;
                case 3: b.ym = 0x1000; break;
                default: break;
                }
            } else {
                b.x += b.xm;
                b.y += b.ym;
            }

            const bool vert = (b.direct == 1 || b.direct == 3);
            if (b.code == 4) {
                b.src_x = vert ? 144 : 128;
                b.src_y = 32;
            } else if (b.code == 5) {
                b.src_x = vert ? 176 : 160;
                b.src_y = 32;
            } else {
                b.src_x = vert ? 144 : 128;
                b.src_y = 48;
            }
            b.src_w = 16;
            b.src_h = 16;

            // Block collision against solid tiles (0x4023D0)
            const int tx = b.x / kTileSubpixel;
            const int ty = b.y / kTileSubpixel;
            const std::uint8_t attr = pxa.attribute_at(map, tx, ty);
            if (attr == 0x41 || attr == 0x43 || attr == 0x44 || attr == 0x46 || attr == 0x61) {
                b.active = false;
            }
        }
    }
}

} // namespace cs::sim
