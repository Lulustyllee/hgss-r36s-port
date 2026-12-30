#!/usr/bin/env python3
"""Import pt_BR translations from pret-style JSON banks (files/msgdata/msg/msg_NNNN.json
with "en_US" / "pt_BR" line lists) into the port's sidecars (files/msgdata/msg_pt/).

    python tools/ptbr/import_pret.py /path/to/msg_0197.json [...]  [--dry-run] [--max-px N]

Lines are joined, real \\n \\r \\f are written as the gmm's literal escapes.
The English text of the pret file must match the port's gmm (else the message is
skipped and reported). Validation: see ptbr_lib.validate().
"""
import argparse, json, re, sys
from ptbr_lib import *


def enc(lines):
    return "".join(lines).replace("\n", "\\n").replace("\r", "\\r").replace("\f", "\\f")


def norm(s):
    return s.replace("\u2019", "'").replace("\u2018", "'")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("files", nargs="+")
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--max-px", type=int)
    ap.add_argument("--strict", action="store_true", help="skip messages that fail validation errors")
    a = ap.parse_args()
    font = default_font()
    banks = bank_files()
    for f in a.files:
        m = re.search(r"msg_(\d{4})", f)
        bank = int(m.group(1))
        src = {r[0]: r[2] for r in parse_gmm(banks[bank])}
        data = json.load(open(f, encoding="utf-8"))
        cur = load_pt(bank)
        n_ok = n_en = n_err = 0
        warns = []
        for msg in data["messages"]:
            if "pt_BR" not in msg:
                continue
            rid = msg["id"]
            if rid not in src:
                print(f"{rid}: not in port gmm"); n_err += 1; continue
            en_pret, pt = enc(msg["en_US"]), enc(msg["pt_BR"])
            if norm(en_pret) != norm(src[rid]):
                n_en += 1
                if n_en <= 5:
                    print(f"{rid}: English differs from port gmm\n  pret: {en_pret!r}\n  port: {src[rid]!r}")
            err, warn = validate(rid, src[rid], pt, font, a.max_px)
            if err:
                n_err += 1
                print(f"{rid}: ERROR {err}")
                if a.strict:
                    continue
            warns += [f"{rid}: {w}" for w in warn]
            cur[rid] = pt
            n_ok += 1
        print(f"bank {bank}: imported {n_ok}, english-differs {n_en}, errors {n_err}, width warnings {len(warns)}")
        for w in warns[:15]:
            print("  warn", w)
        if not a.dry_run:
            save_pt(bank, cur)


if __name__ == "__main__":
    main()