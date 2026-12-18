#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

namespace cs::formats {

struct PbmImage {
  int width = 0;
  int height = 0;
  int bits_per_pixel = 0;
  bool has_pixel_footer = false;
  std::vector<std::uint8_t>
      rgba;  // RGBA8888, top-down, width * height * 4 bytes
};

/// Loads a Cave Story .pbm file (uncompressed Windows BMP + trailing "(C)Pixel" footer).
/// Verified against IsEnableBitmap (0x4112E0) and MakeSurface_File (0x40BAC0).
[[nodiscard]] std::optional<PbmImage> load_pbm(
    const std::filesystem::path& path, bool apply_colorkey = true,
    bool require_footer = true);

}  // namespace cs::formats
