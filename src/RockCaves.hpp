#pragma once
#include "ResourceManager.hpp"
#include <memory>
#include <string>

namespace RockCaves {
// Stock animal shelters only. Leave the guest buildings, custom content
// and the two new cave sizes at their configured capacities.
inline int shelterCapacity(int id, int original) {
  if (id < 8100 || id > 8122) return original;
  // Stable, elephant house and giraffe house use a separate size scale.
  if (id == 8113 && original == 2) return 4;
  if (id >= 8114 && id <= 8119) {
    if (original == 3) return 6;
    if (original == 5) return 12;
  }
  return original == 4 ? 6 : original == 6 ? 12 : original;
}
struct Spec {
  int id;
  const char *key, *name;
  bool snowy, twin;
  int capacity() const { return twin ? 12 : 8; }
  int base() const { return snowy ? 8102 : 8100; }
  std::string file() const { return std::string("scenery/building/") + key + ".ai"; }
  std::string art() const { return std::string("objects/") + key + "/"; }
};
// Append only: research progress is saved by program index.
inline constexpr Spec caves[] = {
    {59020, "zrcave8", "Large Rock Cave", false, false},
    {59021, "zscave8", "Large Snowy Rock Cave", true, false},
    {59022, "zrcav12", "Extra Large Rock Cave", false, true},
    {59023, "zscav12", "Extra Large Snowy Rock Cave", true, true}};

inline const Spec *byId(int id) {
  return id >= 59020 && id <= 59023 ? &caves[id - 59020] : nullptr;
}

inline const Spec *byArt(const std::string &path) {
  if (path.compare(0, 9, "objects/z") != 0) return nullptr;
  for (const auto &c : caves)
    if (path.rfind(c.art(), 0) == 0) {
      auto leaf = path.substr(c.art().size());
      if (leaf.ends_with(".ani")) leaf.resize(leaf.size()-4);
      for (std::string dir : {"idle","se","sw","nw","ne"})
        if (leaf == dir || leaf == dir + "/" + dir) return &c;
    }
  return nullptr;
}

inline std::string definition(ResourceManager *rm, const Spec &c) {
  std::unique_ptr<IniReader> base(rm->getIniReader(
      c.snowy ? "scenery/other/rckcave2.ai" : "scenery/other/rckcave1.ai"));
  if (!base) return {};
  std::string text = "[Icon]\n";
  for (std::string dir : {"se","sw","nw","ne"})
    text += "Icon=" + c.art() + dir + "/" + dir + "\n";
  text += "[Member]\nshelters\n[Characteristics/Integers]\n";
  auto field = [&](const std::string &key, int value) {
    text += key + "=" + std::to_string(value) + "\n";
  };
  field("cPurchaseCost", c.twin ? 1500 : 1000);
  field("cNameID", c.id);
  field("cShelterPreference", c.base());
  field("cHelpID", c.id);
  field("cFootprintX", 6);
  field("cFootprintY", c.twin ? 4 : 6);
  field("cHeight", c.twin ? 5 : 4);
  field("cCapacity", c.capacity());
  for (auto key : {"chabitat", "clocation", "cshelter", "chideuser", "ctimeinside",
                   "cadultchange", "cchildchange", "cenergychange"})
    field(key, base->getInt("characteristics/integers", key, 0));
  text += "cSelectable=0\ncUseNumbersInName=0\ncUserStaysOutside=0\ncUserUsesExit=0\n"
          "[Animations]\nidle=idle\nused=idle\n[Satisfies]\nbuilding\nanimalrest\nanimalsex\n"
          "[slots]\nname=slot\n[slot]\n";
  for (int id : base->getIntList("slot", "id")) field("id", id);
  field("capacity", c.capacity());
  text += "slotpos=0\nslotpos=0\nfacing=0\n";
  // A single shared capacity, two independently reachable doorways.
  for (int x : c.twin ? std::vector<int>{-64,64} : std::vector<int>{0}) {
    field("entrpos", x);
    field("entrpos", c.twin ? 96 : 128);
  }
  field("exitpos", c.twin ? -64 : 0);
  field("exitpos", c.twin ? 96 : 128);
  return text;
}
} // namespace RockCaves
