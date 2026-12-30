#!/usr/bin/env python3
"""Monta a pasta do console a partir da SUA ROM e do executável já compilado.

Uso:  python3 tools/montar.py sua-rom.nds [--saida saida] [--exe caminho/do/executavel]

Serve a ROM americana do HeartGold ou do SoulSilver, sem modificações: o script confere e descobre qual é. O resultado é
<saida>/ports, para copiar em roms/ports. Se já houver um jogo montado ali, o save e o config.ini ficam como estão.
"""
import argparse, hashlib, pathlib, shutil, sys

RAIZ = pathlib.Path(__file__).resolve().parent.parent
MAKER = RAIZ / "port" / "tools" / "port_maker"
JOGOS = {   # SHA-1 da ROM: (título, pasta, executável)
    "4fcded0e2713dc03929845de631d0932ea2b5a37": ("Pokemon HeartGold", "phg_hg", "pokeheartgold"),
    "f8dc38ea20c17541a43b58c5e6d18c1732c7e582": ("Pokemon SoulSilver", "phg_ss", "pokesoulsilver"),
}


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("rom", type=pathlib.Path)
    ap.add_argument("--saida", type=pathlib.Path, default=RAIZ / "saida")
    ap.add_argument("--exe", type=pathlib.Path, help="padrão: build/hgss/build-r36s/<jogo>")
    a = ap.parse_args()
    if not a.rom.is_file():
        sys.exit(f"Não achei a ROM: {a.rom}")
    h = hashlib.sha1()
    with open(a.rom, "rb") as f:
        while b := f.read(1 << 20):
            h.update(b)
    if h.hexdigest() not in JOGOS:
        sys.exit("Esta ROM não serve. É preciso a americana do HeartGold ou do SoulSilver, extraída do .zip e sem tradução nem "
                 f"modificação.\nSHA-1 do seu arquivo: {h.hexdigest()}")
    titulo, pasta, nome = JOGOS[h.hexdigest()]
    exe = a.exe or RAIZ / "build" / "hgss" / "build-r36s" / nome
    if not exe.is_file():
        sys.exit(f"Não achei o executável do {titulo}: {exe}\nCompile antes (docs/COMPILAR.md) ou indique com --exe.")
    with open(exe, "rb") as f:
        elf = f.read(20)
    if elf[:4] != b"\x7fELF" or elf[18] != 183:
        sys.exit(f"{exe} não é um executável para o R36S (Linux ARM de 64 bits).")
    ports = a.saida / "ports"
    jogo = ports / pasta
    jogo.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(exe, jogo / nome)
    (jogo / nome).chmod(0o755)
    shutil.copyfile(a.rom, jogo / f"{nome}.nds")
    if not (jogo / "config.ini").exists():
        shutil.copyfile(MAKER / "config_r36s.ini", jogo / "config.ini")
    sh = (MAKER / "launcher.sh").read_text("utf-8")
    for marca, valor in (("@TITLE@", titulo), ("@DIR@", pasta), ("@EXE@", nome)):
        sh = sh.replace(marca, valor)
    atalho = ports / f"{titulo}.sh"
    atalho.write_bytes(sh.encode("utf-8"))
    atalho.chmod(0o755)
    print(f"{titulo}: pronto em {ports}\nCopie o conteúdo dessa pasta para roms/ports, no cartão, e atualize a lista de jogos.")


if __name__ == "__main__":
    main()
