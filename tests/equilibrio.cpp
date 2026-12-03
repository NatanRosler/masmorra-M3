// Teste de equilíbrio (v1.35): um "bot" joga a partida inteira, do andar 1 ao
// 13, com o combate de ação, em cada dificuldade, e conta onde ele perde as
// vidas. Não é um teste de passa/falha: serve para ver se o jogo está difícil
// ou fácil demais depois de mexer nos números.
//
// Para rodar no Linux, a partir da pasta do projeto (leva alguns minutos):
//   g++ -std=c++17 -O2 -Isrc tests/equilibrio.cpp tests/sem_tela.cpp src/*.cpp -o /tmp/equilibrio
//   /tmp/equilibrio            (5 partidas por dificuldade)
//   /tmp/equilibrio 10         (10 partidas por dificuldade)
//   /tmp/equilibrio 10 60      (e um bot que desvia mais: 60% em vez de 25%)
//   DIF=1 /tmp/equilibrio 20   (só uma dificuldade: 0 Fácil, 1 Médio, 2 Difícil)
//   DEPURAR=1 ...              (mostra cada desmaio e quanto de vida o chefe tinha)
//   RASTRO=12 ...              (a cada 10 s no andar 12: onde estão o herói e o alvo)
//
// Resultado da v1.35 (20 partidas): Fácil 100% de vitórias, Médio ~85%,
// Difícil ~60%. Quem mais derruba é o Golem de Magma (andar 12), o
// Necromante (andar 9) e o Senhor das Profundezas (andar 13).
//
// O bot joga "direito", mas sem esperteza: caça os monstros do andar, usa o
// golpe que mais tira vida no alcance, rola para sair das marcas vermelhas
// quando o golpe está para sair (nem sempre consegue), bebe poção com pouca
// vida, descansa entre as lutas, desvia da lava e desce a escada quando o
// andar fica limpo.
#include "jogo.h"
#include "combate.h"
#include "monstros.h"
#include "itens.h"
#include "mapa.h"
#include "dificuldade.h"
#include "sala_do_chefe.h"
#include "terminal.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

static Jogo jogo;
static int distancia[MAPA_ALTURA][MAPA_LARGURA];

namespace {

const int PASSO_MS = 50;
// O bot é um jogador "médio": vê a marca vermelha e rola a tempo só em parte
// das vezes (cada tique de 50 ms em que a marca está para sair).
int chanceDeDesviar = 25;

bool doGrupoDoChefe(const Monstro& m) {
    return m.guarda || (tipoDe(m).especial & (CHEFE | MINI_CHEFE));
}

// Dá um passo na direção (dx, dy) (como a tela faz ao cruzar a casa).
bool passo(int dx, int dy, bool rolando = false) {
    static const int TECLAS[3][3] = { { TECLA_HOME, TECLA_CIMA, TECLA_PAGE_UP },
                                      { TECLA_ESQUERDA, 0, TECLA_DIREITA },
                                      { TECLA_END, TECLA_BAIXO, TECLA_PAGE_DOWN } };
    if (!dx && !dy) return false;
    if (jogo.esperaDoJogadorMs > 0 && !rolando) return false;   // a velocidade do herói
    int x = jogo.jogador.x, y = jogo.jogador.y;
    if (rolando) jogo.esperaDoJogadorMs = 0;
    processarTecla(jogo, TECLAS[dy + 1][dx + 1]);
    return jogo.jogador.x != x || jogo.jogador.y != y;
}

// Distâncias até (x, y) sem pisar na lava (como uma pessoa faria). Se não
// houver caminho assim, usa o caminho normal.
void distanciasSemLava(const Mapa& mapa, int x, int y) {
    for (auto& linha : distancia) for (int& d : linha) d = INALCANCAVEL;
    static int fila[MAPA_ALTURA * MAPA_LARGURA];
    int ini = 0, fim = 0;
    distancia[y][x] = 0;
    fila[fim++] = y * MAPA_LARGURA + x;
    while (ini < fim) {
        int cx = fila[ini] % MAPA_LARGURA, cy = fila[ini] / MAPA_LARGURA;
        ini++;
        for (int d = 0; d < 8; d++) {
            int nx = cx + DIRECOES_DX[d], ny = cy + DIRECOES_DY[d];
            if (!dentroDoMapa(nx, ny) || distancia[ny][nx] != INALCANCAVEL || mapa.celulas[ny][nx] == LAVA) continue;
            if (!podeMover(mapa, nx, ny, -DIRECOES_DX[d], -DIRECOES_DY[d])) continue;
            distancia[ny][nx] = distancia[cy][cx] + 1;
            fila[fim++] = ny * MAPA_LARGURA + nx;
        }
    }
    if (distancia[jogo.jogador.y][jogo.jogador.x] == INALCANCAVEL) calcularDistancias(mapa, x, y, distancia);
}

// Um passo pelo caminho mais curto até (x, y).
bool irAte(int x, int y) {
    const Mapa& mapa = mapaAtual(jogo);
    distanciasSemLava(mapa, x, y);
    int hx = jogo.jogador.x, hy = jogo.jogador.y;
    int melhor = distancia[hy][hx], bx = 0, by = 0;
    for (int d = 0; d < 8; d++) {
        int dx = DIRECOES_DX[d], dy = DIRECOES_DY[d];
        int nx = hx + dx, ny = hy + dy;
        if (!dentroDoMapa(nx, ny) || !podeMover(mapa, hx, hy, dx, dy)) continue;
        if (monstroEm(andarAtual(jogo), nx, ny) >= 0 && !(nx == x && ny == y)) continue;
        int v = distancia[ny][nx];
        if (v != INALCANCAVEL && (melhor == INALCANCAVEL || v < melhor)) { melhor = v; bx = dx; by = dy; }
    }
    return passo(bx, by);
}

// Alguma marca vermelha em cima do herói, prestes a sair? Devolve o monstro.
int perigo(float limite) {
    const Andar& a = andarAtual(jogo);
    const Combate::Heroi& h = Combate::estado().heroi;
    for (int i = 0; i < a.numMonstros; i++) {
        const Combate::MonstroEmCombate& mc = Combate::estado().monstros[i];
        if (!a.monstros[i].vivo || mc.preparando <= 0 || mc.preparando > limite || mc.golpeAtual < 0) continue;
        if (Combate::golpeEmSiMesmo(mc.golpeAtual) || GOLPES[mc.golpeAtual].poder <= 0) continue;
        Acao::Alcance ar = Acao::alcanceDoGolpe(mc.golpeAtual);
        float cx = mc.ax, cy = mc.ay;
        if (ar.area == Acao::A_CIRCULO) { ar.distancia = 0; cx = mc.alvoX; cy = mc.alvoY; }
        if (Acao::dentroDaArea(ar, cx, cy, mc.adx, mc.ady, h.x, h.y)) return i;
    }
    return -1;
}

// O golpe que mais tira vida do monstro "alvo" e que já alcança (-1 = nenhum).
int melhorGolpe(int alvo, float d) {
    const Jogador& j = jogo.jogador;
    const Monstro& m = andarAtual(jogo).monstros[alvo];
    const Combate::Heroi& h = Combate::estado().heroi;
    int melhor = -1;
    float valor = 0;
    for (int s = 0; s < j.numGolpes; s++) {
        if (!Combate::golpePronto(jogo, s)) continue;
        int g = j.golpes[s];
        const Golpe& G = GOLPES[g];
        float v = 0;
        if (Combate::golpeEmSiMesmo(g)) {
            if (G.efeito == CURAR && j.vida * 10 < j.vidaMaxima * 6) v = 200;
            else if (G.efeito == SOBE_ATAQUE && h.efeito.forte <= 0 && d < 3) v = 45;
            else if (G.efeito == SOBE_DEFESA && g == G_ESCUDO && h.escudoErguido <= 0 && perigo(1.0f) >= 0) v = 60;
            else if (G.efeito == FOCO && !h.focado && d < 3) v = 30;
        } else if (d <= Combate::alcanceUtil(g) * 0.95f) {
            int efic = eficacia(G.elemento, (Elemento)Combate::elementoDoMonstro(jogo, alvo));
            if (G.poder > 0) {
                v = G.poder * efic / 2.0f * (G.elemento == j.elemento ? 1.3f : 1.0f);
                if (G.efeito == DOIS_GOLPES) v *= 2;
                if (G.efeito == TRES_GOLPES) v *= 3;
            } else if (Combate::estado().monstros[alvo].efeito.status == SEM_STATUS) v = 25;
        }
        (void)m;
        if (v > valor) { valor = v; melhor = s; }
    }
    return melhor;
}

// Monstros que o bot desistiu de alcançar neste andar (atrás de uma porta
// trancada, por exemplo).
bool inalcancavel[MAX_MONSTROS];

// O monstro a caçar: o mais perto pelo caminho (o grupo do chefe por último).
int escolherAlvo(bool incluirChefes) {
    const Andar& a = andarAtual(jogo);
    calcularDistancias(a.mapa, jogo.jogador.x, jogo.jogador.y, distancia);
    int melhor = -1, menor = 1 << 30;
    for (int i = 0; i < a.numMonstros; i++) {
        const Monstro& m = a.monstros[i];
        if (!m.vivo || inalcancavel[i]) continue;
        if (doGrupoDoChefe(m) && !incluirChefes && m.estado != CACANDO) continue;
        int d = distancia[m.y][m.x];
        if (d == INALCANCAVEL) {
            // A casa do monstro em si não conta: um vizinho alcançável basta.
            for (int k = 0; k < 8; k++) {
                int nx = m.x + DIRECOES_DX[k], ny = m.y + DIRECOES_DY[k];
                if (dentroDoMapa(nx, ny) && distancia[ny][nx] != INALCANCAVEL) d = std::min(d == INALCANCAVEL ? 1 << 30 : d, distancia[ny][nx] + 1);
            }
            if (d == INALCANCAVEL) continue;
        }
        if (m.estado == CACANDO) d -= 20;   // quem já vem atrás de você primeiro
        if (d < menor) { menor = d; melhor = i; }
    }
    return melhor;
}

void equiparMelhores() {
    Jogador& j = jogo.jogador;
    for (int t = 0; t < NUM_TIPOS_DE_ITEM; t++) {
        if (j.mochila[t] <= 0) continue;
        const TipoItem& it = TIPOS_DE_ITEM[t];
        if (it.categoria == ARMA && (!j.arma || it.bonusAtaque > j.arma->bonusAtaque)) usarItem(jogo, t);
        if (it.categoria == ESCUDO && (!j.escudo || it.bonusDefesa > j.escudo->bonusDefesa)) usarItem(jogo, t);
        if (it.categoria == PERGAMINHO) usarItem(jogo, t);
    }
}

struct Relatorio {
    long long danoRecebido = 0, golpesRecebidos = 0, esquivas = 0;
    int pocoes = 0, mortos = 0;
    std::string mortes;   // "9:sombra 12:lava"...
    bool venceu = false;
    int andarFinal = 1, nivelFinal = 0, vidasPerdidas = 0;
    int vidasNoAndar[NUM_ANDARES + 1] = {};
    int nivelAoChegar[NUM_ANDARES + 1] = {};
    long long minutos = 0;
};

Relatorio jogarUmaPartida(int dificuldade, uint32_t semente) {
    definirDificuldade(dificuldade);
    iniciarJogo(jogo, semente);
    jogo.modoAutomatico = true;
    // Elementos variados: cada semente começa com um.
    Jogador& j = jogo.jogador;
    j.elemento = (Elemento)(semente % NUM_ELEMENTOS);
    j.golpes[2] = golpeInicialDoElemento(j.elemento);
    recalcularAtributos(j);
    j.vida = j.vidaMaxima;
    Combate::reiniciar(jogo);

    Relatorio r;
    int andar = 0, vidas = j.vidas;
    long long chegouEm = 0, parouEm = 0;
    int ultimoX = -1, ultimoY = -1, tentando = 0;
    float menorVidaDoChefe = 1.0f;   // a menor vida do chefe (em fração) nesta tentativa
    while (!jogo.morto && !jogo.venceu && jogo.tempoMs < 4LL * 60 * 60 * 1000) {
        if (jogo.andar != andar) {
            andar = jogo.andar;
            r.nivelAoChegar[andar] = j.nivel;
            chegouEm = jogo.tempoMs;
            for (bool& b : inalcancavel) b = false;
            equiparMelhores();
        }
        if (j.vidas < vidas) {
            r.vidasNoAndar[andar] += vidas - j.vidas;
            vidas = j.vidas;
            r.mortes += " " + std::to_string(andar) + ":" + (jogo.algoz >= 0 ? TIPOS_DE_MONSTRO[jogo.algoz].nome : "armadilha/lava");
            if (getenv("DEPURAR")) {
                int c = chefeDaSala(andarAtual(jogo));
                std::printf("    [desmaio] andar %d, nível %d, %s; chefe %s com %.0f%% da vida, poções %d\n", andar, j.nivel,
                            jogo.algoz >= 0 ? TIPOS_DE_MONSTRO[jogo.algoz].nome : "armadilha/lava", c >= 0 ? tipoDe(andarAtual(jogo).monstros[c]).nome : "-",
                            menorVidaDoChefe * 100, j.mochila[I_POCAO_DE_VIDA] + j.mochila[I_POCAO_GRANDE]);
            }
            jogo.algoz = -1;
            menorVidaDoChefe = 1.0f;
        }
        {
            int c = chefeDaSala(andarAtual(jogo));
            if (c >= 0 && andarAtual(jogo).monstros[c].estado == CACANDO)
                menorVidaDoChefe = std::min(menorVidaDoChefe, (float)andarAtual(jogo).monstros[c].vida / vidaMaximaDoMonstro(andarAtual(jogo).monstros[c]));
        }
        Combate::Heroi& h = Combate::estado().heroi;

        // 1. Desviar: a marca vai sair em cima dele.
        int p = perigo(0.3f);
        if (p >= 0 && h.rolarCd <= 0 && sortear(jogo.sorte, 1, 100) <= chanceDeDesviar) {
            const Combate::MonstroEmCombate& mc = Combate::estado().monstros[p];
            float lado = sortear(jogo.sorte, 0, 1) ? 1.0f : -1.0f;
            // O rolamento leva o herói umas 2 casas (na tela, main.cpp anda junto).
            // Para o lado da lava, não: rola para o outro.
            int rx = (int)std::lround(-mc.ady * lado), ry = (int)std::lround(mc.adx * lado);
            const Mapa& mp = mapaAtual(jogo);
            if (dentroDoMapa(j.x + rx, j.y + ry) && mp.celulas[j.y + ry][j.x + rx] == LAVA) { lado = -lado; rx = -rx; ry = -ry; }
            Combate::rolar(jogo, -mc.ady * lado, mc.adx * lado);
            if (passo(rx, ry, true)) passo(rx, ry, true);
            else if (passo(-rx, -ry, true)) passo(-rx, -ry, true);
        }
        // 2. Poção com pouca vida.
        if (j.vida * 100 < j.vidaMaxima * 35 && Combate::beberPocao(jogo)) r.pocoes++;

        // 3. Lutar com o monstro mais perto (ou ir atrás dele).
        bool limpo = true;
        for (int i = 0; i < andarAtual(jogo).numMonstros; i++) {
            const Monstro& m = andarAtual(jogo).monstros[i];
            if (m.vivo && !doGrupoDoChefe(m)) limpo = false;
        }
        bool demorou = jogo.tempoMs - chegouEm > 8LL * 60 * 1000;
        int alvo = escolherAlvo(limpo || demorou || andar == NUM_ANDARES);
        bool cacando = false;
        for (int i = 0; i < andarAtual(jogo).numMonstros; i++)
            if (andarAtual(jogo).monstros[i].vivo && andarAtual(jogo).monstros[i].estado == CACANDO) cacando = true;
        // Quem já está no alcance de um golpe apanha primeiro (mesmo que não seja o alvo).
        {
            const Andar& a = andarAtual(jogo);
            int perto = -1;
            float menor = 1e9f;
            for (int i = 0; i < a.numMonstros; i++) {
                const Monstro& m = a.monstros[i];
                float d = std::hypot(m.x - h.x, m.y - h.y);
                if (m.vivo && d < menor && d < 6 && Acao::linhaLivre(a.mapa, h.x, h.y, (float)m.x, (float)m.y)) { menor = d; perto = i; }
            }
            int s = perto >= 0 ? melhorGolpe(perto, menor) : -1;
            if (s >= 0) {
                Combate::escolherGolpe(jogo, s);
                Combate::usarGolpe(jogo, (float)a.monstros[perto].x, (float)a.monstros[perto].y);
            }
        }
        if (alvo >= 0 && !(demorou && !doGrupoDoChefe(andarAtual(jogo).monstros[alvo]) && !cacando)) {
            const Monstro& m = andarAtual(jogo).monstros[alvo];
            float d = std::hypot(m.x - h.x, m.y - h.y);
            // Só atira se a linha estiver livre (senão o golpe bate na parede).
            bool livre = Acao::linhaLivre(mapaAtual(jogo), h.x, h.y, (float)m.x, (float)m.y);
            int s = livre ? melhorGolpe(alvo, d) : -1;
            if (s >= 0) {
                Combate::escolherGolpe(jogo, s);
                Combate::usarGolpe(jogo, (float)m.x, (float)m.y);
            } else if (!cacando && j.vida * 10 < j.vidaMaxima * 7 && !jogo.descansando) {
                processarTecla(jogo, 'z');   // descansa antes de ir atrás dele
            } else if (!jogo.descansando && (d > 1.5f || !livre)) {
                if (irAte(m.x, m.y)) tentando = 0;
                else if ((tentando += PASSO_MS) > 5000 && jogo.esperaDoJogadorMs <= 0 && !doGrupoDoChefe(m)) { inalcancavel[alvo] = true; tentando = 0; }
            }
        } else if (!jogo.descansando) {
            // 4. Andar limpo (ou cansou de caçar): descansa e desce.
            if (j.vida < j.vidaMaxima && !cacando) processarTecla(jogo, 'z');
            else {
                const Escadas& e = andarAtual(jogo).escadas;
                if (e.temDescida) irAte(e.desceX, e.desceY);
            }
        }
        if (getenv("RASTRO") && andar == atoi(getenv("RASTRO")) && jogo.tempoMs % 10000 < PASSO_MS) {
            int c = chefeDaSala(andarAtual(jogo));
            std::printf("      t=%llds herói (%d,%d) vida %d/%d alvo %d chefe %d (%d,%d) vida %d ign %d status %d\n", (long long)(jogo.tempoMs / 1000), j.x, j.y, j.vida, j.vidaMaxima, alvo, c,
                        c >= 0 ? andarAtual(jogo).monstros[c].x : 0, c >= 0 ? andarAtual(jogo).monstros[c].y : 0, c >= 0 ? andarAtual(jogo).monstros[c].vida : 0,
                        c >= 0 ? (int)inalcancavel[c] : 0, h.efeito.status);
            if (alvo >= 0) {
                const Monstro& m = andarAtual(jogo).monstros[alvo];
                std::printf("        alvo %s (%d,%d) vida %d estado %d grupo %d; espera %d cacando %d desc %d tentando %d portao %d\n", tipoDe(m).nome, m.x, m.y, m.vida, (int)m.estado,
                            (int)doGrupoDoChefe(m), (int)jogo.esperaDoJogadorMs, (int)cacando, (int)jogo.descansando, tentando, (int)jogo.portaoFechado);
            }
        }
        // Preso num canto? Um passo ao acaso.
        if (j.x == ultimoX && j.y == ultimoY && !jogo.descansando && !cacando) {
            if (jogo.tempoMs - parouEm > 15000) { passo(sortear(jogo.sorte, -1, 1), sortear(jogo.sorte, -1, 1)); parouEm = jogo.tempoMs; }
        } else { ultimoX = j.x; ultimoY = j.y; parouEm = jogo.tempoMs; }

        Combate::posicaoExataDoHeroi(jogo, (float)j.x, (float)j.y);
        int pocoesAntes = j.mochila[I_POCAO_DE_VIDA] + j.mochila[I_POCAO_GRANDE];
        avancarTempo(jogo, PASSO_MS);
        (void)pocoesAntes;
        // Conta o que aconteceu com o herói (os eventos do combate).
        const Combate::Estado& E = Combate::estado();
        static int lido = 0;
        if (lido > E.ultimoEvento) lido = 0;
        for (int id = std::max(lido + 1, E.ultimoEvento - Combate::MAX_EVENTOS + 1); id <= E.ultimoEvento; id++) {
            const Combate::Evento& ev = E.eventos[id % Combate::MAX_EVENTOS];
            if (ev.id != id || !ev.noHeroi) continue;
            if (ev.tipo == Combate::EV_DANO && ev.golpe >= 0) { r.danoRecebido += ev.valor * 100 / std::max(1, j.vidaMaxima); r.golpesRecebidos++; }
            if (ev.tipo == Combate::EV_ERROU || ev.tipo == Combate::EV_BLOQUEIO) r.esquivas++;
        }
        lido = E.ultimoEvento;
    }
    if (j.vidas < vidas || jogo.morto) {
        r.vidasNoAndar[andar] += std::max(1, vidas - j.vidas);
        r.mortes += " " + std::to_string(andar) + ":" + (jogo.algoz >= 0 ? TIPOS_DE_MONSTRO[jogo.algoz].nome : "armadilha/lava");
    }
    r.venceu = jogo.venceu;
    r.andarFinal = jogo.andar;
    r.nivelFinal = j.nivel;
    for (int a = 1; a <= NUM_ANDARES; a++) r.vidasPerdidas += r.vidasNoAndar[a];
    r.minutos = jogo.tempoMs / 60000;
    r.mortos = jogo.monstrosMortos;
    return r;
}

}  // namespace

int main(int argc, char* argv[]) {
    int partidas = argc > 1 ? std::max(1, atoi(argv[1])) : 5;
    int primeira = argc > 3 ? atoi(argv[3]) : 0;   // para repetir uma partida só (depurar)
    if (argc > 2) chanceDeDesviar = atoi(argv[2]);
    for (int dif = FACIL; dif <= DIFICIL; dif++) {
        if (getenv("DIF") && atoi(getenv("DIF")) != dif) continue;
        int vitorias = 0;
        int vidasNoAndar[NUM_ANDARES + 1] = {};
        double somaDoAndar = 0, somaDoNivel = 0, somaDoTempo = 0;
        int nivelAoChegar[NUM_ANDARES + 1] = {}, chegaram[NUM_ANDARES + 1] = {};
        for (int k = 0; k < partidas; k++) {
            Relatorio r = jogarUmaPartida(dif, 1000 + 97 * (k + primeira));
            vitorias += r.venceu;
            somaDoAndar += r.andarFinal;
            somaDoNivel += r.nivelFinal;
            somaDoTempo += r.minutos;
            for (int a = 1; a <= NUM_ANDARES; a++) {
                vidasNoAndar[a] += r.vidasNoAndar[a];
                if (r.nivelAoChegar[a] > 0) { nivelAoChegar[a] += r.nivelAoChegar[a]; chegaram[a]++; }
            }
            std::printf("  %-8s partida %d: %s no andar %2d, nível %2d, %d vidas perdidas, %lld min; "
                        "%d monstros, %lld golpes levados (%lld%% da vida no total), %lld esquivas, %d poções\n",
                        DIFICULDADES[dif].nome, k + 1, r.venceu ? "VENCEU" : jogo.morto ? "perdeu" : "PRESO ", r.andarFinal, r.nivelFinal,
                        r.vidasPerdidas, r.minutos, r.mortos, r.golpesRecebidos, r.danoRecebido, r.esquivas, r.pocoes);
            if (!r.mortes.empty()) std::printf("      desmaios:%s\n", r.mortes.c_str());
            std::fflush(stdout);
        }
        std::printf("%s: %d de %d vitórias; andar médio %.1f, nível médio %.1f, %.0f min por partida\n",
                    DIFICULDADES[dif].nome, vitorias, partidas, somaDoAndar / partidas, somaDoNivel / partidas,
                    somaDoTempo / partidas);
        std::printf("  vidas perdidas por andar:");
        for (int a = 1; a <= NUM_ANDARES; a++) std::printf(" %d:%d", a, vidasNoAndar[a]);
        std::printf("\n  nível médio ao chegar:   ");
        for (int a = 1; a <= NUM_ANDARES; a++)
            if (chegaram[a]) std::printf(" %d:%.0f", a, (double)nivelAoChegar[a] / chegaram[a]);
        std::printf("\n\n");
    }
    return 0;
}
