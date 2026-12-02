// golpes_no_mapa.cpp
// -----------------------------------------------------------------------------
// v1.30: as animações dos golpes no mapa (ver golpes_no_mapa.h). Inspiradas
// nas da batalha (golpes_visuais.cpp), mas no tamanho do mapa e no formato da
// área que cada golpe acerta.
// -----------------------------------------------------------------------------
#include "golpes_no_mapa.h"
#include "acao.h"
#include "batalha.h"
#include "monstros.h"
#include <algorithm>
#include <cmath>

namespace GolpesNoMapa {

namespace {
const float PI_F = 3.14159265f;

// ---- Ajudantes ----------------------------------------------------------------
Color comAlfa(Color c, float a) {
    c.a = (unsigned char)(std::clamp(a, 0.0f, 1.0f) * c.a);
    return c;
}
Color clarear(Color c, float f) {
    return {(unsigned char)(c.r + (255 - c.r) * f), (unsigned char)(c.g + (255 - c.g) * f),
            (unsigned char)(c.b + (255 - c.b) * f), c.a};
}
// Quanto do trecho [a, b] já passou (0 a 1).
float fase(float t, float a, float b) {
    return std::clamp((t - a) / (b - a), 0.0f, 1.0f);
}
Vector2 entre(Vector2 a, Vector2 b, float s) {
    return {a.x + (b.x - a.x) * s, a.y + (b.y - a.y) * s};
}
// Ponto a "frente" casas para a frente e "lado" para o lado (em pixels), a
// partir de O olhando para (dx, dy).
Vector2 local(Vector2 O, float dx, float dy, float frente, float lado) {
    return {O.x + dx * frente - dy * lado, O.y + dy * frente + dx * lado};
}
// Triângulo sem se preocupar com a ordem dos vértices.
void tri(Vector2 a, Vector2 b, Vector2 c, Color cor) {
    DrawTriangle(a, b, c, cor);
    DrawTriangle(a, c, b, cor);
}
// Número "aleatório" fixo (0 a 1) para o k-ésimo enfeite.
float sorteio(int k) {
    unsigned h = (unsigned)k * 2654435761u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    return (h & 0xFFFF) / 65535.0f;
}
float angulo(float dx, float dy) {
    return std::atan2(dy, dx) * 180.0f / PI_F;
}

// As três cores de cada elemento: de fora (escura), do meio e de dentro (clara).
struct Paleta {
    Color fora, meio, dentro;
};
Paleta paleta(int e) {
    switch (e) {
        case FOGO: return {{235, 80, 30, 255}, {255, 160, 50, 255}, {255, 235, 130, 255}};
        case AGUA: return {{50, 110, 210, 255}, {90, 160, 240, 255}, {200, 230, 255, 255}};
        case PLANTA: return {{50, 130, 60, 255}, {100, 200, 100, 255}, {190, 240, 160, 255}};
        case VENENO: return {{110, 45, 150, 255}, {175, 90, 220, 255}, {230, 185, 255, 255}};
        case PEDRA: return {{110, 85, 60, 255}, {170, 135, 95, 255}, {220, 200, 165, 255}};
        case GELO: return {{120, 190, 240, 255}, {180, 230, 255, 255}, {255, 255, 255, 255}};
        case RAIO: return {{215, 170, 30, 255}, {255, 225, 80, 255}, {255, 255, 235, 255}};
        case TREVAS: return {{60, 35, 100, 255}, {120, 80, 180, 255}, {205, 175, 255, 255}};
        case LUZ: return {{225, 195, 100, 255}, {255, 240, 165, 255}, {255, 255, 255, 255}};
        default: return {{140, 140, 155, 255}, {205, 205, 215, 255}, {255, 255, 255, 255}};
    }
}
Paleta paletaDoGolpe(int golpe) {
    switch (golpe) {   // alguns golpes têm cor própria
        case G_LINGUA_GRUDENTA: return {{170, 60, 90, 255}, {235, 120, 150, 255}, {255, 200, 215, 255}};
        case G_TEIA: return {{170, 175, 190, 255}, {225, 230, 240, 255}, {255, 255, 255, 255}};
        case G_PO_DO_SONO: return {{150, 140, 230, 255}, {200, 190, 255, 255}, {170, 220, 255, 255}};
        case G_ESPOROS: return {{150, 160, 50, 255}, {205, 215, 90, 255}, {245, 245, 170, 255}};
        case G_SUGAR_SANGUE: return {{140, 20, 40, 255}, {200, 40, 60, 255}, {255, 140, 150, 255}};
        default: return paleta(GOLPES[golpe].elemento);
    }
}

// Uma chama (triângulos) de base em (x, base), em escala "s".
void chama(float x, float base, float altura, float balanco, float s, const Paleta& p, float alfa) {
    tri({x - 12 * s, base}, {x + 12 * s, base}, {x + balanco, base - altura}, comAlfa(p.fora, alfa));
    tri({x - 7.5f * s, base}, {x + 7.5f * s, base}, {x + balanco * .7f, base - altura * .7f},
        comAlfa(p.meio, alfa));
    tri({x - 3.5f * s, base}, {x + 3.5f * s, base}, {x + balanco * .4f, base - altura * .4f},
        comAlfa(p.dentro, alfa));
}

// ---- Cada forma -----------------------------------------------------------------
// Corte: três riscos varrendo o leque (garras na cor do elemento).
void corte(int golpe, Vector2 O, float dx, float dy, float tile, float t) {
    Acao::Alcance a = Acao::alcanceDoGolpe(golpe);
    Paleta p = paletaDoGolpe(golpe);
    Color c = GOLPES[golpe].elemento == NORMAL ? Color{235, 235, 245, 255} : p.meio;
    float ang = angulo(dx, dy), u = t / duracao(golpe);
    for (int k = 0; k < 3; k++) {
        float vai = fase(u, k * .12f, k * .12f + .45f), some = 1 - fase(u, .55f + k * .1f, 1);
        if (vai <= 0 || some <= 0) continue;
        float r = a.alcance * tile * (.6f + .17f * k);
        float a0 = (k % 2 ? ang + a.abertura : ang - a.abertura);
        float a1 = a0 + (k % 2 ? -1 : 1) * 2 * a.abertura * vai;
        DrawRing(O, r - 5, r + 5, std::min(a0, a1), std::max(a0, a1), 18, comAlfa(c, .45f * some));
        DrawRing(O, r - 1.5f, r + 1.5f, std::min(a0, a1), std::max(a0, a1), 18, comAlfa(WHITE, some));
    }
    if (GOLPES[golpe].elemento == VENENO)   // gotas caindo da lâmina
        for (int k = 0; k < 5; k++) {
            float f = fase(u, .3f + k * .08f, .9f);
            if (f <= 0 || f >= 1) continue;
            Vector2 q = local(O, dx, dy, a.alcance * tile * (.6f + .3f * sorteio(k)),
                              (sorteio(k + 9) - .5f) * 40);
            DrawCircleV({q.x, q.y + f * 18}, 3, comAlfa(p.meio, 1 - f));
        }
}
// Mordida: duas fileiras de dentes fechando na frente.
void mordida(int golpe, Vector2 O, float dx, float dy, float tile, float t) {
    Paleta p = paletaDoGolpe(golpe);
    float u = t / duracao(golpe);
    float fecha = fase(u, .1f, .45f), some = 1 - fase(u, .6f, 1);
    if (some <= 0) return;
    Vector2 F = local(O, dx, dy, .95f * tile, 0);
    float abre = 20 * (1 - fecha) + 3;
    Color boca = golpe == G_SUGAR_SANGUE ? p.fora : Color{120, 30, 40, 255};
    for (int lado = -1; lado <= 1; lado += 2) {
        Vector2 g0 = local(F, dx, dy, -16, lado * (abre + 6)), g1 = local(F, dx, dy, 16, lado * (abre + 6));
        DrawLineEx(g0, g1, 7, comAlfa(boca, some));
        for (int k = 0; k < 4; k++) {
            float f0 = -14 + k * 8;
            Vector2 a = local(F, dx, dy, f0, lado * (abre + 3)), b = local(F, dx, dy, f0 + 7, lado * (abre + 3));
            Vector2 ponta = local(F, dx, dy, f0 + 3.5f, lado * (abre - 6));
            tri(a, b, ponta, comAlfa(WHITE, some));
        }
    }
    if (fecha >= 1) DrawCircleGradient((int)F.x, (int)F.y, 18 * some, comAlfa(p.meio, .5f), comAlfa(p.meio, 0));
}
// Impacto: onda de choque onde o golpe cai (Golpe, Esmagar, Investida...).
// Os de área (Terremoto) racham o chão em volta de quem usou.
void impacto(int golpe, float dx, float dy, Vector2 T, float tile, float t) {
    Acao::Alcance a = Acao::alcanceDoGolpe(golpe);
    Paleta p = paletaDoGolpe(golpe);
    float u = t / duracao(golpe);
    float R = std::max(a.raio, .6f) * tile;
    if (a.avanco > 0) {   // linhas de velocidade atrás de quem avançou
        float some = 1 - fase(u, .2f, .7f);
        for (int k = -2; k <= 2; k++) {
            Vector2 a0 = local(T, dx, dy, -(a.avanco + 1.4f) * tile, k * 7.0f);
            Vector2 a1 = local(T, dx, dy, -1.0f * tile, k * 7.0f);
            DrawLineEx(a0, a1, 2, comAlfa(clarear(p.meio, .5f), some * (1 - std::abs(k) * .25f)));
        }
    }
    float f = fase(u, .05f, .6f);
    if (f > 0 && f < 1) {
        DrawRing(T, R * (.2f + f), R * (.2f + f) + 5, 0, 360, 40, comAlfa(clarear(p.meio, .3f), 1 - f));
        for (int k = 0; k < 8; k++) {
            float an = k * .785f + .3f, r0 = R * (.25f + f * .5f), r1 = R * (.45f + f * .8f);
            DrawLineEx({T.x + std::cos(an) * r0, T.y + std::sin(an) * r0},
                       {T.x + std::cos(an) * r1, T.y + std::sin(an) * r1}, 2.5f, comAlfa(WHITE, 1 - f));
        }
    }
    if (GOLPES[golpe].area) {   // rachaduras e poeira
        float some = 1 - fase(u, .55f, 1);
        for (int k = 0; k < 7; k++) {
            float an = k * 2 * PI_F / 7 + sorteio(k) * .6f;
            Vector2 q = T;
            float cresce = fase(u, 0, .35f);
            for (int s = 1; s <= 4; s++) {
                float r = R * cresce * s / 4;
                Vector2 n = {T.x + std::cos(an + (sorteio(k * 7 + s) - .5f) * .5f) * r,
                             T.y + std::sin(an + (sorteio(k * 7 + s) - .5f) * .5f) * r};
                DrawLineEx(q, n, 3, comAlfa(p.fora, some));
                q = n;
            }
        }
        for (int k = 0; k < 12; k++) {
            float an = sorteio(k + 40) * 2 * PI_F, r = R * (.3f + .7f * sorteio(k + 60)) * fase(u, 0, .5f);
            DrawCircleV({T.x + std::cos(an) * r, T.y + std::sin(an) * r - u * 20}, 4 + 3 * sorteio(k),
                        comAlfa(p.dentro, .5f * some));
        }
    }
}
// Coluna: chamas, pilares de gelo, água ou folhas subindo do chão onde cai.
void coluna(int golpe, Vector2 T, float tile, float t) {
    Acao::Alcance a = Acao::alcanceDoGolpe(golpe);
    int e = GOLPES[golpe].elemento;
    Paleta p = paletaDoGolpe(golpe);
    float u = t / duracao(golpe);
    float cresce = fase(u, .05f, .35f), some = 1 - fase(u, .65f, 1);
    if (some <= 0) return;
    float R = a.raio * tile, s = R / 45.0f, agora = (float)GetTime();
    DrawEllipse((int)T.x, (int)(T.y + R * .35f), R, R * .35f, comAlfa(p.fora, .45f * some));
    DrawCircleGradient((int)T.x, (int)(T.y - R * cresce * .6f), R * 1.4f, comAlfa(p.meio, .3f * some),
                       comAlfa(p.meio, 0));
    int n = std::max(5, (int)(R / 9));
    for (int k = 0; k < n; k++) {
        float x = T.x - R * .9f + k * (1.8f * R / (n - 1));
        float altura = (55 + 50 * std::pow(std::sin(k * 1.9f + .5f), 2.0f)) * s * cresce *
                       (.85f + .15f * std::sin(agora * 18 + k * 2));
        float balanco = (e == GELO) ? 0 : std::sin(agora * 10 + k) * 5 * s;
        float base = T.y + R * .35f - std::abs(k - (n - 1) / 2.0f) * 2 * s;
        chama(x, base, altura, balanco, s, p, some);
    }
    if (e == AGUA)   // respingos
        for (int k = 0; k < 8; k++) {
            float f = fase(u, .15f + sorteio(k) * .2f, .75f);
            if (f <= 0 || f >= 1) continue;
            float an = -PI_F / 2 + (sorteio(k + 3) - .5f) * 2.2f;
            DrawCircleV({T.x + std::cos(an) * R * f * 1.3f, T.y - 30 * s + std::sin(an) * R * f + f * f * 40},
                        3.5f, comAlfa(p.dentro, 1 - f));
        }
    if (e == PLANTA)   // folhas girando em volta
        for (int k = 0; k < 6; k++) {
            float an = agora * 6 + k * PI_F / 3;
            Vector2 q = {T.x + std::cos(an) * R * .8f, T.y - 25 * s * cresce + std::sin(an) * R * .3f};
            DrawRectanglePro({q.x, q.y, 10, 5}, {5, 2.5f}, an * 57.3f, comAlfa(p.meio, some));
        }
}
// Feixe: uma linha de energia até o fim (jato d'água ondulado, raio de luz,
// pulso das trevas...).
void feixe(int golpe, Vector2 O, Vector2 T, float tile, float t) {
    Acao::Alcance a = Acao::alcanceDoGolpe(golpe);
    int e = GOLPES[golpe].elemento;
    Paleta p = paletaDoGolpe(golpe);
    float u = t / duracao(golpe);
    float cresce = fase(u, 0, .25f), some = 1 - fase(u, .5f, 1);
    if (some <= 0) return;
    Vector2 fim = entre(O, T, cresce);
    float grosso = std::max(a.raio * 2 * tile, 14.0f), agora = (float)GetTime();
    float len = std::hypot(T.x - O.x, T.y - O.y);
    float dx = len > 0 ? (T.x - O.x) / len : 1, dy = len > 0 ? (T.y - O.y) / len : 0;
    if (e == AGUA) {   // jato ondulado de gotas
        int n = std::max(8, (int)(len / 7));
        for (int k = 0; k <= n; k++) {
            float s = (float)k / n;
            if (s > cresce) break;
            Vector2 q = local(O, dx, dy, len * s, std::sin(s * 16 - agora * 30) * grosso * .3f);
            DrawCircleV(q, grosso * .45f * some, comAlfa(p.meio, some));
            DrawCircleV(q, grosso * .2f * some, comAlfa(p.dentro, some));
        }
        return;
    }
    DrawLineEx(O, fim, grosso * 1.6f * some, comAlfa(p.meio, .3f));
    DrawLineEx(O, fim, grosso * .8f * some, comAlfa(p.meio, .9f));
    DrawLineEx(O, fim, grosso * .3f * some, comAlfa(e == TREVAS ? p.dentro : WHITE, 1));
    DrawCircleGradient((int)fim.x, (int)fim.y, grosso * 2 * some, comAlfa(clarear(p.meio, .6f), .8f),
                       comAlfa(p.meio, 0));
    if (e == LUZ)   // brilhos pelo caminho
        for (int k = 0; k < 6; k++) {
            float s = sorteio(k) * cresce;
            Vector2 q = local(O, dx, dy, len * s, (sorteio(k + 5) - .5f) * grosso * 2);
            DrawPoly(q, 4, 4 * some, agora * 200 + k * 30, comAlfa(WHITE, some));
        }
}
// Chicote: estica até o fim, balançando, e volta (vinha com folhas, língua,
// água; a teia abre uma rede onde chega).
void chicote(int golpe, Vector2 O, Vector2 T, float tile, float t) {
    Paleta p = paletaDoGolpe(golpe);
    float u = t / duracao(golpe);
    float vai = fase(u, 0, .35f), volta = fase(u, .55f, .9f);
    float s = vai * (1 - volta);
    bool lingua = golpe == G_LINGUA_GRUDENTA, teia = golpe == G_TEIA;
    float len = std::hypot(T.x - O.x, T.y - O.y);
    float dx = len > 0 ? (T.x - O.x) / len : 1, dy = len > 0 ? (T.y - O.y) / len : 0;
    if (s > 0) {
        float grossura = lingua ? 7 : teia ? 2 : 4.5f;
        Vector2 anterior = O;
        for (int k = 1; k <= 20; k++) {
            float f = s * k / 20.0f;
            float onda = std::sin(f * PI_F) * (1 - vai * .6f) * tile * .5f * (lingua ? .3f : 1);
            Vector2 q = local(O, dx, dy, len * f, onda);
            DrawLineEx(anterior, q, grossura, p.meio);
            if (GOLPES[golpe].elemento == PLANTA && !lingua && !teia && k % 5 == 0)
                DrawEllipse((int)q.x + 4, (int)q.y - 4, 5, 2.5f, p.dentro);
            anterior = q;
        }
        if (lingua) DrawCircleV(anterior, 6, p.meio);
        if (GOLPES[golpe].elemento == AGUA) DrawCircleGradient((int)anterior.x, (int)anterior.y, 10, p.dentro, comAlfa(p.meio, 0));
    }
    if (teia && vai >= 1) {   // a rede abre onde a teia chegou
        float some = 1 - fase(u, .7f, 1);
        for (int k = 0; k < 8; k++) {
            float an = k * PI_F / 4;
            DrawLineEx(T, {T.x + std::cos(an) * 28, T.y + std::sin(an) * 28}, 1.5f, comAlfa(p.meio, some));
        }
        DrawCircleLines((int)T.x, (int)T.y, 13, comAlfa(p.meio, some));
        DrawCircleLines((int)T.x, (int)T.y, 24, comAlfa(p.meio, some));
    }
}
// Nuvem: pó ou gás se espalhando pelo cone e sumindo devagar.
void nuvem(int golpe, Vector2 O, float dx, float dy, float tile, float t) {
    Acao::Alcance a = Acao::alcanceDoGolpe(golpe);
    Paleta p = paletaDoGolpe(golpe);
    float u = t / duracao(golpe), agora = (float)GetTime();
    float some = 1 - fase(u, .55f, 1);
    float ab = a.abertura * PI_F / 180, base = std::atan2(dy, dx);
    bool veneno = GOLPES[golpe].elemento == VENENO;
    for (int k = 0; k < 46; k++) {
        float atraso = sorteio(k) * .25f, s = fase(u, atraso, atraso + .45f);
        if (s <= 0) continue;
        float an = base + (sorteio(k + 100) * 2 - 1) * ab;
        float r = a.alcance * tile * (.15f + .85f * s * (.5f + .5f * sorteio(k + 200)));
        Vector2 q = {O.x + std::cos(an) * r + std::sin(k * 1.7f + agora * 3) * 6,
                     O.y + std::sin(an) * r + std::cos(k * 2.3f + agora * 2.4f) * 6 - s * 8};
        float tam = (veneno ? 5 : 3) + 2 * sorteio(k + 300) + s * 3;
        DrawCircleV(q, tam, comAlfa(k % 2 ? p.meio : p.dentro, some * (veneno ? .55f : .85f)));
    }
}
// Relâmpago: raios caindo do alto no lugar marcado (Tempestade: vários).
void relampago(int golpe, Vector2 T, float tile, float t) {
    Acao::Alcance a = Acao::alcanceDoGolpe(golpe);
    Paleta p = paletaDoGolpe(golpe);
    float u = t / duracao(golpe);
    int raios = GOLPES[golpe].area ? 3 : 1;
    float R = a.raio * tile;
    for (int r = 0; r < raios; r++) {
        float atraso = r * .12f;
        float aparece = fase(u, atraso, atraso + .08f), some = 1 - fase(u, atraso + .25f, atraso + .55f);
        if (aparece <= 0 || some <= 0) continue;
        Vector2 alvo = r == 0 ? T : Vector2{T.x + (sorteio(r * 13) - .5f) * R * 1.4f, T.y + (sorteio(r * 17) - .5f) * R * 1.4f};
        Vector2 topo = {alvo.x + 18, alvo.y - 5 * tile};
        Vector2 anterior = topo;
        for (int k = 1; k <= 7; k++) {
            float f = k / 7.0f * aparece;
            Vector2 q = entre(topo, alvo, f);
            if (k < 7) q.x += (sorteio(k + r * 31 + (int)(u * 20)) - .5f) * 26;
            DrawLineEx(anterior, q, 7, comAlfa(p.meio, .6f * some));
            DrawLineEx(anterior, q, 2.5f, comAlfa(p.dentro, some));
            anterior = q;
        }
        if (aparece >= 1) {
            DrawCircleGradient((int)alvo.x, (int)alvo.y, R * 1.3f, comAlfa(p.dentro, .7f * some), comAlfa(p.meio, 0));
            for (int k = 0; k < 6; k++) {
                float an = sorteio(k + r * 50) * 2 * PI_F, d = R * (.3f + .8f * fase(u, atraso, atraso + .4f));
                DrawLineEx({alvo.x + std::cos(an) * d * .4f, alvo.y + std::sin(an) * d * .4f},
                           {alvo.x + std::cos(an) * d, alvo.y + std::sin(an) * d}, 2, comAlfa(p.dentro, some));
            }
        }
    }
}
// Grito: ondas de som saindo de quem gritou (Rosnado, Rugido, Pavor).
void grito(int golpe, Vector2 O, float tile, float t) {
    Acao::Alcance a = Acao::alcanceDoGolpe(golpe);
    Paleta p = paletaDoGolpe(golpe);
    Color c = GOLPES[golpe].elemento == TREVAS ? p.meio : Color{235, 235, 245, 255};
    if (golpe == G_RUGIDO) c = {255, 190, 110, 255};
    float u = t / duracao(golpe);
    for (int k = 0; k < 3; k++) {
        float f = fase(u, k * .15f, .6f + k * .15f);
        if (f <= 0 || f >= 1) continue;
        float r = a.raio * tile * f;
        DrawRing(O, r, r + 4, 0, 360, 48, comAlfa(c, 1 - f));
        for (int lado = 0; lado < 4; lado++)
            DrawRing(O, r + 8, r + 11, lado * 90 + 20, lado * 90 + 70, 10, comAlfa(c, (1 - f) * .6f));
    }
}
// Espiral: anéis girando para a frente (Hipnose).
void espiral(int golpe, Vector2 O, float dx, float dy, float tile, float t) {
    Acao::Alcance a = Acao::alcanceDoGolpe(golpe);
    float u = t / duracao(golpe), agora = (float)GetTime();
    for (int k = 0; k < 4; k++) {
        float f = fase(u, k * .12f, .55f + k * .12f);
        if (f <= 0 || f >= 1) continue;
        Vector2 q = local(O, dx, dy, a.alcance * tile * f, 0);
        for (int r = 0; r < 3; r++)
            DrawRing(q, 5.0f + r * 6, 7.0f + r * 6, agora * 400 + r * 90, agora * 400 + r * 90 + 220, 16,
                     comAlfa({230, 130, 230, 255}, 1 - f * .6f));
    }
}
// Golpes em si mesmo: escudo, grito de guerra, foco e curas.
void emSiMesmo(int golpe, Vector2 O, float t) {
    const Golpe& g = GOLPES[golpe];
    Paleta p = paletaDoGolpe(golpe);
    float u = t / duracao(golpe), agora = (float)GetTime();
    float some = 1 - fase(u, .6f, 1);
    if (g.efeito == SOBE_DEFESA) {
        float cresce = fase(u, 0, .25f);
        Color c = g.elemento == NORMAL ? Color{140, 210, 255, 255} : p.meio;
        DrawPoly(O, 6, 30 * cresce, 30, comAlfa(c, .18f * some));
        DrawPolyLinesEx(O, 6, 30 * cresce, 30, 3, comAlfa(c, some));
        DrawPolyLinesEx(O, 6, 34 * cresce, 30, 1.5f, comAlfa(WHITE, some * .7f));
        if (g.elemento == PEDRA)   // pedras subindo em volta
            for (int k = 0; k < 6; k++) {
                float an = k * PI_F / 3;
                Vector2 q = {O.x + std::cos(an) * 34, O.y + std::sin(an) * 34 + (1 - cresce) * 12};
                DrawRectanglePro({q.x, q.y, 10, 9}, {5, 4.5f}, k * 20.0f, comAlfa(p.meio, some));
            }
        if (g.elemento == GELO)   // cristais
            for (int k = 0; k < 6; k++) {
                float an = k * PI_F / 3 + .5f;
                DrawPoly({O.x + std::cos(an) * 33, O.y + std::sin(an) * 33}, 4, 6 * cresce, 45, comAlfa(WHITE, some));
            }
    } else if (g.efeito == CURAR) {
        DrawCircleGradient((int)O.x, (int)O.y, 36, comAlfa({130, 235, 150, 255}, .45f * some), {130, 235, 150, 0});
        for (int k = 0; k < 8; k++) {
            float f = std::fmod(u * 1.4f + sorteio(k), 1.0f);
            Vector2 q = {O.x + (sorteio(k + 20) - .5f) * 40, O.y + 14 - f * 46};
            Color c = comAlfa(g.elemento == LUZ ? Color{255, 240, 160, 255} : Color{140, 240, 160, 255}, some * (1 - f));
            DrawRectangleRec({q.x - 1.5f, q.y - 5, 3, 10}, c);
            DrawRectangleRec({q.x - 5, q.y - 1.5f, 10, 3}, c);
        }
    } else if (g.efeito == FOCO) {   // anéis fechando: concentração
        for (int k = 0; k < 3; k++) {
            float f = fase(u, k * .15f, .5f + k * .15f);
            if (f <= 0 || f >= 1) continue;
            float r = 40 * (1 - f) + 6;
            DrawRing(O, r, r + 2.5f, 0, 360, 36, comAlfa({255, 225, 120, 255}, f));
        }
    } else {   // Grito de Guerra: chamas de fúria subindo
        for (int k = 0; k < 5; k++) {
            float x = O.x - 22 + k * 11;
            float altura = (18 + 10 * sorteio(k)) * fase(u, 0, .3f) * (.8f + .2f * std::sin(agora * 15 + k));
            chama(x, O.y + 16, altura, std::sin(agora * 10 + k) * 3, .7f,
                  {{220, 70, 30, 255}, {255, 150, 60, 255}, {255, 220, 120, 255}}, some);
        }
    }
}
}  // namespace

float duracao(int golpe) {
    Acao::Alcance a = Acao::alcanceDoGolpe(golpe);
    if (a.area == Acao::A_CIRCULO && a.raio <= 0) return .7f;   // em si mesmo
    switch (a.forma) {
        case Acao::F_CORTE: return .32f;
        case Acao::F_MORDIDA: return .4f;
        case Acao::F_PROJETIL: return .2f;
        case Acao::F_COLUNA: return .7f;
        case Acao::F_FEIXE: return .45f;
        case Acao::F_CHICOTE: return .5f;
        case Acao::F_NUVEM: return 1.0f;
        case Acao::F_RELAMPAGO: return GOLPES[golpe].area ? .75f : .5f;
        case Acao::F_GRITO: return .6f;
        case Acao::F_ESPIRAL: return .7f;
        default: return GOLPES[golpe].area ? .7f : .45f;
    }
}

void desenharGolpe(int golpe, Vector2 O, float dx, float dy, Vector2 T, float tile, float t) {
    if (golpe < 0 || golpe >= NUM_GOLPES || t < 0 || t > duracao(golpe)) return;
    Acao::Alcance a = Acao::alcanceDoGolpe(golpe);
    if (a.area == Acao::A_CIRCULO && a.raio <= 0) {
        emSiMesmo(golpe, O, t);
        return;
    }
    switch (a.forma) {
        case Acao::F_CORTE: corte(golpe, O, dx, dy, tile, t); break;
        case Acao::F_MORDIDA: mordida(golpe, O, dx, dy, tile, t); break;
        case Acao::F_PROJETIL: {   // o disparo (o projétil é desenhado enquanto voa)
            Paleta p = paletaDoGolpe(golpe);
            float f = t / duracao(golpe);
            Vector2 q = local(O, dx, dy, .45f * tile, 0);
            DrawCircleGradient((int)q.x, (int)q.y, 16 * (1 - f) + 4, comAlfa(p.dentro, .8f), comAlfa(p.meio, 0));
            break;
        }
        case Acao::F_COLUNA: coluna(golpe, T, tile, t); break;
        case Acao::F_FEIXE: feixe(golpe, O, T, tile, t); break;
        case Acao::F_CHICOTE: chicote(golpe, O, T, tile, t); break;
        case Acao::F_NUVEM: nuvem(golpe, O, dx, dy, tile, t); break;
        case Acao::F_RELAMPAGO: relampago(golpe, T, tile, t); break;
        case Acao::F_GRITO: grito(golpe, O, tile, t); break;
        case Acao::F_ESPIRAL: espiral(golpe, O, dx, dy, tile, t); break;
        default: impacto(golpe, dx, dy, T, tile, t); break;
    }
}

void desenharProjetil(int golpe, Vector2 p, float dx, float dy, float tile) {
    int e = GOLPES[golpe].elemento;
    Paleta pal = paletaDoGolpe(golpe);
    float agora = (float)GetTime();
    float tam = (GOLPES[golpe].poder >= 90 ? 1.5f : 1.0f) * tile / 44.0f;
    if (e == FOGO) {   // bola de fogo com rastro
        for (int k = 5; k >= 1; k--)
            DrawCircleV(local(p, dx, dy, -k * 5 * tam, std::sin(agora * 30 + k) * 1.5f), (8 - k * 1.1f) * tam,
                        comAlfa(pal.fora, .7f - k * .11f));
        DrawCircleGradient((int)p.x, (int)p.y, 18 * tam, comAlfa(pal.meio, .55f), comAlfa(pal.meio, 0));
        DrawCircleV(p, 8 * tam, pal.fora);
        DrawCircleV(p, 4.5f * tam, pal.dentro);
    } else if (e == GELO) {   // três estilhaços
        for (int k = -1; k <= 1; k++) {
            Vector2 q = local(p, dx, dy, -std::abs(k) * 8 * tam, k * 8 * tam);
            DrawLineEx(local(q, dx, dy, -16 * tam, 0), q, 2, comAlfa(pal.meio, .6f));
            DrawPoly(q, 4, 6 * tam, angulo(dx, dy) + 45, pal.meio);
            DrawPoly(q, 4, 3 * tam, angulo(dx, dy) + 45, WHITE);
        }
    } else if (e == PLANTA) {   // folhas girando (ou uma semente)
        if (golpe == G_SEMENTE_SANGUESSUGA) {
            DrawEllipse((int)p.x, (int)p.y, 5 * tam, 4 * tam, {150, 110, 60, 255});
            DrawEllipse((int)p.x + 2, (int)p.y - 4, 4 * tam, 2 * tam, pal.meio);
            return;
        }
        int n = golpe == G_ESPINHOS ? 3 : 3;
        for (int k = 0; k < n; k++) {
            Vector2 q = local(p, dx, dy, -k * 9 * tam, std::sin(agora * 14 + k * 2) * 6 * tam);
            if (golpe == G_ESPINHOS)
                tri(local(q, dx, dy, 7 * tam, 0), local(q, dx, dy, -4 * tam, 3 * tam), local(q, dx, dy, -4 * tam, -3 * tam), pal.fora);
            else
                DrawRectanglePro({q.x, q.y, 12 * tam, 5 * tam}, {6 * tam, 2.5f * tam}, agora * 600 + k * 60, pal.meio);
        }
    } else if (e == PEDRA) {   // pedra girando
        DrawEllipse((int)p.x, (int)(p.y + 9 * tam), 7 * tam, 3 * tam, {0, 0, 0, 70});
        DrawRectanglePro({p.x, p.y, 13 * tam, 11 * tam}, {6.5f * tam, 5.5f * tam}, agora * 720, pal.meio);
        DrawRectanglePro({p.x, p.y, 6 * tam, 5 * tam}, {3 * tam, 2.5f * tam}, agora * 720, pal.dentro);
    } else if (e == VENENO || e == AGUA) {   // gota / bolha de ácido
        for (int k = 1; k <= 3; k++)
            DrawCircleV(local(p, dx, dy, -k * 6 * tam, 0), (4 - k) * tam, comAlfa(pal.meio, .6f));
        DrawCircleV(p, 7 * tam, pal.meio);
        DrawCircleV({p.x - 2 * tam, p.y - 2 * tam}, 2.5f * tam, pal.dentro);
    } else {   // ferrão, faísca, lampejo...: uma bolinha com brilho
        if (golpe == G_FERRAO_VENENOSO) {
            DrawLineEx(local(p, dx, dy, -10 * tam, 0), local(p, dx, dy, 6 * tam, 0), 3, {200, 200, 210, 255});
            return;
        }
        DrawCircleGradient((int)p.x, (int)p.y, 14 * tam, comAlfa(pal.meio, .5f), comAlfa(pal.meio, 0));
        DrawCircleV(p, 6 * tam, pal.meio);
        DrawCircleV(p, 2.5f * tam, WHITE);
    }
}

void desenharImpacto(int golpe, Vector2 p, float tile, float t) {
    const float dur = .3f;
    if (t < 0 || t > dur) return;
    Paleta pal = paletaDoGolpe(golpe);
    float f = t / dur;
    DrawRing(p, 6 + f * tile * .4f, 8 + f * tile * .4f, 0, 360, 24, comAlfa(pal.dentro, 1 - f));
    for (int k = 0; k < 6; k++) {
        float an = k * PI_F / 3 + sorteio(golpe + k) * .5f;
        float r = 6 + f * tile * .55f;
        DrawCircleV({p.x + std::cos(an) * r, p.y + std::sin(an) * r}, 3 * (1 - f) + 1, comAlfa(pal.meio, 1 - f));
    }
}

void desenharDreno(Vector2 de, Vector2 para, float t) {
    for (int k = 0; k < 6; k++) {
        float f = fase(t, .05f + k * .04f, .45f + k * .04f);
        if (f <= 0 || f >= 1) continue;
        Vector2 q = entre(de, para, f);
        q.y -= std::sin(f * PI_F) * (18 + k * 3);
        DrawCircleGradient((int)q.x, (int)q.y, 8, {130, 230, 140, 160}, {130, 230, 140, 0});
        DrawCircleV(q, 2.5f, {190, 255, 190, 255});
    }
}

}  // namespace GolpesNoMapa
