#ifndef RANDO_ENTRANCE_SHUFFLE_H
#define RANDO_ENTRANCE_SHUFFLE_H

#include <nlohmann/json.hpp>

extern "C" {
#include "ultra64.h"
}

namespace Rando {

namespace EntranceShuffle {

// Fills the save's entrance table from the current options (empty when every entrance shuffle is off).
void Shuffle();
// Returns where an exit that normally leads to `entrance` goes in this seed.
s32 GetOverride(s32 entrance);
bool IsShuffled(s32 entrance);

// Grottos: holes go through the table, but climbing out returns to the hole through the respawn point.
bool IsGrottoShuffled();
// True for the GROTTOS entrances the logic uses for shuffled grottos.
bool IsShuffledGrotto(s32 entrance);

// True for the entrances the Song of Soaring warps to.
bool IsOwlWarpEntrance(s32 entrance);
// The hole that leads into `grotto` in this seed.
s32 GetGrottoHole(s32 grotto);
// The logic's entrance for a shared grotto room (GROTTOS 4 and 10), from the hole's respawn data.
s32 GetGrottoFromRoom(s32 room, s8 data);

void WriteToSpoiler(nlohmann::json& spoiler);
void ReadFromSpoiler(const nlohmann::json& spoiler);

void OnFileLoad();

} // namespace EntranceShuffle

} // namespace Rando

#endif
