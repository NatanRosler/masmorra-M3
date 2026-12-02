#pragma once
// =============================================================================
// MUNDO DO MODO COOPERATIVO (v1.28, combate de ação na v1.29)
// =============================================================================
// O cooperativo é um modo separado do solo: em vez de Jogo (com um herói só e
// batalhas por turnos), usa Coop::Mundo, com até 4 heróis andando livres e
// combate em tempo real. Do jogo original ele reaproveita o gerador de andares,
// as espécies de monstros, os chefes, a visão, os caminhos (BFS), os golpes,
// os elementos e a tabela de eficácia.
//
// v1.29: cada herói escolhe um elemento e usa até 4 golpes (teclas 1 a 4), que
// saem na direção para onde ele olha, cada um com o seu formato e alcance (ver
// acao.h). Espaço é um rolamento. Os monstros usam os golpes da espécie e
// marcam a área no chão antes de atacar, para dar tempo de desviar.
//
// Quem manda é o HOST: só ele roda Mundo::atualizar(). Os clientes mandam as
// teclas (Entrada) e recebem o mundo inteiro de volta (snapshot) ~20x/s.
// =============================================================================
#include "jogo.h"
#include "acao.h"
#include "coop_rede.h"
#include <array>
#include <cmath>
#include <algorithm>
namespace Coop {
constexpr int MAXP = 4,             // jogadores na sala
    PROTOCOLO = 20261204,           // muda se o formato das mensagens mudar
    MAX_PROJETEIS = 48,             // projéteis voando ao mesmo tempo
    MAX_EVENTOS = 48;               // golpes e danos recentes (para as animações)

// Botões (bits de Entrada::flags).
constexpr int B_GOLPE1 = 1, B_GOLPE2 = 2, B_GOLPE3 = 4, B_GOLPE4 = 8, B_ROLAR = 16, B_POCAO = 32,
              B_REVIVER = 64, B_ESCADA = 128;

// Rolamento: distância, duração e recarga.
constexpr float ROLAR_DISTANCIA = 2.6f, ROLAR_DURACAO = 0.25f, ROLAR_RECARGA = 0.9f;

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
// O alcance "útil" de um golpe: até onde ele chega a partir de quem usa.
inline float alcanceUtil(int golpe) {
    Acao::Alcance a = Acao::alcanceDoGolpe(golpe);
    switch (a.area) {
        case Acao::A_CIRCULO: return a.miraNoMaisPerto ? a.alcance : a.distancia + a.raio;
        case Acao::A_PROJETIL: return std::min(a.alcance, 5.0f);
        default: return a.alcance;
    }
}

// As teclas de um jogador neste quadro: direção (-1, 0 ou 1 em cada eixo),
// botões (B_...) e o elemento que ele escolheu (usado quando entra na sala).
struct Entrada {
    int dx = 0, dy = 0, flags = 0, elemento = 0;
};
// Um jogador. x/y são contínuos (em casas); (dirX, dirY) é para onde ele
// olha (os golpes saem nessa direção). Os tempos contam em segundos.
struct Heroi {
    bool ativo = false;
    float x = 0, y = 0, dirX = 1, dirY = 0;
    int hp = 100, maxhp = 100, atk = 20, pocoes = 3, ouro = 0, xp = 0, nivel = 5;
    int elemento = NORMAL;
    int golpes[MAX_GOLPES] = {G_GOLPE, -1, -1, -1};
    int numGolpes = 1;
    float recarga[MAX_GOLPES] = {};   // tempo até cada golpe voltar
    float pocaoCd = 0, revive = 0, invul = 0, lava = 0;
    float rolando = 0, rolarCd = 0, rolX = 0, rolY = 0;   // rolamento em andamento
    float escudo = 0, forca = 0;   // Escudo (dano pela metade) e Grito de Guerra (+50%)
    Entrada entrada;
};
// Um monstro: anda de casa em casa. "passo" é o tempo até o próximo passo.
// Para atacar, escolhe um golpe e fica "preparando" (com a área marcada no
// chão) antes de o golpe sair de (ax, ay) na direção (adx, ady); os golpes de
// círculo caem em (alvoX, alvoY). basehp é a vida sem a escala da equipe.
struct Inimigo {
    bool vivo = false;
    int tipo = 0, x = 0, y = 0, hp = 0, maxhp = 1, basehp = 1, dano = 1, nivel = 1;
    int elemento = NORMAL;
    int golpes[MAX_GOLPES] = {G_MORDIDA, -1, -1, -1};
    int numGolpes = 1;
    float passo = 0, recarga = 0, atordoado = 0;
    float preparando = 0;
    int golpeAtual = -1;
    float ax = 0, ay = 0, adx = 1, ady = 0, alvoX = 0, alvoY = 0;
};
// Algo no chão para pegar: 0 = poção, 1 = ouro.
struct Drop {
    bool ativo = false;
    int x = 0, y = 0, tipo = 0;
};
// Um golpe que voa (Tocha, Pedrada, Ferrão...). "dono" é o herói (0 a 3) ou o
// monstro que lançou; "restante" é quanto ainda pode voar.
struct Projetil {
    bool ativo = false, doMonstro = false;
    int golpe = 0, dono = 0, ataque = 0, elemento = 0;
    float x = 0, y = 0, dx = 1, dy = 0, restante = 0;
};
// O que aconteceu (para todos os computadores desenharem): um golpe usado,
// um dano, um erro, uma cura, um rolamento. "id" só cresce: o cliente desenha
// os eventos com id maior que o último que já viu.
enum TipoEvento { EV_NADA, EV_GOLPE, EV_DANO, EV_ERROU, EV_CURA, EV_ROLOU, EV_NIVEL };
struct Evento {
    int id = 0, tipo = EV_NADA, golpe = 0;
    int quem = 0;   // quem age: 0-3 herói, 10+i monstro i; dano/erro EM herói q: 20+q
    float x = 0, y = 0, dx = 1, dy = 0, tx = 0, ty = 0;   // origem, direção e alvo
    int valor = 0, efic = 2;                               // dano/cura e eficácia
};

struct Mundo {
    // (sx, sy): onde a equipe chega no andar; (ex, ey): a escada que desce.
    Mapa mapa{};
    int andar = 1, sx = 1, sy = 1, ex = 1, ey = 1, n = 1,
        estado = 0; // 0 jogando, 1 vitoria, 2 derrota
    bool comecou = false;   // v1.31: false = sala de espera (o host ainda não clicou PRONTO)
    std::array<Heroi, MAXP> p{};
    std::array<Inimigo, MAX_MONSTROS> m{};
    std::array<Drop, MAX_ITENS_NO_CHAO + MAX_MONSTROS> itens{};
    std::array<Projetil, MAX_PROJETEIS> tiros{};
    std::array<Evento, MAX_EVENTOS> eventos{};
    int ultimoEvento = 0;   // id do evento mais novo
    uint32_t semente = 0, sorte = 1;
    float ai = 0;
    int cont = 0;

    // ---- Sorteios (só o host sorteia; os clientes só desenham) -----------------
    float sortear01() {
        sorte = sorte * 1664525u + 1013904223u;
        return (sorte >> 8) / 16777216.0f;
    }
    void emitir(Evento e) {
        e.id = ++ultimoEvento;
        eventos[e.id % MAX_EVENTOS] = e;
    }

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
    // O herói aprende um golpe. Com 4 golpes, um golpe de dano entra no
    // lugar do golpe de dano mais fraco, se for pelo menos tão forte quanto
    // ele; golpes sem dano só entram se houver espaço (o Escudo nunca sai).
    static void aprender(Heroi& h, int golpe) {
        for (int i = 0; i < h.numGolpes; i++)
            if (h.golpes[i] == golpe) return;
        if (h.numGolpes < MAX_GOLPES) {
            h.golpes[h.numGolpes] = golpe;
            h.recarga[h.numGolpes++] = 0;
            return;
        }
        if (GOLPES[golpe].poder <= 0) return;
        int pior = -1;
        for (int i = 0; i < h.numGolpes; i++)
            if (GOLPES[h.golpes[i]].poder > 0 &&
                (pior < 0 || GOLPES[h.golpes[i]].poder < GOLPES[h.golpes[pior]].poder))
                pior = i;
        if (pior < 0 || GOLPES[h.golpes[pior]].poder > GOLPES[golpe].poder) return;
        h.golpes[pior] = golpe;
        h.recarga[pior] = 0;
    }
    // Os golpes que o elemento ensina até o nível dele (como no solo).
    static void aprenderAte(Heroi& h, int deNivel, int ateNivel) {
        for (int nv = deNivel; nv <= ateNivel; nv++) {
            int novos[2];
            int k = golpesDoNivel((Elemento)h.elemento, h.golpes, h.numGolpes, nv, novos);
            for (int i = 0; i < k; i++)
                aprender(h, novos[i]);
        }
    }
    // Um jogador entra na vaga "id", com o elemento escolhido e nível e vida
    // de acordo com o andar. Começa com Golpe, Escudo e o golpe do elemento.
    void entrar(int id, int elemento = NORMAL) {
        p[id] = Heroi{};
        auto& h = p[id];
        h.ativo = true;
        h.x = (float)sx;
        h.y = (float)sy;
        h.elemento = std::clamp(elemento, 0, NUM_ELEMENTOS - 1);
        h.nivel = 5 + (andar - 1) * 2;
        h.maxhp = 100 + (andar - 1) * 12;
        h.hp = h.maxhp;
        h.atk = 20 + (andar - 1) * 5;
        h.invul = 3;
        h.numGolpes = 3;
        h.golpes[0] = G_GOLPE;
        h.golpes[1] = G_ESCUDO;
        h.golpes[2] = golpeInicialDoElemento((Elemento)h.elemento);
        aprenderAte(h, 2, h.nivel);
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
        return Acao::linhaLivre(mapa, x, y, a, b);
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
        tiros = {};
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
            e.elemento = o.elemento;
            e.basehp = std::max(12, vidaMaximaDoMonstro(o));
            e.maxhp = escalar(e.basehp, escalaVida(n));
            e.hp = e.maxhp;
            e.dano = std::max(5, atributoPeloNivel(tipoDe(o).baseAtaque, o.nivel) / 3);
            e.passo = .4f;
            e.recarga = 1.2f;
            // Os golpes da espécie (os mesmos da batalha do solo); só os de dano.
            int gs[MAX_GOLPES], ng = 0;
            golpesDoMonstro(o, gs, ng);
            e.numGolpes = 0;
            for (int j = 0; j < ng; j++)
                if (GOLPES[gs[j]].poder > 0) e.golpes[e.numGolpes++] = gs[j];
            if (e.numGolpes == 0) e.golpes[e.numGolpes++] = G_MORDIDA;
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
                h.rolando = 0;
                h.entrada = {};
            }
    }
    // Nova partida: andar 1, só o host (vaga 0).
    void iniciar(uint32_t seed, int elementoDoHost = NORMAL) {
        semente = seed;
        sorte = seed | 1;
        andar = 1;
        estado = 0;
        comecou = false;
        p = {};
        p[0].ativo = true;
        gerar();
        entrar(0, elementoDoHost);
    }
    // v1.31: o host clicou PRONTO: a partida começa para todos, com os heróis
    // invencíveis por 3 s (como ao chegar num andar).
    void comecar() {
        comecou = true;
        for (auto& h : p)
            if (h.ativo) {
                h.invul = 3;
                h.entrada = {};
            }
    }
    // Monstro derrotado deixa ouro (e, a cada 3, uma poção).
    void derrubar(const Inimigo& e) {
        for (auto& d : itens)
            if (!d.ativo) {
                d = {true, e.x, e.y, (++cont % 3 == 0) ? 0 : 1};
                break;
            }
    }

    // ---- Golpes dos heróis -----------------------------------------------------
    static bool formaDoGolpeEh(int golpe, Acao::Forma f) {
        return Acao::formaDoGolpe(golpe) == f;
    }
    // Um golpe do herói "q" (com ataque "ataque") acerta o monstro "e".
    void acertarMonstro(int q, int ataque, Inimigo& e, int golpe) {
        auto& h = p[q];
        const Golpe& g = GOLPES[golpe];
        Evento ev;
        ev.golpe = golpe;
        ev.quem = q;
        ev.x = (float)e.x;
        ev.y = (float)e.y;
        if (sortear01() * 100 >= g.precisao) {   // errou
            ev.tipo = EV_ERROU;
            emitir(ev);
            return;
        }
        if (g.poder <= 0) {   // golpes sem dano (Pó do Sono, Rosnado...): atordoam
            e.atordoado = std::max(e.atordoado, formaDoGolpeEh(golpe, Acao::F_GRITO) ? 1.0f : 1.6f);
            e.preparando = 0;
            e.golpeAtual = -1;
            return;
        }
        int efic = 2;
        int d = Acao::dano(ataque, golpe, (Elemento)h.elemento, (Elemento)e.elemento, sortear01(), efic);
        ev.tipo = EV_DANO;
        ev.valor = d;
        ev.efic = efic;
        emitir(ev);
        if (d <= 0) return;
        e.hp = std::max(0, e.hp - d);
        if (g.efeito == DRENAR) h.hp = std::min(h.maxhp, h.hp + d / 2);
        if (!e.hp) {
            e.vivo = false;
            derrubar(e);
            // A experiência é da equipe toda; a cada nível, o elemento pode
            // ensinar um golpe novo (como no solo).
            for (int k = 0; k < MAXP; k++) {
                auto& a = p[k];
                if (!a.ativo) continue;
                a.xp += 10;
                if (a.xp >= 40) {
                    a.xp -= 40;
                    a.nivel++;
                    a.maxhp += 5;
                    a.hp = std::min(a.maxhp, a.hp + (a.hp > 0 ? 5 : 0));
                    a.atk += 2;
                    aprenderAte(a, a.nivel, a.nivel);
                    Evento nv;
                    nv.tipo = EV_NIVEL;
                    nv.quem = k;
                    nv.x = a.x;
                    nv.y = a.y;
                    nv.valor = a.nivel;
                    emitir(nv);
                }
            }
        }
    }
    int ataqueDoHeroi(const Heroi& h) const {
        return h.forca > 0 ? h.atk * 3 / 2 : h.atk;
    }
    // O herói "q" usa o golpe da posição "slot" (teclas 1 a 4).
    void usarGolpe(int q, int slot) {
        auto& h = p[q];
        int golpe = h.golpes[slot];
        if (golpe < 0) return;
        h.recarga[slot] = Acao::recargaDoGolpe(golpe);
        const Golpe& g = GOLPES[golpe];
        Acao::Alcance a = Acao::alcanceDoGolpe(golpe);
        float dx = h.dirX, dy = h.dirY;
        Evento ev;
        ev.tipo = EV_GOLPE;
        ev.golpe = golpe;
        ev.quem = q;
        ev.x = h.x;
        ev.y = h.y;
        ev.dx = dx;
        ev.dy = dy;
        // Golpes em si mesmo: Escudo, Grito de Guerra, Foco, curas.
        if (a.area == Acao::A_CIRCULO && a.raio <= 0) {
            if (g.efeito == SOBE_DEFESA) h.escudo = 3.0f;
            if (g.efeito == SOBE_ATAQUE || g.efeito == FOCO) h.forca = 5.0f;
            if (g.efeito == CURAR) {
                int cura = std::max(1, h.maxhp * std::max(20, g.chanceDoEfeito) / 100);
                h.hp = std::min(h.maxhp, h.hp + cura);
                Evento c;
                c.tipo = EV_CURA;
                c.quem = q;
                c.x = h.x;
                c.y = h.y;
                c.valor = cura;
                emitir(c);
            }
            ev.tx = h.x;
            ev.ty = h.y;
            emitir(ev);
            return;
        }
        // Investida e parecidos: o herói avança junto.
        if (a.avanco > 0) {
            ev.x = h.x;
            ev.y = h.y;
            for (float t = 0; t < a.avanco; t += .1f) {
                float nx = h.x + dx * .1f, ny = h.y + dy * .1f;
                if (!livre(nx, ny)) break;
                h.x = nx;
                h.y = ny;
            }
        }
        // Projétil: sai voando (o acerto é calculado enquanto ele voa).
        if (a.area == Acao::A_PROJETIL) {
            for (auto& t : tiros)
                if (!t.ativo) {
                    t = {true, false, golpe, q, ataqueDoHeroi(h), h.elemento,
                         h.x + dx * .3f, h.y + dy * .3f, dx, dy, a.alcance};
                    break;
                }
            ev.tx = h.x + dx * a.alcance;
            ev.ty = h.y + dy * a.alcance;
            emitir(ev);
            return;
        }
        // Onde fica a área: o feixe e o chicote param na parede; a coluna surge
        // antes da parede; o relâmpago cai no monstro mais perto à frente.
        float ox = h.x, oy = h.y;
        float parede = Acao::distanciaAteParede(mapa, ox, oy, dx, dy, 8.0f);
        Acao::Alcance area = a;
        if (area.area == Acao::A_LINHA) area.alcance = std::min(area.alcance, parede + .3f);
        if (area.area == Acao::A_CIRCULO && area.distancia > 0) {
            float d = std::min(area.distancia, parede);
            if (area.miraNoMaisPerto) {
                float melhor = 1e9f;
                for (auto& e : m)
                    if (e.vivo) {
                        float vx = e.x - ox, vy = e.y - oy, de = std::hypot(vx, vy);
                        if (de > area.alcance || de < .01f || (vx * dx + vy * dy) / de < 0.2f) continue;
                        if (de < melhor && linha(ox, oy, (float)e.x, (float)e.y)) {
                            melhor = de;
                            d = de;
                            dx = vx / de;
                            dy = vy / de;
                        }
                    }
            }
            area.distancia = d;
        }
        bool circulo = area.area == Acao::A_CIRCULO;
        ev.tx = ox + dx * (circulo ? area.distancia : area.alcance);
        ev.ty = oy + dy * (circulo ? area.distancia : area.alcance);
        ev.dx = dx;
        ev.dy = dy;
        emitir(ev);
        // Quem está dentro da área (e à vista) leva o golpe. O chicote só pega
        // o primeiro da linha.
        Inimigo* primeiro = nullptr;
        float maisPerto = 1e9f;
        int ataque = ataqueDoHeroi(h);
        for (auto& e : m) {
            if (!e.vivo || !Acao::dentroDaArea(area, ox, oy, dx, dy, (float)e.x, (float)e.y)) continue;
            if (area.area == Acao::A_LEQUE && !linha(ox, oy, (float)e.x, (float)e.y)) continue;
            if (area.area == Acao::A_LINHA && !area.atravessa) {
                float de = dist(ox, oy, e.x, e.y);
                if (de < maisPerto) {
                    maisPerto = de;
                    primeiro = &e;
                }
                continue;
            }
            acertarMonstro(q, ataque, e, golpe);
        }
        if (primeiro) acertarMonstro(q, ataque, *primeiro, golpe);
    }

    // ---- Golpes dos monstros ---------------------------------------------------
    // Um golpe de monstro (ou projétil de monstro) acerta o herói "q".
    void acertarHeroi(int q, int golpe, int ataque, int elemento, float ox, float oy) {
        auto& h = p[q];
        if (h.hp <= 0 || h.invul > 0 || h.rolando > 0) return;   // rolando: desviou
        Evento ev;
        ev.golpe = golpe;
        ev.quem = 20 + q;   // 20+: o golpe acertou (ou errou) o herói q
        ev.x = h.x;
        ev.y = h.y;
        ev.tx = ox;
        ev.ty = oy;
        if (sortear01() * 100 >= GOLPES[golpe].precisao) {
            ev.tipo = EV_ERROU;
            emitir(ev);
            return;
        }
        int efic = 2;
        int d = Acao::dano(escalar(ataque, escalaDano(n)), golpe, (Elemento)elemento,
                           (Elemento)h.elemento, sortear01(), efic);
        if (h.escudo > 0) d = (d + 1) / 2;
        ev.tipo = EV_DANO;
        ev.valor = d;
        ev.efic = efic;
        emitir(ev);
        h.hp = std::max(0, h.hp - d);
    }
    // O golpe que o monstro "i" estava preparando sai agora.
    void soltarGolpe(int i) {
        auto& e = m[i];
        int golpe = e.golpeAtual;
        e.golpeAtual = -1;
        if (golpe < 0) return;
        Acao::Alcance a = Acao::alcanceDoGolpe(golpe);
        Evento ev;
        ev.tipo = EV_GOLPE;
        ev.golpe = golpe;
        ev.quem = 10 + i;
        ev.x = e.ax;
        ev.y = e.ay;
        ev.dx = e.adx;
        ev.dy = e.ady;
        ev.tx = e.alvoX;
        ev.ty = e.alvoY;
        emitir(ev);
        if (a.area == Acao::A_PROJETIL) {
            for (auto& t : tiros)
                if (!t.ativo) {
                    t = {true, true, golpe, i, e.dano, e.elemento, e.ax + e.adx * .3f,
                         e.ay + e.ady * .3f, e.adx, e.ady, std::min(a.alcance, 6.0f)};
                    break;
                }
            return;
        }
        if (a.area == Acao::A_CIRCULO) {   // a área cai onde foi marcada
            a.distancia = 0;
            for (int q = 0; q < MAXP; q++)
                if (p[q].ativo && Acao::dentroDaArea(a, e.alvoX, e.alvoY, 1, 0, p[q].x, p[q].y))
                    acertarHeroi(q, golpe, e.dano, e.elemento, e.ax, e.ay);
            return;
        }
        Acao::Alcance area = a;
        if (area.area == Acao::A_LINHA)
            area.alcance = std::min(area.alcance,
                                    Acao::distanciaAteParede(mapa, e.ax, e.ay, e.adx, e.ady, 8) + .3f);
        for (int q = 0; q < MAXP; q++)
            if (p[q].ativo && Acao::dentroDaArea(area, e.ax, e.ay, e.adx, e.ady, p[q].x, p[q].y) &&
                (area.area != Acao::A_LEQUE || linha(e.ax, e.ay, p[q].x, p[q].y)))
                acertarHeroi(q, golpe, e.dano, e.elemento, e.ax, e.ay);
    }
    // O monstro "i" começa a preparar um golpe contra o herói "q": marca a
    // área no chão (a partir daqui, a área não segue mais o herói).
    void prepararGolpe(int i, int q, int golpe) {
        auto& e = m[i];
        auto& h = p[q];
        Acao::Alcance a = Acao::alcanceDoGolpe(golpe);
        float vx = h.x - e.x, vy = h.y - e.y, d = std::max(.01f, std::hypot(vx, vy));
        e.golpeAtual = golpe;
        e.ax = (float)e.x;
        e.ay = (float)e.y;
        e.adx = vx / d;
        e.ady = vy / d;
        // Círculos caem em cima do herói (até o alcance); os "em volta" ficam no monstro.
        if (a.area == Acao::A_CIRCULO && (a.distancia > 0 || a.miraNoMaisPerto)) {
            float alcance = a.miraNoMaisPerto ? a.alcance : a.distancia + a.raio * .5f;
            float t = std::min(d, alcance);
            e.alvoX = e.ax + e.adx * t;
            e.alvoY = e.ay + e.ady * t;
        } else {
            e.alvoX = e.ax;
            e.alvoY = e.ay;
        }
        e.preparando = Acao::avisoDoGolpe(golpe);
    }

    // Um passo da simulação (só o host chama). dt = segundos desde o último.
    void atualizar(float dt) {
        if (estado) return;
        dt = std::clamp(dt, 0.0f, .05f);
        for (int q = 0; q < MAXP; q++) {
            auto& h = p[q];
            if (!h.ativo) continue;
            for (auto& r : h.recarga)
                r = std::max(0.f, r - dt);
            h.pocaoCd = std::max(0.f, h.pocaoCd - dt);
            h.invul = std::max(0.f, h.invul - dt);
            h.rolarCd = std::max(0.f, h.rolarCd - dt);
            h.escudo = std::max(0.f, h.escudo - dt);
            h.forca = std::max(0.f, h.forca - dt);
            if (h.hp <= 0) {
                h.rolando = 0;
                continue;
            }
            float dx = (float)h.entrada.dx, dy = (float)h.entrada.dy;
            float len = std::hypot(dx, dy);
            if (len > 0) {   // olha para onde anda
                h.dirX = dx / len;
                h.dirY = dy / len;
            }
            // 1. Rolamento (Espaço): rápido e invencível por um instante.
            if ((h.entrada.flags & B_ROLAR) && h.rolarCd <= 0 && h.rolando <= 0) {
                h.rolando = ROLAR_DURACAO;
                h.rolarCd = ROLAR_RECARGA;
                h.rolX = h.dirX;
                h.rolY = h.dirY;
                Evento ev;
                ev.tipo = EV_ROLOU;
                ev.quem = q;
                ev.x = h.x;
                ev.y = h.y;
                ev.dx = h.rolX;
                ev.dy = h.rolY;
                emitir(ev);
            }
            if (h.rolando > 0) {
                float passo = std::min(dt, h.rolando);
                h.rolando -= passo;
                float vel = ROLAR_DISTANCIA / ROLAR_DURACAO * passo;
                float nx = h.x + h.rolX * vel, ny = h.y + h.rolY * vel;
                if (livre(nx, h.y)) h.x = nx;
                if (livre(h.x, ny)) h.y = ny;
            } else if (len > 0) {
                // 2. Andar: 4,5 casas/s (mais lento na água e na teia). Tenta
                // cada eixo separado, para deslizar encostado na parede.
                float vel = 4.5f * dt / len;
                if (mapa.celulas[casa(h.y)][casa(h.x)] == POCA ||
                    mapa.celulas[casa(h.y)][casa(h.x)] == TEIA)
                    vel *= .55f;
                float nx = h.x + dx * vel, ny = h.y + dy * vel;
                if (livre(nx, h.y)) h.x = nx;
                if (livre(h.x, ny)) h.y = ny;
            }
            // 3. Lava: 5 de dano a cada 0,7 s em cima dela.
            if (mapa.celulas[casa(h.y)][casa(h.x)] == LAVA) {
                h.lava += dt;
                if (h.lava >= .7f) {
                    h.hp = std::max(0, h.hp - 5);
                    h.lava = 0;
                }
            } else
                h.lava = 0;
            if (!h.hp) continue;
            // 4. Poção (Q) e itens no chão, pegos por quem passar perto.
            if ((h.entrada.flags & B_POCAO) && h.pocoes > 0 && h.hp < h.maxhp && h.pocaoCd <= 0) {
                h.pocoes--;
                int cura = 40 + h.maxhp / 8;
                h.hp = std::min(h.maxhp, h.hp + cura);
                h.pocaoCd = 1;
                Evento ev;
                ev.tipo = EV_CURA;
                ev.quem = q;
                ev.x = h.x;
                ev.y = h.y;
                ev.valor = cura;
                emitir(ev);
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
            // 5. Golpes (1 a 4): saem na direção do herói, mesmo sem alvo.
            if (h.rolando <= 0)
                for (int s = 0; s < h.numGolpes; s++)
                    if ((h.entrada.flags & (B_GOLPE1 << s)) && h.recarga[s] <= 0) {
                        usarGolpe(q, s);
                        break;
                    }
        }
        // Reviver: um aliado segurando E perto do caído por 2 segundos.
        for (auto& h : p)
            if (h.ativo && h.hp == 0) {
                bool ajuda = false;
                for (auto& a : p)
                    if (a.ativo && a.hp > 0 && (a.entrada.flags & B_REVIVER) &&
                        dist(a.x, a.y, h.x, h.y) < 1.6f && linha(a.x, a.y, h.x, h.y))
                        ajuda = true;
                h.revive = ajuda ? h.revive + dt : 0;
                if (h.revive >= 2) {
                    h.hp = h.maxhp / 2;
                    h.invul = 3;
                    h.revive = 0;
                }
            }
        // Projéteis: voam em passos pequenos; param na parede ou no primeiro
        // lutador do outro lado que encostarem.
        for (auto& t : tiros) {
            if (!t.ativo) continue;
            float vel = Acao::alcanceDoGolpe(t.golpe).velocidade;
            if (vel <= 0) vel = 10;
            float andar = vel * dt;
            for (float s = 0; s < andar && t.ativo; s += .1f) {
                float passo = std::min(.1f, andar - s);
                t.x += t.dx * passo;
                t.y += t.dy * passo;
                t.restante -= passo;
                if (t.restante <= 0 || !ehPassavel(mapa, casa(t.x), casa(t.y))) {
                    t.ativo = false;
                    break;
                }
                if (t.doMonstro) {
                    for (int q = 0; q < MAXP; q++)
                        if (p[q].ativo && p[q].hp > 0 && p[q].invul <= 0 && p[q].rolando <= 0 &&
                            dist(t.x, t.y, p[q].x, p[q].y) < .6f) {
                            acertarHeroi(q, t.golpe, t.ataque, t.elemento, t.x, t.y);
                            t.ativo = false;
                            break;
                        }
                } else {
                    for (auto& e : m)
                        if (e.vivo && dist(t.x, t.y, e.x, e.y) < .7f) {
                            acertarMonstro(t.dono, t.ataque, e, t.golpe);
                            t.ativo = false;
                            break;
                        }
                }
            }
        }
        // Monstros: a cada 0,2 s calcula o caminho (BFS) até cada herói. Quem
        // está no alcance de um golpe para e se prepara (marcando a área); os
        // outros andam uma casa na direção do herói mais próximo (até 12 passos).
        ai += dt;
        bool mover = ai >= .20f;
        static int caminhos[MAXP][MAPA_ALTURA][MAPA_LARGURA];
        if (mover) {
            ai = 0;
            for (int i = 0; i < MAXP; i++)
                if (p[i].ativo && p[i].hp > 0)
                    calcularDistancias(mapa, casa(p[i].x), casa(p[i].y), caminhos[i]);
        }
        for (int i = 0; i < MAX_MONSTROS; i++) {
            auto& e = m[i];
            if (!e.vivo) continue;
            e.passo -= dt;
            e.recarga -= dt;
            if (e.atordoado > 0) {
                e.atordoado -= dt;
                continue;
            }
            if (e.preparando > 0) {
                e.preparando -= dt;
                if (e.preparando <= 0) {
                    soltarGolpe(i);
                    e.recarga = 1.0f + sortear01() * .7f;
                }
                continue;
            }
            int alvo = -1;
            float melhor = 99;
            for (int q = 0; q < MAXP; q++)
                if (p[q].ativo && p[q].hp > 0) {
                    float d = dist(p[q].x, p[q].y, e.x, e.y);
                    if (d < melhor) {
                        melhor = d;
                        alvo = q;
                    }
                }
            if (alvo < 0) continue;
            auto& h = p[alvo];
            // Escolhe, ao acaso, um golpe que alcance o herói.
            bool aVista = melhor < 9 && linha((float)e.x, (float)e.y, h.x, h.y);
            if (aVista && e.recarga <= 0) {
                int opcoes[MAX_GOLPES], k = 0;
                for (int j = 0; j < e.numGolpes; j++)
                    if (melhor <= alcanceUtil(e.golpes[j]) * .9f + .3f) opcoes[k++] = e.golpes[j];
                if (k > 0) {
                    prepararGolpe(i, alvo, opcoes[(int)(sortear01() * k) % k]);
                    continue;
                }
            }
            if (!mover || e.passo > 0) continue;
            // Já está no alcance de algum golpe e vê o herói: espera a recarga.
            float maiorAlcance = 0;
            for (int j = 0; j < e.numGolpes; j++)
                maiorAlcance = std::max(maiorAlcance, alcanceUtil(e.golpes[j]));
            if (aVista && melhor <= maiorAlcance * .8f) continue;
            int best = 100000;
            for (int q = 0; q < MAXP; q++)
                if (p[q].ativo && p[q].hp > 0) {
                    int d = caminhos[q][e.y][e.x];
                    if (d >= 0 && d < best) {
                        best = d;
                        alvo = q;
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
                    if (dist(h.x, h.y, ex, ey) > 2.2f || !(h.entrada.flags & B_ESCADA)) juntos = false;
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
// inteiros de 32 bits (números com vírgula vão multiplicados por 1000). Não
// copia a struct crua: assim não depende de como cada compilador a organiza
// na memória. ~15 KB por mensagem, 20 por segundo.
inline int mil(float v) {
    return (int)std::lround(v * 1000);
}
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
    put(w.comecou);
    put(w.ultimoEvento);
    for (auto& l : w.mapa.celulas)
        for (auto t : l)
            put(t);
    for (auto& h : w.p) {
        put(h.ativo);
        put(mil(h.x));
        put(mil(h.y));
        put(mil(h.dirX));
        put(mil(h.dirY));
        put(h.hp);
        put(h.maxhp);
        put(h.atk);
        put(h.pocoes);
        put(h.ouro);
        put(h.nivel);
        put(h.elemento);
        put(h.numGolpes);
        for (int s = 0; s < MAX_GOLPES; s++) {
            put(h.golpes[s]);
            put(mil(h.recarga[s]));
        }
        put(mil(h.revive));
        put(mil(h.rolando));
        put(mil(h.rolarCd));
        put(mil(h.escudo));
        put(mil(h.forca));
        put(mil(h.invul));
    }
    for (auto& e : w.m) {
        put(e.vivo);
        put(e.tipo);
        put(e.x);
        put(e.y);
        put(e.hp);
        put(e.maxhp);
        put(e.elemento);
        put(e.golpeAtual);
        put(mil(e.preparando));
        put(mil(e.atordoado));
        put(mil(e.ax));
        put(mil(e.ay));
        put(mil(e.adx));
        put(mil(e.ady));
        put(mil(e.alvoX));
        put(mil(e.alvoY));
    }
    for (auto& d : w.itens) {
        put(d.ativo);
        put(d.x);
        put(d.y);
        put(d.tipo);
    }
    for (auto& t : w.tiros) {
        put(t.ativo);
        put(t.doMonstro);
        put(t.golpe);
        put(t.elemento);
        put(mil(t.x));
        put(mil(t.y));
        put(mil(t.dx));
        put(mil(t.dy));
    }
    for (auto& ev : w.eventos) {
        put(ev.id);
        put(ev.tipo);
        put(ev.golpe);
        put(ev.quem);
        put(mil(ev.x));
        put(mil(ev.y));
        put(mil(ev.dx));
        put(mil(ev.dy));
        put(mil(ev.tx));
        put(mil(ev.ty));
        put(ev.valor);
        put(ev.efic);
    }
    return b;
}
// Lê um snapshot e confere cada valor (índices, tipos, vida...). Se algo vier
// estranho, recusa a mensagem inteira em vez de usar dados quebrados.
inline bool lerSnapshot(const std::vector<uint8_t>& b, Mundo& w, int& id) {
    CoopRede::Leitor r{b};
    if (r.ler() != 2 || r.ler() != PROTOCOLO) return false;
    static Mundo v;   // grande: fica fora da pilha
    v = Mundo{};
    auto f = [&]() {
        return r.ler() / 1000.f;
    };
    auto golpeOk = [](int g) {
        return g >= -1 && g < NUM_GOLPES;
    };
    int who = r.ler();
    v.andar = r.ler();
    v.sx = r.ler();
    v.sy = r.ler();
    v.ex = r.ler();
    v.ey = r.ler();
    v.n = r.ler();
    v.estado = r.ler();
    v.comecou = r.ler() != 0;
    v.ultimoEvento = r.ler();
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
        h.x = f();
        h.y = f();
        h.dirX = f();
        h.dirY = f();
        h.hp = r.ler();
        h.maxhp = r.ler();
        h.atk = r.ler();
        h.pocoes = r.ler();
        h.ouro = r.ler();
        h.nivel = r.ler();
        h.elemento = r.ler();
        h.numGolpes = r.ler();
        for (int s = 0; s < MAX_GOLPES; s++) {
            h.golpes[s] = r.ler();
            h.recarga[s] = f();
            if (!golpeOk(h.golpes[s])) return false;
        }
        h.revive = f();
        h.rolando = f();
        h.rolarCd = f();
        h.escudo = f();
        h.forca = f();
        h.invul = f();
        if (h.ativo && (!dentroDoMapa(casa(h.x), casa(h.y)) || h.maxhp < 1 || h.maxhp > 100000 ||
                        h.hp < 0 || h.hp > h.maxhp || h.pocoes < 0 || h.pocoes > 9 ||
                        h.elemento < 0 || h.elemento >= NUM_ELEMENTOS || h.numGolpes < 1 ||
                        h.numGolpes > MAX_GOLPES))
            return false;
    }
    for (auto& e : v.m) {
        e.vivo = r.ler() != 0;
        e.tipo = r.ler();
        e.x = r.ler();
        e.y = r.ler();
        e.hp = r.ler();
        e.maxhp = r.ler();
        e.elemento = r.ler();
        e.golpeAtual = r.ler();
        e.preparando = f();
        e.atordoado = f();
        e.ax = f();
        e.ay = f();
        e.adx = f();
        e.ady = f();
        e.alvoX = f();
        e.alvoY = f();
        if (e.vivo && (e.tipo < 0 || e.tipo >= NUM_TIPOS_DE_MONSTRO || !dentroDoMapa(e.x, e.y) ||
                       e.maxhp <= 0 || e.hp <= 0 || e.hp > e.maxhp || e.elemento < 0 ||
                       e.elemento >= NUM_ELEMENTOS || !golpeOk(e.golpeAtual)))
            return false;
    }
    for (auto& d : v.itens) {
        d.ativo = r.ler() != 0;
        d.x = r.ler();
        d.y = r.ler();
        d.tipo = r.ler();
        if (d.ativo && (!dentroDoMapa(d.x, d.y) || d.tipo < 0 || d.tipo > 1)) return false;
    }
    for (auto& t : v.tiros) {
        t.ativo = r.ler() != 0;
        t.doMonstro = r.ler() != 0;
        t.golpe = r.ler();
        t.elemento = r.ler();
        t.x = f();
        t.y = f();
        t.dx = f();
        t.dy = f();
        if (t.ativo && (t.golpe < 0 || t.golpe >= NUM_GOLPES || t.elemento < 0 ||
                        t.elemento >= NUM_ELEMENTOS))
            return false;
    }
    for (auto& ev : v.eventos) {
        ev.id = r.ler();
        ev.tipo = r.ler();
        ev.golpe = r.ler();
        ev.quem = r.ler();
        ev.x = f();
        ev.y = f();
        ev.dx = f();
        ev.dy = f();
        ev.tx = f();
        ev.ty = f();
        ev.valor = r.ler();
        ev.efic = r.ler();
        if (ev.tipo < EV_NADA || ev.tipo > EV_NIVEL || ev.golpe < 0 || ev.golpe >= NUM_GOLPES)
            return false;
    }
    if (!r.fim() || !v.p[who].ativo) return false;
    w = v;
    id = who;
    return true;
}
// ---- v1.31: busca de salas (UDP) ------------------------------------------------
// Pergunta (tipo 3): "tem sala aqui?". Resposta (tipo 4): o nome do computador
// do host, quantos jogam, o andar, o elemento do host e se a partida acabou.
// O número mágico "MASS" evita confundir com pacotes de outros programas; a
// resposta leva a versão do protocolo para a lista avisar "versão diferente".
constexpr int MAGICO_DA_BUSCA = 0x4D415353;
struct InfoDaSala {
    uint32_t ip = 0;
    std::string nome;
    int jogadores = 1, andar = 1, elemento = 0, estado = 0;
    bool versaoCerta = true, comecou = false;
    double vistaEm = 0;   // quando chegou a última resposta (some da lista se parar)
};
inline std::vector<uint8_t> pedidoDeSala() {
    std::vector<uint8_t> b;
    for (int v : {MAGICO_DA_BUSCA, 3, PROTOCOLO})
        CoopRede::put(b, v);
    return b;
}
inline bool lerPedidoDeSala(const std::vector<uint8_t>& b) {
    CoopRede::Leitor r{b};
    return r.ler() == MAGICO_DA_BUSCA && r.ler() == 3 && (r.ler(), r.fim());
}
inline std::vector<uint8_t> respostaDeSala(const Mundo& w, const std::string& nome) {
    std::vector<uint8_t> b;
    for (int v : {MAGICO_DA_BUSCA, 4, PROTOCOLO, w.ativos(), w.andar, w.p[0].elemento, w.estado,
                  (int)w.comecou, (int)std::min<size_t>(nome.size(), 24)})
        CoopRede::put(b, v);
    for (size_t i = 0; i < nome.size() && i < 24; i++)
        CoopRede::put(b, (unsigned char)nome[i]);
    return b;
}
inline bool lerRespostaDeSala(const std::vector<uint8_t>& b, InfoDaSala& s) {
    CoopRede::Leitor r{b};
    if (r.ler() != MAGICO_DA_BUSCA || r.ler() != 4) return false;
    InfoDaSala v;
    v.versaoCerta = r.ler() == PROTOCOLO;
    v.jogadores = r.ler();
    v.andar = r.ler();
    v.elemento = r.ler();
    v.estado = r.ler();
    v.comecou = r.ler() != 0;
    int tam = r.ler();
    if (!r.ok || tam < 0 || tam > 24 || v.jogadores < 0 || v.jogadores > MAXP || v.elemento < 0 ||
        v.elemento >= NUM_ELEMENTOS)
        return false;
    for (int i = 0; i < tam; i++) {
        int c = r.ler();
        if (c < 32 || c > 126) c = '?';
        v.nome += (char)c;
    }
    if (!r.fim()) return false;
    s = v;
    return true;
}
// Comando (cliente -> host, tipo 1): só as teclas e o elemento escolhido. O
// host nunca aceita posição ou vida vindas do cliente.
inline std::vector<uint8_t> comando(Entrada e) {
    std::vector<uint8_t> b;
    for (int v : {1, PROTOCOLO, e.dx, e.dy, e.flags, e.elemento})
        CoopRede::put(b, v);
    return b;
}
inline bool lerComando(const std::vector<uint8_t>& b, Entrada& e) {
    CoopRede::Leitor r{b};
    if (r.ler() != 1 || r.ler() != PROTOCOLO) return false;
    Entrada v{r.ler(), r.ler(), r.ler(), r.ler()};
    if (!r.fim() || v.dx < -1 || v.dx > 1 || v.dy < -1 || v.dy > 1 || v.flags < 0 ||
        v.flags > 255 || v.elemento < 0 || v.elemento >= NUM_ELEMENTOS)
        return false;
    e = v;
    return true;
}
} // namespace Coop
