#!/usr/bin/env python3
"""Builds tools/ptbr/priority.json (+ prints a table): every text bank with its
message count, who uses it (source files / scripts) and a priority class.

    python tools/ptbr/prioritize.py [--table] [--write]

Classes (see README.md):
  P0 battle text            P1 menus/UI (bag, party, summary, options, main menu,
  P2 field menus/gear       pokegear, trainer card, shop, PC, save, ...)
  P3 story/NPC scripts      P4 descriptions (moves/abilities/items/pokedex...)
  P5 minor (minigames, wifi, other)   SKIP names (Pokemon, moves, items, abilities,
  types, ...) that stay in English by user decision, and banks with no text.
"""
import argparse, json, os, re, subprocess, collections
from ptbr_lib import *

# Banks that hold names kept in English (decision: Pokemon, moves, items stay English).
# (bank -> label)
NAME_BANKS = {
    237: "Pokemon species names", 750: "move names", 222: "item names (singular)",
    223: "item names (plural/ lower)", 720: "ability names", 735: "type names",
    279: "map/location names", 729: "trainer names", 224: "item names (plural)",
    238: "species names with article", 751: "move names (uppercase)", 27: "frontier trainer names",
    812: "pokedex weights (units)", 813: "pokedex weights (units)", 437: "debug", 154: "debug", 175: "debug",
}
# Description banks: translate late, only after the interface.
DESC_BANKS = {221: "item descriptions", 749: "move descriptions", 724: "ability descriptions"}

RULES = [  # (class, label, regex on the includer paths)
    ("P0", "battle", r"^src/battle/|battle"),
    ("P1", "bag/items menu", r"item_menu|bag|use_item|shop|mart|pokemart"),
    ("P1", "party/summary/pokemon menus", r"party_menu|pokemon_summary|summary|move_reminder|move_relearner|pokemon_storage|pokemon_pc|box"),
    ("P1", "options/main menu/save/trainer card", r"option|main_menu|title|save|trainer_card|start_menu|field_menu|name_?(input|screen)|naming"),
    ("P2", "pokegear/pokedex/map", r"pokegear|pokedex|town_map|phone|radio|poketch"),
    ("P4", "descriptions", r"description|desc"),
    ("P5", "minigames/wifi/misc", r"pokeathlon|wifi|union_room|battle_?frontier|colosseum|mystery_gift|voltorb|slot|poke_?walker|safari|bug_contest"),
]


def includers():
    """bank -> set of repo paths that reference it."""
    use = collections.defaultdict(set)
    pat = re.compile(r"msg_(\d{4})(?:_\w+)?\.h|NARC_msg_msg_(\d{4})(?:_\w+)?_bin|NARC_msg_msg_(\d{4})")
    out = subprocess.run(["grep", "-rnoE", r"msgdata/msg/msg_[0-9]{4}[A-Za-z0-9_]*\.h|NARC_msg_msg_[0-9]{4}[A-Za-z0-9_]*_bin",
                          "src", "files/fielddata", "include", "--include=*.c", "--include=*.s", "--include=*.h", "--include=*.inc"],
                         cwd=ROOT, capture_output=True, text=True).stdout
    for l in out.splitlines():
        path, _, _, tok = l.split(":", 3)[0], None, None, l.rsplit(":", 1)[1]
        m = re.search(r"msg_(\d{4})", tok)
        if m:
            use[int(m.group(1))].add(path)
    return use


# Manual corrections of the path heuristics: bank -> (class, label)
OVERRIDES = {
    3: ("P3", "common field strings (msg_0003_EVERYWHERE, used by every map script)"),
    728: ("P3", "trainer battle dialogue"), 265: ("P3", "following-Pokemon dialogue"),
    13: ("P5", "VS recorder / frontier record"), 21: ("P5", "Apricorn box"), 22: ("P5", "Aprijuice"),
    274: ("P5", "Pokewalker"), 775: ("P5", "Wi-Fi / GTS"), 723: ("P5", "Battle Tower"),
}


def classify(bank, paths, label):
    if bank in OVERRIDES:
        return OVERRIDES[bank]
    if bank in NAME_BANKS:
        return "SKIP", "names kept in English: " + NAME_BANKS[bank]
    if bank in DESC_BANKS:
        return "P4", DESC_BANKS[bank]
    if any(p.endswith(("pokedex_species_text.c", "dex_mon_measures.c")) for p in paths):
        return "P4", "pokedex entries / categories"
    if bank in (191,):
        return "P1", "status/condition names"
    if bank in (440,):
        return "P5", "staff credits"
    joined = " ".join(sorted(paths))
    battle = [p for p in paths if p.startswith("src/battle/")]
    if battle and len(battle) >= max(1, len(paths) // 2):
        return "P0", "battle"
    scripts = [p for p in paths if p.endswith(".s")]
    code = [p for p in paths if p.endswith(".c")]
    for cls, lab, rx in RULES[1:]:
        if code and re.search(rx, " ".join(code)):
            return cls, lab
    if scripts and not code:
        return "P3", "story/NPC scripts (%d scripts)" % len(scripts)
    if not paths:
        return "P3", "map/NPC dialogue (bank chosen by map header, not referenced by name)"
    if code:
        return "P5", "other code: " + ", ".join(sorted(os.path.basename(c) for c in code)[:3])
    if scripts:
        return "P3", "scripts + code"
    return "P5", "unreferenced / unknown"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--write", action="store_true")
    ap.add_argument("--table", action="store_true")
    a = ap.parse_args()
    use = includers()
    rows = []
    for bank, g in bank_files().items():
        msgs = parse_gmm(g)
        tr = [e for _, _, e in msgs if re.search(r"[A-Za-z]{2}", PLACEHOLDER_RE.sub("", CTRL_RE.sub(" ", e)))]
        pt = load_pt(bank)
        cls, lab = classify(bank, use.get(bank, set()), g.stem)
        if not tr:
            cls, lab = "SKIP", "no text"
        rows.append({"bank": bank, "file": g.name, "priority": cls, "category": lab,
                     "messages": len(tr), "chars": sum(len(e) for e in tr),
                     "translated": sum(1 for r, _, e in msgs if r in pt),
                     "users": sorted(use.get(bank, set()))[:4], "n_users": len(use.get(bank, set()))})
    order = {"P0": 0, "P1": 1, "P2": 2, "P3": 3, "P4": 4, "P5": 5, "SKIP": 6}
    rows.sort(key=lambda r: (order[r["priority"]], -r["messages"]))
    if a.write:
        json.dump({"banks": rows}, open(os.path.join(os.path.dirname(__file__), "priority.json"), "w", encoding="utf-8"),
                  indent=1, ensure_ascii=False)
    summ = collections.OrderedDict()
    for r in rows:
        s = summ.setdefault(r["priority"], [0, 0, 0, 0])
        s[0] += 1; s[1] += r["messages"]; s[2] += r["chars"]; s[3] += r["translated"]
    for k, v in summ.items():
        print(f"{k}: {v[0]} banks, {v[1]} messages, {v[2]} chars, {v[3]} translated")
    if a.table:
        for r in rows:
            print(f'{r["priority"]:4} {r["bank"]:04d} {r["messages"]:5} {r["category"][:40]:40} {",".join(os.path.basename(u) for u in r["users"][:2])}')


if __name__ == "__main__":
    main()