#!/usr/bin/env python3
"""Gera src/platform_pc/ui_assets.inc: letras e icones dos menus do port, ja em imagem (4 bits de alfa).

    python3 tools/ui/bake_ui.py --nunito nunito.ttf --icons msr.ttf --codepoints msr.codepoints \\
        --fallback DejaVuSans-Bold.ttf --out src/platform_pc/ui_assets.inc

Fontes (nao ficam no repositorio; licencas em tools/ui/LICENCAS.txt):
  Nunito (SIL OFL 1.1), Material Symbols Rounded (Apache 2.0), DejaVu Sans Bold (so os sinais que faltam).
So precisa rodar de novo para mudar tamanhos, letras ou icones. Precisa de Pillow com FreeType.
"""
import argparse
from PIL import Image, ImageDraw, ImageFont

SIZES = [(15, 700), (17, 700), (19, 800), (21, 800), (24, 800), (28, 800)]
BIG = (48, 800)      # so numeros (relogio)
ICON_SIZES = [18, 22, 26, 32, 40]
CHARS = [chr(c) for c in range(32, 127)] + [chr(c) for c in range(0xA1, 0x100) if c != 0xAD] + list("₽♂♀…–—‘’“”•×")
ICONS = [("DEX", None), ("BALL", None), ("BAG", None), ("GEAR", "radio"), ("CARD", "id_card"), ("SAVE", "save"),
         ("OPTS", "settings"), ("EXIT", "logout"), ("FIGHT", "swords"), ("RUN", "directions_run"), ("BACK", "undo"),
         ("BAIT", "nutrition"), ("MUD", "explosion"), ("GAME", "sports_esports"), ("LOOK", "palette"), ("SCREEN", "aspect_ratio"),
         ("CUBE", "deployed_code"), ("KEYS", "bolt"), ("STAR", "star"), ("CHECK", "check"), ("CHEV_R", "chevron_right"),
         ("CHEV_L", "chevron_left"), ("UP", "keyboard_arrow_up"), ("DOWN", "keyboard_arrow_down"), ("CLOCK", "schedule"),
         ("WARN", "warning"), ("POWER", "power_settings_new"), ("PLAY", "play_arrow"), ("SWAP", "swap_horiz")]

ap = argparse.ArgumentParser()
for a in ("nunito", "icons", "codepoints", "fallback", "out"):
    ap.add_argument("--" + a, required=True)
a = ap.parse_args()

data = bytearray()


def pack(im):
    """alfa 8 bits -> 4 bits, dois pixels por byte (o da esquerda na metade baixa), linhas alinhadas em byte"""
    off, (w, h), px = len(data), im.size, im.load()
    for y in range(h):
        for x in range(0, w, 2):
            lo = (px[x, y] + 8) // 17
            hi = (px[x + 1, y] + 8) // 17 if x + 1 < w else 0
            data.append(min(lo, 15) | min(hi, 15) << 4)
    return off


def font(path, size, wght):
    f = ImageFont.truetype(path, size)
    if wght:
        f.set_variation_by_axes([wght])
    return f


def has(f, ch):
    """a fonte tem a letra? (compara com o quadrado de "letra ausente")"""
    return ch == " " or bytes(f.getmask(ch)) != bytes(f.getmask(chr(0xFFFE)))


out = ["/* Gerado por tools/ui/bake_ui.py: nao editar. Letras: Nunito (SIL OFL 1.1); icones: Material Symbols Rounded",
       " * (Apache 2.0); licencas em tools/ui/LICENCAS.txt. */"]
fonts = []
for size, wght in SIZES + [BIG]:
    f, fb = font(a.nunito, size, wght), font(a.fallback, max(8, size * 86 // 100), 0)
    big = font(a.nunito, size * 16, wght)      # larguras sem arredondar
    cap = -f.getbbox("H", anchor="ls")[1]
    rows = []
    for ch in (list("0123456789:") if (size, wght) == BIG else CHARS):
        g = f if has(f, ch) else fb if has(fb, ch) else None
        if g is None:
            print("sem desenho:", repr(ch)); continue
        l, t, r, b = g.getbbox(ch, anchor="ls")
        adv = round(big.getlength(ch) * 4) if g is f else round(g.getlength(ch) * 64)
        if r <= l or b <= t:
            rows.append((ord(ch), 0, 0, 0, 0, adv, 0)); continue
        im = Image.new("L", (r - l + 2, b - t + 2), 0)
        ImageDraw.Draw(im).text((1 - l, 1 - t), ch, font=g, fill=255, anchor="ls")
        bb = im.getbbox()
        if bb is None:
            rows.append((ord(ch), 0, 0, 0, 0, adv, 0)); continue
        im = im.crop(bb)
        rows.append((ord(ch), im.width, im.height, l - 1 + bb[0], t - 1 + bb[1], adv, pack(im)))
    rows.sort()
    fonts.append((size, cap, len(rows)))
    out.append(f"static const UiGlyph k_glyphs{size}[{len(rows)}] = {{")
    out += ["    { %d, %d, %d, %d, %d, %d, %d }," % r for r in rows]
    out.append("};")
out.append("static const UiFontDef k_fonts[] = {")
out += [f"    {{ {s}, {c}, {n}, k_glyphs{s} }}," for s, c, n in fonts]
out.append("};")

cps = {}
for line in open(a.codepoints):
    n, c = line.split()
    cps[n] = int(c, 16)
SS = 8


def custom(name, n):
    """desenhos proprios, na malha de 24 unidades"""
    im = Image.new("L", (n * SS, n * SS), 0)
    d, k = ImageDraw.Draw(im), n * SS / 24
    B = lambda *v: [x * k for x in v]
    if name == "BALL":
        d.ellipse(B(1.6, 1.6, 22.4, 22.4), 255)
        d.rectangle(B(0, 10.9, 24, 13.1), 0)
        d.ellipse(B(7.4, 7.4, 16.6, 16.6), 0)
        d.ellipse(B(9.3, 9.3, 14.7, 14.7), 255)
    elif name == "DEX":
        d.rounded_rectangle(B(4, 1.8, 20, 22.2), 2.6 * k, 255)
        d.ellipse(B(7.3, 4.6, 16.7, 14.0), 0)
        d.ellipse(B(9.5, 6.8, 14.5, 11.8), 255)
        d.rounded_rectangle(B(7, 16, 17, 17.5), .75 * k, 0)
        d.rounded_rectangle(B(7, 18.7, 13.4, 20.2), .75 * k, 0)
    elif name == "BAG":
        d.rounded_rectangle(B(8, 1.4, 16, 9), 3.4 * k, 255)       # alca
        d.rounded_rectangle(B(10, 3.4, 14, 9), 1.6 * k, 0)
        d.rounded_rectangle(B(1.6, 12.2, 6, 20.4), 1.8 * k, 255)  # bolsos laterais
        d.rounded_rectangle(B(18, 12.2, 22.4, 20.4), 1.8 * k, 255)
        d.rounded_rectangle(B(3.4, 4.6, 20.6, 23.4), 5.4 * k, 0)
        d.rounded_rectangle(B(4.4, 5.4, 19.6, 22.6), 4.8 * k, 255)
        d.rounded_rectangle(B(7.4, 9.2, 16.6, 10.9), .85 * k, 0)
        d.rounded_rectangle(B(7.4, 13.4, 16.6, 19.8), 1.6 * k, 0)
        d.rounded_rectangle(B(9, 15, 15, 18.2), .8 * k, 255)
        d.rectangle(B(11.2, 13.4, 12.8, 16), 0)
    return im.resize((n, n), Image.LANCZOS)


table = []
for size in ICON_SIZES:
    f = ImageFont.truetype(a.icons, size * SS)
    ax = [x["name"] if isinstance(x["name"], str) else x["name"].decode() for x in f.get_variation_axes()]
    want = {"fill": 1, "grade": 0, "optical size": min(48, max(20, size)), "weight": 600}
    f.set_variation_by_axes([want[x.lower()] for x in ax])
    for name, src in ICONS:
        if src is None:
            im = custom(name, size)
        else:
            big = Image.new("L", (size * SS, size * SS), 0)
            ImageDraw.Draw(big).text((size * SS / 2, size * SS / 2), chr(cps[src]), font=f, fill=255, anchor="mm")
            bb = big.getbbox()     # centraliza pelo desenho
            c = Image.new("L", big.size, 0)
            c.paste(big.crop(bb), ((big.width - bb[2] + bb[0]) // 2, (big.height - bb[3] + bb[1]) // 2))
            im = c.resize((size, size), Image.LANCZOS)
        table.append(pack(im))
out.append(f"static const uint8_t k_icon_sizes[{len(ICON_SIZES)}] = {{ " + ", ".join(map(str, ICON_SIZES)) + " };")
out.append(f"static const uint32_t k_icon_off[{len(ICON_SIZES)}][{len(ICONS)}] = {{")
for i in range(len(ICON_SIZES)):
    out.append("    { " + ", ".join(map(str, table[i * len(ICONS):(i + 1) * len(ICONS)])) + " },")
out.append("};")
out.append(f"static const uint8_t k_bits[{len(data)}] = {{")
for i in range(0, len(data), 40):
    out.append("".join("%d," % b for b in data[i:i + 40]))
out.append("};")
open(a.out, "w", newline="\n").write("\n".join(x for x in out if x) + "\n")
print("bytes:", len(data), "icones:", ", ".join("UI_I_" + n for n, _ in ICONS))
