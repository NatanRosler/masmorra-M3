# Masmorra M3 | Multiplayer (v1.36 e v1.37)

Desde a v1.36 o multiplayer é **o próprio jogo solo**, com até 4 jogadores na
mesma masmorra: os 13 andares, a loja do Garro, os NPCs, as salas especiais,
os mini-chefes e o chefe final, o combate de ação, a mochila, a ficha, os
golpes, as conquistas e o save. O cooperativo antigo (v1.28 a v1.35, com
regras e tela próprias) foi retirado.

## Como jogar

1. Todos precisam da **mesma versão** do jogo (a sala recusa versões
   diferentes: a v1.36 e a v1.37 não se conectam entre si).
2. Um jogador escolhe **MULTIPLAYER → CRIAR SALA**, cria o herói e escolhe a
   **dificuldade** (só quem cria a sala escolhe). Se o firewall do Windows
   perguntar, permita o acesso. Com o **Radmin VPN**, marque também redes
   **Públicas** (o Radmin costuma entrar como rede pública); se já respondeu
   antes, libere o `masmorra.exe` em "Permitir um aplicativo pelo Firewall do
   Windows".
3. Os outros escolhem **MULTIPLAYER**: a sala aparece sozinha em **SALAS NA
   REDE** ("Sala de NOME"). É só clicar nela e criar o seu herói. O jogo procura
   as salas da rede de casa e da rede do Radmin VPN; ninguém precisa digitar
   IP. Se a sala não aparecer, digite o IP que aparece na sala de espera de
   quem criou (o do Radmin começa com 26.).
4. Na **sala de espera** aparecem as 4 vagas, com o herói de cada um. Com
   pelo menos 2 jogadores, quem criou clica em **COMEÇAR** (ou Enter). Quem
   chegar depois entra direto na partida, perto do grupo.
5. Para testar no mesmo computador, abra o jogo duas vezes: uma janela cria a
   sala e a outra a encontra na lista (ou usa `127.0.0.1`).

A conexão foi feita para a rede de casa ou uma VPN privada (como o Radmin):
não há servidor central, senha nem criptografia. Não abra a porta (27855)
direto para a internet.

## As regras do grupo

| O quê | Como fica |
|---|---|
| Heróis | Cada um cria o seu (nome, elemento, cor, atributos). Até 4. |
| Dificuldade | A de quem criou a sala. Com mais heróis, os monstros têm mais vida (+50% por herói a mais, reajustados quando alguém entra ou sai). |
| Experiência e moedas | De **quem derrubou** o monstro (o fogo e o veneno contam para quem acertou por último). Cada um sobe de nível no seu ritmo. |
| Itens do chão | De quem pegar. Com a mochila cheia, o item fica no chão (não abre a tela de troca). |
| Vidas (corações) | São do **grupo**. |
| Caiu (vida 0) | O herói fica **caído** no chão. Um colega segura **E** perto dele por 2 segundos e ele levanta com metade da vida. |
| Todos caídos | O grupo perde um coração e todos acordam na entrada do andar. Sem corações: fim da partida para todos. |
| Escada | O grupo desce **junto**: quem chega na escada espera os outros ("Esperando os colegas para descer (1/3)"). |
| Fogo amigo | Não tem: os golpes não acertam os colegas, e um herói não bloqueia o outro. |
| Dicas | Desligadas no multiplayer. |

### O que para o jogo e o que não para

Para que ninguém fique esperando o outro, quase nada pausa:

- **Pausa para todos:** só as cenas dos chefes e dos mini-chefes, a do gnomo
  vigia (a corneta) e a do final. Todo mundo vê a cena ao mesmo tempo; o
  jogo volta quando todos fecharem ("Esperando os colegas...").
- **Não pausa:**
  - **Conversas com NPCs:** as falas aparecem em **balões** em cima da pessoa
    (e do herói que respondeu). O Tobias, o viajante, abre um painelzinho de
    escolha só para quem conversou (1, 2, 3 ou clique).
  - **Altar de sangue e gongo da arena:** chegando perto, um balão explica o
    que ele faz; **E** aceita (é só sair de perto para recusar).
  - **Golpe novo com 4 golpes:** aparece o aviso "Golpe novo: ... aperte G";
    a escolha fica esperando até você ter um momento.
  - **Loja do Garro, mochila, ficha, diário, mapa, bestiário, ajuda e o menu
    do Esc:** abrem só na sua tela, e o jogo continua andando em volta.

## Controles a mais

| Tecla | Função |
|---|---|
| `E` segurado | Levantar um colega caído (perto dele) |
| `E` | Aceitar o altar de sangue ou o gongo (perto dele) |
| `G` | Escolher o golpe novo que está esperando |
| `Esc` | Menu (o jogo continua): **FECHAR A SALA** (quem criou) ou **SAIR DA SALA** |

Os outros controles são os do solo (veja o README). Desde a v1.37, os
atalhos do mapa (Q, I, C, G, E, J, M, F, Z, O, Espaço, 1 a 4...) valem pela
**tecla física**: funcionam com Caps Lock ou Shift ligados e mesmo segurando
uma tecla de andar (no solo também). Por isso o M abre as mensagens sem
Shift, e o Shift + Q bebe a poção (sair é pelo Esc).

### A mochila (v1.37)

- **Largar um item:** escolha o item e aperte **X** (ou Delete, ou o botão
  **Largar 1 (X)**) e confirme. Uma unidade cai numa casa livre ao lado do
  herói, e qualquer um pode pegar. Sem espaço no chão, ele continua na
  mochila. A chave do andar não pode ser largada, e a arma e o escudo
  equipados não aparecem como itens.
- **Trocar golpes de lugar:** clique no cartão de um golpe e depois no número
  do lugar novo (ou aperte 1 a 4). As recargas vão junto com os golpes.
- **Esquecer um golpe:** clique no golpe, em **Esquecer (X)** e confirme. Os
  de baixo sobem e o último lugar fica livre (um golpe novo esperando no G
  pode então ser aprendido nele). É preciso ficar com pelo menos um golpe que
  cause dano.
- Cada ação fecha a mochila. No multiplayer, quem valida é o anfitrião, no
  herói de quem pediu.


## Salvar e voltar

- Só **quem criou a sala** salva, num arquivo separado do solo
  (`multiplayer.dat`): a cada troca de andar e ao fechar a sala. O save do
  solo (`save.dat`) não é tocado.
- No menu MULTIPLAYER aparece **CONTINUAR SALA** (com o resumo da sala
  salva). A sala abre de novo com todos os heróis guardados, e a sala de
  espera mostra quem ainda falta ("Esperando voltar: Bia").
- Cada colega volta para o **mesmo herói** entrando com o **mesmo nome**
  (nível, mochila, golpes, moedas). Isso vale também para quem cair da rede
  no meio da partida.
- Quando a partida acaba (vitória ou derrota), o save da sala é apagado, como
  no solo.

## Como foi feito (resumo técnico)

- **Um jogo só.** O `struct Jogo` continua com um `jogador`; o multiplayer
  (`src/multi.h/.cpp`) guarda a "vez" de cada herói (o `Jogador`, a visão, o
  estado do combate de ação) e **troca o herói ativo** antes de rodar a regra
  para ele (`Multi::Como`, `Multi::paraCada`). Assim todas as regras do solo
  (loja, NPCs, salas, chefes, itens, níveis) valem para cada herói sem serem
  reescritas. Fora desses trechos, o herói ativo é sempre o desta tela.
- **Os monstros** escolhem o herói mais perto (`alvoDoMonstro`); os golpes em
  área e os projéteis acertam todos os heróis.
- **Rede: o anfitrião manda.** Só quem criou a sala simula o mundo
  (`src/grafico/rede_multi.cpp`). Os convidados mandam, cerca de 30 vezes por
  segundo, o que estão apertando (direção, mira, botão, Shift, E) e as ações
  (golpe, poção, item, compra, resposta ao NPC...). O anfitrião responde com
  uma **foto** do andar, dos heróis e do combate, ~30 vezes por segundo,
  mandando só os bytes que mudaram desde a foto anterior. Mensagens, sons,
  efeitos, balões e cenas vão em mensagens próprias.
- **TCP** sem bloqueio (Winsock no Windows, sockets POSIX no Linux/Mac),
  em `src/grafico/coop_rede.h/.cpp`, e **UDP** para achar as salas na rede.
  Na entrada, o anfitrião confere a versão do protocolo e o tamanho das
  estruturas.
- **O mundo não para nas telas.** Cada quadro desenhado (inclusive com a
  mochila ou a loja aberta) chama `RedeMulti::quadro()`, que recebe, simula e
  envia.
- **Movimento do convidado** (correção da v1.37): a tela do convidado desenha
  o próprio herói e os colegas nas posições contínuas que chegam nas fotos,
  com uma interpolação suave (`src/grafico/posicao_suave.h`), sem voltar ao
  centro da casa. Se a rede parar de entregar os comandos de um convidado, o
  anfitrião para de repetir o movimento, o ataque e o E dele depois de
  0,35 s; abrir uma tela no convidado também zera os comandos.
- **Saída de quem cai da rede:** a vaga é liberada mesmo quando a conexão
  fecha no último envio do quadro, e a vida extra dos monstros (+50% por
  herói a mais) é recalculada quando alguém entra ou sai, mantendo a
  proporção de vida de cada monstro.
- **Protocolo:** a v1.37 é o protocolo 137 (as ações novas da mochila).

### Arquivos

| Arquivo | O que tem |
|---|---|
| `src/multi.h/.cpp` | Os heróis do grupo, a troca do herói ativo, caído/levantar, regras do grupo |
| `src/grafico/rede_multi.h/.cpp` | A sala: conexão, fotos do mundo, ações dos convidados, cenas para todos, volta pelo nome |
| `src/grafico/multiplayer.cpp` | Menu MULTIPLAYER, lista de salas, sala de espera |
| `src/grafico/caminhada.h` | O andar livre (com deslize nas paredes), usado pelo solo e por cada herói do anfitrião |
| `src/grafico/posicao_suave.h` | A interpolação das posições que chegam pela rede (v1.37) |
| `src/grafico/controles_mapa.h` | Os atalhos do mapa pela tecla física (v1.37; lidos em `lerComandoDoMapa`, `terminal_raylib.cpp`) |
| `src/grafico/coop_rede.h/.cpp` | Sockets TCP e UDP |
| `src/grafico/tela_grafica.cpp` | Colegas no mapa, balões, painel do grupo, avisos (caído, E, G) |
| `src/salvar.cpp` | `multiplayer.dat` |
| `tests/multi_test.cpp` | Regras do grupo sem rede (troca de herói, alvo dos monstros, XP de quem derrubou, levantar, escada, golpe novo, save) |
| `tests/rede_test.cpp` | Rede de verdade em dois processos (entrar, andar, ação, mensagem, balão, cena, volta pelo nome, sala fechada, vida dos monstros) |
| `tests/rede_movimento_test.cpp` | Anfitrião e três convidados andando: posições contínuas, diagonal, parede e a rede que trava (v1.37) |
| `tests/rede_mochila_test.cpp` | Largar, recolher, trocar e esquecer golpes, no solo e com quatro jogadores (v1.37) |
| `tests/rede_controles_test.cpp` | Poção, mochila, atributos, golpe, rolamento, furtivo e descanso dos convidados (v1.37) |
| `tests/controles_mapa_test.cpp` | A tabela de atalhos pela tecla física (v1.37) |

Testes (Linux, na pasta do projeto):

```sh
g++ -std=c++17 -O0 -Isrc tests/multi_test.cpp tests/sem_tela.cpp src/*.cpp -o /tmp/multi_test && /tmp/multi_test
g++ -std=c++17 -Isrc -Isrc/grafico -Iexterno/raylib-5.5/src tests/controles_mapa_test.cpp -o /tmp/controles_mapa_test && /tmp/controles_mapa_test
# Os de rede (troque rede_test por rede_movimento_test, rede_mochila_test ou rede_controles_test).
# Rode numa pasta de testes, não na pasta do seu save:
g++ -std=c++17 -O0 -Isrc -Isrc/grafico tests/rede_test.cpp tests/sem_tela.cpp src/*.cpp \
    src/grafico/coop_rede.cpp src/grafico/rede_multi.cpp -o /tmp/rede_test && /tmp/rede_test
```

Limites conhecidos: o convidado vê o próprio herói pela foto do anfitrião
(com deslize suave), então numa rede lenta o movimento dele pode atrasar um
pouco. Não há troca de anfitrião: se quem criou a sala sair, a partida para
para todos (e fica salva).
