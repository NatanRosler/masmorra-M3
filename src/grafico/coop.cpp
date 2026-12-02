// =============================================================================
// MODO COOPERATIVO PELA REDE (v1.28, combate de ação na v1.29): telas, host e
// cliente
// =============================================================================
// mostrarMultiplayer() abre o menu da sala (com a escolha do elemento). Dali:
//   host()    -> cria o Mundo, aceita até 3 jogadores, roda a simulação e
//                manda o mundo para todos ~20x por segundo;
//   cliente() -> conecta no IP, manda as teclas ~30x por segundo e desenha o
//                mundo que recebe (suavizando o movimento entre as mensagens).
// As regras ficam em coop_mundo.h e acao.h; os sockets, em coop_rede.h/.cpp.
//
// Controles: WASD/setas andam (e viram o herói), 1 a 4 usam os golpes na
// direção do herói, Espaço rola, Q bebe poção, E revive, R desce a escada.
// =============================================================================
#include "coop_mundo.h"
#include "visual.h"
#include "sprites.h"
#include "extra_sprites.h"
#include "monstros_sprites.h"
#include "chefes_sprites.h"
#include "salas_sprites.h"
#include "icones_elementos.h"
#include "golpes_no_mapa.h"
#include "dificuldade.h"
#include "aleatorio.h"
#include "efeitos.h"
#include <array>
#include <string>
#include <vector>
using namespace Ui;
namespace {
using namespace Coop;
using namespace CoopRede;
// Cor de cada jogador (P1 azul, P2 laranja, P3 verde, P4 lilás).
const Color cores[4] = {
    {91, 198, 255, 255}, {255, 159, 92, 255}, {121, 231, 136, 255}, {212, 151, 255, 255}};
// O elemento escolhido no menu da sala (vale até fechar o jogo).
int elementoEscolhido = FOGO;

Color corDoElemento(int e) {
    CorRGB c = CORES_DOS_ELEMENTOS[std::clamp(e, 0, NUM_ELEMENTOS - 1)];
    return {(unsigned char)c.r, (unsigned char)c.g, (unsigned char)c.b, 255};
}
// O desenho 16x16 de cada espécie, pelo símbolo dela.
const Sprite& spriteMonstro(int i) {
    switch (TIPOS_DE_MONSTRO[i].simbolo) {
        case 'r': return RATO;
        case 'k': return KOBOLD;
        case 'j': return CHACAL;
        case 'm': return MACACO;
        case 't': return SAPO;
        case 'v': return MORCEGO;
        case 'O': return OGRO;
        case 'N': return NAGA;
        case 'S': return SENHOR;
        case 'M': return MIMICO;
        case 'G': return GNOMO;
        case 'W': return SOMBRA;
        case 'a': return ARANHA;
        case 'f': return FUNGO;
        case 'e': return ESQUELETO;
        case 's': return SALAMANDRA;
        case 'R': return REI_GOBLIN;
        case 'A': return RAINHA_ARANHA;
        case 'n': return NECROMANTE;
        case 'L': return GOLEM_PEDRA;
        default: return GOBLIN;
    }
}
// Botão simples do menu da sala: devolve true no clique.
bool botao(Rectangle r, const std::string& s) {
    bool sobre = mouseSobre(r);
    painel(r, sobre ? PAINEL2 : PAINEL, sobre ? CIANO : APAGADO);
    textoCentro(s, r.x + r.width / 2, r.y + 15, 25, sobre ? CIANO : TEXTO);
    return sobre && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}
// Lê as teclas seguradas deste computador (nada, se a janela não está em foco:
// assim dá para testar com duas janelas abertas no mesmo PC).
Entrada entrada() {
    Entrada e;
    e.elemento = elementoEscolhido;
    if (!IsWindowFocused()) return e;
    auto down = [](int k) {
        return IsKeyDown(k);
    };
    e.dx = (int)(down(KEY_D) || down(KEY_RIGHT)) - (int)(down(KEY_A) || down(KEY_LEFT));
    e.dy = (int)(down(KEY_S) || down(KEY_DOWN)) - (int)(down(KEY_W) || down(KEY_UP));
    const int teclas[4] = {KEY_ONE, KEY_TWO, KEY_THREE, KEY_FOUR};
    const int numpad[4] = {KEY_KP_1, KEY_KP_2, KEY_KP_3, KEY_KP_4};
    for (int s = 0; s < 4; s++)
        if (down(teclas[s]) || down(numpad[s])) e.flags |= B_GOLPE1 << s;
    if (down(KEY_SPACE)) e.flags |= B_ROLAR;
    if (down(KEY_Q)) e.flags |= B_POCAO;
    if (down(KEY_E)) e.flags |= B_REVIVER;
    if (down(KEY_R)) e.flags |= B_ESCADA;
    return e;
}

// ---- O que está na tela ------------------------------------------------------
// Um evento sendo desenhado (golpe, número de dano...) e quando começou.
struct Efeito {
    Evento ev;
    double inicio;
};
// O que o jogador VÊ: posições suavizadas (o desenho persegue a posição real,
// em vez de pular a cada mensagem da rede), as casas já descobertas, os
// projéteis (que andam sozinhos entre as mensagens) e os efeitos na tela.
struct Visual {
    std::array<Vector2, 4> p{};
    std::array<Vector2, MAX_MONSTROS> m{};
    std::array<bool, 4> pa{};
    std::array<bool, MAX_MONSTROS> ma{};
    std::array<Vector2, MAX_PROJETEIS> t{};
    std::array<bool, MAX_PROJETEIS> ta{};
    int andar = 0, ultimoVisto = 0;
    bool visto[MAPA_ALTURA][MAPA_LARGURA]{};
    std::vector<Efeito> efeitos;
    void atualizar(const Mundo& w, int id, bool host, float dt) {
        bool novo = andar != w.andar;
        if (novo) {
            andar = w.andar;
            for (auto& l : visto)
                for (auto& x : l)
                    x = false;
            efeitos.clear();
        }
        float k = 1 - std::exp(-dt * 15);
        for (int i = 0; i < 4; i++) {
            auto& a = w.p[i];
            if (novo || !pa[i] || (host && id == i) || dist(p[i].x, p[i].y, a.x, a.y) > 3)
                p[i] = {a.x, a.y};
            else {
                p[i].x += (a.x - p[i].x) * k;
                p[i].y += (a.y - p[i].y) * k;
            }
            pa[i] = a.ativo;
        }
        for (int i = 0; i < MAX_MONSTROS; i++) {
            auto& a = w.m[i];
            if (novo || !ma[i] || dist(m[i].x, m[i].y, a.x, a.y) > 3)
                m[i] = {(float)a.x, (float)a.y};
            else {
                m[i].x += (a.x - m[i].x) * k;
                m[i].y += (a.y - m[i].y) * k;
            }
            ma[i] = a.vivo;
        }
        // Projéteis: andam na velocidade deles e só corrigem se desviarem muito.
        for (int i = 0; i < MAX_PROJETEIS; i++) {
            auto& a = w.tiros[i];
            if (!a.ativo) {
                ta[i] = false;
                continue;
            }
            float vel = Acao::alcanceDoGolpe(a.golpe).velocidade;
            if (!ta[i] || host || dist(t[i].x, t[i].y, a.x, a.y) > 1.2f)
                t[i] = {a.x, a.y};
            else {
                t[i].x += a.dx * vel * dt;
                t[i].y += a.dy * vel * dt;
                t[i].x += (a.x - t[i].x) * k * .3f;
                t[i].y += (a.y - t[i].y) * k * .3f;
            }
            ta[i] = true;
        }
        // Eventos novos (id maior que o último visto) viram efeitos na tela.
        double agora = GetTime();
        if (w.ultimoEvento < ultimoVisto) ultimoVisto = 0;   // o host recomeçou
        for (int id2 = std::max(ultimoVisto + 1, w.ultimoEvento - MAX_EVENTOS + 1);
             id2 <= w.ultimoEvento; id2++) {
            const Evento& ev = w.eventos[id2 % MAX_EVENTOS];
            if (ev.id == id2) efeitos.push_back({ev, agora});
        }
        ultimoVisto = std::max(ultimoVisto, w.ultimoEvento);
        efeitos.erase(std::remove_if(efeitos.begin(), efeitos.end(),
                                     [&](const Efeito& f) { return agora - f.inicio > 1.2; }),
                      efeitos.end());
    }
};

// ---- Desenho das áreas dos golpes ---------------------------------------------
// Converte uma posição do mundo (em casas) para a tela.
struct Camera {
    float ox, oy, tile;
    Vector2 tela(float x, float y) const { return {ox + (x + .5f) * tile, oy + (y + .5f) * tile}; }
};
float angulo(float dx, float dy) {
    return std::atan2(dy, dx) * 180.0f / PI;
}
// Desenha a área de um golpe (cor e alfa escolhidos por quem chama). A área
// de círculo fica em (cx, cy); as outras saem de (x, y) na direção (dx, dy).
void desenharArea(const Camera& c, int golpe, float x, float y, float dx, float dy, float cx,
                  float cy, float alcanceLinha, Color cor, float preenchido) {
    Acao::Alcance a = Acao::alcanceDoGolpe(golpe);
    Vector2 o = c.tela(x, y);
    float ang = angulo(dx, dy);
    switch (a.area) {
        case Acao::A_LEQUE: {
            float r = a.alcance * c.tile;
            DrawCircleSector(o, r, ang - a.abertura, ang + a.abertura, 24, Fade(cor, .18f));
            DrawCircleSector(o, r * preenchido, ang - a.abertura, ang + a.abertura, 24,
                             Fade(cor, .35f));
            DrawCircleSectorLines(o, r, ang - a.abertura, ang + a.abertura, 24, Fade(cor, .8f));
            break;
        }
        case Acao::A_CIRCULO: {
            Vector2 cc = c.tela(cx, cy);
            float r = std::max(a.raio, .5f) * c.tile;
            DrawCircleV(cc, r, Fade(cor, .18f));
            DrawCircleV(cc, r * preenchido, Fade(cor, .35f));
            DrawCircleLinesV(cc, r, Fade(cor, .8f));
            break;
        }
        case Acao::A_LINHA:
        case Acao::A_PROJETIL: {
            float len = (alcanceLinha > 0 ? alcanceLinha : a.alcance) * c.tile;
            float larg = std::max(a.raio * 2 * c.tile, 8.0f);
            Vector2 fim = {o.x + dx * len, o.y + dy * len};
            Vector2 meio = {o.x + dx * len * preenchido, o.y + dy * len * preenchido};
            DrawLineEx(o, fim, larg, Fade(cor, .18f));
            DrawLineEx(o, meio, larg, Fade(cor, .35f));
            break;
        }
    }
}
// Desenha um golpe usado: a animação do golpe (golpes_no_mapa.cpp) e, nos
// primeiros instantes, a área que ele acerta bem clarinha (para aprender o
// alcance de cada golpe jogando).
void desenharGolpe(const Camera& c, const Efeito& f, double agora) {
    const Evento& ev = f.ev;
    float t = (float)(agora - f.inicio);
    if (t > GolpesNoMapa::duracao(ev.golpe)) return;
    Acao::Alcance a = Acao::alcanceDoGolpe(ev.golpe);
    bool emSi = a.area == Acao::A_CIRCULO && a.raio <= 0;
    if (!emSi && a.area != Acao::A_PROJETIL && t < .25f) {
        Color cor = corDoElemento(GOLPES[ev.golpe].elemento);
        cor.a = (unsigned char)(110 * (1 - t / .25f));
        float alcanceLinha = std::hypot(ev.tx - ev.x, ev.ty - ev.y);
        desenharArea(c, ev.golpe, ev.x, ev.y, ev.dx, ev.dy, ev.tx, ev.ty, alcanceLinha, cor, 0);
    }
    GolpesNoMapa::desenharGolpe(ev.golpe, c.tela(ev.x, ev.y), ev.dx, ev.dy, c.tela(ev.tx, ev.ty), c.tile,
                                t);
}
// O estouro onde um golpe acertou e, nos golpes que drenam, a vida voltando
// para o herói que bateu.
void desenharAcerto(const Camera& c, const Visual& v, const Efeito& f, double agora) {
    const Evento& ev = f.ev;
    if (ev.tipo != EV_DANO || ev.valor <= 0) return;
    float t = (float)(agora - f.inicio);
    GolpesNoMapa::desenharImpacto(ev.golpe, c.tela(ev.x, ev.y), c.tile, t);
    if (GOLPES[ev.golpe].efeito == DRENAR && ev.quem >= 0 && ev.quem < 4)
        GolpesNoMapa::desenharDreno(c.tela(ev.x, ev.y), c.tela(v.p[ev.quem].x, v.p[ev.quem].y), t);
}
// Números que sobem: dano, cura, "errou", "SUPER EFICAZ!", nível novo.
void desenharNumero(const Camera& c, const Efeito& f, double agora) {
    const Evento& ev = f.ev;
    float t = (float)(agora - f.inicio);
    if (t > 1.0f) return;
    float alfa = t < .7f ? 1 : 1 - (t - .7f) / .3f;
    Vector2 o = c.tela(ev.x, ev.y);
    o.y -= 34 + t * 40;
    bool emHeroi = ev.quem >= 20;
    if (ev.tipo == EV_DANO) {
        Color cor = emHeroi ? Color{255, 90, 90, 255} : Color{255, 255, 255, 255};
        std::string aviso;
        if (ev.efic == 0) {
            aviso = "não afeta";
            cor = {160, 165, 180, 255};
        } else if (ev.efic >= 4) {
            aviso = "SUPER EFICAZ!";
            if (!emHeroi) cor = {110, 235, 130, 255};
        } else if (ev.efic == 1) {
            aviso = "pouco eficaz";
            if (!emHeroi) cor = {255, 170, 90, 255};
        }
        if (ev.efic > 0) textoCentro(std::to_string(ev.valor), o.x, o.y, ev.efic >= 4 ? 30 : 24,
                                     Fade(cor, alfa));
        if (!aviso.empty()) textoCentro(aviso, o.x, o.y - 20, 15, Fade(cor, alfa));
    } else if (ev.tipo == EV_ERROU) {
        textoCentro("errou", o.x, o.y, 18, Fade({170, 175, 190, 255}, alfa));
    } else if (ev.tipo == EV_CURA) {
        textoCentro("+" + std::to_string(ev.valor), o.x, o.y, 24, Fade({110, 235, 130, 255}, alfa));
    } else if (ev.tipo == EV_NIVEL) {
        textoCentro("NÍVEL " + std::to_string(ev.valor) + "!", o.x, o.y - 10, 22, Fade(OURO, alfa));
    }
}

// ---- Barra de golpes ------------------------------------------------------------
// Os 4 golpes do jogador (teclas 1 a 4) e o rolamento, com a recarga enchendo.
void barraDeGolpes(const Heroi& h, float y) {
    const float w = 228, alt = 56, gap = 10, wr = 150;
    float x = 720 - (4 * w + wr + 4 * gap) / 2;
    for (int s = 0; s < 4; s++) {
        Rectangle r{x + s * (w + gap), y, w, alt};
        painel(r, {22, 30, 48, 235}, s < h.numGolpes ? Color{65, 88, 113, 255} : Color{40, 50, 68, 255});
        textoCentro(std::to_string(s + 1), r.x + 14, r.y + 5, 16, APAGADO);
        if (s >= h.numGolpes || h.golpes[s] < 0) continue;
        const Golpe& g = GOLPES[h.golpes[s]];
        iconeDoElemento(g.elemento, r.x + 26, r.y + 10, 2.6f);
        textoQueCabe(g.nome, r.x + 54, r.y + 7, 18, w - 62, TEXTO);
        std::string info = g.poder > 0 ? "poder " + std::to_string(g.poder) : "efeito";
        texto(info, r.x + 54, r.y + 31, 14, APAGADO);
        // Recarga: a parte escura diminui até o golpe voltar.
        float total = Acao::recargaDoGolpe(h.golpes[s]);
        float f = total > 0 ? std::clamp(h.recarga[s] / total, 0.0f, 1.0f) : 0;
        if (f > 0) {
            DrawRectangleRec({r.x + 2, r.y + 2, (r.width - 4) * f, r.height - 4}, {0, 0, 0, 150});
            textoCentro(TextFormat("%.1f", h.recarga[s]), r.x + r.width - 26, r.y + 30, 15, TEXTO);
        }
    }
    Rectangle r{x + 4 * (w + gap), y, wr, alt};
    painel(r, {22, 30, 48, 235}, {65, 88, 113, 255});
    textoCentro("ESPAÇO", r.x + wr / 2, r.y + 6, 14, APAGADO);
    textoCentro("Rolar", r.x + wr / 2, r.y + 26, 20, TEXTO);
    float f = std::clamp(h.rolarCd / ROLAR_RECARGA, 0.0f, 1.0f);
    if (f > 0) DrawRectangleRec({r.x + 2, r.y + 2, (r.width - 4) * f, r.height - 4}, {0, 0, 0, 150});
}

// Desenha um quadro do cooperativo do ponto de vista do jogador "id": mapa
// (com casas de 44 px e a câmera nele), itens, avisos dos monstros, golpes,
// monstros, heróis, a barra de golpes e os 4 cartões de jogador embaixo.
void desenhar(const Mundo& w, int id, Visual& v, bool host) {
    auto& h = w.p[id];
    double agora = GetTime();
    const float topo = 145, fundo = 715;
    Camera cam;
    cam.tile = 44;
    cam.ox = std::clamp(720 - (v.p[id].x + .5f) * cam.tile, 1410 - MAPA_LARGURA * cam.tile, 30.f);
    cam.oy = std::clamp((topo + fundo) / 2 - (v.p[id].y + .5f) * cam.tile,
                        fundo - MAPA_ALTURA * cam.tile, topo + 1);
    float tile = cam.tile, ox = cam.ox, oy = cam.oy;
    bool vis[MAPA_ALTURA][MAPA_LARGURA]{};
    calcularCampoDeVisao(w.mapa, casa(h.x), casa(h.y), 12, vis);
    iniciarQuadro();
    recortar({20, topo, 1400, fundo - topo});
    for (int y = 0; y < MAPA_ALTURA; y++)
        for (int x = 0; x < MAPA_LARGURA; x++) {
            float px = ox + x * tile, py = oy + y * tile;
            if (px + tile < 20 || px > 1420 || py + tile < topo || py > fundo) continue;
            v.visto[y][x] |= vis[y][x];
            if (!v.visto[y][x]) continue;
            TipoCelula t = w.mapa.celulas[y][x];
            Color c;
            switch (t) {
                case PAREDE:
                case TOCHA: c = {48, 50, 68, 255}; break;
                case TUMULO: c = {82, 80, 100, 255}; break;
                case PORTA:
                case PORTAO: c = {125, 88, 51, 255}; break;
                case ESCADA_DESCE:
                case ESCADA_SOBE: c = {97, 133, 120, 255}; break;
                case POCA: c = {40, 96, 144, 255}; break;
                case LAVA: c = {170, 65, 28, 255}; break;
                case TEIA: c = {100, 105, 117, 255}; break;
                default: c = ((x + y) % 2) ? Color{31, 35, 48, 255} : Color{35, 39, 53, 255};
            }
            if (!vis[y][x]) c = ColorBrightness(c, -.55f);
            DrawRectangleRec({px, py, tile - 1, tile - 1}, c);
            if (t == TOCHA && vis[y][x]) DrawCircle((int)(px + 22), (int)(py + 22), 7, OURO);
            if (t == ESCADA_DESCE || t == ESCADA_SOBE)
                textoCentro(t == ESCADA_DESCE ? ">" : "<", px + 22, py + 8, 28, TEXTO);
        }
    for (auto& d : w.itens)
        if (d.ativo && vis[d.y][d.x]) {
            float x = ox + (d.x + .5f) * tile, y = oy + (d.y + .5f) * tile;
            DrawCircleV({x, y}, 8, d.tipo ? OURO : PERIGO);
            textoCentro(d.tipo ? "$" : "+", x, y - 11, 18, FUNDO);
        }
    // Avisos dos monstros: a área do golpe que vem, em vermelho, enchendo até sair.
    for (int i = 0; i < MAX_MONSTROS; i++) {
        auto& e = w.m[i];
        if (!e.vivo || e.golpeAtual < 0 || e.preparando <= 0 || !vis[e.y][e.x]) continue;
        float total = Acao::avisoDoGolpe(e.golpeAtual);
        float f = std::clamp(1 - e.preparando / total, 0.0f, 1.0f);
        Acao::Alcance a = Acao::alcanceDoGolpe(e.golpeAtual);
        float linha = 0;
        if (a.area == Acao::A_LINHA)
            linha = std::min(a.alcance, Acao::distanciaAteParede(w.mapa, e.ax, e.ay, e.adx, e.ady, 8) + .3f);
        if (a.area == Acao::A_PROJETIL)
            linha = std::min(std::min(a.alcance, 6.0f),
                             Acao::distanciaAteParede(w.mapa, e.ax, e.ay, e.adx, e.ady, 8));
        desenharArea(cam, e.golpeAtual, e.ax, e.ay, e.adx, e.ady, e.alvoX, e.alvoY, linha,
                     {235, 70, 60, 255}, f);
    }
    // Golpes recém-usados (e os estouros onde acertaram).
    for (auto& f : v.efeitos)
        if (f.ev.tipo == EV_GOLPE) desenharGolpe(cam, f, agora);
    for (auto& f : v.efeitos)
        desenharAcerto(cam, v, f, agora);
    // Projéteis (os dos monstros com um anel vermelho, para saber de quem é).
    for (int i = 0; i < MAX_PROJETEIS; i++) {
        if (!v.ta[i]) continue;
        auto& t = w.tiros[i];
        Vector2 o = cam.tela(v.t[i].x, v.t[i].y);
        if (t.doMonstro) DrawCircleLinesV(o, 13, {235, 70, 60, 200});
        GolpesNoMapa::desenharProjetil(t.golpe, o, t.dx, t.dy, cam.tile);
    }
    // Monstros (com o elemento ao lado da barra de vida).
    for (int i = 0; i < MAX_MONSTROS; i++) {
        auto& e = w.m[i];
        if (!e.vivo || !vis[e.y][e.x]) continue;
        float x = ox + (v.m[i].x + .5f) * tile, y = oy + (v.m[i].y + .5f) * tile;
        auto& sp = spriteMonstro(e.tipo);
        sprite(sp.data(), x - 19, y - 23, 2.3f, e.atordoado > 0 ? .6f : 1.f);
        iconeDoElemento(e.elemento, x - 35, y - 32, 1.5f);
        barra(x - 20, y - 27, 40, 4, e.hp, e.maxhp, PERIGO);
        if (e.atordoado > 0) textoCentro("zz", x + 18, y - 44, 15, CIANO);
        if (TIPOS_DE_MONSTRO[e.tipo].especial & (CHEFE | MINI_CHEFE))
            textoCentro("CHEFE", x, y - 47, 15, OURO);
    }
    // Heróis: um triângulo mostra para onde olham (e para onde vão os golpes).
    for (int i = 0; i < 4; i++) {
        auto& a = w.p[i];
        if (!a.ativo) continue;
        float x = ox + (v.p[i].x + .5f) * tile, y = oy + (v.p[i].y + .5f) * tile;
        Color corEl = corDoElemento(a.elemento);
        if (a.rolando > 0)   // rastro do rolamento
            for (int k = 1; k <= 3; k++) {
                definirCorDoHeroi(cores[i]);
                sprite(HEROI.data(), x - 19 - a.dirX * k * 14, y - 23 - a.dirY * k * 14, 2.3f, 1,
                       .45f - k * .12f);
            }
        DrawCircleLines((int)x, (int)y + 11, 17, cores[i]);
        if (a.hp > 0) {
            Vector2 ponta = {x + a.dirX * 30, y + 4 + a.dirY * 30};
            Vector2 l1 = {x + a.dirX * 20 - a.dirY * 7, y + 4 + a.dirY * 20 + a.dirX * 7};
            Vector2 l2 = {x + a.dirX * 20 + a.dirY * 7, y + 4 + a.dirY * 20 - a.dirX * 7};
            DrawTriangle(ponta, l1, l2, corEl);
            DrawTriangle(ponta, l2, l1, corEl);
        }
        definirCorDoHeroi(cores[i]);
        float alfa = a.hp ? (a.invul > 0 && std::fmod(agora, .2) < .1 ? .55f : 1.f) : .35f;
        sprite(HEROI.data(), x - 19, y - 23, 2.3f, 1, alfa);
        if (a.escudo > 0) DrawCircleLines((int)x, (int)y, 26, {120, 200, 255, 220});
        if (a.forca > 0) DrawCircleLines((int)x, (int)y, 29, {255, 150, 70, 220});
        textoCentro(a.hp ? "P" + std::to_string(i + 1) : "CAIDO", x, y - 40, 17, cores[i]);
        if (a.hp == 0 && a.revive > 0)
            barra(x - 23, y + 20, 46, 5, (int)(a.revive * 100), 200, CIANO);
    }
    // Números de dano, curas, níveis.
    for (auto& f : v.efeitos)
        if (f.ev.tipo != EV_GOLPE && f.ev.tipo != EV_ROLOU) desenharNumero(cam, f, agora);
    pararDeRecortar();
    // Cabeçalho.
    texto("MASMORRA  |  COOPERATIVO", 30, 20, 30, OURO);
    texto("Andar " + std::to_string(w.andar) + " / " + std::to_string(NUM_ANDARES) + "   |   " +
              (host ? "HOST" : "CLIENTE") + "   |   " + std::to_string(w.n) + "/4 jogadores",
          30, 60, 23, CIANO);
    texto("Monstros: vida +" + std::to_string(escalaVida(w.n) - 100) + "%  |  dano +" +
              std::to_string(escalaDano(w.n) - 100) + "%",
          780, 35, 23, TEXTO);
    // Barra de golpes e cartões dos jogadores.
    barraDeGolpes(h, 724);
    for (int i = 0; i < 4; i++) {
        auto& a = w.p[i];
        float x = 30 + i * 350.f;
        painel({x, 790, 330, 72});
        if (!a.ativo) {
            texto("VAGA LIVRE", x + 12, 814, 19, cores[i]);
            continue;
        }
        iconeDoElemento(a.elemento, x + 10, 797, 2.0f);
        texto("P" + std::to_string(i + 1) + (id == i ? " (VOCE)" : "") + "  NV " +
                  std::to_string(a.nivel) + "  " + NOMES_DOS_ELEMENTOS[a.elemento],
              x + 34, 796, 18, cores[i]);
        barra(x + 12, 820, 306, 12, a.hp, a.maxhp, a.hp ? VIDA : PERIGO);
        texto(std::to_string(a.hp) + "/" + std::to_string(a.maxhp) + "   Pocoes: " +
                  std::to_string(a.pocoes) + "   Ouro: " + std::to_string(a.ouro),
              x + 12, 837, 17, TEXTO);
    }
    textoCentro("WASD: mover e mirar | 1-4: golpes | ESPACO: rolar | Q: pocao | E: reviver (2s) | "
                "R: descer juntos | ESC: sair",
                720, 873, 17, APAGADO);
    if (w.estado) {
        painel({400, 310, 640, 220});
        textoCentro(w.estado == 1 ? "VITORIA DA EQUIPE!" : "A EQUIPE FOI DERROTADA", 720, 355, 35,
                    w.estado == 1 ? OURO : PERIGO);
        textoCentro("ESC para voltar ao menu", 720, 430, 24, TEXTO);
    } else if (!h.hp)
        textoCentro("Caido! Um aliado deve segurar E perto de voce.", 720, 110, 24, PERIGO);
    else if (host && w.n == 1)
        textoCentro("Sala aberta: amigos podem entrar pelo seu IP (porta 27855 TCP).", 720, 108, 23,
                    CIANO);
    else
        textoCentro(
            "Para descer: todos os vivos perto da escada > segurando R. Derrotem os chefes.", 720,
            108, 19, APAGADO);
    terminarQuadro();
}
// ---- Sala de espera (v1.31) ---------------------------------------------------
// Antes de começar: as 4 vagas com quem já entrou (cor, elemento e golpe
// inicial), e o botão PRONTO do host, que só acende com 2 jogadores ou mais.
// Devolve 1 se o host clicou PRONTO, -1 se o jogador quer sair, 0 se nada.
int salaDeEspera(const Mundo& w, int id, bool host, const std::string& nomeDaSala,
                 const std::vector<uint32_t>& ips) {
    double agora = GetTime();
    iniciarQuadro();
    fundoEstrelado();
    textoCentro("SALA DE ESPERA", 720, 58, 44, OURO);
    textoCentro(nomeDaSala, 720, 112, 22, CIANO);
    int n = w.ativos();
    for (int i = 0; i < MAXP; i++) {
        Rectangle r{90 + i * 320.0f, 170, 300, 300};
        auto& a = w.p[i];
        painel(r, a.ativo ? PAINEL2 : PAINEL, a.ativo ? cores[i] : Color{55, 66, 86, 255});
        texto("P" + std::to_string(i + 1), r.x + 16, r.y + 12, 24, cores[i]);
        if (i == 0) texto("HOST", r.x + r.width - 70, r.y + 16, 17, OURO);
        if (i == id) texto("VOCE", r.x + r.width - (i == 0 ? 130 : 70), r.y + 16, 17, CIANO);
        if (!a.ativo) {
            int pontos = (int)(agora * 2 + i) % 4;
            textoCentro("esperando" + std::string(pontos, '.'), r.x + r.width / 2, r.y + 140, 21, APAGADO);
            continue;
        }
        definirCorDoHeroi(cores[i]);
        float pulo = std::sin((float)agora * 3 + i) * 3;
        sprite(HEROI.data(), r.x + r.width / 2 - 48, r.y + 52 + pulo, 6.0f);
        Color corEl = corDoElemento(a.elemento);
        iconeDoElemento(a.elemento, r.x + 22, r.y + 216, 3.0f);
        texto(NOMES_DOS_ELEMENTOS[a.elemento], r.x + 56, r.y + 216, 24, corEl);
        textoQueCabe(std::string("Golpe inicial: ") + GOLPES[golpeInicialDoElemento((Elemento)a.elemento)].nome,
                     r.x + 22, r.y + 256, 16, r.width - 40, TEXTO);
    }
    textoCentro(std::to_string(n) + "/4 jogadores na sala", 720, 498, 24, TEXTO);
    // Como os outros entram.
    std::string comoEntrar = "Os outros entram em MULTIPLAYER > SALAS NA REDE (mesma rede ou Radmin VPN).";
    textoCentro(comoEntrar, 720, 540, 18, APAGADO);
    if (host && !ips.empty()) {
        std::string lista;
        for (size_t k = 0; k < ips.size() && k < 3; k++)
            lista += (k ? "   ou   " : "") + ipParaTexto(ips[k]);
        textoCentro("Se a sala nao aparecer para eles, o IP deste computador: " + lista, 720, 568, 18, APAGADO);
    }
    int r = 0;
    if (host) {
        bool podeComecar = n >= 2;
        Rectangle pronto{520, 620, 400, 66};
        bool sobre = podeComecar && mouseSobre(pronto);
        painel(pronto, sobre ? Color{60, 120, 80, 255} : (podeComecar ? Color{40, 90, 60, 255} : PAINEL),
               podeComecar ? Color{120, 230, 140, 255} : Color{55, 66, 86, 255});
        textoCentro("PRONTO", 720, 637, 30, podeComecar ? Color{180, 255, 190, 255} : APAGADO);
        if (!podeComecar) textoCentro("precisa de pelo menos 2 jogadores", 720, 696, 17, APAGADO);
        else textoCentro("clique (ou Enter) para comecar para todos", 720, 696, 17, APAGADO);
        if (podeComecar && ((sobre && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) || IsKeyPressed(KEY_ENTER) ||
                            IsKeyPressed(KEY_KP_ENTER)))
            r = 1;
    } else {
        int pontos = (int)(agora * 2) % 4;
        textoCentro("Esperando o host clicar em PRONTO" + std::string(pontos, '.'), 720, 640, 26, CIANO);
    }
    if (botao({560, 740, 320, 56}, host ? "FECHAR A SALA" : "SAIR DA SALA")) r = -1;
    terminarQuadro();
    return r;
}
// Caixa de erro com um botão VOLTAR.
void aviso(const std::string& msg) {
    while (!WindowShouldClose()) {
        iniciarQuadro();
        painel({260, 320, 920, 240});
        textoCentro(msg, 720, 370, 25, PERIGO);
        bool sair = botao({530, 455, 380, 55}, "VOLTAR");
        terminarQuadro();
        if (sair || IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_ENTER)) return;
    }
}
// ---- HOST -------------------------------------------------------------------
// O host é o jogador 1 (vaga 0). As vagas 1 a 3 são dos clientes. A cada quadro:
// aceita quem chega, lê os comandos, roda a simulação, manda os snapshots.
void host() {
    Sock listener = ouvir();
    if (listener == invalido) {
        aviso("Nao foi possivel abrir a porta TCP 27855.");
        return;
    }
    static Mundo w;   // grande: fica fora da pilha
    w = Mundo{};
    w.iniciar(sementeDoRelogio(), elementoEscolhido);
    std::array<Canal, 4> canais;
    std::array<double, 4> ultimo{};
    static Visual v;
    v = Visual{};
    double snapshotEm = 0;
    // v1.31: responde a quem procura salas na rede (a lista do menu).
    Sock busca = udpAbrir(PORTA_BUSCA);
    std::string nome = nomeDoComputador();
    std::vector<uint32_t> ips = meusEnderecos();
    while (!WindowShouldClose() && !IsKeyPressed(KEY_ESCAPE)) {
        double agora = GetTime();
        float dt = std::min(GetFrameTime(), .05f);
        {
            std::vector<uint8_t> b;
            uint32_t ipDe = 0;
            int portaDe = 0;
            for (int k = 0; k < 16 && udpReceber(busca, b, ipDe, portaDe); k++)
                if (lerPedidoDeSala(b)) udpEnviar(busca, ipDe, portaDe, respostaDeSala(w, nome));
        }
        for (int i = 1; i < 4; i++) {
            auto& c = canais[i];
            // Vaga livre: tenta aceitar um novo jogador.
            if (!c.vivo()) {
                if (w.p[i].ativo) w.sair(i);
                Sock s = aceitar(listener);
                if (s != invalido) {
                    c.s = s;
                    ultimo[i] = agora;
                }
            }
            if (!c.vivo()) continue;
            c.bomba();
            std::vector<uint8_t> b;
            while (c.receber(b)) {
                Entrada e;
                if (!lerComando(b, e)) {
                    c.limpar();
                    break;
                }
                if (!w.p[i].ativo) {
                    if (w.estado) {
                        c.limpar();
                        break;
                    }
                    w.entrar(i, e.elemento);
                }
                w.p[i].entrada = e;
                ultimo[i] = agora;
            }
            // Sem comandos há 0,4 s: o herói para. Há 5 s: sai da sala.
            if (agora - ultimo[i] > .4 && w.p[i].ativo) w.p[i].entrada = {};
            if (agora - ultimo[i] > 5) c.limpar();
            if (!c.vivo() && w.p[i].ativo) w.sair(i);
        }
        // Recusa conexoes acima do limite, sem deixar o cliente pendurado.
        if (canais[1].vivo() && canais[2].vivo() && canais[3].vivo()) {
            Sock extra = aceitar(listener);
            if (extra != invalido) fechar(extra);
        }
        // Sala de espera: ninguém se mexe até o host clicar PRONTO.
        int escolha = 0;
        if (w.comecou) {
            w.p[0].entrada = entrada();
            w.atualizar(dt);
        }
        if (agora >= snapshotEm) {
            snapshotEm = agora + .05;
            for (int i = 1; i < 4; i++)
                if (canais[i].vivo() && w.p[i].ativo) canais[i].enviar(snapshot(w, i));
        }
        if (w.comecou) {
            v.atualizar(w, 0, true, dt);
            desenhar(w, 0, v, true);
        } else {
            escolha = salaDeEspera(w, 0, true, "Sala de " + nome, ips);
            if (escolha < 0) break;
            if (escolha > 0) w.comecar();
        }
    }
    fechar(busca);
    fechar(listener);
}
// ---- CLIENTE ----------------------------------------------------------------
// Conecta, manda as teclas e desenha o que o host mandar. Não simula nada:
// tudo que aparece na tela veio do host.
void cliente(const std::string& ip, const std::string& nomeDaSala) {
    uint32_t numero = 0;
    if (!textoParaIp(ip, numero)) {
        aviso("IP incompleto: use 4 numeros separados por ponto (ex.: 26.117.96.64).");
        return;
    }
    Canal c;
    bool pronto = false;
    c.s = conectar(ip, pronto);
    if (!c.vivo()) {
        aviso("IP invalido ou conexao indisponivel.");
        return;
    }
    static Mundo w;   // grande: fica fora da pilha
    w = Mundo{};
    static Visual v;
    v = Visual{};
    int id = -1;
    double inicio = GetTime(), ultimo = inicio, envio = 0;
    std::string erro;
    while (!WindowShouldClose() && !IsKeyPressed(KEY_ESCAPE)) {
        double agora = GetTime();
        if (!pronto) {
            int r = conectado(c.s);
            if (r < 0) {
                erro = "Nao foi possivel conectar ao host.";
                break;
            }
            pronto = r == 1;
        }
        if (pronto) {
            if (agora >= envio) {
                envio = agora + .033;
                c.enviar(comando(entrada()));
            }
            if (!c.bomba()) {
                erro = "Host desconectado ou sala cheia.";
                break;
            }
            std::vector<uint8_t> b;
            while (c.receber(b)) {
                if (!lerSnapshot(b, w, id)) {
                    erro = "Versao ou dados da sala incompativeis.";
                    break;
                }
                ultimo = agora;
            }
            if (!erro.empty() || !c.vivo()) break;
        }
        if (agora - ultimo > 6) {
            erro = "Tempo de conexao esgotado. Confira IP e firewall.";
            break;
        }
        if (id >= 0 && !w.comecou) {
            if (salaDeEspera(w, id, false, nomeDaSala, {}) < 0) break;
        } else if (id >= 0) {
            v.atualizar(w, id, false, std::min(GetFrameTime(), .05f));
            desenhar(w, id, v, false);
        } else {
            iniciarQuadro();
            textoCentro("Conectando a " + ip + " ...", 720, 420, 32, CIANO);
            textoCentro("ESC para cancelar", 720, 470, 22, APAGADO);
            terminarQuadro();
        }
    }
    if (!erro.empty() && !WindowShouldClose()) aviso(erro);
}
} // namespace

// ---- Menu da sala ---------------------------------------------------------------
// O elemento do herói, CRIAR SALA, a lista das salas achadas na rede (v1.31:
// clique para entrar) e, de reserva, o IP digitado. Enquanto o menu está
// aberto, o jogo pergunta pela rede a cada 1,5 s quem tem sala aberta.
void mostrarMultiplayer() {
    CoopRede::Sistema rede;
    if (!rede.ok) {
        aviso("Falha ao iniciar a rede.");
        return;
    }
    int dificuldade = nivelDaDificuldade();
    static std::string ip;   // o último IP digitado (vale até fechar o jogo)
    bool editar = false;
    std::vector<InfoDaSala> salas;
    Sock busca = udpAbrir(0);
    double perguntarEm = 0;
    while (!WindowShouldClose()) {
        double agora = GetTime();
        // Pergunta pela rede e junta as respostas (some quem parou de responder).
        if (agora >= perguntarEm) {
            perguntarEm = agora + 1.5;
            for (uint32_t destino : enderecosDaBusca())
                udpEnviar(busca, destino, PORTA_BUSCA, pedidoDeSala());
        }
        {
            std::vector<uint8_t> b;
            uint32_t ipDe = 0;
            int portaDe = 0;
            InfoDaSala s;
            for (int k = 0; k < 32 && udpReceber(busca, b, ipDe, portaDe); k++) {
                if (!lerRespostaDeSala(b, s)) continue;
                s.ip = ipDe;
                s.vistaEm = agora;
                // A mesma sala pode responder por mais de uma rede (ex.: 127.0.0.1
                // e o IP do Radmin): fica uma linha por computador, preferindo o
                // IP que não é o 127.0.0.1.
                bool achou = false;
                for (auto& x : salas)
                    if (x.nome == s.nome) {
                        achou = true;
                        uint32_t ipAntigo = x.ip;
                        x = s;
                        if ((s.ip >> 24) == 127 && (ipAntigo >> 24) != 127) x.ip = ipAntigo;
                    }
                if (!achou) salas.push_back(s);
            }
            salas.erase(std::remove_if(salas.begin(), salas.end(),
                                       [&](const InfoDaSala& x) { return agora - x.vistaEm > 4.5; }),
                        salas.end());
        }
        iniciarQuadro();
        fundoEstrelado();
        textoCentro("MASMORRA COOPERATIVA", 720, 62, 46, OURO);
        painel({325, 135, 790, 700});
        textoCentro("Ate 4 jogadores | mesma rede (casa ou Radmin VPN)", 720, 158, 24, CIANO);
        // Elemento: < ícone Nome > e o golpe inicial.
        textoCentro("Seu elemento", 720, 196, 18, APAGADO);
        Rectangle esq{420, 220, 56, 64}, dir{964, 220, 56, 64};
        bool clicouEsq = botao(esq, "<"), clicouDir = botao(dir, ">");
        Color corEl = corDoElemento(elementoEscolhido);
        painel({486, 220, 468, 64}, PAINEL2, corEl);
        iconeDoElemento(elementoEscolhido, 506, 230, 5.0f);
        texto(NOMES_DOS_ELEMENTOS[elementoEscolhido], 570, 226, 28, corEl);
        texto(std::string("Golpe inicial: ") +
                  GOLPES[golpeInicialDoElemento((Elemento)elementoEscolhido)].nome,
              570, 258, 17, TEXTO);
        if (clicouEsq || (!editar && IsKeyPressed(KEY_LEFT)))
            elementoEscolhido = (elementoEscolhido + NUM_ELEMENTOS - 1) % NUM_ELEMENTOS;
        if (clicouDir || (!editar && IsKeyPressed(KEY_RIGHT)))
            elementoEscolhido = (elementoEscolhido + 1) % NUM_ELEMENTOS;
        bool criar = botao({500, 306, 440, 58}, "CRIAR SALA (HOST)");
        // Salas achadas na rede: clique para entrar.
        DrawLineEx({365, 386}, {1075, 386}, 1.6f, {74, 93, 113, 180});
        texto("SALAS NA REDE", 365, 400, 16, OURO);
        std::string entrarEm, nomeDaSala;
        const int MAX_LINHAS = 4;
        for (int i = 0; i < (int)salas.size() && i < MAX_LINHAS; i++) {
            auto& s = salas[i];
            Rectangle r{365, 426.0f + i * 56, 710, 50};
            bool sobre = mouseSobre(r) && s.versaoCerta;
            painel(r, sobre ? PAINEL2 : PAINEL, sobre ? CIANO : Color{65, 88, 113, 255});
            iconeDoElemento(s.elemento, r.x + 14, r.y + 11, 3.0f);
            texto("Sala de " + s.nome, r.x + 52, r.y + 6, 21, s.versaoCerta ? TEXTO : APAGADO);
            std::string detalhe = s.versaoCerta
                                      ? std::to_string(s.jogadores) + "/4 jogadores  |  " +
                                            (s.comecou ? "em andamento, andar " + std::to_string(s.andar)
                                                       : std::string("na sala de espera")) +
                                            "  |  " + ipParaTexto(s.ip)
                                      : std::string("versao diferente do jogo: atualize os dois para a mesma");
            texto(detalhe, r.x + 52, r.y + 29, 15, s.versaoCerta ? APAGADO : PERIGO);
            if (s.versaoCerta && s.jogadores < MAXP)
                texto("ENTRAR >", r.x + r.width - 104, r.y + 15, 19, sobre ? CIANO : OURO);
            else if (s.versaoCerta)
                texto("CHEIA", r.x + r.width - 80, r.y + 15, 19, PERIGO);
            if (sobre && s.jogadores < MAXP && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                entrarEm = ipParaTexto(s.ip);
                nomeDaSala = "Sala de " + s.nome;
            }
        }
        if (salas.empty()) {
            int pontos = (int)(agora * 2) % 4;
            textoCentro("Procurando salas" + std::string(pontos, '.'), 720, 448, 21, TEXTO);
            textoCentro("Quem vai jogar precisa estar na mesma rede (Wi-Fi da casa ou rede do Radmin VPN).",
                        720, 480, 16, APAGADO);
        }
        // Reserva: entrar digitando o IP.
        DrawLineEx({365, 662}, {1075, 662}, 1.6f, {74, 93, 113, 180});
        texto("Nao achou a sala? Digite o IP de quem criou:", 365, 674, 16, APAGADO);
        Rectangle campo{365, 698, 470, 50};
        painel(campo, PAINEL2, editar ? CIANO : APAGADO);
        textoCentro(ip.empty() && !editar ? "ex.: 26.117.96.64" : ip + (editar && std::fmod(agora, 1.0) < .5 ? "|" : ""),
                    campo.x + campo.width / 2, campo.y + 11, 25, ip.empty() && !editar ? APAGADO : TEXTO);
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) editar = mouseSobre(campo);
        bool entrar = botao({850, 698, 225, 50}, "ENTRAR");
        bool voltar = botao({560, 768, 320, 52}, "VOLTAR");
        terminarQuadro();
        if (voltar || (IsKeyPressed(KEY_ESCAPE) && !editar)) break;
        if (IsKeyPressed(KEY_ESCAPE)) editar = false;
        if (editar) {
            // Vírgula (o ponto do teclado numérico no ABNT2) vira ponto.
            int ch;
            while ((ch = GetCharPressed()) > 0) {
                if (ch == ',') ch = '.';
                if (((ch >= '0' && ch <= '9') || ch == '.') && ip.size() < 15) ip += (char)ch;
            }
            bool ctrl = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
            if (ctrl && IsKeyPressed(KEY_A)) ip.clear();
            if (ctrl && IsKeyPressed(KEY_V)) {   // colar (do Radmin: "Copiar endereço IP")
                const char* colado = GetClipboardText();
                std::string limpo;
                for (const char* c = colado ? colado : ""; *c && limpo.size() < 15; c++)
                    if ((*c >= '0' && *c <= '9') || *c == '.' || *c == ',') limpo += (*c == ',') ? '.' : *c;
                if (!limpo.empty()) ip = limpo;
            }
            if ((IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) && !ip.empty()) ip.pop_back();
            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) entrar = true;
        } else
            while (GetCharPressed() > 0) {}
        if (criar)
            host();
        else if (!entrarEm.empty())
            cliente(entrarEm, nomeDaSala);
        else if (entrar)
            cliente(ip, "Sala em " + ip);
        if (criar || !entrarEm.empty() || entrar) {
            salas.clear();
            perguntarEm = 0;
        }
        definirDificuldade(dificuldade);
    }
    fechar(busca);
    // O coop pinta o herói com a cor de cada jogador; o menu principal volta
    // a mostrar o herói com a cor padrão.
    definirCorDoHeroi({95, 170, 202, 255});
}
