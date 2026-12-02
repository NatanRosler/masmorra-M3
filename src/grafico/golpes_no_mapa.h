// golpes_no_mapa.h
// -----------------------------------------------------------------------------
// v1.30: as animações dos golpes NO MAPA (combate de ação do multiplayer).
//
// Cada golpe é desenhado no formato da área que ele acerta (ver acao.h): o
// corte varre o leque, a coluna sobe do chão onde o golpe cai, o feixe vai
// até a parede, a nuvem se espalha no cone, o relâmpago cai do alto... As
// cores e os detalhes vêm do elemento e de alguns golpes especiais (Língua
// Grudenta, Teia, Semente Sanguessuga, Pó do Sono, Escudo, curas...).
//
// Tudo em pixels da tela: "tile" é o tamanho de uma casa, "t" é quantos
// segundos se passaram desde o golpe.
// -----------------------------------------------------------------------------
#pragma once
#include "raylib.h"

namespace GolpesNoMapa {

// Quanto dura a animação do golpe (segundos).
float duracao(int golpe);

// O golpe usado em O (centro de quem usou), olhando para (dx, dy). T é o
// alvo: o centro do círculo (coluna, relâmpago, impacto) ou o fim da linha
// (feixe, chicote). Golpes em si mesmo (Escudo, curas...) usam só O.
void desenharGolpe(int golpe, Vector2 O, float dx, float dy, Vector2 T, float tile, float t);

// Um projétil voando em p na direção (dx, dy) (bola de fogo, estilhaços de
// gelo, folhas, pedra girando, gota, ferrão...).
void desenharProjetil(int golpe, Vector2 p, float dx, float dy, float tile);

// O estouro no lugar onde um golpe acertou (faíscas na cor do elemento).
void desenharImpacto(int golpe, Vector2 p, float tile, float t);

// Bolinhas de vida voltando do alvo para quem bateu (golpes que drenam).
void desenharDreno(Vector2 de, Vector2 para, float t);

}  // namespace GolpesNoMapa
