#pragma once

#include <cstddef>
#include <filesystem>

namespace cs::formats {

struct DataRootReport {
    bool valid = false;
    std::filesystem::path data_dir;
    std::size_t file_count = 0;
    bool has_npc_tbl = false;
    bool has_head_tsc = false;
    bool has_mychar_pbm = false;
};

/// Read-only probe of the Cave Story data directory.
DataRootReport probe_data_root(const std::filesystem::path& data_dir);

} // namespace cs::formats
