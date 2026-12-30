/*
 * dex_extra_pc.h - every Pokemon in one save ([qol] complete_dex): the species HeartGold / SoulSilver have no source for,
 * and where the port puts them. One list for the game (qol_dex_pc.inc), the help pages (menu_help_pc.inc) and
 * tools/qol/dex_audit.py, which checks the whole Pokedex against the game data.
 */
#ifndef DEX_EXTRA_PC_H
#define DEX_EXTRA_PC_H

enum { DX_LAND = 1, DX_SURF = 2, DX_FISH = 4 };
enum { DX_STARTER, DX_RARE, DX_LEGEND };

/* P(id, name on the help page, how, maps...) */
#define DEX_PLACES(P) \
    P(ILEX,     "Ilex Forest",         DX_LAND, MAP_ILEX_FOREST) \
    P(BURNED,   "Burned Tower",        DX_LAND, MAP_BURNED_TOWER_1F, MAP_BURNED_TOWER_B1F) \
    P(RAGE,     "Lake of Rage (Surf)", DX_SURF, MAP_LAKE_OF_RAGE) \
    P(ICE,      "Ice Path",            DX_LAND, MAP_ICE_PATH_1F, MAP_ICE_PATH_B1F, MAP_ICE_PATH_B2F, MAP_ICE_PATH_B3F) \
    P(R40,      "Route 40 (Surf)",     DX_SURF, MAP_ROUTE_40) \
    P(R41,      "Route 41 (Surf)",     DX_SURF, MAP_ROUTE_41) \
    P(R44,      "Route 44 (pesca)",    DX_FISH, MAP_ROUTE_44) \
    P(R38,      "Route 38",            DX_LAND, MAP_ROUTE_38) \
    P(R48,      "Route 48",            DX_LAND, MAP_ROUTE_48) \
    P(R10,      "Route 10",            DX_LAND, MAP_ROUTE_10) \
    P(R43,      "Route 43",            DX_LAND, MAP_ROUTE_43) \
    P(BELL,     "Bell Tower",          DX_LAND, MAP_BELL_TOWER_2F, MAP_BELL_TOWER_3F, MAP_BELL_TOWER_4F, MAP_BELL_TOWER_5F, \
      MAP_BELL_TOWER_6F, MAP_BELL_TOWER_7F, MAP_BELL_TOWER_8F, MAP_BELL_TOWER_9F, MAP_BELL_TOWER_10F) \
    P(CERULEAN, "Cerulean Cave",       DX_LAND, MAP_CERULEAN_CAVE_1F, MAP_CERULEAN_CAVE_2F, MAP_CERULEAN_CAVE_B1F) \
    P(MOON,     "Mt. Moon",            DX_LAND, MAP_MOUNT_MOON, MAP_MOUNT_MOON_SQUARE_ENTRANCE) \
    P(DARK,     "Dark Cave",           DX_LAND, MAP_DARK_CAVE_ROUTE_31_SIDE, MAP_DARK_CAVE_ROUTE_45_SIDE) \
    P(CLIFF,    "Cliff Cave",          DX_LAND, MAP_CLIFF_CAVE) \
    P(MORTAR,   "Mt. Mortar",          DX_LAND, MAP_MOUNT_MORTAR_1F_ENTRANCE, MAP_MOUNT_MORTAR_1F_BACK, MAP_MOUNT_MORTAR_2F, MAP_MOUNT_MORTAR_B1F) \
    P(SILVER,   "Mt. Silver Cave",     DX_LAND, MAP_MOUNT_SILVER_CAVE_1F, MAP_MOUNT_SILVER_CAVE_2F, MAP_MOUNT_SILVER_CAVE_3F) \
    P(VICTORY,  "Victory Road",        DX_LAND, MAP_VICTORY_ROAD_1F, MAP_VICTORY_ROAD_2F, MAP_VICTORY_ROAD_3F) \
    P(PARK,     "National Park",       DX_LAND, MAP_NATIONAL_PARK)

/* X(species, name, place, kind, percent of the encounters there, level; 0 = the level of that place) */
#define DEX_EXTRA(X) \
    X(CHIKORITA,  "Chikorita",  ILEX,     DX_STARTER, 4, 0) \
    X(TREECKO,    "Treecko",    ILEX,     DX_STARTER, 4, 0) \
    X(TURTWIG,    "Turtwig",    ILEX,     DX_STARTER, 4, 0) \
    X(BULBASAUR,  "Bulbasaur",  ILEX,     DX_STARTER, 4, 0) \
    X(CYNDAQUIL,  "Cyndaquil",  BURNED,   DX_STARTER, 4, 0) \
    X(TORCHIC,    "Torchic",    BURNED,   DX_STARTER, 4, 0) \
    X(CHIMCHAR,   "Chimchar",   BURNED,   DX_STARTER, 4, 0) \
    X(CHARMANDER, "Charmander", BURNED,   DX_STARTER, 4, 0) \
    X(TOTODILE,   "Totodile",   RAGE,     DX_STARTER, 4, 0) \
    X(MUDKIP,     "Mudkip",     RAGE,     DX_STARTER, 4, 0) \
    X(PIPLUP,     "Piplup",     RAGE,     DX_STARTER, 4, 0) \
    X(SQUIRTLE,   "Squirtle",   RAGE,     DX_STARTER, 4, 0) \
    X(SKITTY,     "Skitty",     R38,      DX_RARE,    8, 0) \
    X(GLAMEOW,    "Glameow",    R38,      DX_RARE,    8, 0) \
    X(STUNKY,     "Stunky",     R38,      DX_RARE,    8, 0) \
    X(DRIFLOON,   "Drifloon",   R38,      DX_RARE,    8, 0) \
    X(CASTFORM,   "Castform",   R48,      DX_RARE,    8, 0) \
    X(KECLEON,    "Kecleon",    R48,      DX_RARE,    8, 0) \
    X(TROPIUS,    "Tropius",    R48,      DX_RARE,    8, 0) \
    X(WAILMER,    "Wailmer",    R40,      DX_RARE,    8, 0) \
    X(CARVANHA,   "Carvanha",   R40,      DX_RARE,    8, 0) \
    X(SHELLOS,    "Shellos",    R40,      DX_RARE,    8, 0) \
    X(FINNEON,    "Finneon",    R40,      DX_RARE,    8, 0) \
    X(FEEBAS,     "Feebas",     R44,      DX_RARE,   10, 0) \
    X(SNORUNT,    "Snorunt",    ICE,      DX_RARE,    8, 0) \
    X(SNOVER,     "Snover",     ICE,      DX_RARE,    8, 0) \
    X(SPIRITOMB,  "Spiritomb",  BELL,     DX_RARE,    5, 0) \
    X(ROTOM,      "Rotom",      R10,      DX_RARE,    5, 0) \
    X(MEW,        "Mew",        CERULEAN, DX_LEGEND,  5, 50) \
    X(DEOXYS,     "Deoxys",     CERULEAN, DX_LEGEND,  5, 50) \
    X(CRESSELIA,  "Cresselia",  MOON,     DX_LEGEND,  5, 50) \
    X(JIRACHI,    "Jirachi",    MOON,     DX_LEGEND,  5, 50) \
    X(DARKRAI,    "Darkrai",    DARK,     DX_LEGEND,  5, 50) \
    X(SHAYMIN,    "Shaymin",    PARK,     DX_LEGEND,  5, 50) \
    X(MANAPHY,    "Manaphy",    R41,      DX_LEGEND,  5, 50) \
    X(HEATRAN,    "Heatran",    VICTORY,  DX_LEGEND,  5, 50) \
    X(UXIE,       "Uxie",       R43,      DX_LEGEND,  5, 50) \
    X(MESPRIT,    "Mesprit",    R43,      DX_LEGEND,  5, 50) \
    X(AZELF,      "Azelf",      R43,      DX_LEGEND,  5, 50) \
    X(REGIROCK,   "Regirock",   CLIFF,    DX_LEGEND,  5, 50) \
    X(REGICE,     "Regice",     ICE,      DX_LEGEND,  5, 50) \
    X(REGISTEEL,  "Registeel",  MORTAR,   DX_LEGEND,  5, 50) \
    X(REGIGIGAS,  "Regigigas",  SILVER,   DX_LEGEND,  5, 70)

/* Species of the original game that have a single source, for the help and for the test PHG_TEST_SOURCES.
 * X(species, name, place, kind) */
enum { DX_SWARM = 10, DX_RADIO, DX_TREE };
#ifdef SOULSILVER
#define DEX_SWARM_9(X) X(MAWILE, "Mawile", "Route 9", DX_SWARM)
#define DEX_SWARM_3(X) X(GULPIN, "Gulpin", "Route 3", DX_SWARM)
#else
#define DEX_SWARM_9(X) X(SABLEYE, "Sableye", "Route 9", DX_SWARM)
#define DEX_SWARM_3(X) X(BALTOY, "Baltoy", "Route 3", DX_SWARM)
#endif
#define DEX_SOURCES(X) \
    X(POOCHYENA, "Poochyena", "Route 1", DX_SWARM) \
    DEX_SWARM_3(X) \
    DEX_SWARM_9(X) \
    X(BUNEARY, "Buneary", "Route 25", DX_SWARM) \
    X(RALTS, "Ralts", "Route 34", DX_SWARM) \
    X(SWABLU, "Swablu", "Route 45", DX_SWARM) \
    X(WINGULL, "Wingull", "Vermilion (Surf)", DX_SWARM) \
    X(CLAMPERL, "Clamperl", "Route 19 (Surf)", DX_SWARM) \
    X(LUVDISC, "Luvdisc", "Route 27 (Surf)", DX_SWARM) \
    X(RELICANTH, "Relicanth", "Route 12 (pesca)", DX_SWARM) \
    X(WHISMUR, "Whismur", "Quarta, Route 30", DX_RADIO) \
    X(PLUSLE, "Plusle", "Quarta, Route 29", DX_RADIO) \
    X(MINUN, "Minun", "Quarta, Route 29", DX_RADIO) \
    X(MAKUHITA, "Makuhita", "Quarta, Union Cave", DX_RADIO) \
    X(ABSOL, "Absol", "Quarta, Union Cave", DX_RADIO) \
    X(NUMEL, "Numel", "Quarta, Ilex Forest", DX_RADIO) \
    X(SPOINK, "Spoink", "Quarta, Ilex Forest", DX_RADIO) \
    X(CHATOT, "Chatot", "Quinta, Burned Tower", DX_RADIO) \
    X(EXEGGCUTE, "Exeggcute", "Route 29", DX_TREE) \
    X(PINECO, "Pineco", "Route 29", DX_TREE) \
    X(AIPOM, "Aipom", "Azalea Town", DX_TREE) \
    X(HERACROSS, "Heracross", "Azalea Town", DX_TREE) \
    X(STARLY, "Starly", "Pewter City", DX_TREE) \
    X(TAILLOW, "Taillow", "Cherrygrove City", DX_TREE) \
    X(BURMY, "Burmy", "Route 38", DX_TREE) \
    X(CHERUBI, "Cherubi", "National Park", DX_TREE)

/* The 20 swarm places, in the order of sSwarmMapLUT (src/swarm.c) */
#define DEX_SWARM_PLACES "Route 1", "Route 3", "Route 9", "Route 12, pescando", "Route 13", "Route 19, com Surf", "Route 32, pescando", "Route 25", \
    "Route 27, com Surf", "Route 34", "Route 35", "Route 38", "Route 44, pescando", "Route 45", "Route 47", "Mt. Mortar", "Dark Cave", \
    "Viridian Forest", "Vermilion City, com Surf", "Violet City, pescando"

/* Safari Zone: X(species, name, area 1-12 as in the area list, plains, forest, peak and water objects, days) */
#define DEX_SAFARI(X) \
    X(NOSEPASS, "Nosepass", 2, 0, 0, 18, 0, 30) \
    X(RIOLU, "Riolu", 2, 0, 10, 14, 0, 70) \
    X(CACTURNE, "Cacturne", 3, 0, 18, 0, 0, 20) \
    X(TORKOAL, "Torkoal", 3, 0, 0, 18, 0, 30) \
    X(ZANGOOSE, "Zangoose", 4, 12, 0, 0, 0, 0) \
    X(SPHEAL, "Spheal", 4, 0, 0, 0, 18, 40) \
    X(ARON, "Aron", 5, 0, 0, 24, 0, 0) \
    X(GIBLE, "Gible", 5, 13, 0, 17, 0, 100) \
    X(SURSKIT, "Surskit", 6, 6, 0, 0, 0, 0) \
    X(PACHIRISU, "Pachirisu", 6, 0, 8, 0, 0, 0) \
    X(CORPHISH, "Corphish (pesca)", 6, 0, 0, 0, 10, 0) \
    X(SHELGON, "Shelgon", 6, 0, 0, 21, 0, 70) \
    X(SHUPPET, "Shuppet", 7, 0, 18, 0, 0, 20) \
    X(DUSKULL, "Duskull", 8, 0, 0, 28, 0, 0) \
    X(SEVIPER, "Seviper", 9, 18, 0, 0, 0, 10) \
    X(CROAGUNK, "Croagunk", 9, 0, 21, 0, 0, 20) \
    X(MANECTRIC, "Manectric", 10, 3, 0, 0, 0, 0) \
    X(SKORUPI, "Skorupi", 10, 0, 0, 28, 0, 0) \
    X(SOLROCK, "Solrock", 10, 0, 0, 21, 0, 30) \
    X(LUNATONE, "Lunatone", 11, 0, 0, 15, 0, 0) \
    X(LOTAD, "Lotad", 12, 0, 0, 0, 8, 0) \
    X(HIPPOPOTAS, "Hippopotas", 12, 0, 0, 28, 0, 0) \
    X(VIBRAVA, "Vibrava", 12, 0, 25, 0, 0, 20)

/* Version exclusives, for the help and for the test PHG_TEST_SOURCES: X(species, name, place, map, how (1 grass, 2 surf), time (0 morning,
 * 1 day, 2 night), when, chance in tenths of a percent with "Pokemon of the other version" on, and off (0 = not there), index in DEX_SWARM_PLACES or -1) */
#ifdef SOULSILVER
#define DEX_EXCL_HG(X) \
    X(MANKEY, "Mankey", "Route 38 ou 39", ROUTE_38, 1, 1, "sempre", 150, 0, -1) \
    X(PRIMEAPE, "Primeape", "Cerulean Cave", CERULEAN_CAVE_1F, 1, 1, "manhã e dia", 70, 0, -1) \
    X(GROWLITHE, "Growlithe", "Route 48 (ou 36 e 37)", ROUTE_48, 1, 2, "noite", 145, 0, -1) \
    X(SPINARAK, "Spinarak", "Route 37 (ou 30 e 31)", ROUTE_37, 1, 0, "manhã", 200, 0, -1) \
    X(ARIADOS, "Ariados", "Route 2", ROUTE_2, 1, 0, "manhã", 45, 0, -1) \
    X(GLIGAR, "Gligar", "Route 45", ROUTE_45, 1, 1, "sempre", 25, 0, -1) \
    X(MANTINE, "Mantine", "Whirl Islands B2F (Surf)", WHIRL_ISLANDS_B2F, 2, 1, "sempre", 45, 0, -1) \
    X(PHANPY, "Phanpy", "Route 45", ROUTE_45, 1, 1, "sempre", 50, 0, -1) \
    X(DONPHAN, "Donphan", "Mt. Silver Cave", MOUNT_SILVER_CAVE_1F, 1, 1, "sempre", 150, 0, -1) \
    X(SABLEYE, "Sableye", "Route 9", ROUTE_9, 1, 1, "enxame", 200, 0, 2) \
    X(BALTOY, "Baltoy", "Route 3", ROUTE_3, 1, 1, "enxame", 200, 0, 1)
#define DEX_EXCL_SS(X) \
    X(VULPIX, "Vulpix", "Route 48 (ou 36 e 37)", ROUTE_48, 1, 2, "noite", 145, 290, -1) \
    X(MEOWTH, "Meowth", "Route 38 ou 39", ROUTE_38, 1, 2, "noite", 100, 400, -1) \
    X(PERSIAN, "Persian", "Cerulean Cave", CERULEAN_CAVE_1F, 1, 1, "manhã e dia", 35, 140, -1) \
    X(LEDYBA, "Ledyba", "Route 37 (ou 30 e 31)", ROUTE_37, 1, 0, "manhã", 200, 400, -1) \
    X(LEDIAN, "Ledian", "Route 2", ROUTE_2, 1, 0, "manhã", 22, 90, -1) \
    X(TEDDIURSA, "Teddiursa", "Route 45", ROUTE_45, 1, 1, "sempre", 50, 100, -1) \
    X(URSARING, "Ursaring", "Mt. Silver Cave", MOUNT_SILVER_CAVE_1F, 1, 1, "sempre", 150, 300, -1) \
    X(DELIBIRD, "Delibird", "Ice Path", ICE_PATH_1F, 1, 1, "sempre", 200, 200, -1) \
    X(SKARMORY, "Skarmory", "Route 45", ROUTE_45, 1, 1, "sempre", 25, 50, -1) \
    X(MAWILE, "Mawile", "Route 9", ROUTE_9, 1, 1, "enxame", 200, 400, 2) \
    X(GULPIN, "Gulpin", "Route 3", ROUTE_3, 1, 1, "enxame", 200, 400, 1)
#else
#define DEX_EXCL_HG(X) \
    X(MANKEY, "Mankey", "Route 42 ou 9", ROUTE_42, 1, 1, "sempre", 150, 300, -1) \
    X(PRIMEAPE, "Primeape", "Cerulean Cave", CERULEAN_CAVE_1F, 1, 1, "manhã e dia", 70, 140, -1) \
    X(GROWLITHE, "Growlithe", "Route 48 (ou 36 e 37)", ROUTE_48, 1, 2, "noite", 145, 290, -1) \
    X(SPINARAK, "Spinarak", "Route 37 (ou 30 e 31)", ROUTE_37, 1, 2, "noite", 200, 400, -1) \
    X(ARIADOS, "Ariados", "Route 2", ROUTE_2, 1, 2, "noite", 25, 50, -1) \
    X(GLIGAR, "Gligar", "Route 45", ROUTE_45, 1, 1, "sempre", 100, 200, -1) \
    X(MANTINE, "Mantine", "Route 41 (Surf)", ROUTE_41, 2, 1, "sempre", 100, 100, -1) \
    X(PHANPY, "Phanpy", "Route 45", ROUTE_45, 1, 1, "sempre", 50, 100, -1) \
    X(DONPHAN, "Donphan", "Mt. Silver Cave", MOUNT_SILVER_CAVE_1F, 1, 1, "sempre", 150, 300, -1) \
    X(SABLEYE, "Sableye", "Route 9", ROUTE_9, 1, 1, "enxame", 200, 400, 2) \
    X(BALTOY, "Baltoy", "Route 3", ROUTE_3, 1, 1, "enxame", 200, 400, 1)
#define DEX_EXCL_SS(X) \
    X(VULPIX, "Vulpix", "Route 48 (ou 36 e 37)", ROUTE_48, 1, 2, "noite", 145, 0, -1) \
    X(MEOWTH, "Meowth", "Route 42 ou 9", ROUTE_42, 1, 1, "sempre", 150, 0, -1) \
    X(PERSIAN, "Persian", "Cerulean Cave", CERULEAN_CAVE_1F, 1, 1, "manhã e dia", 70, 0, -1) \
    X(LEDYBA, "Ledyba", "Route 37 (ou 30 e 31)", ROUTE_37, 1, 2, "noite", 200, 0, -1) \
    X(LEDIAN, "Ledian", "Route 2", ROUTE_2, 1, 2, "noite", 25, 0, -1) \
    X(TEDDIURSA, "Teddiursa", "Route 45", ROUTE_45, 1, 1, "sempre", 50, 0, -1) \
    X(URSARING, "Ursaring", "Mt. Silver Cave", MOUNT_SILVER_CAVE_1F, 1, 1, "sempre", 150, 0, -1) \
    X(DELIBIRD, "Delibird", "Ice Path", ICE_PATH_1F, 1, 2, "sempre", 75, 0, -1) \
    X(SKARMORY, "Skarmory", "Route 45", ROUTE_45, 1, 1, "sempre", 100, 0, -1) \
    X(MAWILE, "Mawile", "Route 9", ROUTE_9, 1, 1, "enxame", 200, 0, 2) \
    X(GULPIN, "Gulpin", "Route 3", ROUTE_3, 1, 1, "enxame", 200, 0, 1)
#endif

#endif /* DEX_EXTRA_PC_H */
