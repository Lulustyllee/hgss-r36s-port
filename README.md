# Pokémon HeartGold e SoulSilver no R36S

Port nativo, sem emulador, do Pokémon HeartGold e SoulSilver (Nintendo DS) para o R36S e portáteis Linux ARM64 parecidos,
com as duas telas do DS reunidas em **uma tela só**.

> **Projeto experimental, desenvolvido com auxílio de IA** ([Claude](https://claude.com/claude-code), da Anthropic). O jogo
> não vem junto: você precisa da ROM americana do seu próprio cartucho.

*English: a native (non-emulated) single-screen port of Pokémon HeartGold and SoulSilver for the R36S and similar ARM64 Linux
handhelds, made with the help of AI. Source only: you need your own US ROM, and you have to build it. The docs are in
Portuguese.*

![Os quatro visuais de batalha](docs/img/batalha.jpg)

| Menu principal | Menu do Fn |
|---|---|
| ![Os quatro menus principais](docs/img/menu.jpg) | ![As abas do menu do Fn](docs/img/menu_fn.jpg) |

## O que ele tem

- **Uma tela só:** batalha, bolsa, equipe, resumo, PC, loja e Pokégear foram refeitos para 640x480.
- **4 visuais de batalha:** Clássico, Cartões, Botões diretos e Lista lateral.
- **4 menus principais:** Roda clássica, Círculos, Lista lateral e Grade. Tudo troca na hora, em **Fn > Visual**.
- **Caneta virtual:** o analógico direito move uma seta e o A toca, nas telas que no DS pediam a caneta.
- **Acelerar o jogo**, medidores de FPS e temperatura, relógio ajustável e atalhos configuráveis.
- **Menus em português.** Os diálogos ficam em inglês: a tradução completa não está neste repositório.

### Edição Mix

Tudo isto é opcional e se liga em **Fn > Extras**. Desligado, o jogo segue o original.

- **Pokémon das duas versões** aparecem no mesmo jogo, sem precisar da outra ROM.
- **Missões:** Kyogre, Groudon e Rayquaza; Latias e Latios; Celebi e a viagem no tempo; Arceus, com Dialga, Palkia e
  Giratina no mesmo save.
- **Os 493 Pokémon em um só save**, sem trocar com ninguém. Isso foi conferido por cálculo sobre os dados do jogo, e não
  capturando um por um.
- **Ajuda dentro do jogo**, com fotos, o passo a passo das missões e onde achar cada Pokémon.

![Páginas da Ajuda](docs/img/ajuda.jpg)

## Situação

| | |
|---|---|
| Velocidade, limite de 30 quadros | 58 a 60: velocidade certa (SoulSilver) |
| Velocidade, limite de 60 quadros | SoulSilver 38 a 56; HeartGold 41 a 57 |
| Temperatura | 57 a 61 °C em testes curtos |
| Trocas e batalhas sem fio | Não funcionam |

**Testado:** 44 telas comparadas automaticamente, as missões jogadas no PC e, no SoulSilver, uma varredura de 789 pontos do
mapa atrás de travamentos.

**Ainda não testado:** o jogo do começo ao fim no aparelho, sessões longas, a varredura no HeartGold, Pal Park, julgamento do
concurso de insetos e outros aparelhos. O atalho passou em simulações do ROCKNIX e do muOS, mas ainda não rodou em um
console com esses sistemas. **Defeitos conhecidos:** o redemoinho aparece torto no mapa, e os textos dos
programas de rádio não aparecem.

### Onde foi desenvolvido e testado

Tudo foi feito e medido em **um único aparelho**, este:

| | |
|---|---|
| Aparelho | R36XX, variação ("clone") do R36S. Placa `GameConsole R36XX`, `rockchip,rk3326-r36xx-linux` |
| Chip | Rockchip RK3326, 4 núcleos Cortex-A35 |
| Memória | 1 GB |
| Tela | 640x480 |
| Sistema | [ArkOS4Clone](https://github.com/lcdyk0517/arkos4clone) `20261126`, base Ubuntu 19.10 |
| Kernel | `5.10.252-arkos4clone` |
| Driver de vídeo | Mali-G31 `g29p1`, OpenGL ES 3.2 |
| SDL / PortMaster | 2.32.10 / 2026.06.23-0015 |

| Velocidades | No jogo | Máximo do aparelho |
|---|---|---|
| Processador | **1008 MHz** | 1296 MHz |
| Chip gráfico (Mali-G31) | **até 520 MHz** | 520 MHz |
| Memória | **786 MHz** | 786 MHz |

Não há overclock. Outros R36S e outros sistemas podem se comportar de forma diferente.

## Como instalar

O jogo sai da **sua ROM**: você junta a ela o port, e o resultado é uma pasta pronta para o cartão.

> **Ainda não há executável pronto para baixar.** O passo 2 é compilar no computador, com Linux ou WSL. É a parte difícil; o
> resto são cópias de arquivos.

### 1. Separe a sua ROM

Serve a **americana**, sem tradução nem modificação, já fora do `.zip`. Ela decide qual jogo você terá:

| Sua ROM | O jogo que sai | SHA-1 |
|---|---|---|
| Pokémon HeartGold (US) | HeartGold | `4fcded0e2713dc03929845de631d0932ea2b5a37` |
| Pokémon SoulSilver (US) | SoulSilver | `f8dc38ea20c17541a43b58c5e6d18c1732c7e582` |

Basta uma das duas: com a edição Mix ligada, os Pokémon exclusivos da outra versão também aparecem. Este projeto não fornece
a ROM nem indica onde baixá-la.

O passo 3 confere a ROM sozinho. Para conferir antes: `sha1sum jogo.nds` no Linux ou `certutil -hashfile jogo.nds SHA1` no
Windows.

### 2. Compile o port

Siga os passos 1 a 5 de **[docs/COMPILAR.md](docs/COMPILAR.md)**, escolhendo a versão da sua ROM.

### 3. Junte o port à sua ROM

Na pasta deste repositório:

```sh
python3 tools/montar.py sua-rom.nds
```

Ele cria `saida/ports`, com o atalho (`.sh`) e a pasta do jogo. Se a ROM não servir, ele avisa e não monta nada.

### 4. Copie para o console

1. Copie o conteúdo de `saida/ports` para `roms/ports`, no cartão.
2. Atualize a lista de jogos ou reinicie o aparelho.
3. Abra em **Ports**. Na primeira vez, o jogo extrai os arquivos da ROM e depois segue para a abertura.

É preciso ter o [PortMaster](https://portmaster.games) no aparelho, para os botões funcionarem.

### Atualizar sem perder o save

Copie só o executável novo (`pokesoulsilver` ou `pokeheartgold`) por cima do antigo. O save (`save_ss.bin` ou `save.bin`) e as
configurações (`config.ini`) ficam na mesma pasta e não devem ser trocados.

### Se não abrir

O motivo costuma estar em `run.log`, na pasta do jogo. O da vez anterior fica em `run_anterior.log`. Abra uma
[issue](../../issues) com ele, o modelo do aparelho e o sistema.

## Controles

| Botão | Função |
|---|---|
| **Fn** | Menu do port: jogo, visual, tela, gráficos, atalhos, extras e ajuda. Sem Fn, aperte **L3 + R3** juntos |
| **SELECT** | Menu principal |
| **R2** | Acelera o jogo; cada toque aumenta |
| **L3** | Liga e desliga a corrida |
| **SELECT + R1** | Mostra a outra tela do DS |
| **Analógico direito + A** | Move a seta e toca na tela |

"Sair do jogo", no menu do Fn, **não salva**. Salve antes pelo menu do jogo.

## Desempenho

O 2D e o 3D são divididos entre os quatro núcleos, os cenários 3D vão para o chip gráfico e a imagem é ampliada em uma única
passada. Os ajustes, as medições e o que fazer se ficar lento estão em **[docs/DESEMPENHO.md](docs/DESEMPENHO.md)**.

## Como o repositório está organizado

A base deste port não tem licença publicada, então ela **não é copiada aqui**. O repositório guarda só o que foi criado:

| Pasta | Conteúdo |
|---|---|
| [`port/`](port) | Arquivos novos: telas, menus, 3D no chip gráfico, ferramentas |
| [`patches/`](patches) | Mudanças feitas nos arquivos da base |
| [`tools/preparar.sh`](tools/preparar.sh) | Baixa a base na versão certa e junta tudo |
| [`tools/montar.py`](tools/montar.py) | Junta o port compilado à sua ROM e monta a pasta do console |

## Uso de IA

O port foi desenvolvido com auxílio de IA: o código, os textos e boa parte dos testes foram feitos com o Claude, no
[Claude Code](https://claude.com/claude-code), dirigido por uma pessoa, que definiu os objetivos e testou no aparelho. A base
para PC também foi feita com agentes de IA, como o próprio projeto informa. Espere falhas e confira antes de reaproveitar.

> **Não envie nada daqui ao pret nem procure a equipe por causa deste port.** O pret não aceita código feito com IA e não quer
> ser associado a ele. Problemas daqui vão nas [Issues deste repositório](../../issues).

## Créditos

Este port só existe por causa do trabalho destas pessoas:

| Projeto | Autoria | Papel aqui | Licença |
|---|---|---|---|
| [pokeheartgold-pc](https://github.com/Ludoport/pokeheartgold-pc) | lucfkann / Ludoport | A base: o jogo rodando no PC, sem emulador | Não publicada |
| [pokeheartgold](https://github.com/pret/pokeheartgold) | pret e colaboradores | Decompilação do jogo, origem de tudo | Não publicada |
| [pokeheartgold-single-screen](https://github.com/ClickingMaster/pokeheartgold-single-screen) | ClickingMaster | A ideia e o estudo do modo de uma tela | MIT |
| [SDL2](https://github.com/libsdl-org/SDL) | Sam Lantinga e colaboradores | Janela, som e controles | Zlib |
| [PortMaster](https://github.com/PortsMaster/PortMaster-GUI) | Equipe PortMaster | Mapa de botões e atalhos nos portáteis | MIT |
| [Nunito](https://github.com/googlefonts/nunito) | The Nunito Project Authors | Letras dos menus | OFL-1.1 |
| [Material Symbols](https://github.com/google/material-design-icons) | Google | Ícones dos menus | Apache-2.0 |
| [DejaVu](https://dejavu-fonts.github.io) | Equipe DejaVu | Sinais que faltam na Nunito | Livre (Bitstream Vera) |

Obrigado também a quem mantém o [ArkOS e o dArkOS](https://github.com/christianhaitian/dArkOS) e o
[ArkOS4Clone](https://github.com/lcdyk0517/arkos4clone), e à comunidade do R36S.

**Pokémon HeartGold e SoulSilver** foram criados pela Game Freak e publicados pela Nintendo e pela The Pokémon Company.

Faltou alguém? Abra uma issue que eu corrijo.

## Licença e aviso legal

O que foi escrito para este projeto é [MIT](LICENSE). A licença **não cobre a base nem o jogo**. Fontes e ícones seguem as
próprias licenças, em [`port/tools/ui/LICENCAS.txt`](port/tools/ui/LICENCAS.txt).

Projeto de fã, gratuito e sem ligação com Nintendo, Creatures Inc., Game Freak, The Pokémon Company ou pret. Marcas,
personagens e imagens do jogo pertencem aos seus donos e aparecem só para mostrar o port funcionando.

**Nenhuma ROM, arquivo extraído dela ou executável do jogo é distribuído aqui.** Se você tem direitos sobre algo aqui e
quer que seja retirado, abra uma [issue](../../issues).
