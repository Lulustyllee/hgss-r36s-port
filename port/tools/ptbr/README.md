# pt-BR (Portuguese, Brazil) text pipeline

`config.ini [options] language = pt` (or `--lang pt`, `PHG_LANG=pt`; `pt-br`,
`pt_br`, `ptbr` are accepted) shows the game text in Brazilian Portuguese.
Whatever has no translation stays English, **per message**. `en`, `fr` and
`auto` are unchanged.

## How it works

* Source text: `files/msgdata/msg/msg_NNNN*.gmm` (English, what msgenc compiles).
* Translations: sidecars `files/msgdata/msg_pt/msg_NNNN.json`:
  `{"bank": 197, "messages": {"msg_0197_00001": "<pt text>", ...}}`.
  The text is exactly what a gmm holds (XML-unescaped): control codes
  `{STRVAR_1 1, 0, 0}`, `{WAIT 5}`..., and line terminators written as the
  literal two characters `\n` `\r` `\f` (`\n` line break, `\r` scroll,
  `\f` new box). A sidecar is smaller and conflict-free compared to editing the
  828 gmm files; the English stays the reference.
* `tools/ptbr/build_lang_pt.py` (CMake target `phg_lang_pt`, part of `ALL`)
  re-encodes every bank that has a sidecar (gmm with the pt text swapped in ->
  `msgenc` with the same charmap and key as the English build) and packs all
  banks (untranslated ones reuse the English `.bin`) into
  `pc_data[_ss]/pt/a/0/2/7` (msgdata/msg.narc). It needs an extracted ROM (or
  `pc_data/en`) only for the NARC name table.
* Runtime (`src/platform_pc`): language `pt` puts `mods/pt`, `mods`,
  `pc_data/pt`, then the English data layers on the search path; the game code
  runs as LANGUAGE_ENGLISH (region E), so save format, Pokedex, etc. are the
  English ones. If `pc_data/pt` does not exist it falls back to `auto` with a
  warning. The ROM is picked as for `en` (the US ROM).
* Deploy: copy `pc_data_ss/pt/` (SoulSilver) / `pc_data/pt/` next to `en`.
* Manual build without CMake:
  `python tools/ptbr/build_lang_pt.py --template pc_data_ss/en --en-msg <build>/datagen/en_msg --hosttools <hosttools> --out pc_data_ss/pt`
  (`PTBR_PT_DIR=<dir>` reads the sidecars from another folder: handy for tests).

## Characters (charmap.txt / system font)

All Portuguese letters exist as glyphs (US font is the shared Western font) and
are encoded by msgenc (verified on screen, `ptbr_accents_test.png`):
`á à â ã é ê í ó ô õ ú ü ç` and `Á À Â Ã É Ê Í Ó Ô Õ Ú Ü Ç`, plus `ñ Ñ ¿ ¡ º ª “ ” ‘ ’ … ° ·`.
Missing: `« » – — ½ •`. Use instead: `« »` -> `“ ”`, `– —` -> `-`, `½` -> `1/2`.
Glyphs are 6 px wide (`i` 3-4 px, space 4 px) except a few narrow ones;
`ptbr_lib.FontWidths` reads the real widths from font.narc (a/0/1/6, member 0).
Typical dialogue box: ~208-216 px per line, 2 lines per box.

## Batch translation (cheap agents)

```
# 1. which banks first? (also prints a table)   -> priority.json
python tools/ptbr/prioritize.py --table --write
# 2. extract untranslated messages in batches of N: [{"id","en"}...]
python tools/ptbr/extract_batches.py --from-priority P1 --size 50 --out work/in
#    or --banks 45,10
# 3. translators read work/in/b_0045_000.json and write work/out/b_0045_000.json
#    as [{"id","pt"}...] (same ids/order). Prompt: see GUIDE below.
# 4. validate + merge (writes files/msgdata/msg_pt/*.json, rejects -> work/out/rejected.json)
PHG_FONT_NARC=<pc_data_ss>/en/a/0/1/6 python tools/ptbr/apply_batches.py work/out/*.json
#    --dry-run to only check; rejected.json can be fed back to the translator
# 5. rebuild the layer (cmake --build ... --target phg_lang_pt) and play.
```

`apply_batches.py` rejects a message if: `{...}` codes differ (multiset), the
sequence of `\n \r \f` differs, a real control character is present, a character
is not in the charmap, or the id/bank is unknown. Width is a warning
(a line longer than max(208 px, widest English line); `--strict-width` makes it
an error; `{STRVAR}` counts as 56 px).

Import from a pret-style JSON bank (`en_US`/`pt_BR` line lists), as done for
msg_0197: `python tools/ptbr/import_pret.py msg_0197.json`.

### Translator guide (give this to the batch agents)

* Output the same JSON list with `pt` instead of `en`; keep ids and order.
* Copy every `{...}` code unchanged (position may move); keep the same `\n`,
  `\r`, `\f` terminators, same number of lines, in the same order.
* Max ~30 visible characters per line (a name `{STRVAR}` counts ~9).
* Use accents (`á ã õ ç ...`); no `« » – —`; use `'` or `’`, `-`.
* Do NOT translate Pokemon, move, item and ability names, nor `{STRVAR}`s.
* Glossary: FIGHT=LUTAR, BAG=BOLSA, RUN=FUGIR, POKeMON=POKeMON, Lv.=Nv.,
  Exp. Points=pontos de Exp., What will X do?=O que X vai fazer?, super effective=super eficaz.
* Tone of the official games: short, direct.

## Priority (tools/ptbr/priority.json, counts of translatable messages)

| class | what | banks | messages | status |
|---|---|---|---|---|
| P0 | battle (0197, 0722 move texts, 0006/0005/0638/0445) | 6 | 1458 | 0197 done (1264) |
| P1 | bag, party, summary, options, main menu, save, naming, trainer card, PC | 32 | 1806 | - |
| P2 | Pokegear (phone/radio/map), Pokedex UI | 93 | 2127 | - |
| P3 | story/NPC (common 0003, trainers 0728, per-map banks) | 412 | 9442 | - |
| P4 | descriptions: items 0221, moves 0749, abilities, Pokedex entries (0803-0827) | 21 | 10787 | - |
| P5 | minigames, Wi-Fi, Battle Tower, Pokewalker, credits | 163 | 8039 | - |
| SKIP | names kept in English (species 0237, moves 0750/0751, items 0222/0224, abilities 0720, types, maps 0279, trainers 0729), debug, empty | 101 | 6877 | - |

Largest first within each class: `python tools/ptbr/prioritize.py --table`.
Classification is heuristic (who includes the bank); `OVERRIDES`/`NAME_BANKS`
in `prioritize.py` are the manual corrections.