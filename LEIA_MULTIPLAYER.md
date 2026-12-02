# Masmorra M3 | Multiplayer cooperativo (beta)

## Como jogar no Windows

1. Extraia o ZIP inteiro. Cada jogador deve usar a mesma versão.
2. Execute `compilar_windows.bat`. A biblioteca Raylib já está no projeto. O compilador MinGW-w64 utilizado anteriormente continua sendo necessário.
3. Abra o `masmorra.exe`, escolha **MULTIPLAYER** no menu principal e escolha o elemento do herói (setas ou os botões < >).
4. Um jogador clica em **CRIAR SALA (HOST)** e vai para a **sala de espera** (v1.31). No Windows, se o firewall perguntar, permita o acesso. Com o **Radmin VPN**, marque também redes **Públicas** (o Radmin costuma entrar como rede pública): se já respondeu antes, libere o `masmorra.exe` em "Permitir um aplicativo pelo Firewall do Windows".
5. Os outros escolhem **MULTIPLAYER** e a sala aparece sozinha em **SALAS NA REDE** ("Sala de NOME-DO-COMPUTADOR"): é só clicar nela. O jogo procura as salas da rede de casa e da rede do Radmin VPN; ninguém precisa digitar IP. Para ninguém de fora entrar, usem uma rede do Radmin com senha.
6. Se a sala não aparecer, digite no campo de baixo o IP mostrado na sala de espera do host (o do Radmin começa com 26.). Vírgula vira ponto e Ctrl+V cola o IP (no Radmin: botão direito no computador → Copiar endereço IP).
7. Na sala de espera aparecem as 4 vagas, com a cor e o elemento de cada um. Com pelo menos **2 jogadores**, o host clica em **PRONTO** (ou Enter) e a partida começa para todos.
8. Para testar no mesmo computador, abra duas instâncias do executável: uma cria a sala e a outra a encontra na lista (ou usa `127.0.0.1`).

A conexão foi projetada para rede local confiável. Redes distintas podem requerer uma VPN privada que permita conexão por IP; não há matchmaking, servidor central, autenticação, criptografia ou travessia automática de NAT. Não exponha a porta diretamente à internet. Se o host encerrar a sala, os clientes voltam ao menu após a mensagem de desconexão. Entrar novamente cria um personagem novo, sem recuperar o inventário anterior.

## Controles do cooperativo

| Tecla | Função |
| --- | --- |
| WASD / setas | Movimento contínuo, inclusive diagonais; o herói olha para onde anda |
| 1 a 4 | Usar cada golpe, na direção para onde o herói olha (v1.29) |
| Espaço | Rolar: ~2,6 casas, invencível durante a rolada (v1.29) |
| Q | Usar uma poção individual |
| E por 2 segundos | Reanimar um aliado caído que esteja próximo |
| R | Descer: todos os jogadores vivos devem segurar R perto da escada; derrotar os chefes do andar primeiro |
| Esc | Sair da sala |

**v1.29 (combate de ação):** no menu da sala, cada jogador escolhe o elemento do herói (setas ou os botões < >). Ele começa com Golpe, Escudo e o golpe inicial do elemento e, subindo de nível, aprende os golpes do elemento como no solo. Cada tipo de golpe tem formato e alcance próprios (corte em leque, projétil que voa, coluna que surge à frente, feixe que atravessa, chicote, nuvem em cone, relâmpago no monstro mais perto, grito em volta). O PP virou tempo de recarga e o dano usa a eficácia dos elementos. Os monstros usam os golpes da espécie e marcam a área em vermelho antes de atacar: dá para rolar para fora. As regras dos golpes ficam em `src/acao.h/.cpp`. **v1.30:** cada golpe tem a sua animação no mapa (`src/grafico/golpes_no_mapa.cpp`): chamas subindo, estilhaços de gelo, jato d'água ondulado, raios caindo do alto, nuvens de pó, garras, mordidas, teia, escudo...

Cada jogador tem cor, vida, nível, poções e ouro próprios. Os jogadores recebem XP compartilhado por monstros derrotados. Poções e ouro são coletados por proximidade; apenas um jogador recebe cada item. O ouro é um contador, sem loja nesta versão. A campanha cooperativa usa o gerador, as espécies, os chefes e os sprites do jogo original, mas usa uma tela própria e combate de ação em tempo real, não por turnos. Portas trancadas e caixas foram simplificadas, e os itens originais são convertidos em poções ou ouro. As missões, NPCs, sistema completo de equipamento, ranking, conquistas e saves do solo não fazem parte do cooperativo beta. O solo e seu save continuam separados. A vitória é derrotar o chefe final; a derrota ocorre se todos estiverem caídos ao mesmo tempo.

## Dificuldade proporcional

| Jogadores | Vida de cada monstro | Dano de cada monstro |
| --- | ---: | ---: |
| 1 | 100% | 100% |
| 2 | 145% | 112% |
| 3 | 190% | 124% |
| 4 | 235% | 136% |

Os valores são relativos à base do modo cooperativo, não à campanha solo. A vida aumenta mais que o dano para permitir que a equipe ataque junta sem que os inimigos eliminem um jogador com poucos golpes. Os bônus são lineares e valem também para os chefes. A vida restante é recalculada proporcionalmente, com arredondamento inteiro, quando alguém entra ou sai. O dano é calculado a cada ataque. A dificuldade é ajustável nas funções `escalaVida` e `escalaDano` em `src/grafico/coop_mundo.h`.

## Como foi implementado

### 1. Separação entre jogo solo e cooperativo

O código original contém `Jogo::jogador`, uma única estrutura de jogador, e as batalhas por turnos interrompem a exploração. Para preservar esse modo, o novo cooperativo tem um estado independente: `Coop::Mundo`, com quatro posições para `Heroi`, monstros `Inimigo`, itens `Drop` e o mapa original. O host gera cada andar com `iniciarJogo` e `voltarAoComecoDoAndar`, copia o mapa e converte as criaturas existentes. O menu foi alterado em `menu_principal.h`, `menu_principal.cpp` e `main.cpp` para abrir o novo modo sem apagar a partida solo.

### 2. Rede cliente-servidor (host autoritativo)

`coop_rede.h` / `coop_rede.cpp` implementam sockets TCP não bloqueantes, usando Winsock no Windows e sockets POSIX em Linux/macOS. O host abre a porta 27855 e aceita até três clientes. A conexão TCP fornece entrega ordenada e confiável; o jogo não depende de biblioteca de rede externa.

O cliente envia direção e botões, cerca de 30 vezes por segundo: `dx`, `dy`, `flags`. O host valida os valores e executa o movimento, combate, coleta e transições de andar. Nenhum cliente envia sua própria vida ou posição como verdade. Cerca de 20 vezes por segundo, o host transmite um snapshot completo (mapa, jogadores, inimigos, itens, andar e resultado). Os dados são codificados campo a campo em inteiros de 32 bits em ordem de rede, com tamanho de mensagem e versão de protocolo. Isso evita enviar ponteiros ou depender do layout interno das structs. A leitura suporta mensagens fragmentadas e valida índices, tipos, tamanhos e comandos.

    Cliente 1 -- comandos --> Host <-- comandos -- Cliente 2
    Cliente 1 <-- estado  --- Host --- estado  --> Cliente 2

Se os comandos de um cliente param, seu movimento é zerado após 0,4 s. Após 5 s sem comandos, ele é removido. Se o host não responde, o cliente encerra a conexão após aproximadamente 6 s. Não há recuperação de sessão, migração de host ou proteção contra acesso de pessoas que conheçam o IP na rede.

### 3. Movimento e combate

`coop_mundo.h` mantém as coordenadas dos heróis em `float`. Cada quadro: direção normalizada × velocidade × tempo. Isso impede diagonais mais rápidas. A colisão verifica o corpo em quatro pontos e tenta os eixos separadamente, permitindo deslizar pelas paredes. A visão, os mapas de distância BFS e as fichas dos inimigos reutilizam funções do projeto. O ataque usa alcance e recarga; a IA procura jogadores próximos, segue caminhos válidos e aplica dano no host. O cliente interpola a posição que recebe para suavizar a animação, sem previsão local. Isso pode causar atraso perceptível em redes lentas.

### 4. Escala de dificuldade

```cpp
int escalaVida(int n) { return 100 + 45 * (std::clamp(n, 1, 4) - 1); }
int escalaDano(int n) { return 100 + 12 * (std::clamp(n, 1, 4) - 1); }
```

Exemplo: um monstro de 100 HP e 25 de dano passa a ter 190 HP e aproximadamente 31 de dano com três jogadores. A função `balancear` usa a vida-base e a proporção de vida restante para evitar curar totalmente um monstro quando o tamanho da equipe muda.

### 5. Arquivos modificados e adicionados

- `src/grafico/coop.cpp`: menu da sala, comunicação, comandos de teclado, desenho e interpolação.
- `src/grafico/coop_mundo.h`: regras do novo modo, escalonamento, simulação, serialização.
- `src/grafico/coop_rede.h` e `.cpp`: camada de sockets e mensagens.
- `src/grafico/main.cpp`, `menu_principal.cpp` e `.h`: opção Multiplayer no menu original.
- `CMakeLists.txt` e `compilar_windows.bat`: inclusão dos novos arquivos e vínculo com `ws2_32` no Windows.
- `tests/coop_test.cpp`: testes automatizados do mundo e da rede local.

## Validação realizada e pendências

Foram compiladas e executadas as regras de cooperação junto da lógica original em Linux (usando as implementações de terminal para as funções gráficas não necessárias aos testes). Passaram os testes de escala 1–4, preservação da vida relativa, comandos inválidos, serialização e leitura de snapshot, acesso às escadas dos 13 andares e existência do chefe final na semente 12345, movimento diagonal, colisão, reanimação, morte única do inimigo, recompensa compartilhada, transição de andar em equipe e troca de mensagens em uma conexão TCP real de loopback, incluindo desconexão. Foi feita verificação de sintaxe C++17 dos novos arquivos gráficos e da integração com o menu, sem erros. Não foi compilado um executável Windows nem executada a interface gráfica neste ambiente; também não houve teste real com quatro PCs, latência externa ou partida completa. O balanceamento é inicial e precisa de teste jogando. Portanto, esta é uma versão beta, não uma versão final validada em produção.

Para reproduzir os testes em Linux, a partir da pasta do projeto:

```sh
g++ -std=c++17 -O0 -Isrc -pthread tests/coop_test.cpp src/*.cpp src/console/tela.cpp src/console/terminal.cpp src/console/sem_som.cpp src/grafico/coop_rede.cpp -o /tmp/coop_test
/tmp/coop_test
```
