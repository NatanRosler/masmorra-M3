// Testes do combate de ação no solo (v1.33, src/combate.cpp).
// Para rodar no Linux, a partir da pasta do projeto:
//   g++ -std=c++17 -O0 -Isrc tests/combate_test.cpp tests/sem_tela.cpp src/*.cpp -o /tmp/combate_test
//   /tmp/combate_test
#include "jogo.h"
#include "combate.h"
#include "monstros.h"
#include "itens.h"
#include "terminal.h"
#include "sala_do_chefe.h"
#include "mapa.h"
#include "salvar.h"
#include <unistd.h>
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
        assert(usarItem(jogo, I_BOMBA_DE_FUMACA));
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
        assert(usarItem(jogo, I_ANTIDOTO));
        assert(e.status == SEM_STATUS);
        e.status = ENVENENADO;
        e.tempo = 4;
        jogo.jogador.mochila[I_POCAO_DE_VIDA] = 1;
        assert(Combate::beberPocao(jogo));   // vida cheia, mas com status: bebe
        assert(e.status == SEM_STATUS);
        Combate::usarGolpe(jogo, 25, 10);
        assert(!Combate::golpePronto(jogo, 0));
        jogo.jogador.mochila[I_ETER] = 1;
        assert(usarItem(jogo, I_ETER));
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
    // 12. Andar para cima de um monstro só bloqueia (a luta é com os golpes).
    salaVazia();
    {
        novoMonstro(21, 10, 3, VAGANDO);
        jogo.esperaDoJogadorMs = 0;
        processarTecla(jogo, TECLA_DIREITA);
        assert(jogo.jogador.x == 20);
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
    // ---- Chefes (v1.34) ------------------------------------------------------------
    // 15. Andar 3: entrar na sala do Rei Goblin fecha o portão, o grupo caça e o Rei
    //     anda atrás do herói (sem sair da sala); com metade da vida, chama um guarda.
    {
        iniciarJogo(jogo, 4242);
        jogo.modoAutomatico = true;
        voltarAoComecoDoAndar(jogo, 3);
        Andar& a = andarAtual(jogo);
        int rei = chefeDaSala(a);
        assert(a.salaDoChefe.existe && rei >= 0);
        // o herói entra na sala, longe do Rei
        int hx = -1, hy = -1, melhor = -1;
        for (int y = 0; y < MAPA_ALTURA; y++)
            for (int x = 0; x < MAPA_LARGURA; x++) {
                if (!dentroDaSalaDoChefe(a, x, y) || a.mapa.celulas[y][x] != CHAO || monstroEm(a, x, y) >= 0) continue;
                int d = std::abs(x - a.monstros[rei].x) + std::abs(y - a.monstros[rei].y);
                if (d > melhor) { melhor = d; hx = x; hy = y; }
            }
        assert(hx >= 0);
        jogo.jogador.x = hx;
        jogo.jogador.y = hy;
        jogo.jogador.vida = jogo.jogador.vidaMaxima = 100000;   // só olhando o Rei
        atualizarVisao(jogo);
        Combate::reiniciar(jogo);
        jogo.esperaDoJogadorMs = 0;
        processarTecla(jogo, 'z');   // qualquer tecla: confere a sala do chefe
        avancarTempo(jogo, 16);
        assert(jogo.portaoFechado);
        assert(a.monstros[rei].estado == CACANDO);
        int antes = std::abs(a.monstros[rei].x - hx) + std::abs(a.monstros[rei].y - hy);
        for (int k = 0; k < 300; k++) { avancarTempo(jogo, 16); jogo.jogador.vida = jogo.jogador.vidaMaxima; }
        int depois = std::abs(a.monstros[rei].x - hx) + std::abs(a.monstros[rei].y - hy);
        assert(depois < antes);                                       // ele veio atrás
        for (int i = 0; i < a.numMonstros; i++)
            if (a.monstros[i].vivo && (a.monstros[i].guarda || i == rei)) assert(dentroDaSalaDoChefe(a, a.monstros[i].x, a.monstros[i].y));
        // o portão não deixa o herói sair
        int vivosAntes = 0;
        for (int i = 0; i < a.numMonstros; i++) vivosAntes += a.monstros[i].vivo;
        a.monstros[rei].vida = vidaMaximaDoMonstro(a.monstros[rei]) / 2;
        avancarTempo(jogo, 16);
        int vivosDepois = 0;
        for (int i = 0; i < a.numMonstros; i++) vivosDepois += a.monstros[i].vivo;
        assert(vivosDepois == vivosAntes + 1);                        // chegou o guarda
        assert(Combate::estado().monstros[rei].furioso);
    }
    // 16. O chefe final com metade da vida fica furioso (não dorme mais); o Golem
    //     perde a casca e vira Fogo.
    salaVazia();
    {
        Andar& a = andarAtual(jogo);
        int i = criarMonstroExtra(a, tipoDoChefe(), 22, 10, 30, TREVAS);
        a.numMonstros = std::max(a.numMonstros, i + 1);
        a.monstros[i].estado = CACANDO;
        a.monstros[i].vida = vidaMaximaDoMonstro(a.monstros[i]) / 2 - 1;
        Combate::estado().monstros[i] = Combate::MonstroEmCombate();
        passar(0.05f);
        assert(Combate::estado().monstros[i].furioso);
        jogo.jogador.mochila[I_ETER] = 0;
        Combate::EfeitoDeStatus& e = Combate::estado().monstros[i].efeito;
        e.status = SEM_STATUS;
        // um Pó do Sono nele não pega
        Combate::estado().heroi.selecionado = 0;
        jogo.jogador.golpes[0] = G_PO_DO_SONO;
        jogo.jogador.precisaoExtra = 200;
        Combate::estado().heroi.recarga[0] = 0;
        Combate::estado().heroi.entreGolpes = 0;
        Combate::usarGolpe(jogo, 22, 10);
        assert(e.status != ADORMECIDO);
    }
    salaVazia();
    {
        Andar& a = andarAtual(jogo);
        int golem = -1;
        for (int t = 0; t < NUM_TIPOS_DE_MONSTRO; t++) if (salaDoMiniChefe(t) == FORJA_DO_GOLEM) golem = t;
        int i = criarMonstroExtra(a, golem, 22, 10, 30, PEDRA);
        a.numMonstros = std::max(a.numMonstros, i + 1);
        a.monstros[i].estado = CACANDO;
        a.monstros[i].elemento = PEDRA;
        Combate::estado().monstros[i] = Combate::MonstroEmCombate();
        assert(Combate::elementoDoMonstro(jogo, i) == PEDRA);
        a.monstros[i].vida = vidaMaximaDoMonstro(a.monstros[i]) / 2 - 1;
        passar(0.05f);
        assert(Combate::estado().monstros[i].cascaQuebrada);
        assert(Combate::elementoDoMonstro(jogo, i) == FOGO);
    }
    // 17. Andar 9: o esqueleto do Necromante que cai levanta de novo uns segundos depois.
    {
        iniciarJogo(jogo, 4242);
        jogo.modoAutomatico = true;
        voltarAoComecoDoAndar(jogo, 9);
        Andar& a = andarAtual(jogo);
        int necro = chefeDaSala(a), osso = -1;
        assert(a.salaDoChefe.tipo == ALTAR_DO_NECROMANTE && necro >= 0);
        for (int i = 0; i < a.numMonstros; i++) if (a.monstros[i].vivo && a.monstros[i].guarda) osso = i;
        assert(osso >= 0);
        jogo.jogador.vida = jogo.jogador.vidaMaxima = 100000;
        Combate::reiniciar(jogo);
        for (int i = 0; i < a.numMonstros; i++) if (a.monstros[i].guarda || i == necro) a.monstros[i].estado = CACANDO;
        a.monstros[osso].vida = 1;
        Combate::EfeitoDeStatus& e = Combate::estado().monstros[osso].efeito;
        e.status = QUEIMADO;   // o fogo derruba de vez (sem se montar sozinho)
        e.tempo = 4;
        passar(1.1f);
        assert(!a.monstros[osso].vivo);
        passar(4.5f);
        assert(a.monstros[osso].vivo);
        assert(Combate::estado().esqueletosLevantados == 1);
    }
    // 18. Salvar e continuar (save versão 10, sem os PP): os golpes e a vida voltam iguais.
    {
        char pasta[] = "/tmp/masmorra_teste_XXXXXX";
        assert(mkdtemp(pasta) && chdir(pasta) == 0);
        iniciarJogo(jogo, 777);
        jogo.modoAutomatico = false;   // nos testes o save fica desligado
        jogo.jogador.golpes[1] = G_LABAREDA;
        jogo.jogador.vida = 7;
        assert(salvarPartida(jogo));
        static Jogo outro;
        assert(carregarPartida(outro));
        assert(outro.jogador.golpes[1] == G_LABAREDA && outro.jogador.vida == 7);
        assert(outro.jogador.numGolpes == jogo.jogador.numGolpes && outro.andar == jogo.andar);
        apagarPartidaSalva();
        jogo.modoAutomatico = true;
    }
    // 19. Desmaiar fora da luta (na lava) com o portão fechado: o portão abre e o
    //     grupo do chefe volta a vagar (antes o herói ficava trancado do lado de fora).
    {
        iniciarJogo(jogo, 4242);
        jogo.modoAutomatico = true;
        voltarAoComecoDoAndar(jogo, 3);
        Andar& a = andarAtual(jogo);
        int rei = chefeDaSala(a);
        int hx = -1, hy = -1;
        for (int y = 0; y < MAPA_ALTURA && hx < 0; y++)
            for (int x = 0; x < MAPA_LARGURA && hx < 0; x++)
                if (dentroDaSalaDoChefe(a, x, y) && dentroDaSalaDoChefe(a, x + 1, y) && a.mapa.celulas[y][x] == CHAO &&
                    a.mapa.celulas[y][x + 1] == CHAO && monstroEm(a, x, y) < 0 && monstroEm(a, x + 1, y) < 0) { hx = x; hy = y; }
        assert(hx >= 0);
        jogo.jogador.x = hx;
        jogo.jogador.y = hy;
        atualizarVisao(jogo);
        Combate::reiniciar(jogo);
        jogo.esperaDoJogadorMs = 0;
        processarTecla(jogo, 'z');
        avancarTempo(jogo, 16);
        assert(jogo.portaoFechado && a.monstros[rei].estado == CACANDO);
        int vidas = jogo.jogador.vidas;
        a.mapa.celulas[hy][hx + 1] = LAVA;
        jogo.jogador.vida = 1;
        jogo.esperaDoJogadorMs = 0;
        processarTecla(jogo, TECLA_DIREITA);
        assert(jogo.jogador.vidas == vidas - 1 && jogo.jogador.vida == jogo.jogador.vidaMaxima);
        assert(!jogo.portaoFechado);
        assert(a.monstros[rei].estado != CACANDO);
        assert(Combate::estado().heroi.invencivel > 0);
    }
    std::cout << "OK (v1.35): desmaio na lava abre o portão do chefe\n";

    // 20. Éter (v1.36): golpes prontos, recarga em dobro e 40% menos dano por 10 s.
    {
        iniciarJogo(jogo, 777);
        jogo.modoAutomatico = true;
        Combate::reiniciar(jogo);
        Jogador& j = jogo.jogador;
        Combate::Estado& e = const_cast<Combate::Estado&>(Combate::estado());
        e.heroi.recarga[0] = e.heroi.recargaTotal[0] = 2.0f;
        j.mochila[I_ETER] = 1;
        assert(usarItem(jogo, I_ETER));
        assert(j.mochila[I_ETER] == 0 && e.heroi.recarga[0] == 0 && e.heroi.eter == Combate::DURACAO_DO_ETER);
        // A recarga corre em dobro.
        e.heroi.recarga[0] = 1.0f;
        Combate::atualizar(jogo, 100);
        assert(std::fabs(e.heroi.recarga[0] - 0.8f) < 0.01f);
        // Depois de 10 s acaba e volta ao normal.
        for (int k = 0; k < 100; k++) Combate::atualizar(jogo, 100);
        assert(e.heroi.eter == 0);
        e.heroi.recarga[0] = 1.0f;
        Combate::atualizar(jogo, 100);
        assert(std::fabs(e.heroi.recarga[0] - 0.9f) < 0.01f);
    }
    std::cout << "OK (v1.36): Éter com recarga em dobro por 10 s\n";
    std::cout << "OK (v1.35): salvar e continuar sem os PP\n";
    std::cout << "OK (v1.34, chefes): o Rei anda na sala e chama guarda, portão fechado, fúria do chefe, casca do Golem, esqueletos do Necromante\n";
    std::cout << "OK (v1.33): combate de ação no solo (golpes, recarga, surpresa, monstros, esquiva, "
                 "status, fumaça, itens, desmaio, rolamento, bloqueio, nível, mira)\n";
    return 0;
}
