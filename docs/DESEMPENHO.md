# Desempenho no R36S

O DS tinha dois processadores e chips dedicados para imagem. Aqui tudo isso é refeito por quatro núcleos Cortex-A35 a
1 GHz e um Mali-G31. Estes foram os ajustes que mais ajudaram.

## Medições

Feitas em [um único aparelho](../README.md#onde-foi-desenvolvido-e-testado), com 3D em alta resolução.

| Limite de quadros | SoulSilver | HeartGold | O que significa |
|---|---|---|---|
| **60** | 38 a 56 | 41 a 57 | Não segura 60 o tempo todo, e o jogo pode ficar mais lento |
| **30** | 58 a 60 de velocidade | Não medido | Velocidade certa, com metade dos quadros desenhados |

A temperatura ficou entre 57 e 61 °C em testes curtos. Uma sessão longa ainda não foi medida.

**Se sentir lentidão**, no menu do Fn, aba Gráficos: ligue **Pular quadros atrasados**, depois baixe **Quadros por segundo** e,
por último, desligue **3D em alta resolução**.

## O que foi feito

**Imagem 2D e 3D em paralelo.** A tela do DS é dividida em faixas, e cada núcleo desenha uma. Como o jogo muda
registradores no meio do quadro, cada linha guarda uma cópia dos valores que valiam nela.

**Fundos de texto por bloco.** As camadas de texto são desenhadas por linha de blocos, e não ponto a ponto.

**3D no chip gráfico.** Os cenários 3D vão para o Mali por OpenGL ES 3.0, inclusive o contorno dos objetos. A imagem volta
para a composição um quadro depois, sem parar o processador para esperar.

**3D em alta resolução.** Quando ligado, o 3D é desenhado com o dobro da resolução e juntado ao 2D direto no chip gráfico.

**Ampliação em uma passada.** De 256x192 para 640x480 com um único filtro, que mantém os pixels nítidos sem deformar.

**Troca de quadro sem espera.** O jogo começa o quadro seguinte enquanto o anterior ainda está sendo mostrado.

**Quadros atrasados.** O jogo pode deixar de desenhar um quadro para não atrasar a lógica.

## Velocidades do aparelho

O atalho limita o processador a **1008 MHz** e fixa a memória em **786 MHz** enquanto o jogo está aberto, e devolve tudo ao
sair. Também ajusta o controle de temperatura do sistema para começar a reduzir a velocidade aos 80 °C. Parece contraditório, mas o processador e o chip gráfico dividem o mesmo limite de calor: com o processador mais
baixo, o chip gráfico não precisa reduzir.

> **Pendência conhecida:** o menu do ArkOS4Clone pode prender o chip gráfico em 200 MHz ao abrir um port. O modelo de atalho
> deste repositório ainda não desfaz isso. Se tudo estiver lento, confira
> `/sys/class/devfreq/ff400000.gpu/max_freq`: o normal no RK3326 é 520000000.

## Diferenças entre o DS e um sistema de 64 bits

O jogo foi escrito para ponteiros de 32 bits. O executável é ligado em um endereço baixo, com ponteiros de 32 bits nas
estruturas do DS, e uma proteção evita que leituras inválidas, que o DS ignorava, fechem o jogo.
