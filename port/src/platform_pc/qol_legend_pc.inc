// ---------------------------------------------------------------------------------------------
// PC port: "Qualidade de vida" legendary quests (each its own toggle, config.ini [qol], default OFF).
// Included by src/field_system.c inside its PLATFORM_PC block (needs sFieldSysPtr, pc_log, flags/bag APIs).
//
//  Tower    : the other version's Embedded Tower legendary (SoulSilver: Kyogre / BLUE ORB, HeartGold: Groudon /
//             RED ORB). 8 badges -> orb; the only door of the tower (Route 47) leads to its room until it is caught,
//             then the native order (own legendary, Rayquaza) comes back. The room behaves like the other version
//             (ScrCmd_GetGameVersion) and never changes the native legendary's state, even across a save.
//  Latias/os: Champion -> ENIGMA STONE + event key 0 (Steven, Pewter City). After the first one is caught
//             (VAR_UNK_4083 == 5; 4 means it got away) the event is replayed once as in the other version.
//  Celebi   : 8 badges + Radio Tower cleared -> the Ilex Forest shrine launches a fateful Celebi lv30 battle.
//  Arceus   : Champion + Red beaten -> Unown lore in the Ruins of Alph hall, fateful Arceus lv80 battle.
//
// Save flags used (were FLAG_UNK_B50..B58, verified unused: no script/.c/.h/.json reference them):
// ---------------------------------------------------------------------------------------------
#define FLAG_QOL_KYOGRE_ORB_GIVEN      0xB50   // Blue Orb delivered
#define FLAG_QOL_LATI_STONE_GIVEN      0xB52   // Enigma Stone + event key delivered
#define FLAG_QOL_LATI_ROUND2           0xB53   // second round (the other Lati) is active
#define FLAG_QOL_LATI_ROUND2_DONE      0xB54   // second round finished
#define FLAG_QOL_CELEBI_DONE           0xB55   // Celebi caught
#define FLAG_QOL_ARCEUS_LORE_SHOWN     0xB56   // Unown lore shown at least once
#define FLAG_QOL_ARCEUS_DONE           0xB57   // Arceus caught
#define FLAG_QOL_TOWER_SCENE_BIT0      0xB59   // ..0xB5C: VAR_SCENE_EMBEDDED_TOWER before entering the room (4 bits)
#define FLAG_QOL_TOWER_SAVED_18B       0xB5D   // FLAG_BEAT_OR_ESCAPED_FROM_GROUDON_OR_KYOGRE before entering the room
#define FLAG_QOL_TOWER_IN_ROOM         0xB5E   // the two values above are waiting to be restored

#include "sys_vars.h"
int pc_qol_kyogre_enabled(void);
int pc_qol_lati_enabled(void);
int pc_qol_celebi_enabled(void);
int pc_qol_arceus_enabled(void);

// Embedded Tower: "other" = the legendary of the other version, "native" = the one this version already has.
#define QMAP_ROUTE_47      151
#define QMAP_PEWTER        51
#define QMAP_GROUDON_ROOM  524
#define QMAP_KYOGRE_ROOM   525
#define QTOWER_OTHER_ROOM   (GAME_VERSION == VERSION_SOULSILVER ? QMAP_KYOGRE_ROOM : QMAP_GROUDON_ROOM)
#define QTOWER_NATIVE_ROOM  (GAME_VERSION == VERSION_SOULSILVER ? QMAP_GROUDON_ROOM : QMAP_KYOGRE_ROOM)
#define QTOWER_OTHER_WARP   (GAME_VERSION == VERSION_SOULSILVER ? 5 : 4)   // Route 47 warp events 4/5/6
#define QTOWER_ORB          (GAME_VERSION == VERSION_SOULSILVER ? ITEM_BLUE_ORB : ITEM_RED_ORB)
#define QTOWER_OTHER_CAUGHT (GAME_VERSION == VERSION_SOULSILVER ? FLAG_CAUGHT_KYOGRE : FLAG_CAUGHT_GROUDON)
#define QTOWER_NATIVE_CAUGHT (GAME_VERSION == VERSION_SOULSILVER ? FLAG_CAUGHT_GROUDON : FLAG_CAUGHT_KYOGRE)
#define QOTHER_VERSION      (GAME_VERSION == VERSION_SOULSILVER ? VERSION_HEARTGOLD : VERSION_SOULSILVER)
#define QMAP_ILEX_FOREST  117
#define QMAP_ALPH_HALL    315

static void qtrio_tick(int map);
static const char *sQQueue[6];
static int sQN, sQI;
static int sQAction;   // 0 none, 1 celebi battle, 2 arceus battle
static BOOL sQCelebiPending;
static u32 sQWin;
static BOOL sQArceusSeen;       // the hall already answered during this visit

static int qmap(void) {
    return (sFieldSysPtr != NULL && sFieldSysPtr->location != NULL) ? (int)sFieldSysPtr->location->mapId : -1;
}
static void qpush(const char *m) {
    if (sQN < 6) {
        sQQueue[sQN++] = m;
    }
}
static BOOL qred(void) {
    return *GetVarPointer(sFieldSysPtr, VAR_UNK_40FD) == 1;
}

// ---- hooks ------------------------------------------------------------------------------------
static BOOL qtower_active(void) {   // option on, orb in the bag, not caught yet
    if (sFieldSysPtr == NULL || !pc_qol_kyogre_enabled()) {
        return FALSE;
    }
    SaveVarsFlags *f = Save_VarsFlags_Get(sFieldSysPtr->saveData);
    return !CheckScriptFlag(f, QTOWER_OTHER_CAUGHT)
        && Bag_HasItem(Save_Bag_Get(sFieldSysPtr->saveData), QTOWER_ORB, 1, HEAP_ID_FIELD2);
}

static BOOL qlati_round2_active(void) {
    SaveVarsFlags *f = Save_VarsFlags_Get(sFieldSysPtr->saveData);
    return pc_qol_lati_enabled() && CheckScriptFlag(f, FLAG_QOL_LATI_ROUND2);
}

// ScrCmd_GetGameVersion: the version this script must see. offset = position inside the map's script file.
int pc_qol_script_version(int version, u32 offset) {
    int map = qmap();
    if (map == QTOWER_OTHER_ROOM && qtower_active()) {
        return QOTHER_VERSION;
    }
    // Pewter City: everything from 0x300 on is the Lati event; before it is the old man with the wing
    if (map == QMAP_PEWTER && offset >= 0x300 && qlati_round2_active()) {
        return QOTHER_VERSION;
    }
    return version;
}

// ScrCmd_MoveWarp: Route 47 has one door and three warps on it (4 Groudon, 5 Kyogre, 6 Rayquaza); the unused
// ones are parked at z 385. While the quest is active the door belongs to the other version's room.
u16 pc_qol_tower_door(u16 warpId, u16 z) {
    if (qmap() != QMAP_ROUTE_47 || warpId < 4 || warpId > 6 || !qtower_active()) {
        return z;
    }
    return warpId == QTOWER_OTHER_WARP ? 389 : 385;
}

static void qtower_restore(FieldSystem *fs) {
    SaveVarsFlags *f = Save_VarsFlags_Get(fs->saveData);
    if (!CheckScriptFlag(f, FLAG_QOL_TOWER_IN_ROOM)) {
        return;
    }
    u16 scene = 0;
    for (int i = 0; i < 4; i++) {
        scene |= (u16)((CheckScriptFlag(f, FLAG_QOL_TOWER_SCENE_BIT0 + i) ? 1 : 0) << i);
    }
    *GetVarPointer(fs, VAR_SCENE_EMBEDDED_TOWER) = scene;
    if (CheckScriptFlag(f, FLAG_QOL_TOWER_SAVED_18B)) {
        SetScriptFlag(f, FLAG_BEAT_OR_ESCAPED_FROM_GROUDON_OR_KYOGRE);
    } else {
        ClearScriptFlag(f, FLAG_BEAT_OR_ESCAPED_FROM_GROUDON_OR_KYOGRE);
    }
    ClearScriptFlag(f, FLAG_QOL_TOWER_IN_ROOM);
    pc_log("qol: tower state restored (scene %u)", (unsigned)scene);
}

// Called before the map's OnTransition script (src/script_manager.c TryStartMapScriptByType).
void pc_qol_legend_on_transition(FieldSystem *fs) {
    if (fs == NULL || fs->location == NULL || sFieldSysPtr == NULL) {
        return;
    }
    SaveVarsFlags *f = Save_VarsFlags_Get(fs->saveData);
    u16 *scene = GetVarPointer(fs, VAR_SCENE_EMBEDDED_TOWER);
    int map = (int)fs->location->mapId;
    if (map != QTOWER_OTHER_ROOM) {
        qtower_restore(fs);
        // The original brings a lost native legendary back only while the other one is not caught (never a
        // question with one version alone): bring it back here.
        if (map == QTOWER_NATIVE_ROOM && pc_qol_kyogre_enabled() && CheckGameClearFlag(f)
            && CheckScriptFlag(f, QTOWER_OTHER_CAUGHT) && !CheckScriptFlag(f, QTOWER_NATIVE_CAUGHT)) {
            ClearScriptFlag(f, FLAG_BEAT_OR_ESCAPED_FROM_GROUDON_OR_KYOGRE);
        }
        return;
    }
    if (!qtower_active()) {
        return;
    }
    if (!CheckScriptFlag(f, FLAG_QOL_TOWER_IN_ROOM)) {
        for (int i = 0; i < 4; i++) {
            if ((*scene >> i) & 1) {
                SetScriptFlag(f, FLAG_QOL_TOWER_SCENE_BIT0 + i);
            } else {
                ClearScriptFlag(f, FLAG_QOL_TOWER_SCENE_BIT0 + i);
            }
        }
        if (CheckScriptFlag(f, FLAG_BEAT_OR_ESCAPED_FROM_GROUDON_OR_KYOGRE)) {
            SetScriptFlag(f, FLAG_QOL_TOWER_SAVED_18B);
        } else {
            ClearScriptFlag(f, FLAG_QOL_TOWER_SAVED_18B);
        }
        SetScriptFlag(f, FLAG_QOL_TOWER_IN_ROOM);
    }
    if (*scene >= 4) {
        *scene = 3;   // from 4 on the room script leaves its legendary hidden
    }
    ClearScriptFlag(f, FLAG_BEAT_OR_ESCAPED_FROM_GROUDON_OR_KYOGRE);
    pc_log("qol: tower room prepared");
}

// ScrCmd_FollowerPokeIsEventTrigger(EVENT_CELEBI) with result 0 at the Ilex shrine: arm the Celebi quest.
void pc_qol_legend_shrine_check(void) {
    if (sFieldSysPtr == NULL || !pc_qol_celebi_enabled() || qmap() != QMAP_ILEX_FOREST) {
        return;
    }
    SaveVarsFlags *f = Save_VarsFlags_Get(sFieldSysPtr->saveData);
    if (pc_qol_has_8_badges() && CheckScriptFlag(f, FLAG_BEAT_RADIO_TOWER_ROCKETS) && !CheckScriptFlag(f, FLAG_QOL_CELEBI_DONE)) {
        sQCelebiPending = TRUE;
    }
}

// ---- battle task ------------------------------------------------------------------------------
static u16 sQSpecies, sQLevel;
static BOOL PcLegendTask_Battle(TaskManager *taskman) {
    u32 *state = TaskManager_GetStatePtr(taskman);
    if (*state == 0) {
        *state = 1;
        SetupAndStartFatefulWildBattle(taskman, sQSpecies, (u8)sQLevel, &sQWin, TRUE);
        return FALSE;
    }
    return TRUE;
}
static void qstart_battle(u16 species, u16 level) {
    sQSpecies = species;
    sQLevel = level;
    pc_log("qol: legend battle %u lv %u", (unsigned)species, (unsigned)level);
    FieldSystem_CreateTask(sFieldSysPtr, PcLegendTask_Battle, NULL);
}

// ---- test aid: PHG_TEST_LEGEND=badges,badges16,natdex,regis,champion,red,rockets,lati4,lead,solo (applied once) -------------------
static void qcheat(void) {
    static int done;
    const char *e = getenv("PHG_TEST_LEGEND");
    if (e != NULL && strstr(e, "surf") && sFieldSysPtr->taskman == NULL && sFieldSysPtr->playerAvatar != NULL
        && PlayerAvatar_GetState(sFieldSysPtr->playerAvatar) != PLAYER_STATE_SURFING) {
        PlayerAvatar_SetState(sFieldSysPtr->playerAvatar, PLAYER_STATE_SURFING);   // also after a warp
    }
    if (done || e == NULL) {
        return;
    }
    done = 1;
    SaveVarsFlags *f = Save_VarsFlags_Get(sFieldSysPtr->saveData);
    if (strstr(e, "badges")) {
        PlayerProfile *p = Save_PlayerData_GetProfile(sFieldSysPtr->saveData);
        for (int i = 0; i < 8; i++) {
            PlayerProfile_SetBadgeFlag(p, i);
        }
    }
    if (strstr(e, "badges16")) {
        PlayerProfile *p = Save_PlayerData_GetProfile(sFieldSysPtr->saveData);
        for (int i = 8; i < 16; i++) {
            PlayerProfile_SetBadgeFlag(p, i);
        }
    }
    if (strstr(e, "natdex")) {
        Pokedex_SetNatDexFlag(Save_Pokedex_Get(sFieldSysPtr->saveData));
        RoamerSave_SetOutbreakActive(sFieldSysPtr->saveData);   // Prof. Oak enables both
    }
    if (strstr(e, "regis")) {
        static const u16 regi[] = { SPECIES_REGIROCK, SPECIES_REGICE, SPECIES_REGISTEEL };
        Pokemon *mon = AllocMonZeroed(HEAP_ID_FIELD2);
        for (int i = 0; i < 3; i++) {
            CreateMon(mon, regi[i], 50, 0x20, FALSE, 0, OT_ID_PLAYER_ID, 0);
            Pokedex_SetMonCaughtFlag(Save_Pokedex_Get(sFieldSysPtr->saveData), mon);
        }
        Heap_Free(mon);
    }
    if (strstr(e, "champion")) {
        SetGameClearFlag(f);
    }
    if (strstr(e, "red")) {
        *GetVarPointer(sFieldSysPtr, VAR_UNK_40FD) = 1;
    }
    if (strstr(e, "rockets")) {
        SetScriptFlag(f, FLAG_BEAT_RADIO_TOWER_ROCKETS);
    }
    if (strstr(e, "lati4")) {
        *GetVarPointer(sFieldSysPtr, VAR_UNK_4083) = 5;   // first round caught
    }
    Party *party = SaveArray_Party_Get(sFieldSysPtr->saveData);
    if (strstr(e, "lead") && Party_GetCount(party) > 1) {   // the last caught goes first
        Party_SwapSlots(party, 0, Party_GetCount(party) - 1);
    }
    if (strstr(e, "safari")) {   // the Safari Zone after Baoba's calls
        *GetVarPointer(sFieldSysPtr, VAR_UNK_4057) = 6;
        SafariZone_SetObjectUnlockLevel(Save_SafariZone_Get(sFieldSysPtr->saveData), 4);
    }
    if (strstr(e, "radio")) {   // the radio card
        SavePokegear_RegisterCard(SaveData_Pokegear_Get(sFieldSysPtr->saveData), GEARCARD_RADIO);
    }
    if (strstr(e, "solo")) {
        while (Party_GetCount(party) > 1) {
            Party_RemoveMon(party, Party_GetCount(party) - 1);
        }
    }
    pc_log("qol: test cheats applied (%s)", e);
}

// ---- Port menu > Ajuda: what this save already did (the ids are PC_HELP_* of platform_pc.h) ------------
int pc_qol_help_req(int id) {
    if (sFieldSysPtr == NULL || sFieldSysPtr->saveData == NULL) {
        return -1;
    }
    SaveVarsFlags *f = Save_VarsFlags_Get(sFieldSysPtr->saveData);
    BOOL round2 = CheckScriptFlag(f, FLAG_QOL_LATI_ROUND2);
    u16 lati = *GetVarPointer(sFieldSysPtr, VAR_UNK_4083);
    switch (id) {
    case 1:  return pc_qol_has_8_badges() != 0;
    case 2:  return CheckScriptFlag(f, FLAG_GOT_HM08) != 0;
    case 3:  return CheckGameClearFlag(f) != 0;
    case 4:  return qred() != 0;
    case 5:  return CheckScriptFlag(f, FLAG_BEAT_RADIO_TOWER_ROCKETS) != 0;
    case 6:  return CheckScriptFlag(f, QTOWER_OTHER_CAUGHT) != 0;
    case 7:  return CheckScriptFlag(f, QTOWER_NATIVE_CAUGHT) != 0;
    case 8:  return CheckScriptFlag(f, FLAG_CAUGHT_RAYQUAZA) != 0;
    case 9:  return round2 || lati == 5;
    case 10: return round2 && lati == 5;
    case 11: return Pokedex_CheckMonCaughtFlag(Save_Pokedex_Get(sFieldSysPtr->saveData), SPECIES_CELEBI) != 0;
    case 12: return *GetVarPointer(sFieldSysPtr, VAR_UNK_40FE) >= 4;
    case 13: return Pokedex_CheckMonCaughtFlag(Save_Pokedex_Get(sFieldSysPtr->saveData), SPECIES_ARCEUS) != 0;
    }
    if (id > 1000) {
        return Pokedex_CheckMonCaughtFlag(Save_Pokedex_Get(sFieldSysPtr->saveData), (u16)(id - 1000)) != 0;
    }
    return 0;
}

// ---- idle tick: returns the next modal message, or NULL --------------------------------------------
const char *pc_qol_legend_tick(void) {
    if (sFieldSysPtr == NULL) {
        return NULL;
    }
    if (sQI < sQN) {
        return sQQueue[sQI++];
    }
    sQN = sQI = 0;
    if (sQAction != 0) {
        int a = sQAction;
        sQAction = 0;
        if (a == 1) {
            qstart_battle(SPECIES_CELEBI, 30);
        } else if (a == 2) {
            qstart_battle(SPECIES_ARCEUS, 80);
        }
        return NULL;
    }
    qcheat();
    SaveVarsFlags *f = Save_VarsFlags_Get(sFieldSysPtr->saveData);
    Bag *bag = Save_Bag_Get(sFieldSysPtr->saveData);
    Pokedex *dex = Save_Pokedex_Get(sFieldSysPtr->saveData);
    int map = qmap();

    if (map != QTOWER_OTHER_ROOM) {
        qtower_restore(sFieldSysPtr);   // maps without a transition script
    }
    qtrio_tick(map);

    // 1) Embedded Tower: the other version's orb
    if (pc_qol_kyogre_enabled() && pc_qol_has_8_badges() && !CheckScriptFlag(f, FLAG_QOL_KYOGRE_ORB_GIVEN)) {
        if (Bag_AddItem(bag, QTOWER_ORB, 1, HEAP_ID_FIELD2)) {
            SetScriptFlag(f, FLAG_QOL_KYOGRE_ORB_GIVEN);
            pc_log("qol: tower orb given");
            qpush(GAME_VERSION == VERSION_SOULSILVER
                ? "O Sr. Pokémon te enviou um BLUE ORB! Dizem que algo desperta na Embedded Tower, na Route 47. Só se chega lá com Rock Climb."
                : "O Sr. Pokémon te enviou um RED ORB! Dizem que algo desperta na Embedded Tower, na Route 47. Só se chega lá com Rock Climb.");
        }
    }

    // 2) Latias / Latios
    if (pc_qol_lati_enabled() && CheckGameClearFlag(f)) {
        if (!CheckScriptFlag(f, FLAG_QOL_LATI_STONE_GIVEN)) {
            if (Bag_AddItem(bag, ITEM_ENIGMA_STONE, 1, HEAP_ID_FIELD2) || Bag_HasItem(bag, ITEM_ENIGMA_STONE, 1, HEAP_ID_FIELD2)) {
                Save_VarsFlags_SetEventKey(f, 0);
                SetScriptFlag(f, FLAG_QOL_LATI_STONE_GIVEN);
                pc_log("qol: Enigma Stone + event key 0");
                qpush("Você recebeu a ENIGMA STONE! Procure o Steven em Pewter City: ele sabe de algo sobre ela.");
            }
        } else if (!CheckScriptFlag(f, FLAG_QOL_LATI_ROUND2)) {
            u16 *v = GetVarPointer(sFieldSysPtr, VAR_UNK_4083);
            if (*v == 5) {   // first one caught (4 = got away: it comes back by itself in Pewter City)
                *v = 0;   // replay the original event once: Steven's house OnTransition re-arms it (stone + key still held)
                SetScriptFlag(f, FLAG_HIDE_PEWTER_CITY_LATIAS);
                SetScriptFlag(f, FLAG_HIDE_PEWTER_CITY_LATIOS);
                Save_VarsFlags_SetEventKey(f, 0);
                Bag_AddItem(bag, ITEM_ENIGMA_STONE, 1, HEAP_ID_FIELD2);   // no-op if still held
                SetScriptFlag(f, FLAG_QOL_LATI_ROUND2);
                pc_log("qol: Lati round 2 armed");
                qpush("A ENIGMA STONE brilha de novo... Steven comentou que existe um segundo Pokémon em Pewter City. Fale com ele.");
            }
        } else {
            BOOL caught = *GetVarPointer(sFieldSysPtr, VAR_UNK_4083) == 5;
            if (caught && !CheckScriptFlag(f, FLAG_QOL_LATI_ROUND2_DONE)) {
                SetScriptFlag(f, FLAG_QOL_LATI_ROUND2_DONE);
                pc_log("qol: Lati round 2 done");
            } else if (!caught) {
                ClearScriptFlag(f, FLAG_QOL_LATI_ROUND2_DONE);   // older builds set it when the second one got away
            }
        }
    }

    // 3) Celebi
    if (pc_qol_celebi_enabled()) {
        if (!CheckScriptFlag(f, FLAG_QOL_CELEBI_DONE) && Pokedex_CheckMonCaughtFlag(dex, SPECIES_CELEBI)) {
            SetScriptFlag(f, FLAG_QOL_CELEBI_DONE);
        }
        if (sQCelebiPending && !CheckScriptFlag(f, FLAG_QOL_CELEBI_DONE)) {
            qpush("O santuário brilha...");
            qpush("Uma presença da floresta responde ao seu chamado!");
            sQAction = 1;
        }
    }
    sQCelebiPending = FALSE;

    // 4) Arceus: Ruins of Alph hall, once per visit (leave and come back to try again)
    if (map != QMAP_ALPH_HALL) {
        sQArceusSeen = FALSE;
    }
    if (pc_qol_arceus_enabled()) {
        if (!CheckScriptFlag(f, FLAG_QOL_ARCEUS_DONE) && Pokedex_CheckMonCaughtFlag(dex, SPECIES_ARCEUS)) {
            SetScriptFlag(f, FLAG_QOL_ARCEUS_DONE);
        }
        if (map == QMAP_ALPH_HALL && !sQArceusSeen && sQAction == 0 && !CheckScriptFlag(f, FLAG_QOL_ARCEUS_DONE) && CheckGameClearFlag(f) && qred()) {
            qpush("Os UNOWN das ruínas despertam e se movem em silêncio...");
            qpush("Eles formam uma mensagem: A  R  C  E  U  S.");
            qpush("O ar vibra. Algo antigo, que existia antes do tempo, aparece diante de você!");
            SetScriptFlag(f, FLAG_QOL_ARCEUS_LORE_SHOWN);
            sQAction = 2;
            sQArceusSeen = TRUE;
        }
    }

    if (sQI < sQN) {
        return sQQueue[sQI++];
    }
    return NULL;
}
