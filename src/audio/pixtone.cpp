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

constexpr std::array<PixToneTableEntry, 87> kPixToneEntries = {{
    {0x48F940, 2, 0x20}, {0x48FA20, 2, 0x21}, {0x48FB00, 2, 0x22}, {0x48FBE0, 1, 0x0F},
    {0x48FC50, 1, 0x18}, {0x48FCC0, 1, 0x17}, {0x48FD30, 2, 0x32}, {0x48FE10, 2, 0x33},
    {0x4907B0, 1, 0x01}, {0x4909E0, 1, 0x02}, {0x4911C0, 1, 0x1D}, {0x4913F0, 1, 0x2B},
    {0x491460, 3, 0x2C}, {0x4915B0, 1, 0x2D}, {0x491620, 1, 0x2E}, {0x491700, 1, 0x2F},
    {0x490EB0, 3, 0x23}, {0x491000, 3, 0x27}, {0x48FEF0, 2, 0x34}, {0x490580, 2, 0x35},
    {0x48FFD0, 2, 0x46}, {0x4900B0, 2, 0x47}, {0x490190, 2, 0x48}, {0x490660, 1, 0x05},
    {0x490740, 1, 0x0B}, {0x490890, 1, 0x04}, {0x490D60, 2, 0x19}, {0x490E40, 1, 0x1B},
    {0x4910E0, 2, 0x1C}, {0x490A50, 1, 0x0E}, {0x490350, 2, 0x10}, {0x490430, 3, 0x11},
    {0x490820, 1, 0x12}, {0x490900, 2, 0x14}, {0x4906D0, 1, 0x16}, {0x490B30, 2, 0x1A},
    {0x490C10, 1, 0x15}, {0x490C80, 2, 0x0C}, {0x491230, 2, 0x26}, {0x491310, 1, 0x1F},
    {0x491380, 1, 0x2A}, {0x491770, 1, 0x30}, {0x4917E0, 2, 0x31}, {0x4918C0, 1, 100},
    {0x491930, 3, 0x65}, {0x491A80, 2, 0x36}, {0x491B60, 2, 0x66}, {0x491C40, 2, 0x67},
    {0x491CB0, 1, 0x68}, {0x491D20, 1, 0x69}, {0x491D90, 2, 0x6A}, {0x491E70, 1, 0x6B},
    {0x491EE0, 1, 0x1E}, {0x491F50, 1, 0x6C}, {0x491FC0, 1, 0x6D}, {0x492030, 1, 0x6E},
    {0x4920A0, 1, 0x6F}, {0x492110, 1, 0x70}, {0x492180, 1, 0x71}, {0x4921F0, 2, 0x72},
    {0x4922D0, 2, 0x96}, {0x4923B0, 2, 0x97}, {0x492490, 1, 0x98}, {0x492500, 1, 0x99},
    {0x492570, 2, 0x9A}, {0x4929D0, 2, 0x9B}, {0x492650, 2, 0x38}, {0x492730, 2, 0x28},
    {0x492730, 2, 0x29}, {0x492810, 2, 0x25}, {0x4928F0, 2, 0x39}, {0x492AB0, 3, 0x73},
    {0x492C00, 1, 0x68}, {0x492C70, 3, 0x74}, {0x492DC0, 2, 0x3A}, {0x492EA0, 2, 0x37},
    {0x492F80, 2, 0x75}, {0x493060, 1, 0x3B}, {0x4930D0, 1, 0x3C}, {0x493140, 1, 0x3D},
    {0x4931B0, 2, 0x3E}, {0x493290, 2, 0x3F}, {0x493370, 2, 0x40}, {0x493450, 1, 0x41},
    {0x4934C0, 1, 0x03}, {0x493530, 1, 0x06}, {0x4935A0, 1, 0x07},
}};

std::vector<std::uint8_t> synthesize_layer(const PixToneParameter& p,
                                           const std::array<std::array<std::int8_t, 256>, 6>& tables) {
    if (p.size <= 0) {
        return {};
    }

    std::array<std::int8_t, 256> envelope{};
    double d_env = static_cast<double>(p.initial);
    int i = 0;

    if (p.point_ax > 0) {
        const double step = static_cast<double>(p.point_ay - p.initial) / static_cast<double>(p.point_ax);
        for (; i < p.point_ax && i < 256; ++i) {
            envelope[static_cast<std::size_t>(i)] = static_cast<std::int8_t>(static_cast<int>(d_env));
            d_env += step;
        }
    }

    d_env = static_cast<double>(p.point_ay);
    if (p.point_bx > i) {
        const double step = static_cast<double>(p.point_by - p.point_ay) / static_cast<double>(p.point_bx - p.point_ax);
        for (; i < p.point_bx && i < 256; ++i) {
            envelope[static_cast<std::size_t>(i)] = static_cast<std::int8_t>(static_cast<int>(d_env));
            d_env += step;
        }
    }

    d_env = static_cast<double>(p.point_by);
    if (p.point_cx > i) {
        const double step = static_cast<double>(p.point_cy - p.point_by) / static_cast<double>(p.point_cx - p.point_bx);
        for (; i < p.point_cx && i < 256; ++i) {
            envelope[static_cast<std::size_t>(i)] = static_cast<std::int8_t>(static_cast<int>(d_env));
            d_env += step;
        }
    }

    d_env = static_cast<double>(p.point_cy);
    if (256 > p.point_cx) {
        const double step = static_cast<double>(p.point_cy) / static_cast<double>(256 - p.point_cx);
        for (; i < 256; ++i) {
            envelope[static_cast<std::size_t>(i)] = static_cast<std::int8_t>(static_cast<int>(d_env));
            d_env -= step;
        }
    }

    const auto clamp_model = [](std::int32_t m) -> std::size_t {
        return static_cast<std::size_t>(std::clamp(m, 0, 5));
    };
    const auto& main_tbl = tables[clamp_model(p.main.model)];
    const auto& pitch_tbl = tables[clamp_model(p.pitch.model)];
    const auto& vol_tbl = tables[clamp_model(p.volume.model)];

    const double d1 = (p.main.num == 0.0) ? 0.0 : 256.0 / (static_cast<double>(p.size) / p.main.num);
    const double d2 = (p.pitch.num == 0.0) ? 0.0 : 256.0 / (static_cast<double>(p.size) / p.pitch.num);
    const double d3 = (p.volume.num == 0.0) ? 0.0 : 256.0 / (static_cast<double>(p.size) / p.volume.num);

    double d_pitch = static_cast<double>(p.pitch.offset);
    double d_main = static_cast<double>(p.main.offset);
    double d_vol = static_cast<double>(p.volume.offset);

    std::vector<std::uint8_t> out(static_cast<std::size_t>(p.size), 0x80);
    for (int s = 0; s < p.size; ++s) {
        const int a = wrap_u8_index(d_main);
        const int b = wrap_u8_index(d_pitch);
        const int c = wrap_u8_index(d_vol);
        const int d = std::clamp((s * 256) / p.size, 0, 255);

        const int v_main = static_cast<int>(main_tbl[static_cast<std::size_t>(a)]) * p.main.top / 64;
        const int v_vol = static_cast<int>(vol_tbl[static_cast<std::size_t>(c)]) * p.volume.top / 64 + 64;
        const int v_mixed = (v_main * v_vol) / 64;
        const int v_env = (v_mixed * static_cast<int>(envelope[static_cast<std::size_t>(d)])) / 64;
        out[static_cast<std::size_t>(s)] = static_cast<std::uint8_t>((v_env + 128) & 0xFF);

        const int pv = static_cast<int>(pitch_tbl[static_cast<std::size_t>(b)]);
        if (pv < 0) {
            d_main += d1 - d1 * 0.5 * static_cast<double>(-pv) * static_cast<double>(p.pitch.top) / 64.0 / 64.0;
        } else {
            d_main += d1 + (d1 * 2.0) * static_cast<double>(pv) * static_cast<double>(p.pitch.top) / 64.0 / 64.0;
        }
        d_pitch += d2;
        d_vol += d3;
    }

    return out;
}

} // namespace

void build_pixtone_wave_tables(std::array<std::array<std::int8_t, 256>, 6>& tables) {
    // 0: Sine
    for (int i = 0; i < 256; ++i) {
        tables[0][static_cast<std::size_t>(i)] =
            static_cast<std::int8_t>(static_cast<int>(std::sin((static_cast<double>(i) * 6.283184) / 256.0) * 64.0));
    }
    // 1: Triangle
    int a = 0;
    int i = 0;
    for (; i < 64; ++i) {
        tables[1][static_cast<std::size_t>(i)] = static_cast<std::int8_t>((a * 64) / 64);
        ++a;
    }
    a = 0;
    for (; i < 192; ++i) {
        tables[1][static_cast<std::size_t>(i)] = static_cast<std::int8_t>(64 - (a * 64) / 64);
        ++a;
    }
    a = 0;
    for (; i < 256; ++i) {
        tables[1][static_cast<std::size_t>(i)] = static_cast<std::int8_t>((a * 64) / 64 - 64);
        ++a;
    }
    // 2: Saw up
    for (i = 0; i < 256; ++i) {
        tables[2][static_cast<std::size_t>(i)] = static_cast<std::int8_t>(i / 2 - 64);
    }
    // 3: Saw down
    for (i = 0; i < 256; ++i) {
        tables[3][static_cast<std::size_t>(i)] = static_cast<std::int8_t>(64 - i / 2);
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
        tables[5][static_cast<std::size_t>(i)] = static_cast<std::int8_t>(static_cast<std::int8_t>(r) / 2);
    }
}

bool decode_pixtone_parameter(std::span<const std::uint8_t> bytes, PixToneParameter& out) {
    if (bytes.size() < kPixToneParamBytes) {
        return false;
    }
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
    return true;
}

std::vector<std::uint8_t> synthesize_pixtone(std::span<const PixToneParameter> layers) {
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

    std::array<std::array<std::int8_t, 256>, 6> tables{};
    build_pixtone_wave_tables(tables);

    std::vector<std::uint8_t> mixed(static_cast<std::size_t>(max_size), 0x80);
    for (const auto& layer : layers) {
        const auto part = synthesize_layer(layer, tables);
        const std::size_t count = std::min(part.size(), mixed.size());
        for (std::size_t i = 0; i < count; ++i) {
            const int sum = (static_cast<int>(part[i]) - 256) + static_cast<int>(mixed[i]);
            if (sum < -127) {
                mixed[i] = 0;
            } else if (sum > 127) {
                mixed[i] = 0xFF;
            } else {
                mixed[i] = static_cast<std::uint8_t>(static_cast<int>(part[i]) - 128 + static_cast<int>(mixed[i]));
            }
        }
    }
    return mixed;
}

std::span<const PixToneTableEntry> pixtone_sfx_table() {
    return kPixToneEntries;
}

bool load_all_pixtone_from_exe(const formats::PeResourceArchive& pe,
                               std::unordered_map<int, std::vector<std::uint8_t>>& out_pcm) {
    out_pcm.clear();
    for (const auto& entry : kPixToneEntries) {
        const std::size_t total_bytes = static_cast<std::size_t>(entry.layer_count) * kPixToneParamBytes;
        const auto raw = pe.read_virtual_range(entry.va, static_cast<std::uint32_t>(total_bytes));
        if (raw.size() < total_bytes) {
            return false;
        }
        std::vector<PixToneParameter> layers(static_cast<std::size_t>(entry.layer_count));
        for (int i = 0; i < entry.layer_count; ++i) {
            const std::size_t off = static_cast<std::size_t>(i) * kPixToneParamBytes;
            if (!decode_pixtone_parameter(std::span<const std::uint8_t>(raw).subspan(off, kPixToneParamBytes),
                                          layers[static_cast<std::size_t>(i)])) {
                return false;
            }
        }
        auto pcm = synthesize_pixtone(layers);
        if (pcm.empty()) {
            return false;
        }
        out_pcm[entry.sfx_id] = std::move(pcm);
    }
    return true;
}

} // namespace cs::audio
