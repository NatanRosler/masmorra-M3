#pragma once
// =============================================================================
// MUNDO DO MODO COOPERATIVO (v1.28)
// =============================================================================
// O cooperativo é um modo separado do solo: em vez de Jogo (com um herói só e
// batalhas por turnos), usa Coop::Mundo, com até 4 heróis andando livres e
// combate em tempo real. Do jogo original ele reaproveita o gerador de andares,
// as espécies de monstros, os chefes, a visão e os caminhos (BFS).
//
// Quem manda é o HOST: só ele roda Mundo::atualizar(). Os clientes mandam as
// teclas (Entrada) e recebem o mundo inteiro de volta (snapshot) ~20x/s.
// =============================================================================
#include "jogo.h"
#include "coop_rede.h"
#include <array>
#include <cmath>
#include <algorithm>
namespace Coop {
constexpr int MAXP = 4,             // jogadores na sala
    PROTOCOLO = 20261202;           // muda se o formato das mensagens mudar

// Posição contínua -> casa do mapa (o centro da casa 3 é 3.0).
inline int casa(float x) {
    return (int)std::floor(x + 0.5f);
}
inline float dist(float x, float y, float a, float b) {
    return std::hypot(x - a, y - b);
}
// Dificuldade pelo número de jogadores (em %): a vida dos monstros sobe mais
// que o dano, para a equipe bater junta sem um herói cair em dois golpes.
//   1: 100/100   2: 145/112   3: 190/124   4: 235/136
inline int escalaVida(int n) {
    return 100 + 45 * (std::clamp(n, 1, 4) - 1);
}
inline int escalaDano(int n) {
    return 100 + 12 * (std::clamp(n, 1, 4) - 1);
}
inline int escalar(int v, int pct) {
    return std::max(1, (v * pct + 50) / 100);
}
// As teclas de um jogador neste quadro: direção (-1, 0 ou 1 em cada eixo) e
// botões em bits: 1 atacar, 2 poção, 4 reviver, 8 descer a escada.
struct Entrada {
    int dx = 0, dy = 0, flags = 0;
};
// Um jogador. x/y são contínuos (em casas). Os tempos (recarga do ataque,
// da poção, reviver, invencível depois de entrar, lava) contam em segundos.
struct Heroi {
    bool ativo = false;
    float x = 0, y = 0;
    int hp = 100, maxhp = 100, atk = 20, pocoes = 3, ouro = 0, xp = 0, nivel = 5;
    float recarga = 0, pocaoCd = 0, revive = 0, invul = 0, lava = 0;
    Entrada entrada;
};
// Um monstro: anda de casa em casa. "passo" e "golpe" são os tempos até o
// próximo passo e o próximo ataque; basehp é a vida sem a escala da equipe.
struct Inimigo {
    bool vivo = false;
    int tipo = 0, x = 0, y = 0, hp = 0, maxhp = 1, basehp = 1, dano = 1, nivel = 1;
    float passo = 0, golpe = 0;
};
// Algo no chão para pegar: 0 = poção, 1 = ouro.
struct Drop {
    bool ativo = false;
    int x = 0, y = 0, tipo = 0;
};
struct Mundo {
    // (sx, sy): onde a equipe chega no andar; (ex, ey): a escada que desce.
    Mapa mapa{};
    int andar = 1, sx = 1, sy = 1, ex = 1, ey = 1, n = 1,
        estado = 0; // 0 jogando, 1 vitoria, 2 derrota
    std::array<Heroi, MAXP> p{};
    std::array<Inimigo, MAX_MONSTROS> m{};
    std::array<Drop, MAX_ITENS_NO_CHAO + MAX_MONSTROS> itens{};
    uint32_t semente = 0;
    float ai = 0;
    int cont = 0;
    int ativos() const {
        int k = 0;
        for (auto& h : p)
            k += h.ativo;
        return k;
    }
    // Alguém entrou ou saiu: recalcula a vida dos monstros mantendo a mesma
    // proporção (um monstro pela metade continua pela metade).
    void balancear() {
        n = std::max(1, ativos());
        for (auto& e : m)
            if (e.vivo) {
                int novo = escalar(e.basehp, escalaVida(n));
                e.hp = std::clamp((e.hp * novo + e.maxhp - 1) / e.maxhp, 1, novo);
                e.maxhp = novo;
            }
    }
    // Um jogador entra na vaga "id", com nível e vida de acordo com o andar.
    void entrar(int id) {
        p[id] = Heroi{};
        auto& h = p[id];
        h.ativo = true;
        h.x = (float)sx;
        h.y = (float)sy;
        h.nivel = 5 + (andar - 1) * 2;
        h.maxhp = 100 + (andar - 1) * 12;
        h.hp = h.maxhp;
        h.atk = 20 + (andar - 1) * 5;
        h.invul = 3;
        balancear();
    }
    void sair(int id) {
        p[id] = Heroi{};
        balancear();
    }
    // O corpo do herói (um quadrado de 0,44 casa) cabe nesta posição?
    bool livre(float x, float y) const {
        constexpr float r = .22f;
        for (float dx : {-r, r})
            for (float dy : {-r, r})
                if (!ehPassavel(mapa, casa(x + dx), casa(y + dy))) return false;
        return true;
    }
    // Há linha livre entre os dois pontos (sem parede no meio)?
    bool linha(float x, float y, float a, float b) const {
        int passos = std::max(1, (int)std::ceil(dist(x, y, a, b) * 5));
        for (int i = 1; i < passos; i++) {
            float t = (float)i / passos;
            if (!ehPassavel(mapa, casa(x + (a - x) * t), casa(y + (b - y) * t))) return false;
        }
        return true;
    }
    // Monta o andar atual: gera com o gerador do jogo solo (mesma semente,
    // mesmo mapa) e converte os monstros e itens para as regras do coop.
    void gerar() {
        static Jogo base;
        iniciarJogo(base, semente, true);
        if (andar > 1) voltarAoComecoDoAndar(base, andar);
        auto& a = andarAtual(base);
        mapa = a.mapa;
        // Portas de tesouro e caixas nao exigem a quest solo; passagens ficam abertas.
        for (auto& l : mapa.celulas)
            for (auto& t : l)
                if (t == PORTA_TRANCADA)
                    t = PORTA;
                else if (t == CAIXA)
                    t = CHAO;
        sx = a.escadas.chegadaSobeX;
        sy = a.escadas.chegadaSobeY;
        ex = a.escadas.desceX;
        ey = a.escadas.desceY;
        if (!a.escadas.temDescida) {
            ex = sx;
            ey = sy;
        }
        m = {};
        itens = {};
        n = std::max(1, ativos());
        cont = 0;
        ai = 0;
        int k = 0;
        for (int i = 0; i < a.numMonstros && k < MAX_MONSTROS; i++) {
            auto& o = a.monstros[i];
            if (!o.vivo || !ehPassavel(mapa, o.x, o.y)) continue;
            auto& e = m[k++];
            e.vivo = true;
            e.tipo = o.tipo;
            e.x = o.x;
            e.y = o.y;
            e.nivel = o.nivel;
            e.basehp = std::max(12, vidaMaximaDoMonstro(o));
            e.maxhp = escalar(e.basehp, escalaVida(n));
            e.hp = e.maxhp;
            e.dano = std::max(5, atributoPeloNivel(tipoDe(o).baseAtaque, o.nivel) / 3);
            e.passo = .4f;
            e.golpe = 1.2f;
        }
        // Itens do solo viram poção (as de vida) ou ouro (todo o resto).
        k = 0;
        for (int i = 0; i < a.numItens && k < MAX_ITENS_NO_CHAO; i++) {
            auto& o = a.itens[i];
            if (!o.ativo || !ehPassavel(mapa, o.x, o.y)) continue;
            itens[k++] = {true, o.x, o.y,
                          (o.tipo == I_POCAO_DE_VIDA || o.tipo == I_POCAO_GRANDE) ? 0 : 1};
        }
        // Os heróis chegam juntos, um pouco curados e invencíveis por 3 s.
        for (auto& h : p)
            if (h.ativo) {
                h.x = (float)sx;
                h.y = (float)sy;
                h.maxhp = std::max(h.maxhp, 100 + (andar - 1) * 12);
                h.atk = std::max(h.atk, 20 + (andar - 1) * 5);
                h.hp = std::min(h.maxhp, std::max(h.hp, h.maxhp / 2) + h.maxhp / 4);
                h.invul = 3;
                h.entrada = {};
            }
    }
    // Nova partida: andar 1, só o host (vaga 0).
    void iniciar(uint32_t seed) {
        semente = seed;
        andar = 1;
        estado = 0;
        p = {};
        p[0].ativo = true;
        gerar();
        entrar(0);
    }
    // Monstro derrotado deixa ouro (e, a cada 3, uma poção).
    void derrubar(const Inimigo& e) {
        for (auto& d : itens)
            if (!d.ativo) {
                d = {true, e.x, e.y, (++cont % 3 == 0) ? 0 : 1};
                break;
            }
    }
    // Um passo da simulação (só o host chama). dt = segundos desde o último.
    void atualizar(float dt) {
        if (estado) return;
        dt = std::clamp(dt, 0.0f, .05f);
        for (auto& h : p)
            if (h.ativo) {
                h.recarga = std::max(0.f, h.recarga - dt);
                h.pocaoCd = std::max(0.f, h.pocaoCd - dt);
                h.invul = std::max(0.f, h.invul - dt);
                if (h.hp <= 0) continue;
                // 1. Andar: 4,5 casas/s (mais lento na água e na teia). Tenta
                // cada eixo separado, para deslizar encostado na parede.
                float dx = (float)h.entrada.dx, dy = (float)h.entrada.dy;
                float len = std::hypot(dx, dy);
                if (len > 0) {
                    float vel = 4.5f * dt / len;
                    if (mapa.celulas[casa(h.y)][casa(h.x)] == POCA ||
                        mapa.celulas[casa(h.y)][casa(h.x)] == TEIA)
                        vel *= .55f;
                    float nx = h.x + dx * vel, ny = h.y + dy * vel;
                    if (livre(nx, h.y)) h.x = nx;
                    if (livre(h.x, ny)) h.y = ny;
                }
                // 2. Lava: 5 de dano a cada 0,7 s em cima dela.
                if (mapa.celulas[casa(h.y)][casa(h.x)] == LAVA) {
                    h.lava += dt;
                    if (h.lava >= .7f) {
                        h.hp = std::max(0, h.hp - 5);
                        h.lava = 0;
                    }
                } else
                    h.lava = 0;
                if (!h.hp) continue;
                // 3. Poção (Q) e itens no chão, pegos por quem passar perto.
                if ((h.entrada.flags & 2) && h.pocoes > 0 && h.hp < h.maxhp && h.pocaoCd <= 0) {
                    h.pocoes--;
                    h.hp = std::min(h.maxhp, h.hp + 40 + h.maxhp / 8);
                    h.pocaoCd = 1;
                }
                for (auto& d : itens)
                    if (d.ativo && dist(h.x, h.y, d.x, d.y) < .62f) {
                        if (d.tipo == 0) {
                            if (h.pocoes >= 9) continue;
                            h.pocoes++;
                        } else
                            h.ouro += 5;
                        d.ativo = false;
                    }
                // 4. Ataque (espaço): acerta o monstro mais perto, até 1,65
                // casa e à vista. A experiência é dividida com toda a equipe.
                if ((h.entrada.flags & 1) && h.recarga <= 0) {
                    h.recarga = .47f;
                    Inimigo* alvo = nullptr;
                    float melhor = 1.65f;
                    for (auto& e : m)
                        if (e.vivo) {
                            float d = dist(h.x, h.y, e.x, e.y);
                            if (d < melhor && linha(h.x, h.y, e.x, e.y)) {
                                melhor = d;
                                alvo = &e;
                            }
                        }
                    if (alvo) {
                        alvo->hp = std::max(0, alvo->hp - h.atk);
                        if (!alvo->hp) {
                            alvo->vivo = false;
                            derrubar(*alvo);
                            for (auto& a : p)
                                if (a.ativo) {
                                    a.xp += 10;
                                    if (a.xp >= 40) {
                                        a.xp -= 40;
                                        a.nivel++;
                                        a.maxhp += 5;
                                        a.hp = std::min(a.maxhp, a.hp + (a.hp > 0 ? 5 : 0));
                                        a.atk += 2;
                                    }
                                }
                        }
                    }
                }
            }
        // Reviver: um aliado segurando E perto do caído por 2 segundos.
        for (auto& h : p)
            if (h.ativo && h.hp == 0) {
                bool ajuda = false;
                for (auto& a : p)
                    if (a.ativo && a.hp > 0 && (a.entrada.flags & 4) &&
                        dist(a.x, a.y, h.x, h.y) < 1.6f && linha(a.x, a.y, h.x, h.y))
                        ajuda = true;
                h.revive = ajuda ? h.revive + dt : 0;
                if (h.revive >= 2) {
                    h.hp = h.maxhp / 2;
                    h.invul = 3;
                    h.revive = 0;
                }
            }
        // Monstros: a cada 0,2 s calcula o caminho (BFS) até cada herói. Quem
        // está colado num herói ataca; os outros andam uma casa na direção do
        // herói mais próximo (se estiver a até 12 passos).
        ai += dt;
        bool mover = ai >= .20f;
        int caminhos[MAXP][MAPA_ALTURA][MAPA_LARGURA];
        if (mover) {
            ai = 0;
            for (int i = 0; i < MAXP; i++)
                if (p[i].ativo && p[i].hp > 0)
                    calcularDistancias(mapa, casa(p[i].x), casa(p[i].y), caminhos[i]);
        }
        for (auto& e : m)
            if (e.vivo) {
                e.golpe -= dt;
                e.passo -= dt;
                int alvo = -1;
                float melhor = 99;
                for (int i = 0; i < MAXP; i++)
                    if (p[i].ativo && p[i].hp > 0) {
                        float d = dist(p[i].x, p[i].y, e.x, e.y);
                        if (d < melhor) {
                            melhor = d;
                            alvo = i;
                        }
                    }
                if (alvo < 0) continue;
                auto& h = p[alvo];
                if (melhor <= 1.5f && linha(e.x, e.y, h.x, h.y)) {
                    if (e.golpe <= 0) {
                        e.golpe = 1.15f;
                        if (h.invul <= 0) h.hp = std::max(0, h.hp - escalar(e.dano, escalaDano(n)));
                    }
                    continue;
                }
                if (!mover || e.passo > 0) continue;
                int best = 100000;
                for (int i = 0; i < MAXP; i++)
                    if (p[i].ativo && p[i].hp > 0) {
                        int d = caminhos[i][e.y][e.x];
                        if (d >= 0 && d < best) {
                            best = d;
                            alvo = i;
                        }
                    }
                if (best > 12 || best <= 1) continue;
                int bx = e.x, by = e.y;
                for (int k = 0; k < 8; k++) {
                    int dx = DIRECOES_DX[k], dy = DIRECOES_DY[k];
                    if (!podeMover(mapa, e.x, e.y, dx, dy)) continue;
                    int x = e.x + dx, y = e.y + dy;
                    if (ehEscada(mapa, x, y)) continue;
                    bool ocupado = false;
                    for (auto& o : m)
                        if (o.vivo && o.x == x && o.y == y) ocupado = true;
                    for (auto& a : p)
                        if (a.ativo && a.hp > 0 && dist(a.x, a.y, x, y) < .7f) ocupado = true;
                    int d = caminhos[alvo][y][x];
                    if (!ocupado && d >= 0 && d < best) {
                        best = d;
                        bx = x;
                        by = y;
                    }
                }
                e.x = bx;
                e.y = by;
                e.passo = (TIPOS_DE_MONSTRO[e.tipo].especial & RAPIDO) ? .28f : .52f;
            }
        // Fim de jogo e escada: todos caídos = derrota; chefe final vencido =
        // vitória; todos vivos perto da escada segurando R (sem chefes no
        // andar) = descem juntos.
        int vivos = 0;
        bool juntos = true, chefes = false, chefeFinal = false;
        for (auto& e : m)
            if (e.vivo) {
                int esp = TIPOS_DE_MONSTRO[e.tipo].especial;
                if (esp & (MINI_CHEFE | CHEFE)) chefes = true;
                if (esp & CHEFE) chefeFinal = true;
            }
        for (auto& h : p)
            if (h.ativo) {
                if (h.hp > 0) {
                    vivos++;
                    if (dist(h.x, h.y, ex, ey) > 2.2f || !(h.entrada.flags & 8)) juntos = false;
                }
            }
        if (!vivos) {
            estado = 2;
            return;
        }
        if (andar == NUM_ANDARES && !chefeFinal) {
            estado = 1;
            return;
        }
        if (andar < NUM_ANDARES && juntos && !chefes) {
            andar++;
            gerar();
        }
    }
};
// =============================================================================
// MENSAGENS
// =============================================================================
// Snapshot (host -> cliente, tipo 2): o mundo inteiro, campo a campo, como
// inteiros de 32 bits (posições contínuas vão multiplicadas por 1000). Não
// copia a struct crua: assim não depende de como cada compilador a organiza
// na memória. ~9 KB por mensagem, 20 por segundo.
inline std::vector<uint8_t> snapshot(const Mundo& w, int id) {
    std::vector<uint8_t> b;
    auto put = [&](int v) {
        CoopRede::put(b, v);
    };
    put(2);
    put(PROTOCOLO);
    put(id);
    put(w.andar);
    put(w.sx);
    put(w.sy);
    put(w.ex);
    put(w.ey);
    put(w.n);
    put(w.estado);
    for (auto& l : w.mapa.celulas)
        for (auto t : l)
            put(t);
    for (auto& h : w.p) {
        put(h.ativo);
        put((int)std::lround(h.x * 1000));
        put((int)std::lround(h.y * 1000));
        put(h.hp);
        put(h.maxhp);
        put(h.atk);
        put(h.pocoes);
        put(h.ouro);
        put(h.nivel);
        put((int)(h.revive * 1000));
        put((int)(h.recarga * 1000));
    }
    for (auto& e : w.m) {
        put(e.vivo);
        put(e.tipo);
        put(e.x);
        put(e.y);
        put(e.hp);
        put(e.maxhp);
    }
    for (auto& d : w.itens) {
        put(d.ativo);
        put(d.x);
        put(d.y);
        put(d.tipo);
    }
    return b;
}
// Lê um snapshot e confere cada valor (índices, tipos, vida...). Se algo vier
// estranho, recusa a mensagem inteira em vez de usar dados quebrados.
inline bool lerSnapshot(const std::vector<uint8_t>& b, Mundo& w, int& id) {
    CoopRede::Leitor r{b};
    if (r.ler() != 2 || r.ler() != PROTOCOLO) return false;
    Mundo v;
    int who = r.ler();
    v.andar = r.ler();
    v.sx = r.ler();
    v.sy = r.ler();
    v.ex = r.ler();
    v.ey = r.ler();
    v.n = r.ler();
    v.estado = r.ler();
    if (who < 0 || who >= MAXP || v.andar < 1 || v.andar > NUM_ANDARES || v.n < 1 || v.n > 4 ||
        v.estado < 0 || v.estado > 2 || !dentroDoMapa(v.sx, v.sy) || !dentroDoMapa(v.ex, v.ey))
        return false;
    for (auto& l : v.mapa.celulas)
        for (auto& t : l) {
            int a = r.ler();
            if (a < 0 || a > PORTAO) return false;
            t = (TipoCelula)a;
        }
    for (auto& h : v.p) {
        h.ativo = r.ler() != 0;
        h.x = r.ler() / 1000.f;
        h.y = r.ler() / 1000.f;
        h.hp = r.ler();
        h.maxhp = r.ler();
        h.atk = r.ler();
        h.pocoes = r.ler();
        h.ouro = r.ler();
        h.nivel = r.ler();
        h.revive = r.ler() / 1000.f;
        h.recarga = r.ler() / 1000.f;
        if (h.ativo && (!dentroDoMapa(casa(h.x), casa(h.y)) || h.maxhp < 1 || h.maxhp > 100000 ||
                        h.hp < 0 || h.hp > h.maxhp || h.pocoes < 0 || h.pocoes > 9))
            return false;
    }
    for (auto& e : v.m) {
        e.vivo = r.ler() != 0;
        e.tipo = r.ler();
        e.x = r.ler();
        e.y = r.ler();
        e.hp = r.ler();
        e.maxhp = r.ler();
        if (e.vivo && (e.tipo < 0 || e.tipo >= NUM_TIPOS_DE_MONSTRO || !dentroDoMapa(e.x, e.y) ||
                       e.maxhp <= 0 || e.hp <= 0 || e.hp > e.maxhp))
            return false;
    }
    for (auto& d : v.itens) {
        d.ativo = r.ler() != 0;
        d.x = r.ler();
        d.y = r.ler();
        d.tipo = r.ler();
        if (d.ativo && (!dentroDoMapa(d.x, d.y) || d.tipo < 0 || d.tipo > 1)) return false;
    }
    if (!r.fim() || !v.p[who].ativo) return false;
    w = v;
    id = who;
    return true;
}
// Comando (cliente -> host, tipo 1): só as teclas. O host nunca aceita
// posição ou vida vindas do cliente.
inline std::vector<uint8_t> comando(Entrada e) {
    std::vector<uint8_t> b;
    for (int v : {1, PROTOCOLO, e.dx, e.dy, e.flags})
        CoopRede::put(b, v);
    return b;
}
inline bool lerComando(const std::vector<uint8_t>& b, Entrada& e) {
    CoopRede::Leitor r{b};
    if (r.ler() != 1 || r.ler() != PROTOCOLO) return false;
    Entrada v{r.ler(), r.ler(), r.ler()};
    if (!r.fim() || v.dx < -1 || v.dx > 1 || v.dy < -1 || v.dy > 1 || v.flags < 0 || v.flags > 15)
        return false;
    e = v;
    return true;
}
} // namespace Coop
