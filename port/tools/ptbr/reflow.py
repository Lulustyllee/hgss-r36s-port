"""Requebra as linhas pt-BR que passam da caixa de texto.

    python3 tools/ptbr/reflow.py [--write] [--list]

Dialogos (mensagens que o ingles pagina com \\r ou \\f): cada pagina larga demais e
refeita na largura da caixa; o que passar de duas linhas rola com \\f.
Textos fixos (descricoes): requebra sem passar do numero de linhas do ingles.
O que nao couber so com requebra e listado, para encurtar a mao.
"""
import argparse, re, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ptbr_lib import *

BOX = 216
TOK = re.compile(r"(?:\{[^{}]*\}|[^\s{}])+")


def wrap(font, text, limit):
    lines, cur = [], ""
    for w in TOK.findall(re.sub(r"\s+(?=[?!.,])", " ", text)):
        t = f"{cur} {w}" if cur else w
        if cur and font.line_px(t) > limit:
            lines.append(cur)
            cur = w
        else:
            cur = t
    if cur:
        lines.append(cur)
    return lines




def px(font, s):
    return max(font.line_px(l) for l in split_lines(s))


def fix(font, en, pt, bank_px, bank_lines):
    """(texto novo, cabe?)"""
    paged = bool(re.search(r"\\[rf]", en))
    limit = max(BOX, px(font, en)) if paged else max(min(BOX, bank_px), px(font, en))
    if px(font, pt) <= limit:
        return pt, True
    if not paged:
        lines = wrap(font, pt.replace("\\n", " "), limit)
        # o numero de linhas do proprio ingles e sempre seguro; o do banco vale para descricoes
        if len(lines) <= max(split_n(en), bank_lines) and all(font.line_px(l) <= limit for l in lines):
            return "\\n".join(lines), True
        return pt, False
    parts, ok = [], True
    for scr in pt.split("\\r"):
        if px(font, scr) <= limit:
            parts.append(scr)
            continue
        lines = wrap(font, re.sub(r"\\[nf]", " ", scr), limit)
        ok &= all(font.line_px(l) <= limit for l in lines)
        tail = "\\f" if scr.endswith("\\f") else "\\n" if scr.endswith("\\n") else ""
        parts.append("".join(l if i == 0 else ("\\n" if i == 1 else "\\f") + l for i, l in enumerate(lines)) + tail)
    return "\\r".join(parts), ok


def split_n(s):
    return s.count("\\n") + 1


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--write", action="store_true")
    ap.add_argument("--list", action="store_true")
    ap.add_argument("--skip", default="", help="bancos a ignorar, separados por virgula")
    a = ap.parse_args()
    font = default_font()
    skip = {int(x) for x in a.skip.split(",") if x}
    changed = left = 0
    for b, path in bank_files().items():
        pt = load_pt(b)
        if not pt or b in skip:
            continue
        en = {r[0]: r[2] for r in parse_gmm(path)}
        fixed = [e for e in en.values() if e and not re.search(r"\\[rf]", e)]
        bank_px = max((px(font, e) for e in fixed), default=BOX)
        multi = [split_n(e) for e in fixed if "\\n" in e]
        # so confia no numero de linhas do banco quando a maioria usa mais de uma linha
        # banco de dialogo: toda mensagem usa a caixa padrao, de duas linhas
        dialogue = sum(bool(re.search(r"\\[rf]", e)) for e in en.values()) > 0
        bank_lines = max(multi) if len(multi) > len(fixed) * 0.6 and max(multi, default=9) <= 5 else 1
        if dialogue or b == 805:   # 805 usa a mesma janela de 803/804
            bank_px = BOX
        if dialogue:
            bank_lines = max(bank_lines, 2)
        n = 0
        for k, v in pt.items():
            if not en.get(k):
                continue
            new, ok = fix(font, en[k], v, bank_px, bank_lines)
            if new != v:
                pt[k] = new
                n += 1
            if not ok:
                left += 1
                if a.list:
                    print(f"{k}\t{px(font, new)}\t{max(min(BOX, bank_px), px(font, en[k]))}\t{split_n(en[k])}\t{new}")
        changed += n
        if n and a.write:
            save_pt(b, pt)
    print(f"requebradas {changed}, ainda largas {left}", file=sys.stderr)


if __name__ == "__main__":
    main()
