// multi.cpp
// -----------------------------------------------------------------------------
// v1.36: os participantes do multiplayer (ver multi.h).
// -----------------------------------------------------------------------------
#include "multi.h"
#include "terminal.h"
#include "som.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace Multi {

namespace {
Sessao S;

// Troca a vez guardada "v" com a que está no Jogo e no Combate.
void trocar(Jogo& jogo, Vez& v) {
    using std::swap;
    swap(jogo.jogador, v.jogador);
    swap(Combate::estado().heroi, v.heroi);
    swap(jogo.linhaDeVisao, v.linhaDeVisao);
    swap(jogo.visivel, v.visivel);
    swap(jogo.luz, v.luz);
    swap(jogo.luzDeTocha, v.luzDeTocha);
    swap(jogo.distanciaAteJogador, v.distanciaAteJogador);
    swap(jogo.esperaDoJogadorMs, v.esperaDoJogadorMs);
    swap(jogo.descansando, v.descansando);
    swap(jogo.furtivo, v.furtivo);
    swap(jogo.furtivoLigado, v.furtivoLigado);
    swap(jogo.msDeDescanso, v.msDeDescanso);
    swap(jogo.segundosDeDescanso, v.segundosDeDescanso);
    swap(jogo.mensagensDoTurno, v.mensagensDoTurno);
    swap(jogo.historico, v.historico);
    swap(jogo.tiposDoHistorico, v.tiposDoHistorico);
    swap(jogo.tipoDoTurno, v.tipoDoTurno);
    swap(jogo.faixa, v.faixa);
    swap(jogo.tipoDaFaixa, v.tipoDaFaixa);
    swap(jogo.faixaAte, v.faixaAte);
    swap(jogo.chefeAVista, v.chefeAVista);
}
}  // namespace

Sessao& sessao() { return S; }
bool ligado() { return S.ligado; }
int ativo() { return S.ativo; }
int local() { return S.local; }
bool ocupado(int k) {
    if (!S.ligado) return k == 0;
    return k >= 0 && k < MAX_JOGADORES && S.p[k].ocupado;
}
bool ativoRemoto() { return S.ligado && S.p[S.ativo].remoto; }

void ligar(Jogo& jogo, int local) {
    (void)jogo;
    S = Sessao();
    S.ligado = true;
    S.ativo = S.local = local;
    S.p[local].ocupado = true;
}

void desligar() {
    S = Sessao();
}

void ativar(Jogo& jogo, int k) {
    if (!S.ligado || k == S.ativo || k < 0 || k >= MAX_JOGADORES) return;
    // A vaga do ativo guarda o que está no Jogo; depois o Jogo recebe a de k.
    trocar(jogo, S.p[S.ativo].vez);
    trocar(jogo, S.p[k].vez);
    S.ativo = k;
}

Jogador& jogadorDe(Jogo& jogo, int k) {
    if (!S.ligado || k == S.ativo) return jogo.jogador;
    return S.p[k].vez.jogador;
}
const Jogador& jogadorDe(const Jogo& jogo, int k) {
    if (!S.ligado || k == S.ativo) return jogo.jogador;
    return S.p[k].vez.jogador;
}
Combate::Heroi& heroiDe(int k) {
    if (!S.ligado || k == S.ativo) return Combate::estado().heroi;
    return S.p[k].vez.heroi;
}
Vez& vezGuardada(int k) { return S.p[k].vez; }

bool caido(int k) { return S.ligado && k >= 0 && k < MAX_JOGADORES && S.p[k].caido; }

// Quem conta como "de pé" na casa: ocupado, não caído.
static bool dePe(int k) {
    if (!S.ligado) return k == 0;
    return S.p[k].ocupado && !S.p[k].caido;
}

int heroiEm(const Jogo& jogo, int x, int y, int menos) {
    for (int k = 0; k < MAX_JOGADORES; k++) {
        if (k == menos || !dePe(k)) continue;
        const Jogador& j = jogadorDe(jogo, k);
        if (j.x == x && j.y == y) return k;
    }
    return -1;
}
bool algumHeroiEm(const Jogo& jogo, int x, int y) { return heroiEm(jogo, x, y) >= 0; }

bool heroiNaCasa(const Jogo& jogo, int x, int y) {
    for (int k = 0; k < MAX_JOGADORES; k++) {
        if (!ocupado(k)) continue;
        const Jogador& j = jogadorDe(jogo, k);
        if (j.x == x && j.y == y) return true;
    }
    return false;
}

bool heroiPerto(const Jogo& jogo, int x, int y, int raio) {
    for (int k = 0; k < MAX_JOGADORES; k++) {
        if (!dePe(k)) continue;
        const Jogador& j = jogadorDe(jogo, k);
        if (std::abs(j.x - x) <= raio && std::abs(j.y - y) <= raio) return true;
    }
    return false;
}

int maisPerto(const Jogo& jogo, float x, float y) {
    (void)jogo;
    int melhor = -1;
    float menor = 1e9f;
    for (int k = 0; k < MAX_JOGADORES; k++) {
        if (!dePe(k)) continue;
        const Combate::Heroi& h = heroiDe(k);
        float d = std::hypot(h.x - x, h.y - y);
        if (d < menor) { menor = d; melhor = k; }
    }
    return melhor < 0 ? S.ativo : melhor;
}

int alvoDoMonstro(const Jogo& jogo, int x, int y) {
    if (!S.ligado) return 0;
    int melhor = -1;
    long long menor = (long long)1e18;
    for (int k = 0; k < MAX_JOGADORES; k++) {
        if (!dePe(k)) continue;
        const int (*dist)[MAPA_LARGURA] = (k == S.ativo) ? jogo.distanciaAteJogador : S.p[k].vez.distanciaAteJogador;
        const Combate::Heroi& h = heroiDe(k);
        long long d = (long long)dist[y][x] * 1000 + (long long)(std::hypot(h.x - x, h.y - y) * 10);
        if (d < menor) { menor = d; melhor = k; }
    }
    return melhor < 0 ? S.ativo : melhor;
}

bool alguemDePe(const Jogo& jogo) {
    (void)jogo;
    for (int k = 0; k < MAX_JOGADORES; k++) if (dePe(k)) return true;
    return false;
}

bool shiftDoAtivo() {
    if (S.ligado && S.ativo != S.local) return S.p[S.ativo].shift;
    return shiftSegurado();
}

void atualizarVisaoDeTodos(Jogo& jogo) {
    if (!S.ligado) { atualizarVisao(jogo); return; }
    paraCada(jogo, [&](int) { atualizarVisao(jogo); });
}

int quantos() {
    if (!S.ligado) return 1;
    int n = 0;
    for (int k = 0; k < MAX_JOGADORES; k++) n += S.p[k].ocupado;
    return n;
}

int nivelDoGrupo(const Jogo& jogo) {
    if (!S.ligado) return jogo.jogador.nivel;
    int soma = 0, n = 0;
    for (int k = 0; k < MAX_JOGADORES; k++)
        if (S.p[k].ocupado) { soma += jogadorDe(jogo, k).nivel; n++; }
    return n > 0 ? (soma + n - 1) / n : jogo.jogador.nivel;
}

// Levanta o caído c (o colega r segurou E perto dele).
static void levantar(Jogo& jogo, int c, int r) {
    std::string quem = jogadorDe(jogo, r).nome;
    Como como(jogo, c);
    Participante& p = S.p[c];
    p.caido = false;
    p.resgate = 0;
    Jogador& j = jogo.jogador;
    j.vida = std::max(1, j.vidaMaxima / 2);
    Combate::reiniciarHeroi(jogo, 2.0f);
    tocarSom(SOM_CURA);
    {
        ParaTodos t;
        adicionarMensagem(jogo, quem + " levantou " + j.nome + "!", MSG_BOA);
    }
    atualizarVisao(jogo);
}

void depoisDoTempo(Jogo& jogo, int ms) {
    if (!S.ligado || jogo.morto || jogo.venceu) return;
    float dt = ms / 1000.0f;
    for (int c = 0; c < MAX_JOGADORES; c++) {
        Participante& p = S.p[c];
        if (!p.ocupado || !p.caido) continue;
        const Combate::Heroi& hc = heroiDe(c);
        int quem = -1;
        for (int k = 0; k < MAX_JOGADORES; k++) {
            if (k == c || !dePe(k) || !S.p[k].interagir) continue;
            const Combate::Heroi& hk = heroiDe(k);
            if (std::hypot(hk.x - hc.x, hk.y - hc.y) <= DISTANCIA_DO_RESGATE) { quem = k; break; }
        }
        if (quem < 0) {
            p.resgate = std::max(0.0f, p.resgate - 2 * dt);   // soltou: o progresso volta
            continue;
        }
        p.resgate += dt;
        if (p.resgate >= TEMPO_DO_RESGATE) levantar(jogo, c, quem);
    }
}

std::string nomeDoAtivo(const Jogo& jogo) { return jogo.jogador.nome; }

namespace { bool anunciando = false; }
bool paraTodos() { return anunciando; }
ParaTodos::ParaTodos() : antes(anunciando) { anunciando = true; }
ParaTodos::~ParaTodos() { anunciando = antes; }

void mensagemParaTodos(Jogo& jogo, const std::string& texto, int tipo) {
    bool antes = anunciando;
    anunciando = false;
    paraCada(jogo, [&](int) { adicionarMensagem(jogo, texto, (TipoMensagem)tipo); });
    anunciando = antes;
}

void guardarParaARede(const std::string& texto, int tipo) {
    if (!S.ligado || !S.p[S.ativo].remoto) return;
    S.p[S.ativo].caixaDeSaida.push_back({ texto, tipo });
}

}  // namespace Multi
