// acao.h
// -----------------------------------------------------------------------------
// v1.29: COMBATE DE AÇÃO. Os golpes saem na hora, na direção para onde o herói
// está olhando, e cada tipo de golpe tem o seu formato e alcance no mapa:
//
//   corte e mordida  um leque curto na frente
//   impacto          um soco à frente (Investida e Ataque Rápido avançam; os
//                    de área, como o Terremoto, são um anel em volta)
//   projétil         voa em linha reta e para no primeiro monstro ou parede
//   coluna           surge do chão alguns passos à frente
//   feixe            uma linha que atravessa todos até a parede
//   chicote          uma linha longa e fina que pega o primeiro
//   nuvem            um cone na frente
//   relâmpago        cai no monstro mais perto à frente
//   grito e espiral  um anel em volta / um cone curto (golpes sem dano)
//
// Este arquivo só tem a lógica (sem desenho), para servir ao modo cooperativo
// e, no futuro, ao solo. As medidas são em CASAS do mapa.
// -----------------------------------------------------------------------------
#pragma once
#include "batalha.h"
#include "mapa.h"

namespace Acao {

// Mesma ordem de GolpesVisuais::Forma (o desenho de cada golpe na batalha).
enum Forma {
    F_IMPACTO, F_CORTE, F_MORDIDA, F_PROJETIL, F_COLUNA, F_FEIXE,
    F_CHICOTE, F_NUVEM, F_RELAMPAGO, F_GRITO, F_ESPIRAL
};
Forma formaDoGolpe(int golpe);

// O formato de um golpe no mapa.
enum Area {
    A_LEQUE,     // cone na frente: "alcance" de comprimento, "abertura" em graus (meia-abertura)
    A_CIRCULO,   // círculo de raio "raio" com centro "distancia" casas à frente (0 = em volta)
    A_LINHA,     // linha de "alcance" casas com meia-largura "raio"
    A_PROJETIL   // algo que voa: "alcance" casas, a "velocidade" casas/s, raio "raio"
};
struct Alcance {
    Forma forma;
    Area area;
    float alcance;     // comprimento (leque, linha, projétil)
    float raio;        // raio do círculo ou meia-largura da linha/projétil
    float distancia;   // círculo: quantas casas à frente fica o centro
    float abertura;    // leque: meia-abertura em graus
    float velocidade;  // projétil: casas por segundo
    float avanco;      // impacto: quantas casas o lutador avança junto (Investida)
    bool atravessa;    // linha: acerta todos (feixe) ou só o primeiro (chicote)
    bool miraNoMaisPerto;  // relâmpago: cai no inimigo mais perto à frente
};
Alcance alcanceDoGolpe(int golpe);

// Tempo até poder usar o golpe de novo (segundos). O PP vira recarga: golpe
// com pouco PP (os fortes) demora mais para voltar.
float recargaDoGolpe(int golpe);

// Tempo que um MONSTRO fica se preparando (com a área marcada no chão) antes
// de o golpe sair: dá tempo de rolar para fora.
float avisoDoGolpe(int golpe);

// Dano de um golpe: "ataque" do atacante, elementos de quem ataca e de quem
// leva, e um sorteio "variacao" de 0 a 1 (85% a 100% do dano). Devolve 0 para
// golpes sem dano. "efic" recebe a eficácia (4 super, 2 normal, 1 pouco, 0 nada).
int dano(int ataque, int golpe, Elemento doAtacante, Elemento doAlvo, float variacao, int& efic);

// O ponto (px, py) está dentro da área do golpe lançado de (x, y) olhando
// para (dx, dy)? (dx, dy) deve ter tamanho 1. Não confere paredes.
bool dentroDaArea(const Alcance& a, float x, float y, float dx, float dy, float px, float py);

// Até onde uma linha reta de (x, y) na direção (dx, dy) anda antes de bater
// numa parede (no máximo "maximo" casas).
float distanciaAteParede(const Mapa& mapa, float x, float y, float dx, float dy, float maximo);

// Há caminho livre (sem parede) entre os dois pontos?
bool linhaLivre(const Mapa& mapa, float x, float y, float a, float b);

}  // namespace Acao
