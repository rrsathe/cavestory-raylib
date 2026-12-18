#include "audio/organya.hpp"
#include "audio/pixtone.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <vector>

#define CHECK(cond)                                                       \
  do {                                                                    \
    if (!(cond)) {                                                        \
      std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << ": " #cond \
                << '\n';                                                  \
      return 1;                                                           \
    }                                                                     \
  } while (false)

int main() {
  const std::filesystem::path audio_dir =
      std::filesystem::path(CAVESTORY_TEST_ASSETS_DIR) / "audio";

  // 1. Built-in PixTone synthesis (86 unique SFX IDs including drums 150..155)
  const auto sfx = cs::audio::synthesize_all_builtin_pixtone();
  CHECK(sfx.size() == 86);
  for (int id : {1, 15, 18, 32, 150, 155}) {
    const auto it = sfx.find(id);
    CHECK(it != sfx.end() && !it->second.empty());
    const auto [mn, mx] =
        std::minmax_element(it->second.begin(), it->second.end());
    CHECK(*mn != *mx);
  }

  // 2. Organya synthesis from assets/audio/wave100.bin + assets/audio/org/*.org
  cs::audio::OrganyaSynth org;
  CHECK(org.init(audio_dir, sfx));

  for (int track : {21, 24}) {  // ACCESS, Curly (Title)
    CHECK(org.load_track(track));
    std::vector<std::int16_t> pcm(cs::audio::kOrganyaSampleRate * 2, 0);
    org.render_pcm(pcm, cs::audio::kOrganyaSampleRate);
    int peak = 0;
    for (std::int16_t s : pcm) {
      peak = std::max(peak, std::abs(static_cast<int>(s)));
    }
    CHECK(peak >= 100);
  }

  // 3. Fadeout (<FMU) reaches 0 volume
  org.set_fadeout();
  std::vector<std::int16_t> pcm(cs::audio::kOrganyaSampleRate * 2, 0);
  for (int sec = 0; sec < 10; ++sec) {
    org.render_pcm(pcm, cs::audio::kOrganyaSampleRate);
  }
  CHECK(org.master_volume() == 0);

  std::cout << "test_audio: PASSED\n";
  return 0;
}
