#!/bin/sh
# Monta o código completo: baixa a base na versão certa e aplica o que é deste projeto.
# Uso: sh tools/preparar.sh [pasta de destino]   (padrão: build/hgss)
set -e
AQUI=$(cd "$(dirname "$0")/.." && pwd)
DEST=${1:-$AQUI/build/hgss}
BASE=https://github.com/Ludoport/pokeheartgold-pc.git
COMMIT=e85c3e0a679c4d9218f90e5604e36e6979f8527f

[ -e "$DEST" ] && { echo "A pasta $DEST já existe. Apague ou escolha outra."; exit 1; }
mkdir -p "$DEST" && cd "$DEST"
git init -q
git config core.autocrlf false
git remote add origin "$BASE"
echo "Baixando a base (uns 50 MB)..."
git fetch -q --depth 1 origin "$COMMIT"
git checkout -q FETCH_HEAD
git apply --whitespace=nowarn "$AQUI/patches/alteracoes.patch"
cp -R "$AQUI/port/." .
echo "Pronto: $DEST"
echo "Siga docs/COMPILAR.md a partir do passo 2."
