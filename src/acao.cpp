// acao.cpp
// -----------------------------------------------------------------------------
// v1.29: combate de ação (ver acao.h).
// -----------------------------------------------------------------------------
#include "acao.h"
#include <algorithm>
#include <cmath>

namespace Acao {

static int casa(float v) { return (int)std::floor(v + 0.5f); }

// Que tipo de golpe é (o mesmo agrupamento que escolhe a animação na batalha).
Forma formaDoGolpe(int g) {
    switch (g) {
        case G_ARRANHAO: case G_LAMINA_VENENOSA: case G_GARRA_DAS_TREVAS: case G_GOLPE_SOMBRIO: case G_TOQUE_SOMBRIO:
            return F_CORTE;
        case G_MORDIDA: case G_SUGAR_SANGUE:
            return F_MORDIDA;
        case G_TOCHA: case G_BRASA: case G_INFERNO: case G_PEDRADA: case G_PEDREGULHO: case G_AVALANCHE:
        case G_RAJADA_DE_GELO: case G_SOPRO_FRIO: case G_ZERO_ABSOLUTO: case G_FOLHA_NAVALHA: case G_ESPINHOS:
        case G_SEMENTE_SANGUESSUGA: case G_FERRAO_VENENOSO: case G_ACIDO: case G_ACIDO_CORROSIVO: case G_PESTE:
        case G_BOLHA:
            return F_PROJETIL;
        case G_LABAREDA: case G_MURALHA_DE_FOGO: case G_NEVASCA: case G_ONDA: case G_MAREMOTO:
        case G_TEMPESTADE_DE_FOLHAS:
            return F_COLUNA;
        case G_JATO_DAGUA: case G_RAIO_DE_LUZ: case G_CLARAO: case G_JULGAMENTO: case G_LAMPEJO:
        case G_PULSO_DAS_TREVAS: case G_ECLIPSE:
            return F_FEIXE;
        case G_CHICOTE_DE_VINHA: case G_CHICOTE_DAGUA: case G_LINGUA_GRUDENTA: case G_TEIA:
            return F_CHICOTE;
        case G_PO_DO_SONO: case G_ESPOROS: case G_NUVEM_TOXICA:
            return F_NUVEM;
        case G_CHOQUE: case G_FAISCA: case G_TROVAO: case G_TEMPESTADE: case G_PASSO_DO_RAIO:
            return F_RELAMPAGO;
        case G_ROSNADO: case G_RUGIDO: case G_PAVOR:
            return F_GRITO;
        case G_HIPNOSE:
            return F_ESPIRAL;
        default:
            return F_IMPACTO;   // Golpe, Golpe Forte, Investida, Esmagar, Terremoto, Fúria...
    }
}

// Golpes que agem em quem usou (Escudo, Grito de Guerra, curas...).
static bool emSiMesmo(const Golpe& g) {
    if (g.poder > 0) return false;
    switch (g.efeito) {
        case SOBE_ATAQUE: case SOBE_DEFESA: case CURAR: case FOCO: return true;
        default: return false;
    }
}

Alcance alcanceDoGolpe(int golpe) {
    const Golpe& g = GOLPES[golpe];
    Alcance a{};
    a.forma = formaDoGolpe(golpe);
    switch (a.forma) {
        case F_CORTE:
            a.area = A_LEQUE; a.alcance = 1.5f; a.abertura = 55; break;
        case F_MORDIDA:
            a.area = A_LEQUE; a.alcance = 1.25f; a.abertura = 40; break;
        case F_PROJETIL:
            a.area = A_PROJETIL; a.alcance = 6.0f; a.velocidade = 10.0f; a.raio = 0.4f; break;
        case F_COLUNA:
            a.area = A_CIRCULO; a.distancia = 3.0f; a.raio = g.area ? 1.6f : 1.0f; break;
        case F_FEIXE:
            a.area = A_LINHA; a.alcance = 5.5f; a.raio = g.area ? 0.6f : 0.35f; a.atravessa = true; break;
        case F_CHICOTE:
            a.area = A_LINHA; a.alcance = 3.3f; a.raio = 0.3f; break;
        case F_NUVEM:
            a.area = A_LEQUE; a.alcance = 3.0f; a.abertura = g.area ? 40.0f : 30.0f; break;
        case F_RELAMPAGO:
            a.area = A_CIRCULO; a.distancia = 3.0f; a.raio = g.area ? 1.6f : 0.8f; a.miraNoMaisPerto = true;
            a.alcance = 5.0f;   // até onde procura o alvo
            break;
        case F_GRITO:
            a.area = A_CIRCULO; a.distancia = 0; a.raio = 2.6f; break;
        case F_ESPIRAL:
            a.area = A_LEQUE; a.alcance = 2.2f; a.abertura = 35; break;
        default:   // F_IMPACTO
            a.area = A_CIRCULO;
            if (emSiMesmo(g)) { a.distancia = 0; a.raio = 0; }            // só em quem usou
            else if (g.area) { a.distancia = 0; a.raio = 2.4f; }          // Terremoto: anel em volta
            else { a.distancia = 0.9f; a.raio = 0.85f; }
            if (golpe == G_INVESTIDA || golpe == G_ATAQUE_RAPIDO || golpe == G_GOLPE_FINAL) a.avanco = 1.8f;
            break;
    }
    return a;
}

float recargaDoGolpe(int golpe) {
    int pp = GOLPES[golpe].ppMaximo;
    if (pp <= 0) return 0.55f;   // golpes sem limite (o Golpe e os dos monstros)
    return 0.4f + 7.0f / pp;     // PP 12: ~1 s   PP 8: ~1,3 s   PP 5: 1,8 s   PP 3: 2,7 s
}

float avisoDoGolpe(int golpe) {
    const Golpe& g = GOLPES[golpe];
    float t = 0.5f;
    if (g.poder >= 80) t = 0.8f;
    else if (g.poder >= 65) t = 0.65f;
    if (g.area) t += 0.15f;
    return t;
}

int dano(int ataque, int golpe, Elemento doAtacante, Elemento doAlvo, float variacao, int& efic) {
    const Golpe& g = GOLPES[golpe];
    efic = eficacia(g.elemento, doAlvo);
    if (g.poder <= 0 || efic == 0) return 0;
    float d = ataque * g.poder / 45.0f;
    if (g.elemento == doAtacante) d *= (100 + BONUS_DO_PROPRIO_ELEMENTO) / 100.0f;
    d = d * efic / 2.0f;
    d *= 0.85f + 0.15f * std::clamp(variacao, 0.0f, 1.0f);
    return std::max(1, (int)std::lround(d));
}

bool dentroDaArea(const Alcance& a, float x, float y, float dx, float dy, float px, float py) {
    const float corpo = 0.3f;   // metade do tamanho de um lutador
    float vx = px - x, vy = py - y;
    float d = std::hypot(vx, vy);
    switch (a.area) {
        case A_LEQUE: {
            if (d > a.alcance + corpo) return false;
            if (d < 0.45f) return true;   // colado: acerta mesmo de lado
            float cosseno = (vx * dx + vy * dy) / d;
            return cosseno >= std::cos(a.abertura * 3.14159265f / 180.0f);
        }
        case A_CIRCULO: {
            float cx = x + dx * a.distancia, cy = y + dy * a.distancia;
            return std::hypot(px - cx, py - cy) <= a.raio + corpo;
        }
        case A_LINHA:
        case A_PROJETIL: {
            float t = vx * dx + vy * dy;             // quanto à frente
            float lado = std::fabs(vx * dy - vy * dx);   // quanto para o lado
            return t >= -corpo && t <= a.alcance + corpo && lado <= a.raio + corpo;
        }
    }
    return false;
}

float distanciaAteParede(const Mapa& mapa, float x, float y, float dx, float dy, float maximo) {
    for (float t = 0.1f; t <= maximo; t += 0.1f)
        if (!ehPassavel(mapa, casa(x + dx * t), casa(y + dy * t))) return std::max(0.0f, t - 0.1f);
    return maximo;
}

bool linhaLivre(const Mapa& mapa, float x, float y, float a, float b) {
    float d = std::hypot(a - x, b - y);
    int passos = std::max(1, (int)std::ceil(d * 5));
    for (int i = 1; i < passos; i++) {
        float t = (float)i / passos;
        if (!ehPassavel(mapa, casa(x + (a - x) * t), casa(y + (b - y) * t))) return false;
    }
    return true;
}

}  // namespace Acao
