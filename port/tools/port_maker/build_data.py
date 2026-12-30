"""Prepara data/ do gerador: build_data.py ROM_SS ROM_HG PT_DIR EXE_SS EXE_HG CONFIG AJUDA_DIR
PT_DIR = pacote pt ja montado (a/0/2/7). As ROMs so servem para calcular as diferencas.
AJUDA_DIR = fotos da aba Ajuda (tools/ui/help_shots.py)."""
import hashlib, json, pathlib, re, shutil, struct, sys, zlib
import nds
ss, hg, pt, es, eh, cfg, aj = map(pathlib.Path, sys.argv[1:]); D = pathlib.Path(__file__).parent / "data"; D.mkdir(exist_ok=True)
UI = pathlib.Path(__file__).resolve().parents[1] / "ui"
R = {}
for k, p in (("ss", ss), ("hg", hg)):
    d = p.read_bytes(); R[k] = {n: d[a:b] for n, (a, b) in nds.nitrofs(d).items()}
en = nds.narc_read(R["ss"]["a/0/2/7"]); assert R["ss"]["a/0/2/7"] == R["hg"]["a/0/2/7"]
raw, n = bytearray(), 0
for b, (x, y) in enumerate(zip(en, nds.narc_read((pt / "a/0/2/7").read_bytes()))):
    for i, (p, q) in enumerate(zip(nds.msg_read(x)[1], nds.msg_read(y)[1])):
        if p != q:
            raw += struct.pack(f"<HHH{len(q)}H", b, i, len(q), *q); n += 1
(D / "pt_text.bin").write_bytes(zlib.compress(raw, 9))
out = {"ss": {}, "hg": {}}
for p in R["ss"]:
    if R["ss"][p] == R["hg"][p]:
        continue
    for s, t in (("ss", "hg"), ("hg", "ss")):
        a, b = nds.narc_read(R[s][p]), nds.narc_read(R[t][p])
        m = {i: v.hex() for i, (u, v) in enumerate(zip(a, b)) if u != v}
        full = [bytes.fromhex(m[i]) if i in m else a[i] for i in range(len(a))]
        pad = next(q for q in ("ff", "00") if nds.narc_write(R[s][p], full, bytes.fromhex(q)) == R[t][p])
        out[t][p] = {"m": m, "pad": pad, "sha": hashlib.sha1(R[t][p]).hexdigest()}
(D / "versions.bin").write_bytes(zlib.compress(json.dumps(out).encode(), 9))
def neutral(src, dst):
    """O compilador grava a pasta de quem compilou; troca por uma neutra do mesmo tamanho."""
    d = src.read_bytes(); d = re.sub(rb"/home/[^/\0]+", lambda m: (b"/build" + b"_" * len(m[0]))[:len(m[0])], d); dst.write_bytes(d)
neutral(es, D / "pokesoulsilver"); neutral(eh, D / "pokeheartgold"); shutil.copyfile(UI / "LICENCAS.txt", D / "LICENCAS.txt"); shutil.copyfile(pathlib.Path(sys.base_prefix) / "LICENSE.txt", D / "LICENCA_PYTHON.txt")
shutil.copyfile(cfg, D / "config.ini")
shutil.copyfile(pathlib.Path(__file__).parent / "launcher.sh", D / "launcher.sh")
shutil.rmtree(D / "ajuda", ignore_errors=True); shutil.copytree(aj, D / "ajuda", ignore=lambda _, f: [x for x in f if not x.endswith(".bmp")])
print(n, "mensagens;", {t: {p: len(v["m"]) for p, v in d.items()} for t, d in out.items()}); print({f.name: f.stat().st_size for f in D.iterdir()})
