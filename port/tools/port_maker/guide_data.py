"""Rewrites the DEX line of web/index.html from the game's own table, so that the guide and the Fn help say the same.
python guide_data.py path/to/src/platform_pc/dex_extra_pc.h"""
import json, pathlib, re, sys
t = pathlib.Path(sys.argv[1]).read_text(encoding="utf-8").replace("\\\n", " ")
def pick(ss):   # what the preprocessor keeps for this version
    out, on = [], True
    for l in t.split("\n"):
        if l.startswith("#ifdef SOULSILVER"): on = ss
        elif l.startswith("#else"): on = not ss
        elif l.startswith("#endif"): on = True
        elif on: out.append(l)
    return "\n".join(out)
def rows(s, name):
    body = re.search(rf"#define {name}\(X\)(.*)", s)[1]
    return [[x.strip().strip('"') for x in re.findall(r'\s*("[^"]*"|[^,]+)', a)] for a in re.findall(r"X\(((?:\"[^\"]*\"|[^()\"])*)\)", body)]
D = {}
for v in ("ss", "hg"):
    s = pick(v == "ss"); places = dict(re.findall(r'P\((\w+),\s*"([^"]*)"', s))
    D[v] = {"ex" + o: [[r[1], r[2], r[6], int(r[7]) / 10] for r in rows(s, "DEX_EXCL_" + o.upper())] for o in ("hg", "ss")}
    src = [r for n in ("DEX_SWARM_9", "DEX_SWARM_3", "DEX_SOURCES") for r in rows(s, n)]
    for k, kind in (("swarm", "DX_SWARM"), ("radio", "DX_RADIO"), ("tree", "DX_TREE")): D[v][k] = [[r[1], r[2]] for r in src if r[3] == kind]
    ex = rows(s, "DEX_EXTRA")
    for k, kind in (("starter", "DX_STARTER"), ("rare", "DX_RARE"), ("legend", "DX_LEGEND")): D[v][k] = [[r[1], places[r[2]]] for r in ex if r[3] == kind]
    D[v]["safari"] = [[r[1], *map(int, r[2:8])] for r in rows(s, "DEX_SAFARI")]
    n = {k: len(x) for k, x in D[v].items()}; print(v, n)
    assert n == dict(exhg=11, exss=11, swarm=10, radio=8, tree=8, starter=12, rare=16, legend=15, safari=23), n
common = {k: D["ss"][k] for k in ("radio", "tree", "starter", "rare", "legend", "safari") if D["ss"][k] == D["hg"][k]}
for v in ("ss", "hg"):
    for k in common: del D[v][k]
p = pathlib.Path(__file__).parent / "web/index.html"; h = p.read_text(encoding="utf-8")
line = "const DEX=" + json.dumps({**D, **common}, ensure_ascii=False, separators=(",", ":"))
h, n = re.subn(r"(?m)^const DEX=.*$", lambda _: line, h); assert n == 1
p.write_text(h, encoding="utf-8", newline="\n")
