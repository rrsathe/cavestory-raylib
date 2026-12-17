#include "formats/assets.hpp"

#include <system_error>

namespace cs::formats {

DataRootReport probe_data_root(const std::filesystem::path& data_dir) {
    DataRootReport report;
    report.data_dir = data_dir;

    std::error_code ec;
    if (!std::filesystem::is_directory(data_dir, ec)) {
        return report;
    }

    report.has_npc_tbl = std::filesystem::is_regular_file(data_dir / "npc.tbl", ec);
    report.has_head_tsc = std::filesystem::is_regular_file(data_dir / "Head.tsc", ec);
    report.has_mychar_pbm = std::filesystem::is_regular_file(data_dir / "MyChar.pbm", ec);

    for (const auto& entry : std::filesystem::directory_iterator(data_dir, ec)) {
        if (ec) {
            break;
        }
        if (entry.is_regular_file(ec)) {
            ++report.file_count;
        }
    }

    report.valid = report.has_npc_tbl && report.has_head_tsc && report.has_mychar_pbm;
    return report;
}

} // namespace cs::formats
