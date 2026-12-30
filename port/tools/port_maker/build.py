"""Gera dist/Gerador HG-SS R36S.exe (Windows, precisa do PyInstaller). Antes: build_data.py preenche data/."""
import ctypes, os, subprocess, sys
ctypes.windll.kernel32.SetProcessAffinityMask(ctypes.c_void_p(-1), 3)      # 2 nucleos: nao pesa no computador
sys.exit(subprocess.call([sys.executable, "-m", "PyInstaller", "--noconfirm", "--clean", "--onefile", "--windowed", "--name", "Gerador HG-SS R36S",
                          "--icon", "icon.ico", "--add-data", "data;data", "--add-data", "web;web", "app.py"], cwd=os.path.dirname(os.path.abspath(__file__))))
