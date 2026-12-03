// main.cpp
// -----------------------------------------------------------------------------
// Masmorra — roguelike inspirado no Brogue (versão gráfica, raylib).
// Trabalho de Algoritmos e Programação II — UNIVALI.
//
// Menu principal -> criação do personagem -> partida em tempo real:
//   1. desenha a tela
//   2. lê as teclas a cada quadro, inclusive as que estão seguradas
//   3. move o herói e faz o tempo do mapa andar (os monstros se mexem)
// -----------------------------------------------------------------------------
#include "conquistas.h"
#include "terminal.h"
#include "tela.h"
#include "jogo.h"
#include "aleatorio.h"
#include "menu_principal.h"
#include "pontuacao.h"
#include "som.h"
#include "salvar.h"
#include "opcoes.h"
#include "bestiario.h"
#include "visual.h"
#include "tema.h"
#include "salas.h"
#include "combate.h"
#include "caminhada.h"
#include "multi.h"
#include "rede_multi.h"
#include "itens.h"
#include "loja.h"
#include "raylib.h"
#include <algorithm>
#include <cmath>

#include <cstdint>
#include <cstdlib>
#include <string>

// Espera até a janela ter pelo menos 80 x 24. Devolve false se o jogador
// preferir sair. É chamada antes de cada desenho, então também funciona se
// a janela for diminuída no meio da partida.
static bool garantirTamanhoDaJanela() {
    int colunas, linhas;
    while (tamanhoDoTerminal(colunas, linhas) &&
           (colunas < TELA_COLUNAS || linhas < TELA_LINHAS)) {
        desenharAviso(
            "Janela pequena: " + std::to_string(colunas) + " x " + std::to_string(linhas)
                + ". O jogo precisa de pelo menos 80 x 24.",
            "Aumente a janela (ou aperte Q para sair).");
        // Volta sozinho quando a janela for aumentada (TECLA_REDIMENSIONOU).
        if (lerTecla() == 'Q') return false;
    }
    return true;
}

// Lê a semente da linha de comando (ex.: "masmorra 1234").
// Sem número, sorteia uma semente pelo relógio.
static uint32_t lerSemente(int argc, char* argv[]) {
    if (argc >= 2) {
        char* fim = nullptr;
        unsigned long valor = std::strtoul(argv[1], &fim, 10);
        if (fim != argv[1] && *fim == '\0') return (uint32_t)valor;
    }
    return sementeDoRelogio();
}

namespace {
bool direcaoDaTecla(int tecla, int& dx, int& dy) {
    dx = dy = 0;
    switch (tecla) {
        // v1.33: os números de cima não andam mais (1 a 4 escolhem o golpe);
        // o teclado numérico chega como as setas e continua andando.
        case TECLA_CIMA: case 'w': dy=-1; break;
        case TECLA_BAIXO: case 's': dy=1; break;
        case TECLA_ESQUERDA: case 'a': dx=-1; break;
        case TECLA_DIREITA: case 'd': dx=1; break;
        case TECLA_HOME: dx=-1; dy=-1; break;
        case TECLA_PAGE_UP: dx=1; dy=-1; break;
        case TECLA_END: dx=-1; dy=1; break;
        case TECLA_PAGE_DOWN: dx=1; dy=1; break;
        default: return false;
    }
    return true;
}
// As teclas de andar seguradas agora (WASD, setas e o teclado numérico).
void direcaoSegurada(int& dx,int& dy) {
    auto apertada=[](int k){ return IsKeyDown(k) || IsKeyPressed(k); };
    bool cima=apertada(KEY_W)||apertada(KEY_UP)||apertada(KEY_KP_8)||apertada(KEY_HOME)||apertada(KEY_PAGE_UP)||apertada(KEY_KP_7)||apertada(KEY_KP_9);
    bool baixo=apertada(KEY_S)||apertada(KEY_DOWN)||apertada(KEY_KP_2)||apertada(KEY_END)||apertada(KEY_PAGE_DOWN)||apertada(KEY_KP_1)||apertada(KEY_KP_3);
    bool esq=apertada(KEY_A)||apertada(KEY_LEFT)||apertada(KEY_KP_4)||apertada(KEY_HOME)||apertada(KEY_END)||apertada(KEY_KP_7)||apertada(KEY_KP_1);
    bool dir=apertada(KEY_D)||apertada(KEY_RIGHT)||apertada(KEY_KP_6)||apertada(KEY_PAGE_UP)||apertada(KEY_PAGE_DOWN)||apertada(KEY_KP_9)||apertada(KEY_KP_3);
    dx=(int)dir-(int)esq; dy=(int)baixo-(int)cima;
}
}

bool mostrarMultiplayer(Jogo& jogo);   // multiplayer.cpp (v1.36): true = fechar o jogo
Vector2 mouseNoMapa();   // tela_grafica.cpp (v1.33)
// tela_grafica.cpp (v1.36): o painel de escolha do NPC e o que está perto do herói.
int respostaDoPainel(int tecla);
int npcDoPainel();
int especialPertoDoHeroi(const Jogo& jogo);
int colegaCaidoPerto(const Jogo& jogo);

namespace {
// ---- v1.36: as telas do herói no multiplayer (não param o jogo) ----
// No anfitrião, a ação vale na hora; no convidado, vai para o anfitrião.
using RedeMulti::Acao;

// O convidado espera a próxima foto do mundo (para a tela mostrar o que mudou).
void esperarFoto() {
    if (!RedeMulti::convidado()) return;
    int antes = RedeMulti::fotosRecebidas();
    long long inicio = relogioMs();
    while (RedeMulti::fotosRecebidas() == antes && relogioMs() - inicio < 400 && RedeMulti::situacao() > 0) {
        esperarMs(5);
        RedeMulti::quadro();
    }
}
void mochilaDoMultiplayer(Jogo& jogo) {
    const Jogador& j = jogo.jogador;
    std::vector<int> tipos;
    for (int i = 0; i < NUM_TIPOS_DE_ITEM; i++) if (j.mochila[i] > 0) tipos.push_back(i);
    static int cursor = 0;
    RedeMulti::estadoLocal({});
    const auto escolha = escolherNaMochila(jogo, tipos, cursor);
    switch (escolha.tipo) {
        case EscolhaMochila::USAR: RedeMulti::acao(jogo, {RedeMulti::A_USAR_ITEM, escolha.a}); break;
        case EscolhaMochila::LARGAR: RedeMulti::acao(jogo, {RedeMulti::A_LARGAR_ITEM, escolha.a}); break;
        case EscolhaMochila::TROCAR: RedeMulti::acao(jogo, {RedeMulti::A_TROCAR_GOLPES, escolha.a, escolha.b, escolha.esperado}); break;
        case EscolhaMochila::ESQUECER: RedeMulti::acao(jogo, {RedeMulti::A_ESQUECER_GOLPE, escolha.a, 0, escolha.esperado}); break;
        default: return;
    }
    esperarFoto();
}
void fichaDoMultiplayer(Jogo& jogo) {
    int cursor = 0;
    while (true) {
        int escolha = escolherNaFicha(jogo, cursor);
        if (escolha < 0) return;
        if (jogo.jogador.pontosLivres <= 0) {
            adicionarMensagem(jogo, "Você não tem pontos para distribuir. Suba de nível para ganhar mais.");
            return;
        }
        RedeMulti::acao(jogo, {RedeMulti::A_PONTO, escolha, 0, 0});
        esperarFoto();
    }
}
void golpesNovosDoMultiplayer(Jogo& jogo) {
    const auto& novos = Multi::sessao().p[Multi::local()].golpesNovos;
    if (novos.empty()) {
        adicionarMensagem(jogo, "Nenhum golpe novo esperando. (Eles aparecem ao subir de nível ou ao ler um pergaminho.)");
        return;
    }
    Multi::Participante::GolpeNovo g = novos.front();
    int lugar = escolherGolpeParaEsquecer(jogo, g.golpe, g.pergaminho < 0);
    RedeMulti::acao(jogo, {RedeMulti::A_GOLPE_NOVO, g.golpe, lugar, 0});
    esperarFoto();
}
// A loja do Garro no convidado: as compras vão para o anfitrião.
void lojaDoConvidado(Jogo& jogo, int npc) {
    const Andar& a = andarAtual(jogo);
    if (npc < 0 || npc >= a.numNpcs) return;
    Balcao balcao;
    balcao.comprar = [&](int tipo) { RedeMulti::acao(jogo, {RedeMulti::A_COMPRAR, npc, tipo, 0}); esperarFoto(); return true; };
    balcao.vender = [&](int tipo) { RedeMulti::acao(jogo, {RedeMulti::A_VENDER, npc, tipo, 0}); esperarFoto(); return true; };
    abrirLoja(jogo, andarAtual(jogo).npcs[npc], balcao);
}
}

// Uma partida: solo, ou o multiplayer (anfitrião ou convidado). Devolve true
// se o jogador quer fechar o jogo.
bool jogarPartida(Jogo& jogo) {
    const bool rede = RedeMulti::papel() != RedeMulti::SOLO;
    const bool convidado = RedeMulti::convidado();
    bool sair = false;
    if (!convidado) definirPartidaEmAndamento(&jogo);   // se a janela fechar, ela é salva (no multiplayer, a do anfitrião)
    CaminhadaLivre caminhada;
    bool eSegurado = false;   // multiplayer: o E que levanta um colega (ou aceita o altar) ainda está apertado
    caminhada.reiniciar(jogo);
    if (!convidado) Combate::reiniciar(jogo);   // v1.33: recargas e efeitos não vão no save
    bool cliqueNoMapa = false;  // o botão esquerdo foi apertado no mapa (não num botão)
    long long ultimoInstante = relogioMs();

    while (jogo.rodando) {
        if (!garantirTamanhoDaJanela()) { sair = true; break; }
        // (Se a partida já acabou, a tela do fim fica: o anfitrião só fechou a sala.)
        if (convidado && RedeMulti::situacao() < 0 && !jogo.morto && !jogo.venceu) {
            std::string erro = RedeMulti::erroDaConexao();
            desenharAviso(erro.empty() ? "A conexão com o anfitrião caiu." : erro, "Aperte qualquer tecla para voltar ao menu.");
            lerTecla();
            break;
        }
        if (!convidado) caminhada.sincronizar(jogo);
        desenharJogo(jogo);   // (no multiplayer, a rede e o mundo andam aqui dentro)

        // Fim da partida (vitória ou derrota): pontuação e ranking.
        if (jogo.morto || jogo.venceu) {
            registrarNoRanking(jogo);
            desenharMorte(jogo);
            int tecla = lerTecla();
            if (!rede && (tecla == 'n' || tecla == 'N')) {
                if (!novaPartida(jogo, sementeDoRelogio())) jogo.rodando = false;
                Combate::reiniciar(jogo);
            } else if (tecla == 'q' || tecla == 'Q' || tecla == TECLA_ESC || (rede && (tecla == 'n' || tecla == 'N'))) {
                jogo.rodando = false; // voltar ao menu grafico
            }
            caminhada.reiniciar(jogo);
            ultimoInstante = relogioMs();
            continue;
        }

        // Se uma tecla abrir uma tela modal, não repetir o comando anterior.
        if (convidado) RedeMulti::estadoLocal({});
        int tecla = lerComandoDoMapa();
        long long agora = relogioMs();
        int ms = (int)std::clamp(agora-ultimoInstante,0LL,250LL);
        if (rede) {
            // O painel de escolha de um NPC (Tobias): os números escolhem.
            int npc = npcDoPainel();
            int resposta = respostaDoPainel(tecla);
            if (resposta >= 0) { RedeMulti::acao(jogo, {RedeMulti::A_RESPOSTA, npc, resposta, 0}); tecla = TECLA_NENHUMA; }
        }
        if (tecla == TECLA_ESC) {
            if (rede) RedeMulti::estadoLocal({});
            cliqueNoMapa = false;
            int acao = mostrarMenuDePausa(rede);
            if (acao == 1) jogo.rodando = false;
            if (acao == 2) { jogo.rodando = false; sair = true; }
            ultimoInstante = relogioMs(); // pausa nao gasta tempo no mapa
            continue;
        }
        // O clique usado na mochila não deve virar um ataque ao fechar a tela.
        if (tecla == 'i' || tecla == 'I') {
            cliqueNoMapa = false;
            if (rede) mochilaDoMultiplayer(jogo);
            else { processarTecla(jogo, tecla); caminhada.sincronizar(jogo); }
            ultimoInstante = relogioMs();
            continue;
        }
        if (tecla == 'o' || tecla == 'O') {
            adicionarMensagem(jogo, alternarSom() ? "Som ligado." : "Som desligado.");
            ultimoInstante = relogioMs();
            continue;
        }
        // v1.33: o combate de ação. 1 a 4 escolhem o golpe; Espaço rola; Q
        // bebe a poção; o botão esquerdo usa o golpe na direção do mouse.
        // (v1.36: no multiplayer, cada coisa vira uma ação, que o anfitrião aplica.)
        auto escolherGolpe = [&](int slot) {
            if (rede) RedeMulti::acao(jogo, {RedeMulti::A_GOLPE, slot, 0, 0});
            else Combate::escolherGolpe(jogo, slot);
        };
        if (tecla >= '1' && tecla <= '4') { escolherGolpe(tecla - '1'); tecla = TECLA_NENHUMA; }
        else if (tecla >= '0' && tecla <= '9') tecla = TECLA_NENHUMA;   // os outros números não fazem nada
        else if (tecla == ' ') {
            int rx, ry;
            direcaoSegurada(rx, ry);
            if (rede) {
                // Parado, rola para onde o herói olha (a mira).
                if (!rx && !ry) {
                    Vector2 m = mouseNoMapa();
                    float vx = m.x - Combate::estado().heroi.x, vy = m.y - Combate::estado().heroi.y, d = std::hypot(vx, vy);
                    if (d > 0.01f) RedeMulti::acao(jogo, {RedeMulti::A_ROLAR, (int)(vx / d * 1000), (int)(vy / d * 1000), 0});
                    else RedeMulti::acao(jogo, {RedeMulti::A_ROLAR, 0, 0, 0});
                } else {
                    RedeMulti::acao(jogo, {RedeMulti::A_ROLAR, rx * 1000, ry * 1000, 0});
                }
            } else {
                Combate::rolar(jogo, (float)rx, (float)ry);
            }
            tecla = TECLA_NENHUMA;
        } else if (tecla == 'q' || tecla == 'Q') {
            if (rede) RedeMulti::acao(jogo, {RedeMulti::A_POCAO, 0, 0, 0});
            else Combate::beberPocao(jogo);
            tecla = TECLA_NENHUMA;
        }
        // A roda do mouse troca o golpe (para baixo: o próximo; com Ctrl é o zoom).
        float roda = GetMouseWheelMove();
        if (roda != 0 && !IsKeyDown(KEY_LEFT_CONTROL) && !IsKeyDown(KEY_RIGHT_CONTROL) && jogo.jogador.numGolpes > 0) {
            int n = jogo.jogador.numGolpes;
            int s = Combate::estado().heroi.selecionado + (roda < 0 ? 1 : -1);
            escolherGolpe((s % n + n) % n);
        }
        // v1.36: as telas do multiplayer não param o jogo (a mochila, a ficha,
        // os golpes novos, a tecla E de aceitar o altar ou o gongo).
        if (rede) {
            if (!IsKeyDown(KEY_E)) eSegurado = false;
            if (tecla == 'c' || tecla == 'C') { cliqueNoMapa = false; fichaDoMultiplayer(jogo); tecla = TECLA_NENHUMA; }
            else if (tecla == 'g' || tecla == 'G') { cliqueNoMapa = false; golpesNovosDoMultiplayer(jogo); tecla = TECLA_NENHUMA; }
            else if (tecla == 'e' || tecla == 'E') {
                // O E segurado (levantar um colega, aceitar o altar) se repete
                // sozinho: até soltar, ele não abre o bestiário.
                int e = especialPertoDoHeroi(jogo);
                if (eSegurado) tecla = TECLA_NENHUMA;
                else if (e >= 0) { RedeMulti::acao(jogo, {RedeMulti::A_ACEITAR, e, 0, 0}); tecla = TECLA_NENHUMA; eSegurado = true; }
                else if (colegaCaidoPerto(jogo) >= 0) { tecla = TECLA_NENHUMA; eSegurado = true; }   // segurando E: levanta (o estado manda)
            }
            else if (tecla == 'z' || tecla == 'Z' || tecla == '.' || tecla == 'f' || tecla == 'F') {
                RedeMulti::acao(jogo, {RedeMulti::A_TECLA, tecla, 0, 0});
                tecla = TECLA_NENHUMA;
            }
        }
        Vector2 alvo = mouseNoMapa();
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) cliqueNoMapa = !mouseSobreUmBotao() && !IsKeyDown(KEY_TAB);
        if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT) || !IsWindowFocused()) cliqueNoMapa = false;
        bool atirar = cliqueNoMapa && IsWindowFocused();   // segurar repete

        int dx=0,dy=0;
        bool comando = tecla != TECLA_NENHUMA && tecla != TECLA_REDIMENSIONOU && !direcaoDaTecla(tecla,dx,dy);
        if (convidado) {
            // O convidado só manda o que faz (o anfitrião move o herói). As
            // telas de consulta (ajuda, diário, mapa, bestiário...) são daqui.
            if (comando) processarTecla(jogo, tecla);
            direcaoSegurada(dx,dy);
            if (!IsWindowFocused()) dx = dy = 0;
            Combate::Heroi& h = Combate::estado().heroi;
            float vx = alvo.x - h.x, vy = alvo.y - h.y, d = std::hypot(vx, vy);
            if (d > 0.01f) { h.mirX = vx / d; h.mirY = vy / d; }   // a setinha já vira (a foto confirma)
            int lojaPedida = RedeMulti::lojaPedida();
            if (lojaPedida >= 0) lojaDoConvidado(jogo, lojaPedida);
        } else {
            Combate::mirar(jogo, alvo.x, alvo.y);
            if (atirar) Combate::usarGolpe(jogo, alvo.x, alvo.y);
            if (comando) { processarTecla(jogo,tecla); caminhada.sincronizar(jogo); }
            else {
                direcaoSegurada(dx,dy);
                if (!dx && !dy) direcaoDaTecla(tecla,dx,dy);
                caminhada.atualizar(jogo,dx,dy,ms/1000.0f,IsWindowFocused());
            }
            Combate::posicaoExataDoHeroi(jogo, caminhada.x, caminhada.y);
            if (!rede) avancarTempo(jogo, ms);   // no multiplayer, o mundo anda em RedeMulti::quadro
        }
        if (rede) {
            RedeMulti::Estado e;
            e.dx = dx; e.dy = dy;
            e.mirX = alvo.x; e.mirY = alvo.y;
            e.atirar = atirar;
            e.shift = IsWindowFocused() && shiftSegurado();
            e.interagir = IsKeyDown(KEY_E) && IsWindowFocused();
            RedeMulti::estadoLocal(e);
        }
        ultimoInstante = relogioMs();
    }
    if (!convidado) {
        // Saiu da partida (pausa, Q ou janela): salva para continuar depois.
        // Se ela acabou (vitória ou derrota), não há o que salvar.
        // (No multiplayer, o anfitrião salva a sala em multiplayer.dat.)
        salvarPartida(jogo);
        definirPartidaEmAndamento(nullptr);
    }
    return sair;
}

int main(int argc, char* argv[]) {
    uint32_t sementeInicial = lerSemente(argc, argv);
    irParaAPastaDoPrograma();   // save, opções, ranking e bestiário ficam ao lado do jogo
    carregarOpcoes();   // antes da janela: ela já abre em tela cheia, se for o caso
    carregarBestiario();
    carregarConquistas();   // v1.26
    iniciarTerminal();

    // "static" porque o Jogo é grande (13 andares de 79 x 21 células).
    static Jogo jogo;
    bool primeiraPartida = true;
    bool sair = false;
    int escolha;
    while (!sair && (escolha = mostrarMenuPrincipal()) != MENU_SAIR) {
        if (escolha == MENU_MULTIPLAYER) { sair = mostrarMultiplayer(jogo); continue; }
        if (escolha == MENU_CONTINUAR) {
            // Partida salva: volta exatamente de onde parou.
            if (!continuarPartida(jogo)) {
                desenharAviso("Não foi possível carregar a partida salva (arquivo de outra versão?).",
                              "Aperte qualquer tecla para voltar ao menu.");
                lerTecla();
                continue;
            }
        } else {
            // Criação do personagem + história. Esc na criação volta ao menu.
            if (!novaPartida(jogo, primeiraPartida ? sementeInicial : sementeDoRelogio())) continue;
            primeiraPartida = false;
            apagarPartidaSalva();   // a partida nova substitui a salva
            salvarPartida(jogo);
        }
        sair = jogarPartida(jogo);
    }
    finalizarTerminal();
    return 0;
}
