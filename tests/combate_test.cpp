// Testes do combate de ação no solo (v1.33, src/combate.cpp).
// Para rodar no Linux, a partir da pasta do projeto:
//   g++ -std=c++17 -O0 -Isrc tests/combate_test.cpp tests/sem_tela.cpp src/*.cpp -o /tmp/combate_test
//   /tmp/combate_test
#include "jogo.h"
#include "combate.h"
#include "monstros.h"
#include "itens.h"
#include "terminal.h"
#include <cassert>
#include <cmath>
#include <iostream>

static Jogo jogo;

// Uma sala vazia de chão em volta do herói, em (20, 10), sem monstros.
static void salaVazia() {
    iniciarJogo(jogo, 4242);
    jogo.modoAutomatico = true;
    Andar& a = andarAtual(jogo);
    a.numMonstros = 0;
    for (int y = 3; y <= 17; y++)
        for (int x = 8; x <= 40; x++) {
            a.mapa.celulas[y][x] = CHAO;
            a.zonaSegura[y][x] = false;
        }
    jogo.jogador.x = 20;
    jogo.jogador.y = 10;
    jogo.jogador.vida = jogo.jogador.vidaMaxima;
    atualizarVisao(jogo);
    Combate::reiniciar(jogo);
}

static int novoMonstro(int x, int y, int nivel, EstadoMonstro estado) {
    Andar& a = andarAtual(jogo);
    int i = criarMonstroExtra(a, 0, x, y, nivel, NORMAL);   // a espécie 0 (a mais fraca)
    a.monstros[i].estado = estado;
    a.monstros[i].elemento = NORMAL;
    a.numMonstros = std::max(a.numMonstros, i + 1);
    Combate::estado().monstros[i] = Combate::MonstroEmCombate();
    return i;
}

// Passa "segundos" só no combate (sem os monstros andarem), em quadros de 1/60 s.
static void passar(float segundos) {
    int quadros = (int)(segundos * 60);
    for (int k = 0; k < quadros; k++) Combate::atualizar(jogo, 16);
}

static int contarEventos(int tipo, int desde) {
    int n = 0;
    const Combate::Estado& e = Combate::estado();
    for (int id = desde + 1; id <= e.ultimoEvento; id++)
        if (e.eventos[id % Combate::MAX_EVENTOS].id == id && e.eventos[id % Combate::MAX_EVENTOS].tipo == tipo) n++;
    return n;
}

int main() {
    // 1. O herói bate até derrubar um monstro: ganha experiência e o monstro some.
    salaVazia();
    {
        int i = novoMonstro(21, 10, 3, CACANDO);
        Monstro& m = andarAtual(jogo).monstros[i];
        int xpAntes = jogo.jogador.experiencia, mortos = jogo.monstrosMortos;
        Combate::escolherGolpe(jogo, 0);
        for (int t = 0; t < 200 && m.vivo; t++) {
            jogo.jogador.vida = jogo.jogador.vidaMaxima;   // o monstro também bate
            Combate::usarGolpe(jogo, 21, 10);
            passar(0.1f);
        }
        assert(!m.vivo);
        assert(jogo.jogador.experiencia > xpAntes);
        assert(jogo.monstrosMortos == mortos + 1);
    }
    // 2. O golpe tem recarga: logo depois de usar, não sai de novo.
    salaVazia();
    {
        novoMonstro(25, 10, 3, DORMINDO);
        assert(Combate::usarGolpe(jogo, 25, 10));
        assert(!Combate::usarGolpe(jogo, 25, 10));
        assert(!Combate::golpePronto(jogo, 0));
        passar(3);
        assert(Combate::golpePronto(jogo, 0));
    }
    // 3. Ataque surpresa: o monstro dormindo leva crítico e acorda caçando.
    salaVazia();
    {
        int i = novoMonstro(21, 10, 20, DORMINDO);
        int desde = Combate::estado().ultimoEvento;
        Combate::usarGolpe(jogo, 21, 10);
        assert(contarEventos(Combate::EV_SURPRESA, desde) == 1);
        assert(andarAtual(jogo).monstros[i].estado == CACANDO);
    }
    // 4. O monstro caçando marca a área e ataca: o herói perde vida (ou esquiva/bloqueia).
    salaVazia();
    {
        novoMonstro(21, 10, 8, CACANDO);
        int vida = jogo.jogador.vida, desde = Combate::estado().ultimoEvento;
        passar(6);
        int golpes = contarEventos(Combate::EV_GOLPE, desde);
        assert(golpes >= 2);
        assert(jogo.jogador.vida < vida || contarEventos(Combate::EV_ERROU, desde) > 0);
    }
    // 5. Sair de baixo da marca: o golpe sai, mas não acerta.
    salaVazia();
    {
        int i = novoMonstro(21, 10, 8, CACANDO);
        // espera o monstro começar a marcar um golpe de dano
        for (int t = 0; t < 600 && Combate::estado().monstros[i].preparando <= 0; t++) passar(1.0f / 60);
        assert(Combate::estado().monstros[i].preparando > 0);
        int golpe = Combate::estado().monstros[i].golpeAtual;
        if (GOLPES[golpe].poder > 0 && Acao::alcanceDoGolpe(golpe).area != Acao::A_PROJETIL) {
            jogo.jogador.x = 30;   // fugiu para longe
            Combate::posicaoExataDoHeroi(jogo, 30, 10);
            int vida = jogo.jogador.vida;
            passar(1.2f);
            assert(jogo.jogador.vida == vida);
        }
    }
    // 6. Veneno no herói: perde vida aos poucos, mas para em 1.
    salaVazia();
    {
        Combate::EfeitoDeStatus& e = Combate::estado().heroi.efeito;
        e.status = ENVENENADO;
        e.tempo = 6;
        jogo.jogador.vida = 4;
        passar(7);
        assert(jogo.jogador.vida == 1);
        assert(e.status == SEM_STATUS);
    }
    // 7. Monstro congelado não ataca nem anda.
    salaVazia();
    {
        int i = novoMonstro(21, 10, 8, CACANDO);
        Combate::estado().monstros[i].efeito.status = CONGELADO;
        Combate::estado().monstros[i].efeito.tempo = 1.5f;
        assert(Combate::monstroOcupado(jogo, i));
        int desde = Combate::estado().ultimoEvento;
        passar(1.0f);
        assert(contarEventos(Combate::EV_GOLPE, desde) == 0);
    }
    // 8. Bomba de fumaça: os monstros param de caçar e não atacam por 5 s.
    salaVazia();
    {
        int i = novoMonstro(21, 10, 8, CACANDO);
        jogo.jogador.mochila[I_BOMBA_DE_FUMACA] = 1;
        assert(usarItemForaDaBatalha(jogo, I_BOMBA_DE_FUMACA));
        assert(andarAtual(jogo).monstros[i].estado == VAGANDO);
        assert(Combate::heroiEscondido(jogo));
        int vida = jogo.jogador.vida;
        passar(4.5f);
        assert(jogo.jogador.vida == vida);
    }
    // 9. Antídoto tira o status; a poção também; o Éter recarrega os golpes.
    salaVazia();
    {
        Combate::EfeitoDeStatus& e = Combate::estado().heroi.efeito;
        e.status = QUEIMADO;
        e.tempo = 4;
        jogo.jogador.mochila[I_ANTIDOTO] = 1;
        assert(usarItemForaDaBatalha(jogo, I_ANTIDOTO));
        assert(e.status == SEM_STATUS);
        e.status = ENVENENADO;
        e.tempo = 4;
        jogo.jogador.mochila[I_POCAO_DE_VIDA] = 1;
        assert(Combate::beberPocao(jogo));   // vida cheia, mas com status: bebe
        assert(e.status == SEM_STATUS);
        Combate::usarGolpe(jogo, 25, 10);
        assert(!Combate::golpePronto(jogo, 0));
        jogo.jogador.mochila[I_ETER] = 1;
        assert(usarItemForaDaBatalha(jogo, I_ETER));
        passar(0.45f);   // só o intervalo entre golpes (o Golpe tem 0,55 s de recarga)
        assert(Combate::golpePronto(jogo, 0));
    }
    // 10. Desmaiar: perde uma vida, volta cheio e fica invencível um pouco.
    salaVazia();
    {
        novoMonstro(21, 10, 8, CACANDO);
        int vidas = jogo.jogador.vidas;
        jogo.jogador.vida = 0;
        passar(0.1f);
        assert(jogo.jogador.vidas == vidas - 1);
        assert(jogo.jogador.vida == jogo.jogador.vidaMaxima);
        assert(Combate::estado().heroi.invencivel > 0);
        assert(andarAtual(jogo).monstros[0].estado == VAGANDO);
    }
    // 11. Rolar: invencível durante o rolamento e com recarga.
    salaVazia();
    {
        assert(Combate::rolar(jogo, 1, 0));
        assert(Combate::estado().heroi.rolando > 0);
        assert(!Combate::rolar(jogo, 1, 0));
        passar(1.0f);
        assert(Combate::rolar(jogo, -1, 0));
    }
    // 12. Andar para cima de um monstro não começa mais batalha: só bloqueia.
    salaVazia();
    {
        novoMonstro(21, 10, 3, VAGANDO);
        jogo.esperaDoJogadorMs = 0;
        processarTecla(jogo, TECLA_DIREITA);
        assert(jogo.jogador.x == 20);
        assert(jogo.batalhaPendente < 0);
    }
    // 13. Subir de nível com 4 golpes: escolhe o lugar (nos testes, troca o mais fraco).
    salaVazia();
    {
        Jogador& j = jogo.jogador;
        int nivel = j.nivel;
        Combate::ganharExperiencia(jogo, experienciaParaNivel(nivel + 1) - j.experiencia, 0);
        assert(j.nivel == nivel + 1);
    }
    // 14. Mira: a coluna cai no cursor, até o alcance; o golpe em si mesmo fica no herói.
    salaVazia();
    {
        Combate::Mira mi = Combate::mirarGolpe(jogo, G_LABAREDA, 22, 10);
        if (Acao::formaDoGolpe(G_LABAREDA) == Acao::F_COLUNA) assert(std::fabs(mi.tx - 22) < 0.2f);
        Combate::Mira longe = Combate::mirarGolpe(jogo, G_LABAREDA, 35, 10);
        if (Acao::formaDoGolpe(G_LABAREDA) == Acao::F_COLUNA) assert(longe.tx < 25);
        Combate::Mira escudo = Combate::mirarGolpe(jogo, G_ESCUDO, 30, 10);
        assert(escudo.emSi && escudo.tx == 20);
    }
    std::cout << "OK (v1.33): combate de ação no solo (golpes, recarga, surpresa, monstros, esquiva, "
                 "status, fumaça, itens, desmaio, rolamento, bloqueio, nível, mira)\n";
    return 0;
}
