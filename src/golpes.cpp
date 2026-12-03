// golpes.cpp
// -----------------------------------------------------------------------------
// As tabelas e fórmulas de golpes.h (v1.35: a parte do antigo batalha.cpp
// que continua valendo no combate de ação).
// -----------------------------------------------------------------------------
#include "golpes.h"

// =============================================================================
// TABELAS
// =============================================================================
const char* NOMES_DOS_ELEMENTOS[NUM_ELEMENTOS] = {
    "Normal", "Fogo", "Água", "Planta", "Veneno", "Pedra", "Gelo", "Raio", "Trevas", "Luz"
};

const char* NOMES_DOS_STATUS[] = { "", "envenenado", "dormindo", "paralisado",
                                   "queimado", "congelado", "ofuscado", "atordoado", "preso" };

// Eficácia em METADES (1 = metade do dano, 2 = normal, 4 = dobro).
// Linha = elemento do golpe; coluna = elemento de quem recebe.
static const int TABELA_DE_EFICACIA[NUM_ELEMENTOS][NUM_ELEMENTOS] = {
    //              Normal Fogo Água Planta Veneno Pedra  Gelo Raio Trevas Luz
    /* Normal */  {   2,   2,   2,   2,   2,   2,   2,   2,   2,   2 },
    /* Fogo   */  {   2,   1,   1,   4,   2,   1,   4,   2,   4,   2 },
    /* Água   */  {   2,   4,   1,   1,   2,   4,   1,   2,   2,   2 },
    /* Planta */  {   2,   1,   4,   1,   1,   4,   2,   2,   2,   2 },
    /* Veneno */  {   2,   2,   2,   2,   1,   1,   2,   2,   2,   4 },
    /* Pedra  */  {   2,   4,   2,   1,   4,   2,   2,   4,   2,   2 },
    /* Gelo   */  {   2,   1,   4,   2,   2,   4,   1,   2,   2,   2 },
    /* Raio   */  {   2,   2,   4,   1,   2,   2,   4,   1,   2,   2 },
    /* Trevas */  {   4,   2,   2,   2,   2,   2,   2,   2,   1,   4 },
    /* Luz    */  {   2,   2,   2,   2,   2,   2,   2,   2,   4,   1 },
};

int eficacia(Elemento ataque, Elemento defesa) {
    return TABELA_DE_EFICACIA[ataque][defesa];
}

const Golpe GOLPES[NUM_GOLPES] = {
    // recarga: em centésimos de segundo (v1.35; antes eram os PP: 0,4 s + 7 s / PP,
    // e 0,55 s para os que não tinham limite)
    //  nome                  elemento poder prec  rec. efeito        chance área
    { "Golpe",                NORMAL,   40,  100,   55, SEM_EFEITO,       0, false },
    { "Escudo",               NORMAL,    0,  100,  110, SOBE_DEFESA,    100, false },
    { "Golpe Forte",          NORMAL,   65,   90,  110, SEM_EFEITO,       0, false },
    { "Tocha",                FOGO,     55,  100,   98, QUEIMAR,         10, false },
    { "Jato d'Água",          AGUA,     60,  100,   98, SEM_EFEITO,       0, false },
    { "Grito de Guerra",      NORMAL,    0,  100,  110, SOBE_ATAQUE,    100, false },
    { "Pó do Sono",           PLANTA,    0,   75,  127, ADORMECER,      100, false },
    { "Lâmina Venenosa",      VENENO,   55,  100,   98, ENVENENAR,       30, false },
    { "Golpe Duplo",          NORMAL,   25,   90,  110, DOIS_GOLPES,    100, false },
    { "Pedrada",              PEDRA,    55,   95,   98, ATORDOAR,        10, false },
    // Golpes dos monstros
    { "Mordida",              NORMAL,   45,  100,   55, SEM_EFEITO,       0, false },
    { "Rosnado",              NORMAL,    0,  100,   55, BAIXA_ATAQUE,   100, false },
    { "Ataque Rápido",        NORMAL,   40,  100,   55, SEM_EFEITO,       0, false },
    { "Arranhão",             NORMAL,   40,  100,   55, SEM_EFEITO,       0, false },
    { "Folha Navalha",        PLANTA,   70,   95,  110, SEM_EFEITO,       0, false },
    { "Língua Grudenta",      NORMAL,   30,  100,   55, PARALISAR,       30, false },
    { "Ferrão Venenoso",      VENENO,   25,  100,   55, ENVENENAR,       40, false },
    { "Sugar Sangue",         NORMAL,   45,  100,   55, DRENAR,         100, false },
    { "Esmagar",              PEDRA,    70,   80,   55, ATORDOAR,        10, false },
    { "Rugido",               NORMAL,    0,  100,   55, BAIXA_DEFESA,   100, false },
    { "Chicote d'Água",       AGUA,     65,   95,   55, SEM_EFEITO,       0, false },
    { "Hipnose",              NORMAL,    0,   60,   55, ADORMECER,      100, false },
    { "Brasa",                FOGO,     45,  100,   55, QUEIMAR,         10, false },
    // Golpe inicial de quem escolhe Planta
    { "Chicote de Vinha",     PLANTA,   60,  100,   98, PRENDER,         10, false },
    // Golpes elementais dos monstros (ver golpeElementalDosMonstros)
    { "Investida",            NORMAL,   80,   90,  110, SEM_EFEITO,       0, false },
    { "Labareda",             FOGO,     70,   90,  110, QUEIMAR,         20, false },
    { "Bolha",                AGUA,     45,  100,   55, SEM_EFEITO,       0, false },
    { "Espinhos",             PLANTA,   45,  100,   55, SEM_EFEITO,       0, false },
    { "Ácido",                VENENO,   65,   90,   55, ENVENENAR,       20, false },
    { "Pedregulho",           PEDRA,    45,   95,   55, SEM_EFEITO,       0, false },
    // Golpe do chefe final
    { "Golpe Sombrio",        TREVAS,   80,   90,   55, SEM_EFEITO,       0, false },
    // ---- v1.23 -------------------------------------------------------------
    //  nome                  elemento poder prec  rec. efeito        chance área
    { "Foco",                 NORMAL,    0,  100,  180, FOCO,           100, false },
    { "Fúria",                NORMAL,   25,   90,  127, TRES_GOLPES,    100, false },
    { "Golpe Final",          NORMAL,  100,   85,  180, SEM_EFEITO,       0, false },
    { "Muralha de Fogo",      FOGO,     55,   95,  127, QUEIMAR,         10, true },
    { "Inferno",              FOGO,     95,   80,  180, QUEIMAR,         30, false },
    { "Bolha Curativa",       AGUA,      0,  100,  157, CURAR,           30, false },
    { "Onda",                 AGUA,     60,   95,  127, SEM_EFEITO,       0, true },
    { "Maremoto",             AGUA,    100,   85,  180, SEM_EFEITO,       0, false },
    { "Semente Sanguessuga",  PLANTA,    0,   90,  127, SANGUESSUGA,    100, false },
    { "Tempestade de Folhas", PLANTA,   70,   90,  157, SEM_EFEITO,       0, true },
    { "Nuvem Tóxica",         VENENO,   40,   90,  127, ENVENENAR,       30, true },
    { "Ácido Corrosivo",      VENENO,   65,   95,  110, BAIXA_DEFESA,    30, false },
    { "Peste",                VENENO,   90,   85,  180, ENVENENAR,       50, false },
    { "Muralha de Pedra",     PEDRA,     0,  100,  127, SOBE_DEFESA,    100, false },
    { "Terremoto",            PEDRA,    70,   90,  157, SEM_EFEITO,       0, true },
    { "Avalanche",            PEDRA,    95,   85,  180, ATORDOAR,        20, false },
    { "Rajada de Gelo",       GELO,     60,  100,   98, CONGELAR,        10, false },
    { "Armadura de Gelo",     GELO,      0,  100,  127, SOBE_DEFESA,    100, false },
    { "Nevasca",              GELO,     60,   90,  127, CONGELAR,        10, true },
    { "Zero Absoluto",        GELO,     95,   80,  180, CONGELAR,        20, false },
    { "Choque",               RAIO,     55,  100,   98, PARALISAR,       10, false },
    { "Passo do Raio",        RAIO,     45,  100,   98, SEM_EFEITO,       0, false },
    { "Trovão",               RAIO,     80,   85,  127, PARALISAR,       20, false },
    { "Tempestade",           RAIO,     70,   85,  180, PARALISAR,       10, true },
    { "Garra das Trevas",     TREVAS,   50,  100,   98, DRENAR,         100, false },
    { "Pavor",                TREVAS,    0,   90,  127, BAIXA_ATAQUE,   100, false },
    { "Pulso das Trevas",     TREVAS,   65,   95,  127, DRENAR,         100, false },
    { "Eclipse",              TREVAS,   95,   85,  180, BAIXA_DEFESA,    20, false },
    { "Raio de Luz",          LUZ,      50,  100,   98, OFUSCAR,          5, false },
    { "Cura de Luz",          LUZ,       0,  100,  273, CURAR,           25, false },
    { "Clarão",               LUZ,      55,   95,  127, OFUSCAR,         10, true },
    { "Julgamento",           LUZ,     100,   85,  180, SEM_EFEITO,       0, false },
    // Golpes dos monstros (elementos novos e espécies novas)
    { "Sopro Frio",           GELO,     45,  100,   55, CONGELAR,        10, false },
    { "Faísca",               RAIO,     45,  100,   55, PARALISAR,       10, false },
    { "Toque Sombrio",        TREVAS,   45,  100,   55, DRENAR,         100, false },
    { "Lampejo",              LUZ,      45,  100,   55, OFUSCAR,         10, false },
    { "Teia",                 NORMAL,    0,   90,   55, PRENDER,        100, false },
    { "Esporos",              PLANTA,    0,   80,   55, ADORMECER,      100, false },
};

// Golpe que o jogador já sabe ao ser criado, conforme o elemento escolhido.
int golpeInicialDoElemento(Elemento e) {
    static const int GOLPE_INICIAL[NUM_ELEMENTOS] = {
        G_GOLPE_FORTE, G_TOCHA, G_JATO_DAGUA, G_CHICOTE_DE_VINHA, G_LAMINA_VENENOSA, G_PEDRADA,
        G_RAJADA_DE_GELO, G_CHOQUE, G_GARRA_DAS_TREVAS, G_RAIO_DE_LUZ
    };
    return GOLPE_INICIAL[e];
}

// Os monstros ganham, a cada partida, um elemento sorteado. Um dos golpes da
// espécie vira o golpe deste elemento: o fraco (poder 45) para as espécies
// dos primeiros andares e o forte (poder 65-70) para as dos andares fundos.
int golpeElementalDosMonstros(Elemento e, bool forte) {
    static const int FRACO[NUM_ELEMENTOS] = { G_MORDIDA, G_BRASA, G_BOLHA, G_ESPINHOS, G_FERRAO_VENENOSO, G_PEDREGULHO,
                                              G_SOPRO_FRIO, G_FAISCA, G_TOQUE_SOMBRIO, G_LAMPEJO };
    static const int FORTE[NUM_ELEMENTOS] = { G_INVESTIDA, G_LABAREDA, G_CHICOTE_DAGUA, G_FOLHA_NAVALHA, G_ACIDO, G_ESMAGAR,
                                              G_NEVASCA, G_TROVAO, G_PULSO_DAS_TREVAS, G_CLARAO };
    return forte ? FORTE[e] : FRACO[e];
}

// Golpes que o jogador aprende ao chegar em cada nível.
struct GolpeAprendido {
    int nivel;
    int golpe;
};
// v1.23: os gerais (todo mundo) e a linha de cada elemento.
static const GolpeAprendido APRENDIZADO[] = {
    {  9, G_GRITO_DE_GUERRA },
    { 18, G_GOLPE_DUPLO },
    { 27, G_FOCO },
};
static const int NUM_APRENDIZADOS = sizeof(APRENDIZADO) / sizeof(APRENDIZADO[0]);
static const int NIVEIS_DA_LINHA[3] = { 12, 24, 30 };
static const int LINHA_DO_ELEMENTO[NUM_ELEMENTOS][3] = {
    { G_INVESTIDA,        G_FURIA,               G_GOLPE_FINAL },          // Normal
    { G_LABAREDA,         G_MURALHA_DE_FOGO,     G_INFERNO },              // Fogo
    { G_BOLHA_CURATIVA,   G_ONDA,                G_MAREMOTO },             // Água
    { G_FOLHA_NAVALHA,    G_TEMPESTADE_DE_FOLHAS, G_SEMENTE_SANGUESSUGA }, // Planta
    { G_NUVEM_TOXICA,     G_ACIDO_CORROSIVO,     G_PESTE },                // Veneno
    { G_MURALHA_DE_PEDRA, G_TERREMOTO,           G_AVALANCHE },            // Pedra
    { G_ARMADURA_DE_GELO, G_NEVASCA,             G_ZERO_ABSOLUTO },        // Gelo
    { G_PASSO_DO_RAIO,    G_TROVAO,              G_TEMPESTADE },           // Raio
    { G_PAVOR,            G_PULSO_DAS_TREVAS,    G_ECLIPSE },              // Trevas
    { G_CURA_DE_LUZ,      G_CLARAO,              G_JULGAMENTO },           // Luz
};

std::string resumoDoElemento(Elemento e, bool curto) {
    auto lista = [&](bool atacando, int valor) {
        std::string s;
        for (int o = 0; o < NUM_ELEMENTOS; o++) {
            int v = atacando ? eficacia(e, (Elemento)o) : eficacia((Elemento)o, e);
            if (v != valor) continue;
            if (!s.empty()) s += ", ";
            s += NOMES_DOS_ELEMENTOS[o];
        }
        return s.empty() ? std::string("nenhum") : s;
    };
    if (curto) return "Golpes de " + std::string(NOMES_DOS_ELEMENTOS[e]) + " causam +" +
                      std::to_string(BONUS_DO_PROPRIO_ELEMENTO) + "% de dano. Forte contra: " + lista(true, 4) + ".";
    return "Golpe inicial: " + std::string(GOLPES[golpeInicialDoElemento(e)].nome) + ". Golpes de " +
           NOMES_DOS_ELEMENTOS[e] + " causam +" + std::to_string(BONUS_DO_PROPRIO_ELEMENTO) + "% de dano. " +
           "Forte contra: " + lista(true, 4) + ". Leva o dobro de: " + lista(false, 4) +
           ". Resiste a: " + lista(false, 1) + ".";
}

// v1.24.1: a sequência de cada elemento é o golpe inicial e depois a linha.
// Na de Planta, o Pó do Sono vem logo depois do Chicote de Vinha (só se
// aprende por pergaminho: subindo de nível, ele é pulado).
int sequenciaDoElemento(Elemento e, int sequencia[5]) {
    int n = 0;
    sequencia[n++] = golpeInicialDoElemento(e);
    if (e == PLANTA) sequencia[n++] = G_PO_DO_SONO;
    for (int k = 0; k < 3; k++) sequencia[n++] = LINHA_DO_ELEMENTO[e][k];
    return n;
}

int proximoGolpeDaSequencia(Elemento e, const int golpes[], int numGolpes, bool doPergaminho) {
    int sequencia[5];
    int n = sequenciaDoElemento(e, sequencia);
    // O que vem depois do golpe mais adiantado que ele sabe (quem esqueceu um
    // golpe para abrir espaço não recebe o mesmo de volta).
    int proximo = 0;
    for (int k = 0; k < n; k++)
        for (int s = 0; s < numGolpes; s++) if (golpes[s] == sequencia[k]) proximo = k + 1;
    if (!doPergaminho) {
        // Subindo de nível: o golpe inicial veio na criação, e o Pó do Sono é
        // só de pergaminho.
        if (proximo == 0) proximo = 1;
        while (proximo < n && sequencia[proximo] == G_PO_DO_SONO) proximo++;
    }
    return proximo < n ? sequencia[proximo] : -1;
}

int golpesDoNivel(Elemento e, const int golpesQueSabe[], int numGolpes, int nivel, int golpes[2]) {
    int n = 0;
    for (int i = 0; i < NUM_APRENDIZADOS; i++) if (APRENDIZADO[i].nivel == nivel) golpes[n++] = APRENDIZADO[i].golpe;
    // Nos níveis 12, 24 e 30: o próximo golpe da sequência do elemento (se um
    // pergaminho já adiantou a linha, vem o seguinte; v1.24.1).
    for (int k = 0; k < 3 && n < 2; k++) {
        if (NIVEIS_DA_LINHA[k] != nivel) continue;
        int g = proximoGolpeDaSequencia(e, golpesQueSabe, numGolpes, false);
        if (g >= 0) golpes[n++] = g;
    }
    return n;
}

// =============================================================================
// FÓRMULAS
// =============================================================================
int vidaPeloNivel(int base, int nivel) {
    return (2 * base * nivel) / 100 + nivel + 10;
}

int atributoPeloNivel(int base, int nivel) {
    return (2 * base * nivel) / 100 + 5;
}

int experienciaParaNivel(int nivel) {
    return 4 * nivel * nivel * nivel / 5;
}
