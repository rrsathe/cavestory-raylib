#pragma once

#include <cstdint>

namespace cs::sim {

struct World {
    std::uint64_t tick_count = 0;

    /// Placeholder fixed-timestep simulation tick for Phase 0 bootstrap.
    void step_placeholder();
};

} // namespace cs::sim
