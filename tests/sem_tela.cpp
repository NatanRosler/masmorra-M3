// sem_tela.cpp
// -----------------------------------------------------------------------------
// v1.32: para os TESTES automáticos (tests/*.cpp). A lógica do jogo chama
// funções de tela, teclado e som (tela.h, terminal.h, som.h); aqui todas
// existem, mas não fazem nada. Assim os testes rodam sem abrir janela.
// (Antes os testes usavam a versão de console, que saiu do jogo na v1.32.)
// -----------------------------------------------------------------------------
#include "tela.h"
#include "terminal.h"
#include "som.h"
#include <chrono>
#include <string>
#include <thread>
#include <vector>

// ---- tela.h ---------------------------------------------------------------------
void desenharJogo(const Jogo&) {}
void posicaoDaCamera(const Jogo&, int& cameraX, int& cameraY) { cameraX = cameraY = 0; }
void desenharAjuda(const Jogo&) {}
void mostrarFala(const Jogo&, int, const std::vector<std::string>&) {}
void mostrarHistoria(const Jogo&, const std::vector<std::string>&) {}
void cenaDaCorneta(const Jogo&, int, bool) {}
void cenaDoChefe(const Jogo&, int, const std::vector<std::string>&, bool) {}
int escolherNaFicha(const Jogo&, int&) { return -1; }
int escolherNaMochila(const Jogo&, const std::vector<int>&, int&) { return -1; }
bool mochilaMostraEquipamento() { return true; }
int escolherGolpeParaEsquecer(const Jogo&, int, bool) { return -1; }
void alternarMapaInteiro() {}
void mostrarDiario(const Jogo&) {}
void mostrarConquistas(const Jogo*) {}
void cenaDoMiniChefe(const Jogo&, int, bool) {}
void falaDoChefeNaBatalha(const Jogo&, const Batalha&, int, const std::string&) {}
void mostrarFinal(const Jogo&, const std::vector<std::string>&) {}
void mudarZoomDoMapa(int) {}
void mostrarBestiario(const Jogo*) {}
void desenharHistorico(const Jogo&) {}
void animarBatalha(const Jogo&, const Batalha&, int, int, int, int, int, bool, int) {}
void efeitoNoMapa(const Jogo&, int, int, int, int) {}
void desenharMorte(const Jogo&) {}
void desenharCriacao(const Criacao&) {}
void desenharPagina(const std::string&, const std::vector<std::string>&, const std::string&) {}
void desenharBatalha(const Jogo&, const Batalha&) {}
void desenharMenuEmCaixa(const std::string&, const std::vector<std::string>&, const std::string&, int) {}
void forcarLimpezaDaTela() {}
void desenharDica(const Jogo&, const std::string&, const std::string&, bool) {}
void desenharAviso(const std::string&, const std::string&) {}

// ---- terminal.h -----------------------------------------------------------------
void definirModoTexto(bool) {}
void irParaAPastaDoPrograma() {}
void iniciarTerminal() {}
void finalizarTerminal() {}
int lerTecla() { return TECLA_ESC; }
int lerTeclaComEspera(int) { return TECLA_NENHUMA; }
long long relogioMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
bool shiftSegurado() { return false; }
void escreverNaTela(const std::string&) {}
void esperarMs(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
bool tamanhoDoTerminal(int& colunas, int& linhas) {
    colunas = 80;
    linhas = 24;
    return true;
}
std::string ansiPosicao(int, int) { return ""; }
std::string ansiCor(int, int) { return ""; }
std::string ansiResetar() { return ""; }

// ---- som.h ----------------------------------------------------------------------
void tocarSom(Som) {}
void tocarSomComTom(Som, float) {}
void tocarVoz(Voz, int) {}
void tocarAmbiente(Ambiente) {}
void volumeDasSalas(float, float) {}
void tocarPasso(Passo, float) {}
void tocarMusica(Musica) {}
bool alternarSom() { return false; }
bool somLigado() { return false; }
void aplicarVolumes() {}
