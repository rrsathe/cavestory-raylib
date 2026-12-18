#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

namespace cs::audio {

inline constexpr int kPixToneSampleRate = 22050;  // 0x4207E0 (0x5622)
inline constexpr std::size_t kPixToneParamBytes = 0x70;

struct PixToneOscillator {
  std::int32_t model =
      0;  // 0..5 (Sine, Triangle, SawUp, SawDown, Square, Random)
  double num = 0.0;
  std::int32_t top = 0;
  std::int32_t offset = 0;
};

struct PixToneParameter {
  std::int32_t use = 0;
  std::int32_t size = 0;
  PixToneOscillator main{};
  PixToneOscillator pitch{};
  PixToneOscillator volume{};
  std::int32_t initial = 0;
  std::int32_t point_ax = 0;
  std::int32_t point_ay = 0;
  std::int32_t point_bx = 0;
  std::int32_t point_by = 0;
  std::int32_t point_cx = 0;
  std::int32_t point_cy = 0;
};

struct PixToneSoundDef {
  int sfx_id = 0;
  std::size_t layer_offset = 0;
  std::size_t layer_count = 0;
};

/// Builds the 6x256 PixTone wave lookup tables matching MakeWaveTables (0x41C8F0).
[[nodiscard]] std::array<std::array<std::int8_t, 256>, 6>
build_pixtone_wave_tables();

/// Decodes one 112-byte (0x70) PixToneParameter struct from little-endian bytes.
[[nodiscard]] std::optional<PixToneParameter> decode_pixtone_parameter(
    std::span<const std::uint8_t> bytes);

/// Synthesizes unsigned 8-bit mono 22050 Hz PCM matching MakePixelWaveData (0x41CB10) + MakePixToneObject (0x4207E0).
[[nodiscard]] std::vector<std::uint8_t> synthesize_pixtone(
    std::span<const PixToneParameter> layers);

/// Returns all built-in PixTone oscillator parameter layers (compiled in src/audio/pixtone_data.cpp).
[[nodiscard]] std::span<const PixToneParameter> builtin_pixtone_layers();

/// Returns all 87 built-in PixTone SFX definitions (compiled in src/audio/pixtone_data.cpp).
[[nodiscard]] std::span<const PixToneSoundDef> builtin_pixtone_defs();

/// Synthesizes all built-in PixTone SFX (including Organya drums 150..155) from native C++20 tables.
[[nodiscard]] std::unordered_map<int, std::vector<std::uint8_t>>
synthesize_all_builtin_pixtone();

}  // namespace cs::audio
