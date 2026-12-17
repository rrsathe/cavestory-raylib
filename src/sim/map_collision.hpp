#pragma once

#include "formats/stage_data.hpp"
#include "sim/player.hpp"

#include <cstdint>

namespace cs::sim {

/// Resolves player collision against the tilemap (HitMyCharMap 0x417E40 + helpers 0x416E30..0x417DB0).
void hit_my_char_map(Player& player,
                     const formats::PxmMap& map,
                     const formats::PxaAttributes& pxa,
                     std::uint32_t held_keys,
                     const core::ActionBindings& bindings);

/// Resolves generic entity/bullet AABB collision against the tilemap (HitNpCharMap 0x471160).
void hit_box_map(std::int32_t& x,
                 std::int32_t& y,
                 std::int32_t& xm,
                 std::int32_t& ym,
                 const PlayerRect& hit,
                 std::uint32_t& flag,
                 const formats::PxmMap& map,
                 const formats::PxaAttributes& pxa,
                 bool ignore_solid);

} // namespace cs::sim
