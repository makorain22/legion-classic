#include "pioneer/map/town_catalog.hpp"

#include <cstring>

namespace pioneer {

const std::vector<TownPiece>& townPieces() {
  constexpr uint8_t W = kStyleWest, E = kStyleEast, T = kStyleTimber, S = kStyleSouth, P = kStyleTropical, C = kStyleCity;
  using R = TownRole;
  static const std::vector<TownPiece> list = {
      // West European town houses and shops (Map::kTownLot + 0..).
      {"neutral_narrow_plaster", 1, 2, W | C, R::Terrace, 12},
      {"neutral_narrow_brick", 1, 2, W | C, R::Terrace, 10},
      {"neutral_narrow_timber", 1, 2, W, R::Terrace, 9},
      {"neutral_narrow_pink", 1, 2, W | C, R::Terrace, 8},
      {"neutral_shop_bakery", 1, 2, W | E | C, R::Shop, 8},
      {"neutral_shop_butcher", 1, 2, W | E | C, R::Shop, 7},
      {"neutral_shop_tailor", 1, 2, W | C, R::Shop, 5},
      {"neutral_shop_pharmacy", 1, 2, W | E | C, R::Shop, 5},
      {"neutral_shop_books", 1, 2, W | C, R::Shop, 4},
      {"neutral_shop_barber", 1, 2, W | C, R::Shop, 4},
      {"neutral_shop_cobbler", 1, 2, W | E, R::Shop, 4},
      {"neutral_townhouse_ochre", 2, 2, W | C, R::TownHouse, 10},
      {"neutral_townhouse_brick", 2, 2, W | C, R::TownHouse, 10},
      {"neutral_townhouse_pink", 2, 2, W, R::TownHouse, 8},
      {"neutral_townhouse_shop", 2, 2, W | C, R::Shop, 8},
      {"neutral_townhouse_stone", 2, 2, W, R::TownHouse, 7},
      {"neutral_corner_house", 2, 2, W | C, R::TownHouse, 4},
      {"neutral_flats", 3, 2, W | C, R::TownHouse, 5},
      {"neutral_suburban_villa", 2, 2, W, R::Cottage, 6},
      {"neutral_cottage_brick", 2, 2, W, R::Cottage, 10},
      {"neutral_cottage_thatch", 2, 2, W, R::Cottage, 8},
      {"neutral_cottage_timber", 2, 2, W, R::Cottage, 8},
      {"neutral_farmhouse_brick", 3, 2, W, R::Farmhouse, 10},
      {"neutral_farmhouse_timber", 3, 2, W, R::Farmhouse, 10},
      {"neutral_grocer", 2, 2, W | E | C, R::Shop, 7},
      {"neutral_cafe", 2, 2, W | S | C, R::Shop, 7},
      {"neutral_ironmonger", 2, 2, W | C, R::Shop, 5},
      {"neutral_village_store", 2, 2, W | E | T | P, R::Shop, 6},
      {"neutral_hotel", 3, 2, W | C, R::Public, 5},
      {"neutral_bank", 2, 2, W | E | C, R::Public, 4},
      {"neutral_cinema", 3, 2, W | C, R::Public, 3},
      // Public buildings.
      {"neutral_police_station", 2, 2, W | E | C, R::Public, 5},
      {"neutral_post_office_civil", 2, 2, W | E | C, R::Public, 5},
      {"neutral_school_big", 4, 2, W | E | C, R::School, 10},
      {"neutral_orphanage", 3, 3, W | E, R::Hospital, 6},
      {"neutral_hospital", 4, 3, W | E | C, R::Hospital, 6},
      {"neutral_fire_station", 2, 2, W | E | C, R::Public, 4},
      {"neutral_library", 2, 2, W | C, R::Public, 3},
      {"neutral_chapel", 2, 2, W, R::Church, 8},
      {"neutral_basilica", 2, 4, W | C, R::Church, 8},
      {"neutral_mortuary_chapel", 1, 2, W | E, R::Chapel, 10},
      // Estates, parks and sports.
      {"neutral_bandstand", 2, 2, W | E | C, R::Park, 10},
      {"neutral_gatehouse", 1, 1, W | E, R::Estate, 10},
      {"neutral_chateau", 4, 3, W, R::Estate, 10},
      {"neutral_stables", 3, 1, W | E, R::Estate, 10},
      {"neutral_orangery", 3, 1, W, R::Estate, 10},
      {"neutral_greenhouse", 2, 1, W | E, R::Farm, 4},
      {"neutral_gazebo", 1, 1, W | E | S, R::Park, 10},
      {"neutral_clubhouse", 2, 1, W | E | C, R::Sports, 10},
      {"neutral_grandstand", 3, 1, W | E | C, R::Sports, 10},
      // Industry and trades.
      {"neutral_factory_hall", 4, 3, W | E | C, R::Industry, 8},
      {"neutral_chimney_stack", 1, 1, W | E | C, R::Industry, 0},
      {"neutral_sawmill", 3, 2, W | E | T, R::Industry, 8},
      {"neutral_brewery", 3, 3, W | E, R::Industry, 6},
      {"neutral_watermill", 2, 2, W | E, R::Industry, 0},
      {"neutral_smithy", 2, 2, W | E | T | S, R::Industry, 8},
      {"neutral_garage", 2, 2, W | E | S | C, R::Industry, 8},
      {"neutral_long_warehouse", 4, 2, W | E | C, R::Industry, 6},
      {"neutral_gasometer", 2, 2, W | E | C, R::Industry, 3},
      {"neutral_coal_shed", 2, 1, W | E | C, R::Industry, 4},
      {"neutral_goods_shed", 3, 2, W | E | C, R::Industry, 4},
      {"neutral_signal_box", 1, 1, W | E, R::Industry, 0},
      // Farm buildings.
      {"neutral_big_barn", 3, 2, W | E, R::Farm, 10},
      {"neutral_hay_barn", 2, 2, W | E | T, R::Farm, 8},
      {"neutral_cowshed", 3, 1, W | E, R::Farm, 8},
      {"neutral_pigsty", 2, 1, W | E | T, R::Farm, 7},
      {"neutral_granary", 2, 1, W, R::Farm, 5},
      {"neutral_dovecote", 1, 1, W | S, R::Farm, 3},
      {"neutral_cart_shed", 2, 1, W | E | T, R::Farm, 6},
      // Eastern Europe and the timber country.
      {"neutral_izba_painted", 2, 2, E | T, R::Cottage, 12},
      {"neutral_izba_big", 3, 2, E | T, R::Farmhouse, 8},
      {"neutral_wooden_church", 2, 3, E | T, R::Church, 10},
      {"neutral_kolkhoz_barn", 4, 2, E | T, R::Farm, 8},
      {"neutral_wooden_store", 2, 2, E | T, R::Shop, 8},
      {"neutral_townhouse_east", 2, 2, E, R::TownHouse, 12},
      {"neutral_merchant_house", 3, 2, E, R::TownHouse, 8},
      {"neutral_bathhouse", 1, 1, E | T, R::Farm, 5},
      // The Mediterranean and North Africa.
      {"neutral_courtyard_house", 3, 3, S, R::TownHouse, 8},
      {"neutral_whitewash_house", 2, 2, S, R::Cottage, 12},
      {"neutral_mosque", 3, 3, S, R::Church, 10},
      {"neutral_souk_shop", 1, 2, S, R::Shop, 10},
      {"neutral_colonial_office", 3, 2, S, R::Public, 6},
      {"neutral_olive_press", 2, 2, S, R::Farm, 6},
      {"neutral_caravanserai", 4, 3, S, R::Public, 3},
      // The tropics.
      {"neutral_bungalow", 2, 2, P, R::Cottage, 8},
      {"neutral_stilt_longhouse", 3, 2, P, R::Farmhouse, 8},
      {"neutral_copra_shed", 3, 1, P, R::Farm, 8},
      {"neutral_mission_church", 2, 3, P, R::Church, 10},
      {"neutral_plantation_house", 3, 3, P, R::Estate, 10},
      {"neutral_trading_post", 2, 2, P, R::Shop, 8},
      // The city.
      {"neutral_apartment_tall", 2, 2, C, R::TownHouse, 10},
      {"neutral_office_block", 3, 3, C, R::Public, 6},
      {"neutral_department_store", 3, 3, C, R::Public, 4},
      {"neutral_apartment_ruin", 2, 2, C, R::Ruin, 10},
      {"neutral_narrow_ruin", 1, 2, C, R::Ruin, 10},
      {"neutral_shop_ruin", 2, 2, C, R::Ruin, 8},
  };
  return list;
}

int townPieceIndex(const char* id) {
  const auto& l = townPieces();
  for (size_t i = 0; i < l.size(); ++i)
    if (std::strcmp(l[i].id, id) == 0) return static_cast<int>(i);
  return -1;
}

}  // namespace pioneer
