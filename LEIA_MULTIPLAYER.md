# Masmorra M3 | Multiplayer (v1.36)

Desde a v1.36 o multiplayer é **o próprio jogo solo**, com até 4 jogadores na
mesma masmorra: os 13 andares, a loja do Garro, os NPCs, as salas especiais,
os mini-chefes e o chefe final, o combate de ação, a mochila, a ficha, os
golpes, as conquistas e o save. O cooperativo antigo (v1.28 a v1.35, com
regras e tela próprias) foi retirado.

## Mochila: largar itens e reorganizar golpes (protocolo 137)

- Abra a mochila com **I**. Selecione um item e clique em **Largar 1 (X)** ou pressione X/Delete; confirme. Uma unidade cai numa casa de chão acessível ao lado do herói e pode ser recolhida por qualquer participante. Se não houver vaga no chão, o item continua na mochila. A chave do andar é protegida.
- Clique no cartão de um golpe e no número de destino (ou pressione 1 a 4). Os dois golpes trocam de lugar, incluindo suas recargas. Somente posições ocupadas podem ser trocadas.
- Clique em um golpe e em **Esquecer golpe (X)**, depois confirme. Os seguintes são deslocados e a última posição fica livre. É necessário manter pelo menos um golpe que cause dano. Golpes esquecidos não viram itens.
- As ações fecham a mochila; abra I novamente para continuar. Arma/escudo equipados não são descartados diretamente (apenas itens na mochila).
- As ações funcionam no solo e nos quatro participantes. O anfitrião valida a ação no herói que a solicitou; o mapa e o inventário são sincronizados. Todos devem compilar a mesma atualização: protocolo de rede 137, incompatível com o anterior.

## Como jogar

1. Todos precisam da **mesma versão** do jogo (a sala recusa versões diferentes).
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

Os outros controles são os do solo (veja o README).

**Correção de atalhos (v1.36):** Q (poção), I (mochila), C (ficha), G
(golpes novos), E, J, M, F, Z, O, Espaço e 1–4 usam as teclas físicas,
sem depender de letras maiúsculas/minúsculas ou das teclas de movimento.
O mesmo código atende o host e todos os convidados; a criação de nomes
continua usando entrada de texto. Q só consome poção se houver uma e for
possível usá-la. Esc abre o menu. Recompile em todos os computadores.

Testes sem janela: `tests/controles_mapa_test.cpp` (mapeamento de atalhos)
e `tests/rede_controles_test.cpp` (host e três convidados TCP locais,
poção, item, atributo, golpe, rolamento, furtividade e descanso).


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

### Arquivos

| Arquivo | O que tem |
|---|---|
| `src/multi.h/.cpp` | Os heróis do grupo, a troca do herói ativo, caído/levantar, regras do grupo |
| `src/grafico/rede_multi.h/.cpp` | A sala: conexão, fotos do mundo, ações dos convidados, cenas para todos, volta pelo nome |
| `src/grafico/multiplayer.cpp` | Menu MULTIPLAYER, lista de salas, sala de espera |
| `src/grafico/caminhada.h` | O andar livre (com deslize nas paredes), usado pelo solo e por cada herói do anfitrião |
| `src/grafico/coop_rede.h/.cpp` | Sockets TCP e UDP |
| `src/grafico/tela_grafica.cpp` | Colegas no mapa, balões, painel do grupo, avisos (caído, E, G) |
| `src/salvar.cpp` | `multiplayer.dat` |
| `tests/multi_test.cpp` | Regras do grupo sem rede (troca de herói, alvo dos monstros, XP de quem derrubou, levantar, escada, golpe novo, save) |
| `tests/rede_test.cpp` | Rede de verdade em dois processos (entrar, andar, ação, mensagem, balão, cena, volta pelo nome, sala fechada) |

Testes (Linux, na pasta do projeto):

```sh
g++ -std=c++17 -O0 -Isrc tests/multi_test.cpp tests/sem_tela.cpp src/*.cpp -o /tmp/multi_test && /tmp/multi_test
g++ -std=c++17 -O0 -Isrc -Isrc/grafico tests/rede_test.cpp tests/sem_tela.cpp src/*.cpp \
    src/grafico/coop_rede.cpp src/grafico/rede_multi.cpp -o /tmp/rede_test && /tmp/rede_test
```

Limites conhecidos: o convidado vê o próprio herói pela foto do anfitrião
(com deslize suave), então numa rede lenta o movimento dele pode atrasar um
pouco. Não há troca de anfitrião: se quem criou a sala sair, a partida para
para todos (e fica salva).

## Correção de movimento livre e rede (v1.36)

- O anfitrião e os três convidados continuam usando `CaminhadaLivre` para a lógica do movimento. As coordenadas contínuas `Combate::Heroi::x/y` chegam nas fotos do mundo.
- A tela do convidado não arredonda mais sua posição interpolada para a casa lógica. A câmera e os sprites dos colegas usam as posições contínuas; `src/grafico/posicao_suave.h` centraliza a interpolação, reiniciada na troca de andar ou de personagem.
- As telas abertas pelo convidado zeram os comandos anteriores; se a rede parar de entregar comandos, o anfitrião para de repetir movimento, ataque e interação após 350 ms.
- A vaga é liberada também quando a conexão fecha durante a última operação de rede do quadro. A dificuldade existente (+50% de vida por jogador adicional, sem alteração do dano) acompanha a quantidade de heróis conectados, preservando a proporção de vida dos monstros vivos.
- Testes de regressão em Linux: `tests/rede_movimento_test.cpp` (quatro processos TCP locais, interpolação, diagonais, parede, parada e perda temporária de comunicação) e `tests/rede_test.cpp` (reconexão, ações, mensagens, cenas e escala de vida). Os testes originais `multi_test` e `combate_test` também foram executados.
- O código C++ alterado da interface passou na verificação de sintaxe. A compilação gráfica completa neste ambiente não foi possível por falta dos cabeçalhos XRandR; a execução gráfica e a sensação de movimento em computadores Windows continuam pendentes de teste.

Use a mesma atualização nos quatro computadores. O formato de rede e os arquivos de save não mudaram.
