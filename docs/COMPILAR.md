# Como compilar

Feito e testado no Ubuntu dentro do WSL, com clang 21. Você precisa da ROM americana do seu próprio cartucho.

## 1. Montar o código

Este repositório guarda só o que foi criado ou alterado. O script baixa a base na versão certa e aplica o resto:

```sh
git clone https://github.com/Lulustyllee/hgss-r36s-port
cd hgss-r36s-port
sh tools/preparar.sh
cd build/hgss
```

Os próximos comandos são dados dentro de `build/hgss`.

## 2. Programas

- clang 18 ou mais novo, CMake, Ninja, Python 3 e Git
- `aarch64-linux-gnu-ld.bfd` (pacote `binutils-aarch64-linux-gnu`)
- Um sistema Debian 10 (buster) arm64 com `libsdl2-dev`, em uma pasta, para gerar um executável que rode em sistemas
  antigos. O começo de `cmake/toolchain-r36s-aarch64.cmake` explica como montar

## 3. Extrair a ROM

```sh
python3 tools/pc_port/nitrofs.py extract sua-rom.nds pc_data/fr
```

A pasta se chama `fr` por causa da base, mas serve para a ROM americana. **Não publique nada do que sair daí.**

## 4. Versão para o PC

Também gera as ferramentas usadas no passo seguinte:

```sh
cmake -S . -B build-native -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo -DPHG_SINGLE_SCREEN=ON -DPHG_RENDER_SDL=ON \
  -DPHG_GAME_VERSION=SOULSILVER -DPHG_GAME_LANGUAGE=ENGLISH
cmake --build build-native
```

Para o HeartGold, troque por `-DPHG_GAME_VERSION=HEARTGOLD`.

## 5. Versão para o R36S

```sh
export PHG_R36S_SYSROOT=/caminho/do/debian10-arm64
cmake -S . -B build-r36s -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-r36s-aarch64.cmake \
  -DPHG_PREBUILT_HOSTTOOLS="$PWD/build-native/hosttools" \
  -DPHG_SINGLE_SCREEN=ON -DPHG_RENDER_SDL=ON \
  -DPHG_GAME_VERSION=SOULSILVER -DPHG_GAME_LANGUAGE=ENGLISH
cmake --build build-r36s
```

O executável sai como `build-r36s/pokesoulsilver` (ou `pokeheartgold`).

## 6. Montar a pasta do console

Volte à raiz do repositório e indique a sua ROM:

```sh
cd ../..
python3 tools/montar.py sua-rom.nds
```

O script confere a ROM, pega o executável em `build/hgss/build-r36s` (ou no caminho dado em `--exe`) e cria `saida/ports`.
Copie o conteúdo para `roms/ports`. O que cada arquivo faz:

| Arquivo | Para que serve |
|---|---|
| `Pokemon SoulSilver.sh` | Atalho do menu Ports, feito de `launcher.sh` |
| `phg_ss/pokesoulsilver` | O executável |
| `phg_ss/pokesoulsilver.nds` | A sua ROM, que o jogo extrai na primeira abertura |
| `phg_ss/config.ini` | Configurações iniciais para o R36S |

No HeartGold, os nomes são `Pokemon HeartGold.sh`, `phg_hg` e `pokeheartgold`.

## Texto em português

As ferramentas estão em `tools/ptbr` e a explicação em `tools/ptbr/README.md`. Os textos traduzidos **não estão** neste
repositório, porque são o roteiro inteiro do jogo. Sem eles, o jogo usa o inglês; os menus do port continuam em português.

## O Gerador para Windows

`port/tools/port_maker` é o programa que compila e monta a pasta do console no Windows. Ele não leva nada compilado do jogo:

1. Baixa a base (`pokeheartgold-pc`, na versão certa) e o [Zig](https://ziglang.org) 0.16, que serve de compilador.
2. Aplica `patches/alteracoes.patch` e copia `port/` por cima.
3. Compila as ferramentas da base, gera os textos e índices e compila os 1.510 arquivos listados em `receita.json`.
4. Lê a ROM e monta `ports`.

Para montar o `.exe`, com Python 3 e PyInstaller no Windows:

```sh
cd port/tools/port_maker
python build_pub.py ../../.. pasta-com-os-cabecalhos-da-SDL2
python build.py
```

`receita.json` traz os arquivos e as opções usados na versão para o R36S. Se você incluir arquivos novos no jogo, inclua lá também.
O Zig precisa ser 0.16 ou mais novo: os anteriores ignoram ponteiros de 32 bits em ARM, e o jogo cai ao abrir.

## Testes

- `tools/uitest/run.py` abre o jogo sem janela, passa pelas telas e compara com fotos de referência, que você gera com
  `--update`.
- `tools/qol/dex_audit.py` lista de onde vem cada Pokémon e aponta os que não dá para conseguir.
