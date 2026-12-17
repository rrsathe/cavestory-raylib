#include "sim/npc.hpp"

#include "sim/map_collision.hpp"

#include <algorithm>

namespace cs::sim {

int NpcManager::next_rand(int min_v, int max_v) noexcept {
    if (min_v >= max_v) {
        return min_v;
    }
    rng_state_ = rng_state_ * 1664525u + 1013904223u;
    const std::uint32_t span = static_cast<std::uint32_t>(max_v - min_v + 1);
    return min_v + static_cast<int>((rng_state_ >> 16) % span);
}

void NpcManager::clear() {
    npcs_.fill(Npc{});
}

void NpcManager::apply_table_params(Npc& npc, const formats::NpcTable& table) {
    if (npc.code_char < 0 || static_cast<std::size_t>(npc.code_char) >= table.entries.size()) {
        return;
    }
    const auto& t = table.entries[static_cast<std::size_t>(npc.code_char)];
    npc.bits = static_cast<std::uint16_t>(npc.bits | t.bits);
    npc.exp = t.exp;
    npc.surf = t.surf;
    npc.size = t.size;
    npc.damage = t.damage;
    npc.life = t.life;
    npc.hit.front = static_cast<std::int32_t>(t.hit.front) * kSubpixel;
    npc.hit.top = static_cast<std::int32_t>(t.hit.top) * kSubpixel;
    npc.hit.back = static_cast<std::int32_t>(t.hit.back) * kSubpixel;
    npc.hit.bottom = static_cast<std::int32_t>(t.hit.bottom) * kSubpixel;
    npc.view.front = static_cast<std::int32_t>(t.view.front) * kSubpixel;
    npc.view.top = static_cast<std::int32_t>(t.view.top) * kSubpixel;
    npc.view.back = static_cast<std::int32_t>(t.view.back) * kSubpixel;
    npc.view.bottom = static_cast<std::int32_t>(t.view.bottom) * kSubpixel;
}

void NpcManager::load_from_pxe(const formats::PxeFile& pxe,
                               const formats::NpcTable& table,
                               const std::vector<bool>& flags) {
    clear();
    // LoadEvent (0x46EB50) starts placing PXE entities at slot 170 (0xAA).
    std::size_t slot = 170;
    for (const auto& e : pxe.entities) {
        if (slot >= kMaxNpcs) {
            break;
        }
        Npc& npc = npcs_[slot++];
        npc = Npc{};
        npc.direct = (e.bits & NpcBits::kDirRight) != 0 ? 2 : 0;
        npc.code_char = e.code_char;
        npc.code_event = e.event_num;
        npc.code_flag = e.flag_num;
        npc.x = static_cast<std::int32_t>(e.x) * kTileSubpixel;
        npc.y = static_cast<std::int32_t>(e.y) * kTileSubpixel;
        npc.bits = e.bits;
        apply_table_params(npc, table);

        const bool flag_set = (npc.code_flag >= 0 &&
                               static_cast<std::size_t>(npc.code_flag) < flags.size())
                                  ? flags[static_cast<std::size_t>(npc.code_flag)]
                                  : false;

        if ((npc.bits & NpcBits::kAppearFlag) != 0) {
            if (flag_set) {
                npc.cond |= NpcCond::kAlive;
            }
        } else if ((npc.bits & NpcBits::kHideFlag) != 0) {
            if (!flag_set) {
                npc.cond |= NpcCond::kAlive;
            }
        } else {
            npc.cond = NpcCond::kAlive;
        }
    }
}

bool NpcManager::spawn(std::int32_t code_char,
                       std::int32_t x,
                       std::int32_t y,
                       std::int32_t xm,
                       std::int32_t ym,
                       std::int32_t direct,
                       const formats::NpcTable& table) {
    for (auto& npc : npcs_) {
        if ((npc.cond & NpcCond::kAlive) == 0) {
            npc = Npc{};
            npc.cond = NpcCond::kAlive;
            npc.code_char = code_char;
            npc.x = x;
            npc.y = y;
            npc.xm = xm;
            npc.ym = ym;
            npc.direct = direct;
            apply_table_params(npc, table);
            return true;
        }
    }
    return false;
}

void NpcManager::change_by_event(std::int32_t event_num,
                                 std::int32_t code_char,
                                 std::int32_t direct,
                                 const formats::NpcTable& table) {
    for (auto& npc : npcs_) {
        if ((npc.cond & NpcCond::kAlive) != 0 && npc.code_event == event_num) {
            npc.bits &= static_cast<std::uint16_t>(~0x0020u);
            npc.code_char = code_char;
            npc.act_no = 0;
            npc.act_wait = 0;
            npc.ani_no = 0;
            npc.ani_wait = 0;
            npc.xm = 0;
            npc.ym = 0;
            npc.direct = direct;
            apply_table_params(npc, table);
        }
    }
}

void NpcManager::delete_by_event(std::int32_t event_num) {
    for (auto& npc : npcs_) {
        if ((npc.cond & NpcCond::kAlive) != 0 && npc.code_event == event_num) {
            npc.cond = 0;
        }
    }
}

void NpcManager::animate_by_event(std::int32_t event_num, std::int32_t act_no, std::int32_t direct) {
    for (auto& npc : npcs_) {
        if ((npc.cond & NpcCond::kAlive) != 0 && npc.code_event == event_num) {
            npc.act_no = act_no;
            npc.act_wait = 0;
            if (direct >= 0 && direct <= 4) {
                npc.direct = direct;
            }
        }
    }
}

bool NpcManager::find_position_by_event(std::int32_t event_num,
                                        std::int32_t& out_x,
                                        std::int32_t& out_y) const noexcept {
    for (const auto& npc : npcs_) {
        if ((npc.cond & NpcCond::kAlive) != 0 && npc.code_event == event_num) {
            out_x = npc.x;
            out_y = npc.y;
            return true;
        }
    }
    return false;
}

void NpcManager::act_single(Npc& npc, const Player& player) {
    switch (npc.code_char) {
    case 0: // Null trigger
        npc.src_w = 0;
        npc.src_h = 0;
        break;

    case 1: // EXP crystal (0x4265B0)
        if (npc.act_no == 0) {
            npc.act_no = 1;
            npc.ani_no = next_rand(0, 4);
            if (npc.xm == 0) npc.xm = next_rand(-0x200, 0x200);
            if (npc.ym == 0) npc.ym = next_rand(-0x400, 0);
        }
        npc.ym += 0x2A;
        if ((npc.flag & TileFlag::kHitLeft) != 0 && npc.xm < 0) npc.xm = -npc.xm;
        if ((npc.flag & TileFlag::kHitRight) != 0 && npc.xm > 0) npc.xm = -npc.xm;
        if ((npc.flag & TileFlag::kHitTop) != 0 && npc.ym < 0) npc.ym = -npc.ym;
        if ((npc.flag & TileFlag::kHitBottom) != 0) {
            npc.ym = -0x280;
            npc.xm = (npc.xm * 2) / 3;
        }
        npc.xm = std::clamp(npc.xm, -0x5FF, 0x5FF);
        npc.ym = std::clamp(npc.ym, -0x5FF, 0x5FF);
        npc.x += npc.xm;
        npc.y += npc.ym;
        ++npc.ani_wait;
        if (npc.ani_wait > 2) {
            npc.ani_wait = 0;
            if (++npc.ani_no > 5) npc.ani_no = 0;
        }
        ++npc.count1;
        if (npc.count1 > 500) {
            npc.cond = 0;
            break;
        }
        npc.src_x = npc.ani_no * 16;
        npc.src_y = 16;
        npc.src_w = 16;
        npc.src_h = 16;
        break;

    case 15: // Closed Chest (0x429BF0)
        if (npc.act_no == 0) {
            npc.act_no = 1;
            npc.bits |= NpcBits::kInteract;
        } else if (npc.act_no == 1) {
            npc.ani_no = 0;
            if (next_rand(0, 30) == 0) npc.act_no = 2;
        } else if (npc.act_no == 2) {
            if (++npc.ani_wait > 1) {
                npc.ani_wait = 0;
                ++npc.ani_no;
            }
            if (npc.ani_no > 2) {
                npc.ani_no = 0;
                npc.act_no = 1;
            }
        }
        npc.ym = std::min(npc.ym + 0x40, 0x5FF);
        npc.y += npc.ym;
        npc.src_x = 240 + npc.ani_no * 16;
        npc.src_y = 0;
        npc.src_w = 16;
        npc.src_h = 16;
        break;

    case 16: // Save Disk (0x429E00)
        if (npc.act_no == 0) {
            npc.bits |= NpcBits::kInteract;
            npc.act_no = 1;
        }
        if (++npc.ani_wait > 2) {
            npc.ani_wait = 0;
            if (++npc.ani_no > 7) npc.ani_no = 0;
        }
        npc.ym = std::min(npc.ym + 0x40, 0x5FF);
        npc.y += npc.ym;
        npc.src_x = 96 + npc.ani_no * 16;
        npc.src_y = 16;
        npc.src_w = 16;
        npc.src_h = 16;
        break;

    case 17: // Health Refill Station (0x42A0B0)
        if (npc.act_no == 0) {
            npc.act_no = 1;
            npc.act_wait = next_rand(16, 64);
        }
        if (++npc.ani_wait > 4) {
            npc.ani_wait = 0;
            npc.ani_no = (npc.ani_no == 0) ? 1 : 0;
        }
        npc.ym = std::min(npc.ym + 0x40, 0x5FF);
        npc.y += npc.ym;
        npc.src_x = (npc.ani_no == 0) ? 288 : 304;
        npc.src_y = 0;
        npc.src_w = 16;
        npc.src_h = 16;
        break;

    case 18: // Door (0x42A360)
        if (npc.act_no == 0) {
            npc.src_x = (npc.direct == 0) ? 224 : 192;
            npc.src_y = (npc.direct == 0) ? 16 : 112;
        } else {
            npc.act_no = 0;
            npc.src_x = 224;
            npc.src_y = 16;
        }
        npc.src_w = 16;
        npc.src_h = 24;
        break;

    case 21: // Open Chest (0x42A940)
        if (npc.act_no == 0) {
            npc.act_no = 1;
            if (npc.direct == 2) {
                npc.y += 0x2000;
            }
        }
        npc.src_x = 224;
        npc.src_y = 40;
        npc.src_w = 16;
        npc.src_h = 8;
        break;

    case 30: // Hermit Gunsmith (0x42C320)
        if (npc.direct == 0) {
            if (npc.act_no == 0) {
                npc.act_no = 1;
                npc.ani_no = 0;
            } else if (npc.act_no == 1) {
                if (next_rand(0, 120) == 10) {
                    npc.act_no = 2;
                    npc.act_wait = 0;
                    npc.ani_no = 1;
                }
            } else if (npc.act_no == 2 && ++npc.act_wait > 8) {
                npc.act_no = 1;
                npc.ani_no = 0;
            }
        } else {
            if (npc.act_no == 0) {
                npc.act_no = 1;
                npc.y += 0x2000;
                npc.ani_no = 2;
            }
        }
        if (npc.ani_no == 0) {
            npc.src_x = 48; npc.src_y = 0;
        } else if (npc.ani_no == 1) {
            npc.src_x = 48; npc.src_y = 16;
        } else {
            npc.src_x = 0; npc.src_y = 32;
        }
        npc.src_w = 16;
        npc.src_h = 16;
        break;

    case 32: // Life Capsule (0x42CA10)
        if (++npc.ani_wait > 2) {
            npc.ani_wait = 0;
            npc.ani_no = (npc.ani_no == 0) ? 1 : 0;
        }
        npc.src_x = 32 + npc.ani_no * 16;
        npc.src_y = 96;
        npc.src_w = 16;
        npc.src_h = 16;
        break;

    case 37: // Signpost (0x42D760)
        if (++npc.ani_wait > 1) {
            npc.ani_wait = 0;
            npc.ani_no = (npc.ani_no == 0) ? 1 : 0;
        }
        npc.src_x = 192 + npc.ani_no * 16;
        npc.src_y = 64;
        npc.src_w = 16;
        npc.src_h = 16;
        break;

    case 39: // Save Sign (0x42D960)
        npc.src_x = (npc.direct == 0) ? 224 : 240;
        npc.src_y = 64;
        npc.src_w = 16;
        npc.src_h = 16;
        break;

    case 64: // First Cave Critter (0x433C00)
        switch (npc.act_no) {
        case 0:
            npc.y += 0x600;
            npc.act_no = 1;
            [[fallthrough]];
        case 1:
            npc.direct = (player.x < npc.x) ? 0 : 2;
            if (npc.tgt_x < 100) ++npc.tgt_x;
            if (npc.act_wait >= 8 &&
                npc.x - 0xE000 < player.x && player.x < npc.x + 0xE000 &&
                npc.y - 0xA000 < player.y && player.y < npc.y + 0xA000) {
                npc.ani_no = 1;
            } else {
                if (npc.act_wait < 8) ++npc.act_wait;
                npc.ani_no = 0;
            }
            if (npc.shock != 0 ||
                (npc.act_wait > 7 && npc.tgt_x > 99 &&
                 npc.x - 0x8000 < player.x && player.x < npc.x + 0x8000 &&
                 npc.y - 0xA000 < player.y && player.y < npc.y + 0x6000)) {
                npc.act_no = 2;
                npc.ani_no = 0;
                npc.act_wait = 0;
            }
            break;
        case 2:
            if (++npc.act_wait > 8) {
                npc.act_no = 3;
                npc.ani_no = 2;
                npc.ym = -0x5FF;
                npc.xm = (npc.direct == 0) ? -0x100 : 0x100;
            }
            break;
        case 3:
            if ((npc.flag & TileFlag::kHitBottom) != 0) {
                npc.xm = 0;
                npc.act_wait = 0;
                npc.ani_no = 0;
                npc.act_no = 1;
            }
            break;
        }
        npc.ym = std::min(npc.ym + 0x40, 0x5FF);
        npc.x += npc.xm;
        npc.y += npc.ym;
        npc.src_x = npc.ani_no * 16;
        npc.src_y = (npc.direct == 0) ? 0 : 16;
        npc.src_w = 16;
        npc.src_h = 16;
        break;

    case 65: // First Cave Bat (0x433FC0)
        if (npc.act_no == 0) {
            npc.tgt_x = npc.x;
            npc.tgt_y = npc.y;
            npc.count2 = 120;
            npc.act_no = 1;
            npc.act_wait = next_rand(0, 50);
        } else if (npc.act_no == 1) {
            if (++npc.act_wait > 49) {
                npc.act_wait = 0;
                npc.act_no = 2;
                npc.ym = 0x300;
            }
        } else if (npc.act_no == 2) {
            npc.direct = (player.x < npc.x) ? 0 : 2;
            if (npc.tgt_y < npc.y) npc.ym -= 0x10;
            if (npc.tgt_y > npc.y) npc.ym += 0x10;
            npc.ym = std::clamp(npc.ym, -0x300, 0x300);
        }
        npc.x += npc.xm;
        npc.y += npc.ym;
        if (++npc.ani_wait > 1) {
            npc.ani_wait = 0;
            if (++npc.ani_no > 2) npc.ani_no = 0;
        }
        npc.src_x = 32 + npc.ani_no * 16;
        npc.src_y = (npc.direct == 0) ? 32 : 48;
        npc.src_w = 16;
        npc.src_h = 16;
        break;

    default:
        // Fallback rect so unimplemented NPCs remain visible via view dimensions.
        npc.src_x = 0;
        npc.src_y = 0;
        npc.src_w = std::max(8, static_cast<int>((npc.view.front + npc.view.back) / kSubpixel));
        npc.src_h = std::max(8, static_cast<int>((npc.view.top + npc.view.bottom) / kSubpixel));
        break;
    }
}

void NpcManager::act_all(const Player& player,
                         const formats::PxmMap& map,
                         const formats::PxaAttributes& pxa,
                         const formats::NpcTable& /*table*/) {
    for (auto& npc : npcs_) {
        if ((npc.cond & NpcCond::kAlive) == 0) {
            continue;
        }
        act_single(npc, player);
        hit_box_map(npc.x, npc.y, npc.xm, npc.ym, npc.hit, npc.flag,
                    map, pxa, (npc.bits & NpcBits::kIgnoreSolid) != 0);
        if (npc.shock != 0) {
            --npc.shock;
        }
    }
}

void NpcManager::hit_player(Player& player,
                            WeaponSystem& weapons,
                            std::optional<int>& out_trigger_event,
                            bool& out_died) {
    out_trigger_event.reset();
    out_died = false;
    if ((player.cond & PlayerCond::kAlive) == 0 || (player.cond & PlayerCond::kHidden) != 0) {
        return;
    }

    for (auto& npc : npcs_) {
        if ((npc.cond & NpcCond::kAlive) == 0) {
            continue;
        }

        const bool overlap =
            player.x - player.hit.back < npc.x + npc.hit.back &&
            player.x + player.hit.back > npc.x - npc.hit.front &&
            player.y - player.hit.top < npc.y + npc.hit.bottom &&
            player.y + player.hit.bottom > npc.y - npc.hit.top;

        if (!overlap) {
            continue;
        }

        if (npc.code_char == 1) { // EXP crystal (0x419030)
            weapons.add_exp(npc.exp);
            npc.cond = 0;
            continue;
        }
        if (npc.code_char == 87) { // Heart
            player.add_life(npc.exp);
            npc.cond = 0;
            continue;
        }
        if ((npc.bits & NpcBits::kEventTouch) != 0 && !out_trigger_event) {
            out_trigger_event = npc.code_event;
        }
        if ((npc.bits & NpcBits::kInteract) != 0 && player.ques && !out_trigger_event) {
            out_trigger_event = npc.code_event;
            player.xm = 0;
            player.ques = false;
        }
        if (npc.damage != 0 && player.shock == 0) {
            if (player.damage(npc.damage, out_died)) {
                weapons.lose_exp(npc.damage * 2);
            }
        }
    }
}

void NpcManager::hit_bullets(WeaponSystem& weapons,
                             const formats::NpcTable& table,
                             std::optional<int>& out_trigger_event) {
    out_trigger_event.reset();
    auto& bullets = weapons.bullets();

    for (auto& npc : npcs_) {
        if ((npc.cond & NpcCond::kAlive) == 0) {
            continue;
        }
        if ((npc.bits & NpcBits::kShootable) != 0 && (npc.bits & NpcBits::kInteract) != 0) {
            continue;
        }

        for (auto& b : bullets) {
            if (!b.active || b.damage == -1) {
                continue;
            }
            const bool overlap =
                npc.x - npc.hit.back < b.x + b.enemy_xl &&
                npc.x + npc.hit.back > b.x - b.enemy_xl &&
                npc.y - npc.hit.top < b.y + b.enemy_yl &&
                npc.y + npc.hit.bottom > b.y - b.enemy_yl;

            if (!overlap) {
                continue;
            }

            if ((npc.bits & NpcBits::kShootable) != 0) {
                npc.life -= b.damage;
                npc.shock = 16;
                --b.life;
                if (b.life <= 0) {
                    b.active = false;
                }
                if (npc.life <= 0) {
                    npc.life = 0;
                    if ((npc.bits & NpcBits::kEventBreak) != 0 && !out_trigger_event) {
                        out_trigger_event = npc.code_event;
                    }
                    // Spawn EXP crystals (code_char = 1) on enemy defeat.
                    int rem_exp = npc.exp;
                    while (rem_exp > 0) {
                        const int drop = (rem_exp >= 20) ? 20 : (rem_exp >= 5 ? 5 : 1);
                        rem_exp -= drop;
                        spawn(1, npc.x, npc.y, next_rand(-0x200, 0x200), next_rand(-0x400, 0), 0, table);
                    }
                    npc.cond = 0;
                    break;
                }
            }
        }
    }
}

} // namespace cs::sim
