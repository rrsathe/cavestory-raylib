#include "formats/stage_data.hpp"

#include <cstring>
#include <fstream>

namespace cs::formats {
namespace {

std::uint16_t read_u16(const std::uint8_t* p) noexcept {
  return static_cast<std::uint16_t>(p[0]) |
         (static_cast<std::uint16_t>(p[1]) << 8);
}

std::int16_t read_i16(const std::uint8_t* p) noexcept {
  return static_cast<std::int16_t>(read_u16(p));
}

std::uint32_t read_u32(const std::uint8_t* p) noexcept {
  return static_cast<std::uint32_t>(p[0]) |
         (static_cast<std::uint32_t>(p[1]) << 8) |
         (static_cast<std::uint32_t>(p[2]) << 16) |
         (static_cast<std::uint32_t>(p[3]) << 24);
}

std::int32_t read_i32(const std::uint8_t* p) noexcept {
  return static_cast<std::int32_t>(read_u32(p));
}

bool read_all_bytes(const std::filesystem::path& path,
                    std::vector<std::uint8_t>& out) {
  std::ifstream file(path, std::ios::binary | std::ios::ate);
  if (!file) {
    return false;
  }
  const std::streamsize size_s = file.tellg();
  if (size_s < 0) {
    return false;
  }
  out.resize(static_cast<std::size_t>(size_s));
  file.seekg(0, std::ios::beg);
  return static_cast<bool>(
      file.read(reinterpret_cast<char*>(out.data()), size_s));
}

}  // namespace

std::uint8_t PxmMap::tile_at(int x, int y) const noexcept {
  if (x < 0 || y < 0 || x >= static_cast<int>(width) ||
      y >= static_cast<int>(height)) {
    return 0;
  }
  return tiles[static_cast<std::size_t>(y) * width +
               static_cast<std::size_t>(x)];
}

std::uint8_t PxaAttributes::attribute_at(const PxmMap& map, int x,
                                         int y) const noexcept {
  if (x < 0 || y < 0 || x >= static_cast<int>(map.width) ||
      y >= static_cast<int>(map.height)) {
    return 0;
  }
  const std::uint8_t tile_id = map.tile_at(x, y);
  return attrs[tile_id];
}

std::optional<PxmMap> load_pxm(const std::filesystem::path& path) {
  PxmMap out;
  std::vector<std::uint8_t> buf;
  if (!read_all_bytes(path, buf) || buf.size() < 8) {
    return std::nullopt;
  }
  if (buf[0] != 'P' || buf[1] != 'X' || buf[2] != 'M') {
    return std::nullopt;
  }
  out.version = buf[3];
  out.width = read_u16(buf.data() + 4);
  out.height = read_u16(buf.data() + 6);
  const std::size_t expected =
      8u + static_cast<std::size_t>(out.width) * out.height;
  if (buf.size() < expected) {
    return std::nullopt;
  }
  out.tiles.assign(buf.begin() + 8,
                   buf.begin() + static_cast<std::ptrdiff_t>(expected));
  return out;
}

std::optional<PxaAttributes> load_pxa(const std::filesystem::path& path) {
  PxaAttributes out;
  std::vector<std::uint8_t> buf;
  if (!read_all_bytes(path, buf) || buf.size() < 256) {
    return std::nullopt;
  }
  std::memcpy(out.attrs.data(), buf.data(), 256);
  return out;
}

std::optional<PxeFile> load_pxe(const std::filesystem::path& path) {
  PxeFile out;
  std::vector<std::uint8_t> buf;
  if (!read_all_bytes(path, buf) || buf.size() < 8) {
    return std::nullopt;
  }
  if (buf[0] != 'P' || buf[1] != 'X' || buf[2] != 'E') {
    return std::nullopt;
  }
  const std::uint32_t count = read_u32(buf.data() + 4);
  if (buf.size() < 8u + static_cast<std::size_t>(count) * 12u) {
    return std::nullopt;
  }
  out.entities.reserve(count);
  for (std::uint32_t i = 0; i < count; ++i) {
    const std::uint8_t* p = buf.data() + 8u + static_cast<std::size_t>(i) * 12u;
    PxeEntity ent;
    ent.x = read_i16(p + 0);
    ent.y = read_i16(p + 2);
    ent.flag_num = read_i16(p + 4);
    ent.event_num = read_i16(p + 6);
    ent.code_char = read_i16(p + 8);
    ent.bits = read_u16(p + 10);
    out.entities.push_back(ent);
  }
  return out;
}

std::optional<NpcTable> load_npc_table(const std::filesystem::path& path) {
  NpcTable out;
  std::vector<std::uint8_t> buf;
  if (!read_all_bytes(path, buf) || buf.empty() || (buf.size() % 24u) != 0) {
    return std::nullopt;
  }

  // Verified column-major disk layout from LoadNpcTable (0x472400).
  const std::size_t n = buf.size() / 24u;
  out.entries.resize(n);

  std::size_t off = 0;
  for (std::size_t i = 0; i < n; ++i) {
    out.entries[i].bits = read_u16(buf.data() + off + i * 2u);
  }
  off += n * 2u;
  for (std::size_t i = 0; i < n; ++i) {
    out.entries[i].life = read_u16(buf.data() + off + i * 2u);
  }
  off += n * 2u;
  for (std::size_t i = 0; i < n; ++i) {
    out.entries[i].surf = buf[off + i];
  }
  off += n;
  // Note: destroy_voice (+0x06) is stored BEFORE hit_voice (+0x05) on disk!
  for (std::size_t i = 0; i < n; ++i) {
    out.entries[i].destroy_voice = buf[off + i];
  }
  off += n;
  for (std::size_t i = 0; i < n; ++i) {
    out.entries[i].hit_voice = buf[off + i];
  }
  off += n;
  for (std::size_t i = 0; i < n; ++i) {
    out.entries[i].size = buf[off + i];
  }
  off += n;
  for (std::size_t i = 0; i < n; ++i) {
    out.entries[i].exp = read_i32(buf.data() + off + i * 4u);
  }
  off += n * 4u;
  for (std::size_t i = 0; i < n; ++i) {
    out.entries[i].damage = read_i32(buf.data() + off + i * 4u);
  }
  off += n * 4u;
  for (std::size_t i = 0; i < n; ++i) {
    out.entries[i].hit.front = buf[off + i * 4u + 0u];
    out.entries[i].hit.top = buf[off + i * 4u + 1u];
    out.entries[i].hit.back = buf[off + i * 4u + 2u];
    out.entries[i].hit.bottom = buf[off + i * 4u + 3u];
  }
  off += n * 4u;
  for (std::size_t i = 0; i < n; ++i) {
    out.entries[i].view.front = buf[off + i * 4u + 0u];
    out.entries[i].view.top = buf[off + i * 4u + 1u];
    out.entries[i].view.back = buf[off + i * 4u + 2u];
    out.entries[i].view.bottom = buf[off + i * 4u + 3u];
  }

  return out;
}

}  // namespace cs::formats
