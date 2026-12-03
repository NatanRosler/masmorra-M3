// multiplayer.cpp
// -----------------------------------------------------------------------------
// v1.36: o menu MULTIPLAYER e a sala de espera. A partida em si é a do solo
// (main.cpp: jogarPartida), com a rede de rede_multi.h por baixo.
//
//   CRIAR SALA      -> cria o herói, abre a sala e espera os colegas;
//                      COMEÇAR leva todos para a masmorra.
//   SALAS NA REDE   -> a lista das salas abertas na mesma rede (Wi-Fi de casa
//                      ou Radmin VPN): clique para entrar (cria o herói antes);
//   IP              -> de reserva, para quem não aparece na lista.
// (Substitui o cooperativo separado das v1.28 a v1.35, que tinha um mundo
// próprio, simplificado.)
// -----------------------------------------------------------------------------
#include "rede_multi.h"
#include "coop_rede.h"
#include "visual.h"
#include "sprites.h"
#include "icones_elementos.h"
#include "jogo.h"
#include "multi.h"
#include "combate.h"
#include "golpes.h"
#include "dificuldade.h"
#include "aleatorio.h"
#include "terminal.h"
#include "tela.h"
#include "som.h"
#include "efeitos.h"
#include "salvar.h"
#include "raylib.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

bool jogarPartida(Jogo& jogo);   // main.cpp

using namespace Ui;
using namespace CoopRede;

namespace {

// Uma sala achada na rede (resposta da busca UDP, ver rede_multi.cpp).
struct InfoDaSala {
    uint32_t ip = 0;
    std::string nome;
    int jogadores = 1, andar = 1, elemento = 0;
    bool versaoCerta = true, comecou = false;
    double vistaEm = 0;
};
const int MAGICO_DA_BUSCA = 0x4D415353;
std::vector<uint8_t> pedidoDeSala() {
    std::vector<uint8_t> b;
    for (int v : { MAGICO_DA_BUSCA, 3, RedeMulti::PROTOCOLO }) put(b, v);
    return b;
}
bool lerRespostaDeSala(const std::vector<uint8_t>& b, InfoDaSala& s) {
    CoopRede::Leitor r{ b };
    if (r.ler() != MAGICO_DA_BUSCA || r.ler() != 4) return false;
    InfoDaSala v;
    v.versaoCerta = r.ler() == RedeMulti::PROTOCOLO;
    v.jogadores = r.ler();
    v.andar = r.ler();
    v.elemento = r.ler();
    r.ler();   // (reservado)
    v.comecou = r.ler() != 0;
    int tam = r.ler();
    if (!r.ok || tam < 0 || tam > 24 || v.jogadores < 0 || v.jogadores > Multi::MAX_JOGADORES || v.elemento < 0 ||
        v.elemento >= NUM_ELEMENTOS)
        return false;
    std::string bruto;
    for (int i = 0; i < tam; i++) {
        int c = r.ler();
        bruto += (char)((c < 32 || c == 127 || c > 255) ? '?' : c);
    }
    if (!r.fim()) return false;
    // v1.36: o nome pode ter acento (UTF-8, como "Natã"); o que não for UTF-8
    // válido vira '?' (e uma letra cortada no fim dos 24 bytes sai).
    for (size_t i = 0; i < bruto.size();) {
        unsigned char c = (unsigned char)bruto[i];
        int n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 0;
        if (n > 0 && i + n > bruto.size()) break;
        bool ok = n > 0;
        for (int k = 1; ok && k < n; k++) ok = ((unsigned char)bruto[i + k] >> 6) == 2;
        if (ok) { v.nome.append(bruto, i, n); i += n; }
        else { v.nome += '?'; i++; }
    }
    s = v;
    return true;
}

Color paraCor(CorRGB c) { return { (unsigned char)c.r, (unsigned char)c.g, (unsigned char)c.b, 255 }; }
Color corDoElemento(int e) { return paraCor(CORES_DOS_ELEMENTOS[std::clamp(e, 0, NUM_ELEMENTOS - 1)]); }

bool botao(Rectangle r, const std::string& s, bool ativo = true) {
    bool sobre = ativo && mouseSobre(r);
    painel(r, sobre ? PAINEL2 : PAINEL, sobre ? CIANO : (ativo ? APAGADO : Color{55, 66, 86, 255}));
    textoCentro(s, r.x + r.width / 2, r.y + r.height / 2 - 13, 25, ativo ? (sobre ? CIANO : TEXTO) : APAGADO);
    return sobre && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

// Caixa de erro com um botão VOLTAR.
void aviso(const std::string& msg) {
    while (!WindowShouldClose()) {
        iniciarQuadro();
        fundoEstrelado();
        painel({220, 320, 1000, 240});
        std::vector<std::string> linhas = quebrarLinhas(msg, 24, 940);
        for (size_t i = 0; i < linhas.size() && i < 3; i++) textoCentro(linhas[i], 720, 352 + i * 32.0f, 24, PERIGO);
        bool sair = botao({530, 470, 380, 55}, "VOLTAR");
        terminarQuadro();
        if (sair || IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_ENTER)) return;
    }
}

// ---- A sala de espera ----------------------------------------------------------
// Devolve 1 = começar (anfitrião) ou começou (convidado), -1 = saiu, 0 = esperando.
int salaDeEspera(bool anfitriao, const std::string& nomeDaSala, bool salaSalva = false) {
    double agora = GetTime();
    iniciarQuadro();
    fundoEstrelado();
    textoCentro("SALA DE ESPERA", 720, 52, 44, OURO);
    textoCentro(nomeDaSala, 720, 106, 22, CIANO);
    textoCentro("Dificuldade: " + std::string(dificuldadeAtual().nome) + " (quem criou a sala escolhe)", 720, 136, 17, APAGADO);
    std::vector<RedeMulti::Vaga> vagas = RedeMulti::vagas();
    int n = 0;
    for (int i = 0; i < Multi::MAX_JOGADORES; i++) {
        const RedeMulti::Vaga& v = vagas[i];
        Rectangle r{ 90 + i * 320.0f, 170, 300, 300 };
        Color cor = v.ocupada ? paraCor(CORES_DO_JOGADOR[std::clamp(v.cor, 0, NUM_CORES_DO_JOGADOR - 1)]) : Color{ 55, 66, 86, 255 };
        painel(r, v.ocupada ? PAINEL2 : PAINEL, cor);
        if (i == 0) texto("ANFITRIÃO", r.x + r.width - 118, r.y + 14, 16, OURO);
        if (i == Multi::local()) texto("VOCÊ", r.x + 16, r.y + 14, 16, CIANO);
        if (!v.ocupada) {
            int pontos = (int)(agora * 2 + i) % 4;
            textoCentro("esperando" + std::string(pontos, '.'), r.x + r.width / 2, r.y + 140, 21, APAGADO);
            continue;
        }
        n++;
        definirCorDoHeroi(cor);
        float pulo = std::sin((float)agora * 3 + i) * 3;
        sprite(HEROI.data(), r.x + r.width / 2 - 48, r.y + 44 + pulo, 6.0f);
        textoCentro(v.nome, r.x + r.width / 2, r.y + 206, 24, cor);
        Color corEl = corDoElemento(v.elemento);
        float w = larguraDoTexto(NOMES_DOS_ELEMENTOS[v.elemento], 20) + 36;
        iconeDoElemento(v.elemento, r.x + r.width / 2 - w / 2, r.y + 240, 2.6f);
        texto(NOMES_DOS_ELEMENTOS[v.elemento], r.x + r.width / 2 - w / 2 + 30, r.y + 240, 20, corEl);
        textoCentro("Nível " + std::to_string(v.nivel), r.x + r.width / 2, r.y + 268, 16, APAGADO);
    }
    definirCorDoHeroi({ 95, 170, 202, 255 });
    textoCentro(std::to_string(n) + "/4 jogadores na sala", 720, 494, 24, TEXTO);
    // Sala salva: os heróis que ainda não voltaram.
    const auto& reservas = Multi::sessao().reservas;
    int abaixo = 0;
    if (!reservas.empty()) {
        std::string nomes;
        for (size_t k = 0; k < reservas.size(); k++) nomes += (k ? ", " : "") + reservas[k].nome;
        textoCentro("Sala salva. Esperando voltar: " + nomes + " (entrem com o mesmo nome para pegar o herói de volta)", 720, 528, 17, OURO);
        abaixo = 26;
    }
    textoCentro("Os outros entram em MULTIPLAYER > SALAS NA REDE (mesma rede ou Radmin VPN).", 720, 532 + abaixo, 18, APAGADO);
    if (anfitriao) {
        std::vector<std::string> ips = RedeMulti::meusIps();
        std::string lista;
        for (size_t k = 0; k < ips.size() && k < 3; k++) lista += (k ? "   ou   " : "") + ips[k];
        if (!lista.empty()) textoCentro("Se a sala não aparecer para eles, o IP deste computador: " + lista, 720, 560 + abaixo, 18, APAGADO);
    }
    int r = 0;
    if (anfitriao) {
        bool pode = n >= 2 || (salaSalva && n >= 1);   // a sala salva pode começar e os outros entram depois
        Rectangle pronto{ 520, 616, 400, 66 };
        bool sobre = pode && mouseSobre(pronto);
        painel(pronto, sobre ? Color{ 60, 120, 80, 255 } : (pode ? Color{ 40, 90, 60, 255 } : PAINEL),
               pode ? Color{ 120, 230, 140, 255 } : Color{ 55, 66, 86, 255 });
        textoCentro("COMEÇAR", 720, 633, 30, pode ? Color{ 180, 255, 190, 255 } : APAGADO);
        textoCentro(pode ? (n >= 2 ? "clique (ou Enter) para começar para todos" : "quem chegar depois entra direto na partida")
                         : "precisa de pelo menos 2 jogadores", 720, 692, 17, APAGADO);
        if (pode && ((sobre && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))) r = 1;
    } else {
        int pontos = (int)(agora * 2) % 4;
        textoCentro("Esperando o anfitrião clicar em COMEÇAR" + std::string(pontos, '.'), 720, 636, 26, CIANO);
    }
    if (botao({ 560, 736, 320, 56 }, anfitriao ? "FECHAR A SALA" : "SAIR DA SALA") || IsKeyPressed(KEY_ESCAPE)) r = -1;
    terminarQuadro();
    return r;
}

// Conectando: a tela até o anfitrião responder.
bool esperarConexao(const std::string& onde) {
    while (!WindowShouldClose()) {
        int s = RedeMulti::situacao();
        if (s != 0) return s > 0;
        iniciarQuadro();
        fundoEstrelado();
        textoCentro("Conectando a " + onde + " ...", 720, 420, 32, CIANO);
        textoCentro("Esc para cancelar", 720, 470, 22, APAGADO);
        terminarQuadro();
        if (IsKeyPressed(KEY_ESCAPE)) return false;
    }
    return false;
}

// Cria o herói (a mesma tela do solo). A dificuldade só vale para quem cria a sala.
bool criarHeroi(Criacao& c, bool convidado) {
    criacaoPadrao(c);
    c.dificuldadeDaSala = convidado;
    tocarMusica(MUSICA_MENU);
    return criarPersonagem(c);
}

// O anfitrião: cria o herói (ou continua a sala salva), abre a sala, espera
// os colegas e começa.
bool criarSala(Jogo& jogo, bool continuar) {
    if (continuar) {
        if (!carregarMultiplayer(jogo)) {
            aviso("Não foi possível carregar a sala salva (arquivo de outra versão?).");
            return false;
        }
    } else {
        Criacao c;
        if (!criarHeroi(c, false)) return false;
        definirDificuldade(c.dificuldade);
        iniciarJogo(jogo, sementeDoRelogio());
        aplicarCriacao(jogo, c);
        jogo.mensagensDoTurno.clear();
        jogo.historico.clear();
        jogo.tiposDoHistorico.clear();
        apagarMultiplayerSalvo();   // a sala nova substitui a salva
    }
    Combate::reiniciar(jogo);
    std::string erro;
    std::string nomeDaSala = jogo.jogador.nome;
    if (!RedeMulti::abrirSala(jogo, nomeDaSala, erro)) {
        aviso(erro);
        return false;
    }
    while (!WindowShouldClose()) {
        int r = salaDeEspera(true, "Sala de " + nomeDaSala, continuar);
        if (r < 0) { RedeMulti::fechar(); return false; }
        if (r > 0) break;
    }
    RedeMulti::comecarPartida(jogo);
    tocarMusica(MUSICA_MASMORRA);
    if (!continuar) Multi::mensagemParaTodos(jogo, "A aventura começa! Desçam juntos: a escada espera o grupo todo.", MSG_BOA);
    bool sair = jogarPartida(jogo);
    RedeMulti::fechar();
    return sair;
}

// O convidado: cria o herói, conecta e espera o anfitrião começar.
bool entrarNaSala(Jogo& jogo, const std::string& ip, const std::string& nomeDaSala) {
    Criacao c;
    if (!criarHeroi(c, true)) return false;
    std::string erro;
    if (!RedeMulti::conectar(jogo, ip, c, erro)) {
        aviso(erro);
        return false;
    }
    if (!esperarConexao(nomeDaSala)) {
        std::string e = RedeMulti::erroDaConexao();
        RedeMulti::fechar();
        if (!e.empty()) aviso(e);
        return false;
    }
    while (!WindowShouldClose() && RedeMulti::situacao() == 1) {
        if (salaDeEspera(false, nomeDaSala) < 0) { RedeMulti::fechar(); return false; }
    }
    if (RedeMulti::situacao() < 0) {
        std::string e = RedeMulti::erroDaConexao();
        RedeMulti::fechar();
        aviso(e);
        return false;
    }
    tocarMusica(MUSICA_MASMORRA);
    bool sair = jogarPartida(jogo);
    RedeMulti::fechar();
    return sair;
}

}  // namespace

// ---- O menu ------------------------------------------------------------------------
// CRIAR SALA, a lista das salas achadas na rede (clique para entrar) e, de
// reserva, o IP digitado. Enquanto o menu está aberto, o jogo pergunta pela
// rede a cada 1,5 s quem tem sala aberta.
bool mostrarMultiplayer(Jogo& jogo) {
    CoopRede::Sistema rede;
    if (!rede.ok) {
        aviso("Falha ao iniciar a rede.");
        return false;
    }
    int dificuldade = nivelDaDificuldade();
    static std::string ip;   // o último IP digitado (vale até fechar o jogo)
    bool editar = false;
    std::vector<InfoDaSala> salas;
    Sock busca = udpAbrir(0);
    double perguntarEm = 0;
    bool sair = false;
    while (!WindowShouldClose() && !sair) {
        double agora = GetTime();
        if (agora >= perguntarEm) {
            perguntarEm = agora + 1.5;
            for (uint32_t destino : enderecosDaBusca()) udpEnviar(busca, destino, PORTA_BUSCA, pedidoDeSala());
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
                // e o IP do Radmin): fica uma linha por sala, preferindo o IP que
                // não é o 127.0.0.1.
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
            salas.erase(std::remove_if(salas.begin(), salas.end(), [&](const InfoDaSala& x) { return agora - x.vistaEm > 4.5; }),
                        salas.end());
        }
        iniciarQuadro();
        fundoEstrelado();
        textoCentro("MULTIPLAYER", 720, 62, 46, OURO);
        painel({ 325, 135, 790, 700 });
        textoCentro("Até 4 jogadores na mesma masmorra | mesma rede (casa ou Radmin VPN)", 720, 158, 22, CIANO);
        textoCentro("É o jogo inteiro do solo: loja, NPCs, salas, chefes. Cada um cria o seu herói.", 720, 192, 17, APAGADO);
        std::string resumo;
        bool temSalva = existeMultiplayerSalvo(&resumo);
        bool criar = botao({ temSalva ? 365.0f : 500.0f, 222, temSalva ? 340.0f : 440.0f, 62 }, "CRIAR SALA");
        bool continuarSalva = temSalva && botao({ 735, 222, 340, 62 }, "CONTINUAR SALA");
        if (temSalva) textoCentro("salva: " + resumo, 905, 290, 14, APAGADO);
        DrawLineEx({ 365, 316 }, { 1075, 316 }, 1.6f, { 74, 93, 113, 180 });
        texto("SALAS NA REDE", 365, 330, 16, OURO);
        std::string entrarEm, nomeDaSala;
        const int MAX_LINHAS = 5;
        for (int i = 0; i < (int)salas.size() && i < MAX_LINHAS; i++) {
            auto& s = salas[i];
            Rectangle r{ 365, 356.0f + i * 56, 710, 50 };
            bool livre = s.versaoCerta && s.jogadores < Multi::MAX_JOGADORES;
            bool sobre = mouseSobre(r) && livre;
            painel(r, sobre ? PAINEL2 : PAINEL, sobre ? CIANO : Color{ 65, 88, 113, 255 });
            iconeDoElemento(s.elemento, r.x + 14, r.y + 11, 3.0f);
            texto("Sala de " + s.nome, r.x + 52, r.y + 6, 21, s.versaoCerta ? TEXTO : APAGADO);
            std::string detalhe = s.versaoCerta
                                      ? std::to_string(s.jogadores) + "/4 jogadores  |  " +
                                            (s.comecou ? "em andamento, andar " + std::to_string(s.andar) : std::string("na sala de espera")) +
                                            "  |  " + ipParaTexto(s.ip)
                                      : std::string("versão diferente do jogo: atualize os dois para a mesma");
            texto(detalhe, r.x + 52, r.y + 29, 15, s.versaoCerta ? APAGADO : PERIGO);
            if (livre) texto("ENTRAR >", r.x + r.width - 104, r.y + 15, 19, sobre ? CIANO : OURO);
            else if (s.versaoCerta) texto("CHEIA", r.x + r.width - 80, r.y + 15, 19, PERIGO);
            if (sobre && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                entrarEm = ipParaTexto(s.ip);
                nomeDaSala = "Sala de " + s.nome;
            }
        }
        if (salas.empty()) {
            int pontos = (int)(agora * 2) % 4;
            textoCentro("Procurando salas" + std::string(pontos, '.'), 720, 400, 21, TEXTO);
            textoCentro("Quem vai jogar precisa estar na mesma rede (Wi-Fi da casa ou rede do Radmin VPN).", 720, 432, 16, APAGADO);
        }
        // Reserva: entrar digitando o IP.
        DrawLineEx({ 365, 662 }, { 1075, 662 }, 1.6f, { 74, 93, 113, 180 });
        texto("Não achou a sala? Digite o IP de quem criou:", 365, 674, 16, APAGADO);
        Rectangle campo{ 365, 698, 470, 50 };
        painel(campo, PAINEL2, editar ? CIANO : APAGADO);
        textoCentro(ip.empty() && !editar ? "ex.: 26.117.96.64" : ip + (editar && std::fmod(agora, 1.0) < .5 ? "|" : ""),
                    campo.x + campo.width / 2, campo.y + 11, 25, ip.empty() && !editar ? APAGADO : TEXTO);
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) editar = mouseSobre(campo);
        bool entrar = botao({ 850, 698, 225, 50 }, "ENTRAR");
        bool voltar = botao({ 560, 768, 320, 52 }, "VOLTAR");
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
        if (criar) sair = criarSala(jogo, false);
        else if (continuarSalva) sair = criarSala(jogo, true);
        else if (!entrarEm.empty()) sair = entrarNaSala(jogo, entrarEm, nomeDaSala);
        else if (entrar) sair = entrarNaSala(jogo, ip, "Sala em " + ip);
        if (criar || continuarSalva || !entrarEm.empty() || entrar) {
            salas.clear();
            perguntarEm = 0;
            tocarMusica(MUSICA_MENU);
            definirDificuldade(dificuldade);
        }
    }
    fechar(busca);
    definirCorDoHeroi({ 95, 170, 202, 255 });
    return sair;
}
