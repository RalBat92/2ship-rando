#include "EntranceShuffle.h"
#include "Rando/Rando.h"
#include "2s2h/GameInteractor/GameInteractor.h"
#include "2s2h/ShipUtils.h"
#include "Rando/Logic/Logic.h"

#include <algorithm>
#include <map>
#include <numeric>
#include <set>
#include <spdlog/spdlog.h>

extern "C" {
#include "variables.h"
#include "z64scene.h"
#include "z64horse.h"
}

namespace Rando {

namespace EntranceShuffle {

struct InteriorDoor {
    s32 inside;  // Entrance used when going in through the door
    s32 outside; // Entrance used when leaving the interior through that door
    const char* name;
};

// Single-door interiors whose exits take the player back out the same door. More interiors (some with two doors) are in
// sSpecialInteriors below. Grottos return through a saved respawn point and have their own table.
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

// Termina Field's exits to the areas around it. Termina Field stays the hub, so every area stays reachable; only which
// area each exit leads to changes. `inside` is the area's entrance, `outside` the matching Termina Field entrance.
// clang-format off
static const InteriorDoor sFieldExits[] = {
    { ENTRANCE(WEST_CLOCK_TOWN, 0),          ENTRANCE(TERMINA_FIELD, 0), "West Clock Town" },
    { ENTRANCE(SOUTH_CLOCK_TOWN, 1),         ENTRANCE(TERMINA_FIELD, 6), "South Clock Town" },
    { ENTRANCE(EAST_CLOCK_TOWN, 0),          ENTRANCE(TERMINA_FIELD, 7), "East Clock Town" },
    { ENTRANCE(NORTH_CLOCK_TOWN, 0),         ENTRANCE(TERMINA_FIELD, 8), "North Clock Town" },
    { ENTRANCE(ROAD_TO_SOUTHERN_SWAMP, 0),   ENTRANCE(TERMINA_FIELD, 1), "Road to Southern Swamp" },
    { ENTRANCE(GREAT_BAY_COAST, 0),          ENTRANCE(TERMINA_FIELD, 2), "Great Bay Coast" },
    { ENTRANCE(PATH_TO_MOUNTAIN_VILLAGE, 0), ENTRANCE(TERMINA_FIELD, 3), "Path to Mountain Village" },
    { ENTRANCE(ROAD_TO_IKANA, 0),            ENTRANCE(TERMINA_FIELD, 4), "Road to Ikana" },
    { ENTRANCE(MILK_ROAD, 0),                ENTRANCE(TERMINA_FIELD, 5), "Milk Road" },
};
// clang-format on

// Connections between the areas beyond Termina Field. Each one leads from a parent area into a child area; `parent`
// is the entry whose child area holds this connection's way in, or -1 for areas next to Termina Field. `inside` is
// the child area's entrance and `outside` the parent area's entrance. Seasonal versions of these scenes (spring, the
// cleared swamp) are picked by the game after the transition, so the winter and poisoned entrances cover both.
struct AreaExit {
    s32 inside;
    s32 outside;
    s8 parent;
    const char* name;
};

// clang-format off
static const AreaExit sAreaExits[] = {
    /*  0 */ { ENTRANCE(SOUTHERN_SWAMP_POISONED, 0),      ENTRANCE(ROAD_TO_SOUTHERN_SWAMP, 1),       -1, "Southern Swamp" },
    /*  1 */ { ENTRANCE(DEKU_PALACE, 0),                  ENTRANCE(SOUTHERN_SWAMP_POISONED, 3),       0, "Deku Palace" },
    /*  2 */ { ENTRANCE(WOODFALL, 0),                     ENTRANCE(SOUTHERN_SWAMP_POISONED, 2),       0, "Woodfall" },
    /*  3 */ { ENTRANCE(WOODS_OF_MYSTERY, 0),             ENTRANCE(SOUTHERN_SWAMP_POISONED, 7),       0, "Woods of Mystery" },
    /*  4 */ { ENTRANCE(ROMANI_RANCH, 0),                 ENTRANCE(MILK_ROAD, 1),                    -1, "Romani Ranch" },
    /*  5 */ { ENTRANCE(MOUNTAIN_VILLAGE_WINTER, 6),      ENTRANCE(PATH_TO_MOUNTAIN_VILLAGE, 1),     -1, "Mountain Village" },
    /*  6 */ { ENTRANCE(PATH_TO_GORON_VILLAGE_WINTER, 0), ENTRANCE(MOUNTAIN_VILLAGE_WINTER, 2),       5, "Twin Islands" },
    /*  7 */ { ENTRANCE(PATH_TO_SNOWHEAD, 0),             ENTRANCE(MOUNTAIN_VILLAGE_WINTER, 4),       5, "Path to Snowhead" },
    /*  8 */ { ENTRANCE(GORON_VILLAGE_WINTER, 0),         ENTRANCE(PATH_TO_GORON_VILLAGE_WINTER, 1),  6, "Goron Village" },
    /*  9 */ { ENTRANCE(SNOWHEAD, 0),                     ENTRANCE(PATH_TO_SNOWHEAD, 1),              7, "Snowhead" },
    /* 10 */ { ENTRANCE(ZORA_CAPE, 0),                    ENTRANCE(GREAT_BAY_COAST, 1),              -1, "Zora Cape" },
    /* 11 */ { ENTRANCE(IKANA_CANYON, 0),                 ENTRANCE(ROAD_TO_IKANA, 1),                -1, "Ikana Canyon" },
    /* 12 */ { ENTRANCE(IKANA_GRAVEYARD, 0),              ENTRANCE(ROAD_TO_IKANA, 2),                -1, "Ikana Graveyard" },
    /* 13 */ { ENTRANCE(STONE_TOWER, 0),                  ENTRANCE(IKANA_CANYON, 3),                 11, "Stone Tower" },
    { ENTRANCE(DEKU_PALACE, 5), ENTRANCE(SOUTHERN_SWAMP_POISONED, 4), 0, "Deku Palace (Back Path)" },
};
// clang-format on

// Connection A now leads into the child area of connection `destination[A]`. Every area must still be reachable from
// the areas next to Termina Field, which fails when an area's only way in ends up inside itself or its own children.
static bool AllAreasReachable(const std::vector<size_t>& destination) {
    const size_t count = ARRAY_COUNT(sAreaExits);
    std::vector<bool> reached(count, false);
    std::vector<size_t> open;
    for (size_t a = 0; a < count; a++) {
        if (sAreaExits[a].parent < 0) {
            open.push_back(a);
        }
    }
    while (!open.empty()) {
        size_t a = open.back();
        open.pop_back();
        size_t area = destination[a];
        if (reached[area]) {
            continue;
        }
        reached[area] = true;
        for (size_t b = 0; b < count; b++) {
            if (sAreaExits[b].parent == (s8)area) {
                open.push_back(b);
            }
        }
    }
    return std::all_of(reached.begin(), reached.end(), [](bool r) { return r; });
}

// Temple entrances. `inside` is the temple's entrance and `outside` the area's entrance in front of it. The Great Bay
// Temple is reached by riding the turtle, a cutscene transition rather than an exit, so it has its own hook below.
// clang-format off
static const InteriorDoor sDungeonEntrances[] = {
    { ENTRANCE(WOODFALL_TEMPLE, 0),             ENTRANCE(WOODFALL, 1),             "Woodfall Temple" },
    { ENTRANCE(SNOWHEAD_TEMPLE, 0),             ENTRANCE(SNOWHEAD, 1),             "Snowhead Temple" },
    { ENTRANCE(GREAT_BAY_TEMPLE, 0),            ENTRANCE(ZORA_CAPE, 7),            "Great Bay Temple" },
    { ENTRANCE(STONE_TOWER_TEMPLE, 0),          ENTRANCE(STONE_TOWER, 2),          "Stone Tower Temple" },
    { ENTRANCE(STONE_TOWER_TEMPLE_INVERTED, 0), ENTRANCE(STONE_TOWER_INVERTED, 1), "Inverted Stone Tower Temple" },
};
// clang-format on

// Minor dungeon entrances, same layout as the temples. The graves into Beneath the Graveyard are holes, but leaving
// the dungeon climbs back out through a regular exit, so they pair up like doors.
// clang-format off
static const InteriorDoor sMinorDungeonEntrances[] = {
    { ENTRANCE(SWAMP_SPIDER_HOUSE, 0),        ENTRANCE(SOUTHERN_SWAMP_POISONED, 8), "Swamp Spider House" },
    { ENTRANCE(OCEANSIDE_SPIDER_HOUSE, 0),    ENTRANCE(GREAT_BAY_COAST, 8),         "Oceanside Spider House" },
    { ENTRANCE(PIRATES_FORTRESS_EXTERIOR, 0), ENTRANCE(GREAT_BAY_COAST, 5),         "Pirates' Fortress" },
    { ENTRANCE(BENEATH_THE_WELL, 0),          ENTRANCE(IKANA_CANYON, 5),            "Beneath the Well" },
    { ENTRANCE(IKANA_CASTLE, 1),              ENTRANCE(IKANA_CANYON, 8),            "Ancient Castle of Ikana" },
    { ENTRANCE(SECRET_SHRINE, 0),             ENTRANCE(IKANA_CANYON, 12),           "Secret Shrine" },
    { ENTRANCE(BENEATH_THE_GRAVERYARD, 1),    ENTRANCE(IKANA_GRAVEYARD, 3),         "Beneath the Graveyard (Night 1 Grave)" },
    { ENTRANCE(BENEATH_THE_GRAVERYARD, 0),    ENTRANCE(IKANA_GRAVEYARD, 2),         "Beneath the Graveyard (Night 2 Grave)" },
};
// clang-format on

// Grotto holes. Most grottos share one room (GROTTOS 4, or GROTTOS 10 for the cow grottos) and are told apart by the
// hole's respawn data, so the logic gives each of them its own unused GROTTOS entrance (see Logic.cpp). Climbing out
// of any grotto returns the player to the hole they jumped into, so shuffling only the way in keeps them coupled.
struct Grotto {
    s32 id;         // Entrance the logic uses for this grotto
    s32 room;       // Entrance the hole actually loads
    s8 data;        // Respawn data the hole saves (chest and grass of the shared rooms)
    bool matchData; // The scene has another hole into the same room
    SceneId scene;
    SceneId otherScene; // Seasonal version of the scene, or SCENE_MAX
    const char* name;
};

// clang-format off
static const Grotto sGrottos[] = {
    { ENTRANCE(GROTTOS, 0),  ENTRANCE(GROTTOS, 0),  31,   false, SCENE_00KEIKOKU,         SCENE_MAX,           "Termina Field Gossip Stone Grotto 3" },
    { ENTRANCE(GROTTOS, 1),  ENTRANCE(GROTTOS, 1),  31,   false, SCENE_00KEIKOKU,         SCENE_MAX,           "Termina Field Gossip Stone Grotto 1" },
    { ENTRANCE(GROTTOS, 2),  ENTRANCE(GROTTOS, 2),  31,   false, SCENE_00KEIKOKU,         SCENE_MAX,           "Termina Field Gossip Stone Grotto 4" },
    { ENTRANCE(GROTTOS, 3),  ENTRANCE(GROTTOS, 3),  31,   false, SCENE_00KEIKOKU,         SCENE_MAX,           "Termina Field Gossip Stone Grotto 2" },
    { ENTRANCE(GROTTOS, 7),  ENTRANCE(GROTTOS, 7),  31,   false, SCENE_00KEIKOKU,         SCENE_MAX,           "Termina Field Dodongo Grotto" },
    { ENTRANCE(GROTTOS, 9),  ENTRANCE(GROTTOS, 9),  31,   false, SCENE_00KEIKOKU,         SCENE_MAX,           "Termina Field Business Scrub Grotto" },
    { ENTRANCE(GROTTOS, 11), ENTRANCE(GROTTOS, 11), 31,   false, SCENE_00KEIKOKU,         SCENE_MAX,           "Termina Field Bio Baba Grotto" },
    { ENTRANCE(GROTTOS, 13), ENTRANCE(GROTTOS, 13), 31,   false, SCENE_00KEIKOKU,         SCENE_MAX,           "Termina Field Peahat Grotto" },
    { ENTRANCE(GROTTOS, 17), ENTRANCE(GROTTOS, 10), 31,   false, SCENE_00KEIKOKU,         SCENE_MAX,           "Termina Field Cow Grotto" },
    { ENTRANCE(GROTTOS, 18), ENTRANCE(GROTTOS, 4),  -102, true,  SCENE_00KEIKOKU,         SCENE_MAX,           "Termina Field Pillar Grotto" },
    { ENTRANCE(GROTTOS, 19), ENTRANCE(GROTTOS, 4),  63,   true,  SCENE_00KEIKOKU,         SCENE_MAX,           "Termina Field Tall Grass Grotto" },
    { ENTRANCE(GROTTOS, 20), ENTRANCE(GROTTOS, 4),  62,   false, SCENE_24KEMONOMITI,      SCENE_MAX,           "Road to Southern Swamp Grotto" },
    { ENTRANCE(GROTTOS, 21), ENTRANCE(GROTTOS, 4),  61,   false, SCENE_20SICHITAI,        SCENE_20SICHITAI2,   "Southern Swamp Grotto" },
    { ENTRANCE(GROTTOS, 22), ENTRANCE(GROTTOS, 4),  92,   false, SCENE_26SARUNOMORI,      SCENE_MAX,           "Woods of Mystery Grotto" },
    { ENTRANCE(GROTTOS, 23), ENTRANCE(GROTTOS, 4),  59,   false, SCENE_10YUKIYAMANOMURA2, SCENE_MAX,           "Mountain Village Tunnel Grotto" },
    { ENTRANCE(GROTTOS, 24), ENTRANCE(GROTTOS, 4),  -103, false, SCENE_17SETUGEN,         SCENE_17SETUGEN2,    "Twin Islands Ramp Grotto" },
    { ENTRANCE(GROTTOS, 5),  ENTRANCE(GROTTOS, 5),  -1,   false, SCENE_17SETUGEN,         SCENE_17SETUGEN2,    "Lone Peak Shrine" },
    { ENTRANCE(GROTTOS, 25), ENTRANCE(GROTTOS, 4),  51,   false, SCENE_14YUKIDAMANOMITI,  SCENE_MAX,           "Path to Snowhead Grotto" },
    { ENTRANCE(GROTTOS, 26), ENTRANCE(GROTTOS, 4),  55,   false, SCENE_30GYOSON,          SCENE_MAX,           "Great Bay Coast Fisherman Grotto" },
    { ENTRANCE(GROTTOS, 27), ENTRANCE(GROTTOS, 10), -1,   false, SCENE_30GYOSON,          SCENE_MAX,           "Great Bay Coast Cow Grotto" },
    { ENTRANCE(GROTTOS, 28), ENTRANCE(GROTTOS, 4),  -107, false, SCENE_31MISAKI,          SCENE_MAX,           "Zora Cape Grotto" },
    { ENTRANCE(GROTTOS, 29), ENTRANCE(GROTTOS, 4),  -76,  false, SCENE_IKANA,             SCENE_MAX,           "Ikana Canyon Grotto" },
    { ENTRANCE(GROTTOS, 30), ENTRANCE(GROTTOS, 4),  -72,  false, SCENE_BOTI,              SCENE_MAX,           "Ikana Graveyard Grotto" },
    { ENTRANCE(GROTTOS, 31), ENTRANCE(GROTTOS, 4),  -106, false, SCENE_IKANAMAE,          SCENE_MAX,           "Road to Ikana Grotto" },
};
// clang-format on

// More interiors, shuffled with the ones above. Some have two doors (Deku King's Chamber, Astral Observatory, Zora
// Hall, Gorman Track): each door is its own pair, and the shuffle keeps every place reachable.
// clang-format off
static const InteriorDoor sSpecialInteriors[] = {
    { ENTRANCE(MILK_BAR, 0),           ENTRANCE(EAST_CLOCK_TOWN, 11),              "Milk Bar" },
    { ENTRANCE(CURIOSITY_SHOP, 1),     ENTRANCE(LAUNDRY_POOL, 1),                  "Curiosity Shop Back Room" },
    { ENTRANCE(ASTRAL_OBSERVATORY, 0), ENTRANCE(EAST_CLOCK_TOWN, 2),               "Bombers' Hideout" },
    { ENTRANCE(ASTRAL_OBSERVATORY, 1), ENTRANCE(TERMINA_FIELD, 9),                 "Astral Observatory" },
    { ENTRANCE(DEKU_SHRINE, 0),        ENTRANCE(DEKU_PALACE, 4),                   "Deku Shrine" },
    { ENTRANCE(DEKU_KINGS_CHAMBER, 0), ENTRANCE(DEKU_PALACE, 2),                   "Deku King's Chamber" },
    { ENTRANCE(DEKU_KINGS_CHAMBER, 1), ENTRANCE(DEKU_PALACE, 3),                   "Deku King's Chamber (Monkey)" },
    { ENTRANCE(ZORA_HALL, 0),          ENTRANCE(ZORA_CAPE, 1),                     "Zora Hall" },
    { ENTRANCE(ZORA_HALL, 1),          ENTRANCE(ZORA_CAPE, 2),                     "Zora Hall (Side)" },
    { ENTRANCE(WATERFALL_RAPIDS, 0),   ENTRANCE(ZORA_CAPE, 4),                     "Waterfall Rapids" },
    { ENTRANCE(PINNACLE_ROCK, 0),      ENTRANCE(GREAT_BAY_COAST, 3),               "Pinnacle Rock" },
    { ENTRANCE(GORMAN_TRACK, 0),       ENTRANCE(MILK_ROAD, 3),                     "Gorman Track" },
    { ENTRANCE(GORMAN_TRACK, 3),       ENTRANCE(MILK_ROAD, 2),                     "Gorman Track (Back)" },
    { ENTRANCE(GORON_RACETRACK, 0),    ENTRANCE(PATH_TO_GORON_VILLAGE_WINTER, 2),  "Goron Racetrack" },
};
// clang-format on

// Paths between the parts of Clock Town. `inside` is the side away from South Clock Town.
// clang-format off
static const InteriorDoor sClockTownConnections[] = {
    { ENTRANCE(EAST_CLOCK_TOWN, 1),  ENTRANCE(SOUTH_CLOCK_TOWN, 7), "East Clock Town (from South, upper)" },
    { ENTRANCE(EAST_CLOCK_TOWN, 3),  ENTRANCE(SOUTH_CLOCK_TOWN, 2), "East Clock Town (from South)" },
    { ENTRANCE(NORTH_CLOCK_TOWN, 2), ENTRANCE(SOUTH_CLOCK_TOWN, 4), "North Clock Town (from South)" },
    { ENTRANCE(WEST_CLOCK_TOWN, 2),  ENTRANCE(SOUTH_CLOCK_TOWN, 3), "West Clock Town (from South)" },
    { ENTRANCE(WEST_CLOCK_TOWN, 1),  ENTRANCE(SOUTH_CLOCK_TOWN, 5), "West Clock Town (from South, upper)" },
    { ENTRANCE(NORTH_CLOCK_TOWN, 1), ENTRANCE(EAST_CLOCK_TOWN, 5),  "North Clock Town (from East)" },
    { ENTRANCE(LAUNDRY_POOL, 0),     ENTRANCE(SOUTH_CLOCK_TOWN, 6), "Laundry Pool" },
};
// clang-format on

// Boss rooms: the way down to each boss is one way (beating the boss warps you out), so these only lead in. The blue
// warp still takes you to the area of the boss you beat.
struct BossRoom {
    s32 entrance;
    const char* name;
};

static const BossRoom sBossRooms[] = {
    { ENTRANCE(ODOLWAS_LAIR, 0), "Odolwa's Lair" },
    { ENTRANCE(GOHTS_LAIR, 0), "Goht's Lair" },
    { ENTRANCE(GYORGS_LAIR, 0), "Gyorg's Lair" },
    { ENTRANCE(TWINMOLDS_LAIR, 0), "Twinmold's Lair" },
};

// Inner doors of Ikana Castle (from Beneath the Well, and Igos du Ikana's throne room), shuffled with the minor
// dungeons option. `inside` leads deeper. The Pirates' Fortress rooms stay vanilla: they're so interlinked that a
// shuffled layout almost always cuts part of the fortress off.
// clang-format off
static const InteriorDoor sCastleInnerDoors[] = {
    { ENTRANCE(IKANA_CASTLE, 0),        ENTRANCE(BENEATH_THE_WELL, 1), "Ancient Castle of Ikana (from Beneath the Well)" },
    { ENTRANCE(IGOS_DU_IKANAS_LAIR, 0), ENTRANCE(IKANA_CASTLE, 6),     "Igos du Ikana's Lair" },
};
// clang-format on

// Song of Soaring destinations. Saving at an owl statue and loading still puts you at the statue you saved at.
struct OwlStatue {
    s32 entrance;
    const char* name;
};

static const OwlStatue sOwlStatues[] = {
    { ENTRANCE(GREAT_BAY_COAST, 11), "Great Bay Coast Owl" },
    { ENTRANCE(ZORA_CAPE, 6), "Zora Cape Owl" },
    { ENTRANCE(SNOWHEAD, 3), "Snowhead Owl" },
    { ENTRANCE(MOUNTAIN_VILLAGE_WINTER, 8), "Mountain Village Owl" },
    { ENTRANCE(SOUTH_CLOCK_TOWN, 9), "Clock Town Owl" },
    { ENTRANCE(MILK_ROAD, 4), "Milk Road Owl" },
    { ENTRANCE(WOODFALL, 4), "Woodfall Owl" },
    { ENTRANCE(SOUTHERN_SWAMP_POISONED, 10), "Southern Swamp Owl" },
    { ENTRANCE(IKANA_CANYON, 4), "Ikana Canyon Owl" },
    { ENTRANCE(STONE_TOWER, 3), "Stone Tower Owl" },
};

static_assert((ARRAY_COUNT(sInteriorDoors) + ARRAY_COUNT(sFieldExits) + ARRAY_COUNT(sAreaExits) +
               ARRAY_COUNT(sDungeonEntrances) + ARRAY_COUNT(sMinorDungeonEntrances) + ARRAY_COUNT(sSpecialInteriors) +
               ARRAY_COUNT(sClockTownConnections) + ARRAY_COUNT(sCastleInnerDoors)) *
                          2 +
                      ARRAY_COUNT(sGrottos) + ARRAY_COUNT(sBossRooms) + ARRAY_COUNT(sOwlStatues) + 1 <=
                  RANDO_ENTRANCE_OVERRIDES_MAX,
              "Entrance table too small");

static RandoSaveInfo& Save() {
    return gSaveContext.save.shipSaveInfo.rando;
}

static void AddOverride(s32 from, s32 to) {
    auto& save = Save();
    save.entranceOverrides[save.entranceOverrideCount][0] = from;
    save.entranceOverrides[save.entranceOverrideCount][1] = to;
    save.entranceOverrideCount++;
}

static const Grotto* FindGrotto(s32 id) {
    for (const Grotto& grotto : sGrottos) {
        if (grotto.id == id) {
            return &grotto;
        }
    }
    return nullptr;
}

static const char* DoorName(s32 entrance) {
    for (const InteriorDoor& door : sSpecialInteriors) {
        if (door.inside == entrance || door.outside == entrance) {
            return door.name;
        }
    }
    for (const InteriorDoor& path : sClockTownConnections) {
        if (path.inside == entrance || path.outside == entrance) {
            return path.name;
        }
    }
    for (const BossRoom& room : sBossRooms) {
        if (room.entrance == entrance) {
            return room.name;
        }
    }
    for (const InteriorDoor& room : sCastleInnerDoors) {
        if (room.inside == entrance || room.outside == entrance) {
            return room.name;
        }
    }
    for (const OwlStatue& owl : sOwlStatues) {
        if (owl.entrance == entrance) {
            return owl.name;
        }
    }
    for (const InteriorDoor& door : sInteriorDoors) {
        if (door.inside == entrance || door.outside == entrance) {
            return door.name;
        }
    }
    for (const InteriorDoor& exit : sFieldExits) {
        if (exit.inside == entrance || exit.outside == entrance) {
            return exit.name;
        }
    }
    for (const InteriorDoor& temple : sDungeonEntrances) {
        if (temple.inside == entrance || temple.outside == entrance) {
            return temple.name;
        }
    }
    for (const InteriorDoor& dungeon : sMinorDungeonEntrances) {
        if (dungeon.inside == entrance || dungeon.outside == entrance) {
            return dungeon.name;
        }
    }
    for (const AreaExit& exit : sAreaExits) {
        if (exit.inside == entrance) {
            return exit.name;
        }
    }
    for (const AreaExit& exit : sAreaExits) {
        if (exit.outside == entrance) {
            return exit.parent >= 0 ? sAreaExits[exit.parent].name : "Termina Field side";
        }
    }
    if (const Grotto* grotto = FindGrotto(entrance)) {
        return grotto->name;
    }
    return "Unknown";
}

static std::vector<size_t> RandomOrder(size_t count) {
    std::vector<size_t> order(count);
    std::iota(order.begin(), order.end(), 0);
    for (size_t i = count - 1; i > 0; i--) {
        std::swap(order[i], order[Ship_Random(0, i + 1)]);
    }
    return order;
}

// Mixed pools and decoupled entrances. Every enabled door-like category (interiors, Termina Field exits, area
// connections, temples, minor dungeons) is shuffled here instead of on its own, keeping each category in its own pool
// unless the pools are mixed. Going in (`inside`) is always shuffled with going in, and coming out (`outside`) with
// coming out. Coupled, the way back out is the way in reversed; decoupled, both directions are drawn separately.
//
// Shuffled one entrance at a time, from the places the player can already reach, so the layout never cuts anything
// off: when only a few unshuffled entrances are left within reach, a destination is only taken if it leads somewhere
// with more of them. The item requirements on each exit are left to the item fill, which redraws the layout on
// failure.
struct EntrancePair {
    s32 inside;
    s32 outside;
    int category;
};

struct EntranceGraph {
    std::map<s32, RandoRegionId> arrival;              // Region the player arrives in through an entrance
    std::map<s32, std::vector<RandoRegionId>> sources; // Regions with an exit leading to an entrance
};

// Where cycles start in this seed (SOUTH_CLOCK_TOWN 0 unless the starting location is shuffled).
static s32 sGraphStart = ENTRANCE(SOUTH_CLOCK_TOWN, 0);

static bool IsGrottoEntrance(s32 entrance) {
    return (entrance >> 9) == (ENTRANCE(GROTTOS, 0) >> 9);
}

static const EntranceGraph& GetEntranceGraph() {
    static EntranceGraph graph;
    if (graph.arrival.empty()) {
        for (auto& [regionId, region] : Logic::Regions) {
            for (auto& [toEntrance, regionExit] : region.exits) {
                graph.sources[toEntrance].push_back(regionId);
                if (regionExit.returnEntrance != ONE_WAY_EXIT) {
                    graph.arrival[regionExit.returnEntrance] = regionId;
                }
            }
            for (s32 entrance : region.oneWayEntrances) {
                graph.arrival[entrance] = regionId;
            }
        }
    }
    return graph;
}

// Regions reachable from the start, ignoring every requirement. Shuffled exits without a destination yet go nowhere,
// and grottos are left out (they only ever lead back to their hole).
static std::set<RandoRegionId> ReachableRegions(const std::map<s32, s32>& assigned, const std::set<s32>& shuffled) {
    const EntranceGraph& graph = GetEntranceGraph();
    std::set<RandoRegionId> reached = { RR_MAX };
    std::vector<RandoRegionId> open = { RR_MAX };
    while (!open.empty()) {
        RandoRegionId regionId = open.back();
        open.pop_back();
        auto& region = Logic::Regions[regionId];
        for (auto& [toEntrance, _] : region.exits) {
            if (IsGrottoEntrance(toEntrance)) {
                continue;
            }
            s32 destination = toEntrance;
            if (regionId == RR_MAX && toEntrance == ENTRANCE(SOUTH_CLOCK_TOWN, 0)) {
                destination = sGraphStart;
            } else if (shuffled.count(toEntrance)) {
                auto it = assigned.find(toEntrance);
                if (it == assigned.end()) {
                    continue;
                }
                destination = it->second;
            }
            auto arrival = graph.arrival.find(destination);
            if (arrival != graph.arrival.end() && reached.insert(arrival->second).second) {
                open.push_back(arrival->second);
            }
        }
        for (auto& [connectedId, _] : region.connections) {
            if (reached.insert(connectedId).second) {
                open.push_back(connectedId);
            }
        }
    }
    return reached;
}

// True if a logic region of `sceneId` has an exit to `entrance`, that is, `entrance` is one of that scene's exits.
static bool IsExitOfScene(s32 entrance, s16 sceneId) {
    const EntranceGraph& graph = GetEntranceGraph();
    auto sources = graph.sources.find(entrance);
    if (sources == graph.sources.end()) {
        return false;
    }
    for (RandoRegionId regionId : sources->second) {
        if (Logic::Regions[regionId].sceneId == sceneId) {
            return true;
        }
    }
    return false;
}

// With Mix Entrance Pools, the groups ticked below it share one pool; the others stay on their own.
static bool MixesCategory(bool mixed, int category) {
    if (!mixed) {
        return false;
    }
    switch (category) {
        case 1: // interiors
            return RANDO_SAVE_OPTIONS[RO_MIX_INTERIORS];
        case 2: // Termina Field exits
        case 3: // area connections
        case 6: // Clock Town paths
            return RANDO_SAVE_OPTIONS[RO_MIX_OVERWORLD];
        default: // temples, minor dungeons, Ikana Castle inner doors
            return RANDO_SAVE_OPTIONS[RO_MIX_DUNGEONS];
    }
}

static bool ShuffleConnected(const std::vector<EntrancePair>& pairs, bool mixed, bool decoupled,
                             std::map<s32, s32>& assigned) {
    const EntranceGraph& graph = GetEntranceGraph();
    std::map<s32, int> pool; // Entrance -> pool (category, or 0 when mixed) * 2 + direction
    std::map<s32, s32> partner;
    std::set<s32> shuffled;
    std::map<int, std::vector<s32>> targets;
    for (const EntrancePair& pair : pairs) {
        int key = (MixesCategory(mixed, pair.category) ? 0 : pair.category) * 2;
        pool[pair.inside] = key;
        pool[pair.outside] = key + 1;
        partner[pair.inside] = pair.outside;
        partner[pair.outside] = pair.inside;
        shuffled.insert(pair.inside);
        shuffled.insert(pair.outside);
        targets[key].push_back(pair.inside);
        targets[key + 1].push_back(pair.outside);
    }

    auto frontierOf = [&](const std::map<s32, s32>& layout, const std::set<RandoRegionId>& reached) {
        std::vector<s32> frontier;
        for (auto& [entrance, _] : pool) {
            if (layout.count(entrance)) {
                continue;
            }
            auto sources = graph.sources.find(entrance);
            if (sources == graph.sources.end()) {
                continue;
            }
            for (RandoRegionId regionId : sources->second) {
                if (reached.count(regionId)) {
                    frontier.push_back(entrance);
                    break;
                }
            }
        }
        return frontier;
    };

    assigned.clear();
    while (assigned.size() < pool.size()) {
        std::vector<s32> frontier = frontierOf(assigned, ReachableRegions(assigned, shuffled));
        if (frontier.empty()) {
            return false;
        }
        s32 from = frontier[Ship_Random(0, frontier.size())];
        const int category = pool[from] / 2;
        size_t categoryFrontier = 0;
        for (s32 entrance : frontier) {
            categoryFrontier += (pool[entrance] / 2 == category) ? 1 : 0;
        }
        std::vector<s32>& candidates = targets[pool[from]];
        std::vector<size_t> order = RandomOrder(candidates.size());

        // First pass (strict): the destination must also leave this pool something within reach, so a small pool
        // doesn't close itself off while other pools still have room. Second pass: only the overall frontier counts.
        bool placed = false;
        for (int strict = 1; strict >= 0 && !placed; strict--) {
            for (size_t index : order) {
                s32 to = candidates[index];
                std::map<s32, s32> layout = assigned;
                layout[from] = to;
                if (!decoupled) {
                    layout[partner[to]] = partner[from];
                }
                // Only look ahead when few entrances are left within reach, to keep generation quick.
                if (layout.size() < pool.size() && (frontier.size() <= 3 || (strict && categoryFrontier <= 3))) {
                    std::vector<s32> next = frontierOf(layout, ReachableRegions(layout, shuffled));
                    if (next.empty()) {
                        continue;
                    }
                    if (strict) {
                        bool categoryLeft = false;
                        bool categoryReachable = false;
                        for (auto& [entrance, key] : pool) {
                            categoryLeft |= key / 2 == category && !layout.count(entrance);
                        }
                        for (s32 entrance : next) {
                            categoryReachable |= pool[entrance] / 2 == category;
                        }
                        if (categoryLeft && !categoryReachable) {
                            continue;
                        }
                    }
                }
                candidates.erase(candidates.begin() + index);
                if (!decoupled) {
                    std::vector<s32>& back = targets[pool[partner[from]]];
                    back.erase(std::find(back.begin(), back.end(), partner[from]));
                }
                assigned = std::move(layout);
                placed = true;
                break;
            }
        }
        if (!placed) {
            return false;
        }
    }

    // Everything reachable in the vanilla layout has to stay reachable.
    static std::set<RandoRegionId> vanilla;
    if (vanilla.empty()) {
        s32 start = sGraphStart;
        sGraphStart = ENTRANCE(SOUTH_CLOCK_TOWN, 0);
        vanilla = ReachableRegions({}, {});
        sGraphStart = start;
    }
    std::set<RandoRegionId> reached = ReachableRegions(assigned, shuffled);
    return std::includes(reached.begin(), reached.end(), vanilla.begin(), vanilla.end());
}

static bool ShuffleDoorEntrances() {
    std::vector<EntrancePair> pairs;
    if (RANDO_SAVE_OPTIONS[RO_SHUFFLE_INTERIOR_ENTRANCES]) {
        for (const InteriorDoor& door : sInteriorDoors) {
            pairs.push_back({ door.inside, door.outside, 1 });
        }
    }
    if (RANDO_SAVE_OPTIONS[RO_SHUFFLE_INTERIOR_ENTRANCES]) {
        for (const InteriorDoor& door : sSpecialInteriors) {
            pairs.push_back({ door.inside, door.outside, 1 });
        }
    }
    if (RANDO_SAVE_OPTIONS[RO_SHUFFLE_FIELD_EXITS]) {
        for (const InteriorDoor& exit : sFieldExits) {
            pairs.push_back({ exit.inside, exit.outside, 2 });
        }
    }
    if (RANDO_SAVE_OPTIONS[RO_SHUFFLE_CLOCK_TOWN_CONNECTIONS]) {
        for (const InteriorDoor& path : sClockTownConnections) {
            pairs.push_back({ path.inside, path.outside, 6 });
        }
    }
    if (RANDO_SAVE_OPTIONS[RO_SHUFFLE_AREA_EXITS]) {
        for (const AreaExit& exit : sAreaExits) {
            pairs.push_back({ exit.inside, exit.outside, 3 });
        }
    }
    if (RANDO_SAVE_OPTIONS[RO_SHUFFLE_DUNGEON_ENTRANCES]) {
        for (const InteriorDoor& temple : sDungeonEntrances) {
            pairs.push_back({ temple.inside, temple.outside, 4 });
        }
    }
    if (RANDO_SAVE_OPTIONS[RO_SHUFFLE_MINOR_DUNGEON_ENTRANCES]) {
        for (const InteriorDoor& dungeon : sMinorDungeonEntrances) {
            pairs.push_back({ dungeon.inside, dungeon.outside, 5 });
        }
        for (const InteriorDoor& room : sCastleInnerDoors) {
            pairs.push_back({ room.inside, room.outside, 7 });
        }
    }
    if (pairs.empty()) {
        return true;
    }

    bool mixed = RANDO_SAVE_OPTIONS[RO_MIX_ENTRANCE_POOLS];
    bool decoupled = RANDO_SAVE_OPTIONS[RO_DECOUPLE_ENTRANCES];
    std::map<s32, s32> assigned;
    for (int attempt = 1; attempt <= 50; attempt++) {
        if (ShuffleConnected(pairs, mixed, decoupled, assigned)) {
            for (auto& [from, to] : assigned) {
                AddOverride(from, to);
            }
            SPDLOG_INFO("[EntranceShuffle] {} entrances shuffled (mixed {}, decoupled {}) on attempt {}",
                        assigned.size(), mixed, decoupled, attempt);
            return true;
        }
    }
    SPDLOG_ERROR("[EntranceShuffle] Couldn't build a connected layout, falling back to separate pools");
    return false;
}

void Shuffle() {
    auto& save = Save();
    save.entranceOverrideCount = 0;

    // Every door-like entrance goes through the connected shuffle (pools kept apart unless mixed). The separate
    // shuffles below are only a fallback if it can't build a layout; grottos and boss rooms are always separate.
    // Starting location: one of the owl statues. Stored as an override of SOUTH_CLOCK_TOWN 0, which is only applied
    // when a cycle starts (see VB_PLAY_INIT_ENTRANCE), so the Clock Tower door keeps leading to South Clock Town.
    sGraphStart = ENTRANCE(SOUTH_CLOCK_TOWN, 0);
    if (RANDO_SAVE_OPTIONS[RO_SHUFFLE_SPAWN]) {
        sGraphStart = sOwlStatues[Ship_Random(0, ARRAY_COUNT(sOwlStatues))].entrance;
        AddOverride(ENTRANCE(SOUTH_CLOCK_TOWN, 0), sGraphStart);
    }

    bool separatePools = !ShuffleDoorEntrances();

    if (separatePools && RANDO_SAVE_OPTIONS[RO_SHUFFLE_INTERIOR_ENTRANCES]) {
        std::vector<size_t> destination = RandomOrder(ARRAY_COUNT(sInteriorDoors));

        // Door A leads into interior B, and leaving B puts the player back outside door A.
        for (size_t a = 0; a < destination.size(); a++) {
            const InteriorDoor& door = sInteriorDoors[a];
            const InteriorDoor& interior = sInteriorDoors[destination[a]];
            AddOverride(door.inside, interior.inside);
            AddOverride(interior.outside, door.outside);
        }
    }

    if (separatePools && RANDO_SAVE_OPTIONS[RO_SHUFFLE_FIELD_EXITS]) {
        std::vector<size_t> destination = RandomOrder(ARRAY_COUNT(sFieldExits));

        // Termina Field exit A leads into area B, and leaving B toward Termina Field comes back out at exit A.
        for (size_t a = 0; a < destination.size(); a++) {
            const InteriorDoor& exit = sFieldExits[a];
            const InteriorDoor& area = sFieldExits[destination[a]];
            AddOverride(exit.inside, area.inside);
            AddOverride(area.outside, exit.outside);
        }
    }

    if (separatePools && RANDO_SAVE_OPTIONS[RO_SHUFFLE_AREA_EXITS]) {
        std::vector<size_t> destination;
        for (int attempt = 0; attempt < 1000; attempt++) {
            destination = RandomOrder(ARRAY_COUNT(sAreaExits));
            if (AllAreasReachable(destination)) {
                break;
            }
        }
        if (!AllAreasReachable(destination)) {
            SPDLOG_ERROR("[EntranceShuffle] Couldn't connect every area, leaving area connections vanilla");
            std::iota(destination.begin(), destination.end(), 0);
        }

        // Connection A leads into area B, and leaving B the way it was entered comes back out at connection A.
        for (size_t a = 0; a < destination.size(); a++) {
            const AreaExit& exit = sAreaExits[a];
            const AreaExit& area = sAreaExits[destination[a]];
            AddOverride(exit.inside, area.inside);
            AddOverride(area.outside, exit.outside);
        }
    }

    if (separatePools && RANDO_SAVE_OPTIONS[RO_SHUFFLE_DUNGEON_ENTRANCES]) {
        std::vector<size_t> destination = RandomOrder(ARRAY_COUNT(sDungeonEntrances));

        // Temple door A leads into temple B, and leaving B through its entrance comes back out at door A.
        for (size_t a = 0; a < destination.size(); a++) {
            const InteriorDoor& door = sDungeonEntrances[a];
            const InteriorDoor& temple = sDungeonEntrances[destination[a]];
            AddOverride(door.inside, temple.inside);
            AddOverride(temple.outside, door.outside);
        }
    }

    if (separatePools && RANDO_SAVE_OPTIONS[RO_SHUFFLE_MINOR_DUNGEON_ENTRANCES]) {
        std::vector<size_t> destination = RandomOrder(ARRAY_COUNT(sMinorDungeonEntrances));

        // Same as the temples: door A leads into dungeon B, and leaving B the way in comes back out at door A.
        for (size_t a = 0; a < destination.size(); a++) {
            const InteriorDoor& door = sMinorDungeonEntrances[a];
            const InteriorDoor& dungeon = sMinorDungeonEntrances[destination[a]];
            AddOverride(door.inside, dungeon.inside);
            AddOverride(dungeon.outside, door.outside);
        }
    }

    if (RANDO_SAVE_OPTIONS[RO_SHUFFLE_SOARING_DESTINATIONS]) {
        std::vector<size_t> destination = RandomOrder(ARRAY_COUNT(sOwlStatues));

        // Soaring to owl A lands at owl B.
        for (size_t a = 0; a < destination.size(); a++) {
            AddOverride(sOwlStatues[a].entrance, sOwlStatues[destination[a]].entrance);
        }
    }

    if (RANDO_SAVE_OPTIONS[RO_SHUFFLE_BOSS_ROOMS]) {
        std::vector<size_t> destination = RandomOrder(ARRAY_COUNT(sBossRooms));

        // Going down to boss A leads into boss B's room.
        for (size_t a = 0; a < destination.size(); a++) {
            AddOverride(sBossRooms[a].entrance, sBossRooms[destination[a]].entrance);
        }
    }

    if (RANDO_SAVE_OPTIONS[RO_SHUFFLE_GROTTOS]) {
        std::vector<size_t> destination = RandomOrder(ARRAY_COUNT(sGrottos));

        // Hole A leads into grotto B. Climbing out of B already returns to hole A through the respawn point.
        for (size_t a = 0; a < destination.size(); a++) {
            AddOverride(sGrottos[a].id, sGrottos[destination[a]].id);
        }
    }
}

bool IsGrottoShuffled() {
    return IS_RANDO && RANDO_SAVE_OPTIONS[RO_SHUFFLE_GROTTOS] && Save().entranceOverrideCount > 0;
}

bool IsShuffledGrotto(s32 entrance) {
    return IsGrottoShuffled() && FindGrotto(entrance) != nullptr;
}

s32 GetGrottoHole(s32 grotto) {
    auto& save = Save();
    for (u8 i = 0; i < save.entranceOverrideCount; i++) {
        if (save.entranceOverrides[i][1] == grotto && FindGrotto(save.entranceOverrides[i][0]) != nullptr) {
            return save.entranceOverrides[i][0];
        }
    }
    return grotto;
}

s32 GetGrottoFromRoom(s32 room, s8 data) {
    for (const Grotto& grotto : sGrottos) {
        if (grotto.room == room && grotto.room != grotto.id && grotto.data == data) {
            return grotto.id;
        }
    }
    return room;
}

// Which grotto of the table a hole in the current scene is, or nullptr for holes that aren't shuffled.
static const Grotto* GetHoleGrotto(s32 room, s8 data) {
    for (const Grotto& grotto : sGrottos) {
        if (grotto.room != room || (gPlayState->sceneId != grotto.scene && gPlayState->sceneId != grotto.otherScene)) {
            continue;
        }
        if (grotto.matchData && grotto.data != data) {
            continue;
        }
        return &grotto;
    }
    return nullptr;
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

bool IsOwlWarpEntrance(s32 entrance) {
    for (const OwlStatue& owl : sOwlStatues) {
        if (owl.entrance == entrance) {
            return true;
        }
    }
    return false;
}

void WriteToSpoiler(nlohmann::json& spoiler) {
    auto& save = Save();
    spoiler["entrances"] = nlohmann::json::array();
    for (u8 i = 0; i < save.entranceOverrideCount; i++) {
        s32 from = save.entranceOverrides[i][0];
        s32 to = save.entranceOverrides[i][1];
        bool goingIn = false;
        bool fieldExit = false;
        for (const InteriorDoor& door : sInteriorDoors) {
            goingIn |= door.inside == from;
        }
        for (const InteriorDoor& door : sSpecialInteriors) {
            goingIn |= door.inside == from;
        }
        const InteriorDoor* townIn = nullptr;
        const InteriorDoor* townOut = nullptr;
        for (const InteriorDoor& path : sClockTownConnections) {
            townIn = path.inside == from ? &path : townIn;
            townOut = path.outside == from ? &path : townOut;
        }
        bool owlWarp = IsOwlWarpEntrance(from);
        bool bossRoom = false;
        for (const BossRoom& room : sBossRooms) {
            bossRoom |= room.entrance == from;
        }
        for (const InteriorDoor& exit : sFieldExits) {
            fieldExit |= exit.inside == from || exit.outside == from;
            goingIn |= exit.inside == from;
        }
        const AreaExit* areaIn = nullptr;
        const AreaExit* areaOut = nullptr;
        for (const AreaExit& exit : sAreaExits) {
            areaIn = exit.inside == from ? &exit : areaIn;
            areaOut = exit.outside == from ? &exit : areaOut;
        }
        const InteriorDoor* templeIn = nullptr;
        const InteriorDoor* templeOut = nullptr;
        for (const InteriorDoor& temple : sDungeonEntrances) {
            templeIn = temple.inside == from ? &temple : templeIn;
            templeOut = temple.outside == from ? &temple : templeOut;
        }
        for (const InteriorDoor& dungeon : sMinorDungeonEntrances) {
            templeIn = dungeon.inside == from ? &dungeon : templeIn;
            templeOut = dungeon.outside == from ? &dungeon : templeOut;
        }
        std::string label;
        if (from == ENTRANCE(SOUTH_CLOCK_TOWN, 0)) {
            label = std::string("Starting location -> ") + DoorName(to);
        } else if (owlWarp) {
            label = std::string("Song of Soaring to ") + DoorName(from) + " -> " + DoorName(to);
        } else if (bossRoom) {
            label = std::string("Way down to ") + DoorName(from) + " -> " + DoorName(to);
        } else if (townIn != nullptr) {
            label = std::string("Clock Town path to ") + townIn->name + " -> " + DoorName(to);
        } else if (townOut != nullptr) {
            label = std::string("Leaving ") + townOut->name + " toward South Clock Town -> " + DoorName(to);
        } else if (templeIn != nullptr) {
            label = std::string(templeIn->name) + " entrance -> " + DoorName(to);
        } else if (templeOut != nullptr) {
            label = std::string("Leaving ") + templeOut->name + " -> outside " + DoorName(to);
        } else if (areaIn != nullptr) {
            label = std::string(areaIn->parent >= 0 ? sAreaExits[areaIn->parent].name : "Termina Field side") +
                    " path to " + areaIn->name + " -> " + DoorName(to);
        } else if (areaOut != nullptr) {
            label = std::string("Leaving ") + areaOut->name + " the way in -> " + DoorName(to) + " side";
        } else if (fieldExit) {
            label = goingIn
                        ? std::string("Termina Field exit to ") + DoorName(from) + " -> " + DoorName(to)
                        : std::string("Leaving ") + DoorName(from) + " toward Termina Field -> exit to " + DoorName(to);
        } else if (FindGrotto(from) != nullptr) {
            label = std::string(DoorName(from)) + " hole -> " + DoorName(to);
        } else if (goingIn) {
            label = std::string(DoorName(from)) + " door -> " + DoorName(to);
        } else {
            label = std::string("Leaving ") + DoorName(from) + " -> outside " + DoorName(to);
        }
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

// The entrance the exit hooks below already redirected for the transition that's about to start (-1: none), so the
// transition catch-all doesn't redirect it a second time.
static s32 sRedirectedEntrance = -1;
// Scene of the last loaded area (-1 right after loading a file), to tell walking out of the Clock Tower from a new
// cycle.
static s32 sLastSceneId = -1;

void OnFileLoad() {
    COND_VB_SHOULD(VB_SET_NEXT_ENTRANCE, IS_RANDO && Save().entranceOverrideCount > 0, {
        u16* nextEntrance = va_arg(args, u16*);
        // Grotto holes have their own hook below; their logic entrances reuse real GROTTOS entrance values.
        // Grotto holes have their own hook; SOUTH_CLOCK_TOWN 0 is only moved for the start of a cycle.
        s32 override = (FindGrotto(*nextEntrance) != nullptr || *nextEntrance == ENTRANCE(SOUTH_CLOCK_TOWN, 0))
                           ? *nextEntrance
                           : GetOverride(*nextEntrance);
        sRedirectedEntrance = override;
        if (override != *nextEntrance) {
            SPDLOG_INFO("[EntranceShuffle] 0x{:04X} -> 0x{:04X}", *nextEntrance, override);
            *nextEntrance = override;
            // Epona can now be ridden into an exit that leads somewhere she can't go. Leave her behind instead of
            // spawning her there.
            Player* player = GET_PLAYER(gPlayState);
            if (player != nullptr && (player->stateFlags1 & PLAYER_STATE1_800000) &&
                !Horse_IsValidSpawn(Entrance_GetSceneIdAbsolute(override))) {
                D_801BDAA0 = true;
            }
        }
    });

    // Scripted exits that don't go through the exit code above: the turtle from Zora Cape into the Great Bay Temple,
    // the Milk Bar bouncer, being thrown out of Sakon's Hideout or Deku Palace, cutscenes that end in another scene...
    // Caught as the transition starts. Only an entrance that is an exit of the current scene is redirected, so
    // void-outs and respawns (which return to where you came in) are left alone.
    COND_VB_SHOULD(VB_SETUP_TRANSITION, IS_RANDO && Save().entranceOverrideCount > 0, {
        if (gPlayState != nullptr) {
            s32 next = gPlayState->nextEntrance;
            if (next != sRedirectedEntrance && !IsGrottoEntrance(next) && next != ENTRANCE(SOUTH_CLOCK_TOWN, 0) &&
                IsExitOfScene(next, gPlayState->sceneId)) {
                s32 override = GetOverride(next);
                if (override != next) {
                    SPDLOG_INFO("[EntranceShuffle] Scripted exit 0x{:04X} -> 0x{:04X}", next, override);
                    gPlayState->nextEntrance = override;
                }
            }
        }
        sRedirectedEntrance = -1;
    });

    // Starting location: a cycle starts with the save's entrance set to SOUTH_CLOCK_TOWN 0 (new file, Song of Time,
    // moon crash, loading a save made away from an owl). Walking out of the Clock Tower uses the same entrance, so
    // that one (coming from the Clock Tower interior) is left alone.
    sLastSceneId = -1;
    COND_HOOK(OnSceneInit, IS_RANDO, [](s8 sceneId, s8 spawnNum) { sLastSceneId = sceneId; });
    COND_VB_SHOULD(VB_PLAY_INIT_ENTRANCE, IS_RANDO && RANDO_SAVE_OPTIONS[RO_SHUFFLE_SPAWN], {
        s32* entrance = va_arg(args, s32*);
        if (*entrance == ENTRANCE(SOUTH_CLOCK_TOWN, 0) && sLastSceneId != SCENE_INSIDETOWER) {
            s32 start = GetOverride(*entrance);
            if (start != *entrance) {
                SPDLOG_INFO("[EntranceShuffle] Cycle starts at {}", DoorName(start));
                *entrance = start;
            }
        }
    });

    // Song of Soaring: the warp cutscene, the skipped cutscene and the pause-menu owl warp all go through here.
    COND_VB_SHOULD(VB_SET_OWL_WARP_ENTRANCE, IS_RANDO && Save().entranceOverrideCount > 0, {
        u16* nextEntrance = va_arg(args, u16*);
        s32 override = GetOverride(*nextEntrance);
        if (override != *nextEntrance) {
            SPDLOG_INFO("[EntranceShuffle] Soaring to {} -> {}", DoorName(*nextEntrance), DoorName(override));
            *nextEntrance = override;
        }
        sRedirectedEntrance = *nextEntrance;
    });

    COND_VB_SHOULD(VB_SET_GROTTO_ENTRANCE, IsGrottoShuffled(), {
        u16* nextEntrance = va_arg(args, u16*);
        s8 data = gSaveContext.respawn[RESPAWN_MODE_UNK_3].data;
        const Grotto* hole = GetHoleGrotto(*nextEntrance, data);
        const Grotto* grotto = hole != nullptr ? FindGrotto(GetOverride(hole->id)) : nullptr;
        if (grotto != nullptr && grotto != hole) {
            SPDLOG_INFO("[EntranceShuffle] {} hole -> {}", hole->name, grotto->name);
            *nextEntrance = grotto->room;
            gSaveContext.respawn[RESPAWN_MODE_UNK_3].data = grotto->data;
        }
    });
}

} // namespace EntranceShuffle

} // namespace Rando
