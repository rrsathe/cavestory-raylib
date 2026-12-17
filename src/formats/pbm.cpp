#include "formats/pbm.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <string_view>

namespace cs::formats {
namespace {

constexpr std::string_view kPixelFooter = "(C)Pixel";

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

std::int32_t read_i32(const std::uint8_t* p) noexcept {
    return static_cast<std::int32_t>(read_u32(p));
}

} // namespace

bool load_pbm(const std::filesystem::path& path,
              PbmImage& out,
              bool apply_colorkey,
              bool require_footer) {
    out = PbmImage{};

    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) {
        return false;
    }

    const std::streamsize file_size_s = file.tellg();
    if (file_size_s < 54) {
        return false;
    }
    const std::size_t file_size = static_cast<std::size_t>(file_size_s);
    std::vector<std::uint8_t> buf(file_size);
    file.seekg(0, std::ios::beg);
    if (!file.read(reinterpret_cast<char*>(buf.data()), file_size_s)) {
        return false;
    }

    if (file_size >= kPixelFooter.size()) {
        const char* tail = reinterpret_cast<const char*>(buf.data() + file_size - kPixelFooter.size());
        out.has_pixel_footer = std::string_view(tail, kPixelFooter.size()) == kPixelFooter;
    }
    if (require_footer && !out.has_pixel_footer) {
        return false;
    }

    // BITMAPFILEHEADER (14 bytes): "BM"
    if (buf[0] != 'B' || buf[1] != 'M') {
        return false;
    }
    const std::uint32_t pixel_offset = read_u32(buf.data() + 10);

    // BITMAPINFOHEADER (>= 40 bytes)
    const std::uint32_t dib_size = read_u32(buf.data() + 14);
    if (dib_size < 40 || 14u + dib_size > file_size) {
        return false;
    }

    const std::int32_t raw_w = read_i32(buf.data() + 18);
    const std::int32_t raw_h = read_i32(buf.data() + 22);
    const std::uint16_t planes = read_u16(buf.data() + 26);
    const std::uint16_t bpp = read_u16(buf.data() + 28);
    const std::uint32_t compression = read_u32(buf.data() + 30);
    const std::uint32_t colors_used = read_u32(buf.data() + 46);

    if (raw_w <= 0 || raw_h == 0 || planes != 1 || compression != 0) {
        return false;
    }
    if (bpp != 1 && bpp != 4 && bpp != 8 && bpp != 24) {
        return false;
    }

    const bool top_down = raw_h < 0;
    const int width = raw_w;
    const int height = top_down ? -raw_h : raw_h;

    std::array<std::uint8_t, 256 * 4> palette{};
    if (bpp <= 8) {
        const std::size_t max_colors = std::size_t{1} << bpp;
        const std::size_t palette_count = (colors_used != 0 && colors_used <= max_colors)
                                              ? static_cast<std::size_t>(colors_used)
                                              : max_colors;
        const std::size_t palette_offset = 14u + dib_size;
        if (palette_offset + palette_count * 4u > file_size) {
            return false;
        }
        for (std::size_t i = 0; i < palette_count; ++i) {
            const std::uint8_t* entry = buf.data() + palette_offset + i * 4u;
            // BMP palette entries are B, G, R, Reserved
            palette[i * 4u + 0u] = entry[2];
            palette[i * 4u + 1u] = entry[1];
            palette[i * 4u + 2u] = entry[0];
            palette[i * 4u + 3u] = 255;
        }
    }

    const std::size_t row_stride = ((static_cast<std::size_t>(width) * bpp + 31u) / 32u) * 4u;
    const std::size_t usable_size = out.has_pixel_footer ? (file_size - kPixelFooter.size()) : file_size;
    if (pixel_offset > usable_size || row_stride * static_cast<std::size_t>(height) > usable_size - pixel_offset) {
        return false;
    }

    out.width = width;
    out.height = height;
    out.bits_per_pixel = bpp;
    out.rgba.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u);

    for (int y = 0; y < height; ++y) {
        const int src_row = top_down ? y : (height - 1 - y);
        const std::uint8_t* src = buf.data() + pixel_offset + static_cast<std::size_t>(src_row) * row_stride;
        std::uint8_t* dst = out.rgba.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(width) * 4u;

        for (int x = 0; x < width; ++x) {
            std::uint8_t r = 0;
            std::uint8_t g = 0;
            std::uint8_t b = 0;

            if (bpp == 24) {
                const std::size_t off = static_cast<std::size_t>(x) * 3u;
                b = src[off + 0];
                g = src[off + 1];
                r = src[off + 2];
            } else {
                std::size_t idx = 0;
                if (bpp == 8) {
                    idx = src[x];
                } else if (bpp == 4) {
                    const std::uint8_t byte_val = src[x / 2];
                    idx = (x % 2 == 0) ? ((byte_val >> 4) & 0x0Fu) : (byte_val & 0x0Fu);
                } else { // bpp == 1
                    const std::uint8_t byte_val = src[x / 8];
                    idx = (byte_val >> (7 - (x % 8))) & 0x01u;
                }
                r = palette[idx * 4u + 0u];
                g = palette[idx * 4u + 1u];
                b = palette[idx * 4u + 2u];
            }

            const std::uint8_t a = (apply_colorkey && r == 0 && g == 0 && b == 0) ? 0u : 255u;
            dst[x * 4 + 0] = r;
            dst[x * 4 + 1] = g;
            dst[x * 4 + 2] = b;
            dst[x * 4 + 3] = a;
        }
    }

    return true;
}

} // namespace cs::formats
