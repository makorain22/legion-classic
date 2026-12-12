#pragma once
// Pioneer Engine - the models of 9.29's expansion: fortifications in fine voxels, props and vehicles, wrecks,
// railways and trains, bridges of every design, prisoner camps (expansion_*.cpp).
//
// Internal to the assets module.

#include "art_common.hpp"
#include "town_models.hpp"
#include "pioneer/assets/voxel.hpp"

namespace pioneer::art {

// --- Fortifications at 24 voxels a tile (expansion_fortifications.cpp) ---
VoxelModel makeGunPitFine(const FactionLook& look, int variant);   // 2 x 2 tiles: the anti-tank gun's pit
VoxelModel makeAtGunFine(const FactionLook& look);                 // its gun (the turret)
VoxelModel makeHowitzerPitFine(const FactionLook& look);           // 2 x 2
VoxelModel makeHowitzerFine(const FactionLook& look);
VoxelModel makeMgNestFine(const FactionLook& look);                // 1 x 1
VoxelModel makeMgFine(const FactionLook& look);
VoxelModel makeFlakPitFine(const FactionLook& look);               // 1 x 1
VoxelModel makeFlakGunFine(const FactionLook& look);
VoxelModel makeTrenchParapet(int mask);                            // 1 x 1, joined by neighbour mask

// --- Bridges of more designs (expansion_bridges.cpp): 2 steel girder, 3 pontoon, 4 Bailey, 5 stone viaduct,
// 6 steel viaduct (the two high ones kBridgeRaise voxels taller, their deck that much higher). Joined like the
// stone span (`mask`, `axis` as makeBridgeSpan).
constexpr int kBridgeRaise = 18;
VoxelModel makeBridgeDesign(int mask, int design, int axis);

// --- A prisoner camp (expansion_camps.cpp): huts, a guard tower, the gate, a cookhouse, as town models ---
void addCampModels(std::vector<TownModel>& v);

// --- Railway cars (expansion_trains.cpp): unit models, baked in the first look ---
void addTrainModels(BakeQueue& q, SpriteCatalog& cat);

// --- Props at 32 voxels a tile (expansion_props.cpp): vehicles, battle leftovers, stores, barriers ---
const std::vector<TownProp>& expansionProps();

}  // namespace pioneer::art
