#pragma once

#include "formats/stage_data.hpp"
#include "sim/player.hpp"

#include <array>
#include <cstdint>

namespace cs::sim {

struct WeaponSlot {
    std::int32_t code = 0;
    std::int32_t level = 1;
    std::int32_t exp = 0;
    std::int32_t max_ammo = 0;
    std::int32_t ammo = 0;
};

struct Bullet {
    bool active = false;
    std::int32_t code = 0;
    std::uint32_t bbits = 0;
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t xm = 0;
    std::int32_t ym = 0;
    std::int32_t tgt_x = 0;
    std::int32_t tgt_y = 0;
    std::int32_t act_no = 0;
    std::int32_t act_wait = 0;
    std::int32_t direct = 0; // 0=L, 1=U, 2=R, 3=D
    std::int32_t count1 = 0;
    std::int32_t life_count = 0;
    std::int32_t damage = 0;
    std::int32_t life = 0;
    std::int32_t enemy_xl = 0;
    std::int32_t enemy_yl = 0;
    std::int32_t block_xl = 0;
    std::int32_t block_yl = 0;
    int src_x = 0;
    int src_y = 0;
    int src_w = 16;
    int src_h = 16;
};

class WeaponSystem {
public:
    static constexpr std::size_t kMaxWeapons = 8;
    static constexpr std::size_t kMaxBullets = 64;

    void clear();
    bool add_weapon(std::int32_t code, std::int32_t max_ammo);
    bool remove_weapon(std::int32_t code);
    bool has_weapon(std::int32_t code) const noexcept;
    void refill_all_ammo();
    void rotate_next();
    void rotate_prev();
    void select_slot(std::size_t slot) noexcept;
    void set_slots_and_selected(const std::array<WeaponSlot, kMaxWeapons>& slots,
                                std::size_t selected) noexcept;

    void add_exp(std::int32_t amount);
    void lose_exp(std::int32_t amount);

    /// Fires current weapon if shoot triggered (0x41FE70 / 0x41DE60).
    bool try_shoot(const Player& player,
                   std::uint32_t triggered_keys,
                   const core::ActionBindings& bindings);

    /// Steps active bullets and resolves tile collisions.
    void update_bullets(const formats::PxmMap& map,
                        const formats::PxaAttributes& pxa);

    [[nodiscard]] const WeaponSlot* current_weapon() const noexcept;
    [[nodiscard]] const std::array<WeaponSlot, kMaxWeapons>& slots() const noexcept { return slots_; }
    [[nodiscard]] std::size_t selected_slot() const noexcept { return selected_; }
    [[nodiscard]] std::array<Bullet, kMaxBullets>& bullets() noexcept { return bullets_; }
    [[nodiscard]] const std::array<Bullet, kMaxBullets>& bullets() const noexcept { return bullets_; }
    [[nodiscard]] int exp_for_next_level(std::int32_t code, std::int32_t level) const noexcept;

private:
    std::array<WeaponSlot, kMaxWeapons> slots_{};
    std::size_t selected_ = 0;
    std::array<Bullet, kMaxBullets> bullets_{};
    std::int32_t empty_cooldown_ = 0;
};

} // namespace cs::sim
