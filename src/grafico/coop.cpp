// =============================================================================
// MODO COOPERATIVO PELA REDE (v1.28): telas, host e cliente
// =============================================================================
// mostrarMultiplayer() abre o menu da sala. Dali:
//   host()    -> cria o Mundo, aceita até 3 jogadores, roda a simulação e
//                manda o mundo para todos ~20x por segundo;
//   cliente() -> conecta no IP, manda as teclas ~30x por segundo e desenha o
//                mundo que recebe (suavizando o movimento entre as mensagens).
// As regras ficam em coop_mundo.h; os sockets, em coop_rede.h/.cpp.
// =============================================================================
#include "coop_mundo.h"
#include "visual.h"
#include "sprites.h"
#include "extra_sprites.h"
#include "monstros_sprites.h"
#include "chefes_sprites.h"
#include "salas_sprites.h"
#include "dificuldade.h"
#include "aleatorio.h"
#include "efeitos.h"
#include <array>
#include <string>
using namespace Ui;
namespace {
using namespace Coop;
using namespace CoopRede;
// Cor de cada jogador (P1 azul, P2 laranja, P3 verde, P4 lilás).
const Color cores[4] = {
    {91, 198, 255, 255}, {255, 159, 92, 255}, {121, 231, 136, 255}, {212, 151, 255, 255}};
// O desenho 16x16 de cada espécie, pelo símbolo dela.
const Sprite& spriteMonstro(int i) {
    switch (TIPOS_DE_MONSTRO[i].simbolo) {
        case 'r':
            return RATO;
        case 'k':
            return KOBOLD;
        case 'j':
            return CHACAL;
        case 'm':
            return MACACO;
        case 't':
            return SAPO;
        case 'v':
            return MORCEGO;
        case 'O':
            return OGRO;
        case 'N':
            return NAGA;
        case 'S':
            return SENHOR;
        case 'M':
            return MIMICO;
        case 'G':
            return GNOMO;
        case 'W':
            return SOMBRA;
        case 'a':
            return ARANHA;
        case 'f':
            return FUNGO;
        case 'e':
            return ESQUELETO;
        case 's':
            return SALAMANDRA;
        case 'R':
            return REI_GOBLIN;
        case 'A':
            return RAINHA_ARANHA;
        case 'n':
            return NECROMANTE;
        case 'L':
            return GOLEM_PEDRA;
        default:
            return GOBLIN;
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
    if (!IsWindowFocused()) return {};
    auto down = [](int k) {
        return IsKeyDown(k);
    };
    return {(int)(down(KEY_D) || down(KEY_RIGHT)) - (int)(down(KEY_A) || down(KEY_LEFT)),
            (int)(down(KEY_S) || down(KEY_DOWN)) - (int)(down(KEY_W) || down(KEY_UP)),
            (down(KEY_SPACE) || down(KEY_LEFT_CONTROL) ? 1 : 0) | (down(KEY_Q) ? 2 : 0) |
                (down(KEY_E) ? 4 : 0) | (down(KEY_R) ? 8 : 0)};
}
// O que o jogador VÊ: posições suavizadas (o desenho persegue a posição real,
// em vez de pular a cada mensagem da rede) e as casas já descobertas.
struct Visual {
    std::array<Vector2, 4> p{};
    std::array<Vector2, MAX_MONSTROS> m{};
    std::array<bool, 4> pa{};
    std::array<bool, MAX_MONSTROS> ma{};
    int andar = 0;
    bool visto[MAPA_ALTURA][MAPA_LARGURA]{};
    void atualizar(const Mundo& w, int id, bool host, float dt) {
        bool novo = andar != w.andar;
        if (novo) {
            andar = w.andar;
            for (auto& l : visto)
                for (auto& x : l)
                    x = false;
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
    }
};
// Desenha um quadro do cooperativo do ponto de vista do jogador "id": mapa
// (com casas de 44 px e a câmera nele), itens, monstros, heróis, os 4 cartões
// de jogador embaixo e os avisos.
void desenhar(const Mundo& w, int id, Visual& v, bool host) {
    auto& h = w.p[id];
    float tile = 44;
    float ox = std::clamp(720 - (v.p[id].x + .5f) * tile, 1410 - MAPA_LARGURA * tile, 30.f),
          oy = std::clamp(455 - (v.p[id].y + .5f) * tile, 760 - MAPA_ALTURA * tile, 146.f);
    bool vis[MAPA_ALTURA][MAPA_LARGURA]{};
    calcularCampoDeVisao(w.mapa, casa(h.x), casa(h.y), 12, vis);
    iniciarQuadro();
    recortar({20, 145, 1400, 615});
    for (int y = 0; y < MAPA_ALTURA; y++)
        for (int x = 0; x < MAPA_LARGURA; x++) {
            float px = ox + x * tile, py = oy + y * tile;
            if (px + tile < 20 || px > 1420 || py + tile < 145 || py > 760) continue;
            v.visto[y][x] |= vis[y][x];
            if (!v.visto[y][x]) continue;
            TipoCelula t = w.mapa.celulas[y][x];
            Color c;
            switch (t) {
                case PAREDE:
                case TOCHA:
                    c = {48, 50, 68, 255};
                    break;
                case TUMULO:
                    c = {82, 80, 100, 255};
                    break;
                case PORTA:
                case PORTAO:
                    c = {125, 88, 51, 255};
                    break;
                case ESCADA_DESCE:
                case ESCADA_SOBE:
                    c = {97, 133, 120, 255};
                    break;
                case POCA:
                    c = {40, 96, 144, 255};
                    break;
                case LAVA:
                    c = {170, 65, 28, 255};
                    break;
                case TEIA:
                    c = {100, 105, 117, 255};
                    break;
                default:
                    c = ((x + y) % 2) ? Color{31, 35, 48, 255} : Color{35, 39, 53, 255};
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
    for (int i = 0; i < MAX_MONSTROS; i++) {
        auto& e = w.m[i];
        if (!e.vivo || !vis[e.y][e.x]) continue;
        float x = ox + (v.m[i].x + .5f) * tile, y = oy + (v.m[i].y + .5f) * tile;
        auto& sp = spriteMonstro(e.tipo);
        sprite(sp.data(), x - 19, y - 23, 2.3f);
        barra(x - 20, y - 27, 40, 4, e.hp, e.maxhp, PERIGO);
        if (TIPOS_DE_MONSTRO[e.tipo].especial & (CHEFE | MINI_CHEFE))
            textoCentro("CHEFE", x, y - 47, 15, OURO);
    }
    for (int i = 0; i < 4; i++) {
        auto& a = w.p[i];
        if (!a.ativo) continue;
        float x = ox + (v.p[i].x + .5f) * tile, y = oy + (v.p[i].y + .5f) * tile;
        DrawCircleLines((int)x, (int)y + 11, 17, cores[i]);
        definirCorDoHeroi(cores[i]);
        sprite(HEROI.data(), x - 19, y - 23, 2.3f, 1, a.hp ? 1.f : .35f);
        textoCentro(a.hp ? "P" + std::to_string(i + 1) : "CAIDO", x, y - 40, 17, cores[i]);
        if (a.hp == 0 && a.revive > 0)
            barra(x - 23, y + 20, 46, 5, (int)(a.revive * 100), 200, CIANO);
        if (a.recarga > .35f && a.hp > 0) DrawCircleLines((int)x, (int)y, 32, Fade(cores[i], .5f));
    }
    pararDeRecortar();
    texto("MASMORRA  |  COOPERATIVO", 30, 20, 30, OURO);
    texto("Andar " + std::to_string(w.andar) + " / " + std::to_string(NUM_ANDARES) + "   |   " +
              (host ? "HOST" : "CLIENTE") + "   |   " + std::to_string(w.n) + "/4 jogadores",
          30, 60, 23, CIANO);
    texto("Monstros: vida +" + std::to_string(escalaVida(w.n) - 100) + "%  |  dano +" +
              std::to_string(escalaDano(w.n) - 100) + "%",
          780, 35, 23, TEXTO);
    for (int i = 0; i < 4; i++) {
        auto& a = w.p[i];
        float x = 30 + i * 350.f;
        painel({x, 775, 330, 88});
        texto(a.ativo ? "P" + std::to_string(i + 1) + (id == i ? " (VOCE)" : "") + "  NV " +
                            std::to_string(a.nivel)
                      : "VAGA LIVRE",
              x + 10, 783, 20, cores[i]);
        if (a.ativo) {
            barra(x + 12, 811, 306, 14, a.hp, a.maxhp, a.hp ? VIDA : PERIGO);
            texto(std::to_string(a.hp) + "/" + std::to_string(a.maxhp) + "  Pocoes: " +
                      std::to_string(a.pocoes) + "   Ouro: " + std::to_string(a.ouro),
                  x + 12, 829, 19, TEXTO);
        }
    }
    textoCentro(
        "WASD: mover | ESPACO: atacar | Q: pocao | E: reviver (2s) | R: descer juntos | ESC: sair",
        720, 870, 19, APAGADO);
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
    Mundo w;
    w.iniciar(sementeDoRelogio());
    std::array<Canal, 4> canais;
    std::array<double, 4> ultimo{};
    Visual v;
    double snapshotEm = 0;
    while (!WindowShouldClose() && !IsKeyPressed(KEY_ESCAPE)) {
        double agora = GetTime();
        float dt = std::min(GetFrameTime(), .05f);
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
                    w.entrar(i);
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
        w.p[0].entrada = entrada();
        w.atualizar(dt);
        if (agora >= snapshotEm) {
            snapshotEm = agora + .05;
            for (int i = 1; i < 4; i++)
                if (canais[i].vivo() && w.p[i].ativo) canais[i].enviar(snapshot(w, i));
        }
        v.atualizar(w, 0, true, dt);
        desenhar(w, 0, v, true);
    }
    fechar(listener);
}
// ---- CLIENTE ----------------------------------------------------------------
// Conecta, manda as teclas e desenha o que o host mandar. Não simula nada:
// tudo que aparece na tela veio do host.
void cliente(const std::string& ip) {
    Canal c;
    bool pronto = false;
    c.s = conectar(ip, pronto);
    if (!c.vivo()) {
        aviso("IP invalido ou conexao indisponivel.");
        return;
    }
    Mundo w;
    Visual v;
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
        if (id >= 0) {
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

// Menu da sala: criar (host), digitar o IP e entrar, ou voltar.
void mostrarMultiplayer() {
    CoopRede::Sistema rede;
    if (!rede.ok) {
        aviso("Falha ao iniciar a rede.");
        return;
    }
    int dificuldade = nivelDaDificuldade();
    std::string ip = "127.0.0.1";
    bool editar = false;
    while (!WindowShouldClose()) {
        iniciarQuadro();
        fundoEstrelado();
        textoCentro("MASMORRA COOPERATIVA", 720, 110, 46, OURO);
        painel({325, 225, 790, 510});
        textoCentro("Ate 4 jogadores | Rede local / IP", 720, 255, 28, CIANO);
        bool criar = botao({500, 320, 440, 60}, "CRIAR SALA (HOST)");
        textoCentro("IP do computador que criou a sala:", 720, 412, 23, TEXTO);
        Rectangle campo{500, 450, 440, 56};
        painel(campo, PAINEL2, editar ? CIANO : APAGADO);
        textoCentro(ip, 720, 463, 27, TEXTO);
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) editar = mouseSobre(campo);
        bool entrar = botao({500, 535, 440, 60}, "ENTRAR NA SALA");
        bool voltar = botao({500, 635, 440, 60}, "VOLTAR");
        terminarQuadro();
        if (voltar || IsKeyPressed(KEY_ESCAPE)) break;
        if (editar) {
            int ch;
            while ((ch = GetCharPressed()) > 0)
                if (((ch >= '0' && ch <= '9') || ch == '.') && ip.size() < 15) ip += (char)ch;
            if (IsKeyDown(KEY_LEFT_CONTROL) && IsKeyPressed(KEY_A)) ip.clear();
            if (IsKeyPressed(KEY_BACKSPACE) && !ip.empty()) ip.pop_back();
            if (IsKeyPressed(KEY_ENTER)) entrar = true;
        } else
            while (GetCharPressed() > 0) {}
        if (criar)
            host();
        else if (entrar)
            cliente(ip);
        definirDificuldade(dificuldade);
    }
    // O coop pinta o herói com a cor de cada jogador; o menu principal volta
    // a mostrar o herói com a cor padrão.
    definirCorDoHeroi({95, 170, 202, 255});
}
