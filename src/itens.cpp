// itens.cpp
#include "itens.h"
#include "multi.h"
#include "combate.h"
#include "som.h"
#include "tela.h"
#include "jogo.h"
#include "aleatorio.h"
#include "npcs.h"
#include "loja.h"
#include <cstdlib>
#include <utility>

// =============================================================================
// FICHAS DOS ITENS
// =============================================================================
// Cada linha preenche só os efeitos da sua categoria; o resto fica 0 / -1.
//   cura%  status recarrega | atq def vel vida | elem golpe | andares freq
const TipoItem TIPOS_DE_ITEM[NUM_TIPOS_DE_ITEM] = {
    // ---- Poções -----------------------------------------------------------------
    { "Poção de Vida", "uma", '!', { 235, 70, 90 }, POCAO,
      50, false, false,   0, 0, 0, 0,   -1, -1,   1, 13, 30,
      "Cura metade da vida máxima." },
    { "Poção Grande", "uma", '!', { 255, 120, 170 }, POCAO,
      100, false, false,  0, 0, 0, 0,   -1, -1,   3, 13, 5,
      "Cura toda a vida." },
    { "Antídoto", "um", '!', { 120, 225, 120 }, POCAO,
      0, true, false,     0, 0, 0, 0,   -1, -1,   1, 13, 12,
      "Tira o veneno, o fogo, a paralisia e a semente (também tira o ataque e a defesa baixos)." },
    { "Éter", "um", '!', { 110, 170, 255 }, POCAO,
      0, false, true,     0, 0, 0, 0,   -1, -1,   2, 13, 10,
      "Todos os golpes ficam prontos e, por 10 segundos, recarregam no dobro da velocidade; um escudo de energia tira 40% do dano que você leva." },

    // ---- Armas ------------------------------------------------------------------
    { "Adaga", "uma", ')', { 200, 200, 215 }, ARMA,
      0, false, false,    1, 0, 0, 0,   -1, -1,   1, 13, 0,
      "Ataque +1." },
    { "Espada Curta", "uma", ')', { 210, 210, 225 }, ARMA,
      0, false, false,    3, 0, 0, 0,   -1, -1,   1, 4, 5,
      "Ataque +3." },
    { "Machado", "um", ')', { 220, 220, 230 }, ARMA,
      0, false, false,    4, 0, 0, 0,   -1, -1,   3, 7, 4,
      "Ataque +4." },
    { "Espada Longa", "uma", ')', { 235, 235, 245 }, ARMA,
      0, false, false,    6, 0, 0, 0,   -1, -1,   6, 13, 3,
      "Ataque +6." },
    { "Espada de Fogo", "uma", ')', { 255, 130, 40 }, ARMA,
      0, false, false,    3, 0, 0, 0,   FOGO, -1,   2, 13, 2,
      "Ataque +3. Golpes de Fogo causam +25%. 10% de chance de queimar o alvo." },
    { "Tridente", "um", ')', { 60, 160, 255 }, ARMA,
      0, false, false,    3, 0, 0, 0,   AGUA, -1,   2, 13, 2,
      "Ataque +3. Golpes de Água causam +25%. 10% de chance de baixar a defesa do alvo." },
    { "Chicote de Espinhos", "um", ')', { 90, 200, 90 }, ARMA,
      0, false, false,    3, 0, 0, 0,   PLANTA, -1, 2, 13, 2,
      "Ataque +3. Golpes de Planta causam +25% e recuperam 5% da sua vida." },
    { "Adaga Venenosa", "uma", ')', { 175, 115, 225 }, ARMA,
      0, false, false,    3, 0, 0, 0,   VENENO, -1, 2, 13, 2,
      "Ataque +3. Golpes de Veneno causam +25%. 10% de chance de envenenar com qualquer golpe." },
    { "Martelo de Pedra", "um", ')', { 190, 150, 90 }, ARMA,
      0, false, false,    3, 0, 0, 0,   PEDRA, -1,  2, 13, 2,
      "Ataque +3. Golpes de Pedra causam +25%. 10% de chance de atordoar o alvo." },

    // ---- Escudos ----------------------------------------------------------------
    { "Escudo de Madeira", "um", ']', { 175, 130, 80 }, ESCUDO,
      0, false, false,    0, 2, 0, 0,   -1, -1,   1, 4, 5,
      "Defesa +2. Bloqueia 45% (5% sozinho)." },
    { "Escudo de Ferro", "um", ']', { 190, 190, 205 }, ESCUDO,
      0, false, false,    0, 4, 0, 0,   -1, -1,   3, 8, 4,
      "Defesa +4. Bloqueia 60% (8% sozinho)." },
    { "Escudo de Torre", "um", ']', { 150, 150, 175 }, ESCUDO,
      0, false, false,    0, 6, -3, 0,  -1, -1,   6, 13, 2,
      "Defesa +6, Velocidade -3. Bloqueia 75%." },

    // ---- Cristais (power-ups: efeito permanente ao pegar) -----------------------
    { "Cristal de Vida", "um", '*', { 255, 100, 140 }, CRISTAL,
      0, false, false,    0, 0, 0, 4,   -1, -1,   1, 13, 3,
      "Vida máxima +4 para sempre." },
    { "Cristal de Força", "um", '*', { 255, 130, 60 }, CRISTAL,
      0, false, false,    2, 0, 0, 0,   -1, -1,   1, 13, 3,
      "Ataque +2 para sempre." },
    { "Cristal de Ferro", "um", '*', { 165, 185, 210 }, CRISTAL,
      0, false, false,    0, 2, 0, 0,   -1, -1,   1, 13, 3,
      "Defesa +2 para sempre." },
    { "Pena do Vento", "uma", '*', { 180, 255, 230 }, CRISTAL,
      0, false, false,    0, 0, 2, 0,   -1, -1,   1, 13, 3,
      "Velocidade +2 para sempre." },

    // ---- Pergaminhos (ensinam um golpe) -----------------------------------------
    { "Pergaminho de Fogo", "um", '?', { 255, 170, 110 }, PERGAMINHO,
      0, false, false,    0, 0, 0, 0,   -1, G_LABAREDA,        2, 13, 3,
      "Ensina o próximo golpe de Fogo que você ainda não sabe." },
    { "Pergaminho de Água", "um", '?', { 140, 190, 255 }, PERGAMINHO,
      0, false, false,    0, 0, 0, 0,   -1, G_BOLHA_CURATIVA,  2, 13, 3,
      "Ensina o próximo golpe de Água que você ainda não sabe." },
    { "Pergaminho de Planta", "um", '?', { 150, 220, 140 }, PERGAMINHO,
      0, false, false,    0, 0, 0, 0,   -1, G_PO_DO_SONO,      2, 13, 3,
      "Ensina o próximo golpe de Planta que você ainda não sabe." },
    { "Pergaminho de Veneno", "um", '?', { 195, 160, 230 }, PERGAMINHO,
      0, false, false,    0, 0, 0, 0,   -1, G_NUVEM_TOXICA,    2, 13, 3,
      "Ensina o próximo golpe de Veneno que você ainda não sabe." },
    { "Pergaminho de Pedra", "um", '?', { 210, 180, 130 }, PERGAMINHO,
      0, false, false,    0, 0, 0, 0,   -1, G_MURALHA_DE_PEDRA, 2, 13, 3,
      "Ensina o próximo golpe de Pedra que você ainda não sabe." },

    // ---- Chave ------------------------------------------------------------------
    { "Chave", "uma", '-', { 255, 215, 0 }, CHAVE,
      0, false, false,    0, 0, 0, 0,   -1, -1,   1, 13, 0,
      "Abre a porta trancada da sala do tesouro." },

    // ---- Suporte (v1.17) --------------------------------------------------------
    // A mochila e a lanterna não aparecem soltas: vêm do tesouro, do baú
    // dourado ou do Garro. A bomba e o pergaminho do mapa também caem no chão.
    { "Mochila de Couro", "uma", '(', { 205, 140, 80 }, SUPORTE,
      0, false, false,    0, 0, 0, 0,   -1, -1,   1, 13, 0,
      "A mochila passa a levar 16 itens (+1 em cada limite). Vale a partida toda." },
    { "Lanterna", "uma", '(', { 255, 225, 120 }, SUPORTE,
      0, false, false,    0, 0, 0, 0,   -1, -1,   1, 13, 0,
      "+2 no raio de luz: você vê mais longe (e acha a sombra antes)." },
    { "Bomba de Fumaça", "uma", '(', { 150, 160, 185 }, SUPORTE,
      0, false, false,    0, 0, 0, 0,   -1, -1,   2, 13, 4,
      "Os monstros perdem você de vista por 5 segundos (menos o mini-chefe)." },
    { "Pergaminho do Mapa", "um", '?', { 240, 225, 170 }, SUPORTE,
      0, false, false,    0, 0, 0, 0,   -1, -1,   2, 13, 4,
      "Revela o andar inteiro: salas, escadas e surpresas (não os monstros)." },

    // ---- v1.23: armas e pergaminhos dos elementos novos ---------------------------
    { "Lança de Gelo", "uma", ')', { 150, 225, 250 }, ARMA,
      0, false, false,    3, 0, 0, 0,   GELO, -1,   4, 13, 2,
      "Ataque +3. Golpes de Gelo causam +25%. 10% de chance de congelar o alvo." },
    { "Martelo do Trovão", "um", ')', { 245, 210, 40 }, ARMA,
      0, false, false,    3, 0, 0, 0,   RAIO, -1,   2, 13, 2,
      "Ataque +3. Golpes de Raio causam +25%. 10% de chance de paralisar o alvo." },
    { "Foice das Trevas", "uma", ')', { 150, 130, 210 }, ARMA,
      0, false, false,    3, 0, 0, 0,   TREVAS, -1, 7, 13, 2,
      "Ataque +3. Golpes de Trevas causam +25%. Todo golpe suga 10% do dano em vida." },
    { "Cetro de Luz", "um", ')', { 255, 240, 170 }, ARMA,
      0, false, false,    3, 0, 0, 0,   LUZ, -1,    7, 13, 1,
      "Ataque +3. Golpes de Luz causam +25%. 10% de chance de ofuscar o alvo." },
    { "Pergaminho de Normal", "um", '?', { 230, 225, 210 }, PERGAMINHO,
      0, false, false,    0, 0, 0, 0,   -1, G_INVESTIDA,       2, 13, 3,
      "Ensina o próximo golpe de Normal que você ainda não sabe." },
    { "Pergaminho de Gelo", "um", '?', { 180, 230, 255 }, PERGAMINHO,
      0, false, false,    0, 0, 0, 0,   -1, G_ARMADURA_DE_GELO, 2, 13, 3,
      "Ensina o próximo golpe de Gelo que você ainda não sabe." },
    { "Pergaminho de Raio", "um", '?', { 250, 225, 110 }, PERGAMINHO,
      0, false, false,    0, 0, 0, 0,   -1, G_PASSO_DO_RAIO,   2, 13, 3,
      "Ensina o próximo golpe de Raio que você ainda não sabe." },
    { "Pergaminho de Trevas", "um", '?', { 170, 150, 215 }, PERGAMINHO,
      0, false, false,    0, 0, 0, 0,   -1, G_PAVOR,           2, 13, 3,
      "Ensina o próximo golpe de Trevas que você ainda não sabe." },
    { "Pergaminho de Luz", "um", '?', { 255, 245, 200 }, PERGAMINHO,
      0, false, false,    0, 0, 0, 0,   -1, G_CURA_DE_LUZ,     4, 13, 2,
      "Ensina o próximo golpe de Luz que você ainda não sabe." },
};

const int PERGAMINHO_DO_ELEMENTO[NUM_ELEMENTOS] = {
    I_PERGAMINHO_DE_NORMAL, I_PERGAMINHO_DE_FOGO, I_PERGAMINHO_DE_AGUA, I_PERGAMINHO_DE_PLANTA,
    I_PERGAMINHO_DE_VENENO, I_PERGAMINHO_DE_PEDRA, I_PERGAMINHO_DE_GELO, I_PERGAMINHO_DE_RAIO,
    I_PERGAMINHO_DE_TREVAS, I_PERGAMINHO_DE_LUZ,
};

std::string nomeComArtigo(int tipo) {
    return std::string(TIPOS_DE_ITEM[tipo].artigo) + " " + TIPOS_DE_ITEM[tipo].nome;
}

int itemEm(const Andar& andar, int x, int y) {
    for (int i = 0; i < andar.numItens; i++) {
        const ItemNoChao& item = andar.itens[i];
        if (item.ativo && item.x == x && item.y == y) return i;
    }
    return -1;
}

// =============================================================================
// ESPALHAR ITENS PELO ANDAR
// =============================================================================
// Sorteio com pesos entre os itens que aparecem neste andar.
static int sortearTipoDeItem(GeradorAleatorio& g, int numeroDoAndar) {
    int total = 0;
    for (int i = 0; i < NUM_TIPOS_DE_ITEM; i++) {
        const TipoItem& t = TIPOS_DE_ITEM[i];
        if (numeroDoAndar >= t.andarMinimo && numeroDoAndar <= t.andarMaximo) total += t.frequencia;
    }
    int r = sortear(g, 1, total);
    for (int i = 0; i < NUM_TIPOS_DE_ITEM; i++) {
        const TipoItem& t = TIPOS_DE_ITEM[i];
        if (numeroDoAndar < t.andarMinimo || numeroDoAndar > t.andarMaximo) continue;
        r -= t.frequencia;
        if (r <= 0) return i;
    }
    return I_POCAO_DE_VIDA;
}

// Uma arma ou um escudo bom para o tesouro: do andar atual até 2 andares à frente.
static int sortearEquipamento(GeradorAleatorio& g, int numeroDoAndar) {
    int candidatos[NUM_TIPOS_DE_ITEM];
    int qtd = 0;
    for (int i = 0; i < NUM_TIPOS_DE_ITEM; i++) {
        const TipoItem& t = TIPOS_DE_ITEM[i];
        bool ehEquipamento = (t.categoria == ARMA || t.categoria == ESCUDO);
        if (ehEquipamento && t.frequencia > 0 &&
            t.andarMinimo <= numeroDoAndar + 2 && t.andarMaximo >= numeroDoAndar) {
            candidatos[qtd++] = i;
        }
    }
    return candidatos[sortear(g, 0, qtd - 1)];
}

static void colocarItem(Andar& andar, int tipo, int x, int y) {
    if (andar.numItens >= MAX_ITENS_NO_CHAO) return;
    ItemNoChao& item = andar.itens[andar.numItens++];
    item.ativo = true;
    item.tipo = tipo;
    item.x = x;
    item.y = y;
    item.visto = false;
}

// Sorteia uma célula de chão livre cuja distância (no mapa de distâncias dado)
// esteja entre "minima" e infinito. Devolve false se não achar.
static bool sortearLugar(const Andar& andar, GeradorAleatorio& g,
                         const int distancia[MAPA_ALTURA][MAPA_LARGURA], int minima,
                         int& x, int& y) {
    for (int tentativa = 0; tentativa < 500; tentativa++) {
        x = sortear(g, 1, MAPA_LARGURA - 2);
        y = sortear(g, 1, MAPA_ALTURA - 2);
        if (andar.mapa.celulas[y][x] != CHAO || andar.zonaSegura[y][x]) continue;
        if (distancia[y][x] == INALCANCAVEL || distancia[y][x] < minima) continue;
        if (itemEm(andar, x, y) >= 0 || monstroEm(andar, x, y) >= 0) continue;
        return true;
    }
    return false;
}

void espalharItens(Andar& andar, int numeroDoAndar, uint32_t semente) {
    GeradorAleatorio g;
    iniciarGerador(g, semente);
    andar.numItens = 0;

    // Distâncias a partir da chegada. A porta trancada bloqueia o caminho,
    // então nada daqui cai dentro da sala do tesouro.
    static int distancia[MAPA_ALTURA][MAPA_LARGURA];
    calcularDistancias(andar.mapa, andar.escadas.chegadaSobeX, andar.escadas.chegadaSobeY, distancia);

    // 1. Itens comuns pelo andar.
    int quantos = sortear(g, 2, 4);
    for (int i = 0; i < quantos; i++) {
        int tipo = sortearTipoDeItem(g, numeroDoAndar);
        int x, y;
        if (sortearLugar(andar, g, distancia, 4, x, y)) colocarItem(andar, tipo, x, y);
    }

    // 2. Sala do tesouro: um equipamento bom, um cristal e às vezes uma Poção Grande.
    if (!andar.tesouro.existe) return;
    static int dentro[MAPA_ALTURA][MAPA_LARGURA];
    calcularDistancias(andar.mapa, andar.tesouro.dentroX, andar.tesouro.dentroY, dentro);

    int premios[3];
    int numPremios = 0;
    premios[numPremios++] = sortearEquipamento(g, numeroDoAndar);
    premios[numPremios++] = I_CRISTAL_DE_VIDA + sortear(g, 0, 3);
    // O terceiro prêmio: às vezes uma Poção Grande, às vezes um item de
    // suporte (a mochila e a lanterna só aparecem até o jogador ter uma;
    // se já tiver, ao pegar ela vira moedas).
    int r = sortear(g, 1, 100);
    if (r <= 30) premios[numPremios++] = I_POCAO_GRANDE;
    else if (r <= 45) premios[numPremios++] = (numeroDoAndar <= 5) ? I_MOCHILA_DE_COURO : I_LANTERNA;
    else if (r <= 65) premios[numPremios++] = chance(g, 50) ? I_BOMBA_DE_FUMACA : I_PERGAMINHO_DO_MAPA;
    for (int i = 0; i < numPremios; i++) {
        int x, y;
        if (sortearLugar(andar, g, dentro, 0, x, y)) colocarItem(andar, premios[i], x, y);
    }

    // 3. A chave: metade das vezes fica com um monstro (que a deixa ao ser
    //    derrotado); senão, fica no chão, longe da chegada. No andar do
    //    Borin não há chave: ele mesmo destranca a porta.
    if (numeroDoAndar == FICHAS_DOS_NPCS[NPC_MINEIRO].andar) return;
    if (andar.numMonstros > 0 && chance(g, 50)) {
        andar.monstros[sortear(g, 0, andar.numMonstros - 1)].carregaChave = true;
        return;
    }
    int x, y;
    if (sortearLugar(andar, g, distancia, 8, x, y) || sortearLugar(andar, g, distancia, 0, x, y)) {
        colocarItem(andar, I_CHAVE, x, y);
    }
}

// =============================================================================
// PEGAR, EQUIPAR E USAR
// =============================================================================
static std::string textoDosBonus(const TipoItem& t) {
    std::string s;
    if (t.bonusVida)       s += " Vida máxima +" + std::to_string(t.bonusVida) + ".";
    if (t.bonusAtaque)     s += " Ataque +" + std::to_string(t.bonusAtaque) + ".";
    if (t.bonusDefesa)     s += " Defesa +" + std::to_string(t.bonusDefesa) + ".";
    if (t.bonusVelocidade) s += " Velocidade +" + std::to_string(t.bonusVelocidade) + ".";
    return s;
}

// =============================================================================
// LIMITES DA MOCHILA
// =============================================================================
// "uma poção" -> "Uma poção" (os artigos começam com letra sem acento).
static std::string comMaiusculaInicial(std::string texto) {
    if (!texto.empty() && texto[0] >= 'a' && texto[0] <= 'z') texto[0] = (char)(texto[0] - 'a' + 'A');
    return texto;
}

bool usaNaHora(int tipo) {
    return TIPOS_DE_ITEM[tipo].categoria == CRISTAL || tipo == I_MOCHILA_DE_COURO || tipo == I_LANTERNA;
}

int limiteDaMochila(const Jogador& j) {
    return j.mochilaDeCouro ? 16 : LIMITE_DA_MOCHILA;
}

int limiteDoItem(const Jogador& j, int tipo) {
    if (tipo == I_CHAVE || usaNaHora(tipo)) return 99;   // não ocupam espaço
    int limite = 1;   // armas, escudos e pergaminhos de reserva: um de cada
    switch (tipo) {
        case I_POCAO_DE_VIDA:     limite = 6; break;
        case I_POCAO_GRANDE:
        case I_ANTIDOTO:
        case I_ETER:              limite = 3; break;
        case I_BOMBA_DE_FUMACA:
        case I_PERGAMINHO_DO_MAPA: limite = 2; break;
    }
    return j.mochilaDeCouro ? limite + 1 : limite;
}

int itensNaMochila(const Jogador& j) {
    int total = 0;
    for (int i = 0; i < NUM_TIPOS_DE_ITEM; i++) {
        if (i != I_CHAVE) total += j.mochila[i];
    }
    return total;
}

bool cabeNaMochila(const Jogador& j, int tipo) {
    if (tipo == I_CHAVE || usaNaHora(tipo)) return true;
    return j.mochila[tipo] < limiteDoItem(j, tipo) && itensNaMochila(j) < limiteDaMochila(j);
}

std::string motivoDeNaoCaber(const Jogador& j, int tipo) {
    if (j.mochila[tipo] >= limiteDoItem(j, tipo)) {
        return "Você já carrega o máximo de " + std::string(TIPOS_DE_ITEM[tipo].nome) + " (" +
               std::to_string(j.mochila[tipo]) + "/" + std::to_string(limiteDoItem(j, tipo)) + ").";
    }
    return "A mochila está cheia (" + std::to_string(itensNaMochila(j)) + "/" +
           std::to_string(limiteDaMochila(j)) + ").";
}

// Deixa um item no chão em (x, y) ou, se já houver outro ali, numa célula vizinha.
static void largarNoChao(Jogo& jogo, int tipo, int x, int y) {
    Andar& andar = andarAtual(jogo);
    for (int d = -1; d < 8; d++) {
        int nx = (d < 0) ? x : x + DIRECOES_DX[d], ny = (d < 0) ? y : y + DIRECOES_DY[d];
        if (!dentroDoMapa(nx, ny) || andar.mapa.celulas[ny][nx] != CHAO || itemEm(andar, nx, ny) >= 0) continue;
        // Reaproveita uma vaga de item já pego; senão, usa uma nova.
        int vaga = -1;
        for (int i = 0; i < andar.numItens && vaga < 0; i++) if (!andar.itens[i].ativo) vaga = i;
        if (vaga < 0) {
            if (andar.numItens >= MAX_ITENS_NO_CHAO) return;
            vaga = andar.numItens++;
        }
        ItemNoChao& item = andar.itens[vaga];
        tocarSom(SOM_LARGAR);
        item.ativo = true;
        item.tipo = tipo;
        item.x = nx;
        item.y = ny;
        item.visto = true;
        return;
    }
}

// Largar voluntariamente ao lado (não sob os pés, para não recolher na hora).
// Só desconta da mochila depois de encontrar espaço alcançável no chão.
bool largarItemDaMochila(Jogo& jogo, int tipo) {
    Jogador& j = jogo.jogador;
    if (tipo < 0 || tipo >= NUM_TIPOS_DE_ITEM || j.mochila[tipo] <= 0) return false;
    if (tipo == I_CHAVE || usaNaHora(tipo)) {
        adicionarMensagem(jogo, "Este item não pode ser largado."); return false;
    }
    Andar& a = andarAtual(jogo);
    int vaga = -1;
    for (int i = 0; i < a.numItens; ++i) if (!a.itens[i].ativo) { vaga = i; break; }
    if (vaga < 0 && a.numItens < MAX_ITENS_NO_CHAO) vaga = a.numItens;
    if (vaga >= 0) for (int d = 0; d < 8; ++d) {
        int dx = DIRECOES_DX[d], dy = DIRECOES_DY[d];
        int x = j.x + dx, y = j.y + dy;
        if (!podeMover(a.mapa, j.x, j.y, dx, dy) || a.mapa.celulas[y][x] != CHAO ||
            itemEm(a, x, y) >= 0 || monstroEm(a, x, y) >= 0 || Multi::heroiNaCasa(jogo, x, y)) continue;
        if (vaga == a.numItens) ++a.numItens;
        a.itens[vaga] = {true, tipo, x, y, true};
        --j.mochila[tipo];
        tocarSom(SOM_LARGAR);
        adicionarMensagem(jogo, "Você largou " + nomeComArtigo(tipo) + " no chão.");
        return true;
    }
    adicionarMensagem(jogo, "Não há espaço livre para largar este item. Ele continua na mochila.");
    return false;
}

bool trocarGolpesDaMochila(Jogo& jogo, int de, int para, int esperado) {
    Jogador& j = jogo.jogador;
    if (de < 0 || para < 0 || de >= j.numGolpes || para >= j.numGolpes || de == para || j.golpes[de] != esperado) return false;
    auto& h = Combate::estado().heroi;
    std::swap(j.golpes[de], j.golpes[para]);
    // A recarga acompanha o golpe: reorganizar não reinicia o tempo.
    std::swap(h.recarga[de], h.recarga[para]);
    std::swap(h.recargaTotal[de], h.recargaTotal[para]);
    if (h.selecionado == de) h.selecionado = para;
    else if (h.selecionado == para) h.selecionado = de;
    adicionarMensagem(jogo, "Golpes reorganizados.");
    return true;
}

bool esquecerGolpeDaMochila(Jogo& jogo, int slot, int esperado) {
    Jogador& j = jogo.jogador;
    if (slot < 0 || slot >= j.numGolpes || j.golpes[slot] != esperado) return false;
    bool outroAtaque = false;
    for (int i = 0; i < j.numGolpes; ++i) if (i != slot && GOLPES[j.golpes[i]].poder > 0) outroAtaque = true;
    if (!outroAtaque) { adicionarMensagem(jogo, "Mantenha pelo menos um golpe de ataque."); return false; }
    auto& h = Combate::estado().heroi;
    std::string nome = GOLPES[j.golpes[slot]].nome;
    for (int i = slot; i + 1 < j.numGolpes; ++i) {
        j.golpes[i] = j.golpes[i+1];
        h.recarga[i] = h.recarga[i+1]; h.recargaTotal[i] = h.recargaTotal[i+1];
    }
    --j.numGolpes;
    j.golpes[j.numGolpes] = 0;
    h.recarga[j.numGolpes] = h.recargaTotal[j.numGolpes] = 0;
    if (h.selecionado > slot) --h.selecionado;
    if (h.selecionado >= j.numGolpes) h.selecionado = j.numGolpes - 1;
    adicionarMensagem(jogo, "Você esqueceu " + nome + ".");
    return true;
}

void guardarOuLargar(Jogo& jogo, int tipo) {
    Jogador& j = jogo.jogador;
    if (TIPOS_DE_ITEM[tipo].categoria == CRISTAL) { absorverCristal(jogo, tipo); return; }
    if (usaNaHora(tipo)) { ganharItemPermanente(jogo, tipo); return; }
    if (cabeNaMochila(j, tipo)) {
        j.mochila[tipo]++;
        return;
    }
    largarNoChao(jogo, tipo, j.x, j.y);
    adicionarMensagem(jogo, motivoDeNaoCaber(j, tipo) + " " + comMaiusculaInicial(nomeComArtigo(tipo)) +
                            " ficou no chão.");
}

int chanceDeBloqueio(const TipoItem* escudo, bool erguido) {
    if (escudo == &TIPOS_DE_ITEM[I_ESCUDO_DE_MADEIRA]) return erguido ? 45 : 5;
    if (escudo == &TIPOS_DE_ITEM[I_ESCUDO_DE_FERRO])   return erguido ? 60 : 8;
    if (escudo == &TIPOS_DE_ITEM[I_ESCUDO_DE_TORRE])   return erguido ? 75 : 12;
    return erguido ? 30 : 0;   // sem escudo: só o braço
}

void equipar(Jogo& jogo, int tipo) {
    Jogador& j = jogo.jogador;
    const TipoItem* novo = &TIPOS_DE_ITEM[tipo];

    // "lugar" é um ponteiro PARA o ponteiro da mão certa (arma ou escudo):
    // assim o mesmo código serve para os dois.
    const TipoItem** lugar = (novo->categoria == ARMA) ? &j.arma : &j.escudo;
    if (*lugar == novo) {
        adicionarMensagem(jogo, "Você já está usando " + nomeComArtigo(tipo) + ".");
        return;
    }
    // O item que estava na mão volta para a mochila (ou para o chão, se não
    // couber). A subtração de ponteiros dá a posição dele na tabela (o seu IdItem).
    j.mochila[tipo]--;
    if (*lugar != nullptr) guardarOuLargar(jogo, (int)(*lugar - TIPOS_DE_ITEM));
    *lugar = novo;

    int vidaMaximaAntes = j.vidaMaxima;
    recalcularAtributos(j);
    j.vida += j.vidaMaxima - vidaMaximaAntes;
    tocarSom(novo->categoria == ARMA ? SOM_EQUIPAR_ARMA : SOM_EQUIPAR_ESCUDO);
    adicionarMensagem(jogo, "Você equipou " + nomeComArtigo(tipo) + ".");
}

void absorverCristal(Jogo& jogo, int tipo) {
    Jogador& j = jogo.jogador;
    const TipoItem& t = TIPOS_DE_ITEM[tipo];
    j.bonusVida += t.bonusVida;
    j.bonusAtaque += t.bonusAtaque;
    j.bonusDefesa += t.bonusDefesa;
    j.bonusVelocidade += t.bonusVelocidade;
    int vidaMaximaAntes = j.vidaMaxima;
    recalcularAtributos(j);
    j.vida += j.vidaMaxima - vidaMaximaAntes;
    tocarSom(SOM_CRISTAL);
    adicionarMensagem(jogo, "Você absorve " + nomeComArtigo(tipo) + "!" + textoDosBonus(t), MSG_BOA);
}

void ganharItemPermanente(Jogo& jogo, int tipo) {
    Jogador& j = jogo.jogador;
    bool& tem = (tipo == I_MOCHILA_DE_COURO) ? j.mochilaDeCouro : j.lanterna;
    if (tem) {
        // Já tinha uma: o Garro pagaria por ela, então vira moedas na hora.
        int moedas = precoDeVenda(tipo);
        j.moedas += moedas;
        tocarSom(SOM_MOEDAS);
        adicionarMensagem(jogo, "Você já tem " + nomeComArtigo(tipo) + ": esta vale " + std::to_string(moedas) +
                                " moedas.", MSG_BOA);
        return;
    }
    tem = true;
    tocarSom(SOM_ITEM_ESPECIAL);
    if (tipo == I_MOCHILA_DE_COURO) {
        adicionarMensagem(jogo, "Mochila de Couro! Agora cabem " + std::to_string(limiteDaMochila(j)) +
                                " itens, e cada tipo leva um a mais.", MSG_BOA);
    } else {
        atualizarVisao(jogo);
        adicionarMensagem(jogo, "Lanterna! A sua luz chega mais longe.", MSG_BOA);
    }
}

void revelarOAndar(Jogo& jogo) {
    Andar& a = andarAtual(jogo);
    // Tudo que encosta em algo passável aparece na memória do mapa.
    for (int y = 0; y < MAPA_ALTURA; y++) {
        for (int x = 0; x < MAPA_LARGURA; x++) {
            if (ehPassavel(a.mapa, x, y) || ehVisivelComoParede(a.mapa, x, y) ||
                a.mapa.celulas[y][x] == PORTA_TRANCADA) {
                a.descoberto[y][x] = true;
            }
        }
    }
    for (int i = 0; i < a.numItens; i++) {
        if (a.itens[i].ativo) a.itens[i].visto = true;
    }
}

void pegarItensDoChao(Jogo& jogo) {
    Andar& andar = andarAtual(jogo);
    Jogador& j = jogo.jogador;
    int indice = itemEm(andar, j.x, j.y);
    if (indice < 0) return;

    ItemNoChao& item = andar.itens[indice];
    const TipoItem& t = TIPOS_DE_ITEM[item.tipo];

    // Mochila: cada item tem um máximo, e a mochila toda também.
    if (!cabeNaMochila(j, item.tipo)) {
        bool cheiaDeTudo = j.mochila[item.tipo] < limiteDoItem(j, item.tipo);
        // (No multiplayer, sem a tela: ela pararia o jogo; dá para largar
        // algo pela mochila e passar de novo por cima.)
        if (!cheiaDeTudo || jogo.modoAutomatico || Multi::ligado()) {
            adicionarMensagem(jogo, motivoDeNaoCaber(j, item.tipo) + " " +
                                    comMaiusculaInicial(nomeComArtigo(item.tipo)) + " fica no chão.");
            return;
        }
        // Mochila cheia: o jogador pode largar outra coisa aqui para pegar este item.
        std::vector<int> tipos;
        std::vector<std::string> opcoes, descricoes;
        for (int i = 0; i < NUM_TIPOS_DE_ITEM; i++) {
            if (i == I_CHAVE || j.mochila[i] <= 0) continue;
            tipos.push_back(i);
            opcoes.push_back("Largar " + std::string(TIPOS_DE_ITEM[i].nome) + "  (tenho " + std::to_string(j.mochila[i]) + ")");
            descricoes.push_back(descricaoDoItem(jogo.jogador, i) + "  |  Fica no chão no lugar de " +
                                 nomeComArtigo(item.tipo) + ".");
        }
        opcoes.push_back("Deixar " + std::string(t.nome) + " no chão");
        descricoes.push_back(descricaoDoItem(jogo.jogador, item.tipo) + "  |  Você pode voltar e pegar depois.");
        int escolha = escolherEmCaixa(jogo, "MOCHILA CHEIA (" + std::to_string(itensNaMochila(j)) + "/" +
                                      std::to_string(limiteDaMochila(j)) + "): pegar " + t.nome + "?",
                                      opcoes, descricoes, (int)opcoes.size() - 1);
        if (escolha < 0 || escolha >= (int)tipos.size()) {
            adicionarMensagem(jogo, comMaiusculaInicial(nomeComArtigo(item.tipo)) + " fica no chão.");
            return;
        }
        // Troca: o item escolhido vai para o chão, no mesmo lugar.
        int largado = tipos[escolha];
        int pegou = item.tipo;
        j.mochila[largado]--;
        j.mochila[pegou]++;
        item.tipo = largado;
        item.visto = true;
        jogo.itensColetados++;
        tocarSom(SOM_ITEM);
        efeitoNoMapa(jogo, EFEITO_ITEM, item.x, item.y, pegou);
        adicionarMensagem(jogo, "Você largou " + nomeComArtigo(largado) + " e pegou " + nomeComArtigo(pegou) + ".");
        const TipoItem& novo = TIPOS_DE_ITEM[pegou];
        if (novo.categoria == ARMA && (j.arma == nullptr || novo.bonusAtaque > j.arma->bonusAtaque)) equipar(jogo, pegou);
        if (novo.categoria == ESCUDO && j.escudo == nullptr) equipar(jogo, pegou);
        return;
    }
    item.ativo = false;
    jogo.itensColetados++;
    tocarSom(SOM_ITEM);
    efeitoNoMapa(jogo, EFEITO_ITEM, item.x, item.y, item.tipo);

    // Cristais, a mochila e a lanterna fazem efeito na hora e para sempre.
    if (t.categoria == CRISTAL) {
        absorverCristal(jogo, item.tipo);
        return;
    }
    if (usaNaHora(item.tipo)) {
        ganharItemPermanente(jogo, item.tipo);
        return;
    }

    j.mochila[item.tipo]++;
    adicionarMensagem(jogo, "Você pegou " + nomeComArtigo(item.tipo) + ".");

    // Equipa sozinho se for melhor que o que está na mão (ou se a mão está vazia).
    if (t.categoria == ARMA && (j.arma == nullptr || t.bonusAtaque > j.arma->bonusAtaque)) {
        equipar(jogo, item.tipo);
    }
    if (t.categoria == ESCUDO && j.escudo == nullptr) {
        equipar(jogo, item.tipo);
    }
    if (t.categoria == CHAVE) revelarPortaDoTesouro(jogo);
}

// Direção aproximada de (dx, dy) em palavras ("ao norte", "a sudeste"...).
static std::string direcaoEmPalavras(int dx, int dy) {
    // No mapa, y cresce para baixo (sul). Um eixo só conta se for relevante.
    bool norte = dy < 0 && -dy * 2 >= std::abs(dx), sul = dy > 0 && dy * 2 >= std::abs(dx);
    bool leste = dx > 0 && dx * 2 >= std::abs(dy), oeste = dx < 0 && -dx * 2 >= std::abs(dy);
    if (norte && leste) return "a nordeste";
    if (norte && oeste) return "a noroeste";
    if (sul && leste) return "a sudeste";
    if (sul && oeste) return "a sudoeste";
    if (norte) return "ao norte";
    if (sul) return "ao sul";
    if (leste) return "a leste";
    return "a oeste";
}

void revelarPortaDoTesouro(Jogo& jogo) {
    Andar& andar = andarAtual(jogo);
    const SalaDoTesouro& t = andar.tesouro;
    if (!t.existe || andar.mapa.celulas[t.portaY][t.portaX] != PORTA_TRANCADA) {
        adicionarMensagem(jogo, "A chave abre a porta trancada deste andar!", MSG_BOA);
        return;
    }
    // A porta (e as paredes em volta) passam a aparecer no mapa.
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++)
            if (dentroDoMapa(t.portaX + dx, t.portaY + dy)) andar.descoberto[t.portaY + dy][t.portaX + dx] = true;
    adicionarMensagem(jogo, "A chave brilha... a porta do tesouro fica " +
                            direcaoEmPalavras(t.portaX - jogo.jogador.x, t.portaY - jogo.jogador.y) +
                            "! (marcada no mapa)", MSG_BOA);
}

// Pergaminho: ensina um golpe (se já souber 4, pergunta qual esquecer).
// v1.24.1: de que elemento é o pergaminho (-1 = não é de elemento).
int elementoDoPergaminho(int tipo) {
    for (int e = 0; e < NUM_ELEMENTOS; e++) if (PERGAMINHO_DO_ELEMENTO[e] == tipo) return e;
    return -1;
}

std::string descricaoDoItem(const Jogador& j, int tipo) {
    std::string d = TIPOS_DE_ITEM[tipo].descricao;
    int e = elementoDoPergaminho(tipo);
    if (e < 0) return d;
    // "  |  " separa a segunda linha da caixa (o que ele ensina para você).
    std::string elemento = NOMES_DOS_ELEMENTOS[e];
    d = "Ensina o próximo golpe de " + elemento + " que você ainda não sabe.  |  ";
    int golpe = proximoGolpeDaSequencia((Elemento)e, j.golpes, j.numGolpes, true);
    if (golpe < 0) return d + "Você já sabe todos os golpes de " + elemento + ".";
    d += "Para você: " + std::string(GOLPES[golpe].nome);
    // E o que vem depois (lendo outro pergaminho igual).
    int sequencia[5];
    int n = sequenciaDoElemento((Elemento)e, sequencia);
    for (int k = 0; k + 1 < n; k++)
        if (sequencia[k] == golpe) return d + " (depois: " + GOLPES[sequencia[k + 1]].nome + ").";
    return d + " (o último de " + elemento + ").";
}

static bool ensinarGolpe(Jogo& jogo, int golpe, int pergaminho) {
    Jogador& j = jogo.jogador;
    std::string nomeGolpe = GOLPES[golpe].nome;
    for (int s = 0; s < j.numGolpes; s++) {
        if (j.golpes[s] == golpe) {
            adicionarMensagem(jogo, "Você já sabe " + nomeGolpe + ".");
            return false;
        }
    }
    int lugar = j.numGolpes;
    // v1.36 (multiplayer): sem tela que pare o jogo. O golpe fica esperando a
    // escolha (tecla G); se ele não aprender, o pergaminho volta.
    if (j.numGolpes >= MAX_GOLPES && Multi::ligado()) {
        auto& fila = Multi::sessao().p[Multi::ativo()].golpesNovos;
        for (const auto& g : fila)
            if (g.golpe == golpe) {
                adicionarMensagem(jogo, nomeGolpe + " já está esperando a sua escolha (tecla G).");
                return false;
            }
        fila.push_back({ golpe, pergaminho });
        adicionarMensagem(jogo, "Golpe novo: " + nomeGolpe + "! Você já sabe 4: aperte G para escolher se aprende.", MSG_BOA);
        return true;
    }
    if (j.numGolpes >= MAX_GOLPES) {
        lugar = escolherGolpeParaEsquecer(jogo, golpe);   // v1.27: tela com os detalhes dos golpes
        if (lugar < 0 || lugar >= j.numGolpes) {
            adicionarMensagem(jogo, "Você guardou o pergaminho.");
            return false;
        }
        adicionarMensagem(jogo, "Você esqueceu " + std::string(GOLPES[j.golpes[lugar]].nome) + ".");
    } else {
        j.numGolpes++;
    }
    j.golpes[lugar] = golpe;
    Combate::estado().heroi.recarga[lugar] = 0;   // o golpe novo já vem pronto
    adicionarMensagem(jogo, "Você aprendeu " + nomeGolpe + "!", MSG_BOA);
    return true;
}

// v1.36 (multiplayer): o jogador escolheu (tecla G) o que fazer com um golpe
// novo que estava esperando: "lugar" é o golpe que ele esquece (-1 = não
// aprende; o pergaminho, se veio de um, volta para a mochila).
void resolverGolpeNovo(Jogo& jogo, int golpe, int lugar) {
    if (!Multi::ligado()) return;
    auto& fila = Multi::sessao().p[Multi::ativo()].golpesNovos;
    int k = -1;
    for (int i = 0; i < (int)fila.size(); i++)
        if (fila[i].golpe == golpe) k = i;
    if (k < 0) return;
    int pergaminho = fila[k].pergaminho;
    fila.erase(fila.begin() + k);
    Jogador& j = jogo.jogador;
    std::string nome = GOLPES[golpe].nome;
    for (int s = 0; s < j.numGolpes; s++)
        if (j.golpes[s] == golpe) return;   // (já aprendeu por outro caminho)
    if (lugar == j.numGolpes && j.numGolpes < MAX_GOLPES) {
        j.golpes[j.numGolpes] = golpe;
        Combate::estado().heroi.recarga[j.numGolpes] = Combate::estado().heroi.recargaTotal[j.numGolpes] = 0;
        ++j.numGolpes;
        adicionarMensagem(jogo, "Você aprendeu " + nome + "!", MSG_BOA);
        return;
    }
    if (lugar < 0 || lugar >= j.numGolpes) {
        if (pergaminho >= 0) {
            adicionarMensagem(jogo, "Você não aprendeu " + nome + " e guardou o pergaminho.");
            guardarOuLargar(jogo, pergaminho);
        } else {
            adicionarMensagem(jogo, "Você não aprendeu " + nome + ".");
        }
        return;
    }
    std::string antigo = GOLPES[j.golpes[lugar]].nome;
    j.golpes[lugar] = golpe;
    Combate::estado().heroi.recarga[lugar] = 0;   // o golpe novo já vem pronto
    adicionarMensagem(jogo, "Você esqueceu " + antigo + " e aprendeu " + nome + "!", MSG_BOA);
}

bool usarItem(Jogo& jogo, int tipo) {
    Jogador& j = jogo.jogador;
    const TipoItem& t = TIPOS_DE_ITEM[tipo];
    if (j.mochila[tipo] <= 0) return false;

    switch (t.categoria) {
        case ARMA:
        case ESCUDO:
            equipar(jogo, tipo);
            return true;

        case PERGAMINHO: {
            // v1.24.1: ensina o próximo golpe da sequência do elemento.
            int e = elementoDoPergaminho(tipo);
            int golpe = e >= 0 ? proximoGolpeDaSequencia((Elemento)e, j.golpes, j.numGolpes, true) : t.golpeEnsinado;
            if (golpe < 0) {
                adicionarMensagem(jogo, "Você já sabe todos os golpes de " + std::string(NOMES_DOS_ELEMENTOS[e]) + ".");
                return false;
            }
            if (!ensinarGolpe(jogo, golpe, tipo)) return false;
            j.mochila[tipo]--;
            return true;
        }

        case CHAVE:
            adicionarMensagem(jogo, "Ande até uma porta trancada para usar a chave.");
            return false;

        case CRISTAL:
            return false; // cristais nunca ficam na mochila

        case SUPORTE:
            if (tipo == I_PERGAMINHO_DO_MAPA) {
                revelarOAndar(jogo);
                j.mochila[tipo]--;
                tocarSom(SOM_PERGAMINHO);
                adicionarMensagem(jogo, "Você lê o Pergaminho do Mapa: o andar inteiro aparece no mapa!", MSG_BOA);
                return true;
            }
            if (tipo == I_BOMBA_DE_FUMACA) {   // v1.33: os monstros te perdem de vista por 5 segundos
                Combate::bombaDeFumaca(jogo);
                j.mochila[tipo]--;
                adicionarMensagem(jogo, "Puf! Uma nuvem de fumaça: os monstros perderam você de vista.", MSG_BOA);
                return true;
            }
            return false;

        case POCAO:
            if (t.curaPorcento > 0) {
                // v1.33: a poção também tira o efeito de status (veneno, fogo...).
                bool comStatus = Combate::estado().heroi.efeito.status != SEM_STATUS;
                if (j.vida >= j.vidaMaxima && !comStatus) {
                    adicionarMensagem(jogo, "Sua vida já está cheia.");
                    return false;
                }
                int antes = j.vida;
                tocarSom(SOM_CURA);
                j.vida += j.vidaMaxima * t.curaPorcento / 100;
                if (j.vida > j.vidaMaxima) j.vida = j.vidaMaxima;
                Combate::curarStatusDoHeroi(jogo);
                efeitoNoMapa(jogo, EFEITO_CURA, j.x, j.y, j.vida - antes);
                adicionarMensagem(jogo, "Você bebe " + nomeComArtigo(tipo) + " e recupera "
                                        + std::to_string(j.vida - antes) + " de vida.");
            } else if (t.recarregaGolpes) {
                // v1.36: o Éter deixa os golpes prontos e, por 10 s, recarga em
                // dobro e um escudo que tira 40% do dano.
                tocarSom(SOM_ETER);
                Combate::beberEter(jogo);
                adicionarMensagem(jogo, "Você bebe " + nomeComArtigo(tipo) + ": golpes prontos, recarga em dobro e um escudo por 10 segundos!");
            } else {
                // Antídoto: tira o status (e a semente e os golpes que enfraquecem).
                if (!Combate::curarStatusDoHeroi(jogo)) {
                    adicionarMensagem(jogo, "Você não está sob nenhum efeito.");
                    return false;
                }
                tocarSom(SOM_ANTIDOTO);
                adicionarMensagem(jogo, "Você bebe " + nomeComArtigo(tipo) + ". Você se sente bem de novo!", MSG_BOA);
            }
            j.mochila[tipo]--;
            return true;
    }
    return false;
}
