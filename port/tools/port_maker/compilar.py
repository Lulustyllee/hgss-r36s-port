"""Monta e compila o port no computador da pessoa: baixa o codigo do projeto original, aplica as nossas mudancas e compila.

Nada do jogo vem com o programa. O codigo sai do repositorio original, e os dados, da ROM de cada um.
"""
import concurrent.futures as cf, hashlib, json, os, pathlib, re, shutil, struct, subprocess, sys, urllib.request, zipfile

HERE = pathlib.Path(getattr(sys, "_MEIPASS", pathlib.Path(__file__).resolve().parent)); DATA = HERE / "data"
CASA = pathlib.Path(os.environ.get("ProgramData") or "C:/ProgramData") / "GeradorHGSS"     # caminho curto e sem acento, seja qual for o nome do usuario
BASE = "https://codeload.github.com/Ludoport/pokeheartgold-pc/zip/e85c3e0a679c4d9218f90e5604e36e6979f8527f"
BASE_SHA = "5f6e9e87d9c26fe5148d55722b2b52be8aa88154732a06fcb3ac0d7535af79ee"        # conteudo do zip, e nao o zip: o GitHub pode compactar de outro jeito
ZIG = "https://ziglang.org/download/0.16.0/zig-x86_64-windows-0.16.0.zip"      # LLVM 21: os anteriores ignoram __ptr32 em ARM, e o jogo cai ao abrir
ZIG_SHA = "68659eb5f1e4eb1437a722f1dd889c5a322c9954607f5edcf337bc3684a75a7e"
QUIET = 0x08000000 | 0x4000 if os.name == "nt" else 0       # sem janela, prioridade abaixo do normal
TARGET = ["-target", "aarch64-linux-gnu.2.28", "-mcpu=cortex_a35"]
PY = [sys.executable, "--py"] if getattr(sys, "frozen", False) else [sys.executable, "-B", "-X", "utf8"]
PARAR = [False]
NEED = 2500 << 20
VERSOES = {"ss": {"a/0/7/5": ["ff", "099a8920442543c52baa765f827e8773909dbf4d"], "a/1/3/3": ["ff", "d9ca6048a1bab16dcc718ce24bb8e51cd9b1d12e"], "a/2/5/2": ["ff", "f4e7e469610abb870467d2bb1861b3b7e9abbc44"]}, "hg": {"a/0/7/5": ["ff", "fb8094562c859b604e5879370a70db5d5ffe1596"], "a/1/3/3": ["ff", "4a75b3252baca6dfe5ddc71a01b1aeb94620c0f4"], "a/2/5/2": ["ff", "8a2d55cbb5c50a528b928733dd12e8e17ea5575c"]}}     # {jogo: {arquivo: [preenchimento, sha1 do arquivo na ROM oficial]}}

# O Zig sempre pede codigo de biblioteca para glibc; aqui o endereco e fixo, entao o codigo pode ser direto (mais rapido).
ESTATICO = ["-Xclang", "-mrelocation-model", "-Xclang", "static", "-Xclang", "-pic-level", "-Xclang", "0", "-Xclang", "-O3"]      # o Zig troca -O3 por -O2: cerca de 8% mais lento


class Problema(Exception):
    """Mensagem pronta para mostrar a pessoa."""


def rodar_script(args):
    """O programa empacotado faz o papel do Python para os scripts da base (ver PY)."""
    import runpy
    init = subprocess.Popen.__init__
    def quieto(self, *a, **k): k.setdefault("creationflags", QUIET); init(self, *a, **k)
    subprocess.Popen.__init__ = quieto; sys.argv = args; sys.path.insert(0, os.path.dirname(args[0])); runpy.run_path(args[0], run_name="__main__")


def apply(text, root):
    """Aplica um diff unificado (so mudancas em texto). O contexto tem de bater exatamente."""
    files = re.split(rb"(?m)^diff --git .*\n", text)[1:]; n = 0
    for f in files:
        rel = re.search(rb"(?m)^\+\+\+ b/(.*)$", f)[1].decode().strip(); p = root / rel; src = p.read_bytes().split(b"\n"); out = []; at = 0
        for h in re.finditer(rb"(?m)^@@ -(\d+)(?:,(\d+))? \+\d+(?:,(\d+))? @@.*\n", f):
            a, c, d = int(h[1]), int(h[2] or 1), int(h[3] or 1); start = a - 1 if c else a; out += src[at:start]; at = start; body = f[h.end():].split(b"\n"); i = 0
            while c > 0 or d > 0:
                l = body[i]; i += 1; k, l = l[:1], l[1:]
                if k == b"\\": continue
                if k in b" -" and k:
                    if src[at] != l: raise SystemExit(f"o patch nao bate em {rel}:{at + 1}")
                    at += 1; c -= 1
                if k == b" ": out.append(l); d -= 1
                elif k == b"+": out.append(l); d -= 1
                elif k == b"": raise SystemExit(f"patch estragado em {rel}")
        p.write_bytes(b"\n".join(out + src[at:])); n += 1
    return n

class Obra:
    def __init__(s, zig, src, build, sdl, game, cores):
        s.zig, s.src, s.b, s.sdl = str(zig), pathlib.Path(src), pathlib.Path(build), pathlib.Path(sdl); s.game, s.cores = game, cores
        s.gen, s.host, s.log = s.b / "generated", s.b / "hosttools", s.b / "erros.txt"
        for d in (s.gen, s.host, s.b / "obj"): d.mkdir(parents=True, exist_ok=True)
        s.env = {**os.environ, "ZIG_GLOBAL_CACHE_DIR": str(s.b / "zig"), "ZIG_LOCAL_CACHE_DIR": str(s.b / "zig"), "PYTHONUTF8": "1", "PYTHONDONTWRITEBYTECODE": "1"}

    def run(s, a, what, cwd=None):
        if PARAR[0]: raise Problema("Você parou.")
        p = subprocess.run([str(x) for x in a], cwd=cwd or s.src, env=s.env, capture_output=True, text=True, encoding="utf-8", errors="replace", creationflags=QUIET)
        if p.returncode:
            with open(s.log, "a", encoding="utf-8") as f: f.write(f"== {what}\n{(p.stdout + p.stderr)[-6000:]}\n")
            raise Problema(f"{what}: {(p.stderr or p.stdout).strip().splitlines()[-1:] or p.returncode}")
        return p.stdout

    def ferramentas(s, passo=lambda k, n: None):
        T = s.src / "tools"; x = ".exe" if os.name == "nt" else ""
        jobs = [(n, ["c++", "-std=c++17", "-I", T / n, *sorted((T / n).glob("*.cpp"))]) for n in ("msgenc", "jsonproc", "csv2bin")]
        jobs.append(("phg_gen_fx_consts", ["cc", "-DNDEBUG", '-DSOURCE_DIR="' + (T / "gen_fx_consts").as_posix() + '"', *[T / "gen_fx_consts" / f for f in ("main.c", "fx_encode.c", "fx_data.c")]]))
        for k, (n, a) in enumerate(jobs):
            passo(k, len(jobs))
            if not (s.host / (n + x)).is_file(): s.run([s.zig, *a, "-O2", "-w", "-o", s.host / (n + x)], n)

    def gerar(s, rom_dir):
        P = s.src / "tools/pc_port"; py = PY; (s.gen / "nitro/fx").mkdir(parents=True, exist_ok=True)
        s.run([s.host / "phg_gen_fx_consts", "nitro/fx/fx_const.h"], "fx_const", s.gen)
        s.run([*py, P / "gen_overlay_ids.py", s.gen / "pc_overlay_ids.h"], "gen_overlay_ids")
        s.run([*py, P / "gen_overlay_sections.py", s.gen], "gen_overlay_sections")
        s.run([*py, P / "gen_msg.py", s.gen, s.b / "en_msg", "--hosttools", s.host, "--jobs", s.cores], "gen_msg")
        s.run([*py, P / "gen_naix.py", s.gen, "--all", "--rom-dir", rom_dir, "--hosttools", s.host, "--stamp", s.gen / "naix.stamp"], "gen_naix")

    def lista(s, receita):
        L = []
        for g in receita["grupos"]:
            fl = [x for t in receita["comuns"] + g["mais"] for x in ([t[:t.index(" ")], s.sub(t[t.index(" ") + 1:])] if t.startswith(("-isystem ", "-include ")) else [s.sub(t)])]
            L += [(s.sub(f), fl, g.get("lib", "")) for f in g["arquivos"]]
        return L

    def sub(s, t): return t.replace("@SRC@", s.src.as_posix()).replace("@GEN@", s.gen.as_posix()).replace("@SDL@", s.sdl.as_posix())

    def obj(s, f, lib):
        r = lib + f.replace(s.gen.as_posix(), "gen").replace(s.src.as_posix() + "/", ""); return s.b / "obj" / f"{pathlib.PurePosixPath(r).stem}_{hashlib.md5(r.encode()).hexdigest()[:10]}.o"

    def um(s, f, fl, lib):
        o = s.obj(f, lib)
        if o.is_file(): return
        t = o.with_suffix(".tmp.o"); rsp = o.with_suffix(".rsp")
        a = ["-c", *fl, "-DPHG_REPO_DIR=\"/nao/existe\"", "-D" + s.game, "-fno-sanitize=all", *ESTATICO, "-fno-stack-protector", "-g0", "-o", t.as_posix(), f]
        rsp.write_text("\n".join('"' + str(x).replace("\\", "\\\\").replace('"', '\\"') + '"' for x in a), "utf-8"); s.run([s.zig, "cc", *TARGET, "@" + rsp.as_posix()], f); os.replace(t, o); rsp.unlink()

    def compilar(s, L, passo=lambda k, n: None):
        k = 0
        with cf.ThreadPoolExecutor(s.cores) as ex:
            js = [ex.submit(s.um, *j) for j in L]
            try:
                for j in cf.as_completed(js): j.result(); k += 1; passo(k, len(L))
            except BaseException:
                for j in js: j.cancel()
                raise

    def ligar(s, L, simbolos, exe):
        c = s.b / "sdl_stub.c"; c.write_text("".join(f"void {n}(void) {{}}\n" for n in simbolos), "utf-8"); lib = s.b / "libSDL2-2.0.so.0"
        s.run([s.zig, "cc", *TARGET, "-shared", "-fPIC", "-nostdlib", "-Wno-everything", "-fno-builtin", "-Wl,-soname,libSDL2-2.0.so.0", "-o", lib, c], "sdl")
        libs = {}
        for f, _, l in L: libs.setdefault(l, []).append(f'"{s.obj(f, l).as_posix()}"')
        rsp = s.b / "link.rsp"; rsp.write_text("\n".join(libs.pop("")), "utf-8"); A = []
        for l, o in libs.items():      # como no projeto original: das bibliotecas so entra o que o jogo nao define
            a = s.b / f"lib{l}.a"; a.unlink(missing_ok=True); r = s.b / f"{l}.rsp"; r.write_text("\n".join(o), "utf-8"); s.run([s.zig, "ar", "rcs", a, "@" + r.as_posix()], l); A.append(a)
        s.run([s.zig, "cc", *TARGET, "-O3", "-no-pie", "-Wl,--image-base=0x10000000", "-Wl,--no-gc-sections", "-s", "@" + rsp.as_posix(), *A, lib, "-lm", "-o", exe], "ligar")


def membros(src, game):
    """game: 'hg' ou 'ss'. Devolve {arquivo: [membros]}."""
    src = pathlib.Path(src); side = "gold" if game == "hg" else "silver"; Z = src / "files/application/zukanlist/zkn_data"
    sp = {m[1]: int(m[2], 0) for m in re.finditer(r"(?m)^#define (SPECIES_\w+)\s+(\d+|0x[0-9A-Fa-f]+)\b", (src / "include/constants/species.h").read_text("utf-8"))}
    out = {"a/0/7/5": [(Z / "zukan_hw_data" / f"zukan_hw_data_{n}.bin").read_bytes() for n in ("0", f"1_{side}")]}
    z = json.loads((Z / "zukan_enc.json").read_text("utf-8")); L = [b"".join(bytes(d[f"unk_{i}"] for i in range(4)) for d in z["dungeons"]),
         b"".join(bytes([*(d[f"unk_{i}"] for i in range(4)), *d["unk_4"]]) for d in z["overworlds"])]
    for mons in z["encounters"].values():
        for maps in mons.values():
            if isinstance(maps, dict): maps = maps[side.upper()]
            L.append(b"".join(struct.pack("<I", m) for m in maps))
    out["a/1/3/3"] = L
    def mon(m):
        s = m["species"]; return struct.pack("<HBB", sp[s[side] if isinstance(s, dict) else s], m["minLevel"], m["maxLevel"])
    L = []
    for t in json.loads((src / "files/arc/headbutt.json").read_text("utf-8"))["tables"]:
        b = struct.pack("<HH", len(t["Trees"]), len(t["SecretTrees"]))
        if t["Trees"]:
            for k in ("CommonMons", "RareMons", "SecretMons"): b += b"".join(map(mon, t[k])) + bytes(4 * (6 - len(t[k])))
            for tree in (*t["Trees"], *t["SecretTrees"]): b += b"".join(struct.pack("<hh", p["x"], p["y"]) for p in tree) + b"\xff" * (4 * (6 - len(tree)))
        L.append(b)
    out["a/2/5/2"] = L
    return out


def baixar(url, dest, sha, passo):
    if dest.is_file() and (sha is None or hashlib.sha256(dest.read_bytes()).hexdigest() == sha): return
    t = dest.with_suffix(".part"); h = hashlib.sha256(); n = 0
    try:
        with urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "Mozilla/5.0"}), timeout=60) as r, open(t, "wb") as f:
            total = int(r.headers.get("Content-Length") or 0)
            while b := r.read(1 << 18):
                if PARAR[0]: raise Problema("Você parou.")
                f.write(b); h.update(b); n += len(b); passo(n, total)
    except OSError as e:
        raise Problema(f"Não consegui baixar de {url.split('/')[2]} ({getattr(e, 'reason', e)}). Confira a internet e tente de novo.")
    if sha and h.hexdigest() != sha: raise Problema(f"O arquivo baixado de {url.split('/')[2]} veio diferente do esperado. Tente de novo mais tarde.")
    os.replace(t, dest)


def abrir_base(z, dest):
    """Extrai o codigo original e confere cada arquivo contra a versao testada."""
    h = hashlib.sha256()
    with zipfile.ZipFile(z) as f:
        for i in sorted((i for i in f.infolist() if not i.is_dir()), key=lambda i: i.filename):
            rel = i.filename.split("/", 1)[1]; b = f.read(i); h.update(rel.encode() + b"\0" + hashlib.sha256(b).digest()); q = dest / rel; q.parent.mkdir(parents=True, exist_ok=True); q.write_bytes(b)
    return h.hexdigest()


def versao():
    h = hashlib.sha256(repr((BASE_SHA, ZIG_SHA, TARGET, ESTATICO)).encode())
    for n in ("port.zip", "receita.json"): h.update((DATA / n).read_bytes())
    return h.hexdigest()[:12]


def construir(arquivos, jogo, nucleos, passo=lambda p, t: None):
    """arquivos: conteudo da ROM. Devolve (executavel, membros que mudam entre as versoes). So compila na primeira vez."""
    PARAR[0] = False; alvo = CASA / "pronto" / versao(); exe = alvo / ("pokesoulsilver" if jogo == "ss" else "pokeheartgold"); mud = alvo / "versoes.json"
    if exe.is_file() and mud.is_file(): return exe, ler(mud, jogo)
    try:
        for d in (alvo, CASA / "baixados"): d.mkdir(parents=True, exist_ok=True)
        if shutil.disk_usage(CASA).free < NEED: raise Problema(f"Falta espaço no disco C: para montar o jogo. São precisos {NEED / (1 << 30):.1f} GB livres, e quase tudo é apagado no fim.")
        for d in alvo.parent.iterdir():        # o que foi montado por outra versao deste programa
            if d != alvo: shutil.rmtree(d, ignore_errors=True)
        base, zig = CASA / "baixados/base.zip", CASA / "baixados/zig.zip"; mb = lambda n: f"{n >> 20} MB"
        baixar(BASE, base, None, lambda n, t: passo(1 + 7 * n / (t or 66 << 20), f"Baixando o projeto original ({mb(n)})"))
        baixar(ZIG, zig, ZIG_SHA, lambda n, t: passo(8 + 8 * n / (t or 92 << 20), f"Baixando as ferramentas ({mb(n)} de {mb(t)})"))
        W = CASA / "obra"; src = W / "src"; pronto = W / "montado.txt"; marca = versao() + jogo
        if not (pronto.is_file() and pronto.read_text() == marca):
            passo(16, "Abrindo o projeto"); shutil.rmtree(W, ignore_errors=True)
            if W.exists(): raise Problema(f"Não consegui limpar {W}. Feche o programa, reinicie o computador e tente de novo.")
            if abrir_base(base, src) != BASE_SHA: base.unlink(); raise Problema("O código baixado veio diferente da versão testada. Tente de novo.")
            passo(18, "Aplicando as mudanças do port")
            with zipfile.ZipFile(DATA / "port.zip") as f:
                apply(f.read("alteracoes.patch"), src)
                for i in f.namelist():
                    if i.startswith("port/") and not i.endswith("/"): q = src / i[5:]; q.parent.mkdir(parents=True, exist_ok=True); q.write_bytes(f.read(i))
            with zipfile.ZipFile(DATA / "sdl.zip") as f: f.extractall(W / "sdl")
            passo(19, "Abrindo as ferramentas")
            with zipfile.ZipFile(zig) as f: f.extractall(W / "zig")
            pronto.write_text(marca)
        o = Obra(next((W / "zig").glob("*/zig.exe")), src, src / "build", W / "sdl", "SOULSILVER" if jogo == "ss" else "HEARTGOLD", nucleos)
        passo(20, "Preparando as ferramentas"); o.ferramentas(lambda k, n: passo(20 + 14 * k / n, "Preparando as ferramentas"))
        passo(34, "Preparando os textos do jogo"); rom = W / "rom"
        for p, b in arquivos.items():
            q = rom / p; q.parent.mkdir(parents=True, exist_ok=True); q.write_bytes(b)
        o.gerar(rom)
        L = o.lista(json.loads((DATA / "receita.json").read_text("utf-8"))); o.compilar(L, lambda k, n: k % 5 or passo(37 + 57 * k / n, f"Montando o jogo ({k} de {n})"))
        passo(94, "Juntando tudo"); t = exe.with_suffix(".tmp"); o.ligar(L, (DATA / "sdl_simbolos.txt").read_text().split(), t)
        mud.write_text(json.dumps({g: {p: [m.hex() for m in L] for p, L in membros(src, g).items()} for g in ("hg", "ss")}), "utf-8"); os.replace(t, exe)
        passo(95, "Apagando os arquivos temporários"); shutil.rmtree(W, ignore_errors=True)
        return exe, ler(mud, jogo)
    except OSError as e:
        raise Problema(f"Não consegui gravar em {CASA} ({e.strerror or e}). Veja se há espaço e se o antivírus não bloqueou.")


def ler(mud, jogo): return {p: [bytes.fromhex(m) for m in L] for p, L in json.loads(mud.read_text("utf-8"))[jogo].items()}
