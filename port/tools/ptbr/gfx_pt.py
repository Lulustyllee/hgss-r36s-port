#!/usr/bin/env python3
"""Redesenha em pt-BR os textos que o jogo guarda como imagem.

    python3 tools/ptbr/gfx_pt.py --template pc_data_ss/en --out pc_data_ss/pt

Le os arquivos de graficos da ROM do proprio jogador (--template), apaga o texto em
ingles e desenha o portugues com as fontes abaixo. A saida contem dados do jogo:
nunca vai para o repositorio, so para a pasta de dados pt.

  a/1/5/2  YES / NO              a/0/0/8  etiquetas de tipo
  a/0/4/9  TRAINER CARD          a/0/6/8  Pokedex: botoes e etiquetas de tipo
"""
import argparse, os, struct, sys
from collections import Counter

# ------------------------------------------------------------------ formatos
def unlz(d):
    n = int.from_bytes(d[1:4], "little"); o = bytearray(); i = 4
    while len(o) < n:
        f = d[i]; i += 1
        for b in range(8):
            if len(o) >= n:
                break
            if f & (0x80 >> b):
                a, c = d[i], d[i + 1]; i += 2
                p = ((a & 15) << 8 | c) + 1
                for _ in range((a >> 4) + 3):
                    o.append(o[-p])
            else:
                o.append(d[i]); i += 1
    return bytes(o)


def lz(d):
    """LZ10 guloso, sem copias de distancia 1 (exigencia da descompressao em VRAM)."""
    out = bytearray(b"\x10" + len(d).to_bytes(3, "little")); i = 0
    while i < len(d):
        flag = 0; body = bytearray()
        for b in range(8):
            if i >= len(d):
                break
            best = bp = 0
            for l in range(min(18, len(d) - i), 2, -1):
                p = d.rfind(d[i:i + l], max(0, i - 4096), i + l - 2)
                if p >= 0 and i - p >= 2:
                    best, bp = l, i - p
                    break
            if best:
                flag |= 0x80 >> b
                body += bytes(((best - 3) << 4 | (bp - 1) >> 8, (bp - 1) & 255)); i += best
            else:
                body.append(d[i]); i += 1
        out.append(flag); out += body
    while len(out) % 4:
        out.append(0)
    return bytes(out)


class Narc:
    def __init__(s, path):
        s.d = open(path, "rb").read()
        s.b = s.d.find(b"BTAF"); n = struct.unpack_from("<H", s.d, s.b + 8)[0]
        s.g = s.d.find(b"GMIF"); g = s.g + 8
        s.m = [s.d[g + a:g + e] for a, e in (struct.unpack_from("<II", s.d, s.b + 12 + 8 * i) for i in range(n))]

    def save(s, path):
        tab = bytearray(); img = bytearray()
        for m in s.m:
            while len(img) % 4:
                img.append(0xFF)
            tab += struct.pack("<II", len(img), len(img) + len(m)); img += m
        while len(img) % 4:
            img.append(0xFF)
        d = bytearray(s.d[:s.g])
        d[s.b + 12:s.b + 12 + len(tab)] = tab
        d += b"GMIF" + struct.pack("<I", len(img) + 8) + img
        struct.pack_into("<I", d, 8, len(d))
        os.makedirs(os.path.dirname(path), exist_ok=True)
        if os.path.lexists(path):
            os.remove(path)       # pode ser um link para os dados da ROM
        open(path, "wb").write(d)


def section(m, tag):
    i = 16
    while m[i:i + 4] != tag:
        i += struct.unpack_from("<I", m, i + 4)[0]
    return i


class Char:
    def __init__(s, narc, idx):
        s.narc, s.idx = narc, idx
        raw = narc.m[idx]; s.packed = raw[:1] == b"\x10"
        s.raw = bytearray(unlz(raw) if s.packed else raw)
        i = section(s.raw, b"RAHC")
        s.bpp = 8 if struct.unpack_from("<I", s.raw, i + 12)[0] == 4 else 4
        s.off = i + 32; s.ts = s.bpp * 8; s.n = struct.unpack_from("<I", s.raw, i + 24)[0] // s.ts
        s.done = {}

    def get(s, t, x, y):
        o = s.off + t * s.ts
        if s.bpp == 8:
            return s.raw[o + y * 8 + x]
        v = s.raw[o + y * 4 + x // 2]
        return v >> 4 if x & 1 else v & 15

    def put(s, t, x, y, v):
        old = s.done.setdefault((t, x, y), v)
        if old != v:
            sys.exit(f"tile {t} usado com dois desenhos diferentes (membro {s.idx})")
        o = s.off + t * s.ts
        if s.bpp == 8:
            s.raw[o + y * 8 + x] = v
        else:
            o += y * 4 + x // 2
            s.raw[o] = s.raw[o] & 15 | v << 4 if x & 1 else s.raw[o] & 0xF0 | v

    def commit(s):
        s.narc.m[s.idx] = lz(bytes(s.raw)) if s.packed else bytes(s.raw)


class Screen:
    """Imagem montada por um NSCR sobre um Char (telas de ate 256x256)."""
    def __init__(s, char, raw):
        raw = unlz(raw) if raw[:1] == b"\x10" else raw
        i = section(raw, b"NRCS"); s.w, s.h = struct.unpack_from("<HH", raw, i + 8)
        n = struct.unpack_from("<I", raw, i + 16)[0]
        s.map = struct.unpack_from("<%dH" % (n // 2), raw, i + 20); s.c = char

    def loc(s, x, y):
        e = s.map[y // 8 * (s.w // 8) + x // 8]
        return e & 1023, 7 - x % 8 if e & 1024 else x % 8, 7 - y % 8 if e & 2048 else y % 8

    def get(s, x, y):
        return s.c.get(*s.loc(x, y))

    def put(s, x, y, v):
        s.c.put(*s.loc(x, y), v)


class Blocks:
    """Icone de sprite: lista de (x, y, colunas, linhas) em tiles, na ordem da memoria."""
    def __init__(s, char, objs):
        s.c, s.t = char, {}; t = 0
        for bx, by, w, h in objs:
            for y in range(h):
                for x in range(w):
                    s.t[bx + x, by + y] = t; t += 1

    def get(s, x, y):
        return s.c.get(s.t[x // 8, y // 8], x % 8, y % 8)

    def put(s, x, y, v):
        s.c.put(s.t[x // 8, y // 8], x % 8, y % 8, v)

# -------------------------------------------------------------------- fontes
def font(text):
    f = {}
    for block in text.strip().split("\n\n"):
        L = block.split("\n"); names = L[0].split(); cols = [r.split() for r in L[1:]]
        for i, n in enumerate(names):
            f[n] = [r[i] for r in cols]
    return f


# 6x8, traco de 2 pontos (botoes)
BOLD = font("""
A B C D E F G H
.####. #####. .##### #####. .##### .##### .##### ##..##
###### ###### ###### ###### ###### ###### ###### ##..##
##..## ##..## ##.... ##..## ##.... ##.... ##.... ##..##
##..## #####. ##.... ##..## #####. #####. ##.### ######
###### #####. ##.... ##..## #####. #####. ##.### ######
###### ##..## ##.... ##..## ##.... ##.... ##..## ##..##
##..## ###### ###### ###### ###### ##.... ###### ##..##
##..## #####. .##### #####. .##### ##.... .##### ##..##

I L M N O R S T
## ##.... ##...## ##..## .####. #####. .##### ######
## ##.... ###.### ###.## ###### ###### ###### ######
## ##.... ####### ###### ##..## ##..## ##.... ..##..
## ##.... ##.#.## ###### ##..## ##..## #####. ..##..
## ##.... ##...## ##.### ##..## #####. .##### ..##..
## ##.... ##...## ##..## ##..## #####. ....## ..##..
## ###### ##...## ##..## ###### ##..## ###### ..##..
## .##### ##...## ##..## .####. ##..## #####. ..##..

U V
##..## ##..##
##..## ##..##
##..## ##..##
##..## ##..##
##..## ##..##
##..## ##..##
###### .####.
.####. ..##..
""")

# 7 de altura, traco de 1 ponto (etiquetas de tipo)
THIN = font("""
A B C D E F G I L
.#. ##. .## ##. ### ### .## # #..
#.# #.# #.. #.# #.. #.. #.. # #..
#.# #.# #.. #.# #.. #.. #.. # #..
### ##. #.. #.# ##. ##. #.# # #..
#.# #.# #.. #.# #.. #.. #.# # #..
#.# #.# #.. #.# #.. #.. #.# # #..
#.# ##. .## ##. ### #.. .## # ###

M N O P Q R S T U
#...# #..# .#. ##. .##. ##. .## ### #.#
##.## ##.# #.# #.# #..# #.# #.. .#. #.#
#.#.# ##.# #.# #.# #..# #.# #.. .#. #.#
#...# #.## #.# ##. #..# ##. .#. .#. #.#
#...# #.## #.# #.. #..# #.# ..# .#. #.#
#...# #..# #.# #.. #.## #.# ..# .#. #.#
#...# #..# .#. #.. .### #.# ##. .#. .#.

V X Z ?
#.# #.# ### ##.
#.# #.# ..# ..#
#.# #.# ..# ..#
#.# .#. .#. .#.
#.# #.# #.. .#.
#.# #.# #.. ...
.#. #.# ### .#.
""")
ACCENT = {"Á": ("A", "ac"), "É": ("E", "ac"), "Í": ("I", "ac"), "Ã": ("A", "til"), "Ç": ("C", "ced")}


def layout(text, fnt, gap=1, tall=0, thick=False):
    """{(x, y)} aceso, largura; y=0 e o topo das maiusculas (acentos ficam acima)."""
    on, x = set(), 0
    for ch in text:
        if ch == " ":
            x += 3
            continue
        base, mark = ACCENT.get(ch, (ch, None))
        g = fnt[base]
        if tall:                       # estica ate a altura pedida
            g = [g[y * len(g) // tall] for y in range(tall)]
        w = len(g[0])
        on |= {(x + i, y) for y, r in enumerate(g) for i, c in enumerate(r) if c == "#"}
        mid = x + w // 2
        if mark == "ac":
            on |= {(mid + 1, -3), (mid, -2)} | ({(mid + 2, -3), (mid + 1, -2)} if thick else set())
        elif mark == "til":
            on |= ({(mid - 2, -2), (mid - 1, -3), (mid, -3), (mid, -2), (mid + 1, -2), (mid + 2, -3)} if thick
                   else {(mid - 1, -2), (mid, -3), (mid + 1, -2)})
        elif mark == "ced":
            on |= {(mid, len(g))}
        x += w + gap
    return on, x - gap


def draw(img, text, box, bg, fill, edge=None, style="outline", y=None, x=None, **kw):
    """Apaga box com a cor de fundo de cada linha e desenha o texto centrado.

    bg: coluna (fora do texto) de onde sai a cor de fundo de cada linha; None usa a
    cor mais comum da linha que nao seja do proprio texto."""
    x0, y0, x1, y1 = box
    on, w = layout(text, **kw)
    if w > x1 - x0:
        sys.exit(f"'{text}' tem {w} pontos e o espaco tem {x1 - x0}")
    ox = x0 + (x1 - x0 - w) // 2 if x is None else x
    pts = {(ox + a, y + b) for a, b in on}
    shade = set()
    if edge is not None:
        steps = [(1, 0), (0, 1), (1, 1)] if style == "shadow" else \
                [(a, b) for a in (-1, 0, 1) for b in (-1, 0, 1)]
        shade = {(a + c, b + d) for a, b in pts for c, d in steps} - pts
    row = {}
    for yy in range(y0, y1):
        cs = [img.get(xx, yy) for xx in range(x0, x1)]
        row[yy] = img.get(bg, yy) if bg is not None else \
            Counter([v for v in cs if v not in (fill, edge)] or cs).most_common(1)[0][0]
    for yy in range(y0, y1):
        for xx in range(x0, x1):
            img.put(xx, yy, fill if (xx, yy) in pts else edge if (xx, yy) in shade else row[yy])
    out = [p for p in pts | shade if not (x0 <= p[0] < x1 and y0 <= p[1] < y1)]
    if out:
        sys.exit(f"'{text}' sai da area: {sorted(out)[:4]}")

# --------------------------------------------------------------------- telas
TYPE_FILES = [234, 225, 227, 235, 229, 237, 231, 228, 238, 236, 226, 241, 233, 222, 223, 230, 221, 224,
              240, 219, 220, 232, 239]           # src/type_icon_resources.c
TYPES = ["NORMAL", "LUTADOR", "VOADOR", "VENENO", "TERRA", "PEDRA", "INSETO", "FANTAS.", "AÇO", "???", "FOGO", "ÁGUA",
         "PLANTA", "ELÉTR.", "PSÍQ.", "GELO", "DRAGÃO", "SOMBRIO", "ESTILO", "BELEZA", "FOFURA", "ESPERT.", "FORÇA"]
DEX_ORDER = ["NORMAL", "FOGO", "PLANTA", "ÁGUA", "ELÉTRICO", "PEDRA", "LUTADOR", "FANTASMA", "TERRA", "AÇO",
             "VENENO", "INSETO", "SOMBRIO", "GELO", "VOADOR", "PSÍQUICO", "DRAGÃO"]    # membros 36..52
THIN["."] = [".", ".", ".", ".", ".", ".", "#"]


def yes_no(a):
    n = Narc(a("a/1/5/2")); c = Char(n, 1)
    for s in range(2, 10):
        img = Screen(c, n.m[s]); cx = img.w // 2
        y0 = 11 if s < 6 else 19      # topo do contorno do texto original
        half = 16
        draw(img, "SIM" if s % 4 in (2, 3) else "NÃO", (cx - half, y0 - 3, cx + half, y0 + 11), cx - half - 1,
             2, 14, y=y0 + 1, fnt=BOLD, tall=9, thick=True)
    c.commit()
    return n


def type_icons(a):
    n = Narc(a("a/0/0/8"))
    for f, t in zip(TYPE_FILES, TYPES):
        c = Char(n, f); img = Blocks(c, [(0, 0, 4, 2)])
        draw(img, t, (1, 2, 31, 14), None, 15, 14, "shadow", y=5, fnt=THIN)
        c.commit()
    return n


def card(a):
    n = Narc(a("a/0/4/9")); c = Char(n, 41); img = Screen(c, n.m[47])
    draw(img, "TREINADOR", (24, 8, 120, 22), 23, 0x38, 0x15, "shadow", y=8, fnt=BOLD, tall=13)
    c.commit()
    return n


def dex(a):
    n = Narc(a("a/0/6/8")); c = Char(n, 4)
    def bar(s, top, buttons):
        img = Screen(c, n.m[s])
        for x0, x1, t in buttons:
            draw(img, t, (x0, top - 3 if "Á" in t else top, x1, top + 8), x0 - 1, 3, y=top, fnt=BOLD, thick=True)
    for s in (6, 71):
        bar(s, 22, [(8, 56, "BUSCAR"), (72, 120, "GRITO"), (136, 184, "DADOS"), (200, 248, "SAIR")])
    bar(5, 22, [(8, 56, "BUSCAR"), (104, 152, "ABRIR"), (200, 248, "SAIR")])
    bar(11, 12, [(8, 56, "ÁREA"), (72, 120, "MEDIDA"), (136, 184, "FORMAS"), (200, 248, "VOLTAR")])
    c.commit()
    for i, t in enumerate(DEX_ORDER):
        c = Char(n, 36 + i); img = Blocks(c, [(0, 0, 4, 2), (4, 0, 2, 2)])
        draw(img, t, (3, 2, 45, 14), None, 14, 15, "shadow", y=5, fnt=THIN, gap=2)
        c.commit()
    return n


class Src:
    def __init__(s, root): s.root = root
    def __call__(s, p): return os.path.join(s.root, p)


WORK = (("a/1/5/2", yes_no), ("a/0/0/8", type_icons), ("a/0/4/9", card), ("a/0/6/8", dex))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--template", required=True, help="dados extraidos da ROM (pc_data*/en)")
    ap.add_argument("--out", required=True)
    a = ap.parse_args(); src = Src(a.template)
    for path, fn in WORK:
        fn(src).save(os.path.join(a.out, path)); print("ok", path)


if __name__ == "__main__":
    main()
