// multi.h
// -----------------------------------------------------------------------------
// v1.36: MULTIPLAYER EM CIMA DO SOLO. Até 4 heróis no MESMO jogo: o mapa, os
// monstros, os NPCs, a loja, as salas e os chefes são os do solo.
//
// A ideia: o código do solo foi escrito para UM herói (jogo.jogador, as
// visões do jogo e o Combate::estado().heroi). Em vez de reescrever tudo, cada
// participante guarda a "vez" dele aqui; para o herói k agir, ativar(jogo, k)
// TROCA a vez dele com a que está no Jogo. Assim moverJogador, usarItem,
// usarGolpe, a loja, os golpes dos monstros... continuam iguais e valem para
// o herói ativo.
//
// Regra: fora dos laços que passam por todos os heróis, o ativo é sempre o
// participante LOCAL (o de quem está nesta tela). Use Multi::Como para ativar
// outro por um instante (ele volta sozinho no fim do bloco).
//
// No solo (ligado() == false) nada disso troca nada: só existe o participante 0.
// Este arquivo é só lógica (a rede fica em grafico/rede_multi.cpp).
// -----------------------------------------------------------------------------
#pragma once
#include <string>
#include <vector>
#include "jogo.h"
#include "combate.h"

namespace Multi {

const int MAX_JOGADORES = 4;
// Levantar um colega caído: segurar E perto dele por este tempo (segundos).
const float TEMPO_DO_RESGATE = 2.0f;
const float DISTANCIA_DO_RESGATE = 1.6f;   // em casas (o vizinho, até na diagonal)

// O que é de cada herói e mora no Jogo (e no Combate) enquanto ele é o ativo.
struct Vez {
    Jogador jogador{};
    Combate::Heroi heroi;
    bool linhaDeVisao[MAPA_ALTURA][MAPA_LARGURA] = {};
    bool visivel[MAPA_ALTURA][MAPA_LARGURA] = {};
    Luz luz[MAPA_ALTURA][MAPA_LARGURA] = {};
    bool luzDeTocha[MAPA_ALTURA][MAPA_LARGURA] = {};
    int distanciaAteJogador[MAPA_ALTURA][MAPA_LARGURA] = {};
    int esperaDoJogadorMs = 0;
    bool descansando = false, furtivo = false, furtivoLigado = false;
    int msDeDescanso = 0, segundosDeDescanso = 0;
    std::vector<std::string> mensagensDoTurno, historico;
    std::vector<int> tiposDoHistorico;
    int tipoDoTurno = 0;
    std::string faixa;
    int tipoDaFaixa = 0;
    long long faixaAte = 0;
    bool chefeAVista = false;
};

struct Participante {
    bool ocupado = false;     // a vaga tem alguém
    bool remoto = false;      // joga de outro computador (a tela é a dele)
    bool conectado = true;    // remoto que caiu da rede: o herói fica parado
    bool shift = false;       // Shift segurado (andar furtivo)
    bool interagir = false;   // E segurado (levantar um colega caído)
    bool caido = false;       // vida zerou: espera um colega levantar (E)
    float resgate = 0;        // quanto do resgate já foi feito (segundos)
    int escada = 0;           // +1: quer descer; -1: quer subir (esperando os colegas)
    // Golpes novos esperando a escolha (tecla G): do nível ou de um pergaminho
    // lido (o pergaminho volta se ele não aprender).
    struct GolpeNovo { int golpe; int pergaminho; };
    std::vector<GolpeNovo> golpesNovos;
    // Para a rede: as mensagens que o herói remoto ainda não recebeu.
    struct Mensagem { std::string texto; int tipo; };
    std::vector<Mensagem> caixaDeSaida;
    std::vector<int> conquistasNovas;   // conquistas que ele ganhou (cada um guarda as suas)
    Vez vez;                  // a vez dele (quando ele NÃO é o ativo)
};

// Quem saiu da sala (ou ainda não voltou, num save do multiplayer): o herói
// fica guardado e volta para quem entrar com o mesmo nome.
struct Reserva {
    std::string nome;
    Vez vez;
    std::vector<Participante::GolpeNovo> golpesNovos;
};

struct Sessao {
    bool ligado = false;
    std::vector<Reserva> reservas;
    int ativo = 0;            // quem está no Jogo agora
    int local = 0;            // o herói desta tela
    int desmaiosDoGrupo = 0;  // quantas vezes todos caíram (o combate compara)
    bool convidado = false;   // esta tela só mostra o jogo de outro computador (não simula nem salva)
    Participante p[MAX_JOGADORES];
};

Sessao& sessao();
bool ligado();
int ativo();
int local();
bool ocupado(int k);
// O herói ativo joga de outro computador (as telas dele vão pela rede).
bool ativoRemoto();

// Liga o multiplayer com o herói "local" (o que está no Jogo agora) na vaga
// "local". As outras vagas começam vazias.
void ligar(Jogo& jogo, int local);
void desligar();

// Troca o herói ativo (ver o começo do arquivo).
void ativar(Jogo& jogo, int k);
struct Como {
    Jogo& jogo;
    int antes;
    Como(Jogo& j, int k) : jogo(j), antes(ativo()) { ativar(jogo, k); }
    ~Como() { ativar(jogo, antes); }
    Como(const Como&) = delete;
    Como& operator=(const Como&) = delete;
};

// Qualquer herói, ativo ou não.
Jogador& jogadorDe(Jogo& jogo, int k);
const Jogador& jogadorDe(const Jogo& jogo, int k);
Combate::Heroi& heroiDe(int k);
// A vez inteira de um herói que NÃO é o ativo (para a rede e o save).
Vez& vezGuardada(int k);

// Passa por todos os heróis, cada um ativo na sua vez (no solo: só o 0).
template <class F> void paraCada(Jogo& jogo, F f) {
    if (!ligado()) { f(0); return; }
    for (int k = 0; k < MAX_JOGADORES; k++) {
        if (!sessao().p[k].ocupado) continue;
        Como c(jogo, k);
        f(k);
    }
}

// Um herói de pé na casa (x, y) (-1 = nenhum). "menos" fica de fora.
int heroiEm(const Jogo& jogo, int x, int y, int menos = -1);
bool algumHeroiEm(const Jogo& jogo, int x, int y);
// Algum herói (de pé ou caído) na casa: os monstros não pisam em cima.
bool heroiNaCasa(const Jogo& jogo, int x, int y);
// O herói mais perto (de pé) a no máximo "raio" casas, em cada eixo, de (x, y).
bool heroiPerto(const Jogo& jogo, int x, int y, int raio);
// O herói de pé mais perto do ponto (pela distância em linha reta).
int maisPerto(const Jogo& jogo, float x, float y);
// O herói de pé que o monstro em (x, y) persegue: o mais perto pelo caminho
// (o mapa de distâncias de cada um), e, empatado, pela linha reta.
int alvoDoMonstro(const Jogo& jogo, int x, int y);
// Alguém de pé? (todos caídos = o grupo desmaia)
bool alguemDePe(const Jogo& jogo);
bool caido(int k);

// O Shift do herói ativo (o do teclado, se for o local).
bool shiftDoAtivo();

// Visão: a luz de todos os heróis ilumina, e cada um vê o que os colegas veem.
// Chame depois de qualquer herói andar.
void atualizarVisaoDeTodos(Jogo& jogo);

// Depois do tempo do mapa andar: os resgates (E perto de um colega caído).
void depoisDoTempo(Jogo& jogo, int ms);
// Quantos heróis estão na partida.
int quantos();
// O nível que os monstros acompanham (a média do grupo, arredondada para cima).
int nivelDoGrupo(const Jogo& jogo);

// Um texto com o nome do herói ativo ("Natã"), para as mensagens dos colegas.
std::string nomeDoAtivo(const Jogo& jogo);
// Mensagem para todos os heróis (cada um no seu registro).
void mensagemParaTodos(Jogo& jogo, const std::string& texto, int tipo = 0);
// Anúncios do mundo (o chefe ficou furioso, chegou um reforço...): enquanto
// um ParaTodos existir, adicionarMensagem manda para todos os heróis.
struct ParaTodos {
    bool antes;
    ParaTodos();
    ~ParaTodos();
};
bool paraTodos();
// adicionarMensagem avisa aqui (a rede entrega ao herói remoto ativo).
void guardarParaARede(const std::string& texto, int tipo);

}  // namespace Multi
