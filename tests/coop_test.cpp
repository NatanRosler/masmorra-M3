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
// ---- v1.29: combate de ação ----------------------------------------------------
// Um mundo vazio (tudo chão, sem monstros) com o herói 0 em (10, 10) olhando
// para a direita.
static Mundo& mundoVazio(int elemento) {
    static Mundo w;
    w = Mundo{};
    w.iniciar(777, elemento);
    for (auto& m : w.m)
        m.vivo = false;
    for (auto& l : w.mapa.celulas)
        for (auto& t : l)
            t = CHAO;
    for (int x = 0; x < MAPA_LARGURA; x++)
        w.mapa.celulas[0][x] = w.mapa.celulas[MAPA_ALTURA - 1][x] = PAREDE;
    for (int y = 0; y < MAPA_ALTURA; y++)
        w.mapa.celulas[y][0] = w.mapa.celulas[y][MAPA_LARGURA - 1] = PAREDE;
    auto& h = w.p[0];
    h.x = 10;
    h.y = 10;
    h.dirX = 1;
    h.dirY = 0;
    h.invul = 0;
    return w;
}
static Inimigo& monstroEm(Mundo& w, int i, int x, int y, int elemento, int hp) {
    auto& e = w.m[i];
    e = Inimigo{};
    e.vivo = true;
    e.x = x;
    e.y = y;
    e.elemento = elemento;
    e.hp = e.maxhp = e.basehp = hp;
    e.dano = 10;
    e.recarga = 99;   // não ataca (a não ser que o teste queira)
    e.passo = 99;
    return e;
}
static void testesDeAcao() {
    using namespace Acao;
    // Geometria das áreas.
    Alcance corte = alcanceDoGolpe(G_ARRANHAO);
    assert(corte.area == A_LEQUE);
    assert(dentroDaArea(corte, 0, 0, 1, 0, 1.2f, 0));      // na frente
    assert(!dentroDaArea(corte, 0, 0, 1, 0, -1.2f, 0));    // atrás
    assert(!dentroDaArea(corte, 0, 0, 1, 0, 3.0f, 0));     // longe demais
    Alcance coluna = alcanceDoGolpe(G_LABAREDA);
    assert(coluna.area == A_CIRCULO && dentroDaArea(coluna, 0, 0, 1, 0, 3, 0) &&
           !dentroDaArea(coluna, 0, 0, 1, 0, 0.5f, 0));
    Alcance feixe = alcanceDoGolpe(G_JATO_DAGUA);
    assert(feixe.area == A_LINHA && feixe.atravessa && dentroDaArea(feixe, 0, 0, 0, 1, 0, 5) &&
           !dentroDaArea(feixe, 0, 0, 0, 1, 2, 2));
    assert(alcanceDoGolpe(G_TOCHA).area == A_PROJETIL);
    assert(alcanceDoGolpe(G_ESCUDO).raio == 0);               // em si mesmo
    assert(alcanceDoGolpe(G_TERREMOTO).distancia == 0);       // anel em volta
    // Recarga: PP baixo = recarga maior.
    assert(recargaDoGolpe(G_INFERNO) > recargaDoGolpe(G_TOCHA) && recargaDoGolpe(G_GOLPE) < 1);
    // Eficácia no dano.
    int efic = 0;
    int normal = dano(30, G_GOLPE_FORTE, NORMAL, NORMAL, 1, efic);
    assert(efic == 2 && normal > 0);
    dano(30, G_TOCHA, FOGO, PLANTA, 1, efic);
    assert(efic == 4);
    assert(dano(30, G_ESCUDO, NORMAL, NORMAL, 1, efic) == 0);
    // O elemento escolhido decide o golpe inicial.
    {
        Mundo& w = mundoVazio(AGUA);
        bool temJato = false;
        for (int s = 0; s < w.p[0].numGolpes; s++)
            temJato |= w.p[0].golpes[s] == G_JATO_DAGUA;
        assert(w.p[0].elemento == AGUA && temJato);
    }
    // Golpe sem alvo: sai mesmo assim (evento de golpe e projétil voando), e o
    // projétil para na parede.
    {
        Mundo& w = mundoVazio(FOGO);
        auto& h = w.p[0];
        h.golpes[0] = G_TOCHA;
        h.recarga[0] = 0;
        int antes = w.ultimoEvento;
        h.entrada = {0, 0, B_GOLPE1};
        w.atualizar(.02f);
        assert(w.ultimoEvento == antes + 1 && w.eventos[w.ultimoEvento % MAX_EVENTOS].tipo == EV_GOLPE);
        int voando = 0;
        for (auto& t : w.tiros)
            voando += t.ativo;
        assert(voando == 1 && h.recarga[0] > 0);
        w.mapa.celulas[10][13] = PAREDE;
        h.entrada = {};
        for (int i = 0; i < 20; i++)
            w.atualizar(.05f);
        for (auto& t : w.tiros)
            assert(!t.ativo);
    }
    // Projétil acerta o monstro com a eficácia certa (Fogo contra Planta).
    {
        Mundo& w = mundoVazio(FOGO);
        auto& h = w.p[0];
        h.golpes[0] = G_TOCHA;
        h.recarga[0] = 0;
        auto& e = monstroEm(w, 0, 14, 10, PLANTA, 500);
        h.entrada = {0, 0, B_GOLPE1};
        w.atualizar(.02f);
        h.entrada = {};
        bool acertou = false;
        for (int i = 0; i < 30 && !acertou; i++) {
            int antes = w.ultimoEvento;
            w.atualizar(.05f);
            for (int id = antes + 1; id <= w.ultimoEvento; id++) {
                auto& ev = w.eventos[id % MAX_EVENTOS];
                if (ev.tipo == EV_DANO) {
                    assert(ev.efic == 4 && ev.valor > 0);
                    acertou = true;
                }
            }
        }
        assert(acertou && e.hp < 500);
    }
    // Monstro marca a área antes (o herói não leva dano na hora) e o golpe sai
    // depois do aviso. Rolando para fora, o herói escapa.
    for (int rolar = 0; rolar < 2; rolar++) {
        Mundo& w = mundoVazio(NORMAL);
        auto& h = w.p[0];
        auto& e = monstroEm(w, 0, 11, 10, NORMAL, 500);
        e.golpes[0] = G_ESMAGAR;   // impacto à frente (precisão 80: tenta algumas vezes)
        e.numGolpes = 1;
        bool levou = false;
        for (int tentativa = 0; tentativa < 12 && !levou; tentativa++) {
            h.x = 10;
            h.y = 10;
            h.hp = h.maxhp;
            h.invul = 0;
            h.rolarCd = 0;
            e.recarga = 0;
            e.preparando = 0;
            e.golpeAtual = -1;
            h.entrada = {};
            w.atualizar(.02f);
            assert(e.preparando > 0 && h.hp == h.maxhp);   // só o aviso
            if (rolar) {
                h.entrada = {-1, 0, B_ROLAR};
                w.atualizar(.02f);
                assert(h.rolando > 0);
            }
            h.entrada = {};
            for (int i = 0; i < 40 && e.golpeAtual >= 0; i++)
                w.atualizar(.05f);
            levou = h.hp < h.maxhp;
            e.recarga = 99;
        }
        assert(rolar ? !levou : levou);
        if (rolar) assert(h.x < 8.5f);   // rolou ~2,6 casas para a esquerda
    }
    // Subindo de nível, o herói aprende golpes do elemento (nunca mais de 4).
    {
        Mundo& w = mundoVazio(FOGO);
        auto& h = w.p[0];
        Mundo::aprenderAte(h, h.nivel + 1, 30);
        assert(h.numGolpes == MAX_GOLPES);
        bool temInferno = false;
        for (int s = 0; s < h.numGolpes; s++)
            temInferno |= h.golpes[s] == G_INFERNO;
        assert(temInferno);
    }
    // Snapshot leva projéteis e eventos.
    {
        Mundo& w = mundoVazio(FOGO);
        w.p[0].golpes[0] = G_TOCHA;
        w.p[0].recarga[0] = 0;
        w.p[0].entrada = {0, 0, B_GOLPE1};
        w.atualizar(.02f);
        Mundo v;
        int id = -1;
        assert(lerSnapshot(snapshot(w, 0), v, id));
        int voando = 0;
        for (auto& t : v.tiros)
            voando += t.ativo;
        assert(voando == 1 && v.ultimoEvento == w.ultimoEvento &&
               v.eventos[v.ultimoEvento % MAX_EVENTOS].golpe == G_TOCHA);
    }
}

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
    assert(lerComando(comando({1, -1, 7, AGUA}), en) && en.dx == 1 && en.dy == -1 && en.elemento == AGUA);
    assert(!lerComando(comando({2, 0, 0}), en));
    assert(!lerComando(comando({0, 0, 256}), en));
    assert(!lerComando(comando({0, 0, 0, NUM_ELEMENTOS}), en));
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
    w.p[0].entrada = {0, 0, B_REVIVER};
    for (int i = 0; i < 42; i++)
        w.atualizar(.05f);
    assert(w.p[1].hp > 0);
    // Combat: only one host computes damage; one enemy death produces one reward.
    w.p[0].x = 10;
    w.p[0].y = 10;
    w.p[1].x = 10;
    w.p[1].y = 10;
    w.mapa.celulas[10][11] = CHAO;
    w.m[0] = Inimigo{};
    w.m[0].vivo = true;
    w.m[0].x = 11;
    w.m[0].y = 10;
    w.m[0].hp = w.m[0].maxhp = w.m[0].basehp = 1;
    w.m[0].recarga = 5;
    for (int q = 0; q < 2; q++) {
        w.p[q].dirX = 1;
        w.p[q].dirY = 0;
        w.p[q].golpes[0] = G_GOLPE;   // impacto logo à frente (precisão 100)
        w.p[q].recarga[0] = 0;
        w.p[q].invul = 0;
        w.p[q].entrada = {0, 0, B_GOLPE1};
    }
    int antes = w.p[0].xp;
    w.atualizar(.05f);
    assert(!w.m[0].vivo && w.p[0].xp == antes + 10);
    w.p[0].x = w.ex;
    w.p[0].y = w.ey;
    w.p[1].x = w.ex;
    w.p[1].y = w.ey;
    w.p[0].entrada = {0, 0, B_ESCADA};
    w.p[1].entrada = {0, 0, 0};
    int andar = w.andar;
    w.atualizar(.05f);
    assert(w.andar == andar);
    w.p[1].entrada.flags = B_ESCADA;
    w.atualizar(.05f);
    assert(w.andar == andar + 1);
    testesDeAcao();
    // v1.31: busca de salas e o IP digitado.
    {
        uint32_t ip = 0;
        assert(CoopRede::textoParaIp("26.117.96.64", ip) && ip == ((26u << 24) | (117u << 16) | (96u << 8) | 64u));
        assert(CoopRede::ipParaTexto(ip) == "26.117.96.64");
        assert(!CoopRede::textoParaIp("261179664", ip) && !CoopRede::textoParaIp("26.117.96", ip) &&
               !CoopRede::textoParaIp("26.117.96.300", ip) && !CoopRede::textoParaIp("26..96.64", ip));
        assert(lerPedidoDeSala(pedidoDeSala()));
        Mundo& sala = mundoVazio(AGUA);
        InfoDaSala info;
        assert(lerRespostaDeSala(respostaDeSala(sala, "LAPTOP-ADRIANA"), info));
        assert(info.nome == "LAPTOP-ADRIANA" && info.jogadores == 1 && info.elemento == AGUA && info.versaoCerta &&
               !info.comecou);
        // Sala de espera: o snapshot leva "comecou" e a resposta da busca também.
        {
            Mundo copia;
            int quem = -1;
            assert(lerSnapshot(snapshot(sala, 0), copia, quem) && !copia.comecou);
            sala.comecar();
            assert(lerSnapshot(snapshot(sala, 0), copia, quem) && copia.comecou && copia.p[0].invul > 0);
            assert(lerRespostaDeSala(respostaDeSala(sala, "A"), info) && info.comecou);
        }
        auto outra = respostaDeSala(sala, "X");
        outra[11] ^= 1;   // muda a versão do protocolo
        assert(lerRespostaDeSala(outra, info) && !info.versaoCerta);
        // Pergunta e resposta de verdade pela rede (no mesmo computador).
        CoopRede::Sistema sis;
        CoopRede::Sock hostUdp = CoopRede::udpAbrir(CoopRede::PORTA_BUSCA), quemProcura = CoopRede::udpAbrir(0);
        assert(hostUdp != CoopRede::invalido && quemProcura != CoopRede::invalido);
        assert(CoopRede::udpEnviar(quemProcura, 0x7F000001u, CoopRede::PORTA_BUSCA, pedidoDeSala()));
        std::vector<uint8_t> pac;
        uint32_t de = 0;
        int porta = 0;
        bool chegou = false;
        for (int i = 0; i < 200 && !chegou; i++) {
            chegou = CoopRede::udpReceber(hostUdp, pac, de, porta);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        assert(chegou && lerPedidoDeSala(pac));
        assert(CoopRede::udpEnviar(hostUdp, de, porta, respostaDeSala(sala, "TESTE")));
        chegou = false;
        for (int i = 0; i < 200 && !chegou; i++) {
            chegou = CoopRede::udpReceber(quemProcura, pac, de, porta);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        assert(chegou && lerRespostaDeSala(pac, info) && info.nome == "TESTE" && de == 0x7F000001u);
        assert(!CoopRede::enderecosDaBusca().empty());
        CoopRede::fechar(hostUdp);
        CoopRede::fechar(quemProcura);
    }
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
    assert(c.enviar(comando({-1, 1, 3, FOGO})));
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
    std::cout << "OK (v1.29): areas, golpes sem alvo, projeteis, parede, elemento, eficacia, aviso "
                 "dos monstros, rolamento, aprender golpes\n";
    std::cout << "OK (v1.31): IP digitado, busca de salas (mensagens e UDP de verdade)\n";
}
