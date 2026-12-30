#!/usr/bin/env python3
"""Testes automaticos de tela: abre o jogo sem janela, passa pelos menus, fotografa
e compara com as fotos de referencia.

    python3 tools/uitest/run.py --bin build-native-ss1/pokesoulsilver \\
        --data pc_data_ss/pt --save meu.sav [--update] [--only bolsa,cartao]

--update grava as fotos atuais como referencia (faca so depois de olhar as fotos).
As fotos e o save ficam em ~/.cache/phg-uitest: contem imagens do jogo, nao vao para
o repositorio. O save original nunca e alterado (cada cena usa uma copia).

O programa so informa diferencas; quem decide se a mudanca e boa e quem olha a foto
em <saida>/diferencas.png. Codigo de saida: 0 igual, 1 ha diferencas, 2 o jogo falhou.
Precisa de: xvfb-run, ImageMagick.
"""
import argparse, os, pathlib, re, shutil, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[1]
CACHE = pathlib.Path(os.environ.get("PHG_UITEST_DIR", "~/.cache/phg-uitest")).expanduser()


def wheel(*d):
    """Abre a roda (SELECT) e escolhe na direcao d."""
    return [(4000, "SELECT"), (4030, "+".join(("SELECT",) + d)), (4060, "-")]


# nome: (variaveis, passos [(quadro, botao)], quadros das fotos)
PARTY = wheel("UP", "RIGHT") + [(4400, "A"), (4550, "A")]
SCENES = {
    "roda":     ({}, [(4000, "SELECT")], [4100]),
    "resumo":   ({}, PARTY + [(f, "RIGHT") for f in (4900, 5050, 5200, 5350)], [4380, 4500, 4850, 5000, 5150, 5300, 5450]),
    "golpes":   ({}, PARTY + [(4800, "RIGHT"), (4900, "RIGHT"), (5000, "RIGHT"), (5100, "A"), (5300, "DOWN")], [5250, 5400]),
    "bolsa":    ({}, wheel("RIGHT") + [(4500, "A"), (4700, "B"), (4850, "DOWN"), (5000, "A")], [4400, 4650, 5150]),
    "cartao":   ({}, wheel("DOWN"), [4700]),
    "pokedex":  ({}, wheel("UP") + [(4500, "A"), (4900, "A"), (5300, "RIGHT")], [4400, 4800, 5250, 5500]),
    "pokegear": ({}, wheel("DOWN", "RIGHT") + [(4500, "LEFT"), (4600, "A")], [4450, 4850]),
    "opcoes":   ({}, wheel("LEFT"), [4400]),
    "salvar":   ({}, wheel("DOWN", "LEFT"), [4500]),
    "pc":       ({"PHG_TEST_WARP": "69:11:13:3500"}, [(4300, "UP"), (4460, "A"), (4590, "A"), (4720, "A"), (4850, "A")], [4680, 4950]),
    "loja":     ({"PHG_TEST_WARP": "68:4:6:3500"}, [(4300, "LEFT"), (4460, "A"), (4590, "A"), (4720, "A")], [4540, 4950]),
    "curar":    ({"PHG_TEST_WARP": "69:8:13:3500"}, [(4300, "UP"), (4460, "A"), (4590, "A"), (4720, "A")], [4820]),
    "lutar":    ({"PHG_TEST_TRAINER": "1:3600"}, [(f, "A") for f in range(4200, 5500, 130)] + [(5700, "A")], [5850]),
    "bolsabat": ({"PHG_TEST_TRAINER": "1:3600"}, [(f, "A") for f in range(4200, 5500, 130)] + [(5700, "RIGHT"), (5800, "A")], [6000]),
    "batalha":  ({"PHG_TEST_TRAINER": "1:3600"}, [(f, "A") for f in range(4200, 5700, 130)], [5600]),
}

# ---- designs (menu do FN > Visual). "cfg:chave" entra na secao [display] do config.ini da cena.
FIGHT = [(f, "A") for f in range(4200, 5500, 130)]
WILD, TRAINER = {"PHG_TEST_WILD": "19:12:3600"}, {"PHG_TEST_TRAINER": "1:3600"}
SCENES.update({
    "menu_circulos": ({"cfg:menu_style": "ring"}, [(4000, "SELECT"), (4120, "SELECT+UP+RIGHT"), (4200, "-")], [4100, 4180, 4500]),
    "menu_lista":    ({"cfg:menu_style": "list"}, [(4000, "SELECT+"), (4120, "DOWN"), (4200, "DOWN"), (4280, "A"), (4700, "B"), (4900, "B")], [4100, 4180, 4600]),
    "menu_grade":    ({"cfg:menu_style": "grid"}, [(4000, "SELECT+"), (4120, "DOWN"), (4200, "RIGHT"), (4280, "SELECT+"), (4400, "SELECT+")], [4100, 4260, 4360, 4500]),
    "bat_cartoes":   ({"cfg:battle_style": "cards"} | TRAINER, FIGHT + [(5620, "RIGHT"), (5660, "LEFT"), (5700, "A"), (5900, "DOWN")], [5600, 5650, 5850, 5950]),
    "bat_direto":    ({"cfg:battle_style": "direct"} | TRAINER, FIGHT + [(5620, "A"), (5900, "B"), (6050, "Y")], [5600, 5850, 6000, 6300]),
    "bat_fuga":      ({"cfg:battle_style": "direct"} | WILD, [(4100, "A"), (4350, "B"), (4650, "B"), (4720, "B")], [4300, 4380, 4600, 4690, 4760, 5100]),
    "bat_lista":     ({"cfg:battle_style": "list"} | TRAINER, FIGHT + [(5620, "DOWN"), (5660, "UP"), (5700, "A"), (5900, "DOWN")], [5600, 5650, 5850, 5950]),
})


for _s in ("cards", "direct", "list"):
    SCENES[f"dupla_{_s}"] = ({"cfg:battle_style": _s, "PHG_TEST_DOUBLE": "1"} | TRAINER, [(f, "A") for f in range(4200, 5200, 130)], [4740, 4900, 5140])
    SCENES[f"troca_{_s}"] = ({"cfg:battle_style": _s, "PHG_TEST_SHIFT": "1", "PHG_TEST_PARTY_LEVEL": "60", "PHG_TEST_MOVES": "0:57"} | TRAINER,
                             [(f, "A") for f in range(4200, 5300, 130)], [10000])   # para de apertar e espera na pergunta: o tempo das mensagens depende do som

# regras proprias: Safari (Ball, isca, lama) e concurso de insetos (Sport Ball)
for _s in ("classic", "cards", "direct", "list"):
    _n = "DOWN" if _s == "list" else "RIGHT"
    # joga a isca; depois disso o resultado varia por sorteio
    SCENES[f"safari_{_s}"] = ({"cfg:battle_style": _s, "PHG_TEST_SPECIAL": "safari"} | WILD,
        [(4300, "X")] if _s == "direct" else [(4260, _n), (4300, "A")], [4240, 4290, 4400])
    SCENES[f"concurso_{_s}"] = ({"cfg:battle_style": _s, "PHG_TEST_SPECIAL": "bug"} | WILD,
        [(4100, "A"), (4500, "A"), (4700, "B"), (4790 if _s != "direct" else 4860, "X" if _s == "direct" else _n), (4860, "A")], [4450, 4650, 4850])


def fn(*steps):
    """Menu do FN: cada passo e um botao; "@nome" fotografa. Um passo a cada 12 quadros."""
    return {"PHG_MENU_SCRIPT": ",".join(f"{10 + 12 * i}:{s}" for i, s in enumerate(steps))}


def pages(name, n):
    """opens a help topic and takes a picture of each of its pages"""
    return [x for i in range(1, n + 1) for x in ("A", f"@{name}{i}")]


SCENES.update({
    "fn_abas": (fn("@fn1", "R", "@fn2", "R", "@fn3", "R", "@fn4", "R", "@fn5", "R", "@fn6", "R", "@fn8", "UP", "@fn7", "B"), [(4000, "MENU")], []),
    "fn_visual": (fn("R", "DOWN", "@v1", "DOWN", "@v2", "DOWN", "@v3", "DOWN", "@v4", "DOWN", "@v5", "DOWN", "@v6", "DOWN", "@v7", "A", "@v8", "B"), [(4000, "MENU")], []),
    "fn_caixas": (fn("DOWN", "DOWN", "DOWN", "DOWN", "A", "RIGHT", "@relogio", "B", "UP", "UP", "UP", "UP", "UP", "UP", "A", "@sair", "B",
                     "R", "R", "R", "R", "A", "@atalho", "KEYEscape", "B"), [(4000, "MENU")], []),
    # aba Ajuda (L = a ultima aba): a lista, todas as paginas dos quatro guias, a tabela, os botoes e as novidades
    "fn_ajuda": (fn("L", "@aj0", "A", "@aj1", "A", "@aj2", "A", "@aj3", "A", "@aj4", "A", "@aj5", "B", "DOWN", "A", "@aj6", "A", "@aj7", "A", "@aj8", "B",
                    "DOWN", "A", "@aj9", "A", "@aj10", "A", "@aj11", "B", "B"), [(4000, "MENU")], []),
    "fn_ajuda2": (fn("L", *["DOWN"] * 3, *pages("ak", 6), "B", "DOWN", *pages("ex", 5), "B", "B"), [(4000, "MENU")], []),
    "fn_ajuda3": (fn("L", *["DOWN"] * 5, *pages("dx", 13), "B", "DOWN", "A", "@botoes", "B", "DOWN", *pages("nv", 3), "B", "B"), [(4000, "MENU")], []),
    # troca o design no meio da batalha e com a roda aberta: vale na hora, sem abrir nada sozinho
    "fn_batalha": (fn("R", "UP", "UP", "@antes", "A", "B") | TRAINER, FIGHT + [(5600, "MENU")], [5590, 5680]),
    "fn_roda": (fn("R", "DOWN", "DOWN", "A", "B"), [(4000, "SELECT"), (4060, "SELECT+MENU"), (4066, "SELECT"), (4200, "-"), (4300, "SELECT+")], [4050, 4150, 4280, 4400]),
})
START = [(300 + 60 * i, "A") for i in range(18)] + [(f, "B") for f in range(1500, 3360, 60)]


def script(steps):
    out = []
    for f, k in steps:
        out.append(f"{f} {k}")
        if k.endswith("+"):          # "SELECT+": so um toque
            out[-1] = f"{f} {k[:-1]}"
            out.append(f"{f + 6} -")
        elif k != "-" and "+" not in k and not (f == 4000 and k == "SELECT"):
            out.append(f"{f + 6} -")
    return "\n".join(out) + "\n"


def play(name, a, out):
    env_x, steps, shots = SCENES[name]
    d = out / name
    shutil.rmtree(d, ignore_errors=True)
    d.mkdir(parents=True)
    shutil.copy(a.save, d / "save.bin")
    cfg = a.config.read_text() if a.config else ""
    cfg = re.sub(r"(?m)^language *=.*$", f"language = {a.lang}", cfg) if "\nlanguage" in cfg else cfg + f"\nlanguage = {a.lang}\n"
    look = {k[4:]: v for k, v in env_x.items() if k.startswith("cfg:")}
    env_x = {k: v for k, v in env_x.items() if not k.startswith("cfg:")}
    if look:
        cfg += "\n[display]\n" + "".join(f"{k} = {v}\n" for k, v in look.items())
    menu = env_x.get("PHG_MENU_SCRIPT", "").count("@")      # fotos tiradas pelo proprio menu do FN
    (d / "config.ini").write_text(cfg)
    boot = a.boot.read_text() if a.boot else script(START[:18])
    (d / "in.txt").write_text(boot.rstrip("\n") + "\n" + script(START[18:]) + script(steps))
    env = {k: v for k, v in os.environ.items() if k not in ("DISPLAY", "WAYLAND_DISPLAY")}
    env.update(env_x, PHG_CONFIG=str(d / "config.ini"), PHG_LANG=a.lang, PHG_DATA_DIR=str(a.data), PHG_INPUT_SCRIPT=str(d / "in.txt"),
               PHG_EXIT_AT_FRAME=str(max(shots or [4060]) + 60), PHG_MENU_SHOT_DIR=str(d), PHG_TEST_CLOCK="1735750800", PHG_TEST_RTC="1798461000", TZ="America/Sao_Paulo", PHG_SCREENSHOT_AT=",".join(map(str, shots)), PHG_DUMP_WINDOW_SHOTS="1",
               PHG_TURBO="1", PHG_GPU3D="1", PHG_WINDOW_SIZE="640x480", SDL_AUDIODRIVER="dummy", SDL_VIDEODRIVER="x11")
    try:
        p = subprocess.run(["nice", "-n", "15", "xvfb-run", "-a", "-s", "-screen 0 640x480x24", str(a.bin), "--save", str(d / "save.bin")],
                           cwd=d, env=env, stdout=open(d / "log.txt", "w"), stderr=subprocess.STDOUT, timeout=90)
        code = p.returncode
    except subprocess.TimeoutExpired:
        code = "tempo esgotado"
    got = sorted([*d.glob("window_*.png"), *(d / f"{n}.png" for n in re.findall(r"@(\w+)", env_x.get("PHG_MENU_SCRIPT", "")) if (d / f"{n}.png").exists())])
    return name, code, got, len(shots) + menu


def differing(x, y):
    """Porcentagem de pontos diferentes."""
    p = subprocess.run(["compare", "-metric", "AE", "-fuzz", "6%", str(x), str(y), "null:"], capture_output=True, text=True)
    try:
        return float(p.stderr.split()[0]) / (640 * 480) * 100
    except (ValueError, IndexError):
        return 100.0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    P = lambda s: pathlib.Path(s).expanduser().resolve()
    ap.add_argument("--bin", type=P, default=ROOT / "build-native-ss1/pokesoulsilver")
    ap.add_argument("--data", type=P, required=True, help="pasta de dados do jogo")
    ap.add_argument("--save", type=P, required=True, help="save usado como ponto de partida")
    ap.add_argument("--config", type=P)
    ap.add_argument("--boot", type=P, help="roteiro que leva do titulo ao jogo")
    ap.add_argument("--lang", default="pt")
    ap.add_argument("--only", default="")
    ap.add_argument("--jobs", type=int, default=max(2, (os.cpu_count() or 4) // 3))
    ap.add_argument("--limit", type=float, default=1.0, help="%% de pontos diferentes tolerado")
    ap.add_argument("--update", action="store_true")
    a = ap.parse_args()
    names = [n for n in (a.only.split(",") if a.only else SCENES)]
    out, ref = CACHE / "atual", CACHE / "referencia"
    out.mkdir(parents=True, exist_ok=True)
    t = time.time(); fail = 0; diffs = []
    with ThreadPoolExecutor(a.jobs) as ex:
        for name, code, got, want in ex.map(lambda n: play(n, a, out), names):
            if code != 0 or len(got) != want:
                print(f"FALHOU  {name}: saida {code}, {len(got)} de {want} fotos (veja {out / name / 'log.txt'})")
                fail += 1
                continue
            if a.update:
                shutil.rmtree(ref / name, ignore_errors=True)
                (ref / name).mkdir(parents=True)
                for g in got:
                    shutil.copy(g, ref / name)
                print(f"gravada {name}: {len(got)} fotos")
                continue
            notes = []
            for g in got:
                r = ref / name / g.name
                pct = differing(r, g) if r.exists() else None
                if pct is None or pct > a.limit:
                    notes.append(f"{g.stem} " + ("sem referencia" if pct is None else f"{pct:.1f}%"))
                    diffs += [r if r.exists() else g, g]
            print(f"{'MUDOU ' if notes else 'igual '}  {name}" + (": " + ", ".join(notes) if notes else ""))
    if diffs:
        subprocess.run(["montage", "-label", "%d/%f", *map(str, diffs), "-tile", "2x", "-geometry", "480x360+4+4", str(CACHE / "diferencas.png")],
                       stderr=subprocess.DEVNULL)
        print(f"esquerda = referencia, direita = agora: {CACHE / 'diferencas.png'}")
    print(f"{len(names)} cenas em {time.time() - t:.0f} s")
    sys.exit(2 if fail else 1 if diffs else 0)


if __name__ == "__main__":
    main()
