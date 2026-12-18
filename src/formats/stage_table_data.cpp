#include "formats/stage_data.hpp"

#include <array>
#include <string_view>

namespace cs::formats {
namespace {

struct StageTableRawEntry {
  std::string_view parts;
  std::string_view map;
  std::int32_t bk_type;
  std::string_view back;
  std::string_view npc;
  std::string_view boss;
  std::int8_t boss_no;
  std::string_view name;
};

constexpr std::array<StageTableRawEntry, kStageTableCount> kBuiltinStageTable =
    {{
        {"0", "0", 4, "bk0", "Guest", "0", 0, "Null"},
        {"Pens", "Pens1", 1, "BkBlue", "Guest", "0", 0, "Arthur's House"},
        {"Eggs", "Eggs", 1, "BkGreen", "Eggs1", "Ravil", 0, "Egg Corridor"},
        {"EggX", "EggX", 4, "bk0", "Eggs1", "0", 0, "Egg No. 00"},
        {"EggIn", "Egg6", 4, "bk0", "Eggs1", "0", 0, "Egg No. 06"},
        {"Store", "EggR", 4, "bk0", "Eggs1", "0", 0, "Egg Observation Room"},
        {"Weed", "Weed", 1, "BkBlue", "Weed", "0", 0, "Grasstown"},
        {"Barr", "Santa", 4, "bk0", "Weed", "0", 0, "Santa's House"},
        {"Barr", "Chako", 1, "BkBlue", "Guest", "0", 0, "Chaco's House"},
        {"Maze", "MazeI", 4, "bk0", "Maze", "0", 0, "Labyrinth I"},
        {"Sand", "Sand", 1, "BkGreen", "Sand", "Omg", 1, "Sand Zone"},
        {"Mimi", "Mimi", 1, "BkBlue", "Guest", "0", 0, "Mimiga Village"},
        {"Cave", "Cave", 4, "bk0", "Cemet", "0", 0, "First Cave"},
        {"Cave", "Start", 4, "bk0", "Cemet", "0", 0, "Start Point"},
        {"Mimi", "Barr", 4, "bk0", "Cemet", "Bllg", 0, "Shack"},
        {"Mimi", "Pool", 1, "BkBlue", "Guest", "0", 0, "Reservoir"},
        {"Mimi", "Cemet", 4, "bk0", "Cemet", "0", 0, "Graveyard"},
        {"Mimi", "Plant", 1, "BkGreen", "Plant", "0", 0, "Yamashita Farm"},
        {"Store", "Shelt", 4, "bk0", "Eggs1", "0", 0, "Shelter"},
        {"Pens", "Comu", 1, "BkBlue", "Guest", "0", 0, "Assembly Hall"},
        {"Mimi", "MiBox", 4, "bk0", "0", "0", 0, "Save Point"},
        {"Store", "EgEnd1", 4, "bk0", "0", "0", 0, "Side Room"},
        {"Store", "Cthu", 4, "bk0", "0", "0", 0, "Cthulhu's Abode"},
        {"EggIn", "Egg1", 4, "bk0", "Eggs1", "0", 0, "Egg No. 01"},
        {"Pens", "Pens2", 1, "BkBlue", "Guest", "0", 0, "Arthur's House"},
        {"Barr", "Malco", 1, "BkBlue", "Weed", "Bllg", 0, "Power Room"},
        {"Barr", "WeedS", 1, "BkBlue", "0", "0", 0, "Save Point"},
        {"Store", "WeedD", 1, "BkBlue", "0", "0", 0, "Execution Chamber"},
        {"Weed", "Frog", 2, "BkGreen", "Weed", "Frog", 2, "Gum"},
        {"Sand", "Curly", 4, "bk0", "Sand", "Curly", 0, "Sand Zone Residence"},
        {"Pens", "WeedB", 1, "BkBlue", "Ravil", "0", 0, "Grasstown Hut"},
        {"River", "Stream", 5, "BkBlue", "Stream", "IronH", 5, "Main Artery"},
        {"Pens", "CurlyS", 4, "bk0", "Sand", "Curly", 0, "Small Room"},
        {"Barr", "Jenka1", 4, "bk0", "Sand", "Bllg", 0, "Jenka's House"},
        {"Sand", "Dark", 1, "bkBlack", "Sand", "0", 0, "Deserted House"},
        {"Gard", "Gard", 1, "BkGard", "Toro", "Bllg", 0,
         "Sand Zone Storehouse"},
        {"Barr", "Jenka2", 4, "bk0", "Sand", "Bllg", 0, "Jenka's House"},
        {"Sand", "SandE", 1, "BkGreen", "Sand", "Bllg", 0, "Sand Zone"},
        {"Maze", "MazeH", 4, "bk0", "Maze", "0", 0, "Labyrinth H"},
        {"Maze", "MazeW", 1, "BkMaze", "Maze", "X", 3, "Labyrinth W"},
        {"Maze", "MazeO", 4, "bk0", "Guest", "0", 0, "Camp"},
        {"Maze", "MazeD", 4, "bk0", "Guest", "Dark", 0, "Clinic Ruins"},
        {"Store", "MazeA", 4, "bk0", "Maze", "0", 0, "Labyrinth Shop"},
        {"Maze", "MazeB", 1, "BkBlue", "Maze", "0", 0, "Labyrinth B"},
        {"Maze", "MazeS", 2, "BkGray", "Maze", "Bllg", 0, "Boulder Chamber"},
        {"Maze", "MazeM", 1, "BkRed", "Maze", "0", 0, "Labyrinth M"},
        {"Cave", "Drain", 3, "BkWater", "Cemet", "0", 0, "Dark Place"},
        {"Almond", "Almond", 3, "BkWater", "Cemet", "Almo1", 4, "Core"},
        {"River", "River", 2, "bkGreen", "Weed", "0", 0, "Waterway"},
        {"Eggs", "Eggs2", 1, "BkGreen", "Eggs2", "0", 0, "Egg Corridor?"},
        {"Store", "Cthu2", 4, "bk0", "Eggs1", "0", 0, "Cthulhu's Abode?"},
        {"Store", "EggR2", 4, "bk0", "Eggs1", "TwinD", 6,
         "Egg Observation Room?"},
        {"EggX", "EggX2", 4, "bk0", "Eggs1", "0", 0, "Egg No. 00"},
        {"Oside", "Oside", 6, "BkMoon", "Moon", "0", 0, "Outer Wall"},
        {"Store", "EgEnd2", 4, "bk0", "Eggs1", "0", 0, "Side Room"},
        {"Store", "Itoh", 2, "bkBlue", "Guest", "0", 0, "Storehouse"},
        {"Cent", "Cent", 1, "bkGreen", "Guest", "Cent", 0, "Plantation"},
        {"Jail", "Jail1", 4, "bk0", "Guest", "Cent", 0, "Jail No. 1"},
        {"Jail", "Momo", 4, "bk0", "Guest", "0", 0, "Hideout"},
        {"Jail", "lounge", 4, "bk0", "Guest", "0", 0, "Rest Area"},
        {"Store", "CentW", 4, "bk0", "Guest", "Cent", 0, "Teleporter"},
        {"Store", "Jail2", 4, "bk0", "Guest", "Cent", 0, "Jail No. 2"},
        {"White", "Blcny1", 7, "BkFog", "Ravil", "Heri", 0, "Balcony"},
        {"Jail", "Priso1", 4, "BkGray", "Red", "0", 0, "Final Cave"},
        {"White", "Ring1", 7, "BkFog", "Guest", "Miza", 0, "Throne Room"},
        {"White", "Ring2", 7, "BkFog", "Guest", "Dr", 0, "The King's Table"},
        {"Pens", "Prefa1", 4, "Bk0", "0", "0", 0, "Prefab Building"},
        {"Jail", "Priso2", 4, "BkGray", "Red", "0", 0, "Last Cave (Hidden)"},
        {"White", "Ring3", 4, "Bk0", "Miza", "Almo2", 7, "Black Space"},
        {"Pens", "Little", 2, "BkBlue", "Guest", "0", 0, "Little House"},
        {"White", "Blcny2", 7, "BkFog", "Ravil", "Heri", 0, "Balcony"},
        {"Fall", "Fall", 1, "BkFall", "Guest", "Heri", 0, "Fall"},
        {"White", "Kings", 4, "Bk0", "Kings", "0", 0, "u"},
        {"Pens", "Pixel", 1, "BkBlue", "Guest", "0", 0, "Waterway Cabin"},
        {"Maze", "e_Maze", 1, "BkMaze", "Guest", "Maze", 3, ""},
        {"Barr", "e_Jenk", 4, "bk0", "Sand", "Bllg", 0, ""},
        {"Barr", "e_Malc", 1, "BkBlue", "Weed", "Bllg", 0, ""},
        {"Mimi", "e_Ceme", 4, "bk0", "Plant", "0", 0, ""},
        {"Fall", "e_Sky", 1, "BkFall", "Guest", "Heri", 0, ""},
        {"Pens", "Prefa2", 4, "Bk0", "0", "0", 0, "Prefab House"},
        {"Hell", "Hell1", 2, "bkRed", "Hell", "0", 0, "Sacred Ground - B1"},
        {"Hell", "Hell2", 2, "bkRed", "Hell", "0", 0, "Sacred Ground - B2"},
        {"Hell", "Hell3", 1, "bkRed", "Hell", "Press", 8, "Sacred Ground - B3"},
        {"Cave", "Mapi", 2, "bk0", "Cemet", "0", 0, "Storage"},
        {"Hell", "Hell4", 4, "bk0", "Hell", "0", 0, "Passage?"},
        {"Hell", "Hell42", 4, "bk0", "Hell", "Press", 8, "Passage?"},
        {"Hell", "Statue", 1, "bkBlue", "0", "Cent", 0, "Statue Chamber"},
        {"Hell", "Ballo1", 2, "bkBlue", "Priest", "Ballos", 9, "Seal Chamber"},
        {"White", "Ostep", 7, "BkFog", "0", "0", 0, "Corridor"},
        {"Labo", "e_Labo", 4, "bk0", "Guest", "0", 0, ""},
        {"Cave", "Pole", 4, "bk0", "Guest", "0", 0, "Hermit Gunsmith"},
        {"0", "Island", 4, "bk0", "Island", "0", 0, ""},
        {"Hell", "Ballo2", 2, "bkBlue", "Priest", "Bllg", 9, "Seal Chamber"},
        {"White", "e_Blcn", 7, "BkFog", "Miza", "0", 9, ""},
        {"Oside", "Clock", 6, "BkMoon", "Moon", "0", 0, "Clock Room"},
    }};

}  // namespace

std::vector<StageTableEntry> builtin_stage_table() {
  std::vector<StageTableEntry> out;
  out.reserve(kBuiltinStageTable.size());
  for (const auto& raw : kBuiltinStageTable) {
    StageTableEntry e;
    e.parts = std::string(raw.parts);
    e.map = std::string(raw.map);
    e.bk_type = raw.bk_type;
    e.back = std::string(raw.back);
    e.npc = std::string(raw.npc);
    e.boss = std::string(raw.boss);
    e.boss_no = raw.boss_no;
    e.name = std::string(raw.name);
    out.push_back(std::move(e));
  }
  return out;
}

}  // namespace cs::formats
