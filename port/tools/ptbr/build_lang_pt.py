#!/usr/bin/env python3
"""Builds the pt-BR data layer (pc_data/pt or pc_data_ss/pt): only a/0/2/7
(msgdata/msg.narc). Messages with a pt entry in files/msgdata/msg_pt/*.json are
re-encoded with msgenc (same keys/charmap as the English build); everything else
reuses the English .bin, so untranslated text falls back to English per message.

    python tools/ptbr/build_lang_pt.py --template pc_data/en --en-msg build/datagen/en_msg \
        --hosttools build/hosttools --out pc_data/pt [--stamp FILE]
"""
import argparse, os, re, subprocess, sys, tempfile, pathlib
from ptbr_lib import *
sys.path.insert(0, str(ROOT / "tools" / "pc_port"))
from build_lang_en import read_narc, write_narc, MSG_NARC
from gen_msg import keys_from_mk


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--template", required=True, help="data dir with a/0/2/7 (ROM or English layer)")
    ap.add_argument("--en-msg", required=True)
    ap.add_argument("--hosttools", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--stamp")
    a = ap.parse_args()

    count, btnf = read_narc(os.path.join(a.template, MSG_NARC))
    banks = {}
    for name in os.listdir(a.en_msg):
        m = re.match(r"^msg_(\d{4})(?:_\w+)?\.bin$", name)
        if m:
            banks[int(m.group(1))] = os.path.join(a.en_msg, name)
    missing = [k for k in range(count) if k not in banks]
    if missing:
        sys.exit(f"English text banks missing: {missing[:10]}...")
    gmms = bank_files()
    keys = keys_from_mk()
    msgenc = os.path.abspath(os.path.join(a.hosttools, "msgenc"))
    members, translated, nmsg = [], 0, 0
    with tempfile.TemporaryDirectory() as tmp:
        for k in range(count):
            pt = load_pt(k)
            if not pt or k not in gmms:
                members.append(open(banks[k], "rb").read())
                continue
            g = gmms[k]
            gm = os.path.join(tmp, g.name)
            open(gm, "w", encoding="utf-8", newline="\n").write(apply_pt_to_gmm(g.read_text(encoding="utf-8"), pt))
            out = os.path.join(tmp, g.stem + ".bin")
            cmd = [msgenc, "-e", "-c", str(CHARMAP), "--gmm", "-H", os.path.join(tmp, g.stem + ".h"), gm, out]
            if g.stem in keys:
                cmd += ["-k", keys[g.stem]]
            p = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
            if p.returncode != 0 or not os.path.isfile(out):
                sys.exit(f"msgenc failed for {g.name}: {p.stderr}")
            members.append(open(out, "rb").read())
            translated += 1
            nmsg += len(pt)
    write_narc(os.path.join(a.out, MSG_NARC), members, btnf)
    print(f"{a.out}: {count} banks, {translated} with pt-BR ({nmsg} messages)")
    if a.stamp:
        open(a.stamp, "w").close()


if __name__ == "__main__":
    main()