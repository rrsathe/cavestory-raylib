#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cs::formats {

struct PeSection {
    std::string name;
    std::uint32_t virtual_address = 0;
    std::uint32_t virtual_size = 0;
    std::uint32_t raw_offset = 0;
    std::uint32_t raw_size = 0;
};

struct PeResourceEntry {
    std::string type_name;
    std::uint16_t type_id = 0;
    std::string name;
    std::uint16_t name_id = 0;
    std::uint16_t language_id = 0;
    std::uint32_t rva = 0;
    std::uint32_t file_offset = 0;
    std::uint32_t size = 0;
};

class PeResourceArchive {
public:
    bool load(const std::filesystem::path& exe_path);

    [[nodiscard]] std::uint32_t image_base() const noexcept { return image_base_; }
    [[nodiscard]] const std::vector<PeResourceEntry>& entries() const noexcept { return entries_; }

    [[nodiscard]] std::vector<PeResourceEntry> list_by_type(std::string_view type_name) const;
    [[nodiscard]] std::optional<PeResourceEntry> find(std::string_view type_name,
                                                      std::string_view res_name) const;

    [[nodiscard]] std::vector<std::uint8_t> read_payload(const PeResourceEntry& entry) const;
    [[nodiscard]] std::vector<std::uint8_t> read_virtual_range(std::uint32_t va,
                                                                 std::uint32_t size) const;

private:
    std::optional<std::uint32_t> rva_to_file_offset(std::uint32_t rva) const noexcept;
    std::string read_resource_name(std::uint32_t rsrc_base_off, std::uint32_t name_offset) const;

    std::uint32_t image_base_ = 0;
    std::vector<std::uint8_t> image_;
    std::vector<PeSection> sections_;
    std::vector<PeResourceEntry> entries_;
};

} // namespace cs::formats
