#pragma once
// Pioneer Engine - the town set's catalogue (9.28): every civilian building
// the generator can lay out, its footprint, the regions it belongs to and what
// it is for. Lot kinds from Map::kTownLot index this list, so new pieces go at
// the end. The ids are the neutral building types of the rules
// (tests/test_content.cpp checks each against the rules' footprint).

#include <cstdint>
#include <vector>

namespace pioneer {

// Regional styles: each settlement is built in one.
enum TownStyleBit : uint8_t {
  kStyleWest = 1,      // plaster, brick and half-timber under tiles and slate
  kStyleEast = 2,      // painted plaster and log houses under tin
  kStyleTimber = 4,    // log villages in the forests and the snow
  kStyleSouth = 8,     // whitewash and mud brick, flat roofs, courtyards
  kStyleTropical = 16, // stilts, thatch, verandas
  kStyleCity = 32,     // the ruined city's blocks
  kStyleAll = 63,
};

enum class TownRole : uint8_t {
  Terrace,    // narrow houses built wall to wall along a street
  TownHouse,  // two-tile town houses, wall to wall or alone
  Shop,       // shops (on a terrace)
  Cottage,    // detached village houses with gardens
  Farmhouse,
  Public,     // police, post office, library, bank, cinema, hotel, fire station
  School,     // has a playing field
  Hospital,   // and orphanages: big buildings with grounds
  Church,     // with a churchyard
  Chapel,     // a cemetery's chapel
  Park,       // bandstands and garden pavilions
  Estate,     // manors and what goes with them
  Sports,     // clubhouses and stands
  Industry,
  Farm,       // barns, sheds, sties
  Ruin,
};

struct TownPiece {
  const char* id;      // the neutral building type ("neutral_flats")
  uint8_t w, h;        // footprint in tiles: w along the street, h back from it
  uint8_t styles;      // TownStyleBit mask
  TownRole role;
  uint8_t weight = 10; // how often it is picked among its kind
};

const std::vector<TownPiece>& townPieces();
// The index of a piece by id, or -1.
int townPieceIndex(const char* id);

}  // namespace pioneer
