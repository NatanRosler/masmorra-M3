// Testes do modo cooperativo (v1.28): regras do Mundo e a rede em loopback.
// Para rodar no Linux, a partir da pasta do projeto:
//   g++ -std=c++17 -O0 -Isrc -pthread tests/coop_test.cpp src/*.cpp src/console/tela.cpp \
//       src/console/terminal.cpp src/console/sem_som.cpp src/grafico/coop_rede.cpp -o /tmp/coop_test
//   /tmp/coop_test
#include "grafico/coop_mundo.h"
#include <cassert>
#include <iostream>
#include <thread>
#include <chrono>
using namespace Coop;
int main() {
    assert(escalaVida(1) == 100 && escalaVida(4) == 235 && escalaDano(4) == 136);
    Mundo w;
    w.iniciar(12345);
    assert(w.p[0].ativo && w.livre(w.p[0].x, w.p[0].y));
    int e = -1;
    for (int i = 0; i < MAX_MONSTROS; i++)
        if (w.m[i].vivo) {
            e = i;
            break;
        }
    assert(e >= 0);
    int base = w.m[e].maxhp;
    w.m[e].hp = base / 2;
    w.entrar(1);
    assert(w.n == 2 && w.m[e].maxhp == escalar(base, 145));
    assert(w.m[e].hp <= w.m[e].maxhp && w.m[e].hp >= w.m[e].maxhp / 2 - 1);
    w.entrar(2);
    w.entrar(3);
    assert(w.n == 4 && w.m[e].maxhp == escalar(base, 235));
    w.sair(3);
    w.sair(2);
    w.sair(1);
    assert(w.n == 1 && w.m[e].maxhp == base);
    Mundo v;
    int id = -1;
    auto b = snapshot(w, 0);
    assert(lerSnapshot(b, v, id) && id == 0 && v.m[e].hp == w.m[e].hp);
    b.pop_back();
    assert(!lerSnapshot(b, v, id));
    Entrada en;
    assert(lerComando(comando({1, -1, 7}), en) && en.dx == 1 && en.dy == -1);
    assert(!lerComando(comando({2, 0, 0}), en));
    // All 13 generated levels: spawn and exit reachable, boss exists on final floor.
    for (int a = 1; a <= NUM_ANDARES; a++) {
        w.andar = a;
        w.gerar();
        assert(w.livre(w.sx, w.sy));
        int d[MAPA_ALTURA][MAPA_LARGURA];
        calcularDistancias(w.mapa, w.sx, w.sy, d);
        if (a < NUM_ANDARES) {
            bool reachable = false;
            for (int k = 0; k < 4; k++) {
                int x = w.ex + DIRECOES_DX[k], y = w.ey + DIRECOES_DY[k];
                if (dentroDoMapa(x, y) && d[y][x] >= 0) reachable = true;
            }
            if (!reachable) std::cerr << "unreachable floor " << a << "\n";
            assert(reachable);
        } else {
            bool boss = false;
            for (auto& m : w.m)
                if (m.vivo && (TIPOS_DE_MONSTRO[m.tipo].especial & CHEFE)) {
                    boss = true;
                    assert(d[m.y][m.x] >= 0);
                }
            assert(boss);
        }
    }
    w.iniciar(12345);
    for (auto& m : w.m)
        m.vivo = false;
    for (auto& l : w.mapa.celulas)
        for (auto& t : l)
            t = CHAO;
    w.p[0].x = 10;
    w.p[0].y = 10;
    w.p[0].entrada = {1, 1, 0};
    w.atualizar(.05f);
    assert(std::abs(dist(w.p[0].x, w.p[0].y, 10, 10) - .225f) < .001f);
    w.mapa.celulas[10][11] = PAREDE;
    w.p[0].x = 10;
    w.p[0].y = 10;
    w.p[0].entrada = {1, 0, 0};
    for (int i = 0; i < 10; i++)
        w.atualizar(.05f);
    assert(w.p[0].x < 10.3f);
    w.entrar(1);
    w.p[1].x = w.p[0].x;
    w.p[1].y = w.p[0].y;
    w.p[1].hp = 0;
    w.p[0].entrada = {0, 0, 4};
    for (int i = 0; i < 42; i++)
        w.atualizar(.05f);
    assert(w.p[1].hp > 0);
    // Combat: only one host computes damage; one enemy death produces one reward.
    w.p[0].x = 10;
    w.p[0].y = 10;
    w.p[1].x = 10;
    w.p[1].y = 10;
    w.mapa.celulas[10][11] = CHAO;
    w.m[0] = {true, 0, 11, 10, 1, 100, 100, 5, 1, 0, 1};
    w.p[0].recarga = 0;
    w.p[1].recarga = 0;
    w.p[0].entrada = {0, 0, 1};
    w.p[1].entrada = {0, 0, 1};
    int antes = w.p[0].xp;
    w.atualizar(.05f);
    assert(!w.m[0].vivo && w.p[0].xp == antes + 10);
    w.p[0].x = w.ex;
    w.p[0].y = w.ey;
    w.p[1].x = w.ex;
    w.p[1].y = w.ey;
    w.p[0].entrada = {0, 0, 8};
    w.p[1].entrada = {0, 0, 0};
    int andar = w.andar;
    w.atualizar(.05f);
    assert(w.andar == andar);
    w.p[1].entrada.flags = 8;
    w.atualizar(.05f);
    assert(w.andar == andar + 1);
    // Real TCP loopback, including a full snapshot.
    CoopRede::Sistema sistema;
    assert(sistema.ok);
    auto l = CoopRede::ouvir();
    assert(l != CoopRede::invalido);
    CoopRede::Canal c, h;
    bool pronto = false;
    c.s = CoopRede::conectar("127.0.0.1", pronto);
    assert(c.vivo());
    for (int i = 0; i < 200 && !h.vivo(); i++) {
        h.s = CoopRede::aceitar(l);
        if (!pronto) pronto = CoopRede::conectado(c.s) == 1;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    assert(h.vivo() && pronto);
    assert(c.enviar(comando({-1, 1, 3})));
    std::vector<uint8_t> msg;
    bool recebeu = false;
    for (int i = 0; i < 200 && !recebeu; i++) {
        c.bomba();
        h.bomba();
        recebeu = h.receber(msg);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    assert(recebeu && lerComando(msg, en) && en.dx == -1);
    assert(h.enviar(snapshot(w, 1)));
    recebeu = false;
    for (int i = 0; i < 200 && !recebeu; i++) {
        h.bomba();
        c.bomba();
        recebeu = c.receber(msg);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    assert(recebeu && lerSnapshot(msg, v, id) && id == 1);
    c.limpar();
    for (int i = 0; i < 200 && h.vivo(); i++) {
        h.bomba();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    assert(!h.vivo());
    CoopRede::fechar(l);
    std::cout << "OK: scaling, snapshots, invalid commands, 13 floors, movement, walls, revive, "
                 "combat, team stairs, TCP, disconnect\n";
}
