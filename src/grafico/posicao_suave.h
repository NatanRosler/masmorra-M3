#pragma once
#include <algorithm>
#include <cmath>

// Coordenadas em casas, sem arredondamento. A grade continua sendo usada
// somente pelas regras do mapa; a posição visual nunca volta ao centro da casa.
struct PosicaoInterpolada {
    float x = 0, y = 0;
    bool valida = false;
    void limpar() { valida = false; }
    void atualizar(float alvoX, float alvoY, float dt, bool reiniciar = false) {
        if (!std::isfinite(alvoX) || !std::isfinite(alvoY)) { limpar(); return; }
        if (!valida || reiniciar || std::hypot(x - alvoX, y - alvoY) > 2.5f) {
            x = alvoX; y = alvoY; valida = true; return;
        }
        const float f = 1.0f - std::exp(-22.0f * std::clamp(dt, 0.0f, 0.1f));
        x += (alvoX - x) * f;
        y += (alvoY - y) * f;
        if (std::fabs(x - alvoX) < 0.001f) x = alvoX;
        if (std::fabs(y - alvoY) < 0.001f) y = alvoY;
    }
};
