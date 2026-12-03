// Testes do multiplayer em cima do solo (v1.36, src/multi.cpp), sem rede:
// dois heróis no mesmo Jogo.
//   g++ -std=c++17 -O0 -Isrc tests/multi_test.cpp tests/sem_tela.cpp src/*.cpp -o /tmp/multi_test
//   /tmp/multi_test
#include "jogo.h"
#include "combate.h"
#include "monstros.h"
#include "itens.h"
#include "multi.h"
#include "salvar.h"
#include <cstdio>
#include "terminal.h"
#include "mapa.h"
#include <cassert>
#include <cmath>
#include <iostream>

static Jogo jogo;

// Uma sala vazia de chão de (8, 3) a (40, 17), sem monstros, com dois heróis:
// o 0 (local) em (12, 10) e o 1 ("Bia") em (34, 10).
static void doisHerois() {
    Multi::desligar();
    iniciarJogo(jogo, 4242);
    jogo.modoAutomatico = true;
    Andar& a = andarAtual(jogo);
    a.numMonstros = 0;
    a.numNpcs = 0;
    a.numEspeciais = 0;
    a.numArmadilhas = 0;
    a.numItens = 0;
    for (int y = 3; y <= 17; y++)
        for (int x = 8; x <= 40; x++) {
            a.mapa.celulas[y][x] = CHAO;
            a.zonaSegura[y][x] = false;
        }
    jogo.jogador.x = 12;
    jogo.jogador.y = 10;
    atualizarVisao(jogo);
    Combate::reiniciar(jogo);
    Multi::ligar(jogo, 0);
    Criacao c;
    criacaoPadrao(c);
    c.nome = "Bia";
    c.elemento = AGUA;
    Multi::sessao().p[1].remoto = true;
    entrarNoMultiplayer(jogo, 1, c);
    Multi::jogadorDe(jogo, 1).x = 34;
    Multi::jogadorDe(jogo, 1).y = 10;
    Multi::heroiDe(1).x = 34;
    Multi::heroiDe(1).y = 10;
    Multi::atualizarVisaoDeTodos(jogo);
}

static int novoMonstro(int x, int y, int nivel, EstadoMonstro estado) {
    Andar& a = andarAtual(jogo);
    int i = criarMonstroExtra(a, 0, x, y, nivel, NORMAL);
    a.monstros[i].estado = estado;
    a.monstros[i].elemento = NORMAL;
    a.numMonstros = std::max(a.numMonstros, i + 1);
    Combate::estado().monstros[i] = Combate::MonstroEmCombate();
    return i;
}

static void passar(float segundos) {
    int quadros = (int)(segundos * 60);
    for (int k = 0; k < quadros && !jogo.morto; k++) avancarTempo(jogo, 16);
}

int main() {
    permitirSaveDoMultiplayer(false);   // a escada (troca de andar) salvaria a sala
    // 1. Entrar e trocar de herói.
    doisHerois();
    {
        assert(Multi::ligado() && Multi::quantos() == 2);
        std::string meu = jogo.jogador.nome;
        assert(Multi::jogadorDe(jogo, 1).nome == "Bia");
        assert(Multi::jogadorDe(jogo, 1).elemento == AGUA);
        assert(Multi::jogadorDe(jogo, 1).vidas == jogo.jogador.vidas);
        Combate::estado().heroi.selecionado = 2;
        {
            Multi::Como c(jogo, 1);
            assert(jogo.jogador.nome == "Bia" && Multi::ativo() == 1);
            assert(Combate::estado().heroi.selecionado == 0);
            Combate::estado().heroi.selecionado = 1;
        }
        assert(Multi::ativo() == 0 && jogo.jogador.nome == meu);
        assert(Combate::estado().heroi.selecionado == 2 && Multi::heroiDe(1).selecionado == 1);
        // Cada um vê o que o outro vê (e a luz do outro).
        assert(jogo.visivel[10][34] && jogo.visivel[10][12]);
    }
    std::cout << "OK: entrar no grupo e trocar o herói ativo\n";

    // 2. O monstro persegue e ataca o herói mais perto (a Bia), não o local.
    doisHerois();
    {
        int m = novoMonstro(36, 10, 12, CACANDO);
        (void)m;
        int vida0 = jogo.jogador.vida, vida1 = Multi::jogadorDe(jogo, 1).vida;
        passar(6);
        assert(jogo.jogador.vida == vida0);
        assert(Multi::jogadorDe(jogo, 1).vida < vida1 || Multi::caido(1));
    }
    std::cout << "OK: o monstro ataca o herói mais perto\n";

    // 3. O XP vai para quem derrubou.
    doisHerois();
    {
        int m = novoMonstro(36, 10, 5, DORMINDO);
        andarAtual(jogo).monstros[m].vida = 1;
        int xp0 = jogo.jogador.experiencia, xp1 = Multi::jogadorDe(jogo, 1).experiencia;
        int moedas1 = Multi::jogadorDe(jogo, 1).moedas;
        {
            Multi::Como c(jogo, 1);
            Combate::escolherGolpe(jogo, 0);
            assert(Combate::usarGolpe(jogo, 36, 10));
        }
        assert(!andarAtual(jogo).monstros[m].vivo);
        assert(jogo.jogador.experiencia == xp0);
        assert(Multi::jogadorDe(jogo, 1).experiencia > xp1);
        assert(Multi::jogadorDe(jogo, 1).moedas >= moedas1);
        // A mensagem foi para a Bia (e fica guardada para a rede).
        bool achou = false;
        for (auto& msg : Multi::sessao().p[1].caixaDeSaida) achou = achou || msg.texto.find("derrotou") != std::string::npos;
        assert(achou);
    }
    std::cout << "OK: o XP vai para quem derrubou\n";

    // 4. Caído: o colega levanta segurando E perto; todos caídos: o grupo desmaia.
    doisHerois();
    {
        int vidas = jogo.jogador.vidas;
        {
            Multi::Como c(jogo, 1);
            jogo.jogador.vida = 0;
            desmaiar(jogo, "teste");
        }
        assert(Multi::caido(1) && !jogo.morto && jogo.jogador.vidas == vidas);
        // Longe: segurar E não levanta.
        Multi::sessao().p[0].interagir = true;
        passar(3);
        assert(Multi::caido(1));
        // Perto: levanta em 2 s, com metade da vida.
        jogo.jogador.x = 33;
        Combate::estado().heroi.x = 33;
        Combate::estado().heroi.y = 10;
        passar(1);
        assert(Multi::caido(1));
        passar(1.2f);
        assert(!Multi::caido(1));
        assert(Multi::jogadorDe(jogo, 1).vida == std::max(1, Multi::jogadorDe(jogo, 1).vidaMaxima / 2));
        Multi::sessao().p[0].interagir = false;
        // Os dois caem: o grupo perde uma vida e acorda na entrada, de pé.
        {
            Multi::Como c(jogo, 1);
            jogo.jogador.vida = 0;
            desmaiar(jogo, "teste");
        }
        jogo.jogador.vida = 0;
        desmaiar(jogo, "teste");
        assert(!Multi::caido(0) && !Multi::caido(1));
        assert(jogo.jogador.vidas == vidas - 1 && Multi::jogadorDe(jogo, 1).vidas == vidas - 1);
        assert(jogo.jogador.vida == jogo.jogador.vidaMaxima);
        const Andar& a = andarAtual(jogo);
        const Jogador& b = Multi::jogadorDe(jogo, 1);
        assert(!(b.x == jogo.jogador.x && b.y == jogo.jogador.y));
        assert(std::abs(jogo.jogador.x - a.escadas.chegadaSobeX) + std::abs(jogo.jogador.y - a.escadas.chegadaSobeY) <= 3);
    }
    std::cout << "OK: levantar o colega e o desmaio do grupo\n";

    // 5. A escada espera o grupo todo.
    doisHerois();
    {
        Andar& a = andarAtual(jogo);
        a.mapa.celulas[10][13] = ESCADA_DESCE;
        processarTecla(jogo, TECLA_DIREITA);
        assert(jogo.andar == 1 && Multi::sessao().p[0].escada == 1);
        {
            Multi::Como c(jogo, 1);
            jogo.jogador.x = 14;
            jogo.esperaDoJogadorMs = 0;
            processarTecla(jogo, TECLA_ESQUERDA);
        }
        assert(jogo.andar == 2);
        const Jogador& b = Multi::jogadorDe(jogo, 1);
        assert(!(b.x == jogo.jogador.x && b.y == jogo.jogador.y));
        assert(std::abs(b.x - jogo.jogador.x) <= 3 && std::abs(b.y - jogo.jogador.y) <= 3);
        assert(Multi::sessao().p[0].escada == 0 && Multi::sessao().p[1].escada == 0);
    }
    std::cout << "OK: a escada espera o grupo\n";

    // 6. Golpe novo com 4 golpes: fica esperando a escolha (G).
    doisHerois();
    {
        Multi::Como c(jogo, 1);
        Jogador& j = jogo.jogador;
        j.numGolpes = 4;
        j.golpes[3] = G_GOLPE_FORTE;
        j.mochila[I_PERGAMINHO_DE_FOGO] = 1;
        assert(usarItem(jogo, I_PERGAMINHO_DE_FOGO));
        auto& fila = Multi::sessao().p[1].golpesNovos;
        assert(fila.size() == 1 && j.mochila[I_PERGAMINHO_DE_FOGO] == 0);
        int golpe = fila[0].golpe;
        resolverGolpeNovo(jogo, golpe, -1);   // não aprende: o pergaminho volta
        assert(fila.empty() && j.mochila[I_PERGAMINHO_DE_FOGO] == 1);
        assert(usarItem(jogo, I_PERGAMINHO_DE_FOGO));
        resolverGolpeNovo(jogo, golpe, 3);
        assert(j.golpes[3] == golpe && j.mochila[I_PERGAMINHO_DE_FOGO] == 0);
    }
    std::cout << "OK: golpe novo esperando a escolha\n";

    // 7. O save da sala: fica separado do solo e guarda os colegas pelo nome.
    doisHerois();
    {
        permitirSaveDoMultiplayer(true);
        jogo.modoAutomatico = false;   // (a partida de teste não salva)
        std::remove(ARQUIVO_DO_SAVE);
        Multi::jogadorDe(jogo, 1).moedas = 77;
        std::string meu = jogo.jogador.nome;
        {
            Multi::Como c(jogo, 1);   // mesmo com a Bia ativa, o principal do save é o anfitrião
            assert(salvarPartida(jogo));
        }
        assert(!existePartidaSalva() && existeMultiplayerSalvo());
        Multi::desligar();
        Jogo outro;
        assert(carregarMultiplayer(outro));
        assert(outro.jogador.nome == meu && Multi::ligado() && Multi::quantos() == 1);
        auto& reservas = Multi::sessao().reservas;
        assert(reservas.size() == 1 && reservas[0].nome == "Bia" && reservas[0].vez.jogador.moedas == 77);
        assert(vidaDoGrupoPorcento() == 100);
        apagarMultiplayerSalvo();
        assert(!existeMultiplayerSalvo());
        permitirSaveDoMultiplayer(false);
    }
    std::cout << "OK: o save da sala guarda os colegas\n";

    Multi::desligar();
    std::cout << "OK (v1.36): multiplayer sem rede\n";
    return 0;
}
