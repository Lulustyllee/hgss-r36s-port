"""Prepara pub/data para o programa publico: build_pub.py <pasta deste repositorio> <pasta com os cabecalhos da SDL2 2.x> [LICENSE.txt do Python]"""
import pathlib, shutil, sys, zipfile
R, H = map(pathlib.Path, sys.argv[1:3]); A = pathlib.Path(__file__).resolve().parent; D = A / "pub/data"; shutil.rmtree(D, ignore_errors=True); D.mkdir(parents=True)
SKIP = ("tools/port_maker/", "tools/uitest/", "tools/ptbr/", "tools/ui/", "docs/", "tools/r36s/")


def add(z, name, b):     # data fixa: o mesmo conteudo da sempre o mesmo arquivo
    i = zipfile.ZipInfo(name, (2026, 1, 1, 0, 0, 0)); i.compress_type = zipfile.ZIP_DEFLATED; i.external_attr = 0o644 << 16; z.writestr(i, b, compresslevel=9)


lf = lambda f: f.read_bytes().replace(b"\r\n", b"\n") if f.suffix in (".c", ".h", ".inc", ".py", ".txt", ".json", ".cmake", ".md", ".patch", ".sh", ".ini") else f.read_bytes()
with zipfile.ZipFile(D / "port.zip", "w") as z:
    add(z, "alteracoes.patch", (R / "patches/alteracoes.patch").read_bytes())
    for f in sorted((R / "port").rglob("*")):
        r = f.relative_to(R / "port").as_posix()
        if f.is_file() and not r.startswith(SKIP) and "__pycache__" not in r: add(z, "port/" + r, lf(f))
with zipfile.ZipFile(D / "sdl.zip", "w") as z:
    for f in sorted(H.glob("*.h")): add(z, f.name, f.read_bytes())
for n in ("receita.json", "sdl_simbolos.txt", "launcher.sh"): shutil.copyfile(A / n, D / n)
shutil.copyfile(A / "config_r36s.ini", D / "config.ini"); shutil.copyfile(R / "port/tools/ui/LICENCAS.txt", D / "LICENCAS.txt")
if len(sys.argv) > 3: shutil.copyfile(sys.argv[3], D / "LICENCA_PYTHON.txt")
print({f.name: f.stat().st_size for f in sorted(D.iterdir())})
