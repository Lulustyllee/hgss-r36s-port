"""Janela do gerador: um servidor local que so este computador acessa, aberto como aplicativo."""
import http.server, json, os, pathlib, secrets, subprocess, sys, tempfile, threading, time, webbrowser
import core, compilar

TOKEN = secrets.token_urlsafe(18)
STATE = {"rom": None, "game": None, "out": None, "pct": 0, "text": "", "busy": False, "error": None, "result": None, "publico": core.PUBLICO}
BEAT = [time.time() + 40]
LOCK = threading.Lock()
WEB = core.HERE / "web"


def dialog(kind):
    if os.environ.get("PHG_MAKER_TEST"):      # testes: "rom|pasta|arquivo que recebe o endereco"
        return os.environ["PHG_MAKER_TEST"].split("|")[kind != "rom"]
    import tkinter
    from tkinter import filedialog
    r = tkinter.Tk(); r.withdraw(); r.attributes("-topmost", True)
    try:
        if kind == "rom":
            return filedialog.askopenfilename(parent=r, title="Escolha a ROM original (.nds)", filetypes=[("ROM de Nintendo DS", "*.nds"), ("Todos os arquivos", "*.*")])
        return filedialog.askdirectory(parent=r, title="Escolha onde criar o jogo", mustexist=True)
    finally:
        r.destroy()


def run(o):
    def step(p, t):
        STATE.update(pct=p, text=t)
    try:
        STATE["result"] = core.generate(STATE["rom"], STATE["out"], o, step, o.get("cores"))
    except core.Problem as e:
        STATE["error"] = None if compilar.PARAR[0] else str(e)
    except (Exception, SystemExit) as e:
        STATE["error"] = f"Algo deu errado: {type(e).__name__}: {e}"
    finally:
        STATE["busy"] = False


class H(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a): pass

    def send(self, body, kind="application/json", code=200):
        body = body if isinstance(body, bytes) else json.dumps(body, ensure_ascii=False).encode()
        self.send_response(code)
        for k, v in (("Content-Type", kind + "; charset=utf-8"), ("Content-Length", str(len(body))), ("Cache-Control", "no-store"),
                     ("Content-Security-Policy", "default-src 'self' 'unsafe-inline'; img-src 'self' data:; frame-ancestors 'none'")):
            self.send_header(k, v)
        self.end_headers(); self.wfile.write(body)

    def do_GET(self):
        if self.path == "/?t=" + TOKEN:
            return self.send((WEB / "index.html").read_bytes().replace(b"@TOKEN@", TOKEN.encode()), "text/html")
        self.send(b"", "text/plain", 404)

    def do_POST(self):
        if self.headers.get("X-Token") != TOKEN:
            return self.send({}, code=403)
        o = json.loads(self.rfile.read(int(self.headers.get("Content-Length") or 0)) or b"{}")
        BEAT[0] = time.time()
        try:
            self.send(self.act(self.path, o))
        except core.Problem as e:
            self.send({"error": str(e)})

    def act(self, path, o):
        if path == "/state":
            return STATE
        if path == "/rom":
            p = dialog("rom")
            if p:
                STATE.update(rom=None, game=None)
                STATE.update(game=core.identify(p), rom=p)
        elif path == "/out":
            p = dialog("out")
            if p:
                STATE["out"] = os.path.normpath(p)
        elif path == "/make":
            with LOCK:
                if STATE["busy"]:
                    return STATE
                if not STATE["rom"] or not STATE["out"]:
                    raise core.Problem("Escolha a ROM e a pasta de destino.")
                core.check(o)
                STATE.update(busy=True, error=None, result=None, pct=0, text="Começando")
            threading.Thread(target=run, args=(o,), daemon=True).start()
        elif path == "/stop" and STATE["busy"]:
            compilar.PARAR[0] = True
            STATE["text"] = "Parando"
        elif path == "/reset" and not STATE["busy"]:
            STATE.update(result=None, error=None, pct=0, text="")
        elif path == "/open" and STATE["result"]:
            os.startfile(STATE["result"]["ports"])
        elif path == "/bye":
            BEAT[0] = time.time() - 57      # recarregar a pagina volta a dar sinal
        return STATE


def window(url):
    if os.environ.get("PHG_MAKER_TEST"):
        pathlib.Path(os.environ["PHG_MAKER_TEST"].split("|")[2]).write_text(url); return
    import winreg
    for exe in ("msedge.exe", "chrome.exe", "brave.exe"):
        for root in (winreg.HKEY_LOCAL_MACHINE, winreg.HKEY_CURRENT_USER):
            try:
                p = winreg.QueryValue(root, rf"SOFTWARE\Microsoft\Windows\CurrentVersion\App Paths\{exe}").strip('"')
            except OSError:
                continue
            if os.path.isfile(p):
                prof = os.path.join(tempfile.gettempdir(), "gerador_port_perfil")
                subprocess.Popen([p, "--app=" + url, "--window-size=1120,820", "--user-data-dir=" + prof, "--no-first-run", "--no-default-browser-check"])
                return
    webbrowser.open(url)


def main():
    s = http.server.ThreadingHTTPServer(("127.0.0.1", 0), H)
    threading.Thread(target=s.serve_forever, daemon=True).start()
    window(f"http://127.0.0.1:{s.server_port}/?t={TOKEN}")
    while STATE["busy"] or time.time() - BEAT[0] < 60:      # fecha sozinho depois que a janela some
        time.sleep(1)


if __name__ == "__main__":
    if sys.argv[1:2] == ["--py"]:       # o proprio programa roda os scripts da base
        compilar.rodar_script(sys.argv[2:])
    else:
        main()
