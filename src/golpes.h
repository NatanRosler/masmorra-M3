// golpes.h
// -----------------------------------------------------------------------------
// As regras da luta que não mudam: os elementos (e quem é forte contra quem),
// os efeitos de status, a tabela de golpes, os golpes que se aprendem por
// nível e as fórmulas dos atributos e da experiência, no estilo dos Pokémon
// clássicos.
//
// v1.35: era a primeira parte do antigo batalha.h. A batalha por turnos saiu
// do jogo; a luta agora é no mapa, em tempo real (acao.h e combate.h).
// -----------------------------------------------------------------------------
#pragma once

#include <string>

// ---- Elementos ---------------------------------------------------------------
enum Elemento {
    NORMAL,
    FOGO,
    AGUA,
    PLANTA,
    VENENO,
    PEDRA,
    // v1.23
    GELO,
    RAIO,
    TREVAS,
    LUZ,
    NUM_ELEMENTOS
};

extern const char* NOMES_DOS_ELEMENTOS[NUM_ELEMENTOS];

// Multiplicador do dano de um golpe do elemento "ataque" contra um lutador do
// elemento "defesa", em METADES: 1 = metade do dano, 2 = normal, 4 = dobro.
int eficacia(Elemento ataque, Elemento defesa);

// ---- Status ------------------------------------------------------------------
// O que cada um faz na luta está em combate.cpp (durações em segundos).
enum Status {
    SEM_STATUS,
    ENVENENADO,   // perde 3% da vida por segundo por 6 s (o herói para em 1 de vida)
    ADORMECIDO,   // parado por 3 a 4 s; acorda ao apanhar
    PARALISADO,   // metade da velocidade, recargas mais longas e "travadas"
    // v1.23
    QUEIMADO,     // perde 2% da vida por segundo por 4 s e bate mais fraco
    CONGELADO,    // parado por 1,2 a 1,5 s (um golpe de Fogo derrete o gelo na hora)
    OFUSCADO,     // a chance de acertar cai 20 pontos
    ATORDOADO,    // parado por 0,8 s
    PRESO         // preso numa teia ou numa vinha: não anda por 2 s (rolar solta)
};

extern const char* NOMES_DOS_STATUS[];

// ---- Golpes ------------------------------------------------------------------
enum EfeitoGolpe {
    SEM_EFEITO,
    ENVENENAR,
    ADORMECER,
    PARALISAR,
    SOBE_ATAQUE,     // quem usou bate 33% mais forte por 8 s
    SOBE_DEFESA,     // quem usou leva 33% menos dano por 6 s (o golpe Escudo: ergue o escudo por 4 s)
    BAIXA_ATAQUE,    // o alvo bate 33% mais fraco por 6 s
    BAIXA_DEFESA,    // o alvo leva 33% mais dano por 6 s
    DRENAR,          // quem usou recupera metade do dano causado
    DOIS_GOLPES,     // acerta duas vezes
    // v1.23
    QUEIMAR,
    CONGELAR,
    OFUSCAR,
    ATORDOAR,
    PRENDER,
    CURAR,           // quem usou recupera "chanceDoEfeito" % da vida máxima
    SANGUESSUGA,     // planta uma semente: por 8 s o alvo perde 1/16 da vida por segundo e você recupera
    FOCO,            // o próximo golpe de quem usou é crítico com certeza
    TRES_GOLPES      // acerta três vezes
};

struct Golpe {
    const char* nome;
    Elemento elemento;
    int poder;           // 0 = golpe de status (não causa dano)
    int precisao;        // chance de acertar, em %
    int recarga;         // v1.35: tempo até poder usar de novo, em centésimos de segundo
                         // (no lugar dos PP da batalha por turnos: quem tinha menos PP demora mais)
    EfeitoGolpe efeito;
    int chanceDoEfeito;  // em %, para golpes que causam dano e às vezes um efeito
    bool area;           // v1.23: a área do golpe é maior (acao.cpp)
};

// Os golpes do jogo. Os monstros e o jogador guardam o ÍNDICE do golpe nesta tabela.
enum IdGolpe {
    G_GOLPE, G_ESCUDO, G_GOLPE_FORTE, G_TOCHA, G_JATO_DAGUA, G_GRITO_DE_GUERRA,
    G_PO_DO_SONO, G_LAMINA_VENENOSA, G_GOLPE_DUPLO, G_PEDRADA,
    G_MORDIDA, G_ROSNADO, G_ATAQUE_RAPIDO, G_ARRANHAO, G_FOLHA_NAVALHA,
    G_LINGUA_GRUDENTA, G_FERRAO_VENENOSO, G_SUGAR_SANGUE, G_ESMAGAR, G_RUGIDO,
    G_CHICOTE_DAGUA, G_HIPNOSE, G_BRASA,
    // Etapa 6: golpe inicial do elemento Planta e golpes elementais dos monstros
    G_CHICOTE_DE_VINHA, G_INVESTIDA, G_LABAREDA, G_BOLHA, G_ESPINHOS, G_ACIDO,
    G_PEDREGULHO, G_GOLPE_SOMBRIO,
    // v1.23: a linha de golpes de cada elemento (sempre no FIM da lista: o
    // save guarda o número do golpe) e os golpes dos monstros novos
    G_FOCO,
    G_FURIA, G_GOLPE_FINAL,
    G_MURALHA_DE_FOGO, G_INFERNO,
    G_BOLHA_CURATIVA, G_ONDA, G_MAREMOTO,
    G_SEMENTE_SANGUESSUGA, G_TEMPESTADE_DE_FOLHAS,
    G_NUVEM_TOXICA, G_ACIDO_CORROSIVO, G_PESTE,
    G_MURALHA_DE_PEDRA, G_TERREMOTO, G_AVALANCHE,
    G_RAJADA_DE_GELO, G_ARMADURA_DE_GELO, G_NEVASCA, G_ZERO_ABSOLUTO,
    G_CHOQUE, G_PASSO_DO_RAIO, G_TROVAO, G_TEMPESTADE,
    G_GARRA_DAS_TREVAS, G_PAVOR, G_PULSO_DAS_TREVAS, G_ECLIPSE,
    G_RAIO_DE_LUZ, G_CURA_DE_LUZ, G_CLARAO, G_JULGAMENTO,
    G_SOPRO_FRIO, G_FAISCA, G_TOQUE_SOMBRIO, G_LAMPEJO, G_TEIA, G_ESPOROS,
    NUM_GOLPES
};

extern const Golpe GOLPES[NUM_GOLPES];

const int MAX_GOLPES = 4;   // como no Pokémon: no máximo 4 golpes por vez (teclas 1 a 4)

// ---- Atributos que crescem com o nível --------------------------------------
// Fórmulas no estilo dos Pokémon: o atributo cresce em linha reta com o nível,
// mais rápido para quem tem o atributo-base maior.
int vidaPeloNivel(int base, int nivel);
int atributoPeloNivel(int base, int nivel);

// Experiência total necessária para estar no nível n (4/5 de n ao cubo).
int experienciaParaNivel(int nivel);

// Golpe inicial do jogador de cada elemento (Etapa 6: criação do personagem).
int golpeInicialDoElemento(Elemento e);

// Golpe elemental que um monstro ganha conforme o elemento sorteado.
// "forte" = para as espécies dos andares mais fundos.
int golpeElementalDosMonstros(Elemento e, bool forte);

// v1.23: golpes que o jogador aprende subindo de nível. Cada elemento tem a
// sua linha (níveis 12, 24 e 30) e todos aprendem os gerais (9, 18 e 27).
// Devolve quantos golpes ele aprende exatamente neste nível (até 2) em "golpes".
// v1.24.1: nos níveis da linha vem o próximo da sequência (ver abaixo), por
// isso precisa dos golpes que ele já sabe.
int golpesDoNivel(Elemento e, const int golpesQueSabe[], int numGolpes, int nivel, int golpes[2]);

// v1.24.1: a sequência de golpes de um elemento: o inicial e a linha (Planta
// tem o Pó do Sono depois do inicial). Devolve quantos (até 5).
int sequenciaDoElemento(Elemento e, int sequencia[5]);

// O golpe que vem depois do mais adiantado que o jogador sabe nessa sequência
// (-1 = já sabe todos). É o que o pergaminho do elemento ensina; subindo de
// nível (doPergaminho = false), o inicial e o Pó do Sono são pulados.
int proximoGolpeDaSequencia(Elemento e, const int golpes[], int numGolpes, bool doPergaminho);

// v1.23: resumo de um elemento para a tela de criação: golpe inicial,
// bônus, contra quem é forte, de quem leva o dobro e a que resiste.
// curto = só o bônus e contra quem é forte (a tela gráfica já mostra o resto).
std::string resumoDoElemento(Elemento e, bool curto = false);

// Bônus de quem usa um golpe do próprio elemento, em % (30 = +30%).
const int BONUS_DO_PROPRIO_ELEMENTO = 30;
