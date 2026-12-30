// ---------------------------------------------------------------------------------------------
// PC port: every Pokemon in one save ([qol] complete_dex, Port menu > Extras). Included by src/field_system.c.
//
//  Wild     : species without any source (dex_extra_pc.h) join the encounters of some maps. Starters and rare ones
//             need the National Dex; legendaries need the 16 badges and leave once the Pokedex has them.
//  Fossils  : Rock Smash also finds the other version's fossils and the Skull / Armor Fossils.
//  Evolution: trades and Sinnoh places have a level-up equivalent (GetMonEvolution, MapHeader_GetMapEvolutionMethod).
//  Mystri   : the game has a second visit for a second event Arceus; the same Arceus opens it until the three are caught.
// ---------------------------------------------------------------------------------------------
#include "constants/map_sections.h"
#include "constants/maps.h"
#include "platform_pc/dex_extra_pc.h"
int pc_qol_dex_enabled(void);

enum {
#define P(id, name, how, ...) DXP_##id,
    DEX_PLACES(P)
#undef P
};
static const struct { u8 how; u16 map[10]; } sDexPlace[] = {
#define P(id, name, how, ...) { how, { __VA_ARGS__ } },
    DEX_PLACES(P)
#undef P
};
static const struct { u16 species; u8 place, kind, percent, level; } sDexExtra[] = {
#define X(sp, name, place, kind, percent, level) { SPECIES_##sp, DXP_##place, kind, percent, level },
    DEX_EXTRA(X)
#undef X
};

static u32 qdex_rand(u32 n) {   // own xorshift: the game's RNG stream is untouched
    static u32 rng;
    if (rng == 0) {
        rng = (u32)time(NULL) * 2654435761u | 1;
    }
    rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
    return (rng >> 8) % n;
}

// Pokedex of the loaded save: 1 caught, 0 not yet, -1 no save.
int pc_qol_dex_caught(int species) {
    if (sFieldSysPtr == NULL || sFieldSysPtr->saveData == NULL) {
        return -1;
    }
    return Pokedex_CheckMonCaughtFlag(Save_Pokedex_Get(sFieldSysPtr->saveData), (u16)species) != 0;
}
int pc_qol_dex_count(void) {
    if (sFieldSysPtr == NULL || sFieldSysPtr->saveData == NULL) {
        return -1;
    }
    int n = 0;
    for (int s = 1; s <= SPECIES_ARCEUS; s++) {
        n += pc_qol_dex_caught(s);
    }
    return n;
}

static BOOL qdex_open(int i) {
    if (sDexExtra[i].kind != DX_LEGEND) {
        return Pokedex_GetNatDexFlag(Save_Pokedex_Get(sFieldSysPtr->saveData));
    }
    if (PlayerProfile_CountBadges(Save_PlayerData_GetProfile(sFieldSysPtr->saveData)) < 16 || pc_qol_dex_caught(sDexExtra[i].species)) {
        return FALSE;
    }
    return sDexExtra[i].species != SPECIES_REGIGIGAS
        || (pc_qol_dex_caught(SPECIES_REGIROCK) && pc_qol_dex_caught(SPECIES_REGICE) && pc_qol_dex_caught(SPECIES_REGISTEEL));
}

// FieldSystem_GenerateRegularEncounter (src/field/encounter_check.c), after the slot was drawn. how = DX_LAND / SURF / FISH.
// PHG_TEST_EXTRA=SPECIES makes that one certain (still only where and when it can appear).
static int sDexTest, sDexDrawn;
void pc_qol_extra_mon(int how, u16 *species, u8 *level) {
    if (sFieldSysPtr == NULL || !pc_qol_dex_enabled()) {
        return;
    }
    int map = qmap(), roll = (int)qdex_rand(100);
    const char *e = getenv("PHG_TEST_EXTRA");
    int test = sDexTest != 0 ? sDexTest : e != NULL ? atoi(e) : 0;
    sDexDrawn = 0;
    for (unsigned i = 0; i < sizeof sDexExtra / sizeof sDexExtra[0]; i++) {
        BOOL here = FALSE;
        for (int m = 0; m < 10 && sDexPlace[sDexExtra[i].place].map[m] != 0; m++) {
            here |= sDexPlace[sDexExtra[i].place].map[m] == map;
        }
        if (!here || !(sDexPlace[sDexExtra[i].place].how & how) || !qdex_open((int)i)) {
            continue;
        }
        if (test > 0 ? test == sDexExtra[i].species : roll < sDexExtra[i].percent) {
            *species = sDexExtra[i].species;
            if (sDexExtra[i].level != 0) {
                *level = sDexExtra[i].level;
            }
            sDexDrawn = *species;
            if (sDexTest == 0) pc_log("qol: extra encounter %u lv %u (map %d)", (unsigned)*species, (unsigned)*level, map);
            return;
        }
        roll -= sDexExtra[i].percent;
    }
}

// Rock Smash (src/field/rock_smash_item.c)
u16 pc_qol_rock_item(u16 item) {
    static const u16 cliff[] = { ITEM_ROOT_FOSSIL, ITEM_CLAW_FOSSIL, ITEM_SKULL_FOSSIL, ITEM_ARMOR_FOSSIL };
    if (!pc_qol_dex_enabled()) {
        return item;
    }
    if (item == ITEM_HELIX_FOSSIL || item == ITEM_DOME_FOSSIL) {
        return qdex_rand(2) ? ITEM_HELIX_FOSSIL : ITEM_DOME_FOSSIL;
    }
    if (item == ITEM_ROOT_FOSSIL || item == ITEM_CLAW_FOSSIL) {
        return cliff[qdex_rand(4)];
    }
    return item;
}

// MapHeader_GetMapEvolutionMethod (src/map_header.c): the moss rock, the ice rock and the magnetic field of Sinnoh
int pc_qol_map_evolution(u32 map) {
    if (!pc_qol_dex_enabled()) {
        return EVO_NONE;
    }
    switch (map) {
    case MAP_ILEX_FOREST:
        return EVO_ETERNA;
    case MAP_ICE_PATH_1F:
    case MAP_ICE_PATH_B1F:
    case MAP_ICE_PATH_B2F:
    case MAP_ICE_PATH_B3F:
        return EVO_ROUTE217;
    case MAP_ROUTE_10:
    case MAP_ROUTE_10_POWER_PLANT_REPAIRED:
        return EVO_CORONET;
    }
    return EVO_NONE;
}

// ScrCmd_FollowerPokeIsEventTrigger with an Arceus (src/scrcmd_c.c). VAR_UNK_4102 = the kind of Arceus already used (1 movie gift,
// 2 Hall of Origin): the next visit asks for the other kind. -1 = the original answer.
static BOOL qtrio_complete(void) {
    return pc_qol_dex_caught(SPECIES_DIALGA) && pc_qol_dex_caught(SPECIES_PALKIA) && pc_qol_dex_caught(SPECIES_GIRATINA);
}
int pc_qol_arceus_event(BOOL hallOfOrigin) {
    if (sFieldSysPtr == NULL || !pc_qol_dex_enabled() || qtrio_complete()) {
        return -1;
    }
    u16 used = *GetVarPointer(sFieldSysPtr, VAR_UNK_4102);
    return used == 1 || used == 2 ? hallOfOrigin == (used == 1) : -1;
}
// PHG_TEST_DRAW=N: on every map with extras, the real encounter code draws each of them once and then N encounters freely.
int pc_test_draw_encounter(FieldSystem *fieldSystem, int how);
static void qdex_test(int map) {
    static int last = -1;
    const char *e = getenv("PHG_TEST_DRAW");
    if (e == NULL || map == last) {
        return;
    }
    if (last == -1) {   // once: every evolution that needs the port's rules, and one that must not happen
        static const struct { u16 from, item, to; u8 level, friendship; u16 map; } evo[] = {
            { SPECIES_KADABRA, 0, SPECIES_ALAKAZAM, 36, 0, 0 }, { SPECIES_MACHOKE, 0, SPECIES_MACHAMP, 36, 0, 0 },
            { SPECIES_GRAVELER, 0, SPECIES_GOLEM, 36, 0, 0 }, { SPECIES_HAUNTER, 0, SPECIES_GENGAR, 40, 0, 0 },
            { SPECIES_POLIWHIRL, ITEM_KINGS_ROCK, SPECIES_POLITOED, 30, 0, 0 }, { SPECIES_SLOWPOKE, ITEM_KINGS_ROCK, SPECIES_SLOWKING, 40, 0, 0 },
            { SPECIES_ONIX, ITEM_METAL_COAT, SPECIES_STEELIX, 20, 0, 0 }, { SPECIES_SCYTHER, ITEM_METAL_COAT, SPECIES_SCIZOR, 20, 0, 0 },
            { SPECIES_SEADRA, ITEM_DRAGON_SCALE, SPECIES_KINGDRA, 40, 0, 0 }, { SPECIES_PORYGON, ITEM_UPGRADE, SPECIES_PORYGON2, 20, 0, 0 },
            { SPECIES_PORYGON2, ITEM_DUBIOUS_DISC, SPECIES_PORYGON_Z, 20, 0, 0 }, { SPECIES_RHYDON, ITEM_PROTECTOR, SPECIES_RHYPERIOR, 50, 0, 0 },
            { SPECIES_ELECTABUZZ, ITEM_ELECTIRIZER, SPECIES_ELECTIVIRE, 40, 0, 0 }, { SPECIES_MAGMAR, ITEM_MAGMARIZER, SPECIES_MAGMORTAR, 40, 0, 0 },
            { SPECIES_DUSCLOPS, ITEM_REAPER_CLOTH, SPECIES_DUSKNOIR, 40, 0, 0 }, { SPECIES_CLAMPERL, ITEM_DEEPSEATOOTH, SPECIES_HUNTAIL, 20, 0, 0 },
            { SPECIES_CLAMPERL, ITEM_DEEPSEASCALE, SPECIES_GOREBYSS, 20, 0, 0 }, { SPECIES_FEEBAS, 0, SPECIES_MILOTIC, 20, 220, 0 },
            { SPECIES_EEVEE, 0, SPECIES_LEAFEON, 20, 0, MAP_ILEX_FOREST }, { SPECIES_EEVEE, 0, SPECIES_GLACEON, 20, 0, MAP_ICE_PATH_B2F },
            { SPECIES_MAGNETON, 0, SPECIES_MAGNEZONE, 40, 0, MAP_ROUTE_10 }, { SPECIES_NOSEPASS, 0, SPECIES_PROBOPASS, 40, 0, MAP_ROUTE_10 },
            { SPECIES_KADABRA, 0, 0, 35, 0, 0 }, { SPECIES_ONIX, 0, 0, 60, 0, 0 }, { SPECIES_EEVEE, 0, 0, 20, 0, 0 }, { SPECIES_FEEBAS, 0, 0, 20, 219, 0 },
            { SPECIES_SLOWPOKE, 0, SPECIES_SLOWBRO, 37, 0, 0 },
        };
        Pokemon *mon = AllocMonZeroed(HEAP_ID_FIELD2);
        for (unsigned i = 0; i < sizeof evo / sizeof evo[0]; i++) {
            int method = 0;
            CreateMon(mon, evo[i].from, evo[i].level, 0x20, FALSE, 0, OT_ID_PLAYER_ID, 0);
            SetMonData(mon, MON_DATA_HELD_ITEM, &evo[i].item);
            u8 friendship = evo[i].friendship;
            SetMonData(mon, MON_DATA_FRIENDSHIP, &friendship);
            int to = GetMonEvolution(NULL, mon, EVOCTX_LEVELUP, MapHeader_GetMapEvolutionMethod(evo[i].map), &method);
            pc_log("draw: evolution %d + item %d -> %d %s", evo[i].from, evo[i].item, to, to == evo[i].to ? "ok" : "WRONG");
        }
        Heap_Free(mon);
    }
    last = map;
    int hows = 0;
    for (unsigned i = 0; i < sizeof sDexExtra / sizeof sDexExtra[0]; i++) {
        for (int m = 0; m < 10 && sDexPlace[sDexExtra[i].place].map[m] != 0; m++) {
            if (sDexPlace[sDexExtra[i].place].map[m] == map) {
                sDexTest = sDexExtra[i].species;
                hows |= sDexPlace[sDexExtra[i].place].how;
                int got = 0;
                for (int t = 0; t < 40 && got != sDexTest; t++) {   // fishing does not always bite
                    got = pc_test_draw_encounter(sFieldSysPtr, sDexPlace[sDexExtra[i].place].how);
                }
                pc_log("draw: map %d species %d %s", map, sDexTest, got == sDexTest ? "ok" : "MISSING");
            }
        }
    }
    sDexTest = -1;
    for (int how = 1; how <= 4; how <<= 1) {
        int n = atoi(e), all = 0, extra = 0;
        for (int t = 0; (hows & how) && t < n; t++) {
            sDexDrawn = 0;
            if (pc_test_draw_encounter(sFieldSysPtr, how) != 0) {
                all++;
                extra += sDexDrawn != 0;
            }
        }
        if (all > 0) {
            pc_log("draw: map %d how %d: %d extras in %d encounters", map, how, extra, all);
        }
    }
    sDexTest = 0;
}

// Port menu > Ajuda: today's swarm. Returns its place in DEX_SWARM_PLACES, -1 = no swarms yet (they start with the National Dex).
int pc_qol_swarm(int *species) {
    if (sFieldSysPtr == NULL || sFieldSysPtr->saveData == NULL || !RoamerSave_OutbreakActive(Save_Roamers_Get(sFieldSysPtr->saveData))) {
        return -1;
    }
    u32 rand = Roamers_GetRand(Save_Roamers_Get(sFieldSysPtr->saveData), 2);
    u16 map, mon;
    GetSwarmInfoFromRand(rand, &map, &mon);
    *species = mon;
    return rand % 20;
}

// PHG_TEST_SOURCES=1: what depends on one mechanism, with the real encounter code. At once, the 20 swarm places; and each time the
// radio starts Hoenn or Sinnoh Sounds, every map with grass.
static void qsource_test(void) {
    static int swarms, sounds;
    if (getenv("PHG_TEST_SOURCES") == NULL || sFieldSysPtr->taskman != NULL) {
        return;
    }
    enum RadioMusicPlayingSeq seq = GetRadioMusicPlayingSeq();
    const int sound = seq == RADIO_MUSIC_SEQ_HOENN_SOUNDS ? 1 : seq == RADIO_MUSIC_SEQ_SINNOH_SOUNDS ? 2 : 0;
    if (swarms && (sound == 0 || sound == sounds)) {
        return;
    }
    EncounterData *enc = MapEvents_GetLoadedEncTable(sFieldSysPtr), keep = *enc;
    const u32 map = sFieldSysPtr->location->mapId;
    RoamerSaveData *roamers = Save_Roamers_Get(sFieldSysPtr->saveData), keepRoamers = *roamers;
    if (!swarms) {
        swarms = 1;
        RoamerSave_SetOutbreakActive(sFieldSysPtr->saveData);
        for (int i = 0; i < 20; i++) {
            u16 place, species;
            GetSwarmInfoFromRand(i, &place, &species);
            roamers->rand[1] = i;
            sFieldSysPtr->location->mapId = place;
            WildEncounters_ReadFromNarc(enc, place);
            int how = IsSwarmEncounterFromRand(i, place, 0) ? 1 : IsSwarmEncounterFromRand(i, place, 1) ? 2 : 4, got = 0;
            for (int t = 0; t < 200; t++) {
                got += pc_test_draw_encounter(sFieldSysPtr, how) == species;
            }
            pc_log("draw: swarm %d map %d how %d species %d: %d of 200 %s", i, place, how, species, got, got ? "ok" : "MISSING");
        }
        // Version exclusives: every line of the help table, with its chance
        static const struct { u16 species, map; u8 how, time; s16 on, off; s8 swarm; } excl[] = {
#define X(sp, name, place, map, how, time, when, on, off, swarm) { SPECIES_##sp, MAP_##map, how, time, on, off, swarm },
            DEX_EXCL_HG(X) DEX_EXCL_SS(X)
#undef X
        };
        for (unsigned i = 0; i < sizeof excl / sizeof excl[0]; i++) {
            const int want = pc_qol_hg_excl_enabled() ? excl[i].on : excl[i].off, all = 4000;
            int got = 0;
            roamers->rand[1] = excl[i].swarm >= 0 ? excl[i].swarm : 0;
            sFieldSysPtr->location->mapId = excl[i].map;
            WildEncounters_ReadFromNarc(enc, excl[i].map);
            const u16 *slots = excl[i].time == 0 ? enc->landSlots.species_morn : excl[i].time == 1 ? enc->landSlots.species_day : enc->landSlots.species_nite;
            u16 now[NUM_ENCOUNTERS_LAND];
            memcpy(now, slots, sizeof now);
            memcpy(enc->landSlots.species_morn, now, sizeof now);
            memcpy(enc->landSlots.species_day, now, sizeof now);
            memcpy(enc->landSlots.species_nite, now, sizeof now);
            for (int t = 0; t < all; t++) {
                got += pc_test_draw_encounter(sFieldSysPtr, excl[i].how) == excl[i].species;
            }
            const int per = got * 1000 / all, off = per > want ? per - want : want - per;
            pc_log("draw: exclusive species %d map %d: %d.%d%%, table %d.%d%% %s", excl[i].species, excl[i].map, per / 10, per % 10, want / 10, want % 10,
                off <= 10 + want / 6 && (want == 0) == (got == 0) ? "ok" : "MISSING");
        }
        // Safari Zone: every line of the help table
        static const struct { u16 species; u8 area, n[4], days; } safari[] = {
#define X(sp, name, area, plains, forest, peak, water, days) { SPECIES_##sp, area, { plains, forest, peak, water }, days },
            DEX_SAFARI(X)
#undef X
        };
        static const u8 object[4] = { SAFARI_ZONE_OBJECTID_RED_FLOWER, SAFARI_ZONE_OBJECTID_TREE, SAFARI_ZONE_OBJECTID_SMALL_ROCK, SAFARI_ZONE_OBJECTID_PUDDLE };
        static SafariZoneAreaSet set;
        for (unsigned i = 0; i < sizeof safari / sizeof safari[0]; i++) {
            int n = 0, when = 0;
            memset(&set, 0, sizeof set);
            for (int t = 0; t < 4; t++) {
                for (int k = 0; k < safari[i].n[t]; k++) {
                    set.areas[0].objects[n++].id = object[t];
                }
            }
            set.areas[0].area_no = safari[i].area - 1;
            set.areas[0].active_object_count = n;
            set.areaLevels[safari[i].area - 1] = safari[i].days;
            for (int tod = 0; tod < 3; tod++) {
                for (int kind = 0; kind < NUM_SAFARI_ENCOUNTER_TYPES; kind++) {
                    EncounterSlot *slots = SafariZoneAreaSet_LoadAreaEncounters(&set, 0, kind, tod, HEAP_ID_FIELD1);
                    for (int k = 0; k < NUM_ENCOUNTERS_SAFARI; k++) {
                        when |= (slots[k].species == safari[i].species) << (tod * 8 + kind);
                    }
                    Heap_Free(slots);
                }
            }
            pc_log("draw: safari species %d area %d objects %d days %d when %06x %s", safari[i].species, safari[i].area, n, safari[i].days, when,
                n <= SAFARI_ZONE_MAX_OBJECTS && when ? "ok" : "MISSING");
        }
    } else {
        sounds = sound;
        int maps = 0, missing = 0;
        for (int m = 1; m < 540; m++) {
            if (!MapHeader_HasWildEncounters(m)) {
                continue;
            }
            WildEncounters_ReadFromNarc(enc, m);
            const u16 *want = sound == 1 ? enc->hoennSoundsSpecies : enc->sinnohSoundsSpecies;
            if (enc->encounterRate_walking == 0 || want[0] == 0) {
                continue;
            }
            sFieldSysPtr->location->mapId = m;
            int got = 0;
            for (int t = 0; t < 200 && got != 3; t++) {
                int s = pc_test_draw_encounter(sFieldSysPtr, 1);
                got |= (s == want[0]) | (s == want[1]) << 1;
            }
            maps++;
            missing += got != 3;
            pc_log("draw: sound %d map %d species %d %d %s", sound, m, want[0], want[1], got == 3 ? "ok" : "MISSING");
        }
        pc_log("draw: sound %d: %d maps, %d missing", sound, maps, missing);
    }
    *enc = keep;
    *roamers = keepRoamers;
    sFieldSysPtr->location->mapId = map;
}

static void qtrio_tick(int map) {
    qsource_test();
    qdex_test(map);
    u16 *scene = GetVarPointer(sFieldSysPtr, VAR_SCENE_SINJOH_MYSTRI_ROOM);
    if (*scene == 14 && pc_qol_dex_enabled() && !qtrio_complete()
        && map != MAP_SINJOH_RUINS_EXTERIOR && map != MAP_SINJOH_RUINS_MYSTRI_STAGE && map != MAP_SINJOH_RUINS_CABIN) {
        *scene = 10;   // the second visit is over: open it again
        pc_log("qol: Mystri Stage open again");
    }
}
