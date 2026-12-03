// tela.h
// -----------------------------------------------------------------------------
// O que a lógica do jogo pede para a parte gráfica (src/grafico/): desenhar o
// mapa, as telas (mochila, ficha, diário...), as cenas e as falas, e os
// efeitos rápidos no mapa. A lógica não sabe nada de raylib; os testes
// automáticos usam tests/sem_tela.cpp, em que tudo isto não faz nada.
// -----------------------------------------------------------------------------
#pragma once

#include <string>
#include <vector>

struct Jogo;
struct Criacao;

const int TELA_COLUNAS = 80;
const int TELA_LINHAS = 24;

// O tamanho mínimo da janela, em "colunas" e "linhas" de texto (herança da
// versão de console; a janela gráfica sempre cabe) e o pedaço do mapa da
// câmera antiga (ainda usado por posicaoDaCamera).
const int CAMERA_LARGURA = 39;
const int CAMERA_ALTURA = 21;

void desenharJogo(const Jogo& jogo);

// Célula do mapa que aparece no canto superior esquerdo da câmera.
void posicaoDaCamera(const Jogo& jogo, int& cameraX, int& cameraY);
void desenharAjuda(const Jogo& jogo);
// Fala de uma pessoa da masmorra (npc = índice em andar.npcs). Na versão
// gráfica: um balão perto dela no mapa, com o texto aparecendo letra por
// letra. As linhas vazias separam os "balões" (um parágrafo por vez).
void mostrarFala(const Jogo& jogo, int npc, const std::vector<std::string>& linhas);
// v1.36 (multiplayer): sem parar o jogo de ninguém. Um painel com a escolha
// (a resposta volta em responderAoNpc) e a loja do comerciante "npc" para o
// herói ativo (na tela dele, se ele joga de outro computador).
void escolhaSemPausa(const Jogo& jogo, int npc, const std::string& titulo, const std::vector<std::string>& opcoes,
                     const std::vector<std::string>& descricoes);
void abrirLojaSemPausa(Jogo& jogo, int npc);
// A história do começo. Na versão gráfica: tela escura, uma cena para cada
// parágrafo e o texto aparecendo letra por letra, como alguém contando.
void mostrarHistoria(const Jogo& jogo, const std::vector<std::string>& linhas);

// CENAS (câmera, faixas de cinema, sons e falas)
// O gnomo vigia sopra a corneta (gnomo = índice no andar). A 1a vez ele ri e
// foge; a 2a, ri e fica. O som e o efeito da corneta tocam dentro da cena.
void cenaDaCorneta(const Jogo& jogo, int gnomo, bool primeira);
// O Senhor das Profundezas aparece. Depois dela, a luta começa ali mesmo.
void cenaDoChefe(const Jogo& jogo, int chefe, const std::vector<std::string>& falas, bool primeira);
// v1.24: entrou na sala de um mini-chefe: o portão fecha, ele e os ajudantes
// acordam, aparece o nome dele e a fala (na primeira vez; depois, curta).
// v1.25: a ficha (tecla C). Mostra os atributos e o que eles dão; devolve o
// atributo escolhido para ganhar um ponto, ou -1 para fechar. "cursor" guarda
// o atributo marcado entre uma chamada e outra.
int escolherNaFicha(const Jogo& jogo, int& cursor);

// Mochila (I): devolve a ação escolhida e o tipo de item ou posição do golpe.
// Mostra também o equipamento e os golpes (e abre mesmo com a mochila vazia).
struct EscolhaMochila {
    enum Tipo { FECHAR, USAR, LARGAR, TROCAR, ESQUECER } tipo = FECHAR;
    int a = -1, b = -1, esperado = -1;
};
EscolhaMochila escolherNaMochila(const Jogo& jogo, const std::vector<int>& tipos, int& cursor);
bool mochilaMostraEquipamento();

// v1.27: o pergaminho com 4 golpes já sabidos: qual esquecer para aprender
// "golpeNovo"? Devolve a posição do golpe (0 a 3) ou -1 para não aprender.
// A versão gráfica mostra os golpes com elemento, poder, recarga e formato.
// doNivel = true: o golpe veio de subir de nível (v1.33), não de um pergaminho.
int escolherGolpeParaEsquecer(const Jogo& jogo, int golpeNovo, bool doNivel = false);

// v1.25: o Tab (na janela gráfica, o Tab é lido direto do teclado e isto
// não faz nada; sobrou da versão de console).
void alternarMapaInteiro();

// v1.26: o Diário (tecla J): missões e anotações (ver diario.h).
void mostrarDiario(const Jogo& jogo);

// v1.26: todas as conquistas (menu principal; jogo pode ser nullptr).
void mostrarConquistas(const Jogo* jogo);

void cenaDoMiniChefe(const Jogo& jogo, int chefe, bool primeira);
// O final, depois de vencer o chefe (como a história do começo).
void mostrarFinal(const Jogo& jogo, const std::vector<std::string>& linhas);

// Zoom do mapa (teclas + e -, Ctrl + roda do mouse).
void mudarZoomDoMapa(int passo);
// Bestiário (tecla E no jogo e botão do menu). Com jogo = nullptr (menu),
// não mostra o elemento de cada espécie na partida.
void mostrarBestiario(const Jogo* jogo);
void desenharHistorico(const Jogo& jogo);
enum EfeitoNoMapa { EFEITO_ARMADILHA, EFEITO_ESPINHOS, EFEITO_ITEM, EFEITO_CAIXA, EFEITO_ATORDOAR, EFEITO_CURA,
                   EFEITO_MOEDAS, EFEITO_LAVA, EFEITO_CORNETA };
// Efeito rápido numa célula do mapa (não trava o jogo). "valor" depende do
// efeito: dano da armadilha, tipo do item, vida recuperada...
void efeitoNoMapa(const Jogo& jogo, int efeito, int x, int y, int valor);

// Fim da partida: derrota (vidas acabaram) ou vitória (chefe derrotado),
// com a pontuação e o ranking.
void desenharMorte(const Jogo& jogo);

// Tela de criação do personagem (Etapa 6).
void desenharCriacao(const Criacao& criacao);

// Página de texto com título (história, conversas com NPCs, como jogar...).
void desenharPagina(const std::string& titulo, const std::vector<std::string>& linhas,
                    const std::string& rodape);

// Caixa no meio da tela com uma lista de opções (a "cursor" fica destacada).
void desenharMenuEmCaixa(const std::string& titulo, const std::vector<std::string>& opcoes,
                         const std::string& descricao, int cursor);

// Caixa de dica no meio do mapa (dicas.h). "travada": as teclas ainda não
// valem (mostra uma barrinha em vez do "aperte uma tecla").
void desenharDica(const Jogo& jogo, const std::string& titulo, const std::string& texto, bool travada);

// Mostra um aviso no meio da tela (ex.: janela pequena demais).
void desenharAviso(const std::string& linha1, const std::string& linha2);
