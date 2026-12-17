#include "formats/pe_resources.hpp"

#include <algorithm>
#include <cstring>
#include <fstream>

namespace cs::formats {
namespace {

std::uint16_t read_u16(const std::uint8_t* p) noexcept {
    return static_cast<std::uint16_t>(p[0]) |
           (static_cast<std::uint16_t>(p[1]) << 8);
}

std::uint32_t read_u32(const std::uint8_t* p) noexcept {
    return static_cast<std::uint32_t>(p[0]) |
           (static_cast<std::uint32_t>(p[1]) << 8) |
           (static_cast<std::uint32_t>(p[2]) << 16) |
           (static_cast<std::uint32_t>(p[3]) << 24);
}

} // namespace

std::optional<std::uint32_t> PeResourceArchive::rva_to_file_offset(std::uint32_t rva) const noexcept {
    for (const auto& s : sections_) {
        const std::uint32_t span = std::max(s.virtual_size, s.raw_size);
        if (rva >= s.virtual_address && rva < s.virtual_address + span) {
            const std::uint32_t delta = rva - s.virtual_address;
            if (delta < s.raw_size && s.raw_offset + delta < image_.size()) {
                return s.raw_offset + delta;
            }
            return std::nullopt;
        }
    }
    return std::nullopt;
}

std::string PeResourceArchive::read_resource_name(std::uint32_t rsrc_base_off,
                                                  std::uint32_t name_offset) const {
    const std::uint32_t off = rsrc_base_off + (name_offset & 0x7FFFFFFFu);
    if (off + 2u > image_.size()) {
        return {};
    }
    const std::uint16_t len = read_u16(image_.data() + off);
    if (off + 2u + static_cast<std::uint32_t>(len) * 2u > image_.size()) {
        return {};
    }
    std::string result;
    result.reserve(len);
    for (std::uint16_t i = 0; i < len; ++i) {
        const std::uint16_t ch = read_u16(image_.data() + off + 2u + i * 2u);
        result.push_back(ch < 128u ? static_cast<char>(ch) : '?');
    }
    return result;
}

bool PeResourceArchive::load(const std::filesystem::path& exe_path) {
    image_.clear();
    sections_.clear();
    entries_.clear();
    image_base_ = 0;

    std::ifstream file(exe_path, std::ios::binary | std::ios::ate);
    if (!file) {
        return false;
    }
    const std::streamsize size_s = file.tellg();
    if (size_s < 0x100) {
        return false;
    }
    image_.resize(static_cast<std::size_t>(size_s));
    file.seekg(0, std::ios::beg);
    if (!file.read(reinterpret_cast<char*>(image_.data()), size_s)) {
        return false;
    }

    if (image_[0] != 'M' || image_[1] != 'Z') {
        return false;
    }
    const std::uint32_t pe_off = read_u32(image_.data() + 0x3C);
    if (pe_off + 24u > image_.size()) {
        return false;
    }
    if (std::memcmp(image_.data() + pe_off, "PE\0\0", 4) != 0) {
        return false;
    }

    const std::uint16_t num_sections = read_u16(image_.data() + pe_off + 6);
    const std::uint16_t opt_size = read_u16(image_.data() + pe_off + 20);
    const std::uint32_t opt_off = pe_off + 24u;
    if (opt_off + opt_size + static_cast<std::uint32_t>(num_sections) * 40u > image_.size()) {
        return false;
    }

    // PE32 (0x010B)
    if (read_u16(image_.data() + opt_off) != 0x010Bu || opt_size < 120u) {
        return false;
    }
    image_base_ = read_u32(image_.data() + opt_off + 28);

    // DataDirectory[2] = Resource Table at OptionalHeader + 96 + 2*8 = +112
    const std::uint32_t rsrc_rva = read_u32(image_.data() + opt_off + 112);
    const std::uint32_t rsrc_size = read_u32(image_.data() + opt_off + 116);

    const std::uint32_t sec_off = opt_off + opt_size;
    sections_.reserve(num_sections);
    for (std::uint16_t i = 0; i < num_sections; ++i) {
        const std::uint8_t* s = image_.data() + sec_off + static_cast<std::uint32_t>(i) * 40u;
        PeSection sec;
        const char* raw_name = reinterpret_cast<const char*>(s);
        const void* nul = std::memchr(raw_name, '\0', 8);
        sec.name = std::string(raw_name, nul ? static_cast<std::size_t>(static_cast<const char*>(nul) - raw_name) : 8u);
        sec.virtual_size = read_u32(s + 8);
        sec.virtual_address = read_u32(s + 12);
        sec.raw_size = read_u32(s + 16);
        sec.raw_offset = read_u32(s + 20);
        sections_.push_back(std::move(sec));
    }

    if (rsrc_rva == 0 || rsrc_size == 0) {
        return true;
    }
    const auto rsrc_base_opt = rva_to_file_offset(rsrc_rva);
    if (!rsrc_base_opt) {
        return false;
    }
    const std::uint32_t rsrc_base = *rsrc_base_opt;

    auto read_dir_counts = [&](std::uint32_t dir_off, std::uint16_t& named, std::uint16_t& id_count) -> bool {
        if (dir_off + 16u > image_.size()) {
            return false;
        }
        named = read_u16(image_.data() + dir_off + 12);
        id_count = read_u16(image_.data() + dir_off + 14);
        return dir_off + 16u + static_cast<std::uint32_t>(named + id_count) * 8u <= image_.size();
    };

    std::uint16_t type_named = 0, type_ids = 0;
    if (!read_dir_counts(rsrc_base, type_named, type_ids)) {
        return false;
    }
    const std::uint32_t type_total = static_cast<std::uint32_t>(type_named) + type_ids;

    for (std::uint32_t ti = 0; ti < type_total; ++ti) {
        const std::uint8_t* te = image_.data() + rsrc_base + 16u + ti * 8u;
        const std::uint32_t t_name_or_id = read_u32(te);
        const std::uint32_t t_sub = read_u32(te + 4);
        if ((t_sub & 0x80000000u) == 0) {
            continue;
        }

        std::string type_name;
        std::uint16_t type_id = 0;
        if ((t_name_or_id & 0x80000000u) != 0) {
            type_name = read_resource_name(rsrc_base, t_name_or_id);
        } else {
            type_id = static_cast<std::uint16_t>(t_name_or_id & 0xFFFFu);
        }

        const std::uint32_t name_dir = rsrc_base + (t_sub & 0x7FFFFFFFu);
        std::uint16_t name_named = 0, name_ids = 0;
        if (!read_dir_counts(name_dir, name_named, name_ids)) {
            continue;
        }
        const std::uint32_t name_total = static_cast<std::uint32_t>(name_named) + name_ids;

        for (std::uint32_t ni = 0; ni < name_total; ++ni) {
            const std::uint8_t* ne = image_.data() + name_dir + 16u + ni * 8u;
            const std::uint32_t n_name_or_id = read_u32(ne);
            const std::uint32_t n_sub = read_u32(ne + 4);
            if ((n_sub & 0x80000000u) == 0) {
                continue;
            }

            std::string res_name;
            std::uint16_t res_id = 0;
            if ((n_name_or_id & 0x80000000u) != 0) {
                res_name = read_resource_name(rsrc_base, n_name_or_id);
            } else {
                res_id = static_cast<std::uint16_t>(n_name_or_id & 0xFFFFu);
            }

            const std::uint32_t lang_dir = rsrc_base + (n_sub & 0x7FFFFFFFu);
            std::uint16_t lang_named = 0, lang_ids = 0;
            if (!read_dir_counts(lang_dir, lang_named, lang_ids)) {
                continue;
            }
            const std::uint32_t lang_total = static_cast<std::uint32_t>(lang_named) + lang_ids;

            for (std::uint32_t li = 0; li < lang_total; ++li) {
                const std::uint8_t* le = image_.data() + lang_dir + 16u + li * 8u;
                const std::uint32_t lang_val = read_u32(le);
                const std::uint32_t data_sub = read_u32(le + 4);
                if ((data_sub & 0x80000000u) != 0) {
                    continue;
                }
                const std::uint32_t data_entry_off = rsrc_base + data_sub;
                if (data_entry_off + 16u > image_.size()) {
                    continue;
                }

                const std::uint32_t payload_rva = read_u32(image_.data() + data_entry_off);
                const std::uint32_t payload_size = read_u32(image_.data() + data_entry_off + 4);
                const auto payload_off = rva_to_file_offset(payload_rva);
                if (!payload_off || *payload_off + payload_size > image_.size()) {
                    continue;
                }

                PeResourceEntry entry;
                entry.type_name = type_name;
                entry.type_id = type_id;
                entry.name = res_name;
                entry.name_id = res_id;
                entry.language_id = static_cast<std::uint16_t>(lang_val & 0xFFFFu);
                entry.rva = payload_rva;
                entry.file_offset = *payload_off;
                entry.size = payload_size;
                entries_.push_back(std::move(entry));
            }
        }
    }

    return true;
}

std::vector<PeResourceEntry> PeResourceArchive::list_by_type(std::string_view type_name) const {
    std::vector<PeResourceEntry> out;
    for (const auto& e : entries_) {
        if (e.type_name == type_name) {
            out.push_back(e);
        }
    }
    return out;
}

std::optional<PeResourceEntry> PeResourceArchive::find(std::string_view type_name,
                                                       std::string_view res_name) const {
    for (const auto& e : entries_) {
        if (e.type_name == type_name && e.name == res_name) {
            return e;
        }
    }
    return std::nullopt;
}

std::vector<std::uint8_t> PeResourceArchive::read_payload(const PeResourceEntry& entry) const {
    if (entry.file_offset + entry.size > image_.size()) {
        return {};
    }
    return std::vector<std::uint8_t>(
        image_.begin() + static_cast<std::ptrdiff_t>(entry.file_offset),
        image_.begin() + static_cast<std::ptrdiff_t>(entry.file_offset + entry.size));
}

std::vector<std::uint8_t> PeResourceArchive::read_virtual_range(std::uint32_t va,
                                                                  std::uint32_t size) const {
    if (va < image_base_) {
        return {};
    }
    const std::uint32_t rva = va - image_base_;
    const auto off = rva_to_file_offset(rva);
    if (!off || *off + size > image_.size()) {
        return {};
    }
    return std::vector<std::uint8_t>(
        image_.begin() + static_cast<std::ptrdiff_t>(*off),
        image_.begin() + static_cast<std::ptrdiff_t>(*off + size));
}

} // namespace cs::formats
