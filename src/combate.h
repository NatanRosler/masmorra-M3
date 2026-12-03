// combate.h
// -----------------------------------------------------------------------------
// v1.33: COMBATE DE AÇÃO NO SOLO. No lugar da tela de batalha por turnos, a
// luta acontece no próprio mapa, em tempo real:
//
//   - o herói escolhe um golpe (teclas 1 a 4 ou um clique na barra) e usa com
//     o botão esquerdo do mouse, na direção do cursor; cada golpe tem o
//     formato e o alcance dele (acao.h);
//   - o PP virou tempo de recarga; Espaço rola (invencível por um instante);
//   - os monstros usam os golpes da espécie e marcam a área em vermelho no
//     chão antes de atacar (dá para sair de baixo);
//   - o dano usa a fórmula do solo (nível, ataque, defesa, elemento, arma,
//     crítico) e os atributos da ficha (precisão, esquiva, crítico);
//   - efeitos de status em tempo real: queimado, envenenado, congelado,
//     paralisado, adormecido, atordoado, preso, ofuscado e a semente.
//
// Este arquivo só tem a lógica (a tela lê o Estado e desenha). O estado do
// combate não vai no save: ao continuar uma partida, as recargas e os
// efeitos começam zerados.
// Posições em CASAS do mapa: a casa (3, 5) tem o centro em (3.0, 5.0).
// -----------------------------------------------------------------------------
#pragma once
#include "acao.h"
#include "golpes.h"
#include "monstros.h"

struct Jogo;

namespace Combate {

const int MAX_PROJETEIS = 48;
const int MAX_EVENTOS = 64;
const float ROLAR_DURACAO = 0.25f, ROLAR_DISTANCIA = 2.6f, ROLAR_RECARGA = 0.9f;
const float DURACAO_DA_FUMACA = 5.0f;
// Éter (v1.36): por 10 s os golpes recarregam no dobro da velocidade e o
// herói leva 40% menos dano dos golpes dos monstros.
const float DURACAO_DO_ETER = 10.0f;
const int REDUCAO_DO_ETER = 40;
// Entre um golpe e outro do herói (qualquer um), um instante: sem isso os 4
// golpes saíam juntos no mesmo quadro.
const float INTERVALO_ENTRE_GOLPES = 0.4f;

// Efeitos de status em tempo real (usam o enum Status de golpes.h).
struct EfeitoDeStatus {
    int status = SEM_STATUS;   // um por vez, como no Pokémon
    float tempo = 0;           // segundos que ainda faltam
    float total = 0;           // quanto durava (para o desenho)
    float tique = 0;           // relógio do dano por segundo e das travadas da paralisia
    float travado = 0;         // paralisia: "travou" por um instante
    float semente = 0;         // Semente Sanguessuga (soma com o status)
    int sementeDe = -1;        // quem plantou: -1 = o herói, i = o monstro i
    float tiqueDaSemente = 0;
    float ataqueBaixo = 0;     // Rosnado, Pavor: causa 33% menos dano
    float defesaBaixa = 0;     // Rugido, Ácido Corrosivo, Eclipse: leva 33% mais dano
    float forte = 0;           // Grito de Guerra: causa 33% mais dano
    float resistente = 0;      // Muralha, Armadura de Gelo: leva 33% menos dano
};

struct Heroi {
    float x = 0, y = 0;               // posição exata (a casa da lógica é jogador.x/y)
    float mirX = 1, mirY = 0;         // para onde o herói olha (o mouse)
    int selecionado = 0;              // golpe escolhido (0 a 3)
    float recarga[MAX_GOLPES] = {};   // segundos até cada golpe voltar
    float recargaTotal[MAX_GOLPES] = {};
    float entreGolpes = 0;            // INTERVALO_ENTRE_GOLPES depois de qualquer golpe
    float rolando = 0, rolarCd = 0;   // rolamento (Espaço)
    // Impulso: o rolamento e os golpes que avançam (Investida) empurram o
    // herói; quem anda com ele é a tela (main.cpp), casa por casa.
    float impulso = 0, impX = 0, impY = 0, impVelocidade = 0;
    float invencivel = 0;             // depois de desmaiar
    float escudoErguido = 0;          // golpe Escudo: bloqueia mais (segundos)
    float eter = 0;                   // Éter: recarga em dobro e menos dano (segundos)
    bool focado = false;              // Foco: o próximo golpe é crítico
    float pocaoCd = 0;
    float levouDano = 0;              // pisca vermelho quando apanha
    int ultimoAtacante = -1;          // o monstro que bateu por último (causa do desmaio)
    EfeitoDeStatus efeito;
};

struct MonstroEmCombate {
    float recarga = 0.4f;             // segundos até poder atacar de novo
    float preparando = 0;             // > 0: marcando a área de um golpe
    float avisoTotal = 0;             // quanto durava a marca (para o desenho encher)
    int golpeAtual = -1;
    float ax = 0, ay = 0, adx = 1, ady = 0, alvoX = 0, alvoY = 0;
    EfeitoDeStatus efeito;
    float levouDano = 0;              // pisca branco quando apanha
    // Chefes (a "fase 2" de cada um, com metade da vida):
    bool furioso = false;             // o chefe final: bate mais forte e não dorme nem congela;
                                      // o Rei Goblin já chamou o reforço
    bool cascaQuebrada = false;       // o Golem de Magma: virou Fogo (golpes de magma, defesa menor)
    int ultimoHeroi = 0;              // v1.36: o herói que acertou por último (o XP vai para ele)
};

// Um golpe que voa.
struct Projetil {
    bool ativo = false, doMonstro = false;
    int golpe = 0, dono = -1;         // dono: o índice do monstro (-1 = herói)
    int heroi = 0;                    // v1.36: qual herói atirou (multiplayer)
    float x = 0, y = 0, dx = 1, dy = 0, restante = 0;
};

// O que aconteceu (para a tela desenhar): "id" só cresce.
enum TipoEvento { EV_NADA, EV_GOLPE, EV_DANO, EV_ERROU, EV_CURA, EV_ROLOU, EV_NIVEL, EV_STATUS,
                  EV_BLOQUEIO, EV_FUMACA, EV_SURPRESA, EV_XP,
                  EV_FALA,       // v1.33 (chefes): um balão com a fala do monstro "quem"
                  EV_FURIA,      // o chefe ficou furioso / a casca do Golem quebrou (a tela treme)
                  EV_CHEGADA };  // um monstro chegou na luta (reforço, filhote, esqueleto que levantou)
struct Evento {
    int id = 0, tipo = EV_NADA, golpe = 0;
    int quem = -1;                    // quem age: -1 herói, i = monstro i
    int heroi = 0;                    // v1.36: o herói (multiplayer) quando é com o herói
    bool noHeroi = false;             // o dano/erro/status foi no herói
    float x = 0, y = 0, dx = 1, dy = 0, tx = 0, ty = 0;   // onde, direção, alvo
    int valor = 0, efic = 2;          // dano, cura, nível ou status; eficácia
    bool critico = false;
    int fala = -1;                    // EV_FALA: o texto em FALAS_DOS_CHEFES (v1.36: um número, que vai pela rede)
};

// As falas dos chefes na luta (EV_FALA).
enum FalaDoChefe { FALA_FURIA_DO_CHEFE, FALA_MAIS_GUARDAS, FALA_CASCA_PARTIU, FALA_FILHOTES, FALA_LEVANTA_SERVO,
                   NUM_FALAS_DOS_CHEFES };
extern const char* const FALAS_DOS_CHEFES[NUM_FALAS_DOS_CHEFES];

struct Estado {
    int andarDoEstado = -1;           // muda de andar: monstros e projéteis zeram
    Heroi heroi;
    MonstroEmCombate monstros[MAX_MONSTROS];
    Projetil tiros[MAX_PROJETEIS];
    Evento eventos[MAX_EVENTOS];
    int ultimoEvento = 0;
    float fumaca = 0;                 // Bomba de Fumaça: os monstros te perdem
    int musica = 0;                   // 0 masmorra, 1 batalha, 2 mini-chefe, 3 chefe
    float calmaria = 0;               // segundos sem ninguém caçando (volta a música)
    // Chefes: reforços chamados (Rei Goblin, Rainha Aranha), os esqueletos
    // que o Necromante levantou e os relógios da Rainha (filhotes e teias).
    int reforcos = 0, esqueletosLevantados = 0;
    float relogioDoNinho = 0, relogioDaTeia = 0;
    struct Levantar { int monstro = -1; float tempo = 0; };
    Levantar levantar[6];
};

// O estado do combate da partida (um só: o solo tem um herói).
Estado& estado();

// Começo de partida, desmaio: zera tudo (recargas, efeitos, projéteis).
void reiniciar(Jogo& jogo);

// Depois de um desmaio (na luta, na lava ou numa armadilha): o combate
// recomeça do zero, com o golpe escolhido e 2 s de invencibilidade.
// (No multiplayer não faz nada: quem cai fica no chão, ver multi.h.)
void depoisDoDesmaio(Jogo& jogo);
// v1.36 (multiplayer): só o mundo (monstros, projéteis, chefes) recomeça; o
// herói ativo fica como está.
void reiniciarMundo(Jogo& jogo);
// v1.36: o herói ativo recomeça (efeitos e recargas zerados, na casa dele,
// com o mesmo golpe escolhido) e fica "invencivel" segundos sem apanhar.
void reiniciarHeroi(Jogo& jogo, float invencivel);
// v1.36: o herói ativo caiu (multiplayer): perde os efeitos e o empurrão.
void heroiNoChao(Jogo& jogo);

// Um passo do combate (o jogo chama em avancarTempo, com o tempo que passou).
void atualizar(Jogo& jogo, int ms);

// ---- O herói -------------------------------------------------------------------
void escolherGolpe(Jogo& jogo, int slot);
// Usa o golpe escolhido na direção do ponto (alvoX, alvoY) do mapa.
bool usarGolpe(Jogo& jogo, float alvoX, float alvoY);
// Rola na direção (dx, dy) (parado: para onde o herói olha).
bool rolar(Jogo& jogo, float dx, float dy);
// A tela informa onde o herói está de verdade e para onde ele olha.
void posicaoExataDoHeroi(Jogo& jogo, float x, float y);
void mirar(Jogo& jogo, float alvoX, float alvoY);
// O empurrão do rolamento/Investida bateu em algo (parede, monstro, escada): para.
void pararImpulso(Jogo& jogo);
// Q: bebe a poção que cura mais sem desperdiçar (ou a única que tiver).
bool beberPocao(Jogo& jogo);

// Onde o golpe escolhido cai se for usado agora mirando em (alvoX, alvoY):
// a área (formato e alcance) e o ponto de origem e de chegada.
struct Mira {
    int golpe = -1;
    Acao::Alcance area{};
    float ox = 0, oy = 0, dx = 1, dy = 0, tx = 0, ty = 0;
    bool emSi = false;                // Escudo, curas, Grito de Guerra, Foco
};
Mira mirarGolpe(const Jogo& jogo, int golpe, float alvoX, float alvoY);
// Até onde o golpe chega a partir de quem usa (em casas).
float alcanceUtil(int golpe);
bool golpeEmSiMesmo(int golpe);

// O herói pode andar / atacar agora? (congelado, dormindo, preso... não)
bool heroiPodeAndar(const Jogo& jogo);
bool heroiPodeAgir(const Jogo& jogo);
float fatorDeVelocidade(const Jogo& jogo);   // paralisado: metade

// Itens: poção (cura o status), Antídoto, Éter e Bomba de Fumaça.
bool curarStatusDoHeroi(Jogo& jogo);
void recarregarGolpes(Jogo& jogo);   // a fonte, a curandeira: todos os golpes prontos
void beberEter(Jogo& jogo);          // golpes prontos e DURACAO_DO_ETER de recarga em dobro e escudo
void bombaDeFumaca(Jogo& jogo);

// ---- Para os monstros (monstros.cpp) --------------------------------------------
// O monstro "i" está ocupado (marcando um golpe, dormindo, congelado...) e não anda.
bool monstroOcupado(const Jogo& jogo, int i);
// O monstro "i" já alcança o herói com algum golpe: fica parado, atacando.
bool segurarPosicao(const Jogo& jogo, int i);
// Bomba de fumaça: os monstros não enxergam o herói.
bool heroiEscondido(const Jogo& jogo);

// Experiência e moedas de um monstro derrotado (sobe de nível, aprende golpes).
void ganharExperiencia(Jogo& jogo, int pontos, int moedas);

// Para a tela.
const char* nomeDoStatus(int status);
// O elemento do monstro agora (o Golem sem a casca é de Fogo).
int elementoDoMonstro(const Jogo& jogo, int i);
bool golpePronto(const Jogo& jogo, int slot);

}  // namespace Combate
