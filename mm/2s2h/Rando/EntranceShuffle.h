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

void WriteToSpoiler(nlohmann::json& spoiler);
void ReadFromSpoiler(const nlohmann::json& spoiler);

void OnFileLoad();

} // namespace EntranceShuffle

} // namespace Rando

#endif
