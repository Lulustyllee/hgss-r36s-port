"""Shared helpers for the pt-BR text pipeline (tools/ptbr/).

Banks are the repository's files/msgdata/msg/msg_NNNN*.gmm (English text).
Translations live next to them as sidecars: files/msgdata/msg_pt/msg_NNNN.json

    {"bank": 197, "messages": {"msg_0197_00001": "{STRVAR_1 1, 0, 0} ganhou\\n...\\r"}}

The value is the *decoded* message string (as in the gmm, XML unescaped):
real "\\n", "\\r", "\\f" are written as the two characters backslash+n etc,
exactly like the gmm. Messages without a pt entry fall back to English.
"""
import json
import os
import pathlib
import re
import struct
from xml.sax.saxutils import escape, unescape

ROOT = pathlib.Path(__file__).resolve().parents[2]
MSG_DIR = ROOT / "files" / "msgdata" / "msg"
PT_DIR = pathlib.Path(os.environ.get("PTBR_PT_DIR") or ROOT / "files" / "msgdata" / "msg_pt")
CHARMAP = ROOT / "charmap.txt"

ROW_RE = re.compile(r'<row id="(?P<id>[^"]+)" index="(?P<idx>\d+)">(?P<body>.*?)</row>', re.S)
EN_RE = re.compile(r'(<language name="English">)(.*?)(</language>)', re.S)
PLACEHOLDER_RE = re.compile(r"\{[^{}]*\}")
CTRL_RE = re.compile(r"\\[nrf]")          # literal backslash-n/r/f in the gmm text


def bank_files():
    """{bank number: path of its gmm}"""
    out = {}
    for p in sorted(MSG_DIR.glob("msg_*.gmm")):
        m = re.match(r"msg_(\d{4})", p.stem)
        out[int(m.group(1))] = p
    return out


def parse_gmm(path):
    """[(id, index, english text decoded)] in file order."""
    text = pathlib.Path(path).read_text(encoding="utf-8")
    rows = []
    for m in ROW_RE.finditer(text):
        e = EN_RE.search(m.group("body"))
        rows.append((m.group("id"), int(m.group("idx")), unescape(e.group(2)) if e else ""))
    return rows


def load_pt(bank):
    p = PT_DIR / f"msg_{bank:04d}.json"
    if not p.is_file():
        return {}
    return json.loads(p.read_text(encoding="utf-8")).get("messages", {})


def save_pt(bank, messages):
    PT_DIR.mkdir(parents=True, exist_ok=True)
    p = PT_DIR / f"msg_{bank:04d}.json"
    data = {"bank": bank, "messages": dict(sorted(messages.items()))}
    p.write_text(json.dumps(data, ensure_ascii=False, indent=1) + "\n", encoding="utf-8", newline="\n")


def apply_pt_to_gmm(src_text, pt):
    """Returns src gmm text with the English strings replaced by pt where given."""
    def sub_row(m):
        rid = m.group("id")
        if rid not in pt:
            return m.group(0)
        body = EN_RE.sub(lambda e: e.group(1) + escape(pt[rid]) + e.group(3), m.group("body"), count=1)
        return m.group(0).replace(m.group("body"), body, 1)
    return ROW_RE.sub(sub_row, src_text)


# ---------------------------------------------------------------- validation
def placeholders(s):
    return PLACEHOLDER_RE.findall(s)


def controls(s):
    return CTRL_RE.findall(s)


def split_lines(s):
    """Visible lines of a message: split after each \\n \\r \\f terminator."""
    parts = re.split(r"(\\[nrf])", s)
    lines, cur = [], ""
    for p in parts:
        if CTRL_RE.fullmatch(p):
            lines.append(cur)
            cur = ""
        else:
            cur += p
    lines.append(cur)
    return lines


# charmap: char -> code, for supported-character checks
def load_charmap():
    cm = {}
    for l in CHARMAP.read_text(encoding="utf-8").splitlines():
        m = re.match(r"^([0-9A-Fa-f]{4})=(.*)$", l)
        if m and not m.group(2).startswith("{") and not m.group(2).startswith("\\"):
            cm.setdefault(m.group(2), int(m.group(1), 16))
    return cm


class FontWidths:
    """Glyph widths (px) of the system font, read from font.narc (a/0/1/6)."""
    STRVAR_PX = 56          # estimate of a {STRVAR} name (Pokemon/trainer/player name)

    def __init__(self, narc_path=None, member=0):
        self.w = None
        self.cm = load_charmap()
        if narc_path and os.path.isfile(narc_path):
            d = open(narc_path, "rb").read()
            btaf = d.find(b"BTAF")
            n = struct.unpack_from("<H", d, btaf + 8)[0]
            gm = d.find(b"GMIF") + 8
            s, e = struct.unpack_from("<II", d, btaf + 12 + 8 * member)
            hdr_size, wstart, nglyph = struct.unpack_from("<III", d, gm + s)
            self.w = d[gm + s + wstart: gm + s + wstart + nglyph]

    def glyph(self, ch):
        code = self.cm.get(ch)
        if code is None:
            return None
        if self.w is None:
            return 6
        return self.w[code - 1] if 0 < code <= len(self.w) else None

    def line_px(self, line):
        px = 0
        def add(chunk):
            nonlocal px
            for ch in chunk:
                g = self.glyph(ch)
                px += g if g is not None else 8
        pos = 0
        for m in PLACEHOLDER_RE.finditer(line):
            add(line[pos:m.start()])
            tok = m.group(0)
            if tok.startswith("{STRVAR"):
                px += self.STRVAR_PX
            pos = m.end()
        add(line[pos:])
        return px

    def unsupported(self, s):
        s = PLACEHOLDER_RE.sub("", CTRL_RE.sub("", s))
        return sorted({c for c in s if c not in self.cm and c != "\n"})


def default_font():
    cands = [os.environ.get("PHG_FONT_NARC", ""),
             "/tmp/ss1t/pc_data_ss/en/a/0/1/6"]
    for c in cands:
        if c and os.path.isfile(c):
            return FontWidths(c)
    return FontWidths(None)


def validate(rid, en, pt, font, max_px=None):
    """Returns (errors, warnings) for a pt translation of `en`."""
    err, warn = [], []
    if sorted(placeholders(en)) != sorted(placeholders(pt)):
        err.append(f"placeholders differ: {placeholders(en)} vs {placeholders(pt)}")
    if controls(en) != controls(pt):
        err.append(f"line terminators differ: {controls(en)} vs {controls(pt)}")
    if "\n" in pt or "\r" in pt or "\f" in pt:
        err.append("real control character in text (use literal backslash-n/r/f)")
    bad = font.unsupported(pt)
    if bad:
        err.append(f"characters not in charmap: {''.join(bad)}")
    en_max = max((font.line_px(l) for l in split_lines(en)), default=0)
    limit = max_px if max_px else max(208, en_max)
    for i, l in enumerate(split_lines(pt)):
        px = font.line_px(l)
        if px > limit:
            warn.append(f"line {i} ~{px}px > {limit}px: {l!r}")
    return err, warn