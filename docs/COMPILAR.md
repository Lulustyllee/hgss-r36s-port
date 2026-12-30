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

1. Crie uma pasta em `roms/ports`, por exemplo `phg_ss`.
2. Coloque nela o executável, a sua ROM (`.nds`) e `tools/port_maker/config_r36s.ini` com o nome `config.ini`.
3. Copie `tools/port_maker/launcher.sh` para `roms/ports/Pokemon SoulSilver.sh` e troque os três marcadores:
   `@TITLE@` pelo nome do jogo, `@DIR@` por `phg_ss` e `@EXE@` por `pokesoulsilver`.
4. Atualize a lista de jogos e abra em Ports. Na primeira vez, o jogo extrai a ROM.

## Texto em português

As ferramentas estão em `tools/ptbr` e a explicação em `tools/ptbr/README.md`. Os textos traduzidos **não estão** neste
repositório, porque são o roteiro inteiro do jogo. Sem eles, o jogo usa o inglês; os menus do port continuam em português.

## O gerador para Windows

`tools/port_maker` é o programa que monta a pasta do console a partir da ROM. Ele precisa dos executáveis já compilados, dos
textos traduzidos e das fotos da Ajuda, que não estão aqui, então **não roda só com este repositório**.

## Testes

- `tools/uitest/run.py` abre o jogo sem janela, passa pelas telas e compara com fotos de referência, que você gera com
  `--update`.
- `tools/qol/dex_audit.py` lista de onde vem cada Pokémon e aponta os que não dá para conseguir.
