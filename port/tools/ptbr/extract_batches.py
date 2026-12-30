#!/usr/bin/env python3
"""Extracts messages still without pt-BR into JSON batches for (cheap) translators.

    python tools/ptbr/extract_batches.py --banks 40,191 --size 50 --out work/batches
    python tools/ptbr/extract_batches.py --from-priority P1 --size 50 --out work/batches

Output: <out>/b_<bank>_<NNN>.json, a list of {"id", "en"}; the translator returns a
list of {"id", "pt"} (same ids, same order). Strings keep the gmm escapes: a literal
backslash-n / backslash-r / backslash-f ends a line, {...} are control codes.
Skipped: empty text, text without letters (only codes), and ids already translated.
"""
import argparse, json, re, sys, os
from ptbr_lib import *


def translatable(en):
    return bool(re.search(r"[A-Za-z]{2}", PLACEHOLDER_RE.sub("", CTRL_RE.sub(" ", en))))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--banks", help="comma list of bank numbers")
    ap.add_argument("--from-priority", help="P0..P5 or 'all' (tools/ptbr/priority.json)")
    ap.add_argument("--size", type=int, default=50)
    ap.add_argument("--out", required=True)
    ap.add_argument("--include-translated", action="store_true")
    a = ap.parse_args()
    files = bank_files()
    banks = []
    if a.banks:
        banks = [int(x) for x in a.banks.split(",")]
    if a.from_priority:
        pr = json.load(open(os.path.join(os.path.dirname(__file__), "priority.json"), encoding="utf-8"))
        banks += [b["bank"] for b in pr["banks"] if a.from_priority == "all" or b["priority"] == a.from_priority]
    if not banks:
        sys.exit("give --banks or --from-priority")
    os.makedirs(a.out, exist_ok=True)
    total = nb = 0
    for bank in banks:
        pt = load_pt(bank)
        items = [{"id": rid, "en": en} for rid, idx, en in parse_gmm(files[bank])
                 if translatable(en) and (a.include_translated or rid not in pt)]
        for i in range(0, len(items), a.size):
            p = os.path.join(a.out, f"b_{bank:04d}_{i // a.size:03d}.json")
            json.dump(items[i:i + a.size], open(p, "w", encoding="utf-8", newline="\n"), ensure_ascii=False, indent=1)
            nb += 1
        total += len(items)
    print(f"{total} messages in {nb} batches -> {a.out}")


if __name__ == "__main__":
    main()