#include "core/paths.hpp"

#include <array>
#include <system_error>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace cs::core {
namespace {

bool is_valid_assets_root(const std::filesystem::path& candidate) {
  std::error_code ec;
  return std::filesystem::is_directory(candidate / "data", ec) &&
         std::filesystem::is_directory(candidate / "audio", ec);
}

}  // namespace

std::filesystem::path executable_dir() {
#ifdef _WIN32
  std::array<wchar_t, 4096> buf{};
  const DWORD len =
      GetModuleFileNameW(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
  if (len > 0 && len < buf.size()) {
    return std::filesystem::path(buf.data(), buf.data() + len).parent_path();
  }
#else
  std::error_code ec;
  const auto exe = std::filesystem::read_symlink("/proc/self/exe", ec);
  if (!ec && !exe.empty()) {
    return exe.parent_path();
  }
#endif
  std::error_code ec;
  return std::filesystem::current_path(ec);
}

RuntimePaths resolve_runtime_paths(
    const std::filesystem::path& data_dir_override,
    const std::filesystem::path& audio_dir_override,
    const std::filesystem::path& config_override,
    const std::filesystem::path& save_dir_override) {
  RuntimePaths out;
  out.exe_dir = executable_dir();

  std::error_code ec;
  const std::filesystem::path cwd = std::filesystem::current_path(ec);

  const std::array<std::filesystem::path, 4> candidates = {{
      out.exe_dir / "assets",
      cwd / "assets",
      out.exe_dir / ".." / "assets",
      out.exe_dir / ".." / ".." / "assets",
  }};
  for (const auto& c : candidates) {
    if (is_valid_assets_root(c)) {
      out.assets_dir = std::filesystem::weakly_canonical(c, ec);
      if (ec) {
        out.assets_dir = c;
      }
      break;
    }
  }
  if (out.assets_dir.empty()) {
    out.assets_dir = out.exe_dir / "assets";
  }

  out.data_dir =
      data_dir_override.empty() ? (out.assets_dir / "data") : data_dir_override;
  if (!audio_dir_override.empty()) {
    out.audio_dir = audio_dir_override;
  } else if (!data_dir_override.empty() &&
             std::filesystem::is_directory(
                 data_dir_override.parent_path() / "audio", ec)) {
    out.audio_dir = data_dir_override.parent_path() / "audio";
  } else {
    out.audio_dir = out.assets_dir / "audio";
  }

  out.config_path =
      config_override.empty() ? (out.exe_dir / "Config.dat") : config_override;
  out.save_dir =
      save_dir_override.empty() ? (out.exe_dir / "saves") : save_dir_override;
  return out;
}

}  // namespace cs::core
