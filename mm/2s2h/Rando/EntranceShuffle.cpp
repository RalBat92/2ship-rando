#include "EntranceShuffle.h"
#include "Rando/Rando.h"
#include "2s2h/GameInteractor/GameInteractor.h"
#include "2s2h/ShipUtils.h"

#include <numeric>
#include <spdlog/spdlog.h>

extern "C" {
#include "variables.h"
#include "z64scene.h"
}

namespace Rando {

namespace EntranceShuffle {

struct InteriorDoor {
    s32 inside;  // Entrance used when going in through the door
    s32 outside; // Entrance used when leaving the interior through that door
    const char* name;
};

// Single-door interiors whose exits take the player back out the same door. Left out for now: grottos (they return
// through a saved respawn point), the Milk Bar (the bouncer's kick-out isn't redirected), the Clock Tower interior,
// and interiors with scripted entries or exits (Sakon's Hideout, Deku King's Chamber, spider houses, shrines,
// Pirates' Fortress, Astral Observatory, the Curiosity Shop back room).
// clang-format off
static const InteriorDoor sInteriorDoors[] = {
    { ENTRANCE(BOMB_SHOP, 0),               ENTRANCE(WEST_CLOCK_TOWN, 6),          "Bomb Shop" },
    { ENTRANCE(TREASURE_CHEST_SHOP, 0),     ENTRANCE(EAST_CLOCK_TOWN, 4),          "Treasure Chest Shop" },
    { ENTRANCE(HONEY_AND_DARLINGS_SHOP, 0), ENTRANCE(EAST_CLOCK_TOWN, 6),          "Honey & Darling's Shop" },
    { ENTRANCE(MAYORS_RESIDENCE, 0),        ENTRANCE(EAST_CLOCK_TOWN, 7),          "Mayor's Residence" },
    { ENTRANCE(TOWN_SHOOTING_GALLERY, 0),   ENTRANCE(EAST_CLOCK_TOWN, 8),          "Town Shooting Gallery" },
    { ENTRANCE(STOCK_POT_INN, 0),           ENTRANCE(EAST_CLOCK_TOWN, 9),          "Stock Pot Inn (Front)" },
    { ENTRANCE(STOCK_POT_INN, 1),           ENTRANCE(EAST_CLOCK_TOWN, 10),         "Stock Pot Inn (Upper)" },
    { ENTRANCE(SWORDMANS_SCHOOL, 0),        ENTRANCE(WEST_CLOCK_TOWN, 3),          "Swordsman's School" },
    { ENTRANCE(CURIOSITY_SHOP, 0),          ENTRANCE(WEST_CLOCK_TOWN, 4),          "Curiosity Shop" },
    { ENTRANCE(TRADING_POST, 0),            ENTRANCE(WEST_CLOCK_TOWN, 5),          "Trading Post" },
    { ENTRANCE(POST_OFFICE, 0),             ENTRANCE(WEST_CLOCK_TOWN, 7),          "Post Office" },
    { ENTRANCE(LOTTERY_SHOP, 0),            ENTRANCE(WEST_CLOCK_TOWN, 8),          "Lottery Shop" },
    { ENTRANCE(DEKU_SCRUB_PLAYGROUND, 0),   ENTRANCE(NORTH_CLOCK_TOWN, 4),         "Deku Scrub Playground" },
    { ENTRANCE(FAIRY_FOUNTAIN, 0),          ENTRANCE(NORTH_CLOCK_TOWN, 3),         "Clock Town Great Fairy Fountain" },
    { ENTRANCE(FAIRY_FOUNTAIN, 1),          ENTRANCE(WOODFALL, 2),                 "Woodfall Great Fairy Fountain" },
    { ENTRANCE(FAIRY_FOUNTAIN, 2),          ENTRANCE(SNOWHEAD, 2),                 "Snowhead Great Fairy Fountain" },
    { ENTRANCE(FAIRY_FOUNTAIN, 3),          ENTRANCE(ZORA_CAPE, 5),                "Great Bay Great Fairy Fountain" },
    { ENTRANCE(FAIRY_FOUNTAIN, 4),          ENTRANCE(IKANA_CANYON, 11),            "Ikana Great Fairy Fountain" },
    { ENTRANCE(CUCCO_SHACK, 0),             ENTRANCE(ROMANI_RANCH, 4),             "Cucco Shack" },
    { ENTRANCE(DOGGY_RACETRACK, 0),         ENTRANCE(ROMANI_RANCH, 5),             "Doggy Racetrack" },
    { ENTRANCE(RANCH_HOUSE, 0),             ENTRANCE(ROMANI_RANCH, 2),             "Ranch Barn" },
    { ENTRANCE(RANCH_HOUSE, 1),             ENTRANCE(ROMANI_RANCH, 3),             "Ranch House" },
    { ENTRANCE(SWAMP_SHOOTING_GALLERY, 0),  ENTRANCE(ROAD_TO_SOUTHERN_SWAMP, 2),   "Swamp Shooting Gallery" },
    { ENTRANCE(MAGIC_HAGS_POTION_SHOP, 0),  ENTRANCE(SOUTHERN_SWAMP_POISONED, 5),  "Magic Hags' Potion Shop" },
    { ENTRANCE(TOURIST_INFORMATION, 0),     ENTRANCE(SOUTHERN_SWAMP_POISONED, 1),  "Tourist Information" },
    { ENTRANCE(MOUNTAIN_SMITHY, 0),         ENTRANCE(MOUNTAIN_VILLAGE_WINTER, 1),  "Mountain Smithy" },
    { ENTRANCE(GORON_GRAVERYARD, 0),        ENTRANCE(MOUNTAIN_VILLAGE_WINTER, 3),  "Goron Graveyard" },
    { ENTRANCE(GORON_SHRINE, 0),            ENTRANCE(GORON_VILLAGE_WINTER, 2),     "Goron Shrine" },
    { ENTRANCE(GORON_SHOP, 0),              ENTRANCE(GORON_SHRINE, 1),             "Goron Shop" },
    { ENTRANCE(FISHERMANS_HUT, 0),          ENTRANCE(GREAT_BAY_COAST, 4),          "Fisherman's Hut" },
    { ENTRANCE(MARINE_RESEARCH_LAB, 0),     ENTRANCE(GREAT_BAY_COAST, 7),          "Marine Research Lab" },
    { ENTRANCE(ZORA_HALL_ROOMS, 0),         ENTRANCE(ZORA_HALL, 6),                "Mikau's Room" },
    { ENTRANCE(ZORA_HALL_ROOMS, 1),         ENTRANCE(ZORA_HALL, 5),                "Japas' Room" },
    { ENTRANCE(ZORA_HALL_ROOMS, 2),         ENTRANCE(ZORA_HALL, 3),                "Lulu's Room" },
    { ENTRANCE(ZORA_HALL_ROOMS, 3),         ENTRANCE(ZORA_HALL, 4),                "Evan's Room" },
    { ENTRANCE(ZORA_HALL_ROOMS, 5),         ENTRANCE(ZORA_HALL, 2),                "Zora Shop" },
    { ENTRANCE(GHOST_HUT, 0),               ENTRANCE(IKANA_CANYON, 1),             "Ghost Hut" },
    { ENTRANCE(MUSIC_BOX_HOUSE, 0),         ENTRANCE(IKANA_CANYON, 2),             "Music Box House" },
};
// clang-format on

static_assert(ARRAY_COUNT(sInteriorDoors) * 2 <= RANDO_ENTRANCE_OVERRIDES_MAX, "Entrance table too small");

static RandoSaveInfo& Save() {
    return gSaveContext.save.shipSaveInfo.rando;
}

static void AddOverride(s32 from, s32 to) {
    auto& save = Save();
    save.entranceOverrides[save.entranceOverrideCount][0] = from;
    save.entranceOverrides[save.entranceOverrideCount][1] = to;
    save.entranceOverrideCount++;
}

static const char* DoorName(s32 entrance) {
    for (const InteriorDoor& door : sInteriorDoors) {
        if (door.inside == entrance || door.outside == entrance) {
            return door.name;
        }
    }
    return "Unknown";
}

void Shuffle() {
    auto& save = Save();
    save.entranceOverrideCount = 0;

    if (!RANDO_SAVE_OPTIONS[RO_SHUFFLE_INTERIOR_ENTRANCES]) {
        return;
    }

    const size_t count = ARRAY_COUNT(sInteriorDoors);
    std::vector<size_t> destination(count);
    std::iota(destination.begin(), destination.end(), 0);
    for (size_t i = count - 1; i > 0; i--) {
        std::swap(destination[i], destination[Ship_Random(0, i + 1)]);
    }

    // Door A leads into interior B, and leaving B puts the player back outside door A.
    for (size_t a = 0; a < count; a++) {
        const InteriorDoor& door = sInteriorDoors[a];
        const InteriorDoor& interior = sInteriorDoors[destination[a]];
        AddOverride(door.inside, interior.inside);
        AddOverride(interior.outside, door.outside);
    }
}

s32 GetOverride(s32 entrance) {
    if (!IS_RANDO) {
        return entrance;
    }
    auto& save = Save();
    for (u8 i = 0; i < save.entranceOverrideCount; i++) {
        if (save.entranceOverrides[i][0] == entrance) {
            return save.entranceOverrides[i][1];
        }
    }
    return entrance;
}

bool IsShuffled(s32 entrance) {
    return GetOverride(entrance) != entrance;
}

void WriteToSpoiler(nlohmann::json& spoiler) {
    auto& save = Save();
    spoiler["entrances"] = nlohmann::json::array();
    for (u8 i = 0; i < save.entranceOverrideCount; i++) {
        s32 from = save.entranceOverrides[i][0];
        s32 to = save.entranceOverrides[i][1];
        bool goingIn = false;
        for (const InteriorDoor& door : sInteriorDoors) {
            goingIn |= door.inside == from;
        }
        std::string label = goingIn ? std::string(DoorName(from)) + " door -> " + DoorName(to)
                                    : std::string("Leaving ") + DoorName(from) + " -> outside " + DoorName(to);
        spoiler["entrances"].push_back({ { "from", from }, { "to", to }, { "label", label } });
    }
}

void ReadFromSpoiler(const nlohmann::json& spoiler) {
    auto& save = Save();
    save.entranceOverrideCount = 0;
    if (!spoiler.contains("entrances")) {
        return;
    }
    for (const auto& entry : spoiler["entrances"]) {
        if (save.entranceOverrideCount >= RANDO_ENTRANCE_OVERRIDES_MAX) {
            SPDLOG_ERROR("Too many entrances in spoiler");
            break;
        }
        AddOverride(entry.at("from").get<s32>(), entry.at("to").get<s32>());
    }
}

void OnFileLoad() {
    COND_VB_SHOULD(VB_SET_NEXT_ENTRANCE, IS_RANDO && Save().entranceOverrideCount > 0, {
        u16* nextEntrance = va_arg(args, u16*);
        s32 override = GetOverride(*nextEntrance);
        if (override != *nextEntrance) {
            SPDLOG_INFO("[EntranceShuffle] 0x{:04X} -> 0x{:04X}", *nextEntrance, override);
            *nextEntrance = override;
        }
    });
}

} // namespace EntranceShuffle

} // namespace Rando
