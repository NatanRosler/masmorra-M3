# Como o Masmorra funciona por dentro

Explicação das partes principais da lógica do jogo (arquivos em `src/`).
Serve para estudar para a defesa: cada seção diz o que a parte faz e como.

## Como a masmorra é gerada

Cada andar é montado por **acreção**, a mesma ideia do Brogue:

1. **Primeira sala** — uma caverna grande ou uma sala em cruz, em posição sorteada.
2. **Acreção** — 80 tentativas de encaixar uma sala nova. A sala é desenhada num
   *molde* (retangular, em cruz, circular ou caverna; às vezes com um corredor
   saindo dela). Depois o gerador procura, em ordem aleatória (embaralhamento de
   Fisher-Yates), uma parede do mapa com chão atrás e rocha na frente onde a
   porta da sala possa ficar, sem que a sala encoste em nada. Se couber, a sala é
   carimbada e a parede vira porta.
3. **Cavernas** — feitas com **autômato celular**: cada célula começa com 55% de
   chance de ser chão; em 5 rodadas, parede com 6+ vizinhos de chão vira chão e
   chão com menos de 4 vizinhos vira parede. No fim fica só a maior região
   conectada (*flood fill*).
4. **Atalhos** — paredes finas entre dois chãos são abertas se, por **BFS**, o
   caminho de um lado ao outro tiver mais de 20 passos. Assim o mapa tem voltas.
5. **Escadas** — ficam em nichos na parede; a de descida é sorteada entre as
   mais distantes (por BFS) da chegada.
6. **Sala do tesouro** — para cada porta, o gerador testa: "se esta porta fosse
   parede, alguma parte do mapa ficaria isolada?" (BFS de novo). Se a parte
   isolada for uma sala de bom tamanho e sem escadas, a porta é candidata; uma
   delas é sorteada e vira **porta trancada**. 99% dos andares têm uma.

Testado com 2.000 andares gerados: todo o chão é sempre alcançável a partir da
escada (cerca de 6 ms por andar).

## Como funciona a visão

O jogador só vê o que está **em linha reta** e **iluminado**.

1. **Linha de visão — shadowcasting recursivo.** A área em volta do jogador é
   dividida em 8 fatias (octantes). Cada fatia é percorrida linha por linha,
   como um cone de luz que se afasta do jogador. Quando o cone encontra uma
   parede, a função **chama a si mesma** para continuar só com a parte do cone
   que passou ao lado dela; o que fica atrás da parede vira sombra.
   Paredes, escadas e **portas fechadas** bloqueiam a visão — só dá para ver o
   outro lado de uma porta quando se está parado nela.
2. **Iluminação.** Cada fonte de luz (o próprio jogador e as tochas presas nas
   paredes) espalha uma cor RGB usando o mesmo cálculo de linha de visão, mais
   forte perto e mais fraca longe. As luzes se **somam**. A luz do jogador
   diminui conforme ele desce (raio 9 nos andares 1-3, raio 5 no andar 13).
3. **O que aparece na tela.** Uma célula é visível se está na linha de visão e
   recebe luz suficiente. A cor desenhada é a cor do objeto multiplicada pela
   cor da luz, convertida para a paleta de 256 cores do terminal.
4. **Memória.** Tudo o que já foi visto fica marcado no andar e continua
   desenhado, escuro e azulado, quando sai da visão.

## Como funcionam os monstros

Cada andar recebe de 4 a 11 monstros, sorteados entre as espécies daquele
andar (sorteio com pesos: espécies mais comuns têm mais chance). Eles nascem a
pelo menos 12 passos da escada de chegada, com nível de cerca de 2 x o andar.

| | Espécie | Elemento | Golpes | Andares | Especial |
|---|---|---|---|---|---|
| `r` | rato | Normal | Mordida, Rosnado, Ataque Rápido | 1–4 | |
| `k` | kobold | Fogo | Brasa, Arranhão, Rosnado | 1–4 | |
| `j` | chacal | Normal | Mordida, Ataque Rápido | 2–6 | rápido, anda em dupla |
| `m` | macaco | Planta | Arranhão, Folha Navalha, Rosnado | 2–6 | foge com pouca vida |
| `t` | sapo | Água | Jato d'Água, Língua Grudenta | 2–6 | |
| `g` | goblin | Veneno | Ferrão Venenoso, Golpe, Grito de Guerra | 3–10 | |
| `v` | morcego vampiro | Normal | Sugar Sangue, Ataque Rápido, Hipnose | 4–9 | rápido, voo errático |
| `O` | ogro | Pedra | Esmagar, Rugido, Golpe | 6–10 | |
| `N` | naga | Água | Chicote d'Água, Hipnose, Ferrão Venenoso | 8–10 | |

**Estados no mapa.** Cada monstro está em um de quatro estados:

- **Dormindo** — parado. Se o jogador passar perto (7 passos, ou 3 se estiver
  descansando), tem 1/3 de chance por turno de acordar.
- **Vagando** — anda até um destino sorteado (seguindo a BFS a partir do
  destino). Se vir o jogador a até 14 passos, começa a caçar.
- **Caçando** — se vê o jogador, segue a BFS a partir do jogador (o caminho
  mais curto). Se perde de vista, segue o **rastro de cheiro**: a cada turno o
  jogador "marca" as células que ele vê com um número que cresce com o tempo, e
  o monstro anda sempre para o vizinho de número maior. Depois de 20 turnos
  sem ver o jogador, desiste e volta a vagar.
- **Fugindo** — os medrosos, com 1/4 da vida, vão para onde a distância até o
  jogador aumenta, e se recuperam aos poucos.

Todos os movimentos usam a mesma função: olhar os 8 vizinhos num "mapa de
valores" e ir para o melhor.

## Como funciona o combate

Desde a v1.33 a luta acontece **no próprio mapa, em tempo real** (até a v1.34
ainda havia o código da batalha por turnos, no estilo dos Pokémon clássicos,
que saiu na v1.35). A lógica fica em `src/combate.cpp`; a tabela dos golpes,
dos elementos e dos status em `src/golpes.cpp`; o formato e o alcance de cada
golpe em `src/acao.cpp`.

**O herói.** Anda com WASD/setas, mira com o mouse (o herói olha para o
cursor e a área do golpe aparece no chão), escolhe o golpe com 1 a 4 ou a
roda do mouse e usa com o botão esquerdo. Cada golpe tem um **formato**
(corte na frente, círculo em volta, linha, coluna que cai no cursor,
projétil...) e uma **recarga** própria (`Golpe::recarga`, em centésimos de
segundo: os fortes demoram mais); entre dois golpes quaisquer há 0,4 s.
`Espaço` **rola** (0,25 s invencível, umas 2,6 casas, recarga de 0,9 s) e
`Q` bebe a poção que cura sem desperdiçar.

**Os monstros.** Caçam como sempre (`monstros.cpp`). Quando o herói fica no
alcance de um golpe, o monstro para e **marca em vermelho, no chão**, onde o
golpe vai cair (`prepararGolpe`); a marca enche e o golpe sai. Dá para sair de
baixo (ou rolar). Entre um golpe e outro o monstro espera de 1 a 1,6 s
(`RECARGA_MINIMA` + `RECARGA_SORTEADA`; os rápidos e os chefes, menos). No
combate de ação os monstros têm o **dobro da vida** da ficha
(`VIDA_NO_COMBATE_DE_ACAO`) e **140% do ataque** (`ATAQUE_NO_COMBATE_DE_ACAO`),
porque o herói bate bem mais vezes e desvia de muitos golpes (números medidos
com o bot de `tests/equilibrio.cpp`).

**Dano** (fórmula no estilo Pokémon, `calcularDano`):

```
dano = ((2 x nível / 5 + 2) x poder x ataque / defesa) / 50 + 2
```

multiplicado por: x1,3 se o golpe é do mesmo elemento de quem usa; a eficácia
do elemento (x½, x1 ou x2); x1,25 com a arma do mesmo elemento; x1,5 no
crítico (6% + o bônus da Destreza); um sorteio entre 85% e 100%; e os
efeitos (queimado bate 25% mais fraco; ataque ou defesa baixos e os golpes
que fortalecem ou protegem mudam o dano em um terço). Monstro dormindo (ou distraído, com o herói
furtivo) leva **ataque surpresa**: crítico certo e não esquiva.

**Elementos.** Dez: Normal, Fogo, Água, Planta, Veneno, Pedra, Gelo, Raio,
Trevas e Luz. A tabela completa está em `golpes.cpp` (`TABELA_DE_EFICACIA`).

**Status** (em segundos; os chefes ficam a metade do tempo dormindo,
congelados ou atordoados): queimado (2% da vida por segundo por 4 s; a água
apaga), envenenado (3%/s por 6 s; no herói para em 1 de vida), congelado
(1,5 s; o Fogo derrete), paralisado (4 s: mais lento, recargas mais longas e
travadas), adormecido (4 s; acorda ao apanhar), atordoado (0,8 s), preso
(2 s; rolar solta), ofuscado (5 s: erra mais) e a semente (suga vida e cura
quem plantou).

**Golpes e níveis.** O herói sabe até 4 golpes. Ao subir de nível aprende os
golpes da linha do seu elemento (`golpesDoNivel`) e, se já souber 4, o jogo
pausa e ele escolhe qual esquecer. Atributos crescem com o nível:
`atributo = 2 x base x nível / 100 + 5`. Vencer dá
`experiência-base x nível do monstro / 6` pontos (mais ou menos, conforme a
dificuldade); o nível n exige `4/5 x n³` pontos no total.

**Vidas.** O jogador começa com 3 vidas (5 no Fácil, 1 no Impossível). Ao
desmaiar (na luta, na lava ou numa armadilha) gasta uma vida e acorda na
entrada do andar, com a vida cheia e 2 s de invencibilidade; quem caçava se
recupera e o portão da sala do chefe abre de novo. Sem vidas, fim de jogo.

## Itens

Itens ficam no chão (2 a 4 por andar) e são pegos automaticamente ao passar por
cima. A mochila (`i`) mostra o que o jogador carrega; na luta, `Q` bebe a
poção.

| Símbolo | Tipo | Exemplos | Efeito |
|---|---|---|---|
| `!` | Poções | Poção de Vida, Poção Grande, Antídoto, Éter | Cura metade / toda a vida (e tira o status); o Antídoto tira o status; o Éter deixa os golpes prontos e, por 10 s, recarga em dobro e 40% menos dano. Somem ao usar. |
| `)` | Armas | Adaga, Espada Curta, Machado, Espada Longa | Ataque +1 a +6 |
| `)` | Armas elementais | Espada de Fogo, Tridente, Chicote de Espinhos, Adaga Venenosa, Martelo de Pedra | Ataque +3 e golpes do mesmo elemento causam +25% |
| `]` | Escudos | Madeira, Ferro, Torre | Defesa +2, +4, +6 (o de torre tira 3 de velocidade) |
| `*` | Cristais (power-ups) | Vida, Força, Ferro, Pena do Vento | Bônus **permanente** assim que são pegos (+4 de vida ou +2 no atributo) |
| `?` | Pergaminhos | de Fogo, Água, Planta, Veneno, Pedra | Ensinam um golpe daquele elemento |
| `-` | Chave | | Abre a porta trancada do andar |

**Sala do tesouro.** Quase todo andar tem uma sala trancada com um equipamento
bom, um cristal e às vezes uma Poção Grande. A chave fica no chão em algum
lugar do andar ou com um dos monstros, que a deixa ao ser derrotado.

**Equipamento com ponteiros.** A arma e o escudo equipados são *ponteiros*
para a ficha do item na tabela `TIPOS_DE_ITEM` (ou `nullptr` se a mão está
vazia). Na hora de trocar, `equipar()` usa um ponteiro para ponteiro
(`const TipoItem** lugar`) para tratar arma e escudo com o mesmo código.

**Atributos finais** = valor do nível + bônus dos cristais + bônus do equipamento
(ver `recalcularAtributos()` em `jogo.cpp`).

## Tempo real e descanso

O **mapa anda em tempo real**: o laço principal (`main.cpp`) espera uma tecla
por no máximo 50 ms e, com ou sem tecla, chama `avancarTempo()`, que faz o
relógio do jogo andar.

- **Monstros** acumulam tempo e agem quando completam o seu intervalo:
  `560 - 6 x velocidade` milissegundos (mínimo 220). Os **rápidos** (chacal,
  morcego) agem no dobro do ritmo; quem está vagando ou dormindo vai 1,5x mais
  devagar. Como a velocidade cresce com o nível, os monstros do fundo são mais
  ligeiros.
- **O jogador** anda na hora em que aperta a tecla, mas precisa esperar o seu
  intervalo entre um passo e outro: `260 - 3 x velocidade` ms (mínimo 100).
  Assim o atributo **velocidade** afeta a velocidade de movimento.
- **Menus e cenas** param o relógio do mapa (a luta não: ela é no mapa).
- **Descanso:** a vida **não volta andando**. Um toque em `Z` começa a
  descansar: **+1 de vida por segundo, +1 a cada 5 níveis** (`curaDoDescanso`:
  nível 5 = 2, nível 10 = 3...). Encher a vida leva uns 12 segundos em
  qualquer fase. Qualquer tecla, um golpe ou um monstro aparecendo
  interrompem. (Os golpes não precisam de descanso: a recarga corre sozinha.) Descansando,
  o jogador faz menos barulho (os monstros percebem a metade da distância).

## Equilíbrio

Medido com dois robôs que jogam sozinhos, em tempo simulado (300 partidas
cada). Cada batalha mede quantas rodadas durou e quanto de vida custou.

| | Rodadas por batalha | Vida perdida por batalha | Chega ao andar 10 |
|---|---|---|---|
| **Explorador** (limpa cada andar e abre as salas do tesouro) | 2 a 4 | 7% a 15% | 55% das partidas |
| **Mergulhador** (só desce, sem explorar) | 2 a 4 | 11% a 50% | quase nunca (morre nos andares 3 a 5) |

Os números saíram de ajustes medidos: ataque-base do jogador 50, bônus de
armas e cristais moderados, monstros com 15% a mais de vida que a fórmula do
jogador (`VIDA_EXTRA_DOS_MONSTROS` em `monstros.cpp`). (Essa medição é da
batalha por turnos; a do combate de ação, com o bot de `tests/equilibrio.cpp`,
está na seção da v1.35, no fim.)



## Personagem e atributos (Etapa 6)

Na criação o jogador escolhe **nome**, **elemento** (muda o golpe inicial, o
bônus de 50% nos golpes do mesmo elemento e as fraquezas), **cor** e distribui
**5 pontos**. A cada nível ganha **1 ponto**, gasto na ficha (tecla `C`).

| Atributo | Efeito por ponto | Onde é usado |
|---|---|---|
| Força | +1 de ataque | fórmula de dano |
| Constituição | +3 de vida máxima, +1 de defesa a cada 2 pontos | vida e armadura |
| Destreza | +3% de precisão, +1% de crítico | `usarGolpe` e `calcularDano` |
| Agilidade | +1% de esquiva (até 25%; era 2%, até 40%, antes da v1.22), +1 de velocidade | chance de o inimigo errar, ordem na batalha, passo no mapa |

Chance de acertar = precisão do golpe + precisão do atacante − esquiva do alvo.
Os monstros têm 5% de esquiva (15% os rápidos).

**Elementos dos monstros:** a cada partida, `sortearElementosDasEspecies`
embaralha os 6 elementos (Fisher-Yates) e distribui em ordem de andar, então as
espécies que aparecem juntas ficam com elementos diferentes. O primeiro golpe de
dano simples de cada espécie vira o golpe daquele elemento (`golpesDoMonstro`).

## Mapa vivo (Etapa 7)

- **Armadilhas** (`cenario.cpp`): escondidas no chão, longe da entrada. Quem pisa
  perde 15% (jogador) ou 20% (monstro) da vida máxima. Ao passar do lado, o
  jogador pode percebê-las (20% + 5% por ponto de Destreza).
- **Caixas:** ficam no meio das salas (as 8 vizinhas livres, então nunca fecham
  um caminho). Andar contra uma caixa a empurra; se não der, o jogador a quebra.
  Caixa empurrada sobre uma armadilha a desarma. Ogros e o chefe despedaçam as
  caixas encostadas neles.
- **Conteúdo (v1.4):** 70% das caixas escondem um item, guardado em
  `Andar::conteudoDasCaixas[y][x]` (anda junto quando a caixa é empurrada).
  Poção de Vida 35%, arma do andar 25%, Antídoto 12%, Éter 10%, Poção Grande 10%,
  cristal 8%. Quando a caixa quebra, por qualquer motivo, o item cai no chão.
- **Atordoar (v1.4):** empurrar uma caixa contra um monstro a despedaça e deixa o
  monstro parado por `TEMPO_ATORDOADO_MS` (5 s), com estrelinhas na cabeça. Se a
  batalha começar enquanto ele está tonto, ele perde a primeira rodada
  (começa `ADORMECIDO` por 1 rodada) — vale até contra o chefe.
- **NPCs** (`npcs.cpp`): Borin, o mineiro (andar 4), destranca a sala do tesouro.

## História, NPCs e chefe (Etapa 8)

A história aparece depois da criação (`textoDaHistoria`). Três NPCs: Eldra
(andar 1, dá uma poção e dicas), Borin (andar 4, abre a sala do tesouro) e o
espírito guardião Aldric (andar 7, cura vida e PP). O **Senhor das Profundezas**
espera no último andar (13 desde a v1.23), no salão do trono feito à mão (v1.24;
antes ficava no ponto mais distante da entrada), com 2 ogros guarda-costas
(v1.23.1); não dá para fugir dele. Derrotá-lo vence o jogo.

## Pontuação e ranking (Etapa 9)

`calcularPontuacao`: +250 por andar alcançado, +30 por monstro, +20 por item,
−1 a cada 5 passos, −300 por vida perdida e +3000 pela vitória. No fim da
partida, `registrarNoRanking` grava os 10 melhores em `ranking.txt`
(uma linha por partida: `pontos;andar;venceu;nome`).

## Equilíbrio com as etapas 6 a 9

Medido com os robôs de teste: o explorador perde de 5% a 7% da vida por batalha
e chega ao andar 10 na maioria das partidas; quem só desce morre entre os andares
3 e 6. Contra o chefe (nível 24), um jogador de nível 22 vence cerca de 35% das
tentativas — com 3 vidas, a chance total fica perto de 70%.


## Som e música (v1.1)

Não há nenhum arquivo de áudio: tudo é **gerado no código** (`src/grafico/audio.cpp`),
como nos videogames de 8 bits.

- **Ondas:** quadrada (o "bip" clássico), triangular (som macio, usado no baixo)
  e ruído (números aleatórios, usado em pancadas e espinhos).
- **Efeitos:** cada um é uma lista de notas `{frequência, frequência final,
  duração, onda, volume}`. `gerarSom` calcula as amostras (22050 por segundo)
  com um envelope que entra rápido e vai sumindo, e entrega para a raylib.
- **Música:** um sequenciador de duas vozes (melodia + baixo) roda dentro do
  callback de áudio da raylib. Cada música é uma lista de notas MIDI
  (69 = Lá 440 Hz; frequência = 440 x 2^((nota-69)/12)), tocada em loop.
  As 4 melodias foram compostas para o jogo.
- A lógica só chama `tocarSom(SOM_GOLPE)` ou `tocarMusica(MUSICA_CHEFE)` (`som.h`).
  Na versão de terminal essas funções não fazem nada (`console/sem_som.cpp`).
- Tecla `O` (ou a opção na pausa) liga e desliga o som. Sem placa de som, o jogo
  segue mudo.


## Dificuldades (v1.2)

Escolhida na criação do personagem (`src/dificuldade.h/.cpp`). Cada nível é uma
linha de uma tabela; as regras leem `dificuldadeAtual()` em vez de números fixos.

| | Fácil | Médio | Difícil | Impossível (v1.22) |
|---|---|---|---|---|
| Vida dos monstros (v1.23) | −20% (era −15%) | 0% (era +10%) | +5% (era +30%) | +40% |
| Ataque dos monstros (≈ dano, v1.23) | 60% (era 75%) | 75% (era 115%) | 85% (era 125%) | 135% |
| Vida do chefe (fixa, v1.23.1) | 250 | 450 | 500 | 500 |
| Intervalo entre passos dos monstros | 130% (mais lentos) | 110% | 100% | 90% (mais rápidos) |
| Dano das armadilhas | 6% da vida | 10% | 15% | 20% |
| Experiência ganha | 150% | 125% | 100% | 100% |
| Vidas / poções no início | 5 / 6 | 3 / 3 (eram 4 até a v1.7) | 3 / 3 | 1 / 1 |
| Pontuação final | 50% | 100% | 150% | 200% |
| Preços na loja (v1.8) | 75% | 100% | 125% | 150% |
| Campeões (% e máximo por andar) | 6% / 1 | 12% / 2 | 18% / 3 | 25% / 4 |
| Monstros no mínimo (andar 3 em diante, v1.22) | sem regra | seu nível − 2 | seu nível − 2 | seu nível |
| Nível do chefe | seu nível + 1 | + 1 | + 1 | + 3 |

O Impossível começa **trancado**: aparece na criação com um cadeado e só pode ser
escolhido depois de vencer o chefe no Difícil (fica gravado em `opcoes.txt` como
`impossivel=1`).

Medido com os robôs (150 partidas cada):

| | Fácil | Médio | Difícil |
|---|---|---|---|
| Explorador: vida perdida por batalha | ~1% | 2–4% | 5–7% |
| Quem só desce: chega ao andar 10 | 87% | 7% | 0% |
| Chefe vencido (por tentativa, jogador nível 22) | 95% | 74% | 35% |


## Mensagens importantes (v1.3)

Cada mensagem tem um tipo (`TipoMensagem` em `jogo.h`): **normal**, **boa**
(dourado: subir de nível, ponto de atributo, golpe novo, crítico/super eficaz
seu, chave, porta aberta) ou **perigo** (vermelho: status em você, crítico/super
eficaz do inimigo, armadilha, vida baixa, grupo de monstros, chefe, desmaio).

- **Batalha:** `narrar(jogo, b, texto, tipo)`. Nas mensagens boas e de perigo as
  teclas ficam travadas por `TEMPO_DE_LEITURA_MS` (0,9 s): o laço desenha a tela
  e lê as teclas só para jogá-las fora. Assim quem aperta Enter sem parar não
  pula o aviso. A caixa ganha cor, ícone e uma borda que pisca no começo.
- **Mapa:** `adicionarMensagem(jogo, texto, tipo)` guarda o tipo junto no
  histórico; as importantes aparecem também numa faixa no topo do mapa por
  `TEMPO_DA_FAIXA_MS` (3 s). Com menos de 25% de vida, a barra pisca.

## Botão Aleatório (v1.3)

Na criação do personagem, `sortearPersonagem` sorteia nome (de uma lista de 30
nomes), elemento, cor e os 5 pontos de atributo. A dificuldade não é sorteada, e
um nome digitado pelo jogador é mantido.

## Animações (v1.5)

Só a versão gráfica anima; no terminal as funções `animarBatalha` e
`efeitoNoMapa` existem mas não fazem nada. A lógica só avisa **o que aconteceu**
(ex.: "o jogador acertou o rato com Fogo, 9 de dano, crítico") e a parte gráfica
decide como mostrar.

- **`src/grafico/efeitos.cpp`:** partículas (estrelas, chamas, bolhas, folhas,
  pedras, lascas, espinhos), números flutuantes, tremor da tela, clarão, o
  escurecimento ao trocar de tela, o "afundar" do botão clicado e o destaque
  dourado que desliza entre as opções. A posição de cada partícula é calculada
  pelo tempo (`x = x0 + v·t + g·t²/2`), então não depende da velocidade do PC.
- **Batalha (`animarBatalha` em `tela_grafica.cpp`):** entrada dos lutadores,
  bote de quem ataca, partículas do elemento no alvo, alvo piscando com o dano
  subindo (crítico maior, dourado e com tremor), "ERROU" com pulinho, cura com
  brilho verde, desmaio afundando e sumindo, e brilho dourado ao subir de nível.
  Cada animação dura de 0,5 a 0,8 s e não roda no modo automático dos testes.
- **Mapa:** o desenho "persegue" a posição real (`PosicaoSuave`), então o
  jogador e os monstros deslizam entre as casas e a câmera acompanha. Itens
  flutuam, tochas tremulam, e armadilha, caixa quebrada, item pego, monstro
  atordoado e descanso têm efeito próprio (`efeitoNoMapa`).
- **Telas paradas continuam animando:** cada função `desenhar...` registra com
  `definirRedesenho` como se redesenhar; enquanto o jogo espera uma tecla, essa
  função é chamada a cada quadro.

## Textos maiores (v1.6)

As falas, a história, a narração da batalha e as mensagens ficaram maiores. Para
nada sair da caixa, `visual.cpp` ganhou `quebrarLinhas` (quebra a frase nos
espaços conforme a largura real das letras), `textoQuebrado` (desenha já
quebrado) e `textoQueCabe` (numa linha só, diminui a letra se não couber). As
páginas de texto usam a maior letra (até 28) em que todas as linhas cabem.

## Moedas e o comerciante (v1.7)

- **Ganhar moedas** (`loja.cpp`): cada monstro derrotado dá `2 + nível/3` moedas
  (mais 0 a 2 de sorte); cada nível novo dá 5 moedas; e metade das caixas que não
  têm item guarda `5 + 2 × andar` moedas (mais 0 a 5). Dentro da caixa isso é
  guardado como `MOEDAS_NA_CAIXA + quantidade` (`cenario.h`), e só o jogador
  recolhe: se um ogro quebrar a caixa, as moedas se perdem.
- **Garro, o comerciante** (`npcs.cpp`): aparece nos andares 3, 6 e 9
  (`repeteACada = 3` na ficha). Na primeira conversa ele se apresenta; depois,
  andar até ele abre direto a loja.
- **A loja** (`abrirLoja`): poções sempre à venda e 2 itens especiais, só 1 de
  cada (`prepararEstoque`): no andar 3, a arma do elemento do jogador e um escudo
  de madeira; no 6, escudo de ferro e cristal de vida; no 9, espada longa e
  cristal de força. Ele também compra itens da mochila pela metade do preço.
- **Pontos:** cada moeda guardada no fim vale 1 ponto, então existe a escolha
  entre gastar para sobreviver ou guardar para o ranking.
- **Balanceamento (bots, 150 partidas):** quem explora tudo chega ao comerciante
  com ~65, ~170 e ~235 moedas novas (andares 3, 6 e 9); quem só corre para a
  escada junta bem menos (~20 no andar 3). Na v1.7, com poções à vontade na
  loja, o bot que só corre chegava ao andar 10 em ~20% das partidas no Médio:
  fácil demais. A v1.8 corrigiu isso (ver abaixo).

## Lojinha, limite da mochila e chave por andar (v1.8)

- **Lojinha do Garro** (`prepararSalaDaLoja` em `npcs.cpp`): logo depois de
  gerar o mapa, testa cada porta como se fosse parede (a mesma ideia da sala do
  tesouro). A salinha isolada mais perto da chegada (9 a 80 casas, sem escada e
  sem outra porta) vira a loja: `Andar::zonaSegura` marca as casas dela, a parede
  mais longe da porta vira um lampião (tocha) e o comerciante fica no meio. Em
  ~92% dos andares 3, 6 e 9 existe uma salinha assim; nos outros, um tapete 5×5
  em volta dele vira a área protegida.
- **Monstros e a zona segura** (`monstros.cpp`): não nascem nela
  (`povoarAndar`), não pisam nela (`celulaLivre`), não a escolhem como destino e
  não atacam o jogador que está dentro dela (`podeAtacarJogador`).
- **Limite da mochila** (`itens.cpp`): `limiteDoItem` (6 Poções de Vida, 3 de
  cada outra poção, 1 de cada arma/escudo/pergaminho de reserva) e
  `LIMITE_DA_MOCHILA = 12` no total. A chave e os cristais não ocupam espaço.
  Com a mochila cheia, pisar num item abre a troca: o item escolhido fica no
  chão, no mesmo lugar. Presentes de NPC e o item que sai da mão ao equipar
  usam `guardarOuLargar` (se não couber, fica no chão).
- **Chave por andar** (`irParaAndar` em `jogo.cpp`): ao trocar de andar, as
  chaves ficam guardadas em `Andar::chavesGuardadas` e voltam se o jogador
  voltar. Ao pegar a chave, `revelarPortaDoTesouro` marca a porta no mapa e diz
  a direção. O andar 4 não tem chave (o Borin abre a porta).
- **Estoque limitado e novo equilíbrio do Médio:** o Garro traz poucas poções
  por andar (`prepararEstoque` em `loja.cpp`): andares 3 e 6, 1 Poção de Vida,
  1 Antídoto e 1 Éter; andar 9, mais 1 Poção Grande. Os testes mostraram que a
  Poção Grande era o que mais facilitava. Os preços seguem a dificuldade
  (`precosDaLoja`: 75%, 100%, 125%). No Médio, o ataque dos monstros foi de 95%
  para 100% e as poções iniciais de 4 para 3. Resultado (bots, 400 partidas de
  quem só desce e 100 de quem explora, comprando tudo o que pode na loja):

  | | Fácil | Médio | Difícil |
  |---|---|---|---|
  | Quem só desce: chega ao andar 10 | 83% | 9% | 0% |
  | Quem explora: chega ao andar 10 | 86% | 85% | 73% |
  | Chefe vencido (Médio, jogador nível 22) | | 69% | |

## Desenhos dos itens e ícones do painel (v1.9)

- **`src/grafico/itens_sprites.h`:** um desenho 16×16 para cada um dos 26
  itens (frascos de poção, espadas, machado, tridente, chicote, martelo,
  escudos, cristais, pena, pergaminhos com o selo do elemento e a chave), na
  mesma ordem do `enum IdItem`, mais os ícones de moeda, troféu (pontos) e
  estrela (experiência), e os dos atributos: braço flexionado (Força), escudo
  com coração (Constituição), alvo (Destreza), bota com asa (Agilidade) e o "+"
  verde dos pontos livres (`ARTE_DOS_ATRIBUTOS`). Cada letra é uma cor da legenda de `visual.cpp`
  (`pixelCor`); foram criadas letras novas para os itens (`r`, `Q`, `U`, `X`,
  `L`, `N`, `I`, `Z`, `l`, `v`).
- **No mapa** (`tile`): o item aparece com o seu desenho, flutuando; cristais e
  a chave têm um brilho embaixo. Item já visto, fora da visão, fica apagado.
- **Nos menus** (mochila, loja, troca e itens da batalha): `itemNoTexto`
  descobre o item pelo nome da opção e `faixaBotao` desenha o ícone à esquerda.
- **Painel:** estrela com a barra de experiência até o próximo nível (embaixo
  do nível), troféu nos pontos, moeda nas moedas, o desenho de cada atributo
  com o valor e o "+" verde pulsando enquanto houver pontos livres. Os mesmos
  desenhos aparecem na criação do personagem e na ficha (tecla C). `Ui::icone` desenha um
  sprite sem a sombra no chão.

## Salvar e continuar (v1.10)

- **Quando salva** (`src/salvar.cpp`): ao sair pela pausa ("Salvar e ir ao
  menu" / "Salvar e sair"), com Q, ao fechar a janela (até no meio de uma
  batalha: `teclaDoFrame` chama `salvarPartidaEmAndamento` antes de encerrar) e
  sozinho a cada troca de andar (`irParaAndar`).
- **Continuar:** com um save, o menu principal mostra o botão CONTINUAR e o
  resumo (nome, andar, nível e dificuldade, lidos só do cabeçalho do arquivo).
  "Novo jogo" pede confirmação, porque a partida nova substitui a salva.
- **Roguelike:** quando a partida acaba (vitória ou derrota),
  `registrarNoRanking` apaga o save. Não dá para voltar no tempo depois de
  morrer.
- **O arquivo `save.dat`:** binário, gravado campo por campo. Cabeçalho com a
  assinatura "MASMORRA", a versão do formato e o tamanho das estruturas (um save
  de outra versão é recusado com aviso, em vez de ser lido errado); depois a
  semente e o sorteador, os elementos das espécies, só os andares já visitados
  (os outros são gerados de novo pela semente), o jogador (a arma e o escudo
  viram o número do item, pois ponteiros não podem ir para um arquivo), o tempo,
  as estatísticas e o histórico de mensagens; no fim, a assinatura de novo, para
  saber que o arquivo está completo. A gravação vai primeiro para `save.tmp` e
  só depois troca de nome: se o PC desligar no meio, o save anterior continua
  inteiro.
- **Teste:** 40 partidas foram salvas, carregadas e salvas de novo (o arquivo
  sai idêntico, byte a byte); depois as duas cópias jogaram 800 passos com as
  mesmas teclas e terminaram iguais. Arquivo corrompido ou cortado é recusado.

## Temas dos andares (v1.11)

`src/tema.h/.cpp`. A cada 3 andares a masmorra muda de cara e de regra:

| Andares | Tema | Regra |
|---|---|---|
| 1-3 | As minas de Valdoria | como sempre |
| 4-6 | Caverna alagada | **poças** (`POCA`): cada passo nelas vale 2 (jogador e monstros; o morcego voa por cima). Monstros de Água +20% de ataque |
| 7-9 | Profundezas vulcânicas | **lava** (`LAVA`): queima a cada passo (mesmo dano das armadilhas da dificuldade), ilumina em volta e os monstros desviam. Monstros de Fogo +20% |
| 10 | Sala do trono | chão em xadrez, tochas azuis e um tapete da chegada até o chefe |

- **Geração** (`decorarAndar`): roda logo depois do mapa, com semente própria,
  longe das escadas e das portas. Poças pequenas (1 a 6 casas) crescem a partir
  de uma casa sorteada, preferindo as vizinhas com mais água (ficam redondas).
  A lava é feita do mesmo jeito (poças de 1 a 5 casas), mas depois de cada poça
  de lava uma busca em largura (BFS) que trata a lava como parede confere se
  todo o andar continua alcançável **sem pisar na lava**; se não, a poça é
  desfeita. Assim sempre existe outro caminho. Teste com 300 sementes: ~45
  casas de água nos andares 4-6, ~28 de lava nos 7-9, nenhum lugar só
  alcançável pela lava.
- **Visual:** a água e a lava ocupam só parte da casa: a poça é uma mancha de
  borda irregular que se emenda com as poças vizinhas (a lava é igual, em
  laranja, com bolhas amarelas e um brilho de calor em volta). Cores de chão e
  parede por tema, a luz tinge as células com a cor
  dela (vermelho perto da lava, azul nas tochas do trono), ondas na água, lava
  pulsando, gotas pingando na caverna, brasas subindo do vulcão, e o nome do
  tema aparece grande no meio do mapa ao chegar.
- **Equilíbrio (bots):** no Médio, quem só desce chega ao andar 10 em ~6% das
  partidas (era ~9%); quem explora, em ~85%.

## Salas especiais (v1.13)

`src/salas.h/.cpp`. Cada andar de 1 a 9 tem uma surpresa (metade das vezes,
duas, nunca iguais), sorteada com pesos. Os objetos são obstáculos no meio de
uma sala: andar na direção deles usa (`usarEspecial`, chamado em `moverJogador`).

| Surpresa | O que faz |
|---|---|
| Fonte cristalina `{` | vida e PP no máximo, uma vez; depois seca |
| Altar de sangue `\|` | pacto opcional: -5 de vida máxima e +2 de ataque, para sempre |
| Baú dourado `%` | 40% das vezes é um **mímico** (monstro novo, nível 2×andar+1): vencendo, cristal e moedas. Senão: poção grande, éter, pergaminho ou arma/escudo do andar, e moedas |
| Gongo da arena `0` | numa sala com uma porta só (mesma ideia da sala do tesouro). Aceitando, a porta tranca (nem a chave abre) e vêm 3 ondas (2, 2 e 3 monstros do andar). Vencendo: cristal e 20+5×andar moedas. Desmaiar cancela o desafio (dá para tentar de novo) |
| Viajante perdido (Tobias) | NPC: troca 1 Poção de Vida ou 30 moedas por um cristal |

- **Ambiente em volta:** cada surpresa tem um pedaço de chão decorado nas 3x3
  casas em volta dela (não a sala toda): pátio de pedra com musgo e água na
  fonte, círculo de runas com quatro velas no altar, moedas e pedrinhas
  espalhadas em volta do baú, círculo de areia com pedras na arena (fica
  vermelho durante o desafio) e o acampamento do viajante (saco de dormir e
  fogueira). Na versão gráfica é `desenharAmbientes` (tela_grafica.cpp), que
  desenha entre o chão (`tile`) e os objetos (`tileObjetos`); no console, o
  chão das casas vizinhas ganha a cor da surpresa. Para os enfeites não se
  misturarem, duas surpresas (ou uma surpresa e um NPC) ficam a pelo menos 4
  casas de distância (`longeDasOutras`, salas.cpp).
- **Ondas da arena:** `atualizarSalasEspeciais` roda a cada quadro em
  `avancarTempo`: quando os monstros da onda (guardados no `Especial`) caem,
  chama a próxima ou dá o prêmio e abre a porta.
- **Monstros extras:** `criarMonstroExtra` (monstros.cpp) cria o mímico e os
  monstros das ondas, reaproveitando a vaga de um monstro morto se a lista
  estiver cheia. O mímico fica na tabela logo antes do chefe, com frequência 0
  (nunca aparece por sorteio).
- **Save versão 2:** grava os objetos de cada andar. Saves da versão 1 ainda são
  lidos (o chefe, que mudou de posição na tabela, é corrigido ao carregar).
- **Teste:** 300 sementes × 9 andares: ~36% dos andares com fonte, 29% altar,
  37% baú, 19% arena, 25% viajante; nenhum objeto inalcançável, em cima de
  outra coisa ou no andar 10. Mímico simulado: o jogador vence 87-98% das
  vezes, perdendo de 13% a 63% da vida (andar 1 a 9).

## Escudo que bloqueia e descanso pelo nível (v1.14)

- **Golpe Escudo:** tem prioridade 2 (age antes de todos, até do Ataque
  Rápido) e, além de +1 de defesa, **ergue o escudo** até o fim da rodada.
  Cada ataque com dano contra o jogador nessa rodada pode ser bloqueado por
  inteiro (dano 0). A chance vem de `chanceDeBloqueio` (itens.cpp):

  | | Erguido (golpe Escudo) | Sozinho (só equipado) |
  |---|---|---|
  | Sem escudo | 30% | 0% |
  | Escudo de Madeira | 45% | 5% |
  | Escudo de Ferro | 60% | 8% |
  | Escudo de Torre | 75% | 12% |

  Erguer duas rodadas seguidas corta a chance pela metade
  (`escudoNaRodadaAnterior` na `Batalha`), senão daria para intercalar
  bloqueio e ataque e ficar quase imortal. Golpes sem dano (Rosnado, Hipnose)
  não são bloqueados. Na tela, o escudo erguido aparece brilhando na frente do
  herói, e o bloqueio tem animação (o monstro bate e é jogado para trás),
  texto "BLOQUEOU!" e um som de metal (`SOM_BLOQUEIO`).
- **Descanso:** ver "Tempo real e descanso" acima.
- **Equilíbrio:** as duas mudanças deixam o jogo mais fácil, então o ataque dos
  monstros no Médio subiu de 100% para 110%. Bots (800 partidas): quem só desce
  chega ao andar 10 em 7,4% das partidas (era 7,1%); o explorador, em 100%. O
  chefe (jogador nível 22 com escudo de ferro) é vencido em 69% das lutas pelo
  bot que nunca usa o Escudo e em 90% quando ele ergue o escudo com pouca vida:
  usar bem o golpe faz diferença.
- **Como jogar** ficou com 2 páginas: uma linha `QUEBRA_DE_PAGINA` ("---") no
  texto divide a página em `mostrarPagina` (pontuacao.cpp).

## Chefe que acompanha o jogador e segunda fase (v1.15)

Até a v1.14 o chefe era sempre nível 24, mas quem explora os andares chega
nele entre os níveis 25 e 30 (o bot explorador termina no 26-27), e aí a luta
ficava fácil demais (97% de vitórias no nível 26, 99% no 30).

- **Nível do chefe:** no começo de cada batalha, `ajustarNivelDoChefe`
  (monstros.cpp) deixa o chefe com o **nível do jogador + 1**, nunca abaixo de
  `NIVEL_MINIMO_DO_CHEFE` (22). O nível só sobe, e a fração de vida que ele já
  perdeu é mantida (fugir e voltar não cura o chefe).
- **Segunda fase (fúria):** quando a vida do chefe chega à metade,
  `conferirFuriaDoChefe` (batalha.cpp) roda uma vez por batalha: ele acorda, as
  quedas de ataque somem, ganha **+1 de ataque** e não cai mais no sono
  (Pó do Sono e Hipnose param de funcionar nele). Na tela: tela piscando
  vermelha, tremor, "FÚRIA!" e uma aura vermelha com brasas atrás dele até o
  fim da luta (`ANIM_FURIA`, `chefeFurioso` na `Batalha`).
- **Equilíbrio** (300 lutas por linha, espada longa, escudo de ferro, 3 poções
  de vida e 1 grande; pontos de atributo do nível):

  | Nível do jogador | Chefe | Vence (bot que não usa Escudo) | Vence (bot que ergue o escudo com pouca vida) |
  |---|---|---|---|
  | 18 | 22 | 14% | 50% |
  | 20 | 22 | 42% | 70% |
  | 22 | 23 | 51% | 77% |
  | 26 | 27 | 61% | 83% |
  | 30 | 31 | 65% | 86% |

  Explorar mais ainda ajuda (os pontos de atributo e o equipamento continuam
  contando), mas o chefe nunca vira um passeio. E como o jogador tem 3 vidas,
  quem perde tem outras chances.

## Dicas e Opções (v1.16)

- **Dicas** (`src/dicas.h/.cpp`): 20 dicas, cada uma ligada a uma situação.
  17 são do mapa (começo da partida, vida baixa, primeiro item, mochila cheia,
  pontos de atributo, caixa, chave, armadilha, poça, lava, cada surpresa, loja
  e o andar do chefe) e 3 da batalha (primeira batalha, Escudo contra um grupo
  ou com vida baixa, primeiro status ruim).
  - `proximaDica` olha a situação e devolve a primeira dica pendente que vale
    agora; `verificarDicasDoMapa` é chamada em `avancarTempo` e mostra no
    máximo uma por quadro.
  - No mapa, `mostrarDica` abre uma caixa no meio da tela que **espera uma
    tecla**. Nos primeiros 0,7 s as teclas são ignoradas (quem estava andando
    com a tecla apertada não fecha a dica sem ler). Na batalha, a dica aparece
    na caixa de texto, como mensagem em destaque.
  - Cada dica aparece **uma vez só**: as já vistas ficam em `opcoes.txt`, então
    não se repetem nas partidas seguintes. Os testes automáticos
    (`modoAutomatico`) não mostram nem marcam dicas.
  - Teste com o bot explorador (100 partidas): as dicas do mapa aparecem nos
    andares esperados (caixa, chave e mochila no 1, poças no 4, lava no 7,
    chefe no 10; fonte, altar e baú em ~90% das partidas, arena em 40%).
- **Opções** (`src/opcoes.h/.cpp`): volume da música e dos efeitos (0 a 100%),
  tela cheia (também com F11, em qualquer tela), animações normais ou rápidas
  (as animações da batalha levam metade do tempo e a trava das mensagens
  importantes cai de 0,9 s para 0,54 s, `tempoDeLeituraMs`), dicas ligadas ou
  desligadas e "Rever as dicas". Na versão gráfica, a tela fica no menu
  principal e na pausa (Esc), com setas para ajustar e mouse. No terminal, só
  existem as opções das dicas e da batalha automática (no menu principal).
- **opcoes.txt**: texto simples, uma opção por linha (`musica=8`), lido no
  começo do `main` (antes de abrir a janela, para ela já abrir em tela cheia).
  Linhas desconhecidas são ignoradas e valores errados voltam ao padrão, então
  um arquivo de outra versão ou editado à mão não quebra o jogo (testado).
  Está no `.gitignore`, como o `ranking.txt` e o `save.dat`.
- **Tela cheia** usa o modo "sem bordas" da raylib (`ToggleBorderlessWindowed`):
  ocupa o monitor sem trocar a resolução dele.

## Monstros novos, campeões, itens de suporte e modo furtivo (v1.17)

- **Campeões (elite)** — `tornarCampeao` (monstros.cpp). Depois de povoar o
  andar (do 2 em diante), cada monstro tem uma chance de nascer campeão, até
  um máximo por andar: Fácil 6% (máx. 1), Médio 12% (máx. 2), Difícil 18%
  (máx. 3) (`chanceDeCampeao` e `maximoDeCampeoes` em dificuldade.cpp). O
  campeão ganha +2 níveis e +50% de vida (`vidaMaximaDoMonstro`), aparece com
  aura dourada e coroa (mapa e batalha; fundo dourado no console) e vale o
  dobro de experiência e o triplo de moedas. Metade das vezes deixa Poção
  Grande, Éter, Bomba de Fumaça ou um cristal (`premioDoCampeao`, jogo.cpp).
- **Gnomo vigia** (`VIGIA`, andares 3–8) — `agirComoVigia` e `tocarCorneta`
  (monstros.cpp). Ao perceber o jogador, sopra a corneta e foge para o ponto
  do andar mais longe dele. Quando o jogador o encontra de novo, sopra outra
  vez e fica parado esperando a luta (vale o dobro de moedas). Pego dormindo
  (ou de surpresa) não toca nada.
  - **Quem ouve** (`casasQueOuvemACorneta`): o mapa é dividido em regiões que
    ficam entre portas (flood fill sem atravessar portas). Ouvem a região do
    gnomo e as ligadas a ela por uma porta; se uma vizinha for um corredor
    (região sem nenhuma casa com os 8 vizinhos livres), o som atravessa mais
    uma porta. Os monstros que ouvem seguem até o jogador por 25 turnos, mesmo
    sem vê-lo (`turnosSemVerJogador` negativo).
  - Teste (1381 gnomos, 300 sementes, andares 3–8): cada corneta chama em
    média 2,5 monstros (de 7,4 no andar; no máximo 10) e alcança 34% do andar.
- **Sombra** (`SOMBRIO`, andares 5–10) — só aparece a até 2 casas do jogador
  ou numa casa iluminada por tocha ou lava (`monstroAVista`, com
  `Jogo::luzDeTocha` calculado em `atualizarVisao`). De longe, na versão
  gráfica, às vezes surge um leve tremular. Na batalha tem +20 de esquiva.
- **Itens de suporte** (categoria `SUPORTE`, no fim da lista de itens):
  - Mochila de Couro: 16 itens e +1 no limite de cada tipo (`limiteDaMochila`,
    `limiteDoItem(j, tipo)`). Lanterna: +2 no raio de luz
    (`raioDaLuzDoJogador`). As duas valem na hora e para a partida toda
    (`ganharItemPermanente`); uma repetida vira moedas.
  - Bomba de Fumaça (máx. 2): na batalha, fuga garantida; os monstros ficam
    tontos 4 s. Não funciona contra o chefe nem na arena.
  - Pergaminho do Mapa (máx. 2): revela o andar (`revelarOAndar`).
  - Onde achar: sala do tesouro (3º prêmio), baú dourado, caixas (bomba e
    pergaminho), chão (bomba e pergaminho) e o Garro (bombas, pergaminhos e a
    mochila ou a lanterna que o jogador ainda não tiver: `Npc::estoqueExtra`).
- **Modo furtivo** — Shift segurado (versão gráfica, `shiftSegurado`) ou a
  tecla F (`Jogo::furtivoLigado`). Cada passo leva 1,5× o tempo; os monstros
  percebem o jogador a 7 casas em vez de 14; os que dormem só acordam se ele
  estiver a até 2 casas (10% de chance por vez). Encostar furtivo num monstro
  que está vagando (não percebeu o jogador) é um **ataque surpresa**: ele
  perde a 1ª rodada (`Jogo::ataqueSurpresa`, em `batalhar`).
- **Save versão 3** — os campos novos ficaram no fim das structs (`Monstro`,
  `Npc`, `Jogador`); saves das versões 1 e 2 são lidos em structs antigas e
  copiados (`MonstroAntigo`, `NpcAntigo`, salvar.cpp), e as espécies são
  renumeradas (o gnomo e a sombra entraram antes do mímico). Testado com saves
  reais das versões 1 e 2.
- **Equilíbrio** — o ataque dos monstros no Médio subiu de 110% para 115%.
  Bots (800 partidas, Médio): quem só desce chega ao andar 10 em 4,8% das
  partidas (meta ~5%); usando o modo furtivo, 6,6%. O explorador chega em
  100%. Chefe (bot sem Escudo): 48% no nível 22, 58% no 26, 59% no 30.
  Fácil: 93%; Difícil: 0% (bot que só desce).
- **Dicas novas**: modo furtivo (ao ver um monstro distraído), campeão,
  gnomo vigia e sombra.

## Tela de exploração em tela cheia e bestiário (v1.18)

- **Mapa na tela toda** (`mapa()` em tela_grafica.cpp): tudo é desenhado em
  "pixels do mundo" (a casa x fica em x * 24) e uma câmera com zoom
  (`Ui::comecarZoom`, visual.cpp) aumenta e posiciona. O herói fica sempre no
  meio da tela (`eixoDaCamera`), então nunca fica embaixo dos cartões.
- **Zoom**: Longe (1×), Médio (1,5×, o padrão) e Perto (2×). Muda em Opções,
  na roda do mouse e nas teclas `+` e `-` (`mudarZoomDoMapa`), fica gravado
  em `opcoes.txt` (`zoom=`) e a câmera passa de um zoom para o outro devagar
  (`zoomDoMapa`). No terminal não existe zoom.
- **Cartões** (`hud`): só o essencial fica na tela.
  - Canto de cima à esquerda: herói (nome, nível, elemento, vida, XP e as
    vidas em corações; a borda pisca com vida baixa) e um aviso de pontos
    livres.
  - Logo abaixo: o monstro à vista mais perto (`monstroMaisPerto`), com nível,
    elemento e contra o que ele é fraco. Some quando não há monstro à vista.
  - Canto de cima à direita: andar, tema, moedas e pontos.
  - Canto de baixo à esquerda: as 3 últimas mensagens, que somem sozinhas
    depois de 7 s (`mensagensQueSomem`; o histórico completo continua no M).
  - Canto de baixo à direita: botões I, C, Z, E, ? e M (clique ou tecla).
  - **Tab segurado**: o painel completo de antes (`painelCompleto`), com
    tempo, passos, monstros, itens, mochila e atributos.
- **Bestiário** (`src/bestiario.h/.cpp`): o "álbum" dos monstros, que vale
  para todas as partidas. Para cada espécie guarda se já foi vista, quantas
  foram vencidas, quantos campeões, os golpes já vistos e os elementos com
  que ela já apareceu.
  - Quem registra: `atualizarVisao` (monstro à vista), `batalhar` (todos os
    da batalha), `usarGolpe` (golpe de monstro) e `conferirDesmaios`
    (vitória).
  - O que aparece: antes de ver, só a silhueta e "???" (com os andares onde
    aparece). Depois de ver: desenho, descrição e elementos. Depois de vencer
    um: os atributos-base. Cada golpe aparece quando o monstro o usa.
  - No jogo (tecla E), a ficha também mostra o elemento da espécie **nesta
    partida** e contra o que ela é fraca, mas só se ela já apareceu nesta
    partida (`Jogo::especiesVistasNaPartida`, que vai no save).
  - Aba **Personagens**: o aventureiro e as 5 pessoas da masmorra (antes era
    a página "Personagens" do menu, que o bestiário substituiu).
  - **bestiario.txt**: uma linha por espécie, pelo nome
    (`rato|visto=1|derrotados=12|campeoes=0|golpes=10,11|elementos=0,3`).
    Linhas estranhas são ignoradas (testado com arquivo estragado). Só é
    gravado depois de `carregarBestiario()`, que os dois `main.cpp` chamam:
    os bots e os testes automáticos nunca gravam. Está no `.gitignore`.
  - **Zerar bestiário** em Opções (pede confirmação: o primeiro Enter só
    pergunta).
  - No terminal: "Bestiário" no menu e tecla E, com a lista das espécies e a
    ficha de cada uma (Enter).
- **Save versão 4**: grava `especiesVistasNaPartida` no fim. Saves das
  versões 1, 2 e 3 continuam sendo lidos (testado com saves reais).

## O jogo como um programa de verdade (v1.19)

- **Ícone**: o baú mímico. No Windows, `src/grafico/icone.rc` coloca
  `masmorra.ico` dentro do `.exe` (o `compilar_windows.bat` usa o `windres`; o
  CMake faz o mesmo sozinho). O nome do recurso é `GLFW_ICON`, que a raylib
  também usa na janela. Em todos os sistemas, `Ui::aplicarIconeDaJanela`
  (visual.cpp) desenha o mesmo ícone a partir do sprite e o coloca na janela
  (`SetWindowIcon`), então ele aparece na barra de tarefas também no Linux.
- **Arquivos ao lado do jogo**: `irParaAPastaDoPrograma` (terminal.h), chamada
  no começo dos dois `main.cpp`, muda a pasta de trabalho para a pasta do
  executável (gráfico: `ChangeDirectory(GetApplicationDirectory())`; terminal:
  `GetModuleFileName` no Windows, `/proc/self/exe` no Linux,
  `_NSGetExecutablePath` no Mac). Assim o save, as opções, o ranking e o
  bestiário são sempre os mesmos, abrindo pelo `.exe`, por um atalho ou pelo
  terminal em outra pasta.
- **compilar_windows.bat**: o `masmorra.exe` agora sai na pasta principal
  (antes ficava em `build\`), e na primeira vez é criado um atalho "Masmorra"
  na Área de Trabalho (`build\atalho.ok` marca que já foi criado).

## Falas, vozes e cenas (v1.20)

- **Balões de fala** (`mostrarFala` e `conversar`, tela_grafica.cpp): a fala
  aparece num balão em cima de quem fala, com retrato e nome, letra por letra
  (`letrasReveladas`: depois de . ! ? a voz respira um pouco). Enter mostra o
  resto; com tudo à mostra, passa para o próximo balão; Esc pula a conversa.
  - Três tipos de trecho: a pessoa (balão de papel), o herói respondendo (balão
    azulado, linhas com `> ` na frente) e a narração (caixa escura no alto).
  - Velocidade do texto em Opções: lenta, normal, rápida ou na hora.
- **Falas novas** (`conversarComNpc`, npcs.cpp): cada pessoa se apresenta e
  conta um pouco da história antes de ajudar. As pessoas se conhecem
  (`conversouCom`): Eldra manda você procurar o Borin, o Borin pergunta dela,
  Aldric (o espírito guardião, que agora tem nome) sabe de quem você
  encontrou. Na segunda conversa, uma frase curta (`umaDelas`, escolhida pelos
  passos dados, sem usar o sorteio do jogo).
- **Vozes** (`tocarVoz`, audio.cpp): cada letra toca um "bip" na voz de quem
  fala. São 20 vozes geradas no código (narrador, herói, as 5 pessoas, as 12
  espécies e o chefe), cada uma com o seu tom, onda, vibrato, tremido, ruído
  (voz rouca), segunda onda desafinada (voz grossa) e eco. Cada voz tem 3
  cópias (`LoadSoundAlias`), para um eco não ser cortado pelo próximo bip.
- **Gritos dos monstros** (`atualizarGritos`): quando um monstro à vista passa
  a caçar o jogador, aparece um balãozinho com um grito na voz dele ("Hehehe!",
  "GRUAAAR!"...). No bestiário, a espécie escolhida também "fala" o grito.
- **Cena do gnomo vigia** (`cenaDaCorneta`, chamada por `tocarCorneta` em
  monstros.cpp quando o gnomo está à vista): o jogo congela, entram faixas de
  cinema e a câmera vai até ele (`cameraDaCena`), "!", corneta, "!" nos
  monstros que ouviram, risada (`SOM_RISADA_GNOMO`) e a fala. A 1a vez ele
  foge; a 2a ("Agora você não escapa!"), fica.
- **Cena do chefe** (`cenaDoChefe`): quando o chefe aparece na sua visão
  (`conferirEncontroComOChefe`, jogo.cpp), a música para, a câmera desce
  devagar até ele, as luzes se apagam, os olhos acendem, ele cresce e ruge
  (`SOM_RUGIDO`), fala num balão vermelho e a tela racha: começa a batalha
  (ele não espera você chegar perto). Depois de perder para ele, o reencontro
  tem uma cena curta. `Jogo::encontrosComOChefe` vai no save (versão 5).
- **Falas do chefe na batalha** (`falaDoChefeNaBatalha`): na fúria e ao cair.
- **Final** (`mostrarFinal` e `textoDoFinal`): depois de vencer, uma história
  como a do começo, com cinco cenas (o chefe vira fumaça, a luz de Aldric se
  apaga, as portas se abrem, quem esperava por você e o nascer do sol). Quem
  aparece na saída depende de quem você encontrou (e o Tobias, só se você
  ajudou).
- Os bots (`modoAutomatico`) não veem nenhuma cena nem balão. No terminal, as
  falas, as falas do chefe e o final aparecem como texto.

## Sons novos: músicas das cenas, ambientes, efeitos e passos (v1.21)

Tudo continua gerado no código, sem nenhum arquivo de áudio.

- **Músicas (8 bits)**: oito novas, em `comporMusicas` (audio.cpp): a
  história do começo, um tema para cada pessoa (tocam durante a conversa; o do
  Garro também dentro da loja), o coração batendo na cena do chefe e o final.
  - Cada música pode ter o seu timbre de melodia (`Faixa::ondaDaMelodia`:
    quadrada, triangular ou senoide), percussão (`Faixa::percussao`: a
    picareta do Borin e o coração do chefe) e eco (`Faixa::eco`, no tema do
    Aldric).
  - Trocar de música agora tem **fade**: a atual some em 1/4 de segundo e a
    nova entra (`gerarMusica`).
- **"Instrumentos"** (`src/grafico/sintese.cpp`): ruído filtrado (vento, água,
  fogo), corda dedilhada (harpa, pelo algoritmo de Karplus-Strong), sino
  (síntese FM: uma onda modulando a outra) e reverb (eco de caverna, pelo
  método de Schroeder).
- **Ambiente** (um segundo fluxo de áudio, `gerarAmbiente`, com volume próprio
  em Opções > Ambiente):
  - um loop de 10 s para cada tema de andar (minas: vento e tochas; caverna:
    gotas; vulcão: lava borbulhando; trono: zumbido grave e um sino), trocando
    com fade; some durante as batalhas;
  - a fonte e o altar soam mais alto quanto mais perto (`volumeDasSalas`).
- **Passos** (`sonsDoMapa`, tela_grafica.cpp, e `tocarPasso`):
  - o herói: pedra, água, tapete (loja e sala do trono) ou quase mudo no modo
    furtivo;
  - cada espécie tem o seu passo; são ouvidos até 8 casas, **até através das
    paredes** (mais baixos quando o monstro não está à vista), sem limite de
    quantos ao mesmo tempo. Cada passo sai num tom um pouco diferente e com um
    atraso de até 40 ms (passos juntos saem desencontrados), e muitos juntos
    ficam um pouco mais baixos para a soma não distorcer. A sombra não faz
    barulho; o ogro e o chefe fazem a tela tremer quando estão perto.
  - Só a parte gráfica olha os passos (a lógica não muda; os bots não ouvem).
- **Efeitos novos**: moedas, cristal, equipar arma e escudo, Éter, Antídoto,
  Bomba de Fumaça, Pergaminho do Mapa, Mochila de Couro e Lanterna, largar
  item, envenenar (e o dano do veneno), adormecer, paralisar, fugir (e não
  conseguir), modo furtivo, entrar na água, lava, ponto na ficha, dica,
  mímico, altar e gongo da arena.


## Monstros que acompanham o jogador e o modo Impossível (v1.22)

- **O problema**: o nível dos monstros vinha só do andar (`2 × andar ± 1`).
  Quem explora tudo sobe de nível rápido e chega ao andar 9 uns 7 níveis acima
  dos monstros: eles davam 2 ou 4 de dano e o jogo ficava fácil demais.
- **`acompanharJogador`** (monstros.cpp): do andar 3 em diante, nenhum monstro
  vivo fica mais que a `folgaDeNivel` da dificuldade abaixo do nível do jogador
  (os campeões, 2 níveis a mais). A vida sobe na mesma proporção (um monstro
  ferido continua ferido). Não mexe no chefe, que tem a regra dele. É chamada ao
  chegar no andar, ao subir de nível e antes de cada batalha.
  - Fácil: sem regra. Médio e Difícil: no máximo 2 níveis abaixo. Impossível:
    nunca abaixo (folga 0).
  - Os andares 1 e 2 ficam de fora: são de aprendizado, e com a regra lá o
    Impossível era perdido quase sempre logo no começo.
- **Chefe**: `ajustarNivelDoChefe` usa `nivelExtraDoChefe` (seu nível + 1, ou
  + 3 no Impossível).
- **Esquiva**: Agilidade dá 1% por ponto, no máximo 25% (era 2%, até 40%).
- **Espada Longa**: o ataque estava +3, mas a descrição dizia +6. Agora é +6.
- **Impossível**: 4ª dificuldade, em roxo. Trancada até vencer o Difícil
  (`dificuldadeLiberada`, `Opcoes::impossivelLiberado`). Na criação aparece com
  um cadeado e "Começar aventura" não aceita enquanto estiver trancada.
- **Sons novos** (instrumentos): **espinhos** (três lâminas de metal saltando e
  uma pancada), quando você pisa na armadilha ou vê um monstro pisando; e
  **ponto de atributo** (harpa subindo e um brilho de sino), quando a batalha
  termina e você ganhou um ponto.
- **Medido com os robôs** (300 partidas do explorador com Força e Agilidade,
  comprando na loja):

  | | Fácil | Médio | Difícil | Impossível |
  |---|---|---|---|---|
  | Explorador: chega ao andar 10 | 100% | 38% | 8% | 0% |
  | Explorador: andar médio onde termina | 10 | 8,3 | 6,6 | 2,9 (o melhor chegou ao 7) |

  Antes desta versão o explorador chegava ao andar 10 em 97% (Médio) e 63%
  (Difícil). Os robôs jogam pior que uma pessoa (não fogem nem escolhem as
  lutas), então numa partida de verdade dá para ir mais longe.

## 13 andares, cripta, elementos novos, golpes e animações (v1.23)

**Masmorra com 13 andares** (`NUM_ANDARES`): minas (1-3), caverna alagada (4-6),
**cripta** (7-9, nova), vulcão (10-12) e o salão do chefe (13).

- **A cripta** (`TEMA_CRIPTA`, tema.cpp e tela_grafica.cpp): chão de lajes 2x2
  com rachaduras, ossos e crânios; nichos com crânio nas paredes; teias nos
  cantos; névoa rasteira (manchas claras que andam devagar, calculadas por senos
  em cada quarto de casa); velas verdes (`TOCHA` desenhada como velas, e mais
  velas colocadas em `decorarAndar`); **lápides** (`TUMULO`), que não deixam
  passar mas não tapam a visão e nunca fecham um caminho (mesmo teste da lava);
  e um som de ambiente próprio (vento frio, sussurros, corrente e uma gota).
- O Garro aparece nos andares 3, 6, 9 e 12 (no 12 vende Escudo de Torre e
  Cristal de Vida); o Aldric desceu para o andar 10; as falas e textos que
  falavam do andar 10 passaram para o 13. O raio de luz cai 1 a cada 3 andares.
- **Save versão 6**: 13 andares, 9 itens novos, 24 espécies e as espécies já
  enfrentadas. Saves antigos continuam abrindo: dos andares 7 em diante nada é
  aproveitado (eram vulcão e trono) e quem estava lá volta para o começo do
  andar 7 (`voltarAoComecoDoAndar`).

**4 monstros novos** (antes do mímico na tabela; os números do mímico e do
chefe mudaram e o save antigo é convertido):

| | Andares | O que faz |
|---|---|---|
| Aranha | 2-6 | `TECE_TEIA`: deixa teias (`TEIA`) por onde anda (30% por passo, até 18 por andar) e já nasce com algumas. Quem pisa fica preso 0,9 s. Na batalha, **Teia** faz perder a vez. |
| Fungo | 4-6 | `DISFARCADO`: nasce parado e desenhado como um dos cogumelos de enfeite da caverna; só acorda com o jogador a 2 casas. **Esporos** dão sono. Não aparece no cartão do monstro nem no bestiário enquanto está disfarçado. |
| Esqueleto | 7-9 | Sempre em dupla. `REMONTA`: derrotado, se monta de novo uma vez com 1/3 da vida (`Monstro::cornetas` = 1), a não ser que o último dano tenha sido de Fogo, Pedra ou Luz (`Batalha::ultimoElemento`). |
| Salamandra | 10-12 | Rápida e `ANDA_NA_LAVA` (pode pisar na lava). Brasa e Labareda podem queimar. |

A naga passou para 8-12, o ogro para 9-13, a sombra para 7-12 e o morcego para 6-12.

**4 elementos novos: Gelo, Raio, Trevas e Luz** (sempre no fim das listas,
porque o save guarda números). Tabela 10x10 (`TABELA_DE_EFICACIA`):

| Golpe de | Causa o dobro em | Causa metade em |
|---|---|---|
| Normal | (ninguém) | (ninguém) |
| Fogo | Planta, Gelo, Trevas | Fogo, Água, Pedra |
| Água | Fogo, Pedra | Água, Planta, Gelo |
| Planta | Água, Pedra | Fogo, Planta, Veneno |
| Veneno | Luz | Veneno, Pedra |
| Pedra | Fogo, Veneno, Raio | Planta |
| Gelo | Água, Pedra | Fogo, Gelo |
| Raio | Água, Gelo | Planta, Raio |
| Trevas | Normal, Luz | Trevas |
| Luz | Trevas | Luz |

- O bônus do golpe do próprio elemento caiu de 50% para **30%**
  (`BONUS_DO_PROPRIO_ELEMENTO`).
- O elemento de cada espécie continua sorteado a cada partida, mas 7 em 10
  vezes sai um elemento do tema dela (`sortearElementosDasEspecies`). O chefe
  é sempre de Trevas, e o golpe dele (Golpe Sombrio) também.
- O elemento **não aparece mais no mapa** (nem a bolinha, nem o cartão do
  monstro, nem a cor da letra no console): só na batalha. O bestiário mostra o
  elemento da partida só depois de lutar com a espécie
  (`Jogo::especiesEnfrentadasNaPartida`).
- A tela de criação resume o elemento escolhido (`resumoDoElemento`).

**Golpes** (batalha.h): cada elemento tem a sua linha (níveis 12, 24 e 30) e
todos aprendem Grito de Guerra (9), Golpe Duplo (18) e Foco (27)
(`golpesDoNivel`):

| Elemento | Nv 1 | Nv 12 | Nv 24 | Nv 30 |
|---|---|---|---|---|
| Normal | Golpe Forte | Investida | Fúria (3 golpes) | Golpe Final |
| Fogo | Tocha | Labareda | Muralha de Fogo ★ | Inferno |
| Água | Jato d'Água | Bolha Curativa | Onda ★ | Maremoto |
| Planta | Chicote de Vinha | Folha Navalha | Tempestade de Folhas ★ | Semente Sanguessuga |
| Veneno | Lâmina Venenosa | Nuvem Tóxica ★ | Ácido Corrosivo | Peste |
| Pedra | Pedrada | Muralha de Pedra | Terremoto ★ | Avalanche |
| Gelo | Rajada de Gelo | Armadura de Gelo | Nevasca ★ | Zero Absoluto |
| Raio | Choque | Passo do Raio (prioridade) | Trovão | Tempestade ★ |
| Trevas | Garra das Trevas | Pavor | Pulso das Trevas | Eclipse |
| Luz | Raio de Luz | Cura de Luz | Clarão ★ | Julgamento |

★ = em área (`Golpe::area`): o golpe do jogador acerta cada inimigo na luta.

- **Estados novos** (`Status`): **queimado** (perde 1/16 por rodada e o ataque
  cai para 3/4), **congelado** (perde 0 a 1 vez; golpe de Fogo derrete na hora),
  **ofuscado** (−15 na chance de acertar), **atordoado** e **preso** (perdem a
  próxima vez). Cada elemento é imune ao "seu" estado. Semente Sanguessuga tira
  1/8 por rodada e cura o jogador. O Antídoto cura tudo.
- Golpes que antes não deixavam efeito agora deixam: Tocha e Brasa queimam,
  Pedrada e Esmagar atordoam, Chicote de Vinha prende.
- **Armas**: Lança de Gelo, Martelo do Trovão, Foice das Trevas e Cetro de Luz,
  e as 9 armas de elemento ganharam um efeito extra (`efeitoDaArma`): 10% de
  queimar, baixar a defesa, envenenar, atordoar, congelar, paralisar ou
  ofuscar; o Chicote de Espinhos cura 5% a cada golpe de Planta e a Foice suga
  10% do dano. **Pergaminhos**: um por elemento.
- **Animações** (`grafico/golpes_visuais.cpp`): cada golpe tem uma forma
  (`formaDoGolpe`): impacto, corte, mordida, projétil, coluna, feixe, chicote,
  nuvem, relâmpago, grito ou espiral, com o seu tempo e o momento em que acerta.
  Os estados ficam desenhados no lutador (chamas, bloco de gelo, estrelas,
  teia, brotinho da semente). Sons novos para cada estado e para o esqueleto.
- O bestiário passou a ter 5 colunas (17 espécies) e `golpesVistos` virou um
  `std::bitset<128>` (agora são mais de 64 golpes).

**Equilíbrio** (robôs exploradores com Força e Agilidade, comprando na loja;
"chega ao 13" = chega ao último andar):

| | Fácil | Médio | Difícil | Impossível |
|---|---|---|---|---|
| Chega ao andar 13 (média dos 10 elementos) | 100% | 31% | 10% | 0% |
| Andar médio onde termina | 13 | 10,4 | 9,2 | 2,7 |
| Pior e melhor elemento (Médio) | | Gelo 21%, Pedra 42% | Gelo 1%, Veneno 18% | |

Para chegar nisso: os monstros novos e os estados deixaram as lutas mais
duras e a masmorra ficou 30% mais longa, então o ataque e a vida dos monstros
no Fácil, Médio e Difícil caíram (ver a tabela das dificuldades); a regra dos
"2 níveis abaixo" continua. A tabela de elementos e os temas foram ajustados
até nenhum elemento ficar mais de ~11 pontos longe da média no Médio (antes
Veneno chegava ao fim em 49% e Planta em 1%).

## Batalha automática, escadas, golpe novo e o chefe mais difícil (v1.23.1)

Mudanças pedidas depois de um amigo jogar a v1.23.

- **Bug do golpe novo**: a batalha usa uma cópia dos golpes do jogador
  (`b.jogador`, montada em `montarLutadorDoJogador`). Ao subir de nível no meio
  da luta, o golpe novo ia só para `jogo.jogador`: o menu (que desenha a lista
  de verdade) mostrava o golpe novo, mas saía o antigo daquele espaço.
  `copiarGolpesParaALuta` atualiza a cópia sempre que um golpe é aprendido ou
  trocado.
- **Batalha automática** (Opções > Batalha, ligada por padrão; `batalha_auto=`
  no `opcoes.txt`): as frases comuns passam sozinhas depois de
  `tempoDaFrase` (650 ms + 22 ms por letra na velocidade normal do texto; mais
  devagar na lenta, mais rápido na rápida e com as animações rápidas). Qualquer
  tecla adianta, e uma barrinha mostra quanto falta. Continuam esperando o Enter:
  os menus, as dicas, a vida baixa, subir de nível, aprender golpe, desmaiar e a
  última frase da luta (a experiência do último inimigo). `narrar` ganhou o
  parâmetro `esperaEnter`, e `Batalha::passaSozinhoEm` diz o que a tela mostra
  (> 0: passa sozinha; −1: "ENTER para continuar"; 0: animação, nada a apertar).
- **Escadas diferentes**: a de descer (o caminho) é um buraco escuro com
  degraus que somem para baixo, borda dourada, luz quente pulsando e uma seta
  para baixo; a de subir tem degraus de pedra cinza que clareiam para cima e
  uma seta apagada. No andar 1 a de subir aparece com grades e cadeado (está
  selada). No console, `>` é dourado e `<` é cinza.
- **O chefe nunca luta sozinho**: `colocarGuardasDoChefe` põe 2 ogros
  (`Monstro::guarda`) dormindo nas casas livres mais perto dele. Os guardas
  dormem e acordam junto com o chefe e não se afastam mais de 2 casas dele
  (`agirComoGuarda`). Em `juntarParticipantes`, se a luta começa com o chefe
  ou um guarda, entram os três, estejam onde estiverem; guardas dormindo
  começam a luta dormindo (acordam em 2 ou 3 rodadas). Eles ficam
  `FOLGA_DOS_GUARDAS` (4) níveis abaixo dos outros monstros.
- **Vida fixa do chefe** (`Dificuldade::vidaDoChefe`): 250 no Fácil, 450 no
  Médio, 500 no Difícil e no Impossível. Pela fórmula dos monstros, ele tinha
  só ~140 de vida no nível 40, e um golpe forte (crítico e super eficaz)
  acabava com a luta final. O ataque não mudou e continua acompanhando o nível
  do jogador (`ajustarNivelDoChefe`); a fúria continua na metade da vida.
  Quantos golpes são precisos (nível 40, metade dos pontos em Força, arma do
  elemento, contando erros, críticos e os PP que acabam):

| Vida do chefe | Fogo e Luz (o dobro no chefe) | Os outros 7 | Trevas (metade) |
|---|---|---|---|
| ~140 (fórmula, até a v1.23) | 2 | 3 a 4 | 6 |
| 250 (Fácil) | 3 | 6 a 7 | 12 |
| 450 (Médio) | 5 | 11 a 12 | 23 |
| 500 (Difícil e Impossível) | 5 a 6 | 12 a 13 | 25 |

- **Equilíbrio**: lutas finais simuladas (300 por elemento): jogador nível 40
  com a vida cheia, 3 poções de vida, 2 grandes e 1 éter, contra o chefe e os
  2 ogros dormindo. O robô escolhe o golpe de maior dano, mas não usa Grito de
  Guerra nem Foco e não derruba os ogros primeiro, então um jogador de verdade
  vai melhor. Os elementos ficam bem diferentes de propósito (o chefe é de
  Trevas, que causa o dobro em Normal).

| | Fácil | Médio | Difícil | Impossível |
|---|---|---|---|---|
| Vence (até a v1.23: chefe sozinho, vida pela fórmula) | 99% | 95% | 93% | 52% |
| Rodadas até vencer (v1.23) | 3 | 4 | 4 | 6 |
| Vence (v1.23.1: com os ogros e vida fixa) | 71% | 37% | 24% | 3% |
| Rodadas até vencer (v1.23.1) | 10 | 16 | 17 | 10 |
| Melhor e pior elemento no Médio (v1.23.1) | | Pedra 64%, Normal 0% | | |

- **Save versão 7**: `guarda` ocupa um espaço que já sobrava na struct
  `Monstro` (depois de `campeao`), então o tamanho não muda. Nos saves antigos
  esse espaço pode ter lixo: é zerado ao carregar, e se o andar 13 já existia,
  os guarda-costas aparecem ao lado do chefe e ele passa para a vida fixa com
  a mesma proporção que tinha (cheio continua cheio).

## Mini-chefes e salas feitas à mão (v1.24)

**Quatro mini-chefes obrigatórios**, um por tema, cada um com 2 ajudantes. A
escada de descer do andar fica dentro da sala deles, atrás deles:

| Andar | Mini-chefe | Elemento | Ajudantes | O que faz na luta |
|---|---|---|---|---|
| 3 | Rei Goblin | Pedra | 2 goblins | Com metade da vida, sopra o apito e chama mais um guarda |
| 6 | Rainha Aranha | Veneno | 2 aranhas | A cada 3 rodadas, desce um filhote pela teia (até 3) |
| 9 | Necromante | Trevas | 2 esqueletos | Enquanto ele está de pé, o esqueleto que cai se levanta inteiro 2 rodadas depois (até 3 vezes) |
| 12 | Golem de Magma | Pedra, depois Fogo | 2 salamandras | Com metade da vida, a casca de pedra quebra: vira de Fogo, dobra a velocidade, ganha ataque e perde 30% da defesa |

- As espécies novas ficam **no fim da tabela de monstros** (os números das
  antigas e os saves não mudam), com a marca `MINI_CHEFE`. Nunca aparecem por
  sorteio, o elemento é sempre o "de fábrica" e o desenho está em
  `grafico/chefes_sprites.h`. No bestiário, os chefes ganharam uma aba própria
  (MONSTROS, CHEFES e PERSONAGENS).
- **As salas** (`sala_do_chefe.cpp`) são desenhadas em texto, uma linha por
  linha do mapa (legenda no começo do arquivo): o salão do Rei (ouro roubado,
  trono e tochas), o ninho da Rainha (teias, casulos, ovos e poças), o altar
  do Necromante (lápides, colunas, velas e o círculo do ritual), a forja do
  Golem (lava em volta, forja, bigorna e uma ponte só) e o **salão do trono**
  do chefe final (colunas, braseiros, tapete até o trono e os 2 ogros). Os
  enfeites ficam em `Andar::enfeites`; os que ninguém atravessa (tronos,
  colunas, forja...) ficam em cima de uma casa "sólida" (a mesma da lápide).
- **Onde a sala cabe** (`carimbarSalaDoChefe`, no fim de `prepararAndar`):
  testa todos os lugares do andar, nas duas posições (portão embaixo ou, de
  cabeça para baixo, em cima). Um lugar vale se a sala não cobre a chegada, a
  loja, a sala do tesouro, as salas especiais nem os NPCs, se um corredor
  liga o portão ao caminho que já existia e se **nenhuma casa que dava para
  alcançar fica sem caminho**. Entre os que valem, fica o que deixa o portão
  mais longe da chegada. Se não couber em lugar nenhum, as folgas diminuem
  (e, por último, só os caminhos até itens, NPCs, salas especiais e o tesouro
  precisam continuar abertos). Monstros e itens que estavam dentro mudam de
  lugar (a chave nunca some); a escada antiga vira parede.
- A casa do lado de fora, bem atrás da escada, vira parede (v1.24.1; antes, em
  metade das salas ela encostava num corredor e dava para descer sem passar
  pelo portão). O corredor do portão nunca fura essa parede.
- Testado em 1500 partidas (7500 salas): a sala coube em 7490; em 0 casos algo
  ficou sem caminho ou dava para chegar na escada por fora. Quando não cabe
  (raríssimo), o mini-chefe fica parado na frente da escada antiga (que só tem
  uma entrada), com os ajudantes do lado, e continua obrigatório.
- **Na sala** (`conferirSalaDoChefe` em `jogo.cpp`): ao entrar, o portão desce
  atrás do jogador (`Jogo::portaoFechado`, não vai no save), a cena mostra o
  mini-chefe e os ajudantes acordando (os esqueletos saem de dentro da terra),
  o cartaz com o nome e a fala dele (`cenaDoMiniChefe`; na volta, depois de
  perder, a cena é curta), e a luta começa com os três. Não dá para fugir nem
  usar a Bomba de Fumaça. Perdendo, o jogador volta à entrada do andar como
  sempre. O mini-chefe e os ajudantes não saem da sala, e os outros monstros
  não entram nela.
- **Na luta**: o chefe fica no meio e maior, os ajudantes dos lados (vale
  também para o chefe final com os ogros); cada sala tem o seu fundo
  (`grafico/fundos_batalha.h`) e a música é a dos mini-chefes. No salão do
  trono, quando o chefe fica furioso, pedras começam a cair do teto. Quem entra
  no meio da luta (reforço ou esqueleto que levantou) desce do alto
  (`ANIM_CHEGADA`) e ocupa a vaga de quem já caiu.
- **Prêmio**: moedas (150, 200, 250 e 300) e itens (Cristal de Força; Cristal
  de Vida e 2 Antídotos; Cristal de Ferro e Éter; Cristal de Força, Cristal de
  Vida e Poção Grande).

**Os números** (`NUMEROS` em `sala_do_chefe.cpp`). Como o chefe final, a vida
é fixa; o nível acompanha o do jogador e o ataque é uma porcentagem do normal,
porque no começo do jogo o jogador tem pouca vida (com o nível e o ataque
cheios e os mesmos 110 de vida, o jogador vencia só 23% das lutas contra o Rei
Goblin no andar 3):

| | Vida (Fácil / Médio / Difícil / Impossível) | Nível (no Médio) | Ataque |
|---|---|---|---|
| Rei Goblin | 60 / 110 / 110 / 110 | o seu − 2 | 80% |
| Rainha Aranha | 140 / 250 / 250 / 250 | o seu − 2 | 80% |
| Necromante | 200 / 360 / 360 / 360 | o seu | 100% (os golpes dele drenam, e ele tem Eclipse) |
| Golem de Magma | 205 / 370 / 370 / 370 | o seu − 2 | 80% |

Chance de vencer em lutas simuladas, na sala de verdade, com as mecânicas
(100 por elemento no Médio, 60 nas outras): jogador com o nível de quem chega
ao andar (9, 18, 27 e 37), metade dos pontos em Força, a arma do elemento (se
já aparece naquele andar), alguns cristais e as poções do caminho. Os robôs
só escolhem o golpe de maior dano; um jogador de verdade vai melhor.

| | Fácil | Médio | Difícil | Impossível |
|---|---|---|---|---|
| Rei Goblin (andar 3) | 96% | 66% | 55% | 11% |
| Rainha Aranha (andar 6) | 89% | 60% | 35% | 4% |
| Necromante (andar 9) | 89% | 58% | 45% | 7% |
| Golem de Magma (andar 12) | 92% | 50% | 42% | 15% |

Como no chefe final, os elementos pesam muito: no Médio, contra a Rainha
(Veneno), Luz quase nunca vence; contra o Necromante (Trevas), Normal também
não; contra o Rei e o Golem (Pedra), Água e Planta vencem quase sempre.

- **Save versão 8**: cada andar guarda `salaDoChefe` e `enfeites`. Nos saves
  antigos, os andares já criados ficam como eram (sem sala); os que ainda não
  existiam nascem com ela.
- **Console**: o portão é `|` (fechado, `#`), os enfeites viram letras
  coloridas (`$` ouro, `W` trono, `0` casulo, `I` coluna...) e a cena é uma
  página de texto.

## Correções (v1.24.1)

- **Escada por fora da sala**: em metade das salas dos mini-chefes, a casa atrás
  da escada era chão de outra sala, e dava para descer sem enfrentar o
  mini-chefe. Agora essa casa vira parede quando o andar é criado (ver acima).
  Para os andares que já estavam nos saves, a v1.24.1 só deixava pegar a escada
  por dentro da sala; na v1.25 isso virou o lacre (abaixo).
- **Baú mímico virava Necromante**: `tipoDoMimico()` contava com o mímico como
  "o penúltimo da tabela", mas os mini-chefes entraram no fim dela. O baú criava
  um Necromante, e como ele é mini-chefe, a luta puxava o mini-chefe do andar e
  os ajudantes junto. Agora o mímico é procurado pelo símbolo (`M`). Ao carregar
  um save, todo mini-chefe que não é o do andar (ou que está fora da sala dele)
  volta a ser mímico.
- **Itens "de graça" na loja**: a tabela de preços (`loja.cpp`) tinha parado nos
  itens da v1.17; as 4 armas e os 5 pergaminhos da v1.23 ficaram com preço 0.
  No andar 3, o Garro oferece a arma do elemento do jogador: para Gelo, Raio,
  Trevas e Luz ela aparecia por 0 moedas e não dava para comprar (nem vender).
  Agora as armas custam 45 e os pergaminhos 35, como os outros, e um
  `static_assert` impede compilar se faltar o preço de algum item.

**Golpes dos monstros respeitam o elemento** (`golpesDoMonstro`, monstros.cpp).
O elemento de cada espécie é sorteado a cada partida, mas só o primeiro golpe
"simples" virava desse elemento; os outros golpes de dano continuavam com o
elemento de fábrica (um kobold de Gelo soltava Brasa). Agora:

- Golpe de dano de outro elemento vira o golpe do elemento do monstro com o
  poder mais parecido (`golpeParecido`), sem repetir golpe.
- Ficam como estão: os golpes Normal (Mordida, Investida, Arranhão...), os
  golpes sem dano (Teia, Esporos, Hipnose, Rosnado) e 3 golpes próprios das
  espécies: Ferrão Venenoso (aranha, goblin, naga), Esmagar (ogro, mímico) e
  Ácido (fungo). Na prática trocam a Brasa do kobold, a Folha Navalha do macaco
  e a Brasa e a Labareda da salamandra (16% das combinações de espécie e
  elemento).
- **Sem aumento de dano**: o golpe trocado não ganha o bônus do próprio elemento
  (`Lutador::semBonusDoElemento`). Somando poder x bônus dos golpes de todas as
  espécies em todos os elementos, a diferença é de -0,2%; muda só contra quem
  cada golpe é forte ou fraco.
- Os chefes e mini-chefes não mudam (foram ajustados com as simulações).
- Também corrigido: o golpe "simples" que vira do elemento às vezes repetia um
  que a espécie já tinha (kobold de Fogo com duas Brasas, salamandra de Fogo com
  duas Labaredas); agora entra outro golpe do mesmo elemento.

**Pergaminhos seguem a sequência do elemento** (`proximoGolpeDaSequencia`,
batalha.cpp). Antes cada pergaminho ensinava sempre o mesmo golpe (o primeiro da
linha), e quem já o tinha aprendido subindo de nível perdia o pergaminho.

- A sequência de cada elemento é o golpe inicial e a linha (a tabela de golpes
  da v1.23). Na de Planta, o Pó do Sono (que era o golpe do pergaminho de
  Planta) entrou logo depois do Chicote de Vinha.
- O pergaminho ensina o golpe que vem depois do mais adiantado que o jogador sabe
  naquele elemento (quem esqueceu um golpe para abrir espaço não o recebe de
  volta). Um jogador de Gelo com Rajada e Armadura aprende Nevasca; o primeiro
  pergaminho de Fogo dele ensina Tocha, o segundo Labareda.
- Subir de nível (12, 24 e 30) também dá o próximo da sequência: se um
  pergaminho adiantou a linha, o nível dá o seguinte (o golpe inicial e o Pó do
  Sono são pulados). Sem pergaminho, tudo fica como antes.
- Já sabe todos: "Você já sabe todos os golpes de Gelo", e o pergaminho fica na
  mochila (dá para vender).
- A descrição do pergaminho (mochila, venda, mochila cheia) mostra o golpe que
  ele ensinaria agora e o seguinte (`descricaoDoItem`, itens.cpp).

## Escada lacrada, versão na tela, mapa, ficha e mochila (v1.25)

- **A escada fica lacrada enquanto o mini-chefe está vivo** (andares 3, 6, 9 e
  12; `miniChefeQueLacraAEscada` em `sala_do_chefe.cpp`). Dá para ver onde ela
  está (apagada, com grades vermelhas e um cadeado; no console, um `#` vermelho),
  mas não dá para descer: "A escada está lacrada. Só se abre quando o Rei Goblin
  cair." Quando ele cai, a mensagem do prêmio avisa que o lacre se desfez e as
  grades sobem e somem (menos de um segundo).
- Isso substitui a trava da v1.24.1 (só descer por dentro da sala): vale também
  no caso raro em que a sala não cabe no andar e nos andares criados pela v1.24,
  em que a escada às vezes encostava num corredor de fora. Depois que o chefe
  cai, tanto faz por onde se chega na escada.
- **Versão na tela**: `src/versao.h` guarda a versão (`VERSAO_DO_JOGO`), que
  aparece no canto da tela de início, no título da janela e no menu do console.
  Serve para saber qual .exe está aberto. A cada versão nova, ela tem que ser
  atualizada (a mesma que vai no campo `versao` do Actions).
- **Mapa** (`MapaDoAndar` em `grafico/tela_grafica.cpp`): o mini-mapa fica no
  cartão do andar (andar e tema em cima, o mapa no meio, moedas e pontos
  embaixo), 3,5 pixels por casa. O `Tab` mostra o mapa inteiro grande, com
  legenda, ao lado do painel de detalhes: segurado, aparece enquanto o Tab
  estiver apertado; um toque rápido (menos de 0,3 s) deixa aberto até o próximo
  toque ou até o jogador andar (o jogo continua correndo por trás). Só aparece
  o que o jogador já descobriu; itens, só os que ele já viu; monstros, só os que
  estão à vista agora. Escada de descer dourada (vermelha se lacrada), de subir
  cinza-azulada, portas, loja, sala do chefe, pessoas, fontes/altares/baús.
  No console (`alternarMapaInteiro`), o Tab alterna entre a câmera com zoom 2x
  e o andar inteiro, uma coluna por casa (79 colunas cabem nas 80).
- **Painel do Tab** (`painelCompleto`): o nível num selo com a barra de
  experiência, a vida numa barra com o número dentro, as vidas em corações e a
  partida em quadrinhos com ícone (tempo, passos, moedas, mochila, monstros
  vencidos, itens pegos). Os ícones simples estão em `Icones`.
- **Ficha** (tecla C, `Ficha` e `escolherNaFicha`): à esquerda, o personagem,
  o nível, a experiência, a vida e as vidas; à direita, os 4 atributos em
  cartões com um botão "+" (Enter, `+` ou clique gastam um ponto) e, embaixo,
  "O que eles dão" (ataque, defesa, vida, velocidade, precisão, esquiva e
  crítico). O atributo marcado acende os números que aumenta e mostra em verde
  quanto cada um sobe com mais um ponto (calculado numa cópia do jogador com
  `recalcularAtributos`). No console, a ficha continua sendo a lista.
- **Mochila** (tecla i, `Mochila` e `escolherNaMochila`): à esquerda, a arma e o
  escudo equipados (bônus, elemento da arma, chance de bloqueio do escudo) e os
  golpes (elemento, efeito, poder, precisão e PP com barrinha); à direita, os
  itens em quadrinhos (desenho, nome, quantos tem) e a descrição do marcado,
  com a ação ("Enter: beber / equipar / ler / usar"). Abre mesmo com a mochila
  vazia (para ver o equipamento e os golpes). No console, continua a lista.

## Diário, teclas, resumo do fim e conquistas (v1.26)

**Teclas**: as letras do Vim (h j k l, y u b n) saíram do jogo. Andar é com as
setas, W A S D ou o teclado numérico; diagonais com Home, PgUp, End, PgDn (ou
7 9 1 3). O WASD agora funciona também no console (`teclaParaDirecao`); na
versão gráfica, `terminal_raylib.cpp` transforma W A S D direto em setas (e a
letra não chega de novo ao jogo), então elas também navegam nos menus e na
batalha. Isso liberou o **J** para o diário.

**Diário** (tecla J, `diario.h/.cpp`). Não cria nada novo nem dá prêmio: só
acompanha o que já existe, a partir do que o save já guarda.

- `etapasDaMissaoPrincipal`: os chefes dos andares 3, 6, 9, 12 e 13 (nome e
  espécie quando o andar já foi criado; vencido ou não).
- `missoesDoAndar`: o chefe do andar e a escada (obrigatórias); a sala do
  tesouro (quando a porta, a chave ou o Borin foram vistos); fonte, altar, baú
  e arena (depois de descobertos); as pessoas (depois de vistas). Cada missão
  tem tipo (decide o desenho), título curto, uma ou duas palavras e se está
  feita.
- `anotacoesDoDiario`: para cada conversa, 2 ou 3 dicas curtas tiradas das
  falas (Eldra, Borin, Garro só a primeira vez, Aldric, Tobias) e os chefes
  vencidos com o título deles.
- Tela gráfica (`Diario` em `tela_grafica.cpp`): aba MISSÕES com a trilha dos
  13 andares (`trilhaDosAndares`: o desenho de cada chefe, silhueta preta até
  ser visto, ✓ quando cai, o herói no andar atual) e um cartão com desenho por
  missão (selo ✓ ou "!" nas obrigatórias que faltam); aba ANOTAÇÕES com o
  retrato de cada pessoa ou chefe e as dicas. No console, duas páginas de texto.
- `telaPorCima`: enquanto o diário, a mochila ou a ficha estão abertos, o Tab
  não abre o mapa no fundo.

**Resumo do fim** (`desenharResumoDoFim`, no lugar da tela antiga de fim de
jogo): VITÓRIA (dourado) ou FIM DA JORNADA (vermelho), a frase do que
aconteceu, o herói e o Senhor das Profundezas vencido ou quem tirou a última
vida (`Jogo::algoz`, guardado em `perderVida`), a trilha dos andares, 7 números
com ícone (pontos e posição no ranking, andar, nível, tempo, passos, monstros,
itens), as conquistas da partida (as novas brilham com "NOVA!"), o top 5 e os
botões N e Q (também com o mouse).

**Conquistas** (`conquistas.h/.cpp`): 19 medalhas em 3 grupos (Jornada,
Desafio, Exploração), sem prêmio no jogo, gravadas em `conquistas.txt` (uma
chave por linha; o arquivo pode ser apagado para zerar).

- As de batalha são dadas em `resolverBatalha`: primeira vitória, mímico, os 4
  mini-chefes (pela sala), o chefe final (e Coragem no Difícil, Lenda no
  Impossível, Relâmpago com menos de 45 minutos de tempo de jogo) e "Na
  surdina" (a luta começa com o monstro dormindo ou de surpresa; chefes e
  guardas não contam). "Sem tropeços" é dada em `irParaAndar` ao chegar ao 13
  com todas as vidas.
- As de estado ficam em `conferirConquistas` (a cada tecla, passo e batalha):
  500 moedas, golpes de 3 elementos (fora Normal), Tobias ajudado, Eldra +
  Borin + Aldric, arena vencida, sala do tesouro aberta e vista por dentro,
  bestiário completo.
- `ganharConquista` marca a conquista na partida (`Jogo::conquistasDaPartida`)
  e, se for a primeira vez, grava o arquivo, toca um som, avisa no topo do mapa
  e marca como nova (`Jogo::conquistasNovas`). Nos testes automáticos não faz
  nada.
- Tela de conquistas (botão CONQUISTAS no menu principal; no console, uma
  página por grupo): todas as medalhas, as que faltam em cinza com a dica de
  como ganhar. Passando o mouse numa medalha (aqui e no resumo do fim), aparece
  um balão com o nome, como ganhar e se já foi ganha (`Medalhas::desenharBalao`).
- **Save versão 9**: no fim, `conquistasDaPartida` e `conquistasNovas`. Os
  saves antigos abrem com as duas zeradas.
- O `.gitignore` agora inclui todos os arquivos que o jogo cria ao jogar
  (`save.dat`, `save.tmp`, `opcoes.txt`, `bestiario.txt`, `conquistas.txt` e
  `ranking.txt`).

## Golpes mais fáceis de ler na batalha (v1.27)

O menu de golpes da batalha era uma linha de texto por golpe ("Tocha | Fogo |
poder 55 | PP 12/12"). Agora cada parte é desenhada (`linhaDoGolpe`, em
`tela_grafica.cpp`):

- o **ícone do elemento** antes do nome;
- o **poder** em 5 barrinhas (uma a cada 20 de poder, como sinal de celular) e
  o número; golpes sem dano mostram "efeito";
- o **PP** com uma barrinha embaixo, que fica vermelha quando está no fim;
- um **selo de eficácia** contra os inimigos que ainda lutam
  (`eficaciaContraTodos`, usando a mesma `eficacia` do cálculo do dano):
  SUPER EFICAZ x2, pouco eficaz x½, não afeta x0, ou "depende do alvo" quando
  os inimigos são de elementos diferentes. Normal não ganha selo.

À esquerda, em vez de "Escolha um golpe:", aparecem os detalhes do golpe
marcado (`detalhesDoGolpe`): nome e etiqueta do elemento, fichas com poder,
precisão e PP, o efeito (o mesmo texto da mochila, `Mochila::efeitoDoGolpe`),
os bônus que valem (+30% do próprio elemento, +25% da arma do mesmo elemento) e
o resultado contra cada inimigo, colorido.

- **Escolher o alvo**: cada inimigo mostra o elemento dele e o selo do golpe
  escolhido contra ele (`Batalha::golpeEscolhido`, guardado antes do menu).
- **Esquecer um golpe na batalha** (subida de nível com 4 golpes): o golpe novo
  em detalhes à esquerda; à direita os 4 golpes com poder, PP e o efeito.
- **Pergaminho com 4 golpes**: a lista que só tinha os nomes virou uma tela
  própria (`escolherGolpeParaEsquecer`, em `tela.h`): o golpe novo num cartão
  em cima e os 4 golpes embaixo, no mesmo desenho da batalha (setas, Enter ou
  clique; Esc não aprende e guarda o pergaminho). No console, a caixa de
  opções mostra elemento, poder, precisão e PP embaixo da opção marcada.
- `faixaBotao` agora devolve se o destaque dourado já chegou ao botão, para o
  texto por cima trocar de cor junto.
- O `.gitignore` perdeu as linhas repetidas da v1.26.

## Multiplayer cooperativo e movimento livre (v1.28)

> Na v1.36 esse cooperativo (com mundo, regras e tela próprios: `coop.cpp`,
> `coop_mundo.h`, `tests/coop_test.cpp`) foi retirado e trocado pelo
> multiplayer no jogo do solo: veja "O multiplayer no jogo do solo (v1.36)",
> no fim deste arquivo. A parte de rede (`coop_rede`) e a busca de salas
> continuam.

O Marcel fez dois recursos novos, explicados em detalhe em
[LEIA_MULTIPLAYER.md](../LEIA_MULTIPLAYER.md) e `LEIA_MOVIMENTO_LIVRE.txt`:

- **Movimento livre** (só na versão gráfica, em `src/grafico/main.cpp`): o herói
  anda de forma contínua, com diagonais, enquanto a tecla está segurada. A
  lógica continua em casas: ao cruzar para a próxima casa, o jogo chama a mesma
  `processarTecla` de antes, que cuida de lutas, portas, itens e NPCs. O desenho
  usa a posição fracionária (`definirPosicaoLivre`).
- **Multiplayer cooperativo pela rede** (`src/grafico/coop*.h/.cpp`): até 4
  jogadores, um deles é o host (o único que simula; os outros mandam as teclas
  e recebem o mundo). É um modo à parte do solo, com combate em tempo real, e
  reaproveita o gerador, as espécies, os chefes, a visão e os caminhos.
  Testes: `tests/coop_test.cpp`.

Ajustes desta versão:

- Os arquivos tinham ido para a raiz do repositório; voltaram para
  `src/grafico/` (e o teste para `tests/`), onde o CMake e o
  `compilar_windows.bat` procuram.
- O código do cooperativo foi formatado (linhas de até 100 colunas) e
  comentado, sem mudar a lógica.
- O menu principal ganhou o botão MULTIPLAYER; os botões e o texto foram
  reposicionados para não se sobreporem.
- Ao sair do cooperativo, o herói do menu volta à cor padrão.

## Combate de ação no multiplayer (v1.29)

O cooperativo deixou de ter um ataque único: agora usa os golpes e os
elementos do jogo, em tempo real. O solo continua por turnos.

- **Elemento:** escolhido no menu da sala. O herói começa com Golpe, Escudo e
  o golpe inicial do elemento (`golpeInicialDoElemento`) e, a cada nível,
  aprende os golpes que o solo ensinaria (`golpesDoNivel`). Com 4 golpes, um
  golpe de dano novo entra no lugar do mais fraco, se for pelo menos tão forte.
- **Golpes nas teclas 1 a 4**, sempre na direção para onde o herói olha (a
  última direção em que andou, marcada por um triângulo da cor do elemento).
  O golpe sai mesmo sem alvo.
- **Formato e alcance** (`src/acao.cpp`, `alcanceDoGolpe`), pelo mesmo
  agrupamento que escolhe a animação da batalha (`formaDoGolpe`, que saiu de
  `golpes_visuais.cpp` para `acao.cpp`):
  corte/mordida = leque curto; projétil = voa ~10 casas/s até 6 casas e para
  no primeiro monstro ou parede; coluna = círculo 3 casas à frente; feixe =
  linha de 5,5 casas que atravessa todos até a parede; chicote = linha de 3,3
  que pega o primeiro; nuvem = cone de 3 casas; relâmpago = cai no monstro mais
  perto à frente (até 5 casas); grito = anel em volta; impacto = logo à frente
  (Investida, Ataque Rápido e Golpe Final avançam junto; Terremoto é um anel).
  Golpes de área (`Golpe::area`) ganham uma área maior.
- **PP vira recarga:** `0,4 + 7 / PP` segundos (PP 12 ≈ 1 s, PP 5 = 1,8 s);
  golpes sem limite de PP, 0,55 s.
- **Dano** (`Acao::dano`): `ataque x poder / 45`, +30% se o golpe for do
  elemento de quem usa, vezes a eficácia (x2, x½ ou x0), com 85% a 100% de
  variação. A precisão do golpe conta: pode errar.
- **Golpes sem dano:** Escudo e parecidos cortam o dano pela metade por 3 s;
  Grito de Guerra e Foco dão +50% de dano por 5 s; curas devolvem vida;
  Pó do Sono, Hipnose e os gritos atordoam os monstros por 1 a 1,6 s.
- **Monstros:** usam os golpes de dano da espécie (`golpesDoMonstro`). Quando
  um herói está no alcance, o monstro para e marca a área em vermelho no chão
  (`avisoDoGolpe`: 0,5 a 0,95 s); o golpe sai na área marcada, mesmo que o
  herói tenha saído dela.
- **Rolamento (Espaço):** 2,6 casas em 0,25 s, invencível durante a rolada,
  recarga de 0,9 s.
- **Rede:** cada golpe usado vira um `Evento` (golpe, origem, direção, alvo,
  dano, eficácia) que vai no snapshot; cada computador desenha os eventos
  novos. Os projéteis também vão no snapshot e andam sozinhos entre as
  mensagens. A versão do protocolo mudou (`PROTOCOLO`): um jogo v1.28 não
  entra numa sala v1.29.
- **Testes novos** em `tests/coop_test.cpp`: áreas, golpe sem alvo, projétil
  na parede, eficácia, elemento escolhido, aviso dos monstros, rolamento e
  golpes aprendidos.

## Animações dos golpes no mapa (v1.30)

`src/grafico/golpes_no_mapa.cpp` desenha cada golpe do multiplayer no formato
da área que ele acerta (`acao.h`), para o desenho mostrar exatamente onde o
golpe pega. A forma do golpe escolhe a animação e o elemento escolhe as cores
(três tons por elemento: de fora, do meio e de dentro):

| Forma | Animação |
|---|---|
| Corte | três riscos varrendo o leque (o veneno pinga da lâmina) |
| Mordida | duas fileiras de dentes fechando na frente |
| Impacto | onda de choque; a Investida deixa linhas de velocidade; o Terremoto racha o chão |
| Projétil | bola de fogo com rastro, estilhaços de gelo, folhas ou espinhos girando, pedra girando, gota, ferrão; estouro onde acerta |
| Coluna | chamas, pilares de gelo, água com respingos ou folhas subindo do chão |
| Feixe | linha de energia até a parede (o Jato d'Água é ondulado; o Raio de Luz solta brilhos) |
| Chicote | estica balançando e volta (vinha com folhas, língua rosa, água; a teia abre uma rede) |
| Nuvem | pó ou gás se espalhando pelo cone |
| Relâmpago | raio caindo do alto (a Tempestade solta três) |
| Grito / Espiral | ondas de som saindo de quem gritou / anéis girando para a frente |
| Em si mesmo | escudo hexagonal (com pedras ou cristais), cruzes verdes de cura, anéis do Foco, chamas do Grito de Guerra |

Golpes que drenam mostram bolinhas de vida voltando para quem bateu. Nos
primeiros instantes, a área do golpe também aparece bem clara por baixo.

O `compilar_windows.bat` também mudou: sem o compilador, ele mostra onde
baixar o jogo pronto (página de Releases) e, se o Windows tiver o `winget`,
oferece instalar o compilador ali mesmo e continua a compilação.

## Salas na rede e sala de espera (v1.31)

- **Busca de salas sem digitar IP** (`coop_rede.h/.cpp`, UDP na porta 27856):
  enquanto o menu MULTIPLAYER está aberto, o jogo manda a cada 1,5 s uma
  pergunta ("tem sala aqui?") por broadcast: para 255.255.255.255, para o
  broadcast de cada rede do computador (a de casa, como 192.168.0.255, e a do
  Radmin VPN, 26.255.255.255) e para 127.0.0.1. Cada host responde direto para
  quem perguntou com o nome do computador, quantos jogam, o andar, o elemento
  do host, se a partida já começou e a versão do protocolo
  (`pedidoDeSala`/`respostaDeSala`). A lista mostra uma linha por computador e
  some com quem parar de responder por 4,5 s. Salas de outra versão aparecem
  em cinza.
- **Campo de IP de reserva:** a vírgula (o ponto do teclado numérico no ABNT2)
  vira ponto, Ctrl+V cola, e um IP incompleto mostra um aviso claro
  (`textoParaIp`).
- **Sala de espera:** `Mundo::comecou` vai no snapshot. Enquanto é false, o
  host não roda a simulação e todos veem a sala de espera (4 vagas com a cor,
  o elemento e o golpe inicial de cada um). O host só consegue clicar em
  PRONTO com 2 jogadores ou mais; aí `Mundo::comecar()` começa a partida para
  todos, com os heróis invencíveis por 3 s. Quem cair no meio da partida ainda
  pode voltar (a lista mostra "em andamento").

## Sem a versão de console (v1.32)

A versão de terminal (`src/console/`, o programa `masmorra_console`) saiu do
jogo: o documento do trabalho não pede console, ninguém jogava por ele e cada
tela precisava existir duas vezes. Fica só a versão gráfica (`src/grafico/`).
As menções ao console nas seções antigas deste arquivo contam como era até a
v1.31.

- O `CMakeLists.txt` e o `compilar_windows.bat` geram só o `masmorra`; o
  `.bat` apaga um `masmorra_console.exe` antigo que tenha ficado na pasta.
- Os testes automáticos usam `tests/sem_tela.cpp`: as funções de `tela.h`,
  `terminal.h` e `som.h` sem fazer nada, para rodar sem abrir janela.

Este é o primeiro passo para o multiplayer em cima do solo: depois vêm o
combate de ação no solo (no lugar da batalha por turnos) e os heróis extras.

## Combate de ação no solo (v1.33)

A batalha por turnos saiu do solo: a luta agora acontece no próprio mapa, em
tempo real, como no multiplayer. A lógica fica em `src/combate.h/.cpp` (sem
raylib) e usa as regras do solo: a fórmula de dano com nível, ataque e defesa,
o bônus do próprio elemento, a eficácia, a arma elemental, o crítico e os
atributos da ficha (Força = dano, Constituição = vida e defesa, Destreza =
precisão e crítico, Agilidade = esquiva e velocidade).

- **O herói**: WASD anda, o mouse mira (o herói olha para o cursor), 1 a 4
  ou a roda do mouse escolhem o golpe (ou um clique na barra de golpes; o
  zoom do mapa ficou no `+`/`-` e no Ctrl + roda) e o botão esquerdo usa
  (segurado, repete). Cada golpe tem o formato e o alcance de `acao.cpp`; a
  coluna e o relâmpago caem no cursor (até o alcance). Clicar num botão da
  tela não vira golpe (`mouseSobreUmBotao`). Espaço rola (invencível por um
  instante; solta da teia); Q bebe a poção que cura sem desperdiçar.
- **PP virou recarga**: golpes com menos PP demoram mais para voltar
  (`Acao::recargaDoGolpe`), e entre dois golpes quaisquer há 0,4 s.
- **Os monstros** caçam como antes (`monstros.cpp`), mas no lugar de abrir a
  batalha param quando alcançam o herói com um golpe e marcam em vermelho, no
  chão, onde ele vai cair (`prepararGolpe`). Dá para sair de baixo. A vida
  deles é o dobro da ficha (`VIDA_NO_COMBATE_DE_ACAO`), porque o herói bate
  bem mais vezes que nos turnos.
- **Ataque surpresa**: monstro dormindo (ou distraído, com o herói furtivo)
  leva crítico e não esquiva (vale a conquista "Na surdina").
- **Status em tempo real**: queimado (2%/s por 4 s e bate mais fraco; a água
  apaga), envenenado (3%/s por 6 s; no herói para em 1 de vida), congelado
  (o Fogo derrete), paralisado (metade da velocidade, recargas mais longas e
  travadas), adormecido (acorda ao apanhar), atordoado, preso (rolar solta),
  ofuscado (erra mais) e a semente (suga e cura quem plantou). Os chefes
  ficam metade do tempo dormindo, congelados ou atordoados.
- **Itens**: as poções também tiram o status, o Antídoto tira o status, o
  Éter recarrega todos os golpes e a Bomba de Fumaça faz os monstros te
  perderem de vista por 5 segundos.
- **Subir de nível** no meio da luta: com 4 golpes, o jogo pausa e mostra a
  tela do pergaminho para escolher qual esquecer.
- **Desmaiar** gasta uma vida como antes (`perderVidaNoMapa`): quem caçava se
  recupera e o herói volta para a entrada do andar, invencível por 2 s.
- **Tela** (`tela_grafica.cpp`, `CombateNaTela`): as marcas vermelhas que
  enchem até o golpe sair, as animações de `golpes_no_mapa.cpp`, os
  projéteis, os números que sobem (sem se misturar), os efeitos de status em
  cima de cada um, a mira do golpe escolhido, a vida dos monstros que estão
  lutando e a barra de golpes embaixo (golpe escolhido, recarga, chance do
  efeito, rolar e poções). A música de batalha toca enquanto alguém te caça.
- Os chefes e os mini-chefes, por enquanto, lutam como monstros fortes no
  mapa (com a cena de antes); as fases, os esqueletos do Necromante e as
  ondas da arena vêm no próximo passo.

Testes: `tests/combate_test.cpp`.

## Chefes na luta de ação (v1.34)

Na v1.33 os chefes lutavam como monstros fortes e o mini-chefe nem saía do
lugar (regra da batalha por turnos, em que a luta começava ao entrar na
sala). Agora:

- **Na sala**: entrando, o portão fecha (`jogo.portaoFechado` agora também
  bloqueia o herói em `moverJogador`) e o chefe e os ajudantes perseguem o
  herói sem sair da sala (`moverNaSala` / `lutarNaSala` em `monstros.cpp`).
  O nível do chefe acompanha o seu (`ajustarNivelDoChefe`), como antes.
- **A vida do chefe** aparece numa barra grande no alto da tela, com a marca
  da metade (onde começa a fase 2).
- **Fase 2 de cada um** (`conferirChefes` em `combate.cpp`), com uma fala num
  balão e a tela tremendo:
  - Senhor das Profundezas: com metade da vida fica FURIOSO (bate mais forte
    e não dorme nem congela);
  - Rei Goblin: com metade da vida apita e chega mais um guarda;
  - Golem de Magma: com metade da vida a casca se parte: vira Fogo, usa os
    golpes de magma, bate mais forte e a defesa cai;
  - Rainha Aranha: a cada 8 s desce um filhote (até 3) e a cada 5 s ela tece
    teias perto do herói;
  - Necromante: o esqueleto dele que cai levanta de novo 4 s depois (até 3
    vezes), enquanto ele estiver de pé.
- O ambiente volta a fortalecer os monstros do elemento do lugar (Água na
  caverna, Trevas na cripta, Fogo no vulcão: +20% no ataque), como nos turnos.

Testes: os casos 15 a 17 de `tests/combate_test.cpp`.

## Só o combate de ação: limpeza e equilíbrio (v1.35)

A batalha por turnos, que não era mais usada desde a v1.33, saiu do código:

- `batalha.h/.cpp` viraram `golpes.h/.cpp`, só com o que o combate de ação
  usa: os elementos e a eficácia, os status, a tabela dos golpes, as fórmulas
  de nível e os golpes que cada elemento aprende. Saíram a tela de batalha,
  as animações dela (`golpes_visuais`), os fundos das salas de chefe
  (`fundos_batalha.h`), a arte em texto dos monstros, `resolverBatalha` e as
  opções "Animações rápidas" e "Batalha automática".
- **PP virou recarga de verdade**: no lugar dos PP, cada golpe da tabela tem a
  sua recarga em centésimos de segundo (`Golpe::recarga`, mesma conta da
  v1.29: `0,4 + 7 / PP`). A mochila, a tela de esquecer golpe e a barra de
  golpes mostram a recarga e o formato do golpe. O Éter, a fonte e a
  curandeira "aprontam os golpes" (zeram as recargas).
- **Save versão 10**: não grava mais os PP. Um save antigo carrega (os PP são
  lidos e descartados, e a vida dos monstros feridos é convertida para a vida
  do combate de ação).
- **Desmaio fora da luta** (lava, espinhos) agora faz o mesmo que na luta:
  quem caçava se recupera e o **portão da sala do chefe abre**. Antes o herói
  que caía na lava da sala do Golem acordava do lado de fora com o portão
  fechado para sempre. (Achado pelo bot.)
- Textos: ajuda, "Como jogar", itens, bestiário, dicas, conquista "Primeiros
  passos" (agora "Derrotar o primeiro monstro") e comentários falam do combate no
  mapa, sem turnos nem PP.

**Bot de equilíbrio** (`tests/equilibrio.cpp`): joga a partida inteira em
cada dificuldade, como um jogador comum (caça os monstros, usa o golpe que
mais tira vida no alcance, rola das marcas vermelhas em 25% das vezes, bebe
poção com pouca vida, descansa, desvia da lava e desce). Com os números da
v1.35 (vida dos monstros x2, ataque x1,4, 1 a 1,6 s entre os golpes deles),
em 20 partidas por dificuldade:

| Dificuldade | Vitórias | Onde mais perde vidas |
|---|---|---|
| Fácil | 100% | quase nunca perde uma vida |
| Médio | ~85% | Golem de Magma (12) e Senhor das Profundezas (13) |
| Difícil | ~60% | Golem (12), Necromante (9) e o chefe final (13) |

Testes: os casos 18 (save sem PP) e 19 (desmaio na lava abre o portão) de
`tests/combate_test.cpp`.

## O Éter novo (v1.36)

Na v1.35 o Éter só zerava as recargas, mas como os golpes recarregam em 0,6 a
2 s, isso valia quase nada. Agora (`Combate::beberEter`):

- deixa todos os golpes prontos na hora (como antes);
- por **10 segundos** (`DURACAO_DO_ETER`) as recargas dos golpes correm no
  **dobro da velocidade** (o intervalo de 0,4 s entre dois golpes continua);
- e um **escudo de energia** tira **40% do dano** dos golpes dos monstros
  (`REDUCAO_DO_ETER`, aplicado em `acertarHeroi`; o fogo e o veneno que já
  estão no herói continuam iguais).

Na tela: uma bolha azul com três faíscas girando em volta do herói (pisca nos
2 últimos segundos), o texto "ÉTER!" subindo e o aviso "éter: recarga x2, dano
-40%" com os segundos que faltam, acima da barra de golpes. Beber outro renova
os 10 s. O Éter não é salvo (como os outros efeitos da luta) e acaba no
desmaio. Por ficar bem mais forte, o preço na loja do Garro subiu de 20 para
30 moedas. Teste: caso 20 de `tests/combate_test.cpp`.

## O multiplayer no jogo do solo (v1.36)

O cooperativo antigo tinha um mundo à parte (`Coop::Mundo`), com regras
simplificadas: sem loja, NPCs, salas especiais, mochila de verdade nem save.
Na v1.36 ele saiu e o multiplayer passou a ser **o próprio jogo do solo** com
até 4 heróis. Como jogar e as regras do grupo estão em
[LEIA_MULTIPLAYER.md](../LEIA_MULTIPLAYER.md); aqui fica como funciona.

### Trocar o herói ativo (`src/multi.h/.cpp`)

Toda a lógica do jogo usa `jogo.jogador` e `Combate::estado().heroi`. Em vez
de reescrever cada regra para N jogadores, cada participante tem uma **vez**
(`Multi::Vez`): o `Jogador`, a visão (`visivel`, `luz`...), o descanso, o modo
furtivo, as mensagens do turno e o herói do combate de ação.
`Multi::ativar(jogo, k)` **troca** os campos do `Jogo` com a vez de `k` (a do
herói que estava ativo fica guardada na vaga dele). Assim:

- `Multi::Como como(jogo, k)` deixa `k` ativo até o fim do bloco (e volta ao
  anterior no destrutor, mesmo com `return` no meio);
- `Multi::paraCada(jogo, f)` roda `f` uma vez para cada herói;
- fora desses blocos, o ativo é sempre o herói **desta tela** (`Multi::local()`).

`avancarTempo` virou um `paraCada`: cada herói descansa, se recupera e anda
pelo cheiro do seu jeito. O combate de ação também: `atualizarHeroi` roda para
cada herói (o caído pula), e os monstros são agrupados pelo herói que estão
caçando (`alvoDoMonstro`: o mais perto que esteja de pé) para trocar o ativo
o mínimo de vezes. Golpes em área e projéteis dos monstros acertam todos os
heróis; os golpes dos heróis não acertam os colegas.

**Quem derrubou leva.** Cada monstro guarda o último herói que o acertou
(`MonstroEmCombate::ultimoHeroi`, e `Projetil::heroi` para os projéteis); a
morte (inclusive pelo fogo ou veneno) é resolvida com esse herói ativo, então
o XP, as moedas e as mensagens vão para ele, pelas mesmas funções do solo.

**Caído.** No multiplayer, `desmaiar` não tira um coração: o herói fica
caído (`Participante::caido`). `Multi::depoisDoTempo` confere quem está
segurando E a até 1,6 casa de um caído (`DISTANCIA_DO_RESGATE`); com 2 s
(`TEMPO_DO_RESGATE`), ele levanta com metade da vida. Se ninguém está de pé,
`desmaioDoGrupo` tira um coração de todos (as vidas são do grupo) e põe o
grupo na entrada do andar, cada um numa casa livre.

**Escada.** Quem pisa na escada fica esperando (`Participante::escada`); o
grupo só troca de andar quando todos chegaram (um caído precisa ser levantado
antes; andar para outro lado desiste). Os colegas chegam em casas livres em
volta da chegada.

### A rede (`src/grafico/rede_multi.cpp`)

O anfitrião é o único que simula. A cada quadro (`RedeMulti::quadro`, chamado
por `Ui::terminarQuadro`, ou seja, também com a mochila, a loja ou a ficha
abertas): recebe o estado de cada convidado (direção, mira, botão, Shift, E) e
as ações (golpe, poção, item, ponto de atributo, golpe novo, compra, venda,
resposta ao NPC, aceitar o altar, cena vista), anda cada herói com a sua
`CaminhadaLivre` (`src/grafico/caminhada.h`) e chama `avancarTempo`.

Depois manda a **foto**: o andar atual inteiro, os participantes e o estado
do combate, em bytes. Para não mandar ~100 KB a cada quadro, a foto vai como
a **diferença** da anterior que aquele convidado recebeu (trechos iguais
viram um número só), umas 30 vezes por segundo. O convidado aplica a foto no
seu `Jogo` (que só serve para desenhar) e desliza o próprio herói até a
posição recebida. Mensagens, sons (perto: 12 casas), efeitos, conquistas,
balões, painéis de escolha, a loja e as cenas vão em mensagens próprias.

Na entrada (`M_OLA`), o anfitrião confere o protocolo e o tamanho das
estruturas e recusa nomes repetidos. Quem sai fica numa **reserva** pelo nome:
entrando de novo com o mesmo nome, volta para o mesmo herói. 8 s sem notícias
contam como saída. Ao fechar, o anfitrião manda `M_SALA_FECHADA`; o canal
guarda o que já chegou mesmo depois de a conexão cair, para esse último
recado ser lido.

### O que não pausa

As telas que no solo param o jogo e esperam uma resposta viraram coisas que
não param: falas dos NPCs em balões (`mostrarBaloesDoNpc`), o Tobias num
painel de escolha (`abrirPainelDeEscolha`, resposta pela ação `A_RESPOSTA`),
o altar e o gongo com um balão de explicação e E para aceitar
(`aceitarEspecial`), o golpe novo numa fila (`golpesNovos`, tecla G) e a loja
aberta só na tela de quem comprou (`abrirLoja` com um `Balcao` que, no
convidado, manda a compra para o anfitrião). Só as cenas (chefes, mini-chefes,
corneta do gnomo e final) param todo mundo: o anfitrião manda `M_CENA`, cada
um assiste e responde `A_CENA_OK`, e o mundo fica parado até todos
responderem (ou 60 s).

### O save da sala

`salvarPartida` no multiplayer grava, só no anfitrião, em `multiplayer.dat`:
o mesmo conteúdo do save do solo (com o herói do anfitrião como principal),
mais a vida dos monstros do grupo e os heróis dos colegas (os da sala e os da
reserva). `carregarMultiplayer` liga o multiplayer com todos os colegas na
reserva, esperando cada um entrar com o seu nome. O `save.dat` do solo não é
tocado, e o fim da partida apaga só o save da sala.

### Testes

`tests/multi_test.cpp` (sem rede): trocar o herói ativo, o monstro caçando o
herói mais perto, o XP de quem derrubou, levantar o colega e o desmaio do
grupo, a escada, o golpe novo na fila e o save da sala.
`tests/rede_test.cpp` (dois processos pelo 127.0.0.1): entrar, andar, ação,
mensagem, balão, cena, sala fechada e voltar pelo nome. O bot de equilíbrio
do solo dá o mesmo resultado de antes (Médio: 17 de 20 vitórias).

## Mochila, atalhos e movimento do convidado (v1.37)

Correções e novidades feitas pelo Marcel depois dos primeiros testes do
multiplayer (o protocolo da rede passou a 137):

- **Mochila.** `escolherNaMochila` devolve uma `EscolhaMochila` (usar,
  largar, trocar ou esquecer) em vez do índice do item. As regras ficam em
  `itens.cpp`: `largarItemDaMochila` (uma unidade numa casa livre ao lado; a
  chave não sai), `trocarGolpesDaMochila` (as recargas trocam junto) e
  `esquecerGolpeDaMochila` (sobra pelo menos um golpe de dano). Trocar e
  esquecer conferem se o golpe daquele lugar ainda é o mesmo (`esperado`),
  porque no multiplayer a mochila do convidado pode estar uma foto atrasada.
  Com um lugar livre, o golpe novo do G pode ser aprendido nele
  (`resolverGolpeNovo` com `lugar == numGolpes`).
- **Atalhos pela tecla física.** O mapa lê os atalhos com `lerComandoDoMapa`
  (`terminal_raylib.cpp`), pela tabela de `controles_mapa.h`, e não pela fila
  de letras: com Caps Lock, com Shift (o modo furtivo) ou segurando uma tecla
  de andar, o Q, o I, o C etc. continuam funcionando. Os menus e o nome do
  herói continuam lendo letras.
- **Movimento do convidado.** A tela do convidado desenhava o próprio herói
  no centro da casa sempre que a posição suavizada ficava atrás da casa da
  lógica, e ele dava "pulinhos". Agora ela usa sempre a posição contínua da
  foto, com `PosicaoInterpolada` (`posicao_suave.h`), para ele e para os
  colegas. O anfitrião deixa de repetir o comando de um convidado que ficou
  0,35 s sem mandar nada.
- **Saídas.** A vaga é liberada mesmo quando a conexão fecha no último envio
  do quadro, e `definirVidaDoGrupo` é chamado quando alguém entra ou sai (a
  vida extra dos monstros acompanha o tamanho do grupo).

Testes: `tests/rede_movimento_test.cpp`, `tests/rede_mochila_test.cpp`,
`tests/rede_controles_test.cpp` (anfitrião e três convidados em processos
separados) e `tests/controles_mapa_test.cpp`.
