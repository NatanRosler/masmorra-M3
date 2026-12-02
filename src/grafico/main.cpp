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

// Movimento livre apenas na versão gráfica. As coordenadas fracionárias
// controlam o desenho; ao cruzar uma casa, o jogo executa a ação original.
namespace {
int casa(float v) { return (int)std::floor(v + 0.5f); }
int teclaDirecao(int dx, int dy) {
    if (dy < 0) return dx < 0 ? TECLA_HOME : dx > 0 ? TECLA_PAGE_UP : TECLA_CIMA;
    if (dy > 0) return dx < 0 ? TECLA_END : dx > 0 ? TECLA_PAGE_DOWN : TECLA_BAIXO;
    return dx < 0 ? TECLA_ESQUERDA : dx > 0 ? TECLA_DIREITA : TECLA_NENHUMA;
}
bool direcaoDaTecla(int tecla, int& dx, int& dy) {
    dx = dy = 0;
    switch (tecla) {
        case TECLA_CIMA: case '8': case 'w': dy=-1; break;
        case TECLA_BAIXO: case '2': case 's': dy=1; break;
        case TECLA_ESQUERDA: case '4': case 'a': dx=-1; break;
        case TECLA_DIREITA: case '6': case 'd': dx=1; break;
        case TECLA_HOME: case '7': dx=-1; dy=-1; break;
        case TECLA_PAGE_UP: case '9': dx=1; dy=-1; break;
        case TECLA_END: case '1': dx=-1; dy=1; break;
        case TECLA_PAGE_DOWN: case '3': dx=1; dy=1; break;
        default: return false;
    }
    return true;
}
struct CaminhadaLivre {
    float x=0, y=0;
    int andar=-1, bloqueioX=0, bloqueioY=0;
    bool bloqueado=false;
    void publicar() const { definirPosicaoLivre(x,y,andar); }
    void reiniciar(const Jogo& jogo) {
        x=(float)jogo.jogador.x; y=(float)jogo.jogador.y; andar=jogo.andar;
        bloqueado=false; publicar();
    }
    void sincronizar(const Jogo& jogo) {
        if (andar != jogo.andar || casa(x) != jogo.jogador.x || casa(y) != jogo.jogador.y)
            reiniciar(jogo);
    }
    static bool parede(const Mapa& mapa,int cx,int cy) {
        if (!dentroDoMapa(cx,cy)) return true;
        TipoCelula t=mapa.celulas[cy][cx];
        return t==PAREDE || t==TOCHA || t==TUMULO;
    }
    // Deixa espaço para o corpo do personagem junto à rocha e permite deslizar.
    void limitarParedes(const Jogo& jogo,float& nx,float& ny) const {
        const Mapa& mapa=mapaAtual(jogo);
        int cx=jogo.jogador.x, cy=jogo.jogador.y;
        constexpr float margem=0.30f;
        if (parede(mapa,cx-1,cy)) nx=std::max(nx,cx-margem);
        if (parede(mapa,cx+1,cy)) nx=std::min(nx,cx+margem);
        if (parede(mapa,cx,cy-1)) ny=std::max(ny,cy-margem);
        if (parede(mapa,cx,cy+1)) ny=std::min(ny,cy+margem);
        // Quinas: não entra na rocha diagonal com o corpo.
        int sx=nx>cx?1:-1, sy=ny>cy?1:-1;
        if (std::fabs(nx-cx)>margem && std::fabs(ny-cy)>margem && parede(mapa,cx+sx,cy+sy)) {
            if (std::fabs(nx-x)>=std::fabs(ny-y)) ny=cy+sy*margem;
            else nx=cx+sx*margem;
        }
    }
    // Retorna false quando uma ação especial exige parar neste quadro.
    bool subpasso(Jogo& jogo,float dx,float dy) {
        int cx=jogo.jogador.x, cy=jogo.jogador.y;
        float nx=x+dx, ny=y+dy;
        limitarParedes(jogo,nx,ny);
        int sx=casa(nx)-cx, sy=casa(ny)-cy;
        if (!sx && !sy) { x=nx; y=ny; publicar(); return true; }
        const Mapa& mapa=mapaAtual(jogo);
        if (sx && sy && !podeMover(mapa,cx,cy,sx,sy)) {
            // Tenta o eixo livre, sem cortar quinas ou entrar em portas na diagonal.
            if (podeMover(mapa,cx,cy,sx,0)) { sy=0; ny=std::clamp(ny,cy-0.49f,cy+0.49f); }
            else if (podeMover(mapa,cx,cy,0,sy)) { sx=0; nx=std::clamp(nx,cx-0.49f,cx+0.49f); }
            else { x=std::clamp(nx,cx-0.49f,cx+0.49f); y=std::clamp(ny,cy-0.49f,cy+0.49f); publicar(); return false; }
        }
        int tx=cx+sx, ty=cy+sy;
        if (!dentroDoMapa(tx,ty)) return false;
        TipoCelula destino=mapa.celulas[ty][tx];
        int andarAntes=jogo.andar;
        long long inicio=relogioMs();
        // Usa a mesma lógica que já trata chaves, caixas, NPCs, lutas e itens.
        processarTecla(jogo,teclaDirecao(sx,sy));
        if (jogo.andar!=andarAntes || jogo.morto || jogo.venceu ||
            ((jogo.jogador.x!=cx || jogo.jogador.y!=cy) &&
             (jogo.jogador.x!=tx || jogo.jogador.y!=ty))) {
            reiniciar(jogo); return false;
        }
        if (jogo.jogador.x==tx && jogo.jogador.y==ty) {
            x=nx; y=ny; limitarParedes(jogo,x,y); publicar();
            // A velocidade por segundo já representa o tempo normal de um
            // passo. Não espere de novo a cada casa. Teias e ações especiais
            // mantêm a espera original, assim como a mochila e o combate.
            if (destino!=TEIA && destino!=CAIXA && relogioMs()-inicio<100) {
                int normal=intervaloDoJogador(jogo.jogador)*multiplicadorDoPasso(andarAtual(jogo),tx,ty);
                if (jogo.furtivo) normal=normal*3/2;
                if (jogo.esperaDoJogadorMs<=normal) jogo.esperaDoJogadorMs=0;
            }
            return jogo.esperaDoJogadorMs<=0 && relogioMs()-inicio<100;
        }
        // Não entrou: fica do lado de cá. Se foi conversa/obstáculo, não
        // repete a ação a cada quadro enquanto o jogador segura a tecla.
        x=std::clamp(nx,cx-0.49f,cx+0.49f);
        y=std::clamp(ny,cy-0.49f,cy+0.49f);
        publicar();
        if (jogo.esperaDoJogadorMs<=0 || relogioMs()-inicio>=100) bloqueado=true;
        return false;
    }
    void atualizar(Jogo& jogo,int tecla,float dt) {
        sincronizar(jogo);
        if (!IsWindowFocused()) { bloqueado=false; return; }
        auto apertada=[](int k){ return IsKeyDown(k) || IsKeyPressed(k); };
        bool cima=apertada(KEY_W)||apertada(KEY_UP)||apertada(KEY_KP_8)||apertada(KEY_EIGHT)||apertada(KEY_SEVEN)||apertada(KEY_NINE)||apertada(KEY_HOME)||apertada(KEY_PAGE_UP)||apertada(KEY_KP_7)||apertada(KEY_KP_9);
        bool baixo=apertada(KEY_S)||apertada(KEY_DOWN)||apertada(KEY_KP_2)||apertada(KEY_TWO)||apertada(KEY_ONE)||apertada(KEY_THREE)||apertada(KEY_END)||apertada(KEY_PAGE_DOWN)||apertada(KEY_KP_1)||apertada(KEY_KP_3);
        bool esq=apertada(KEY_A)||apertada(KEY_LEFT)||apertada(KEY_KP_4)||apertada(KEY_FOUR)||apertada(KEY_SEVEN)||apertada(KEY_ONE)||apertada(KEY_HOME)||apertada(KEY_END)||apertada(KEY_KP_7)||apertada(KEY_KP_1);
        bool dir=apertada(KEY_D)||apertada(KEY_RIGHT)||apertada(KEY_KP_6)||apertada(KEY_SIX)||apertada(KEY_NINE)||apertada(KEY_THREE)||apertada(KEY_PAGE_UP)||apertada(KEY_PAGE_DOWN)||apertada(KEY_KP_9)||apertada(KEY_KP_3);
        int dx=(int)dir-(int)esq, dy=(int)baixo-(int)cima;
        if (!cima&&!baixo&&!esq&&!dir) direcaoDaTecla(tecla,dx,dy);
        if (!dx&&!dy) { bloqueado=false; return; }
        if (dx!=bloqueioX || dy!=bloqueioY) bloqueado=false;
        bloqueioX=dx; bloqueioY=dy;
        if (bloqueado || jogo.morto || jogo.venceu) return;
        if (jogo.descansando) processarTecla(jogo,'.'); // cancela sem saltar uma casa
        if (jogo.esperaDoJogadorMs>0) return;
        float intervalo=(float)intervaloDoJogador(jogo.jogador)*multiplicadorDoPasso(andarAtual(jogo),jogo.jogador.x,jogo.jogador.y);
        if (estaFurtivo(jogo)) intervalo*=1.5f;
        float distancia=1000.0f*std::clamp(dt,0.0f,0.05f)/intervalo;
        if (dx&&dy) distancia*=0.70710678f;
        int n=std::max(1,(int)std::ceil(distancia/0.08f));
        for (int i=0;i<n;i++) if (!subpasso(jogo,dx*distancia/n,dy*distancia/n)) break;
    }
};
}

void mostrarMultiplayer();

int main(int argc, char* argv[]) {
    uint32_t sementeInicial = lerSemente(argc, argv);
    irParaAPastaDoPrograma();   // save, opções, ranking e bestiário ficam ao lado do jogo
    carregarOpcoes();   // antes da janela: ela já abre em tela cheia, se for o caso
    carregarBestiario();
    carregarConquistas();   // v1.26
    iniciarTerminal();

    // "static" porque o Jogo é grande (10 andares de 79 x 21 células).
    static Jogo jogo;
    bool primeiraPartida = true;
    bool sair = false;
    int escolha;
    while (!sair && (escolha = mostrarMenuPrincipal()) != MENU_SAIR) {
        if (escolha == MENU_MULTIPLAYER) { mostrarMultiplayer(); continue; }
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
        definirPartidaEmAndamento(&jogo);   // se a janela fechar, ela é salva
        CaminhadaLivre caminhada;
        caminhada.reiniciar(jogo);
        long long ultimoInstante = relogioMs();

        while (jogo.rodando) {
            if (!garantirTamanhoDaJanela()) { sair = true; break; }
            caminhada.sincronizar(jogo);
            desenharJogo(jogo);

            // Fim da partida (vitória ou derrota): pontuação e ranking.
            if (jogo.morto || jogo.venceu) {
                registrarNoRanking(jogo);
                desenharMorte(jogo);
                int tecla = lerTecla();
                if (tecla == 'n' || tecla == 'N') {
                    if (!novaPartida(jogo, sementeDoRelogio())) jogo.rodando = false;
                } else if (tecla == 'q' || tecla == 'Q' || tecla == TECLA_ESC) {
                    jogo.rodando = false; // voltar ao menu grafico
                }
                caminhada.reiniciar(jogo);
                ultimoInstante = relogioMs();
                continue;
            }

            int tecla = lerTeclaComEspera(0);
            long long agora = relogioMs();
            int ms = (int)std::clamp(agora-ultimoInstante,0LL,250LL);
            if (tecla == TECLA_ESC) {
                int acao = mostrarMenuDePausa();
                if (acao == 1) jogo.rodando = false;
                if (acao == 2) { jogo.rodando = false; sair = true; }
                ultimoInstante = relogioMs(); // pausa nao gasta tempo no mapa
                continue;
            }
            if (tecla == 'o' || tecla == 'O') {
                adicionarMensagem(jogo, alternarSom() ? "Som ligado." : "Som desligado.");
                ultimoInstante = relogioMs();
                continue;
            }
            int dx=0,dy=0;
            bool comando = tecla != TECLA_NENHUMA && tecla != TECLA_REDIMENSIONOU && !direcaoDaTecla(tecla,dx,dy);
            if (comando) processarTecla(jogo,tecla);
            else caminhada.atualizar(jogo,tecla,ms/1000.0f);
            avancarTempo(jogo, ms);
            ultimoInstante = relogioMs();
        }
        // Saiu da partida (pausa, Q ou janela): salva para continuar depois.
        // Se ela acabou (vitória ou derrota), não há o que salvar.
        salvarPartida(jogo);
        definirPartidaEmAndamento(nullptr);
    }
    finalizarTerminal();
    return 0;
}
