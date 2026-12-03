> **Multiplayer (v1.36):** até 4 jogadores no jogo inteiro do solo (loja, NPCs, salas, chefes), na mesma rede ou pelo Radmin VPN. Veja [LEIA_MULTIPLAYER.md](LEIA_MULTIPLAYER.md) para como jogar, as regras do grupo e os detalhes técnicos.

# MASMORRA

Roguelike em C++ inspirado no **Brogue**, feito para a disciplina de
Algoritmos e Programação II da UNIVALI (M3). São treze andares gerados
automaticamente, uma visão que revela o mapa conforme você anda, itens,
monstros e combate de ação no próprio mapa (golpes com formato e alcance,
mirados com o mouse, e os elementos e status no estilo dos Pokémon antigos). Nos andares 3,
6, 9 e 12, um mini-chefe guarda a escada na sala dele; no 13, o Senhor das
Profundezas espera no salão do trono.

![Menu principal](docs/menu.png)

Grupo: Natã Rösler, Marcel Duarte e Murilo Bernz.

## Como jogar

Baixe o arquivo do seu sistema na página de **Releases** do repositório e
extraia. Não é preciso instalar nada.

| Sistema | Arquivo | Como abrir |
|---|---|---|
| Windows | `masmorra-windows.zip` | Dois cliques em `masmorra.exe`. Se aparecer "O Windows protegeu o computador", clique em **Mais informações → Executar assim mesmo**. O aviso aparece porque o programa não tem assinatura digital. |
| Linux | `masmorra-linux.tar.gz` | Dois cliques em `masmorra`, ou no terminal: `./masmorra` |
| Mac | `masmorra-mac.tar.gz` | No Terminal, dentro da pasta: `xattr -d com.apple.quarantine masmorra; ./masmorra` (o primeiro comando tira o bloqueio de "desenvolvedor não identificado"). |

### Comandos

| Ação | Teclas |
|---|---|
| Andar | setas, `W` `A` `S` `D`, teclado numérico |
| Diagonais | Home / PgUp / End / PgDn, teclado numérico (7 9 1 3); os números de cima escolhem o golpe |
| Mirar | mouse (o herói olha para o cursor; a área do golpe aparece no chão) |
| Usar o golpe escolhido | botão esquerdo do mouse (segurado, repete) |
| Trocar o golpe | `1`–`4`, roda do mouse ou clique na barra de golpes |
| Rolar (desvia dos golpes) | `Espaço` |
| Beber poção | `Q` |
| Mochila (equipamento, golpes e itens; usar / equipar; largar itens, trocar ou esquecer golpes, v1.37) | `I` |
| Ficha (atributos e o que eles dão; distribuir pontos) | `C` |
| Diário (missões e anotações) | `J` |
| Bestiário (monstros já encontrados) | `E` |
| Mapa inteiro e todos os detalhes | `Tab` segurado, ou um toque para deixar aberto |
| Zoom do mapa | `+` e `-`, `Ctrl` + roda do mouse (também em Opções) |
| Empurrar caixa / conversar | ande na direção dela / da pessoa |
| Descansar | `Z`: recupera vida (mais rápido a cada 5 níveis; qualquer tecla para) |
| Modo furtivo | segure `Shift` enquanto anda (versão gráfica) ou `F` para ligar/desligar |
| Histórico de mensagens | `M` |
| Ajuda | `?` |
| Pausa (e Opções) | `Esc` |
| Tela cheia | `F11` (versão gráfica) |
| Ligar / desligar o som | `O` |

### Semente (seed)

Cada partida tem uma masmorra diferente, sorteada a partir de uma **semente**
(aparece na ajuda, tecla `?`). Para repetir uma masmorra, passe a semente ao
abrir o jogo pelo terminal: `masmorra.exe 1234` ou `./masmorra 1234`.

## Organização do código

A **lógica** do jogo fica toda em `src/`. Por cima dela, `src/grafico/` desenha
a tela, toca os sons e lê o teclado e o mouse (raylib). Até a v1.31 havia
também uma versão de terminal (`src/console/`), que saiu na v1.32.

```
src/
├── aleatorio, combate, golpes, gerador, itens,
│   jogo, mapa, monstros, visao (.cpp/.h)   lógica do jogo
├── tela.h, terminal.h, som.h         o que a lógica pede para a parte gráfica
├── grafico/                          janela 2D (raylib): desenho, som, teclado
tests/                                testes automáticos (sem_tela.cpp: tela de mentira)
```

| Arquivo | O que faz |
|---|---|
| `src/jogo.h/.cpp` | Estado da partida (`struct Jogo`), andares, regras de cada ação |
| `src/mapa.h/.cpp` | Matriz do mapa, regra de movimento, BFS (mapa de distâncias) |
| `src/gerador.h/.cpp` | Geração dos andares (salas, cavernas, atalhos, escadas, tochas) |
| `src/visao.h/.cpp` | Campo de visão (shadowcasting) e iluminação |
| `src/monstros.h/.cpp` | Espécies, povoamento dos andares e inteligência dos monstros |
| `src/golpes.h/.cpp` | Os golpes (elemento, poder, precisão, recarga, efeito), os 10 elementos e a tabela de eficácia, os status e os golpes que cada elemento aprende (v1.35; antes ficavam em `batalha`) |
| `src/itens.h/.cpp` | Itens: espalhar, sala do tesouro, pegar, usar e equipar |
| `src/aleatorio.h/.cpp` | Números aleatórios com semente (xorshift32) |
| `src/personagem.cpp` | Criação do personagem (nome, elemento, cor, atributos) e ficha (tecla C) |
| `src/cenario.h/.cpp` | Armadilhas escondidas e caixas que se empurram (mapa que muda) |
| `src/npcs.h/.cpp` | Personagens que conversam (falas em balões, com o herói respondendo), ajudam e mudam o mapa |
| `src/dicas.h/.cpp` | Dicas: a caixa que explica cada novidade na primeira vez (e quando cada uma aparece) |
| `src/opcoes.h/.cpp` | Opções (volumes de música, efeitos e ambiente, tela cheia, zoom, velocidade do texto, dicas) gravadas em `opcoes.txt` |
| `src/bestiario.h/.cpp` | Bestiário: monstros já vistos e vencidos, gravado em `bestiario.txt` (v1.18) |
| `src/salas.h/.cpp` | Salas especiais: fonte, altar de sangue, baú dourado (mímico), arena e o viajante perdido |
| `src/acao.h/.cpp` | Combate de ação (v1.29): formato, alcance, recarga e dano de cada golpe no mapa |
| `src/combate.h/.cpp` | Combate de ação no solo (v1.33): golpes do herói e dos monstros no mapa, marcas vermelhas, projéteis, dano, status em tempo real, rolamento, experiência e as lutas dos chefes (fúria, guardas, v1.34) |
| `src/grafico/golpes_no_mapa.h/.cpp` | Animações dos golpes no mapa (v1.30), no formato da área de cada golpe |
| `src/diario.h/.cpp` | Diário (tecla J): missões do andar, missão principal e anotações do que as pessoas contaram (v1.26) |
| `src/conquistas.h/.cpp` | As 19 conquistas, gravadas em `conquistas.txt`, e quando cada uma é ganha (v1.26) |
| `src/versao.h` | A versão do jogo, que aparece na tela de início e no título da janela (atualize a cada versão nova) |
| `src/sala_do_chefe.h/.cpp` | Salas feitas à mão dos mini-chefes e do chefe final: o desenho, onde cabem no andar, a vida e os prêmios (v1.24) |
| `src/tema.h/.cpp` | Temas dos andares: minas, caverna alagada (poças), cripta (lápides, v1.23), vulcão (lava) e sala do trono |
| `src/salvar.h/.cpp` | Salvar e continuar a partida (arquivo binário `save.dat`; a sala do multiplayer em `multiplayer.dat`, v1.36) |
| `src/multi.h/.cpp` | Multiplayer (v1.36): os heróis do grupo, a troca do herói ativo, caído e levantar, regras do grupo |
| `src/loja.h/.cpp` | Moedas e a loja do Garro, o comerciante (comprar e vender) |
| `src/pontuacao.h/.cpp` | Pontuação, ranking em arquivo (`ranking.txt`) e textos do menu |
| `src/dificuldade.h/.cpp` | Tabela das dificuldades (Fácil, Médio, Difícil e Impossível, este trancado até vencer o Difícil) |
| `src/grafico/main.cpp` | Laço principal da versão gráfica, menu e pausa |
| `src/grafico/tela_grafica.cpp` | Desenho do mapa em tela cheia, cartões do canto, bestiário, mochila e o combate no mapa (marcas, números, barra de golpes com recarga, barra do chefe) |
| `src/grafico/terminal_raylib.cpp` | Teclado, mouse e janela (raylib) |
| `src/grafico/menu_principal.cpp` | Menu principal e menu de pausa |
| `src/grafico/multiplayer.cpp` | Menu MULTIPLAYER, lista de salas na rede e sala de espera (v1.36) |
| `src/grafico/rede_multi.h/.cpp` | A sala do multiplayer: conexão, fotos do mundo, ações dos convidados, cenas para todos (v1.36) |
| `src/grafico/coop_rede.h/.cpp` | Sockets TCP e UDP (Winsock no Windows) |
| `src/grafico/caminhada.h` | O andar livre pelo mapa, com deslize nas paredes |
| `src/grafico/posicao_suave.h` | A interpolação das posições que chegam pela rede no multiplayer (v1.37) |
| `src/grafico/controles_mapa.h` | Os atalhos do mapa pela tecla física, com Caps Lock ou andando (v1.37) |
| `src/grafico/visual.cpp/.h` | Cores, fontes, painéis, barras e o ícone da janela |
| `src/grafico/icone.rc`, `masmorra.ico` | Ícone do `masmorra.exe` (o baú mímico) |
| `src/grafico/monstros_sprites.h` | Desenhos do gnomo vigia e da sombra (v1.17) |
| `src/grafico/itens_sprites.h` | Desenhos dos itens no chão e dos ícones (moeda, troféu, XP, atributos) |
| `src/grafico/efeitos.cpp/.h` | Animações: partículas, números flutuantes, tremor e transições |
| `src/grafico/sprites.h`, `extra_sprites.h` | Personagens em pixel art (16 x 16) |
| `src/som.h`, `src/grafico/audio.cpp` | Sons, músicas, vozes, ambientes e passos, gerados no código (sem arquivos de áudio) |
| `src/grafico/sintese.cpp/.h` | "Instrumentos" dos ambientes e efeitos: ruído filtrado, harpa, sinos e reverb (v1.21) |
| `src/grafico/icones_elementos.h` | Símbolo de cada um dos 10 elementos (v1.23) |
| `src/grafico/chefes_sprites.h` | Desenhos dos 4 mini-chefes (o Golem tem 2) (v1.24) |
| `tests/combate_test.cpp` | Testes do combate de ação no solo (v1.33) e das lutas dos chefes (v1.34) |
| `tests/multi_test.cpp` | Testes das regras do multiplayer sem rede (v1.36) |
| `tests/rede_test.cpp` | Teste da rede do multiplayer em dois processos (v1.36, Linux/Mac) |
| `tests/rede_movimento_test.cpp`, `tests/rede_mochila_test.cpp`, `tests/rede_controles_test.cpp` | Testes da rede com quatro jogadores: movimento, mochila e atalhos dos convidados (v1.37, Linux/Mac) |
| `tests/controles_mapa_test.cpp` | A tabela de atalhos do mapa (v1.37) |
| `tests/equilibrio.cpp` | Teste de equilíbrio (v1.35): um bot joga as 13 fases em cada dificuldade e conta onde perde as vidas |
| `tests/sem_tela.cpp` | Para os testes automáticos: as funções de tela, teclado e som sem fazer nada (sem abrir janela) |

Mais detalhes:
- [docs/COMO_FUNCIONA.md](docs/COMO_FUNCIONA.md): como cada parte da lógica funciona (geração, visão, monstros, combate, itens, equilíbrio).
- [docs/GUIA_DE_EDICAO.md](docs/GUIA_DE_EDICAO.md): como mudar desenhos, cores e textos da versão gráfica.

## Como compilar

A biblioteca gráfica (raylib 5.5) já vem junto, na pasta `externo/`. Não é
preciso baixar nada.

- **Windows**: precisa só do **g++ do MinGW-w64**. Dê dois cliques em
  `compilar_windows.bat`. Na primeira vez ele também compila a raylib (cerca de
  1 minuto); nas próximas, só o jogo. O `masmorra.exe` (com o ícone do baú
  mímico) sai **na mesma pasta do `.bat`** e abre sozinho no final. Na primeira
  vez também é criado um atalho "Masmorra" na Área de Trabalho.
  - Depois disso, **para jogar basta abrir o `masmorra.exe` ou o atalho**. O
    `.bat` só precisa ser rodado de novo quando o código mudar.
  - Se não houver g++, o `.bat` mostra onde baixar o jogo pronto e oferece
    instalar o compilador ali mesmo (pelo `winget`). Se o seu g++ for o MinGW
    **antigo** (o que vem com alguns cursos), ele não compila o jogo: rode uma
    vez no terminal `winget install -e --id BrechtSanders.WinLibs.POSIX.UCRT`
    e depois o `.bat` de novo, que encontra o compilador novo sozinho.
- **Linux / Mac**: precisa de **CMake**. Rode `./compilar_linux_macos.sh`. No
  Linux, instale antes as bibliotecas da janela:
  `sudo apt install cmake libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl1-mesa-dev`

É gerado o programa `masmorra`. No Windows ele é **estático**: o `.exe` roda
em qualquer computador, sem DLLs extras.

O jogo sempre grava os arquivos dele (`save.dat`, `multiplayer.dat`, `opcoes.txt`, `ranking.txt`,
`bestiario.txt` e `conquistas.txt`) **na pasta onde está o executável**, mesmo quando é aberto
por um atalho ou por outra pasta.

## Como publicar uma versão para download

O GitHub compila as três versões sozinho (`.github/workflows/release.yml`).
Basta criar uma tag e enviar:

```
git tag v0.2
git push origin v0.2
```

Em poucos minutos aparecem na página de **Releases** os arquivos
`masmorra-windows.zip`, `masmorra-linux.tar.gz` e `masmorra-mac.tar.gz`.
Para só testar a compilação sem publicar, use a aba **Actions → Compilar e
publicar → Run workflow**.

## Etapas

- [x] **1. Base**: movimento em 8 direções, tela sem piscar, multiplataforma
- [x] **2. Geração procedural**: salas, cavernas, atalhos, 13 andares (eram 10 até a v1.22), escadas, semente
- [x] **3. Visão**: campo de visão, iluminação, tochas, memória do mapa, câmera
- [x] **4. Monstros**: 9 espécies, estados, perseguição por BFS e rastro de cheiro
- [x] **4b. Combate**: golpes com elemento, poder, alcance e recarga, status, níveis e vidas; desde a v1.33 a luta é de ação, no próprio mapa (mira com o mouse, marcas vermelhas dos monstros, rolamento). A batalha em turnos (com PP) saiu na v1.35
- [x] **5. Itens**: poções, armas, escudos, cristais, pergaminhos, chave e sala do tesouro
- [x] **Versão gráfica 2D**: janela com raylib, pixel art, menu principal e pausa
- [x] **6. Personagem**: criação (nome, elemento, cor, 5 pontos), 1 ponto por nível (Força, Constituição, Destreza, Agilidade) e elementos dos monstros sorteados a cada partida
- [x] **7. Mapa vivo**: armadilhas que ferem jogador e monstros, caixas que se empurram ou quebram, ogros que despedaçam caixas
- [x] **8. História**: abertura, 3 NPCs (um deles destranca a sala do tesouro), 4 mini-chefes nas salas deles (andares 3, 6, 9 e 12, v1.24), chefe final no salão do trono do andar 13 (com 2 ogros guarda-costas) e tela de vitória
- [x] **Som (v1.1)**: efeitos e 4 músicas (menu, masmorra, batalha, chefe) gerados no código
- [x] **Dificuldades (v1.2)**: Fácil, Médio e Difícil, escolhidos na criação do personagem; Impossível (v1.22), liberado ao vencer o Difícil
- [x] **v1.4**: caixas com itens (poções, armas, cristais) e caixa empurrada contra um monstro o deixa atordoado
- [x] **v1.3**: botão Aleatório na criação; mensagens importantes em destaque (trava contra Enter apressado, faixa no mapa, vida baixa piscando)
- [x] **9. Pontuação**: menu com como jogar, itens e pontuação; pontos na tela e no fim; ranking salvo em `ranking.txt`; resumo do fim da partida e 19 conquistas (v1.26)

## Requisitos do trabalho (T3) e onde estão

| Requisito | Onde |
|---|---|
| Sem piscar, boa apresentação | quadro desenhado de uma vez (`tela_grafica.cpp`) |
| Menu: como jogar, itens, pontuação | `menu_principal.cpp`, textos em `pontuacao.cpp` |
| Movimento em todas as direções, paredes | `jogo.cpp` (`moverJogador`), `mapa.cpp` (`podeMover`) |
| Inimigos diferentes, aleatórios e que perseguem | `monstros.cpp` (estados, BFS, cheiro) |
| Vitória: último andar + chefe final | `monstros.cpp` (`colocarChefe`), `jogo.cpp` (`monstroDerrotado`) |
| Itens, chave e porta, poções | `itens.cpp` |
| Derrota com vida 0 | `jogo.cpp` (`desmaiar`) |
| Mapa escuro que se revela | `visao.cpp`, `Andar::descoberto` |
| Sistema de combate | `combate.cpp` (luta no mapa), `golpes.cpp` (golpes, elementos, status), `acao.cpp` (formato e alcance) |
| Pontuação e vida na tela | HUD em `tela_grafica.cpp`; fórmula em `pontuacao.cpp` |
| Armadilhas | `cenario.cpp` |
| Experiência e níveis | `combate.cpp` (`ganharExperiencia`), `golpes.cpp` (golpes de cada nível) |
| Atributos distribuíveis e seus efeitos | `personagem.cpp`, `jogo.cpp` (`recalcularAtributos`), `combate.cpp` (precisão, esquiva, crítico) |
| História, final e NPCs | `pontuacao.cpp` (`textoDaHistoria`, `textoDoFinal`, `falasDoChefe`), `npcs.cpp` |
| Mapa que muda (NPC, monstros, jogador) | `npcs.cpp` (porta), `cenario.cpp` (caixas, armadilhas) |
| Chefe final | `monstros.cpp` (Senhor das Profundezas) |

## Licença

MIT, veja [LICENSE](LICENSE).
