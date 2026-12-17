#pragma once

#include "core/input.hpp"
#include "formats/tsc.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace cs::sim {

class World;

// Verified TextScriptProc (0x422510) VM modes.
enum class TscMode : std::int32_t {
    Idle = 0,
    Parse = 1,
    WaitNod = 2,
    NewlineWait = 3,
    WaitTicks = 4,
    WaitFade = 5,
    YesNo = 6,
    WaitStanding = 7,
};

struct TscTransferRequest {
    int stage_id = 0;
    int event_id = 0;
    int tile_x = 0;
    int tile_y = 0;
};

struct TscTextboxState {
    bool visible = false;
    bool top_box = false;
    bool frame_visible = true;
    int face_id = 0;
    int face_x = 0;
    std::array<std::string, 3> lines{};
    int line_cursor = 0;
    bool yes_no_active = false;
    int yes_no_cursor = 0; // 0 = Yes, 1 = No
    int yes_no_jump_event = 0;
    int yes_no_wait = 0;
    int item_graphic = 0;
    int blink_timer = 0;
    bool fast_text = false;
};

class TscVm {
public:
    void reset();
    bool start_event(const formats::TscScript& script, int event_id, World& world);

    /// Steps the TSC VM for one 50 Hz tick. Returns a <TRA request if triggered.
    std::optional<TscTransferRequest> step(const formats::TscScript& script,
                                           World& world,
                                           std::uint32_t held_keys,
                                           std::uint32_t triggered_keys,
                                           const core::ActionBindings& bindings);

    [[nodiscard]] TscMode mode() const noexcept { return mode_; }
    [[nodiscard]] const TscTextboxState& textbox() const noexcept { return textbox_; }
    [[nodiscard]] int current_event_id() const noexcept { return current_event_id_; }

private:
    bool jump_to_event(const formats::TscScript& script, int event_id);
    void append_char(char ch);
    void newline();

    TscMode mode_ = TscMode::Idle;
    TscTextboxState textbox_{};
    int current_event_id_ = 0;
    std::size_t ip_ = 0;
    int wait_text_ = 0;
    int wait_ticks_ = 0;
    int newline_wait_ = 0;
};

} // namespace cs::sim
