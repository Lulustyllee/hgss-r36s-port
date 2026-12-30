"""Gera dist/<nome>.exe (Windows, precisa do PyInstaller).

  python build.py            versao publica: nao leva nada compilado do jogo; antes, build_pub.py preenche pub/data
  python build.py completa   uso proprio: leva executaveis, traducao e fotos; antes, build_data.py preenche data
"""
import ctypes, os, subprocess, sys
ctypes.windll.kernel32.SetProcessAffinityMask(ctypes.c_void_p(-1), 3)      # 2 nucleos: nao pesa no computador
full = sys.argv[1:] == ["completa"]
hidden = [x for m in ("argparse", "concurrent.futures", "fnmatch", "runpy", "json", "struct") for x in ("--hidden-import", m)]     # usados pelos scripts da base
sys.exit(subprocess.call([sys.executable, "-m", "PyInstaller", "--noconfirm", "--clean", "--onefile", "--windowed", "--name", "Gerador HG-SS R36S" if full else "Gerador-HGSS-R36S",
                          "--icon", "icon.ico", *hidden, *(() if full else ("--exclude-module", "gfx_pt")), "--add-data", ("data" if full else "pub/data") + ";data", "--add-data", "web;web", "app.py"], cwd=os.path.dirname(os.path.abspath(__file__))))
