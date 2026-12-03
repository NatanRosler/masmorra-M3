// caminhada.h
// -----------------------------------------------------------------------------
// Movimento livre (versão gráfica): o herói anda em posições fracionárias e,
// ao cruzar uma casa, o jogo executa a ação de sempre (processarTecla com a
// direção): chaves, caixas, NPCs, escadas, itens...
//
// v1.36: saiu do main.cpp para servir também aos heróis do multiplayer. Cada
// herói tem a sua caminhada e ela age sobre o herói ATIVO do Jogo (multi.h).
// A direção vem de fora (teclado do herói local ou o comando que chegou pela
// rede), então a mesma conta vale para todos.
// -----------------------------------------------------------------------------
#pragma once
#include "jogo.h"
#include "combate.h"
#include "tema.h"
#include "terminal.h"
#include <algorithm>
#include <cmath>

void definirPosicaoLivre(float x, float y, int andar);   // tela_grafica.cpp

namespace Caminhada {
inline int casa(float v) { return (int)std::floor(v + 0.5f); }
inline int teclaDirecao(int dx, int dy) {
    if (dy < 0) return dx < 0 ? TECLA_HOME : dx > 0 ? TECLA_PAGE_UP : TECLA_CIMA;
    if (dy > 0) return dx < 0 ? TECLA_END : dx > 0 ? TECLA_PAGE_DOWN : TECLA_BAIXO;
    return dx < 0 ? TECLA_ESQUERDA : dx > 0 ? TECLA_DIREITA : TECLA_NENHUMA;
}
}  // namespace Caminhada

struct CaminhadaLivre {
    float x = 0, y = 0;
    int andar = -1, bloqueioX = 0, bloqueioY = 0;
    bool bloqueado = false;
    bool local = true;   // o herói desta tela: a tela desenha na posição exata
    void publicar() const {
        if (local) definirPosicaoLivre(x, y, andar);
    }
    void reiniciar(const Jogo& jogo) {
        x = (float)jogo.jogador.x;
        y = (float)jogo.jogador.y;
        andar = jogo.andar;
        bloqueado = false;
        publicar();
    }
    void sincronizar(const Jogo& jogo) {
        if (andar != jogo.andar || Caminhada::casa(x) != jogo.jogador.x || Caminhada::casa(y) != jogo.jogador.y)
            reiniciar(jogo);
    }
    static bool parede(const Mapa& mapa, int cx, int cy) {
        if (!dentroDoMapa(cx, cy)) return true;
        TipoCelula t = mapa.celulas[cy][cx];
        return t == PAREDE || t == TOCHA || t == TUMULO;
    }
    // Deixa espaço para o corpo do personagem junto à rocha e permite deslizar.
    void limitarParedes(const Jogo& jogo, float& nx, float& ny) const {
        const Mapa& mapa = mapaAtual(jogo);
        int cx = jogo.jogador.x, cy = jogo.jogador.y;
        constexpr float margem = 0.30f;
        if (parede(mapa, cx - 1, cy)) nx = std::max(nx, cx - margem);
        if (parede(mapa, cx + 1, cy)) nx = std::min(nx, cx + margem);
        if (parede(mapa, cx, cy - 1)) ny = std::max(ny, cy - margem);
        if (parede(mapa, cx, cy + 1)) ny = std::min(ny, cy + margem);
        // Quinas: não entra na rocha diagonal com o corpo.
        int sx = nx > cx ? 1 : -1, sy = ny > cy ? 1 : -1;
        if (std::fabs(nx - cx) > margem && std::fabs(ny - cy) > margem && parede(mapa, cx + sx, cy + sy)) {
            if (std::fabs(nx - x) >= std::fabs(ny - y)) ny = cy + sy * margem;
            else nx = cx + sx * margem;
        }
    }
    // Retorna false quando uma ação especial exige parar neste quadro.
    bool subpasso(Jogo& jogo, float dx, float dy) {
        int cx = jogo.jogador.x, cy = jogo.jogador.y;
        float nx = x + dx, ny = y + dy;
        limitarParedes(jogo, nx, ny);
        int sx = Caminhada::casa(nx) - cx, sy = Caminhada::casa(ny) - cy;
        if (!sx && !sy) { x = nx; y = ny; publicar(); return true; }
        const Mapa& mapa = mapaAtual(jogo);
        if (sx && sy && !podeMover(mapa, cx, cy, sx, sy)) {
            // Tenta o eixo livre, sem cortar quinas ou entrar em portas na diagonal.
            if (podeMover(mapa, cx, cy, sx, 0)) { sy = 0; ny = std::clamp(ny, cy - 0.49f, cy + 0.49f); }
            else if (podeMover(mapa, cx, cy, 0, sy)) { sx = 0; nx = std::clamp(nx, cx - 0.49f, cx + 0.49f); }
            else { x = std::clamp(nx, cx - 0.49f, cx + 0.49f); y = std::clamp(ny, cy - 0.49f, cy + 0.49f); publicar(); return false; }
        }
        int tx = cx + sx, ty = cy + sy;
        if (!dentroDoMapa(tx, ty)) return false;
        TipoCelula destino = mapa.celulas[ty][tx];
        int andarAntes = jogo.andar;
        long long inicio = relogioMs();
        // Usa a mesma lógica que já trata chaves, caixas, NPCs, lutas e itens.
        processarTecla(jogo, Caminhada::teclaDirecao(sx, sy));
        if (jogo.andar != andarAntes || jogo.morto || jogo.venceu ||
            ((jogo.jogador.x != cx || jogo.jogador.y != cy) && (jogo.jogador.x != tx || jogo.jogador.y != ty))) {
            reiniciar(jogo);
            return false;
        }
        if (jogo.jogador.x == tx && jogo.jogador.y == ty) {
            x = nx;
            y = ny;
            limitarParedes(jogo, x, y);
            publicar();
            // A velocidade por segundo já representa o tempo normal de um
            // passo. Não espere de novo a cada casa. Teias e ações especiais
            // mantêm a espera original, assim como a mochila e o combate.
            if (destino != TEIA && destino != CAIXA && relogioMs() - inicio < 100) {
                int normal = intervaloDoJogador(jogo.jogador) * multiplicadorDoPasso(andarAtual(jogo), tx, ty);
                if (jogo.furtivo) normal = normal * 3 / 2;
                if (jogo.esperaDoJogadorMs <= normal) jogo.esperaDoJogadorMs = 0;
            }
            return jogo.esperaDoJogadorMs <= 0 && relogioMs() - inicio < 100;
        }
        // Não entrou: fica do lado de cá. Se foi conversa/obstáculo, não
        // repete a ação a cada quadro enquanto o jogador segura a tecla.
        x = std::clamp(nx, cx - 0.49f, cx + 0.49f);
        y = std::clamp(ny, cy - 0.49f, cy + 0.49f);
        publicar();
        if (jogo.esperaDoJogadorMs <= 0 || relogioMs() - inicio >= 100) bloqueado = true;
        return false;
    }
    // Um quadro andando na direção (dx, dy) (0, 0 = parado). "focado": a janela
    // do herói está em foco (sem foco o herói local não anda).
    void atualizar(Jogo& jogo, int dx, int dy, float dt, bool focado = true) {
        sincronizar(jogo);
        if (!focado) { bloqueado = false; return; }
        // v1.33: o rolamento e a Investida empurram o herói (combate.cpp).
        const Combate::Heroi& heroi = Combate::estado().heroi;
        if (heroi.impulso > 0 && !jogo.morto && !jogo.venceu) {
            float d = heroi.impVelocidade * std::clamp(dt, 0.0f, 0.05f);
            int n = std::max(1, (int)std::ceil(d / 0.08f));
            bloqueado = false;
            for (int i = 0; i < n; i++) {
                jogo.esperaDoJogadorMs = 0;
                if (!subpasso(jogo, heroi.impX * d / n, heroi.impY * d / n)) { Combate::pararImpulso(jogo); break; }
            }
            jogo.esperaDoJogadorMs = 0;
            return;
        }
        if (!dx && !dy) { bloqueado = false; return; }
        // Congelado, dormindo, preso, atordoado (ou caído, no multiplayer): não anda.
        if (!Combate::heroiPodeAndar(jogo)) return;
        if (dx != bloqueioX || dy != bloqueioY) bloqueado = false;
        bloqueioX = dx;
        bloqueioY = dy;
        if (bloqueado || jogo.morto || jogo.venceu) return;
        if (jogo.descansando) processarTecla(jogo, '.');   // cancela sem saltar uma casa
        if (jogo.esperaDoJogadorMs > 0) return;
        float intervalo = (float)intervaloDoJogador(jogo.jogador) * multiplicadorDoPasso(andarAtual(jogo), jogo.jogador.x, jogo.jogador.y);
        if (estaFurtivo(jogo)) intervalo *= 1.5f;
        float distancia = 1000.0f * std::clamp(dt, 0.0f, 0.05f) / intervalo * Combate::fatorDeVelocidade(jogo);
        if (dx && dy) distancia *= 0.70710678f;
        int n = std::max(1, (int)std::ceil(distancia / 0.08f));
        for (int i = 0; i < n; i++)
            if (!subpasso(jogo, dx * distancia / n, dy * distancia / n)) break;
    }
};
