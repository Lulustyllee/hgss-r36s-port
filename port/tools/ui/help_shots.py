"""Imagens da aba Ajuda do menu do Fn: help_shots.py LISTA DESTINO  (usa o ImageMagick)
LISTA: linhas "nome arquivo.png [x y largura altura]" (recorte 4:3 opcional, em pontos da foto).
Cada foto vira DESTINO/nome.bmp, 288x216 em 256 cores. Elas mostram o jogo: nao entram no repositorio."""
import pathlib, subprocess, sys

out = pathlib.Path(sys.argv[2]); out.mkdir(parents=True, exist_ok=True)
for ln in pathlib.Path(sys.argv[1]).read_text(encoding="utf-8").splitlines():
    if not ln.strip():
        continue
    name, src, *b = ln.split()
    crop = ["-crop", f"{b[2]}x{b[3]}+{b[0]}+{b[1]}", "+repage"] if b else []
    subprocess.run(["convert", src, "-alpha", "off", *crop, "-filter", "Lanczos", "-resize", "288x216!", "-colors", "256",
                    "-type", "Palette", "-compress", "none", f"BMP3:{out / name}.bmp"], check=True)
