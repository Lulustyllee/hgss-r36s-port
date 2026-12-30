/*
 * menu_help_pc.inc - "Ajuda" tab of the Port menu (included by menu_pc.c): topics made of pages, each page with
 * a picture, numbered steps, what is still missing in this save (pc_qol_help_req) and what to do if it goes wrong.
 * Pictures: <data folder>/ajuda/<name>.bmp, 288x216 (tools/ui/help_shots.py makes them from screenshots; they show the
 * game, so they are not in the repository). Without them the text uses the whole width.
 */

// The platform self-test links the menu without the game code.
__attribute__((weak)) int pc_qol_help_req(int id);
__attribute__((weak)) int pc_qol_dex_count(void);
__attribute__((weak)) int pc_qol_swarm(int *species);
static int help_req(int id) { return pc_qol_help_req ? pc_qol_help_req(id) : -1; }

#include "../../include/constants/species.h"   /* no game include path in this library */
#include "dex_extra_pc.h"
#define SP(name) (PC_HELP_SPECIES + SPECIES_##name)

#ifdef SOULSILVER
#define V_MON  "Kyogre"      /* the visitor: comes with the quest */
#define V_ORB  "BLUE ORB"
#define N_MON  "Groudon"     /* the one this version always had */
#define N_ORB  "RED ORB"
#define LA_1   "Latias"
#define LA_2   "Latios"
#define OTHER_GAME "HeartGold"
#define V_IMG  "kyogre"
#define N_IMG  "groudon"
#define L1_IMG "latias"
#define L2_IMG "latios"
#else
#define V_MON  "Groudon"
#define V_ORB  "RED ORB"
#define N_MON  "Kyogre"
#define N_ORB  "BLUE ORB"
#define LA_1   "Latios"
#define LA_2   "Latias"
#define OTHER_GAME "SoulSilver"
#define V_IMG  "groudon"
#define N_IMG  "kyogre"
#define L1_IMG "latios"
#define L2_IMG "latias"
#endif

#define HELP_W 288
#define HELP_H 216

typedef struct {
    const char *img, *title;
    const char *text;          /* lines; "1. ..." gets a number badge */
    int req[3];                /* PC_HELP_*, 0 = none */
    const char *tip;
} HelpPage;

static const HelpPage k_help_tower[] = {
    { "torre", "Como chegar à torre",
      "1. Com 8 insígnias, o Sr. Pokémon envia o " V_ORB ". Deixe-o na bolsa.\n"
      "2. Em Cianwood City, passe pela Cliff Edge Gate até a Route 47.\n"
      "3. Atravesse a água com Surf.\n"
      "4. Suba a parede com Rock Climb. A porta fica no alto.",
      { PC_HELP_BADGES8, PC_HELP_HM08 }, "O Prof. Oak dá o HM08 (Rock Climb) em Pallet Town, com 16 insígnias." },
    { V_IMG, "Primeiro: " V_MON " (Lv. 50)",
      "1. Entre na torre com o " V_ORB " na bolsa.\n"
      "2. Ande até o centro da sala.\n"
      "3. Salve o jogo.\n"
      "4. De frente para ele, aperte A para lutar.",
      { PC_HELP_VISITOR }, "Se escapar, saia da torre e volte." },
    { N_IMG, "Segundo: " N_MON " (Lv. 50)",
      "1. Capture o " V_MON " primeiro.\n"
      "2. Vença o Red, no topo do Mt. Silver.\n"
      "3. Vá ao laboratório do Prof. Oak e escolha um inicial de Kanto.\n"
      "4. Visite o Sr. Pokémon, na Route 30. Ele entrega o " N_ORB ".\n"
      "5. Volte à torre: agora quem espera é o " N_MON ".",
      { PC_HELP_VISITOR, PC_HELP_RED, PC_HELP_NATIVE }, "Se escapar, saia da torre e volte." },
    { "oak", "Terceiro: buscar o JADE ORB",
      "1. Coloque o Kyogre e o Groudon na equipe, os dois juntos.\n"
      "2. Vá ao laboratório do Prof. Oak, em Pallet Town, e fale com ele.\n"
      "3. Ele entrega o JADE ORB.",
      { PC_HELP_VISITOR, PC_HELP_NATIVE }, "Precisam ser os que você capturou na torre." },
    { "rayquaza", "Rayquaza (Lv. 50)",
      "1. Volte à mesma torre, na Route 47.\n"
      "2. Você anda sozinho até o Rayquaza. Espere a cena acabar.\n"
      "3. Salve o jogo.\n"
      "4. Aperte A de frente para ele para lutar.",
      { PC_HELP_RAYQUAZA }, "Se ele escapar, vença a Elite Four de novo e volte à torre." },
};
static const HelpPage k_help_lati[] = {
    { "museu", "Fale com o Steven",
      "1. Vença o Campeão. A ENIGMA STONE chega sozinha, com um aviso.\n"
      "2. Vá ao museu de Pewter City, em Kanto.\n"
      "3. Ande até o Steven, no lado direito do salão. Ele fica com a pedra e dá o SOUL DEW.\n"
      "4. Saia do museu.",
      { PC_HELP_CHAMPION }, NULL },
    { L1_IMG, "Primeiro: " LA_1 " (Lv. 40)",
      "1. Do lado de fora do museu, o Steven mostra o Pokémon.\n"
      "2. Salve o jogo.\n"
      "3. Fale com o " LA_1 " para lutar.",
      { PC_HELP_LATI1 }, "Se escapar, saia de Pewter City e volte: ele estará no mesmo lugar." },
    { L2_IMG, "Segundo: " LA_2 " (Lv. 40)",
      "1. Capture o " LA_1 ". Pouco depois, a ENIGMA STONE brilha de novo.\n"
      "2. Volte ao museu e fale com o Steven outra vez.\n"
      "3. Saia do museu: agora é o " LA_2 ".\n"
      "4. Fale com ele para lutar.",
      { PC_HELP_LATI1, PC_HELP_LATI2 }, "Se escapar, saia de Pewter City e volte." },
};
static const HelpPage k_help_celebi[] = {
    { "santuario", "Celebi (Lv. 30)",
      "1. Vá ao santuário da Ilex Forest, ao lado de Azalea Town. Leve Cut.\n"
      "2. Salve o jogo.\n"
      "3. A pé, de frente para o santuário, aperte A.\n"
      "4. O santuário brilha e a batalha começa.",
      { PC_HELP_BADGES8, PC_HELP_ROCKETS, PC_HELP_CELEBI }, "Se escapar, aperte A lá outra vez." },
    { "viagem", "Começar a viagem no tempo",
      "1. Coloque o Celebi em primeiro na equipe.\n"
      "2. Volte ao santuário da Ilex Forest, a pé.\n"
      "3. Aperte A de frente para ele.\n"
      "4. A Lyra ou o Ethan aparece, e o Celebi leva vocês ao passado.",
      { PC_HELP_CELEBI }, "Use o Celebi capturado aqui, sem estar desmaiado." },
    { "giovanni", "Giovanni, na Tohjo Falls",
      "1. Na Route 22, vocês veem o Giovanni e o rival. A viagem segue sozinha.\n"
      "2. Na Tohjo Falls, o Giovanni desafia você: são 4 Pokémon, do Lv. 40 ao 46.\n"
      "3. Depois da vitória, vocês voltam à Ilex Forest.",
      { PC_HELP_TIME }, "O evento é uma cena extra: não dá Pokémon, e nenhuma captura depende dele." },
};
static const HelpPage k_help_arceus[] = {
    { "ruinas", "Chegar ao Arceus",
      "1. Vença o Campeão e o Red, no topo do Mt. Silver.\n"
      "2. Vá às Ruins of Alph, entre as Routes 32 e 36.\n"
      "3. Entre no salão dos Unown, no subsolo.\n"
      "4. Nunca esteve lá? Resolva um dos quebra-cabeças de pedra: o chão se abre.",
      { PC_HELP_CHAMPION, PC_HELP_RED }, "Salve antes de entrar no salão." },
    { "arceus", "Arceus (Lv. 80)",
      "1. Ao entrar no salão, os Unown formam o nome dele.\n"
      "2. A batalha começa sozinha. É a mais difícil: vá com a equipe forte.",
      { PC_HELP_ARCEUS }, "Se escapar, saia do salão e entre de novo." },
    { "cientista", "Levar o Arceus às ruínas",
      "1. Coloque o Arceus em primeiro na equipe.\n"
      "2. Nas Ruins of Alph, ande a pé até a porta do Research Center.\n"
      "3. Um cientista leva vocês ao salão dos Unown.\n"
      "4. Os Unown transportam você às Ruínas de Sinjoh.",
      { PC_HELP_ARCEUS }, "Dialga, Palkia e Giratina dependem só do Arceus." },
    { "cabana", "A cabana da Cynthia",
      "1. Saia do templo, desça até a cabana e fale com a Cynthia.\n"
      "2. No PC da cabana, guarde os outros Pokémon. Leve só o Arceus.\n"
      "3. Volte ao templo e fale com a Cynthia de novo.",
      { 0 }, "Para voltar a Johto antes, fale com o senhor do Abra, na cabana." },
    { "palco", "Dialga, Palkia ou Giratina",
      "Pare no meio de um círculo e responda SIM:\n"
      "1. Esquerda: Dialga.\n"
      "2. Direita: Palkia.\n"
      "3. Em cima: Giratina.\n"
      "Ele entra na equipe no Lv. 1, com o item especial dele.",
      { SP(DIALGA), SP(PALKIA), SP(GIRATINA) }, "Dá para ter os três (página 6)." },
    { "ruinas", "Buscar os outros dois",
      "1. Guarde os outros Pokémon no PC. Fique só com o Arceus.\n"
      "2. Volte ao salão dos Unown, no subsolo das Ruins of Alph.\n"
      "3. Você vai direto ao Palco Mystri. Pare em outro círculo e responda SIM.\n"
      "4. Repita para receber o terceiro.",
      { SP(DIALGA), SP(PALKIA), SP(GIRATINA) }, "Escolha um que você ainda não tem." },
};
/* titles starting with a page drawn by code: img = "@..." */
static const HelpPage k_help_excl[] = {
    { "@exclhg", "Exclusivos do HeartGold", NULL, { 0 }, NULL },
    { "@exclss", "Exclusivos do SoulSilver", NULL, { 0 }, NULL },
    { "@exclevo", "As evoluções deles", NULL, { 0 }, NULL },
    { "@swaps", "Quem aparece no lugar de quem", NULL, { 0 }, NULL },
    { "", "Lendários e fósseis exclusivos",
      "Ho-Oh e Lugia: os dois fazem parte da história, nas duas versões.\n"
      "Kyogre e Groudon: na Embedded Tower, um depois do outro. O passo a passo está em Kyogre, Groudon e Rayquaza.\n"
      "Latias e Latios: em Pewter City, um depois do outro. Veja Latias e Latios.\n"
      "Omanyte, Kabuto, Anorith e Lileep: nascem de fósseis, e aqui os quatro fósseis existem. Veja Fósseis e Phione, em Completar a Pokédex.",
      { 0 }, NULL },
};
static const HelpPage k_help_dex[] = {
    { "@evo", "Evoluir sem trocar com ninguém", NULL, { 0 }, NULL },
    { "", "Evoluir em um lugar certo",
      "Suba de nível nestes lugares. Vale em batalha ou com Rare Candy.\n"
      "1. Eevee, na Ilex Forest: vira Leafeon.\n"
      "2. Eevee, na Ice Path: vira Glaceon.\n"
      "3. Magneton e Nosepass, na Route 10, ao lado da Power Plant: viram Magnezone e Probopass.\n"
      "4. Feebas, em qualquer lugar, com amizade alta: vira Milotic.",
      { 0 }, "Para ganhar amizade, ande com o Pokémon na equipe e não o deixe desmaiar." },
    { "@eggs", "Filhotes que só nascem de ovo", NULL, { 0 }, NULL },
    { "@starter", "Todos os iniciais", NULL, { 0 }, NULL },
    { "@rare", "Pokémon que faltavam", NULL, { 0 }, NULL },
    { "@legend", "Lendários na natureza", NULL, { 0 }, NULL },
    { "", "Fósseis e Phione",
      "1. Nas Ruins of Alph, quebre pedras com Rock Smash: Helix Fossil, Dome Fossil e Old Amber.\n"
      "2. Na Cliff Cave, do mesmo jeito: Root, Claw, Skull e Armor Fossil.\n"
      "3. Leve o fóssil ao museu de Pewter City, e eles o revivem.\n"
      "4. Phione: deixe o Manaphy com um Ditto no Day Care. Do ovo nasce um Phione.",
      { 0 }, NULL },
    { "@swarm", "Enxame do dia", NULL, { 0 }, NULL },
    { "@radio", "Rádio e árvores", NULL, { 0 }, NULL },
    { "safari", "Safari Zone: prepare a área",
      "1. Faça os testes do Baoba. Com a National Dex, ele liga e libera objetos.\n"
      "2. Na entrada, use o Personalizador para escolher as áreas da foto.\n"
      "3. Lá dentro, aperte A no chão livre para pôr até 30 objetos por área.\n"
      "4. Com os dias, cada objeto vale mais.",
      { 0 }, "Para não esperar, avance os dias em Fn, Jogo, Relógio do jogo." },
    { "@safari1", "Safari Zone: o que montar", NULL, { 0 }, NULL },
    { "@safari2", "Safari Zone: o que montar", NULL, { 0 }, NULL },
    { "", "Concurso e os demais",
      "Scyther e Pinsir: no Bug-Catching Contest do National Park, às terças, quintas e sábados.\n"
      "Nincada: no mesmo concurso, às quintas e sábados, com a National Dex.\n"
      "Porygon: prêmio do Game Corner de Celadon City.\n"
      "Tyrogue: presente do Karate King, no Mt. Mortar.\n"
      "Snorlax, Sudowoodo e os lendários fixos: se escaparem ou desmaiarem, vença a Elite Four de novo e eles voltam.",
      { 0 }, "Os que não estão nesta lista aparecem na grama, no Surf ou na pesca. A Pokédex mostra a área dos que você já viu." },
};
static const HelpPage k_help_new[] = {
    { "designs", "Visual do seu jeito",
      "Em Visual, você escolhe entre 4 menus principais e 4 estilos de botões de batalha.\n"
      "A troca vale na hora e fica salva.\n"
      "O Resumo do Pokémon cabe em uma tela: esquerda e direita trocam de página.",
      { 0 }, "Cada estilo tem uma prévia antes de você escolher." },
    { "seta", "Telas que pediam toque",
      "Os quebra-cabeças das Ruins of Alph, as raspadinhas, o Vs. Recorder e o Pokéathlon usam uma seta.\n"
      "1. Mova a seta com o analógico direito.\n"
      "2. Aperte A para tocar.",
      { 0 }, "A seta aparece sozinha nessas telas." },
    { "relogio", "Hora, velocidade e save",
      "1. Em Jogo, o Relógio muda a hora e o dia: serve para Pokémon da noite e eventos da semana.\n"
      "2. Em Gráficos, menos quadros por segundo gastam menos bateria.\n"
      "3. Salve sempre pelo menu do jogo. Sair pelo Fn não salva.",
      { 0 }, "Com o Exp. Share cedo ligado, o Prof. Elm envia um logo no começo." },
};
enum { HK_PAGES, HK_KEYS };
static const struct { const char *name, *hint; const HelpPage *page; int n, kind; int goal[4]; } k_help[] = {
    { "Kyogre, Groudon e Rayquaza", "Os três da Embedded Tower, em ordem, e onde conseguir cada orbe.", k_help_tower, 5, HK_PAGES, { PC_HELP_VISITOR, PC_HELP_NATIVE, PC_HELP_RAYQUAZA } },
    { "Latias e Latios", "Como capturar os dois em Pewter City, um depois do outro.", k_help_lati, 3, HK_PAGES, { PC_HELP_LATI1, PC_HELP_LATI2 } },
    { "Celebi e a viagem no tempo", "Como capturar o Celebi e abrir o evento do Giovanni.", k_help_celebi, 3, HK_PAGES, { PC_HELP_CELEBI, PC_HELP_TIME } },
    { "Arceus, Dialga, Palkia e Giratina", "Como capturar o Arceus e usá-lo para receber os outros três.", k_help_arceus, 6, HK_PAGES, { PC_HELP_ARCEUS, SP(DIALGA), SP(PALKIA), SP(GIRATINA) } },
    { "Pokémon exclusivos", "Onde achar cada exclusivo do HeartGold e do SoulSilver.", k_help_excl, 5, HK_PAGES, { 0 } },
    { "Completar a Pokédex", "Os 493 em um só save: onde está cada Pokémon difícil.", k_help_dex, 13, HK_PAGES, { 0 } },
    { "Botões", "O que cada botão faz, com os seus atalhos atuais.", NULL, 1, HK_KEYS, { 0 } },
    { "Novidades desta versão", "Visual, seta de toque, relógio e save.", k_help_new, 3, HK_PAGES, { 0 } },
};
#define HELP_TOPICS ((int)(sizeof k_help / sizeof k_help[0]))
static int s_help, s_helpPage;

static int help_first(void) { return pc_config()->qolPure ? 6 : 0; }   /* SS / HG editions: no quests */

/* "2 de 3" of the goals of a topic; empty without a loaded save */
static void help_progress(int t, char *out, size_t n) {
    int done = 0, all = 0;
    out[0] = '\0';
    if (k_help[t].page == k_help_dex) {
        if (pc_qol_dex_count && (done = pc_qol_dex_count()) >= 0) snprintf(out, n, "%d de 493", done);
        return;
    }
    for (int i = 0; i < 4 && k_help[t].goal[i] != 0; i++, all++) {
        int r = help_req(k_help[t].goal[i]);
        if (r < 0) return;
        done += r;
    }
    if (all > 0) snprintf(out, n, done == all ? "Completo" : "%d de %d", done, all);
}

static bool help_off(void) {   /* the quest of this topic is off in Extras */
    const PcConfig *c = pc_config();
    return (s_help == 0 && !c->qolKyogre) || (s_help == 1 && !c->qolLati) || (s_help == 2 && !c->qolCelebi)
        || (s_help == 3 && !c->qolArceus) || (s_help == 4 && !c->qolHgExcl);
}

static const uint32_t *help_picture(const char *name) {   /* the last one read stays in memory */
    if (name[0] == '\0') return NULL;
    static uint32_t px[HELP_W * HELP_H];
    static char have[24];
    static bool ok;
    if (strcmp(have, name) == 0) return ok ? px : NULL;
    SDL_strlcpy(have, name, sizeof have);
    ok = false;
    char path[1200];
    snprintf(path, sizeof path, "%s/" PC_DATA_DIR "/ajuda/%s.bmp", pc_install_base_dir(), name);
    SDL_Surface *f = SDL_LoadBMP(path);
    if (f == NULL) return NULL;
    SDL_Surface *s = f->w == HELP_W && f->h == HELP_H ? SDL_ConvertSurfaceFormat(f, SDL_PIXELFORMAT_ABGR8888, 0) : NULL;
    if (s != NULL) {
        for (int y = 0; y < HELP_H; y++) memcpy(px + y * HELP_W, (const uint8_t *)s->pixels + y * s->pitch, HELP_W * 4);
        for (int i = 0; i < HELP_W * HELP_H; i++) px[i] |= 0xFF000000u;
        ok = true;
        SDL_FreeSurface(s);
    }
    SDL_FreeSurface(f);
    return ok ? px : NULL;
}

/* paragraphs and numbered steps; cv NULL = measure. Returns the height. */
static int help_text(UiCv *cv, int x, int y, int w, const char *text, int size, int step) {
    int y0 = y;
    char line[320];
    while (*text != '\0') {
        size_t n = strcspn(text, "\n");
        snprintf(line, sizeof line, "%.*s", (int)n, text);
        text += n + (text[n] == '\n');
        bool num = line[0] >= '1' && line[0] <= '9' && line[1] == '.';
        const char *s = num ? line + 3 : line;
        int ind = num ? 30 : 0;
        if (num && cv != NULL) {
            char d[2] = { line[0], '\0' };
            ui_disc(cv, x + 10, y + step / 2, 11, UI_GOLD);
            ui_text(cv, x + 10, y + step / 2, d, 15, 0, UI_INK);
        }
        y += step * ui_wrap(cv, x + ind, y + step / 2, w - ind, 12, step, s, size, TXT) + 9;
    }
    return y - y0 - 9;
}

static const char *help_req_name(int id) {
    switch (id) {
    case PC_HELP_BADGES8:  return "8 insígnias de Johto";
    case PC_HELP_HM08:     return "HM08 (Rock Climb)";
    case PC_HELP_CHAMPION: return "Campeão vencido";
    case PC_HELP_RED:      return "Red vencido";
    case PC_HELP_ROCKETS:  return "Team Rocket fora da Radio Tower";
    case PC_HELP_VISITOR:  return V_MON " capturado";
    case PC_HELP_NATIVE:   return N_MON " capturado";
    case PC_HELP_RAYQUAZA: return "Rayquaza capturado";
    case PC_HELP_LATI1:    return LA_1 " capturado";
    case PC_HELP_LATI2:    return LA_2 " capturado";
    case PC_HELP_CELEBI:   return "Celebi capturado";
    case PC_HELP_TIME:     return "Viagem no tempo concluída";
    case PC_HELP_ARCEUS:   return "Arceus capturado";
    case SP(DIALGA):       return "Dialga recebido";
    case SP(PALKIA):       return "Palkia recebido";
    default:               return "Giratina recebido";
    }
}

static void help_check(int x, int y, bool on) {
    if (on) {
        ui_disc(&s_cv, x, y, 10, UI_RGB(62, 174, 92));
        ui_icon(&s_cv, UI_I_CHECK, x, y, 18, UI_WHITE);
    } else {
        ui_ring(&s_cv, x, y, 10, 2, SOFT);
    }
}

/* species, place and what this save already caught (dex_extra_pc.h), in two columns */
typedef struct { int species; const char *name, *place; int kind; } HelpMon;
static void help_mons(int y0, const HelpMon *mon, int all, int kind) {
    int n = 0, i = 0;
    for (int k = 0; k < all; k++) n += mon[k].kind == kind;
    const int half = (n + 1) / 2;
    ui_box(&s_cv, 18, y0, MW - 36, half * 30 + 12, 16, CARD, CARD);
    for (int k = 0; k < all; k++) {
        if (mon[k].kind != kind) continue;
        int x = i < half ? 40 : 338, y = y0 + 21 + (i % half) * 30;
        i++;
        help_check(x, y, help_req(PC_HELP_SPECIES + mon[k].species) > 0);
        ui_text(&s_cv, x + 18, y, mon[k].name, ui_fit(mon[k].name, 17, 90), -1, UI_WHITE);
        ui_text(&s_cv, x + 116, y, mon[k].place, ui_fit(mon[k].place, 16, 158), -1, SOFT);
    }
}

#define X(sp, name, place, kind) { SPECIES_##sp, name, place, kind },
static const HelpMon k_sources[] = { DEX_SOURCES(X) };
#undef X
#define SOURCES ((int)(sizeof k_sources / sizeof k_sources[0]))

static void help_extra(int kind) {
#define P(id, name, how, ...) static const char *const place_##id = name;
    DEX_PLACES(P)
#undef P
    const HelpMon all[] = {
#define X(sp, name, place, kind, percent, level) { SPECIES_##sp, name, place_##place, kind },
        DEX_EXTRA(X)
#undef X
    };
    static const char *const intro[] = {
        "Os que você não escolheu aparecem na natureza depois que você recebe a National Dex.",
        "Não havia como pegar estes no jogo original. Aparecem depois que você recebe a National Dex.",
        "Aparecem com as 16 insígnias, até você capturar. Se escapar ou desmaiar, continue procurando no mesmo lugar.",
    };
    static const char *const note[] = {
        "Cada um: 4% dos encontros do lugar. No Day Care, você cria mais.",
        "De 5% a 10% dos encontros do lugar.",
        "Cada um: 5% dos encontros. Regigigas pede Regirock, Regice e Registeel.",
    };
    ui_wrap(&s_cv, 26, 98, MW - 52, 2, 22, intro[kind], 17, TXT);
    help_mons(138, all, (int)(sizeof all / sizeof all[0]), kind);
    ui_text(&s_cv, 26, 414, pc_config()->qolDex ? note[kind] : "Esta opção está desligada. Ligue em Fn, aba Extras.", 15, -1, UI_GOLD);
}

static void help_swarm(void) {
    static const char *const place[] = { DEX_SWARM_PLACES };
    static const struct { int species; const char *name; } known[] = { { SPECIES_CHANSEY, "Chansey" }, { SPECIES_QWILFISH, "Qwilfish" }, { SPECIES_YANMA, "Yanma" },
        { SPECIES_SNUBBULL, "Snubbull" }, { SPECIES_REMORAID, "Remoraid" }, { SPECIES_DITTO, "Ditto" }, { SPECIES_MARILL, "Marill" },
        { SPECIES_DUNSPARCE, "Dunsparce" }, { SPECIES_KRICKETOT, "Kricketot" }, { SPECIES_WHISCASH, "Whiscash" } };
    int species = 0, at = pc_qol_swarm ? pc_qol_swarm(&species) : -1;
    const char *name = NULL;
    for (int i = 0; i < SOURCES; i++) if (k_sources[i].species == species) name = k_sources[i].name;
    for (int i = 0; i < (int)(sizeof known / sizeof known[0]); i++) if (known[i].species == species) name = known[i].name;
    char b[128];
    ui_wrap(&s_cv, 26, 98, MW - 52, 2, 22, "Um Pokémon aparece em bando em um lugar por dia, depois que você recebe a National Dex. Estes só aparecem assim:", 17, TXT);
    help_mons(138, k_sources, SOURCES, DX_SWARM);
    ui_box(&s_cv, 18, 312, MW - 36, 52, 16, UI_WHITE, UI_WHITE);
    if (at >= 0 && name != NULL) snprintf(b, sizeof b, "Hoje: %s", name);
    else snprintf(b, sizeof b, "Hoje: ainda não começou");
    ui_text(&s_cv, 40, 338, b, 22, -1, UI_INK);
    if (at >= 0 && name != NULL) ui_text(&s_cv, MW - 40, 338, place[at], 20, 1, UI_BLUE);
    ui_text(&s_cv, 26, 390, "Para trocar o Pokémon do dia: Fn, aba Jogo, Relógio do jogo. Avance o dia", 15, -1, UI_GOLD);
    ui_text(&s_cv, 26, 410, "e volte ao jogo.", 15, -1, UI_GOLD);
}

static void help_radio(void) {
    ui_wrap(&s_cv, 26, 98, MW - 52, 2, 22, "Com a National Dex, ligue o rádio do Pokégear em Música Pokémon. Feche o Pokégear com a música tocando e ande na grama.", 17, TXT);
    help_mons(138, k_sources, SOURCES, DX_RADIO);
    ui_wrap(&s_cv, 26, 290, MW - 52, 1, 22, "Estes caem das árvores com o golpe Headbutt:", 17, TXT);
    int i = 0;
    ui_box(&s_cv, 18, 306, MW - 36, 4 * 24 + 8, 16, CARD, CARD);
    for (int k = 0; k < SOURCES; k++) {
        if (k_sources[k].kind != DX_TREE) continue;
        int x = i < 4 ? 40 : 338, y = 322 + (i % 4) * 24;
        i++;
        help_check(x, y, help_req(PC_HELP_SPECIES + k_sources[k].species) > 0);
        ui_text(&s_cv, x + 18, y, k_sources[k].name, ui_fit(k_sources[k].name, 16, 90), -1, UI_WHITE);
        ui_text(&s_cv, x + 116, y, k_sources[k].place, ui_fit(k_sources[k].place, 15, 158), -1, SOFT);
    }
    ui_text(&s_cv, 26, 422, "As árvores de Taillow, Burmy e Cherubi ficam atrás de paredes de Rock Climb.", 15, -1, UI_GOLD);
}

static void help_safari(int part) {
    static const struct { int species; const char *name; int area, n[4], days; } r[] = {
#define X(sp, name, area, plains, forest, peak, water, days) { SPECIES_##sp, name, area, { plains, forest, peak, water }, days },
        DEX_SAFARI(X)
#undef X
    };
    static const char *const what[4] = { "flores", "árvores", "pedras", "água" };
    const int all = sizeof r / sizeof r[0], first = part * 12, n = all - first < 12 ? all - first : 12;
    static const char *const head[] = { "Pokémon", "Área", "Objetos na área", "Dias" };
    static const int hx[] = { 58, 214, 284, 520 };
    ui_box(&s_cv, 18, 86, MW - 36, 12 * 25 + 34, 16, CARD, CARD);
    for (int c = 0; c < 4; c++) ui_text(&s_cv, hx[c], 104, head[c], 15, -1, SOFT);
    for (int i = 0; i < n; i++) {
        char b[96] = "";
        int y = 130 + i * 25;
        help_check(40, y, help_req(PC_HELP_SPECIES + r[first + i].species) > 0);
        ui_text(&s_cv, hx[0], y, r[first + i].name, ui_fit(r[first + i].name, 16, 148), -1, UI_WHITE);
        snprintf(b, sizeof b, "%d", r[first + i].area);
        ui_text(&s_cv, hx[1], y, b, 16, -1, UI_GOLD);
        b[0] = '\0';
        for (int t = 0; t < 4; t++) if (r[first + i].n[t] > 0) snprintf(b + strlen(b), sizeof b - strlen(b), "%s%d %s", b[0] ? " e " : "", r[first + i].n[t], what[t]);
        ui_text(&s_cv, hx[2], y, b, 16, -1, UI_WHITE);
        if (r[first + i].days > 0) snprintf(b, sizeof b, "%d", r[first + i].days);
        else snprintf(b, sizeof b, "na hora");
        ui_text(&s_cv, hx[3], y, b, 16, -1, SOFT);
    }
}

static void help_head(const char *const *head, const int *x, int cols, int rows) {
    ui_box(&s_cv, 18, 86, MW - 36, rows * 25 + 34, 16, CARD, CARD);
    for (int c = 0; c < cols; c++) ui_text(&s_cv, x[c], 104, head[c], 15, -1, SOFT);
}

/* the exclusives of one version: place, time and chance; or how each one evolves */
static void help_excl(const char *part) {
    static const struct { int species; const char *name, *place, *when; int on, off; } r[2][11] = {
#define X(sp, name, place, map, how, time, when, on, off, swarm) { SPECIES_##sp, name, place, when, on, off },
        { DEX_EXCL_HG(X) }, { DEX_EXCL_SS(X) }
#undef X
    };
    static const struct { int species; const char *name, *how; } evo[] = { { SPECIES_ARCANINE, "Arcanine", "Growlithe com Fire Stone" },
        { SPECIES_GLISCOR, "Gliscor", "Gligar com Razor Fang, ao subir de nível à noite" }, { SPECIES_CLAYDOL, "Claydol", "Baltoy, Lv. 36" },
        { SPECIES_MANTYKE, "Mantyke", "Ovo de Mantine com Wave Incense" }, { SPECIES_PRIMEAPE, "Primeape", "Mankey, Lv. 28" },
        { SPECIES_NINETALES, "Ninetales", "Vulpix com Fire Stone" }, { SPECIES_PERSIAN, "Persian", "Meowth, Lv. 28" }, { SPECIES_SWALOT, "Swalot", "Gulpin, Lv. 26" },
        { SPECIES_LEDIAN, "Ledian", "Ledyba, Lv. 18" }, { SPECIES_ARIADOS, "Ariados", "Spinarak, Lv. 22" }, { SPECIES_DONPHAN, "Donphan e Ursaring", "Phanpy, Lv. 25, e Teddiursa, Lv. 30" } };
    if (!strcmp(part, "evo")) {
        static const char *const head[] = { "Pokémon", "Como" };
        static const int x[] = { 58, 236 };
        const int n = sizeof evo / sizeof evo[0];
        help_head(head, x, 2, n);
        for (int i = 0; i < n; i++) {
            bool on = help_req(PC_HELP_SPECIES + evo[i].species) > 0 && (evo[i].species != SPECIES_DONPHAN || help_req(PC_HELP_SPECIES + SPECIES_URSARING) > 0);
            help_check(40, 130 + i * 25, on);
            ui_text(&s_cv, x[0], 130 + i * 25, evo[i].name, 16, -1, UI_WHITE);
            ui_text(&s_cv, x[1], 130 + i * 25, evo[i].how, ui_fit(evo[i].how, 16, 370), -1, SOFT);
        }
        ui_text(&s_cv, 26, 408, "Fire Stone: Pokéathlon Dome, ou o avô do Bill, na Route 25.", 15, -1, UI_GOLD);
        ui_text(&s_cv, 26, 427, "Razor Fang: Battle Frontier, por 48 BP.", 15, -1, UI_GOLD);
        return;
    }
    static const char *const head[] = { "Pokémon", "Onde", "Quando", "Chance" };
    static const int x[] = { 58, 176, 408, 540 };
    const int v = !strcmp(part, "ss"), n = 11;
#ifdef SOULSILVER
    const bool own = v == 1;
#else
    const bool own = v == 0;
#endif
    help_head(head, x, 4, n);
    for (int i = 0; i < n; i++) {
        int y = 130 + i * 25, per = help_off() ? r[v][i].off : r[v][i].on;
        char b[24];
        if (per == 0) snprintf(b, sizeof b, "não");
        else if (per % 10 == 5) snprintf(b, sizeof b, "%d,5%%", per / 10);
        else snprintf(b, sizeof b, "%d%%", per / 10);
        help_check(40, y, help_req(PC_HELP_SPECIES + r[v][i].species) > 0);
        ui_text(&s_cv, x[0], y, r[v][i].name, 16, -1, UI_WHITE);
        ui_text(&s_cv, x[1], y, r[v][i].place, ui_fit(r[v][i].place, 16, 222), -1, UI_WHITE);
        ui_text(&s_cv, x[2], y, r[v][i].when, 16, -1, SOFT);
        ui_text(&s_cv, x[3], y, b, 16, -1, UI_GOLD);
    }
    if (help_off() && !own) ui_text(&s_cv, 26, 408, "Esta opção está desligada. Ligue em Fn, aba Extras.", 15, -1, UI_GOLD);
    else ui_text(&s_cv, 26, 408, "Manhã: das 4h às 10h. Noite: das 20h às 4h. A hora muda em Fn, Jogo.", 15, -1, UI_GOLD);
    ui_text(&s_cv, 26, 427, "Enxame: só no dia dele. Veja o de hoje em Completar a Pokédex.", 15, -1, UI_GOLD);
}

/* babies whose parent must hold an incense (sIncenseMons, src/get_egg.c) */
static void help_eggs(void) {
    static const struct { int species; const char *name, *how, *place; } r[] = { { SPECIES_AZURILL, "Azurill", "Marill e Sea Incense", "Cerulean Cave 1F" },
        { SPECIES_MANTYKE, "Mantyke", "Mantine e Wave Incense", "Route 47" }, { SPECIES_WYNAUT, "Wynaut", "Wobbuffet e Lax Incense", "Route 38" },
        { SPECIES_BONSLY, "Bonsly", "Sudowoodo e Rock Incense", "Diglett's Cave" }, { SPECIES_MIME_JR, "Mime Jr.", "Mr. Mime e Odd Incense", "Cerulean Cave 2F" },
        { SPECIES_MUNCHLAX, "Munchlax", "Snorlax e Full Incense", "Mt. Mortar" }, { SPECIES_HAPPINY, "Happiny", "Chansey e Luck Incense", "Vermilion City" },
        { SPECIES_BUDEW, "Budew", "Roselia e Rose Incense", "Route 15" }, { SPECIES_CHINGLING, "Chingling", "Chimecho e Pure Incense", "Mt. Silver" } };
    static const char *const head[] = { "Filhote", "Deixe no Day Care", "Onde está o incenso" };
    static const int x[] = { 58, 172, 408 };
    const int n = sizeof r / sizeof r[0];
    help_head(head, x, 3, n);
    for (int i = 0; i < n; i++) {
        int y = 130 + i * 25;
        help_check(40, y, help_req(PC_HELP_SPECIES + r[i].species) > 0);
        ui_text(&s_cv, x[0], y, r[i].name, 16, -1, UI_WHITE);
        ui_text(&s_cv, x[1], y, r[i].how, ui_fit(r[i].how, 16, 228), -1, UI_WHITE);
        ui_text(&s_cv, x[2], y, r[i].place, ui_fit(r[i].place, 16, 200), -1, SOFT);
    }
    ui_wrap(&s_cv, 26, 366, MW - 52, 3, 20, "O Pokémon segura o incenso e fica com um Ditto ou um par do sexo oposto. Sem o incenso, nasce a forma normal. "
        "Budew e Chingling também aparecem na natureza.", 15, UI_GOLD);
}

static void help_evo(void) {
    static const char *const r[][3] = { { "Poliwhirl ou Slowpoke", "King's Rock", "Slowpoke Well" }, { "Onix ou Scyther", "Metal Coat", "S.S. Aqua" },
        { "Seadra", "Dragon Scale", "Mt. Mortar" }, { "Porygon", "Up-Grade", "Silph Co." }, { "Porygon2", "Dubious Disc", "Route 42" }, { "Rhydon", "Protector", "Mt. Mortar" },
        { "Electabuzz", "Electirizer", "Cerulean Cave" }, { "Magmar", "Magmarizer", "Cinnabar Island" }, { "Dusclops", "Reaper Cloth", "Mt. Silver" },
        { "Clamperl", "DeepSeaTooth ou Scale", "Route 20 (escondidos)" } };
    const int n = sizeof r / sizeof r[0];
    ui_wrap(&s_cv, 26, 98, MW - 52, 2, 22, "Kadabra, Machoke, Graveler e Haunter evoluem ao subir de nível, a partir do Lv. 36. Estes, ao subir de nível segurando o item:", 17, TXT);
    ui_box(&s_cv, 18, 138, MW - 36, n * 25 + 12, 16, CARD, CARD);
    for (int i = 0; i < n; i++) {
        int y = 157 + i * 25;
        ui_text(&s_cv, 36, y, r[i][0], 16, -1, UI_WHITE);
        ui_text(&s_cv, 230, y, r[i][1], 16, -1, UI_GOLD);
        ui_text(&s_cv, 430, y, r[i][2], ui_fit(r[i][2], 16, 176), -1, SOFT);
    }
    ui_text(&s_cv, 26, 418, pc_config()->qolDex ? "À direita, onde achar o item. O Pokéathlon também dá King's Rock e Metal Coat." : "Esta opção está desligada. Ligue em Fn, aba Extras.", 15, -1, UI_GOLD);
}

static void help_swaps(void);
static void help_page(const HelpPage *p) {
    if (p->img[0] == '@') {
        const char *name = p->img + 1;
        if (!strcmp(name, "swaps")) help_swaps();
        else if (!strcmp(name, "evo")) help_evo();
        else if (!strncmp(name, "excl", 4)) help_excl(name + 4);
        else if (!strcmp(name, "eggs")) help_eggs();
        else if (!strcmp(name, "swarm")) help_swarm();
        else if (!strcmp(name, "radio")) help_radio();
        else if (!strncmp(name, "safari", 6)) help_safari(name[6] - '1');
        else help_extra(!strcmp(name, "starter") ? DX_STARTER : !strcmp(name, "rare") ? DX_RARE : DX_LEGEND);
        return;
    }
    const uint32_t *pic = help_picture(p->img);
    const int top = 92, px = 24;
    int tx = px, tw = MW - 48, low = top + HELP_H + 14, lw = HELP_W;
    if (pic != NULL) {
        ui_glow(&s_cv, px - 3, top - 1, HELP_W + 6, HELP_H + 6, 9, 12, UI_RGBA(0, 0, 0, 150));
        for (int y = 0; y < HELP_H; y++) memcpy(s_img + (top + y) * MW + px, pic + y * HELP_W, HELP_W * 4);
        ui_line_box(&s_cv, px - 4, top - 4, HELP_W + 8, HELP_H + 8, 9, 4, UI_RGB(246, 247, 250));
        tx = px + HELP_W + 24, tw = MW - 22 - tx;
    }
    int size = 17, step = 22, h = help_text(NULL, tx, 0, tw, p->text, size, step);
    if (h > (pic != NULL ? 336 : 200)) size = 15, step = 20, h = help_text(NULL, tx, 0, tw, p->text, size, step);
    if (h > 336) pc_warn("help: text of '%s' is too tall (%d)", p->title, h);
    help_text(&s_cv, tx, top - 4, tw, p->text, size, step);
    if (pic == NULL) low = top + h + 14, lw = MW - 48;
    for (int i = 0; i < 3 && p->req[i] != 0; i++) {
        int r = help_req(p->req[i]);
        help_check(px + 10, low + 10, r > 0);
        ui_text(&s_cv, px + 28, low + 10, help_req_name(p->req[i]), 15, -1, r > 0 ? TXT : SOFT);
        low += 24;
    }
    const char *tip = help_off() && s_helpPage == 0 ? "Esta missão está desligada. Ligue em Fn, aba Extras." : p->tip;
    if (tip != NULL) {
        int n = ui_wrap(NULL, 0, 0, lw - 12, 3, 19, tip, 15, 0);
        ui_fill(&s_cv, px, low + 4, 3, n * 19, UI_GOLD);
        ui_wrap(&s_cv, px + 12, low + 4 + 10, lw - 12, 3, 19, tip, 15, UI_GOLD);
        if (low + 4 + n * 19 > 432) pc_warn("help: tip of '%s' is too low", p->title);
    }
}

static void help_swaps(void) {
#ifdef SOULSILVER
    static const char *const sw[][2] = { { "Weedle", "Caterpie" }, { "Kakuna", "Metapod" }, { "Beedrill", "Butterfree" }, { "Ledyba", "Spinarak" },
        { "Ledian", "Ariados ou Pidgeotto" }, { "Ursaring", "Donphan" }, { "Teddiursa", "Phanpy" }, { "Vulpix", "Growlithe" }, { "Persian", "Primeape ou Murkrow" },
        { "Meowth", "Mankey ou Oddish" }, { "Mawile", "Sableye" }, { "Gulpin", "Baltoy" }, { "Skarmory", "Gligar" }, { "Ekans", "Sandshrew" }, { "Arbok", "Sandslash" },
        { "Tentacruel", "Mantine" } };
    const char *note = "Mantine é o mais raro: 15% no lugar de um Tentacruel.";
#else
    static const char *const sw[][2] = { { "Caterpie", "Weedle" }, { "Metapod", "Kakuna" }, { "Butterfree", "Beedrill" }, { "Spinarak", "Ledyba" },
        { "Ariados", "Ledian" }, { "Donphan", "Ursaring" }, { "Phanpy", "Teddiursa" }, { "Growlithe", "Vulpix" }, { "Primeape", "Persian" }, { "Mankey", "Meowth" },
        { "Sableye", "Mawile" }, { "Baltoy", "Gulpin" }, { "Gligar", "Skarmory" }, { "Sandshrew", "Ekans" }, { "Sandslash", "Arbok" }, { "Zubat", "Delibird" } };
    const char *note = "Delibird só aparece na Ice Path: 30% no lugar de um Zubat.";
#endif
    const int n = sizeof sw / sizeof sw[0], half = (n + 1) / 2;
    ui_wrap(&s_cv, 26, 98, MW - 52, 2, 22, "Quando o jogo sorteia o Pokémon da esquerda, metade das vezes vem o da direita. Procure onde o da esquerda aparece.", 17, TXT);
    ui_box(&s_cv, 18, 138, MW - 36, half * 30 + 12, 16, CARD, CARD);
    for (int i = 0; i < n; i++) {
        int x = i < half ? 36 : 334, y = 159 + (i % half) * 30;
        ui_text(&s_cv, x, y, sw[i][0], 17, -1, SOFT);
        ui_icon(&s_cv, UI_I_CHEV_R, x + 100, y, 18, UI_GOLD);
        ui_text(&s_cv, x + 116, y, sw[i][1], ui_fit(sw[i][1], 17, 166), -1, UI_WHITE);
    }
    ui_text(&s_cv, 26, 414, help_off() ? "Esta opção está desligada. Ligue em Fn, aba Extras." : note, 15, -1, UI_GOLD);
}

static void help_keys(void) {
    const PcConfig *c = pc_config();
    char ff[40] = "", run[40] = "", flip[40] = "", menu[40] = "";
    if (c->padFF.a >= 0) pc_padbind_str(&c->padFF, ff, sizeof ff, true);
    if (c->padRun.a >= 0) pc_padbind_str(&c->padRun, run, sizeof run, true);
    if (c->padFlip.a >= 0) pc_padbind_str(&c->padFlip, flip, sizeof flip, true);
    snprintf(menu, sizeof menu, "Fn");
    const struct { const char *k, *what; } r[] = {
        { "A", "Confirma, fala e interage" }, { "B", "Volta e cancela" }, { "SELECT", "Abre o menu principal" }, { menu, "Abre este menu e pausa o jogo" },
        { ff, "Acelera o jogo: cada toque aumenta" }, { run, "Liga e desliga a corrida" }, { flip, "Mostra a outra tela do DS" },
        { "Analógico direito + A", "Move a seta e toca na tela" },
    };
    const int n = sizeof r / sizeof r[0];
    ui_box(&s_cv, 18, 82, MW - 36, n * 38 + 12, 16, CARD, CARD);
    for (int i = 0; i < n; i++) {
        int y = 107 + i * 38;
        if (i > 0) ui_fill(&s_cv, 36, y - 19, MW - 72, 1, UI_RGBA(255, 255, 255, 20));
        const char *k = r[i].k[0] != '\0' ? r[i].k : "Sem atalho";
        int w = ui_text_w(k, 17) + 22;
        ui_box(&s_cv, 34, y - 14, w, 28, 9, UI_BLUE, UI_BLUE);
        ui_text(&s_cv, 34 + w / 2, y, k, 17, 0, UI_WHITE);
        ui_text(&s_cv, 246, y, r[i].what, 17, -1, TXT);
    }
    ui_text(&s_cv, 26, 414, "Acelerar, correr e trocar de tela podem mudar de botão na aba Atalhos.", 15, -1, UI_GOLD);
}

static void draw_help(void) {
    const int n = k_help[s_help].n;
    memcpy(s_img, s_base, sizeof s_img);
    ui_text(&s_cv, 24, 26, k_help[s_help].name, 17, -1, UI_GOLD);
    const char *title = k_help[s_help].kind == HK_PAGES ? k_help[s_help].page[s_helpPage].title : "O que cada botão faz";
    ui_text(&s_cv, 24, 57, title, 24, -1, UI_WHITE);
    for (int i = 0; n > 1 && i < n; i++) ui_disc(&s_cv, MW - 32 - (n - 1 - i) * 20, 28, i == s_helpPage ? 6 : 4, i == s_helpPage ? UI_GOLD : FAINT);
    if (k_help[s_help].kind == HK_PAGES) help_page(&k_help[s_help].page[s_helpPage]);
    else help_keys();
    ui_fill(&s_cv, 24, 438, MW - 48, 1, UI_RGBA(255, 255, 255, 36));
    int x = 26;
    if (s_helpPage < n - 1) x = legend(x, "A", UI_RED, "Próxima");
    x = legend(x, "B", UI_BLUE, "Voltar");
    if (n > 1) {
        char b[24];
        snprintf(b, sizeof b, "Página %d de %d", s_helpPage + 1, n);
        int w = ui_text(&s_cv, MW - 44, 460, b, 15, 1, SOFT);
        ui_icon(&s_cv, UI_I_CHEV_R, MW - 32, 460, 18, s_helpPage < n - 1 ? UI_GOLD : FAINT);
        ui_icon(&s_cv, UI_I_CHEV_L, MW - 56 - w, 460, 18, s_helpPage > 0 ? UI_GOLD : FAINT);
    }
}
