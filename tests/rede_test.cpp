// Testes da rede do multiplayer (v1.36, src/grafico/rede_multi.cpp): um
// anfitrião e um convidado de verdade, em dois processos, pelo 127.0.0.1.
//   g++ -std=c++17 -O0 -Isrc -Isrc/grafico tests/rede_test.cpp tests/sem_tela.cpp src/*.cpp \
//       src/grafico/coop_rede.cpp src/grafico/rede_multi.cpp -o /tmp/rede_test
//   /tmp/rede_test
#include "jogo.h"
#include "combate.h"
#include "multi.h"
#include "monstros.h"
#include "itens.h"
#include "rede_multi.h"
#include "terminal.h"
#include <sys/wait.h>
#include <unistd.h>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <iostream>

// O que a rede chama da tela (aqui não tem tela).
static int baloes = 0, cenas = 0;
void mostrarBaloesDoNpc(const Jogo&, int, int, const std::vector<std::string>&) { baloes++; }
void abrirPainelDeEscolha(int, const std::string&, const std::vector<std::string>&, const std::vector<std::string>&) {}
void tocarCenaDoMultiplayer(const Jogo&, const std::vector<uint8_t>&) {
    cenas++;
    RedeMulti::cenaTerminou();
}
void definirPosicaoLivre(float, float, int) {}

static Jogo jogo;

// Roda quadros (~60 por segundo) por "segundos", ou até "pronto" dar true.
template <class F> static bool rodar(double segundos, F pronto) {
    long long fim = relogioMs() + (long long)(segundos * 1000);
    while (relogioMs() < fim) {
        RedeMulti::quadro();
        if (pronto()) return true;
        esperarMs(16);
    }
    return false;
}
static bool rodar(double segundos) { return rodar(segundos, [] { return false; }); }

static Criacao heroi(const std::string& nome, int elemento) {
    Criacao c;
    criacaoPadrao(c);
    c.nome = nome;
    c.elemento = elemento;
    return c;
}

// Uma sala de chão em volta da chegada do andar 1, sem monstros (para andar).
static void andarVazio() {
    Andar& a = andarAtual(jogo);
    a.numMonstros = 0;
    int x0 = jogo.jogador.x, y0 = jogo.jogador.y;
    for (int y = std::max(1, y0 - 4); y <= std::min(MAPA_ALTURA - 2, y0 + 4); y++)
        for (int x = std::max(1, x0 - 8); x <= std::min(MAPA_LARGURA - 2, x0 + 8); x++) {
            a.mapa.celulas[y][x] = CHAO;
            a.zonaSegura[y][x] = false;
        }
    a.numNpcs = 0;
    a.numEspeciais = 0;
    a.numArmadilhas = 0;
    a.numItens = 0;
}

static int convidado(bool voltar) {
    std::string erro;
    if (!RedeMulti::conectar(jogo, "127.0.0.1", heroi("Bia", AGUA), erro)) { std::printf("conectar: %s\n", erro.c_str()); return 10; }
    if (!rodar(5, [] { return RedeMulti::situacao() != 0; })) return 11;
    if (RedeMulti::situacao() < 0) { std::printf("erro: %s\n", RedeMulti::erroDaConexao().c_str()); return 12; }
    if (!rodar(5, [] { return RedeMulti::situacao() == 2; })) return 13;
    // A foto trouxe o mundo: eu sou a vaga 1, o anfitrião é o 0.
    if (Multi::local() != 1 || jogo.jogador.nome != "Bia" || Multi::jogadorDe(jogo, 0).nome != "Ana") return 14;
    if (voltar) {
        // Voltou depois de cair: o mesmo herói (com a poção que ganhou antes).
        if (jogo.jogador.mochila[I_ETER] != 7) return 30;
        RedeMulti::fechar();
        return 0;
    }
    int x0 = jogo.jogador.x;
    // Anda para a direita por 1 s: o anfitrião move o herói e a foto mostra.
    RedeMulti::Estado e;
    e.dx = 1;
    RedeMulti::estadoLocal(e);
    if (!rodar(2, [&] { return jogo.jogador.x >= x0 + 2; })) return 15;
    RedeMulti::estadoLocal(RedeMulti::Estado());
    // Uma ação: escolher o golpe 2 (o anfitrião aplica; a foto confirma).
    RedeMulti::acao(jogo, { RedeMulti::A_GOLPE, 2, 0, 0 });
    if (!rodar(2, [] { return Combate::estado().heroi.selecionado == 2; })) return 16;
    // A mensagem que o anfitrião mandou só para mim.
    if (!rodar(2, [] {
            for (const std::string& m : jogo.historico)
                if (m == "Só para a Bia") return true;
            return false;
        }))
        return 17;
    // O balão de um NPC e a cena que para todo mundo.
    if (!rodar(3, [] { return baloes > 0 && cenas > 0; })) return 18;
    // Espera o anfitrião acabar o teste (ele fecha a sala).
    rodar(6, [] { return RedeMulti::situacao() < 0; });
    // O último recado chega mesmo com a conexão já desligada.
    if (RedeMulti::erroDaConexao() != "O anfitrião fechou a sala.") {
        std::printf("erro no fim: %s\n", RedeMulti::erroDaConexao().c_str());
        return 19;
    }
    RedeMulti::fechar();
    return 0;
}

int main() {
    // O convidado (outro processo).
    pid_t filho = fork();
    if (filho == 0) {
        esperarMs(300);
        _exit(convidado(false));
    }
    // O anfitrião.
    iniciarJogo(jogo, 777);
    jogo.modoAutomatico = false;
    aplicarCriacao(jogo, heroi("Ana", FOGO));
    andarVazio();
    Combate::reiniciar(jogo);
    std::string erro;
    assert(RedeMulti::abrirSala(jogo, "Ana", erro));
    assert(rodar(5, [] { return Multi::quantos() == 2; }));
    assert(Multi::sessao().p[1].remoto && Multi::jogadorDe(jogo, 1).nome == "Bia");
    assert(Multi::jogadorDe(jogo, 1).elemento == AGUA);
    std::cout << "OK: o convidado entrou na sala\n";
    RedeMulti::comecarPartida(jogo);
    assert(vidaDoGrupoPorcento()==150);
    int x0 = Multi::jogadorDe(jogo, 1).x;
    assert(rodar(4, [&] { return Multi::jogadorDe(jogo, 1).x >= x0 + 2; }));
    std::cout << "OK: o anfitrião move o herói do convidado\n";
    assert(rodar(3, [] { return Multi::heroiDe(1).selecionado == 2; }));
    std::cout << "OK: a ação do convidado (escolher o golpe)\n";
    {
        Multi::Como c(jogo, 1);
        adicionarMensagem(jogo, "Só para a Bia");
    }
    rodar(0.5);
    // Um balão e uma cena para todos.
    RedeMulti::balaoDoNpc(0, 1, { "\"Olá!\"" });
    RedeMulti::cenaComecou({ 1, 0, 0, 0 });
    RedeMulti::cenaTerminou();
    int prontos = 0, total = 0;
    assert(rodar(4, [&] { return !RedeMulti::esperandoCena(prontos, total); }));
    std::cout << "OK: mensagem, balão e cena chegam ao convidado\n";
    // O teste do convidado acabou: ele espera a sala fechar.
    Multi::jogadorDe(jogo, 1).mochila[I_ETER] = 7;
    int status = 0;
    // Fecha a conexão dele (como se caísse): o herói fica guardado.
    rodar(1);
    RedeMulti::fechar();
    waitpid(filho, &status, 0);
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        std::printf("o convidado falhou: código %d\n", WIFEXITED(status) ? WEXITSTATUS(status) : -1);
        return 1;
    }
    std::cout << "OK: o convidado viu tudo pela foto do mundo\n";

    // Volta pelo nome: sai e entra de novo, e o herói é o mesmo.
    filho = fork();
    if (filho == 0) {
        // 1a vez: entra e sai.
        esperarMs(300);
        std::string e2;
        if (!RedeMulti::conectar(jogo, "127.0.0.1", heroi("Bia", AGUA), e2)) _exit(20);
        if (!rodar(5, [] { return RedeMulti::situacao() == 2; })) _exit(21);
        RedeMulti::fechar();
        esperarMs(1500);
        _exit(convidado(true));
    }
    iniciarJogo(jogo, 778);
    jogo.modoAutomatico = false;
    aplicarCriacao(jogo, heroi("Ana", FOGO));
    andarVazio();
    Combate::reiniciar(jogo);
    assert(RedeMulti::abrirSala(jogo, "Ana", erro));
    RedeMulti::comecarPartida(jogo);
    assert(rodar(5, [] { return Multi::quantos() == 2; }));
    assert(vidaDoGrupoPorcento()==150);
    Multi::jogadorDe(jogo, 1).mochila[I_ETER] = 7;
    assert(rodar(5, [] { return Multi::quantos() == 1; }));   // saiu
    assert(vidaDoGrupoPorcento()==100);
    assert(rodar(5, [] { return Multi::quantos() == 2; }));   // voltou
    assert(vidaDoGrupoPorcento()==150);
    rodar(3);
    RedeMulti::fechar();
    waitpid(filho, &status, 0);
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        std::printf("a volta do convidado falhou: código %d\n", WIFEXITED(status) ? WEXITSTATUS(status) : -1);
        return 1;
    }
    std::cout << "OK: quem sai e volta com o mesmo nome pega o mesmo herói\n";
    std::cout << "OK (v1.36): rede do multiplayer\n";
    return 0;
}
