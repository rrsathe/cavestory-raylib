#include "formats/tsc.hpp"

#include <array>
#include <fstream>

namespace cs::formats {
namespace {

// Verified 90-opcode table from TextScriptProc (0x422510).
constexpr std::array<TscOpcodeInfo, 90> kTscOpcodes = {{
    {"AE+", 0}, {"AM+", 2}, {"AM-", 1}, {"AMJ", 2}, {"ANP", 3}, {"BOA", 1},
    {"BSL", 1}, {"CAT", 0}, {"CIL", 0}, {"CLO", 0}, {"CLR", 0}, {"CMP", 3},
    {"CMU", 1}, {"CNP", 3}, {"CPS", 0}, {"CRE", 0}, {"CSS", 0}, {"DNA", 1},
    {"DNP", 1}, {"ECJ", 2}, {"END", 0}, {"EQ+", 1}, {"EQ-", 1}, {"ESC", 1},
    {"EVE", 1}, {"FAC", 1}, {"FAI", 1}, {"FAO", 1}, {"FL+", 1}, {"FL-", 1},
    {"FLA", 0}, {"FLJ", 2}, {"FMU", 0}, {"FOB", 2}, {"FOM", 1}, {"FON", 2},
    {"FRE", 0}, {"GIT", 1}, {"HMC", 0}, {"INI", 0}, {"INP", 3}, {"IT+", 1},
    {"IT-", 1}, {"ITJ", 2}, {"KEY", 0}, {"LDP", 1}, {"LI+", 1}, {"ML+", 1},
    {"MLP", 0}, {"MM0", 0}, {"MNA", 0}, {"MNP", 4}, {"MOV", 2}, {"MP+", 1},
    {"MPJ", 1}, {"MS2", 0}, {"MS3", 0}, {"MSG", 0}, {"MYB", 1}, {"MYD", 1},
    {"NCJ", 2}, {"NOD", 0}, {"NUM", 1}, {"PRI", 0}, {"PS+", 2}, {"QUA", 1},
    {"RMU", 0}, {"SAT", 0}, {"SK+", 1}, {"SK-", 1}, {"SKJ", 2}, {"SLP", 1},
    {"SMC", 0}, {"SMP", 2}, {"SNP", 4}, {"SOU", 1}, {"SPS", 0}, {"SSS", 1},
    {"STC", 0}, {"SVP", 0}, {"TAM", 3}, {"TRA", 4}, {"TUR", 0}, {"UNI", 1},
    {"UNJ", 2}, {"WAI", 1}, {"WAS", 0}, {"YNJ", 1}, {"ZAM", 0}, {"SIL", 1},
}};

bool read_and_decrypt(const std::filesystem::path& path, std::string& out_text) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) {
        return false;
    }
    const std::streamsize size_s = file.tellg();
    if (size_s < 0) {
        return false;
    }
    std::vector<std::uint8_t> buf(static_cast<std::size_t>(size_s));
    file.seekg(0, std::ios::beg);
    if (size_s > 0 && !file.read(reinterpret_cast<char*>(buf.data()), size_s)) {
        return false;
    }
    decrypt_tsc_inplace(buf);
    out_text.assign(reinterpret_cast<const char*>(buf.data()), buf.size());
    return true;
}

void parse_tsc_events(TscScript& script) {
    script.events.clear();
    const std::string& text = script.text;
    const std::size_t len = text.size();

    std::size_t i = 0;
    while (i < len) {
        if (text[i] == '#' && i + 5 <= len) {
            const int ev_id = parse_tsc_number(std::string_view(text).substr(i + 1, 4));
            const std::size_t ev_start = i;
            std::size_t pos = i + 5;
            while (pos < len && (text[pos] == '\r' || text[pos] == '\n')) {
                ++pos;
            }
            const std::size_t body_start = pos;
            while (pos < len) {
                if (text[pos] == '#' && (pos == 0 || text[pos - 1] == '\n' || text[pos - 1] == '\r')) {
                    break;
                }
                ++pos;
            }

            TscEvent ev;
            ev.id = ev_id;
            ev.offset = ev_start;
            ev.body = text.substr(body_start, pos - body_start);

            // Scan <XXX commands inside this event body.
            std::size_t c = 0;
            while (c + 4 <= ev.body.size()) {
                if (ev.body[c] == '<') {
                    const std::string_view op_sv = std::string_view(ev.body).substr(c + 1, 3);
                    const auto info = find_tsc_opcode(op_sv);
                    if (info) {
                        TscCommand cmd;
                        cmd.code = std::string(info->code);
                        cmd.arg_count = info->arg_count;
                        std::size_t arg_pos = c + 4;
                        for (std::uint8_t a = 0; a < info->arg_count; ++a) {
                            if (arg_pos + 4 <= ev.body.size()) {
                                cmd.args[a] = parse_tsc_number(std::string_view(ev.body).substr(arg_pos, 4));
                                arg_pos += 4;
                            }
                            if (a + 1 < info->arg_count && arg_pos < ev.body.size() && ev.body[arg_pos] == ':') {
                                ++arg_pos;
                            }
                        }
                        ev.commands.push_back(std::move(cmd));
                        c = arg_pos;
                        continue;
                    }
                }
                ++c;
            }

            script.events.push_back(std::move(ev));
            i = pos;
            continue;
        }
        ++i;
    }
}

} // namespace

const TscEvent* TscScript::find_event(int id) const noexcept {
    for (const auto& ev : events) {
        if (ev.id == id) {
            return &ev;
        }
    }
    return nullptr;
}

void decrypt_tsc_inplace(std::vector<std::uint8_t>& buf) noexcept {
    if (buf.empty()) {
        return;
    }
    const std::size_t mid = buf.size() / 2u;
    const std::uint8_t raw_key = buf[mid];
    const std::uint8_t key = (raw_key == 0) ? 7u : raw_key;
    for (std::size_t i = 0; i < buf.size(); ++i) {
        if (i != mid) {
            buf[i] = static_cast<std::uint8_t>(buf[i] - key);
        }
    }
}

std::optional<TscOpcodeInfo> find_tsc_opcode(std::string_view code) noexcept {
    for (const auto& op : kTscOpcodes) {
        if (op.code == code) {
            return op;
        }
    }
    return std::nullopt;
}

int parse_tsc_number(std::string_view four_chars) noexcept {
    if (four_chars.size() < 4) {
        return 0;
    }
    return (static_cast<int>(four_chars[0]) - '0') * 1000 +
           (static_cast<int>(four_chars[1]) - '0') * 100 +
           (static_cast<int>(four_chars[2]) - '0') * 10 +
           (static_cast<int>(four_chars[3]) - '0');
}

bool load_tsc_file(const std::filesystem::path& path, TscScript& out) {
    out = TscScript{};
    if (!read_and_decrypt(path, out.text)) {
        return false;
    }
    parse_tsc_events(out);
    return true;
}

bool load_stage_tsc(const std::filesystem::path& data_dir,
                    const std::filesystem::path& stage_tsc_relpath,
                    TscScript& out) {
    out = TscScript{};
    std::string head_text;
    std::string stage_text;
    if (!read_and_decrypt(data_dir / "Head.tsc", head_text)) {
        return false;
    }
    if (!read_and_decrypt(data_dir / stage_tsc_relpath, stage_text)) {
        return false;
    }
    out.text = head_text + stage_text;
    parse_tsc_events(out);
    return true;
}

} // namespace cs::formats
