#!/usr/bin/env python3
"""Validates and merges translated batches into files/msgdata/msg_pt/.

    python tools/ptbr/apply_batches.py work/out/*.json [--dry-run] [--max-px N] [--allow-warnings]

Each file: list of {"id", "pt"}  (the id carries the bank: msg_0040_00003).
Checks per message: same {placeholders}, same \n \r \f sequence, no real control
chars, every character in charmap.txt, line width (px, from the game font) within
max(208, widest English line). Messages with errors are NOT written and are
listed in <first file dir>/rejected.json as {"id","en","pt","errors"} so they can
be sent back for another round. Width problems are warnings unless --strict-width.
Needs the font for exact widths: PHG_FONT_NARC=<pc_data*/en/a/0/1/6> (else a flat 6 px guess).
"""
import argparse, json, os, re, sys, collections
from ptbr_lib import *


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("files", nargs="+")
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--max-px", type=int)
    ap.add_argument("--strict-width", action="store_true")
    a = ap.parse_args()
    font = default_font()
    if font.w is None:
        print("WARNING: no font NARC (set PHG_FONT_NARC); widths are rough")
    gmms = bank_files()
    src = {}
    def en_of(bank):
        if bank not in src:
            src[bank] = {r[0]: r[2] for r in parse_gmm(gmms[bank])}
        return src[bank]
    new = collections.defaultdict(dict)
    rejected, warns, n_in = [], [], 0
    for f in a.files:
        for item in json.load(open(f, encoding="utf-8")):
            n_in += 1
            rid, pt = item["id"], item.get("pt")
            m = re.match(r"msg_(\d{4})_", rid) or re.search(r"b_(\d{4})_", os.path.basename(f))
            bank = int(m.group(1))
            en = en_of(bank).get(rid)
            if en is None or not isinstance(pt, str):
                rejected.append({"id": rid, "en": en, "pt": pt, "errors": ["unknown id or missing pt"]})
                continue
            err, warn = validate(rid, en, pt, font, a.max_px)
            if a.strict_width and warn:
                err += warn
            elif warn:
                warns.append((rid, warn))
            if err:
                rejected.append({"id": rid, "en": en, "pt": pt, "errors": err})
            else:
                new[bank][rid] = pt
    ok = sum(len(v) for v in new.values())
    print(f"{n_in} in, {ok} accepted, {len(rejected)} rejected, {len(warns)} width warnings")
    for rid, w in warns[:10]:
        print(" warn", rid, w[0])
    if rejected:
        rp = os.path.join(os.path.dirname(os.path.abspath(a.files[0])), "rejected.json")
        json.dump(rejected, open(rp, "w", encoding="utf-8"), ensure_ascii=False, indent=1)
        print("rejected ->", rp)
        for r in rejected[:10]:
            print(" rej", r["id"], r["errors"])
    if not a.dry_run:
        for bank, msgs in new.items():
            cur = load_pt(bank)
            cur.update(msgs)
            save_pt(bank, cur)
        print("written banks:", sorted(new))


if __name__ == "__main__":
    main()