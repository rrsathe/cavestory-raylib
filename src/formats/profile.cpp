#include "formats/profile.hpp"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <system_error>

namespace cs::formats {
namespace {

void write_i16_le(std::uint8_t* dst, std::int16_t v) noexcept {
    const auto u = static_cast<std::uint16_t>(v);
    dst[0] = static_cast<std::uint8_t>(u & 0xFFu);
    dst[1] = static_cast<std::uint8_t>((u >> 8) & 0xFFu);
}

void write_i32_le(std::uint8_t* dst, std::int32_t v) noexcept {
    const auto u = static_cast<std::uint32_t>(v);
    dst[0] = static_cast<std::uint8_t>(u & 0xFFu);
    dst[1] = static_cast<std::uint8_t>((u >> 8) & 0xFFu);
    dst[2] = static_cast<std::uint8_t>((u >> 16) & 0xFFu);
    dst[3] = static_cast<std::uint8_t>((u >> 24) & 0xFFu);
}

std::int16_t read_i16_le(const std::uint8_t* src) noexcept {
    const std::uint16_t u = static_cast<std::uint16_t>(src[0]) |
                            (static_cast<std::uint16_t>(src[1]) << 8);
    return static_cast<std::int16_t>(u);
}

std::int32_t read_i32_le(const std::uint8_t* src) noexcept {
    const std::uint32_t u = static_cast<std::uint32_t>(src[0]) |
                            (static_cast<std::uint32_t>(src[1]) << 8) |
                            (static_cast<std::uint32_t>(src[2]) << 16) |
                            (static_cast<std::uint32_t>(src[3]) << 24);
    return static_cast<std::int32_t>(u);
}

} // namespace

bool serialize_profile(const ProfileData& data, std::array<std::uint8_t, kProfileSize>& out) {
    out.fill(0);
    std::memcpy(out.data() + 0x000, kProfileMagic.data(), kProfileMagic.size());
    write_i32_le(out.data() + 0x008, data.stage);
    write_i32_le(out.data() + 0x00C, data.music);
    write_i32_le(out.data() + 0x010, data.x);
    write_i32_le(out.data() + 0x014, data.y);
    write_i32_le(out.data() + 0x018, data.direct);
    write_i16_le(out.data() + 0x01C, data.max_life);
    write_i16_le(out.data() + 0x01E, data.star);
    write_i16_le(out.data() + 0x020, data.life);
    write_i16_le(out.data() + 0x022, data.a);
    write_i32_le(out.data() + 0x024, data.select_arms);
    write_i32_le(out.data() + 0x028, data.select_item);
    write_i32_le(out.data() + 0x02C, data.equip);
    write_i32_le(out.data() + 0x030, data.unit);
    write_i32_le(out.data() + 0x034, data.counter);

    for (std::size_t i = 0; i < kProfileArmsCount; ++i) {
        const std::size_t base = 0x038 + i * 20;
        write_i32_le(out.data() + base + 0x00, data.arms[i].code);
        write_i32_le(out.data() + base + 0x04, data.arms[i].level);
        write_i32_le(out.data() + base + 0x08, data.arms[i].exp);
        write_i32_le(out.data() + base + 0x0C, data.arms[i].max_num);
        write_i32_le(out.data() + base + 0x10, data.arms[i].num);
    }

    for (std::size_t i = 0; i < kProfileItemsCount; ++i) {
        write_i32_le(out.data() + 0x0D8 + i * 4, data.items[i]);
    }

    for (std::size_t i = 0; i < kProfilePermitStageCount; ++i) {
        const std::size_t base = 0x158 + i * 8;
        write_i32_le(out.data() + base + 0x00, data.permit_stage[i].index);
        write_i32_le(out.data() + base + 0x04, data.permit_stage[i].event);
    }

    std::copy(data.permit_mapping.begin(), data.permit_mapping.end(), out.begin() + 0x198);
    std::memcpy(out.data() + 0x218, kProfileFlagMagic.data(), kProfileFlagMagic.size());
    std::copy(data.flags.begin(), data.flags.end(), out.begin() + 0x21C);
    return true;
}

bool deserialize_profile(std::span<const std::uint8_t> bytes, ProfileData& out) {
    if (bytes.size() < kProfileSize) {
        return false;
    }
    if (std::memcmp(bytes.data(), kProfileMagic.data(), kProfileMagic.size()) != 0) {
        return false;
    }
    if (std::memcmp(bytes.data() + 0x218, kProfileFlagMagic.data(), kProfileFlagMagic.size()) != 0) {
        return false;
    }

    out = ProfileData{};
    out.stage = read_i32_le(bytes.data() + 0x008);
    out.music = read_i32_le(bytes.data() + 0x00C);
    out.x = read_i32_le(bytes.data() + 0x010);
    out.y = read_i32_le(bytes.data() + 0x014);
    out.direct = read_i32_le(bytes.data() + 0x018);
    out.max_life = read_i16_le(bytes.data() + 0x01C);
    out.star = read_i16_le(bytes.data() + 0x01E);
    out.life = read_i16_le(bytes.data() + 0x020);
    out.a = read_i16_le(bytes.data() + 0x022);
    out.select_arms = read_i32_le(bytes.data() + 0x024);
    out.select_item = read_i32_le(bytes.data() + 0x028);
    out.equip = read_i32_le(bytes.data() + 0x02C);
    out.unit = read_i32_le(bytes.data() + 0x030);
    out.counter = read_i32_le(bytes.data() + 0x034);

    for (std::size_t i = 0; i < kProfileArmsCount; ++i) {
        const std::size_t base = 0x038 + i * 20;
        out.arms[i].code = read_i32_le(bytes.data() + base + 0x00);
        out.arms[i].level = read_i32_le(bytes.data() + base + 0x04);
        out.arms[i].exp = read_i32_le(bytes.data() + base + 0x08);
        out.arms[i].max_num = read_i32_le(bytes.data() + base + 0x0C);
        out.arms[i].num = read_i32_le(bytes.data() + base + 0x10);
    }

    for (std::size_t i = 0; i < kProfileItemsCount; ++i) {
        out.items[i] = read_i32_le(bytes.data() + 0x0D8 + i * 4);
    }

    for (std::size_t i = 0; i < kProfilePermitStageCount; ++i) {
        const std::size_t base = 0x158 + i * 8;
        out.permit_stage[i].index = read_i32_le(bytes.data() + base + 0x00);
        out.permit_stage[i].event = read_i32_le(bytes.data() + base + 0x04);
    }

    std::copy_n(bytes.begin() + 0x198, kProfilePermitMappingBytes, out.permit_mapping.begin());
    std::copy_n(bytes.begin() + 0x21C, kProfileFlagBytes, out.flags.begin());
    return true;
}

bool save_profile(const std::filesystem::path& path, const ProfileData& data) {
    if (path.empty()) {
        return false;
    }
    std::error_code ec;
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path(), ec);
        if (ec) {
            return false;
        }
    }
    std::array<std::uint8_t, kProfileSize> buf{};
    if (!serialize_profile(data, buf)) {
        return false;
    }
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        return false;
    }
    out.write(reinterpret_cast<const char*>(buf.data()), static_cast<std::streamsize>(buf.size()));
    return out.good();
}

bool load_profile(const std::filesystem::path& path, ProfileData& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return false;
    }
    std::array<std::uint8_t, kProfileSize> buf{};
    in.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(buf.size()));
    if (in.gcount() != static_cast<std::streamsize>(kProfileSize)) {
        return false;
    }
    return deserialize_profile(buf, out);
}

bool profile_exists(const std::filesystem::path& path) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec)) {
        return false;
    }
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return false;
    }
    std::array<char, 8> magic{};
    in.read(magic.data(), static_cast<std::streamsize>(magic.size()));
    return in.gcount() == 8 && std::string_view(magic.data(), 8) == kProfileMagic;
}

} // namespace cs::formats
