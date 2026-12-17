#include "sim/tsc_vm.hpp"

#include "formats/tsc.hpp"
#include "sim/world.hpp"

#include <algorithm>
#include <cstdio>

namespace cs::sim {

void TscVm::reset() {
    mode_ = TscMode::Idle;
    textbox_ = TscTextboxState{};
    current_event_id_ = 0;
    ip_ = 0;
    wait_text_ = 0;
    wait_ticks_ = 0;
    newline_wait_ = 0;
}

bool TscVm::jump_to_event(const formats::TscScript& script, int event_id) {
    const auto* ev = script.find_event(event_id);
    if (!ev) {
        return false;
    }
    current_event_id_ = event_id;
    // Offset right after "#XXXX\r\n"
    ip_ = ev->offset + 5u;
    while (ip_ < script.text.size() && (script.text[ip_] == '\r' || script.text[ip_] == '\n')) {
        ++ip_;
    }
    return true;
}

bool TscVm::start_event(const formats::TscScript& script, int event_id, World& world) {
    if (!jump_to_event(script, event_id)) {
        return false;
    }
    mode_ = TscMode::Parse;
    wait_text_ = 0;
    wait_ticks_ = 0;
    textbox_.fast_text = false;
    textbox_.yes_no_active = false;
    world.set_game_flags(world.game_flags() | 4u);
    return true;
}

void TscVm::newline() {
    if (textbox_.line_cursor < 2) {
        ++textbox_.line_cursor;
    } else {
        textbox_.lines[0] = std::move(textbox_.lines[1]);
        textbox_.lines[1] = std::move(textbox_.lines[2]);
        textbox_.lines[2].clear();
    }
}

void TscVm::append_char(char ch) {
    if (textbox_.line_cursor >= 0 && textbox_.line_cursor < 3) {
        textbox_.lines[static_cast<std::size_t>(textbox_.line_cursor)].push_back(ch);
    }
}

std::optional<TscTransferRequest> TscVm::step(const formats::TscScript& script,
                                            World& world,
                                            std::uint32_t held_keys,
                                            std::uint32_t triggered_keys,
                                            const core::ActionBindings& bindings) {
    if (mode_ == TscMode::Idle) {
        return std::nullopt;
    }

    ++textbox_.blink_timer;
    if (textbox_.face_x < 0x6800 && textbox_.face_id != 0) {
        textbox_.face_x += 0x1000;
    }

    switch (mode_) {
    case TscMode::WaitNod:
        if ((triggered_keys & (bindings.ok | bindings.cancel)) != 0) {
            mode_ = TscMode::Parse;
        }
        return std::nullopt;

    case TscMode::NewlineWait:
        if (++newline_wait_ >= 4) {
            newline_wait_ = 0;
            mode_ = TscMode::Parse;
        }
        return std::nullopt;

    case TscMode::WaitTicks:
        if (--wait_ticks_ <= 0) {
            mode_ = TscMode::Parse;
        }
        return std::nullopt;

    case TscMode::WaitFade:
        if (!world.is_fade_active()) {
            mode_ = TscMode::Parse;
        }
        return std::nullopt;

    case TscMode::YesNo:
        if (textbox_.yes_no_wait < 16) {
            ++textbox_.yes_no_wait;
            return std::nullopt;
        }
        if ((triggered_keys & bindings.left) != 0) {
            textbox_.yes_no_cursor = 0;
        }
        if ((triggered_keys & bindings.right) != 0) {
            textbox_.yes_no_cursor = 1;
        }
        if ((triggered_keys & bindings.ok) != 0) {
            textbox_.yes_no_active = false;
            if (textbox_.yes_no_cursor == 1) {
                jump_to_event(script, textbox_.yes_no_jump_event);
            }
            mode_ = TscMode::Parse;
        }
        return std::nullopt;

    case TscMode::WaitStanding:
        if ((world.player().flag & TileFlag::kHitBottom) != 0) {
            mode_ = TscMode::Parse;
        }
        return std::nullopt;

    case TscMode::Parse:
        break;

    case TscMode::Idle:
        return std::nullopt;
    }

    wait_text_ += ((world.game_flags() & 2u) == 0 &&
                   (held_keys & (bindings.ok | bindings.cancel)) != 0)
                      ? 5
                      : 1;
    if (!textbox_.fast_text && wait_text_ <= 3) {
        return std::nullopt;
    }
    wait_text_ = 0;

    const std::string& text = script.text;
    while (ip_ < text.size()) {
        if (text[ip_] == '<' && ip_ + 4 <= text.size()) {
            const std::string_view op = std::string_view(text).substr(ip_ + 1, 3);
            const auto info = formats::find_tsc_opcode(op);
            std::array<int, 4> args{};
            std::size_t next_ip = ip_ + 4;
            if (info) {
                for (std::uint8_t a = 0; a < info->arg_count; ++a) {
                    if (next_ip + 4 <= text.size()) {
                        args[a] = formats::parse_tsc_number(std::string_view(text).substr(next_ip, 4));
                        next_ip += 4;
                    }
                    if (a + 1 < info->arg_count && next_ip < text.size() && text[next_ip] == ':') {
                        ++next_ip;
                    }
                }
            }
            ip_ = next_ip;

            if (op == "END") {
                mode_ = TscMode::Idle;
                world.set_game_flags((world.game_flags() & ~4u) | 3u);
                textbox_ = TscTextboxState{};
                return std::nullopt;
            }
            if (op == "MSG") {
                textbox_.visible = true;
                textbox_.top_box = false;
                textbox_.frame_visible = true;
                textbox_.lines = {};
                textbox_.line_cursor = 0;
            } else if (op == "MS2") {
                textbox_.visible = true;
                textbox_.top_box = true;
                textbox_.frame_visible = false;
                textbox_.face_id = 0;
                textbox_.lines = {};
                textbox_.line_cursor = 0;
            } else if (op == "MS3") {
                textbox_.visible = true;
                textbox_.top_box = true;
                textbox_.frame_visible = true;
                textbox_.face_id = 0;
                textbox_.lines = {};
                textbox_.line_cursor = 0;
            } else if (op == "NOD") {
                mode_ = TscMode::WaitNod;
                return std::nullopt;
            } else if (op == "CLR") {
                textbox_.lines = {};
                textbox_.line_cursor = 0;
            } else if (op == "CLO") {
                textbox_.visible = false;
                textbox_.face_id = 0;
            } else if (op == "KEY") {
                world.set_game_flags((world.game_flags() & ~2u) | 1u);
            } else if (op == "PRI") {
                world.set_game_flags(world.game_flags() & ~3u);
            } else if (op == "FRE") {
                world.set_game_flags(world.game_flags() | 3u);
            } else if (op == "WAI") {
                wait_ticks_ = args[0];
                mode_ = TscMode::WaitTicks;
                return std::nullopt;
            } else if (op == "WAS") {
                mode_ = TscMode::WaitStanding;
                return std::nullopt;
            } else if (op == "TRA") {
                return TscTransferRequest{args[0], args[1], args[2], args[3]};
            } else if (op == "MOV") {
                world.player().set_position(args[0] * kTileSubpixel, args[1] * kTileSubpixel);
                world.player().xm = 0;
                world.player().ym = 0;
            } else if (op == "FAC") {
                if (textbox_.face_id != args[0]) {
                    textbox_.face_x = 0;
                }
                textbox_.face_id = args[0];
            } else if (op == "FL+") {
                world.set_flag(args[0], true);
            } else if (op == "FL-") {
                world.set_flag(args[0], false);
            } else if (op == "FLJ") {
                if (world.get_flag(args[0])) {
                    jump_to_event(script, args[1]);
                }
            } else if (op == "SK+") {
                world.set_skip_flag(args[0], true);
            } else if (op == "SK-") {
                world.set_skip_flag(args[0], false);
            } else if (op == "SKJ") {
                if (world.get_skip_flag(args[0])) {
                    jump_to_event(script, args[1]);
                }
            } else if (op == "EVE") {
                jump_to_event(script, args[0]);
            } else if (op == "YNJ") {
                textbox_.yes_no_active = true;
                textbox_.yes_no_cursor = 0;
                textbox_.yes_no_wait = 0;
                textbox_.yes_no_jump_event = args[0];
                mode_ = TscMode::YesNo;
                return std::nullopt;
            } else if (op == "IT+") {
                world.add_item(args[0]);
            } else if (op == "IT-") {
                world.remove_item(args[0]);
            } else if (op == "ITJ") {
                if (world.has_item(args[0])) {
                    jump_to_event(script, args[1]);
                }
            } else if (op == "AM+") {
                world.weapons().add_weapon(args[0], args[1]);
            } else if (op == "AM-") {
                world.weapons().remove_weapon(args[0]);
            } else if (op == "AMJ") {
                if (world.weapons().has_weapon(args[0])) {
                    jump_to_event(script, args[1]);
                }
            } else if (op == "AE+") {
                world.weapons().refill_all_ammo();
            } else if (op == "LI+") {
                world.player().add_life(args[0]);
            } else if (op == "ML+") {
                world.player().add_max_life(args[0]);
            } else if (op == "CMU") {
                world.set_bgm(args[0]);
            } else if (op == "FMU") {
                world.fade_bgm();
            } else if (op == "RMU") {
                world.restore_bgm();
            } else if (op == "SOU") {
                world.set_last_sfx(args[0]);
            } else if (op == "SVP") {
                world.save_profile_default();
            } else if (op == "PS+") {
                world.add_permit_stage(args[0], args[1]);
            } else if (op == "SLP") {
                world.open_stage_select();
                mode_ = TscMode::Idle;
                world.set_game_flags((world.game_flags() & ~4u) | 3u);
                return std::nullopt;
            } else if (op == "EQ+") {
                world.player().equip |= static_cast<std::uint32_t>(args[0]);
            } else if (op == "EQ-") {
                world.player().equip &= ~static_cast<std::uint32_t>(args[0]);
            } else if (op == "FAO") {
                world.start_fade_out(args[0]);
                mode_ = TscMode::WaitFade;
                return std::nullopt;
            } else if (op == "FAI") {
                world.start_fade_in(args[0]);
                mode_ = TscMode::WaitFade;
                return std::nullopt;
            } else if (op == "FOM") {
                world.set_camera_focus_player(args[0]);
            } else if (op == "FON") {
                world.set_camera_focus_npc(args[0], args[1]);
            } else if (op == "FOB") {
                world.set_camera_focus_player(args[1]);
            } else if (op == "CNP") {
                world.npcs().change_by_event(args[0], args[1], args[2], world.npc_table());
            } else if (op == "DNP") {
                world.npcs().delete_by_event(args[0]);
            } else if (op == "ANP") {
                world.npcs().animate_by_event(args[0], args[1], args[2]);
            } else if (op == "MYD") {
                if (args[0] == 0) {
                    world.player().direct = 0;
                } else if (args[0] == 2) {
                    world.player().direct = 2;
                } else if (args[0] == 4) {
                    world.player().direct = 0;
                }
            } else if (op == "MYB") {
                world.player().ym = -0x200;
                world.player().xm = (args[0] == 0) ? 0x200 : ((args[0] == 2) ? -0x200 : 0);
            } else if (op == "HMC") {
                world.player().cond |= PlayerCond::kHidden;
            } else if (op == "SMC") {
                world.player().cond &= static_cast<std::uint8_t>(~PlayerCond::kHidden);
            } else if (op == "TUR") {
                textbox_.fast_text = true;
            } else if (op == "SAT" || op == "CAT") {
                textbox_.fast_text = true;
            } else if (op == "NUM") {
                char buf[16];
                std::snprintf(buf, sizeof(buf), "%d", args[0]);
                for (const char* p = buf; *p != '\0'; ++p) {
                    append_char(*p);
                }
            } else if (op == "GIT") {
                textbox_.item_graphic = args[0];
            } else if (op == "MNA") {
                world.trigger_stage_name_banner();
            } else if (op == "QUA") {
                world.set_quake(args[0]);
            } else if (op == "INI") {
                world.reset_new_game();
                return std::nullopt;
            }
            continue;
        }

        const char ch = text[ip_++];
        if (ch == '\r') {
            continue;
        }
        if (ch == '\n') {
            newline();
            if (!textbox_.fast_text) {
                newline_wait_ = 0;
                mode_ = TscMode::NewlineWait;
                return std::nullopt;
            }
            continue;
        }
        if (ch == '#') {
            mode_ = TscMode::Idle;
            world.set_game_flags((world.game_flags() & ~4u) | 3u);
            return std::nullopt;
        }
        append_char(ch);
        if (!textbox_.fast_text) {
            return std::nullopt;
        }
    }

    mode_ = TscMode::Idle;
    world.set_game_flags((world.game_flags() & ~4u) | 3u);
    return std::nullopt;
}

} // namespace cs::sim
