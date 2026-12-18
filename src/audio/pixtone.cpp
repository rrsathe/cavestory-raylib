#include "audio/pixtone.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace cs::audio {
namespace {

std::int32_t read_i32_le(const std::uint8_t* p) noexcept {
  const std::uint32_t u = static_cast<std::uint32_t>(p[0]) |
                          (static_cast<std::uint32_t>(p[1]) << 8) |
                          (static_cast<std::uint32_t>(p[2]) << 16) |
                          (static_cast<std::uint32_t>(p[3]) << 24);
  return static_cast<std::int32_t>(u);
}

double read_f64_le(const std::uint8_t* p) noexcept {
  double v = 0.0;
  std::memcpy(&v, p, sizeof(double));
  return v;
}

int wrap_u8_index(double v) noexcept {
  const int iv = static_cast<int>(v);
  int r = iv % 256;
  if (r < 0) {
    r += 256;
  }
  return r;
}

std::vector<std::uint8_t> synthesize_layer(
    const PixToneParameter& p,
    const std::array<std::array<std::int8_t, 256>, 6>& tables) {
  if (p.size <= 0) {
    return {};
  }

  std::array<std::int8_t, 256> envelope{};
  double d_env = static_cast<double>(p.initial);
  int i = 0;

  if (p.point_ax > 0) {
    const double step = static_cast<double>(p.point_ay - p.initial) /
                        static_cast<double>(p.point_ax);
    for (; i < p.point_ax && i < 256; ++i) {
      envelope[static_cast<std::size_t>(i)] =
          static_cast<std::int8_t>(static_cast<int>(d_env));
      d_env += step;
    }
  }

  d_env = static_cast<double>(p.point_ay);
  if (p.point_bx > i) {
    const double step = static_cast<double>(p.point_by - p.point_ay) /
                        static_cast<double>(p.point_bx - p.point_ax);
    for (; i < p.point_bx && i < 256; ++i) {
      envelope[static_cast<std::size_t>(i)] =
          static_cast<std::int8_t>(static_cast<int>(d_env));
      d_env += step;
    }
  }

  d_env = static_cast<double>(p.point_by);
  if (p.point_cx > i) {
    const double step = static_cast<double>(p.point_cy - p.point_by) /
                        static_cast<double>(p.point_cx - p.point_bx);
    for (; i < p.point_cx && i < 256; ++i) {
      envelope[static_cast<std::size_t>(i)] =
          static_cast<std::int8_t>(static_cast<int>(d_env));
      d_env += step;
    }
  }

  d_env = static_cast<double>(p.point_cy);
  if (256 > p.point_cx) {
    const double step =
        static_cast<double>(p.point_cy) / static_cast<double>(256 - p.point_cx);
    for (; i < 256; ++i) {
      envelope[static_cast<std::size_t>(i)] =
          static_cast<std::int8_t>(static_cast<int>(d_env));
      d_env -= step;
    }
  }

  const auto clamp_model = [](std::int32_t m) -> std::size_t {
    return static_cast<std::size_t>(std::clamp(m, 0, 5));
  };
  const auto& main_tbl = tables[clamp_model(p.main.model)];
  const auto& pitch_tbl = tables[clamp_model(p.pitch.model)];
  const auto& vol_tbl = tables[clamp_model(p.volume.model)];

  const double d1 = (p.main.num == 0.0)
                        ? 0.0
                        : 256.0 / (static_cast<double>(p.size) / p.main.num);
  const double d2 = (p.pitch.num == 0.0)
                        ? 0.0
                        : 256.0 / (static_cast<double>(p.size) / p.pitch.num);
  const double d3 = (p.volume.num == 0.0)
                        ? 0.0
                        : 256.0 / (static_cast<double>(p.size) / p.volume.num);

  double d_pitch = static_cast<double>(p.pitch.offset);
  double d_main = static_cast<double>(p.main.offset);
  double d_vol = static_cast<double>(p.volume.offset);

  std::vector<std::uint8_t> out(static_cast<std::size_t>(p.size), 0x80);
  for (int s = 0; s < p.size; ++s) {
    const int a = wrap_u8_index(d_main);
    const int b = wrap_u8_index(d_pitch);
    const int c = wrap_u8_index(d_vol);
    const int d = std::clamp((s * 256) / p.size, 0, 255);

    const int v_main = static_cast<int>(main_tbl[static_cast<std::size_t>(a)]) *
                       p.main.top / 64;
    const int v_vol = static_cast<int>(vol_tbl[static_cast<std::size_t>(c)]) *
                          p.volume.top / 64 +
                      64;
    const int v_mixed = (v_main * v_vol) / 64;
    const int v_env =
        (v_mixed * static_cast<int>(envelope[static_cast<std::size_t>(d)])) /
        64;
    out[static_cast<std::size_t>(s)] =
        static_cast<std::uint8_t>((v_env + 128) & 0xFF);

    const int pv = static_cast<int>(pitch_tbl[static_cast<std::size_t>(b)]);
    if (pv < 0) {
      d_main += d1 - d1 * 0.5 * static_cast<double>(-pv) *
                         static_cast<double>(p.pitch.top) / 64.0 / 64.0;
    } else {
      d_main += d1 + (d1 * 2.0) * static_cast<double>(pv) *
                         static_cast<double>(p.pitch.top) / 64.0 / 64.0;
    }
    d_pitch += d2;
    d_vol += d3;
  }

  return out;
}

}  // namespace

std::array<std::array<std::int8_t, 256>, 6> build_pixtone_wave_tables() {
  std::array<std::array<std::int8_t, 256>, 6> tables{};
  // 0: Sine
  for (int i = 0; i < 256; ++i) {
    tables[0][static_cast<std::size_t>(i)] =
        static_cast<std::int8_t>(static_cast<int>(
            std::sin((static_cast<double>(i) * 6.283184) / 256.0) * 64.0));
  }
  // 1: Triangle
  int a = 0;
  int i = 0;
  for (; i < 64; ++i) {
    tables[1][static_cast<std::size_t>(i)] =
        static_cast<std::int8_t>((a * 64) / 64);
    ++a;
  }
  a = 0;
  for (; i < 192; ++i) {
    tables[1][static_cast<std::size_t>(i)] =
        static_cast<std::int8_t>(64 - (a * 64) / 64);
    ++a;
  }
  a = 0;
  for (; i < 256; ++i) {
    tables[1][static_cast<std::size_t>(i)] =
        static_cast<std::int8_t>((a * 64) / 64 - 64);
    ++a;
  }
  // 2: Saw up
  for (i = 0; i < 256; ++i) {
    tables[2][static_cast<std::size_t>(i)] =
        static_cast<std::int8_t>(i / 2 - 64);
  }
  // 3: Saw down
  for (i = 0; i < 256; ++i) {
    tables[3][static_cast<std::size_t>(i)] =
        static_cast<std::int8_t>(64 - i / 2);
  }
  // 4: Square
  for (i = 0; i < 128; ++i) {
    tables[4][static_cast<std::size_t>(i)] = 64;
  }
  for (; i < 256; ++i) {
    tables[4][static_cast<std::size_t>(i)] = -64;
  }
  // 5: Random (MSVC CRT srand(0) LCG)
  std::uint32_t rng = 0;
  for (i = 0; i < 256; ++i) {
    rng = rng * 214013u + 2531011u;
    const int r = static_cast<int>((rng >> 16) & 0x7FFFu);
    tables[5][static_cast<std::size_t>(i)] =
        static_cast<std::int8_t>(static_cast<std::int8_t>(r) / 2);
  }
  return tables;
}

std::optional<PixToneParameter> decode_pixtone_parameter(
    std::span<const std::uint8_t> bytes) {
  if (bytes.size() < kPixToneParamBytes) {
    return std::nullopt;
  }
  PixToneParameter out;
  const std::uint8_t* p = bytes.data();
  out.use = read_i32_le(p + 0x00);
  out.size = read_i32_le(p + 0x04);
  out.main.model = read_i32_le(p + 0x08);
  out.main.num = read_f64_le(p + 0x10);
  out.main.top = read_i32_le(p + 0x18);
  out.main.offset = read_i32_le(p + 0x1C);
  out.pitch.model = read_i32_le(p + 0x20);
  out.pitch.num = read_f64_le(p + 0x28);
  out.pitch.top = read_i32_le(p + 0x30);
  out.pitch.offset = read_i32_le(p + 0x34);
  out.volume.model = read_i32_le(p + 0x38);
  out.volume.num = read_f64_le(p + 0x40);
  out.volume.top = read_i32_le(p + 0x48);
  out.volume.offset = read_i32_le(p + 0x4C);
  out.initial = read_i32_le(p + 0x50);
  out.point_ax = read_i32_le(p + 0x54);
  out.point_ay = read_i32_le(p + 0x58);
  out.point_bx = read_i32_le(p + 0x5C);
  out.point_by = read_i32_le(p + 0x60);
  out.point_cx = read_i32_le(p + 0x64);
  out.point_cy = read_i32_le(p + 0x68);
  return out;
}

std::vector<std::uint8_t> synthesize_pixtone(
    std::span<const PixToneParameter> layers) {
  if (layers.empty()) {
    return {};
  }
  int max_size = 0;
  for (const auto& layer : layers) {
    if (layer.size > max_size) {
      max_size = layer.size;
    }
  }
  if (max_size <= 0) {
    return {};
  }

  const auto tables = build_pixtone_wave_tables();

  std::vector<std::uint8_t> mixed(static_cast<std::size_t>(max_size), 0x80);
  for (const auto& layer : layers) {
    const auto part = synthesize_layer(layer, tables);
    const std::size_t count = std::min(part.size(), mixed.size());
    for (std::size_t i = 0; i < count; ++i) {
      const int sum =
          (static_cast<int>(part[i]) - 256) + static_cast<int>(mixed[i]);
      if (sum < -127) {
        mixed[i] = 0;
      } else if (sum > 127) {
        mixed[i] = 0xFF;
      } else {
        mixed[i] = static_cast<std::uint8_t>(static_cast<int>(part[i]) - 128 +
                                             static_cast<int>(mixed[i]));
      }
    }
  }
  return mixed;
}

std::unordered_map<int, std::vector<std::uint8_t>>
synthesize_all_builtin_pixtone() {
  std::unordered_map<int, std::vector<std::uint8_t>> out_pcm;
  const auto layers = builtin_pixtone_layers();
  const auto defs = builtin_pixtone_defs();
  for (const auto& def : defs) {
    if (def.layer_offset + def.layer_count > layers.size()) {
      return {};
    }
    auto pcm =
        synthesize_pixtone(layers.subspan(def.layer_offset, def.layer_count));
    if (pcm.empty()) {
      return {};
    }
    out_pcm[def.sfx_id] = std::move(pcm);
  }
  return out_pcm;
}

}  // namespace cs::audio
