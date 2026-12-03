// Substitui apenas o terminal por entrada/saída da raylib. As regras do jogo
// continuam nos arquivos jogo.cpp, combate.cpp, monstros.cpp, itens.cpp etc.
#include "versao.h"
#include "terminal.h"
#include "visual.h"
#include "audio.h"
#include "efeitos.h"
#include "salvar.h"
#include "rede_multi.h"
#include "raylib.h"
#include "controles_mapa.h"
#include <functional>
#include <chrono>
#include <cstdlib>
#include <deque>
#include <string>
#include <thread>
#include <vector>
#include <utility>

namespace {
struct Opcao { Rectangle r; int indice; int cursor; };
struct Atalho { Rectangle r; int tecla; };
std::vector<Atalho> atalhos;
std::vector<Opcao> opcoes;
std::deque<int> pendentes;
bool modoTexto = false;   // digitando o nome: W A S D não viram movimento
std::function<void()> redesenho;   // a última tela desenhada (ver definirRedesenho)

// Redesenha a última tela. Usa uma CÓPIA da função: assim a tela pode
// registrar a si mesma de novo (definirRedesenho) sem apagar quem está rodando.
void redesenhar() {
    if (!redesenho) { std::this_thread::sleep_for(std::chrono::milliseconds(7)); PollInputEvents(); RedeMulti::quadro(); return; }
    std::function<void()> copia = redesenho;
    copia();
}

// Mostra o botão "afundando" por um instante antes de executar a escolha.
void mostrarClique(Rectangle r) {
    Efeitos::marcarClique(r);
    double inicio = GetTime();
    while (GetTime() - inicio < 0.11) {
        redesenhar();
    }
}
}
void definirRedesenho(std::function<void()> funcao) { redesenho = std::move(funcao); }
void definirModoTexto(bool ligado) { modoTexto = ligado; }
void registrarOpcao(Rectangle r, int indice, int cursor) { opcoes.push_back({r,indice,cursor}); }
void registrarAtalho(Rectangle r, int tecla) { atalhos.push_back({r,tecla}); }
void limparOpcoes() { opcoes.clear(); atalhos.clear(); }
// v1.33: o mouse está em cima de um botão da tela (o clique não vira golpe)?
bool mouseSobreUmBotao() {
    Vector2 p=Ui::mouseVirtual();
    for (const auto& a:atalhos) if (CheckCollisionPointRec(p,a.r)) return true;
    for (const auto& o:opcoes) if (CheckCollisionPointRec(p,o.r)) return true;
    return false;
}

bool shiftSegurado() {
    return IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
}

long long relogioMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
void irParaAPastaDoPrograma() {
    ChangeDirectory(GetApplicationDirectory());
}
void iniciarTerminal() {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT);
    InitWindow(Ui::LARGURA, Ui::ALTURA, "MASMORRA v" VERSAO_DO_JOGO " | Exploracao original em 2D");
    SetWindowMinSize(960,600);
    Ui::aplicarIconeDaJanela();
    SetExitKey(KEY_NULL); // Esc é usada nos menus; fechar pela janela continua funcionando.
    SetTargetFPS(60);
    Ui::iniciarRecursos();
    Ui::aplicarTelaCheia();   // opcoes.txt já foi lido no main
    iniciarAudio();
}
void finalizarTerminal() {
    if (!IsWindowReady()) return;
    Ui::finalizarRecursos();
    finalizarAudio();
    CloseWindow();
}
static int teclaDoFrame() {
    if (WindowShouldClose()) {
        // Os menus e as telas esperam por teclas em loops internos.
        // Encerrar aqui evita ficar preso caso a janela seja fechada neles.
        // Antes, a partida é salva para o "Continuar" do menu.
        salvarPartidaEmAndamento();
        finalizarTerminal();
        std::exit(0);
    }
    if(!pendentes.empty()) {int t=pendentes.front();pendentes.pop_front();return t;}
    if (IsKeyPressed(KEY_UP) || IsKeyPressedRepeat(KEY_UP) || IsKeyPressed(KEY_KP_8)) return TECLA_CIMA;
    if (IsKeyPressed(KEY_DOWN)|| IsKeyPressedRepeat(KEY_DOWN) || IsKeyPressed(KEY_KP_2)) return TECLA_BAIXO;
    if (IsKeyPressed(KEY_LEFT)|| IsKeyPressedRepeat(KEY_LEFT) || IsKeyPressed(KEY_KP_4)) return TECLA_ESQUERDA;
    if (IsKeyPressed(KEY_RIGHT)|| IsKeyPressedRepeat(KEY_RIGHT) || IsKeyPressed(KEY_KP_6)) return TECLA_DIREITA;
    if (IsKeyPressed(KEY_HOME) || IsKeyPressed(KEY_KP_7)) return TECLA_HOME;
    if (IsKeyPressed(KEY_PAGE_UP) || IsKeyPressed(KEY_KP_9)) return TECLA_PAGE_UP;
    if (IsKeyPressed(KEY_END) || IsKeyPressed(KEY_KP_1)) return TECLA_END;
    if (IsKeyPressed(KEY_PAGE_DOWN) || IsKeyPressed(KEY_KP_3)) return TECLA_PAGE_DOWN;
    if (IsKeyPressed(KEY_ESCAPE)) return TECLA_ESC;
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) {
        // Enter num menu: a opção selecionada "afunda" antes de executar.
        for (const auto& o:opcoes) if (o.indice>=0 && o.indice==o.cursor) { mostrarClique(o.r); break; }
        return TECLA_ENTER;
    }
    if (IsKeyPressed(KEY_BACKSPACE)) return 8;
    // WASD funciona como as setas (v1.26: também nos menus).
    if (!modoTexto) {
        if (IsKeyPressed(KEY_W) || IsKeyPressedRepeat(KEY_W)) return TECLA_CIMA;
        if (IsKeyPressed(KEY_A) || IsKeyPressedRepeat(KEY_A)) return TECLA_ESQUERDA;
        if (IsKeyPressed(KEY_S) || IsKeyPressedRepeat(KEY_S)) return TECLA_BAIXO;
        if (IsKeyPressed(KEY_D) || IsKeyPressedRepeat(KEY_D)) return TECLA_DIREITA;
    }
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        Vector2 p=Ui::mouseVirtual();
        for (const auto& a:atalhos) if (CheckCollisionPointRec(p,a.r)) { Rectangle r=a.r; int t=a.tecla; mostrarClique(r); return t; }
        for (const auto& o:opcoes) {
            if (CheckCollisionPointRec(p,o.r)) {
                Opcao escolhida=o;
                mostrarClique(escolhida.r);
                if (escolhida.indice>=0) return TECLA_CLIQUE_MENU+escolhida.indice;
                return TECLA_ENTER;
            }
        }
    }
    int ch=GetCharPressed();
    // v1.33: o teclado numérico anda (as setas acima); o número que ele também
    // escreve não chega como tecla (no mapa, 1 a 4 escolhem o golpe).
    if (ch>='0' && ch<='9') {
        for (int k=KEY_KP_0;k<=KEY_KP_9;k++) if (IsKeyDown(k)||IsKeyReleased(k)) return TECLA_NENHUMA;
    }
    // A letra do WASD já virou seta acima: não chega de novo como letra.
    if(!modoTexto && (ch=='w'||ch=='a'||ch=='s'||ch=='d'||ch=='W'||ch=='A'||ch=='S'||ch=='D')) return TECLA_NENHUMA;
    if(ch>=32 && ch<=126) return ch;
    return TECLA_NENHUMA;
}
// O mapa lê teclas físicas, não a fila de caracteres (que pode ter um W
// na frente de Q/I, ou devolver letras maiúsculas por Shift/Caps Lock).
// Menus e criação de nome continuam usando a leitura de texto original.
int lerComandoDoMapa() {
    if (WindowShouldClose()) return teclaDoFrame();
    int texto = TECLA_NENHUMA;
    for (int ch; (ch = GetCharPressed()) != 0; )
        if (ch == '?') texto = ch;   // depende do layout do teclado
    std::vector<int> pressionadas;
    for (int k; (k = GetKeyPressed()) != 0; ) pressionadas.push_back(k);
    if (!IsWindowFocused()) return TECLA_NENHUMA;
    int comando = ControlesMapa::comando([&](int k) {
        if (IsKeyPressed(k)) return true;
        for (int p : pressionadas) if (p == k) return true;
        return false;
    });
    if (comando == TECLA_ESC) return comando;
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        Vector2 p = Ui::mouseVirtual();
        for (const auto& a : atalhos) if (CheckCollisionPointRec(p,a.r)) {
            // Não redesenhar aqui: EndDrawing apagaria eventos deste quadro.
            Efeitos::marcarClique(a.r);
            return a.tecla;
        }
    }
    return comando != TECLA_NENHUMA ? comando : texto;
}
int lerTeclaComEspera(int esperaMs) {
    long long inicio=relogioMs();
    do {
        int t=teclaDoFrame();
        if (t!=TECLA_NENHUMA) return t;
        if (esperaMs>=0 && relogioMs()-inicio>=esperaMs) return TECLA_NENHUMA;
        // Enquanto espera, redesenha a tela: as animações continuam rodando.
        // (EndDrawing já lê o teclado e segura o ritmo em 60 quadros/s.)
        redesenhar();
    } while (true);
}
int lerTecla() {return lerTeclaComEspera(-1);}
void esperarMs(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); PollInputEvents(); }
bool tamanhoDoTerminal(int& colunas,int& linhas) {colunas=80;linhas=24;return true;}
void escreverNaTela(const std::string&) {} // compatibilidade com terminal.h antigo
std::string ansiPosicao(int,int) {return "";}
std::string ansiCor(int,int) {return "";}
std::string ansiResetar() {return "";}
