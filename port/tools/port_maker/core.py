"""Gera a pasta do port para o R36S a partir da ROM da propria pessoa.

Nada da ROM vem junto com o programa: mapas, imagens, sons e textos originais saem do
arquivo .nds escolhido. O programa traz os executaveis do port, a nossa traducao e a
tabela das poucas diferencas entre as duas versoes.
"""
import hashlib, os, pathlib, re, shutil, struct, sys, tempfile, zlib, json
import nds, gfx_pt

HERE = pathlib.Path(getattr(sys, "_MEIPASS", pathlib.Path(__file__).parent))
DATA = HERE / "data"
GAMES = {
    "hg": dict(name="HeartGold", code=b"IPKE", sha="4fcded0e2713dc03929845de631d0932ea2b5a37", exe="pokeheartgold", data="pc_data", save="save.bin"),
    "ss": dict(name="SoulSilver", code=b"IPGE", sha="f8dc38ea20c17541a43b58c5e6d18c1732c7e582", exe="pokesoulsilver", data="pc_data_ss", save="save_ss.bin"),
}
EDITIONS = {   # (edicao, base): (titulo no menu, pasta)
    ("hg", "hg"): ("Pokemon HeartGold PT", "phg_heartgold"),
    ("ss", "ss"): ("Pokemon SoulSilver PT", "phg_soulsilver"),
    ("mix", "hg"): ("Pokemon Mix HeartGold", "phg_mix_hg"),
    ("mix", "ss"): ("Pokemon Mix SoulSilver", "phg_mix_ss"),
}
BATTLE = ("cards", "direct", "list", "classic")
MENU = ("ring", "list", "grid", "wheel")
QUESTS = ("kyogre", "latis", "celebi", "arceus")
MSG = "a/0/2/7"


class Problem(Exception):
    """Mensagem pronta para mostrar a pessoa."""


def identify(path):
    """Diz qual jogo e; levanta Problem com o motivo quando nao serve."""
    path = pathlib.Path(path)
    if not path.is_file():
        raise Problem("Não encontrei esse arquivo. Escolha a ROM de novo.")
    with open(path, "rb") as f:
        head = f.read(0x200)
        if path.suffix.lower() in (".zip", ".7z", ".rar") or head[:2] == b"PK" or head[:4] == b"Rar!" or head[:2] == b"7z":
            raise Problem("Esse arquivo está compactado. Extraia primeiro e escolha o arquivo .nds.")
        code = head[12:16]
        if len(head) < 0x200 or not re.fullmatch(rb"[A-Z0-9]{4}", code):
            raise Problem("Esse arquivo não é uma ROM de Nintendo DS.")
        game = next((g for g, i in GAMES.items() if i["code"] == code), None)
        if game is None:
            if code[:3] in (b"IPK", b"IPG"):
                raise Problem("Essa ROM é de outra região. O port precisa da versão americana (USA).")
            raise Problem("Essa ROM é de outro jogo. Preciso do Pokémon HeartGold ou SoulSilver americano.")
        h = hashlib.sha1(head)
        while b := f.read(1 << 20):
            h.update(b)
    if h.hexdigest() != GAMES[game]["sha"]:
        raise Problem(f"É um {GAMES[game]['name']} americano, mas o arquivo foi modificado (tradução, hack ou cópia "
                      "incompleta). Preciso da ROM original.")
    return game


def convert(files, src, dst):
    """Troca os poucos arquivos que mudam entre as versoes."""
    if src == dst:
        return
    patch = json.loads(zlib.decompress((DATA / "versions.bin").read_bytes()))[dst]
    for path, p in patch.items():
        m = nds.narc_read(files[path])
        for i, h in p["m"].items():
            m[int(i)] = bytes.fromhex(h)
        files[path] = nds.narc_write(files[path], m, bytes.fromhex(p["pad"]))
        if hashlib.sha1(files[path]).hexdigest() != p["sha"]:
            raise Problem("A conversão entre as versões falhou. Nada foi gravado.")


def pt_text(narc):
    """Mensagens traduzidas sobre os textos originais; o que nao tem traducao fica em ingles."""
    raw = zlib.decompress((DATA / "pt_text.bin").read_bytes())
    banks, o = {}, 0
    while o < len(raw):
        bank, idx, n = struct.unpack_from("<HHH", raw, o)
        banks.setdefault(bank, {})[idx] = struct.unpack_from(f"<{n}H", raw, o + 6)
        o += 6 + 2 * n
    m = nds.narc_read(narc)
    for b, msgs in banks.items():
        key, old = nds.msg_read(m[b])
        for i, t in msgs.items():
            old[i] = t
        m[b] = nds.msg_write(key, old)
    return nds.narc_write(narc, m)


def set_key(text, section, key, value):
    """Muda uma chave do config.ini sem mexer no resto."""
    sec = re.search(rf"(?ms)^\[{section}\]\n.*?(?=^\[|\Z)", text)
    if not sec:
        return text.rstrip("\n") + f"\n[{section}]\n{key} = {value}\n"
    body, n = re.subn(rf"(?m)^;?{key} *=.*$", lambda _: f"{key} = {value}", sec[0], count=1)
    if not n:
        body = body.rstrip("\n") + f"\n{key} = {value}\n"
    return text[:sec.start()] + body + text[sec.end():]


def config(text, o):
    mix = o["edition"] == "mix"
    q = o.get("quests", {})
    keys = [("options", "language", o["lang"]), ("display", "battle_style", o["battle"]), ("display", "menu_style", o["menu"]),
            ("qol", "mode", "mix" if mix else "pure"), ("qol", "exp_share_early", int(bool(o.get("expshare")))),
            ("qol", "hg_exclusives", int(mix and bool(o.get("exclusives")))),
            ("qol", "complete_dex", int(mix and bool(o.get("dex", True))))]
    keys += [("qol", "quest_" + k, int(mix and bool(q.get(k)))) for k in QUESTS]
    for s, k, v in keys:
        text = set_key(text, s, k, v)
    return text


def check(o):
    if o.get("edition") not in ("hg", "ss", "mix") or o.get("base") not in GAMES or (o["edition"] != "mix" and o["edition"] != o["base"]):
        raise Problem("Escolha qual jogo gerar.")
    if o.get("lang") not in ("pt", "en") or o.get("battle") not in BATTLE or o.get("menu") not in MENU:
        raise Problem("Alguma opção ficou sem escolha.")


def generate(rom, out, o, step=lambda pct, text: None):
    """Cria <out>/ports/<Titulo>.sh e <out>/ports/<pasta>/. Saves existentes nunca sao tocados."""
    check(o)
    step(2, "Conferindo a ROM")
    src, dst = identify(rom), o["base"]
    g = GAMES[dst]
    title, folder = EDITIONS[o["edition"], dst]
    if o["lang"] != "pt":
        title = title.removesuffix(" PT")
    out = pathlib.Path(out)
    if not out.is_dir():
        raise Problem("A pasta de destino não existe. Escolha outra.")
    ports = out if out.name.lower() == "ports" else out / "ports"
    dest = ports / folder
    if shutil.disk_usage(out).free < 220 << 20:
        raise Problem("Falta espaço na pasta de destino: são necessários 220 MB livres.")
    step(8, "Lendo a ROM")
    data = pathlib.Path(rom).read_bytes()
    files = {p: data[a:b] for p, (a, b) in nds.nitrofs(data).items()}
    del data
    step(15, f"Preparando o {g['name']}")
    convert(files, src, dst)
    layers = {"en": files}
    if o["lang"] == "pt":
        step(22, "Colocando os textos em português")
        layers["pt"] = pt = {MSG: pt_text(files[MSG])}
        step(45, "Traduzindo os botões")
        with tempfile.TemporaryDirectory() as t:
            for path, _ in gfx_pt.WORK:
                p = pathlib.Path(t, "in", path); p.parent.mkdir(parents=True, exist_ok=True); p.write_bytes(files[path])
            for path, fn in gfx_pt.WORK:
                q = os.path.join(t, "out", path)
                fn(gfx_pt.Src(os.path.join(t, "in"))).save(q)
                pt[path] = pathlib.Path(q).read_bytes()
    total = sum(map(len, layers.values())); n = 0
    try:
        for lang, fs in layers.items():
            for path, b in fs.items():
                p = dest / g["data"] / lang / path
                p.parent.mkdir(parents=True, exist_ok=True)
                p.write_bytes(b)
                n += 1
                if n % 8 == 0:
                    step(55 + 40 * n // total, "Gravando os arquivos do jogo")
        step(96, "Finalizando")
        shutil.copyfile(DATA / g["exe"], dest / g["exe"])
        shutil.copyfile(DATA / "LICENCAS.txt", dest / "LICENCAS.txt")
        shutil.copytree(DATA / "ajuda", dest / g["data"] / "ajuda", dirs_exist_ok=True)
        cfg = dest / "config.ini"
        old = cfg.read_text("utf-8", "replace") if cfg.exists() else (DATA / "config.ini").read_text("utf-8")
        cfg.write_text(config(old, o), "utf-8", newline="\n")
        sh = (DATA / "launcher.sh").read_text("utf-8").replace("@TITLE@", title).replace("@DIR@", folder).replace("@EXE@", g["exe"])
        (ports / f"{title}.sh").write_text(sh, "utf-8", newline="\n")
    except OSError as e:
        raise Problem(f"Não consegui gravar na pasta de destino ({e.strerror or e}). Veja se há espaço e se o cartão não está protegido.")
    step(100, "Pronto")
    return {"ports": str(ports), "title": title, "folder": folder, "kept_save": (dest / g["save"]).exists()}
