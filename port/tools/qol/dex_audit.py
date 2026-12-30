"""Which species can a single save get? Reports facts from the game data, by version.
Sources: grass, surf, fishing, rock smash, radio, swarms, headbutt, Safari Zone, Bug-Catching Contest, scripts, NPC trades and the
port's own additions (sPcQolSwaps). Then evolution and breeding are followed. python3 tools/qol/dex_audit.py [--all]"""
import csv, json, pathlib, re, sys
R = pathlib.Path(__file__).resolve().parents[2]
J = lambda p: json.load(open(R / p))
ids = {}
for n, v in re.findall(r"#define SPECIES_(\w+)\s+\(?(\w+)", (R / "include/constants/species.h").read_text()):
    if v.isdigit(): ids[n] = int(v)
DEX = [n for n, i in sorted(ids.items(), key=lambda t: t[1]) if 1 <= i <= 493]
by_id = {ids[n]: n for n in DEX}
def walk(o, ver, out):
    """every species named under o, following the per-version branches"""
    if isinstance(o, str):
        if o.startswith("SPECIES_"): out.add(o[8:])
    elif isinstance(o, list):
        for x in o: walk(x, ver, out)
    elif isinstance(o, dict):
        for k, x in o.items():
            if k in ("HEARTGOLD", "SOULSILVER", "gold", "silver") and k not in ver: continue
            walk(x, ver, out)
def swaps(hg):
    s = (R / "src/field_system.c").read_text(); s = s[s.index("sPcQolSwaps[]"):]; a, b = s[:s.index("};")].split("#else")
    return re.findall(r"\{ SPECIES_(\w+), SPECIES_(\w+), \d+ \}", a if hg else b)
EV = [(e["baseSpecies"][8:], x["method"][4:], str(x["param"]), x["target"][8:]) for e in J("files/poketool/personal/evo.json")["evoTable"] for x in e["evos"]]
# scripts (GiveMon, WildBattle, GiveEgg), prizes, roamers, fossils, NPC trades and the port's quests (a choice of one, such as the starters, is not here); same in both versions unless noted
FIXED = """ARTICUNO ZAPDOS MOLTRES MEWTWO RAIKOU ENTEI SUICUNE LUGIA HO_OH LATIAS LATIOS KYOGRE GROUDON RAYQUAZA CELEBI ARCEUS
SNORLAX LAPRAS ELECTRODE SUDOWOODO GYARADOS TYROGUE DRATINI TOGEPI EEVEE MAREEP WOOPER SLUGMA TENTACOOL AERODACTYL
ABRA MR_MIME PORYGON ONIX MACHOP VOLTORB DODRIO RAPIDASH STEELIX SHUCKLE SPEAROW MAGNETON XATU PIKACHU RHYHORN BELDUM""".split()
ONLY = {"HEARTGOLD": "OMANYTE ANORITH EKANS".split(), "SOULSILVER": "KABUTO LILEEP SANDSHREW".split()}
PARENT = {b: a for a, _, _, b in EV}
BABY = {}                                   # what an egg gives: the root of the line (incense babies included)
for n in DEX:
    r = n
    while r in PARENT: r = PARENT[r]
    BABY[n] = r
EGGS = {b["species"]: b["eggGroups"] for b in J("files/poketool/personal/personal.json")["baseStats"]}
def sources(v):
    """{source: species}, only what the game really uses: the 20 swarm places, trees that exist, radio where there is grass"""
    code = dict(re.findall(r"#define (MAP_\w+)\s+\d+\s+// MAP_(\w+)", (R / "include/constants/maps.h").read_text()))
    lut = {code[m]: int(k) for m, k in re.findall(r"\{ (MAP_\w+),\s+(\d) \}", (R / "src/swarm.c").read_text())}
    assert len(lut) == 20, len(lut)
    out = {}
    def add(k, o):
        s = set(); walk(o, v, s); out.setdefault(k, set()).update(s - {"NONE"})
    for e in J("files/fielddata/encountdata/gs_enc_data.json")["encounters"]:
        land, name = e["land"], e["map"]
        if land["rate"]:
            add("grama", land["mons"]); add("radio Hoenn", e["hoenn"]); add("radio Sinnoh", e["sinnoh"])
        if e["surf"]["rate"]: add("surf", e["surf"])
        if e["rock_smash"]["rate"]: add("rock smash", e["rock_smash"])
        for r, x in e["fishing"].items():
            if x["rate"]: add("pesca", x)
        if any(x["rate"] for x in e["fishing"].values()): add("pesca", e["nightFish"])
        kind = lut.get(name)
        if kind is not None: add("enxame", e[("landSwarm", "surfSwarm", "fishSwarm")[kind]])
    for t in J("files/arc/headbutt.json")["tables"]:
        if t["Trees"]: add("headbutt", [t["CommonMons"], t["RareMons"]])
        if t["SecretTrees"]: add("headbutt", t["SecretMons"])
    add("safari", J("files/arc/safari_enc.json"))
    out["concurso"] = {r["species"][8:] for r in csv.DictReader(open(R / "files/data/mushi/mushi_encount.csv"))}
    return out
def wild(v):
    s = set().union(*sources(v).values())
    return (s | {b for a, b in swaps(v[0] == "HEARTGOLD") if a in s}) - {"NONE"}
def extras():
    """the port's additions of src/platform_pc/dex_extra_pc.h: {species: (place, how, [maps])}"""
    t = (R / "src/platform_pc/dex_extra_pc.h").read_text().replace("\\\n", " ")
    places = {m[0]: (m[1], re.findall(r"MAP_\w+", m[2])) for m in re.findall(r"P\((\w+),\s*\"[^\"]*\",\s*DX_(\w+),([^)]*)\)", t)}
    return {sp: (pl, *places[pl]) for sp, pl in re.findall(r"X\((\w+),\s*\"[^\"]*\",\s*(\w+),", t)}
def map_check():
    """every place of an addition must have that kind of encounter on each of its maps"""
    code = dict(re.findall(r"#define (MAP_\w+)\s+\d+\s+// MAP_(\w+)", (R / "include/constants/maps.h").read_text()))
    enc = {e["map"]: e for e in J("files/fielddata/encountdata/gs_enc_data.json")["encounters"]}
    bad = set()
    for sp, (pl, how, maps) in extras().items():
        for m in maps:
            e = enc.get(code.get(m))
            rate = 0 if e is None else e["land"]["rate"] if how == "LAND" else e["surf"]["rate"] if how == "SURF" else min(e["fishing"][r]["rate"] for r in e["fishing"])
            if not rate: bad.add(f"{pl}: {m} {how}")
    return sorted(bad)
def closure(s, blocked):
    s = set(s); n = 0
    while n != len(s):
        n = len(s)
        s |= {b for a, m, _, b in EV if a in s and not any(m.startswith(x) for x in blocked)}
        s |= {BABY[a] for a in s if "EGG_GROUP_UNDISCOVERED" not in EGGS.get(a, []) and a in BABY}
        if "MANAPHY" in s: s.add("PHIONE")
    return s
if __name__ == "__main__":
    print("lugares sem esse tipo de encontro:", ", ".join(map_check()) or "nenhum")
    for v in (("HEARTGOLD", "gold"), ("SOULSILVER", "silver")):
        base = wild(v) | set(FIXED) | set(ONLY[v[0]])
        native = closure(base, ("TRADE", "BEAUTY", "CORONET", "ETERNA", "ROUTE217"))
        # the port: extras, every fossil, the three of the Mystri Stage, evolutions without trade
        got = closure(base | set(extras()) | set("OMANYTE KABUTO LILEEP ANORITH CRANIDOS SHIELDON DIALGA PALKIA GIRATINA".split()), ())
        print(f"{v[0]}: {len(native)} sem complete_dex, {len(got)} com ele, de {len(DEX)}. Faltam:", ", ".join(n for n in DEX if n not in got) or "nenhum")
        if "--all" in sys.argv:
            print("  so com complete_dex:", ", ".join(n for n in DEX if n in got and n not in native))
