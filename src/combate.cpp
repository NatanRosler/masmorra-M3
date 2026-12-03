// combate.cpp
// -----------------------------------------------------------------------------
// v1.33: o combate de ação do solo (ver combate.h).
// -----------------------------------------------------------------------------
#include "combate.h"
#include "jogo.h"
#include "itens.h"
#include "aleatorio.h"
#include "som.h"
#include "tela.h"
#include "dificuldade.h"
#include "sala_do_chefe.h"
#include "bestiario.h"
#include "conquistas.h"
#include "loja.h"
#include "dicas.h"
#include "tema.h"
#include "multi.h"
#include <algorithm>
#include <cmath>
#include <string>

namespace Combate {

const char* const FALAS_DOS_CHEFES[NUM_FALAS_DOS_CHEFES] = {
    "Você... me FERIU? Agora você vai conhecer as profundezas!",
    "Mais guardas! AGORA!",
    "GRRR... a casca... PARTIU!",
    "Desçam, meus filhos!",
    "Levante-se, servo!",
};

namespace {

Estado E;

// O ataque dos monstros no combate de ação, em % do da ficha (equilíbrio,
// ver tests/equilibrio.cpp).
const int ATAQUE_NO_COMBATE_DE_ACAO = 140;
// Quanto o monstro espera entre um golpe e outro: RECARGA_MINIMA + um sorteio
// até RECARGA_SORTEADA (segundos; os rápidos e os chefes esperam menos).
const float RECARGA_MINIMA = 1.0f, RECARGA_SORTEADA = 0.6f;
bool heroiCaiuAgora = false;   // o herói desmaiou neste quadro: o resto do quadro para

int casa(float v) { return (int)std::floor(v + 0.5f); }
float sorteio(Jogo& jogo) { return sortear(jogo.sorte, 0, 9999) / 10000.0f; }

void emitir(Evento ev) {
    ev.id = ++E.ultimoEvento;
    ev.heroi = Multi::ativo();
    E.eventos[ev.id % MAX_EVENTOS] = ev;
}

std::string maiuscula(std::string s) {
    if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = (char)(s[0] - 'a' + 'A');
    return s;
}

bool doGrupoDoChefe(const Monstro& m) {
    return m.guarda || (tipoDe(m).especial & (CHEFE | MINI_CHEFE));
}
bool ehChefe(const Monstro& m) { return (tipoDe(m).especial & (CHEFE | MINI_CHEFE)) != 0; }

// ---- Fichas de luta (nível, ataque, defesa, precisão, esquiva, crítico) -------
struct Ficha {
    int nivel = 1, ataque = 1, defesa = 1, precisao = 0, esquiva = 0, critico = 0, arma = -1;
    Elemento elemento = NORMAL;
    int semBonus[2] = {-1, -1};
};

Ficha fichaDoHeroi(const Jogo& jogo) {
    const Jogador& j = jogo.jogador;
    Ficha f;
    f.nivel = j.nivel;
    f.ataque = j.ataque;
    f.defesa = j.defesa;
    f.precisao = j.precisaoExtra;
    f.esquiva = j.esquiva;
    f.critico = j.criticoExtra;
    f.arma = j.arma ? j.arma->elemento : -1;
    f.elemento = j.elemento;
    return f;
}

// Os golpes do monstro na luta (o Golem sem a casca usa os de magma).
void golpesNaLuta(const Jogo& jogo, int i, int golpes[MAX_GOLPES], int& n, int* semBonus = nullptr) {
    const Monstro& m = andarAtual(jogo).monstros[i];
    if (E.monstros[i].cascaQuebrada) {
        static const int MAGMA[4] = { G_LABAREDA, G_INFERNO, G_ESMAGAR, G_BRASA };
        n = 4;
        for (int s = 0; s < 4; s++) golpes[s] = MAGMA[s];
        if (semBonus) semBonus[0] = semBonus[1] = -1;
        return;
    }
    golpesDoMonstro(m, golpes, n, semBonus);
}

Ficha fichaDoMonstro(const Jogo& jogo, int i) {
    const Monstro& m = andarAtual(jogo).monstros[i];
    const TipoMonstro& t = tipoDe(m);
    Ficha f;
    f.nivel = m.nivel;
    f.elemento = (Elemento)elementoDoMonstro(jogo, i);
    f.ataque = atributoPeloNivel(t.baseAtaque, m.nivel) * dificuldadeAtual().ataqueDosMonstros / 100;
    if (t.especial & MINI_CHEFE) f.ataque = f.ataque * ataqueDoMiniChefe(salaDoMiniChefe(m.tipo)) / 100;
    // O ambiente fortalece um elemento (Água na caverna, Trevas na cripta, Fogo no vulcão).
    f.ataque = f.ataque * bonusDoAmbiente(jogo.andar, f.elemento) / 100;
    f.ataque = f.ataque * ATAQUE_NO_COMBATE_DE_ACAO / 100;
    f.defesa = atributoPeloNivel(t.baseDefesa, m.nivel);
    if (E.monstros[i].cascaQuebrada) f.defesa = f.defesa * 7 / 10;
    f.esquiva = esquivaDoMonstro(m);
    int golpes[MAX_GOLPES], n = 0;
    golpesNaLuta(jogo, i, golpes, n, f.semBonus);
    return f;
}

// A fórmula de dano (a mesma dos Pokémon clássicos, ver golpes.h), com os
// efeitos de tempo real.
int calcularDano(Jogo& jogo, const Ficha& a, const EfeitoDeStatus& ea, const Ficha& b,
                 const EfeitoDeStatus& eb, int golpe, bool certeiro, bool& critico, int& efic) {
    const Golpe& g = GOLPES[golpe];
    int defesa = std::max(1, b.defesa);
    long long dano = ((2LL * a.nivel / 5 + 2) * g.poder * a.ataque / defesa) / 50 + 2;
    bool proprio = g.elemento == a.elemento && golpe != a.semBonus[0] && golpe != a.semBonus[1];
    if (proprio) dano = dano * (100 + BONUS_DO_PROPRIO_ELEMENTO) / 100;
    if (ea.status == QUEIMADO) dano = dano * 3 / 4;
    efic = eficacia(g.elemento, b.elemento);
    dano = dano * efic / 2;
    if (g.elemento == a.arma) dano = dano * 5 / 4;
    critico = certeiro || sortear(jogo.sorte, 1, 100) <= 6 + a.critico;
    if (critico) dano = dano * 3 / 2;
    dano = dano * sortear(jogo.sorte, 85, 100) / 100;
    if (ea.ataqueBaixo > 0) dano = dano * 2 / 3;
    if (ea.forte > 0) dano = dano * 4 / 3;
    if (eb.defesaBaixa > 0) dano = dano * 4 / 3;
    if (eb.resistente > 0) dano = dano * 2 / 3;
    if (efic == 0) return 0;
    return (int)std::max(1LL, dano);
}

// ---- Status ------------------------------------------------------------------------
Status statusDoEfeito(EfeitoGolpe e) {
    switch (e) {
        case ENVENENAR: return ENVENENADO; case ADORMECER: return ADORMECIDO; case PARALISAR: return PARALISADO;
        case QUEIMAR: return QUEIMADO; case CONGELAR: return CONGELADO; case OFUSCAR: return OFUSCADO;
        case ATORDOAR: return ATORDOADO; case PRENDER: return PRESO; default: return SEM_STATUS;
    }
}
bool imune(int status, Elemento e) {
    return (status == ENVENENADO && e == VENENO) || (status == QUEIMADO && e == FOGO) ||
           (status == CONGELADO && e == GELO) || (status == PARALISADO && e == RAIO) ||
           (status == OFUSCADO && e == LUZ);
}
float duracaoDoStatus(int s, bool heroi, bool chefe) {
    float d = 0;
    switch (s) {
        case QUEIMADO: d = 4; break;
        case ENVENENADO: d = 6; break;
        case CONGELADO: d = heroi ? 1.2f : 1.5f; break;
        case PARALISADO: d = 4; break;
        case ADORMECIDO: d = heroi ? 3 : 4; break;
        case ATORDOADO: d = 0.8f; break;
        case PRESO: d = 2; break;
        case OFUSCADO: d = 5; break;
    }
    if (chefe && (s == ADORMECIDO || s == CONGELADO || s == ATORDOADO)) d /= 2;
    return d;
}
// Parado de verdade: não anda nem ataca.
bool imobilizado(const EfeitoDeStatus& e) {
    return e.status == ADORMECIDO || e.status == CONGELADO || e.status == ATORDOADO || e.travado > 0;
}

Monstro& monstro(Jogo& jogo, int i) { return andarAtual(jogo).monstros[i]; }

// Códigos de EV_STATUS que não são um Status: os textos que sobem.
enum { ST_ATAQUE_BAIXO = 100, ST_DEFESA_BAIXA, ST_SEMENTE, ST_ATAQUE_ALTO, ST_DEFESA_ALTA, ST_FOCO,
       ST_DEGELO, ST_APAGOU, ST_SOLTOU, ST_ACORDOU, ST_FURIOSO, ST_ETER };

void eventoDeStatus(int codigo, bool noHeroi, int quem, float x, float y) {
    Evento ev;
    ev.tipo = EV_STATUS;
    ev.valor = codigo;
    ev.noHeroi = noHeroi;
    ev.quem = quem;
    ev.x = x;
    ev.y = y;
    emitir(ev);
}

// Põe um status. Devolve false se não pegou (já tem outro, ou é imune).
bool aplicarStatus(Jogo& jogo, EfeitoDeStatus& ef, int s, Elemento elemento, bool heroi, bool chefe,
                   int quem, float x, float y) {
    if (s == SEM_STATUS || ef.status != SEM_STATUS || imune(s, elemento)) return false;
    // O chefe furioso não dorme nem congela.
    if (!heroi && quem >= 0 && (s == ADORMECIDO || s == CONGELADO) && E.monstros[quem].furioso &&
        (tipoDe(andarAtual(jogo).monstros[quem]).especial & CHEFE)) {
        eventoDeStatus(ST_FURIOSO, false, quem, x, y);
        return false;
    }
    ef.status = s;
    ef.tempo = ef.total = duracaoDoStatus(s, heroi, chefe);
    ef.tique = 0;
    ef.travado = 0;
    Som som = SOM_PARALISIA;
    if (s == ENVENENADO) som = SOM_VENENO;
    if (s == ADORMECIDO) som = SOM_SONO;
    if (s == QUEIMADO) som = SOM_QUEIMADO;
    if (s == CONGELADO) som = SOM_CONGELADO;
    if (s == OFUSCADO) som = SOM_OFUSCADO;
    if (s == ATORDOADO || s == PRESO) som = SOM_ATORDOADO;
    tocarSom(som);
    eventoDeStatus(s, heroi, quem, x, y);
    if (heroi) {
        static const char* FRASES[] = { "", "Você foi envenenado!", "Você caiu no sono!", "Você ficou paralisado!",
                                        "Você está pegando fogo!", "Você congelou!", "Você ficou ofuscado!",
                                        "Você ficou atordoado!", "Você ficou preso!" };
        adicionarMensagem(jogo, FRASES[s], MSG_PERIGO);
        mostrarDica(jogo, DICA_STATUS);
    }
    if (!heroi && quem >= 0 && imobilizado(ef)) {   // o golpe que ele marcava se perde
        E.monstros[quem].preparando = 0;
        E.monstros[quem].golpeAtual = -1;
    }
    return true;
}

// O efeito de um golpe (de status, ou a chance extra de um golpe com dano) no alvo.
// alvo: -1 = o herói; i = o monstro i. atacante: -1 = o herói; i = o monstro i.
void efeitoNoAlvo(Jogo& jogo, int golpe, int alvo, int atacante) {
    const Golpe& g = GOLPES[golpe];
    bool noHeroi = alvo < 0;
    EfeitoDeStatus& ef = noHeroi ? E.heroi.efeito : E.monstros[alvo].efeito;
    Elemento el = noHeroi ? jogo.jogador.elemento : (Elemento)elementoDoMonstro(jogo, alvo);
    bool chefe = !noHeroi && ehChefe(monstro(jogo, alvo));
    float x = noHeroi ? E.heroi.x : (float)monstro(jogo, alvo).x;
    float y = noHeroi ? E.heroi.y : (float)monstro(jogo, alvo).y;
    switch (g.efeito) {
        case BAIXA_ATAQUE:
            ef.ataqueBaixo = 6;
            eventoDeStatus(ST_ATAQUE_BAIXO, noHeroi, alvo, x, y);
            break;
        case BAIXA_DEFESA:
            ef.defesaBaixa = 6;
            eventoDeStatus(ST_DEFESA_BAIXA, noHeroi, alvo, x, y);
            break;
        case SANGUESSUGA:
            if (el == PLANTA || ef.semente > 0) break;
            ef.semente = 8;
            ef.sementeDe = atacante >= 0 ? atacante : -1 - Multi::ativo();   // herói k: -1 - k
            ef.tiqueDaSemente = 0;
            tocarSom(SOM_FOLHAS);
            eventoDeStatus(ST_SEMENTE, noHeroi, alvo, x, y);
            break;
        default:
            aplicarStatus(jogo, ef, statusDoEfeito(g.efeito), el, noHeroi, chefe, alvo, x, y);
            break;
    }
}

// Cura a vida (e, nas curas que tiram o status, o status também).
void curarHeroi(Jogo& jogo, int quanto) {
    Jogador& j = jogo.jogador;
    int antes = j.vida;
    j.vida = std::min(j.vidaMaxima, j.vida + std::max(0, quanto));
    if (j.vida > antes) {
        Evento ev;
        ev.tipo = EV_CURA;
        ev.noHeroi = true;
        ev.x = E.heroi.x;
        ev.y = E.heroi.y;
        ev.valor = j.vida - antes;
        emitir(ev);
    }
}
void curarMonstro(Jogo& jogo, int i, int quanto) {
    Monstro& m = monstro(jogo, i);
    int maximo = vidaMaximaDoMonstro(m);
    int antes = m.vida;
    m.vida = std::min(maximo, m.vida + std::max(0, quanto));
    if (m.vida > antes) {
        Evento ev;
        ev.tipo = EV_CURA;
        ev.quem = i;
        ev.x = (float)m.x;
        ev.y = (float)m.y;
        ev.valor = m.vida - antes;
        emitir(ev);
    }
}

void eventoDeDano(int golpe, bool noHeroi, int quem, float x, float y, int valor, int efic, bool critico) {
    Evento ev;
    ev.tipo = EV_DANO;
    ev.golpe = golpe;
    ev.noHeroi = noHeroi;
    ev.quem = quem;
    ev.x = x;
    ev.y = y;
    ev.valor = valor;
    ev.efic = efic;
    ev.critico = critico;
    emitir(ev);
}

void heroiCaiu(Jogo& jogo);
void derrotar(Jogo& jogo, int i, int elementoDoGolpe);

// O tempo passando num efeito: dano do fogo e do veneno, a semente, as
// travadas da paralisia e o fim de cada efeito. "vida" é a vida de quem tem.
void passarOTempo(Jogo& jogo, EfeitoDeStatus& ef, int& vida, int vidaMaxima, bool heroi, int quem,
                  float x, float y, float dt) {
    ef.ataqueBaixo = std::max(0.0f, ef.ataqueBaixo - dt);
    ef.defesaBaixa = std::max(0.0f, ef.defesaBaixa - dt);
    ef.forte = std::max(0.0f, ef.forte - dt);
    ef.resistente = std::max(0.0f, ef.resistente - dt);
    ef.travado = std::max(0.0f, ef.travado - dt);
    if (ef.status != SEM_STATUS) {
        ef.tempo -= dt;
        if (ef.status == QUEIMADO || ef.status == ENVENENADO) {
            ef.tique += dt;
            while (ef.tique >= 1.0f && vida > 0) {
                ef.tique -= 1.0f;
                int d = std::max(1, vidaMaxima * (ef.status == QUEIMADO ? 2 : 3) / 100);
                if (heroi && ef.status == ENVENENADO) d = std::min(d, vida - 1);   // o veneno não derruba o herói
                if (d <= 0) continue;
                vida -= d;
                if (ef.status == ENVENENADO) tocarSom(SOM_VENENO);
                eventoDeDano(-ef.status, heroi, quem, x, y, d, 2, false);
            }
        } else if (ef.status == PARALISADO) {
            ef.tique += dt;
            if (ef.tique >= 1.2f) {
                ef.tique = 0;
                if (chance(jogo.sorte, 35)) ef.travado = 0.5f;
            }
        }
        if (ef.tempo <= 0) {
            if (ef.status == CONGELADO) {
                tocarSom(SOM_DEGELO);
                eventoDeStatus(ST_DEGELO, heroi, quem, x, y);
            }
            ef.status = SEM_STATUS;
            ef.tempo = 0;
        }
    }
    if (ef.semente > 0) {
        ef.semente -= dt;
        ef.tiqueDaSemente += dt;
        while (ef.tiqueDaSemente >= 1.0f && vida > 0) {
            ef.tiqueDaSemente -= 1.0f;
            int d = std::max(1, vidaMaxima / 16);
            if (heroi) d = std::min(d, vida - 1);
            if (d <= 0) continue;
            vida -= d;
            eventoDeDano(-100, heroi, quem, x, y, d, 2, false);
            // Quem plantou recupera a vida que a semente sugou.
            if (ef.sementeDe < 0) {   // o herói que plantou (-1 - k)
                Multi::Como c(jogo, -1 - ef.sementeDe);
                curarHeroi(jogo, d);
            }
            else if (ef.sementeDe < andarAtual(jogo).numMonstros && monstro(jogo, ef.sementeDe).vivo)
                curarMonstro(jogo, ef.sementeDe, d);
        }
        if (ef.semente <= 0) ef.semente = 0;
    }
}

// ---- Golpes do herói ---------------------------------------------------------------
// Um golpe do herói (ou um projétil dele) acerta o monstro i.
void acertarMonstro(Jogo& jogo, int i, int golpe, bool certeiro) {
    Jogador& j = jogo.jogador;
    Heroi& h = E.heroi;
    Monstro& m = monstro(jogo, i);
    MonstroEmCombate& mc = E.monstros[i];
    if (!m.vivo) return;
    const Golpe& g = GOLPES[golpe];
    float x = (float)m.x, y = (float)m.y;
    // Pego dormindo (ou desprevenido, com o herói furtivo): crítico e não erra.
    bool surpresa = !doGrupoDoChefe(m) && (m.estado == DORMINDO || (m.estado == VAGANDO && jogo.furtivo));
    registrarAvistado(jogo, m, true);   // o bestiário mostra o elemento a partir daqui
    mc.ultimoHeroi = Multi::ativo();    // v1.36: o XP vai para quem derrubar
    auto acordar = [&]() {
        if (m.estado != FUGINDO) m.estado = CACANDO;
        m.turnosSemVerJogador = 0;
        m.turnosDeTregua = 0;
    };
    if (!surpresa) {
        int acerto = g.precisao + j.precisaoExtra - esquivaDoMonstro(m) - (h.efeito.status == OFUSCADO ? 20 : 0);
        acerto = std::clamp(acerto, 10, 100);
        if (sortear(jogo.sorte, 1, 100) > acerto) {
            Evento ev;
            ev.tipo = EV_ERROU;
            ev.golpe = golpe;
            ev.quem = i;
            ev.x = x;
            ev.y = y;
            emitir(ev);
            tocarSom(SOM_ERROU);
            acordar();
            return;
        }
    } else {
        ganharConquista(jogo, C_NA_SURDINA);
        Evento ev;
        ev.tipo = EV_SURPRESA;
        ev.quem = i;
        ev.x = x;
        ev.y = y;
        emitir(ev);
    }
    if (g.poder <= 0) {   // golpe de status: só o efeito
        efeitoNoAlvo(jogo, golpe, i, -1);
        if (mc.efeito.status != ADORMECIDO) acordar();
        return;
    }
    acordar();
    Ficha a = fichaDoHeroi(jogo), b = fichaDoMonstro(jogo, i);
    int vezes = g.efeito == DOIS_GOLPES ? 2 : g.efeito == TRES_GOLPES ? 3 : 1;
    int total = 0;
    for (int v = 0; v < vezes && m.vida > 0; v++) {
        bool critico;
        int efic;
        int d = calcularDano(jogo, a, h.efeito, b, mc.efeito, golpe, certeiro || surpresa, critico, efic);
        if (mc.efeito.status == ADORMECIDO) mc.efeito.status = SEM_STATUS;   // apanhou: acorda
        if (g.elemento == FOGO && mc.efeito.status == CONGELADO) {
            mc.efeito.status = SEM_STATUS;
            tocarSom(SOM_DEGELO);
            eventoDeStatus(ST_DEGELO, false, i, x, y);
        }
        m.vida = std::max(0, m.vida - d);
        total += d;
        mc.levouDano = 0.25f;
        eventoDeDano(golpe, false, i, x, y, d, efic, critico);
        tocarSom(critico ? SOM_CRITICO : efic > 2 ? SOM_SUPER_EFICAZ : SOM_GOLPE);
    }
    if (m.vida > 0 && g.chanceDoEfeito > 0 && g.efeito != DRENAR && g.efeito != CURAR &&
        sortear(jogo.sorte, 1, 100) <= g.chanceDoEfeito)
        efeitoNoAlvo(jogo, golpe, i, -1);
    if (g.efeito == DRENAR && total > 0) curarHeroi(jogo, total / 2);
    // A arma elemental (v1.23): Planta cura, Trevas suga, as outras às vezes
    // põem o status do elemento.
    int arma = j.arma ? j.arma->elemento : -1;
    if (arma == PLANTA && g.elemento == PLANTA && total > 0) curarHeroi(jogo, std::max(1, j.vidaMaxima / 20));
    else if (arma == TREVAS && total > 0) curarHeroi(jogo, std::max(1, total / 10));
    else if (arma >= 0 && m.vida > 0 && total > 0 && sortear(jogo.sorte, 1, 100) <= 10) {
        bool chefe = ehChefe(m);
        switch (arma) {
            case FOGO: aplicarStatus(jogo, mc.efeito, QUEIMADO, (Elemento)elementoDoMonstro(jogo, i), false, chefe, i, x, y); break;
            case VENENO: aplicarStatus(jogo, mc.efeito, ENVENENADO, (Elemento)elementoDoMonstro(jogo, i), false, chefe, i, x, y); break;
            case PEDRA: aplicarStatus(jogo, mc.efeito, ATORDOADO, (Elemento)elementoDoMonstro(jogo, i), false, chefe, i, x, y); break;
            case GELO: aplicarStatus(jogo, mc.efeito, CONGELADO, (Elemento)elementoDoMonstro(jogo, i), false, chefe, i, x, y); break;
            case RAIO: aplicarStatus(jogo, mc.efeito, PARALISADO, (Elemento)elementoDoMonstro(jogo, i), false, chefe, i, x, y); break;
            case LUZ: aplicarStatus(jogo, mc.efeito, OFUSCADO, (Elemento)elementoDoMonstro(jogo, i), false, chefe, i, x, y); break;
            case AGUA: mc.efeito.defesaBaixa = 6; eventoDeStatus(ST_DEFESA_BAIXA, false, i, x, y); break;
            default: break;
        }
    }
    if (m.vida <= 0) derrotar(jogo, i, g.elemento);
}

// O golpe que o herói usa em si mesmo: Escudo, Muralhas, Grito de Guerra, Foco, curas.
void golpeEmSi(Jogo& jogo, int golpe) {
    Heroi& h = E.heroi;
    const Golpe& g = GOLPES[golpe];
    switch (g.efeito) {
        case SOBE_DEFESA:
            if (golpe == G_ESCUDO) h.escudoErguido = 4;
            else h.efeito.resistente = 6;
            tocarSom(SOM_BLOQUEIO);
            eventoDeStatus(ST_DEFESA_ALTA, true, -1, h.x, h.y);
            break;
        case SOBE_ATAQUE:
            h.efeito.forte = 8;
            tocarSom(SOM_CRITICO);
            eventoDeStatus(ST_ATAQUE_ALTO, true, -1, h.x, h.y);
            break;
        case FOCO:
            h.focado = true;
            eventoDeStatus(ST_FOCO, true, -1, h.x, h.y);
            break;
        case CURAR: {
            tocarSom(SOM_CURA);
            curarHeroi(jogo, std::max(1, jogo.jogador.vidaMaxima * std::max(20, g.chanceDoEfeito) / 100));
            if (h.efeito.status != SEM_STATUS) {   // Bolha Curativa e Cura de Luz tiram o status
                h.efeito.status = SEM_STATUS;
                h.efeito.semente = 0;
            }
            break;
        }
        default: break;
    }
}

// ---- Golpes dos monstros -----------------------------------------------------------
void acertarHeroi(Jogo& jogo, int i, int golpe) {
    Jogador& j = jogo.jogador;
    Heroi& h = E.heroi;
    if (heroiCaiuAgora || j.vida <= 0 || h.invencivel > 0 || h.rolando > 0) return;   // rolando: desviou
    Monstro& m = monstro(jogo, i);
    MonstroEmCombate& mc = E.monstros[i];
    const Golpe& g = GOLPES[golpe];
    Evento ev;
    ev.golpe = golpe;
    ev.quem = i;
    ev.noHeroi = true;
    ev.x = h.x;
    ev.y = h.y;
    int acerto = g.precisao - j.esquiva - (mc.efeito.status == OFUSCADO ? 20 : 0);
    acerto = std::clamp(acerto, 10, 100);
    if (sortear(jogo.sorte, 1, 100) > acerto) {
        ev.tipo = EV_ERROU;   // "esquivou!" (Agilidade)
        emitir(ev);
        tocarSom(SOM_ERROU);
        return;
    }
    if (g.poder > 0) {
        int bloqueio = chanceDeBloqueio(j.escudo, h.escudoErguido > 0);
        if (bloqueio > 0 && sortear(jogo.sorte, 1, 100) <= bloqueio) {
            ev.tipo = EV_BLOQUEIO;
            emitir(ev);
            tocarSom(SOM_BLOQUEIO);
            return;
        }
    }
    jogo.descansando = false;
    h.ultimoAtacante = i;
    registrarAvistado(jogo, m, true);   // levou um golpe dele: o elemento fica conhecido
    if (g.poder <= 0) {
        efeitoNoAlvo(jogo, golpe, -1, i);
        return;
    }
    Ficha a = fichaDoMonstro(jogo, i), b = fichaDoHeroi(jogo);
    int vezes = g.efeito == DOIS_GOLPES ? 2 : g.efeito == TRES_GOLPES ? 3 : 1;
    int total = 0;
    for (int v = 0; v < vezes && j.vida > 0; v++) {
        bool critico;
        int efic;
        int d = calcularDano(jogo, a, mc.efeito, b, h.efeito, golpe, false, critico, efic);
        if (h.eter > 0 && d > 0) d = std::max(1, d * (100 - REDUCAO_DO_ETER) / 100);   // o escudo do Éter
        if (h.efeito.status == ADORMECIDO) {
            h.efeito.status = SEM_STATUS;
            eventoDeStatus(ST_ACORDOU, true, -1, h.x, h.y);
        }
        if (g.elemento == FOGO && h.efeito.status == CONGELADO) {
            h.efeito.status = SEM_STATUS;
            tocarSom(SOM_DEGELO);
            eventoDeStatus(ST_DEGELO, true, -1, h.x, h.y);
        }
        j.vida = std::max(0, j.vida - d);
        total += d;
        h.levouDano = 0.3f;
        eventoDeDano(golpe, true, i, h.x, h.y, d, efic, critico);
        tocarSom(critico ? SOM_CRITICO : SOM_DANO);
    }
    if (j.vida > 0 && g.chanceDoEfeito > 0 && g.efeito != DRENAR && g.efeito != CURAR &&
        sortear(jogo.sorte, 1, 100) <= g.chanceDoEfeito)
        efeitoNoAlvo(jogo, golpe, -1, i);
    if (g.efeito == DRENAR && total > 0) curarMonstro(jogo, i, total / 2);
    if (j.vida <= 0) {
        heroiCaiu(jogo);
        return;
    }
    // Com a vida pela metade, a dica do golpe Escudo (se ele souber).
    if (j.vida * 2 < j.vidaMaxima)
        for (int s = 0; s < j.numGolpes; s++)
            if (j.golpes[s] == G_ESCUDO) mostrarDica(jogo, DICA_ESCUDO);
}

// Até onde vai o golpe de um monstro marcado: a área sai de (ax, ay).
void prepararGolpe(Jogo& jogo, int i, int golpe) {
    Monstro& m = monstro(jogo, i);
    MonstroEmCombate& mc = E.monstros[i];
    const Heroi& h = E.heroi;
    Acao::Alcance a = Acao::alcanceDoGolpe(golpe);
    float vx = h.x - m.x, vy = h.y - m.y, d = std::max(0.01f, std::hypot(vx, vy));
    mc.golpeAtual = golpe;
    mc.ax = (float)m.x;
    mc.ay = (float)m.y;
    mc.adx = vx / d;
    mc.ady = vy / d;
    mc.alvoX = mc.ax;
    mc.alvoY = mc.ay;
    if (!golpeEmSiMesmo(golpe) && a.area == Acao::A_CIRCULO && (a.distancia > 0 || a.miraNoMaisPerto)) {
        // Círculos caem em cima do herói (até o alcance).
        float alcance = a.miraNoMaisPerto ? a.alcance : a.distancia + a.raio * 0.5f;
        float t = std::min(d, alcance);
        mc.alvoX = mc.ax + mc.adx * t;
        mc.alvoY = mc.ay + mc.ady * t;
    }
    float aviso = golpeEmSiMesmo(golpe) ? 0.45f : Acao::avisoDoGolpe(golpe);
    mc.preparando = mc.avisoTotal = aviso;
    if (!golpeEmSiMesmo(golpe)) mostrarDica(jogo, DICA_BATALHA);   // a 1a marca vermelha: como funciona
}

float recargaDoMonstro(Jogo& jogo, const Monstro& m) {
    const TipoMonstro& t = tipoDe(m);
    float r = RECARGA_MINIMA + RECARGA_SORTEADA * sorteio(jogo);
    if (t.especial & RAPIDO) r *= 0.75f;
    if (t.especial & (CHEFE | MINI_CHEFE)) r *= 0.8f;
    r = r * dificuldadeAtual().lentidaoDosMonstros / 100.0f;
    if (E.monstros[&m - andarAtual(jogo).monstros].efeito.status == PARALISADO) r *= 1.5f;
    return r;
}

// O golpe que o monstro i estava marcando sai agora.
void soltarGolpe(Jogo& jogo, int i) {
    Monstro& m = monstro(jogo, i);
    MonstroEmCombate& mc = E.monstros[i];
    int golpe = mc.golpeAtual;
    mc.golpeAtual = -1;
    mc.recarga = recargaDoMonstro(jogo, m);
    if (golpe < 0) return;
    registrarGolpe(m.tipo, golpe);   // o bestiário mostra os golpes que a espécie usa
    const Golpe& g = GOLPES[golpe];
    Acao::Alcance a = Acao::alcanceDoGolpe(golpe);
    Evento ev;
    ev.tipo = EV_GOLPE;
    ev.golpe = golpe;
    ev.quem = i;
    ev.x = mc.ax;
    ev.y = mc.ay;
    ev.dx = mc.adx;
    ev.dy = mc.ady;
    ev.tx = mc.alvoX;
    ev.ty = mc.alvoY;
    if (golpeEmSiMesmo(golpe)) {
        emitir(ev);
        if (g.efeito == CURAR) curarMonstro(jogo, i, vidaMaximaDoMonstro(m) * std::max(20, g.chanceDoEfeito) / 100);
        if (g.efeito == SOBE_ATAQUE) { mc.efeito.forte = 8; eventoDeStatus(ST_ATAQUE_ALTO, false, i, ev.x, ev.y); }
        if (g.efeito == SOBE_DEFESA) { mc.efeito.resistente = 6; eventoDeStatus(ST_DEFESA_ALTA, false, i, ev.x, ev.y); }
        return;
    }
    const Mapa& mapa = mapaAtual(jogo);
    if (a.area == Acao::A_PROJETIL) {
        ev.tx = mc.ax + mc.adx * a.alcance;
        ev.ty = mc.ay + mc.ady * a.alcance;
        emitir(ev);
        for (Projetil& t : E.tiros)
            if (!t.ativo) {
                t.ativo = true;
                t.doMonstro = true;
                t.golpe = golpe;
                t.dono = i;
                t.x = mc.ax + mc.adx * 0.3f;
                t.y = mc.ay + mc.ady * 0.3f;
                t.dx = mc.adx;
                t.dy = mc.ady;
                t.restante = std::min(a.alcance, 6.0f);
                break;
            }
        return;
    }
    if (a.area == Acao::A_CIRCULO && (a.distancia > 0 || a.miraNoMaisPerto)) {   // cai onde foi marcado
        emitir(ev);
        a.distancia = 0;
        // v1.36: acerta todos os heróis que estiverem na área.
        Multi::paraCada(jogo, [&](int) {
            const Heroi& hk = E.heroi;
            if (Acao::dentroDaArea(a, mc.alvoX, mc.alvoY, 1, 0, hk.x, hk.y)) acertarHeroi(jogo, i, golpe);
        });
        return;
    }
    Acao::Alcance area = a;
    if (area.area == Acao::A_LINHA)
        area.alcance = std::min(area.alcance, Acao::distanciaAteParede(mapa, mc.ax, mc.ay, mc.adx, mc.ady, 8) + 0.3f);
    ev.tx = mc.ax + mc.adx * (area.area == Acao::A_CIRCULO ? 0 : area.alcance);
    ev.ty = mc.ay + mc.ady * (area.area == Acao::A_CIRCULO ? 0 : area.alcance);
    emitir(ev);
    Multi::paraCada(jogo, [&](int) {
        const Heroi& hk = E.heroi;
        if (Acao::dentroDaArea(area, mc.ax, mc.ay, mc.adx, mc.ady, hk.x, hk.y) &&
            (area.area != Acao::A_LEQUE || Acao::linhaLivre(mapa, mc.ax, mc.ay, hk.x, hk.y)))
            acertarHeroi(jogo, i, golpe);
    });
}

// O monstro quer brigar agora?
bool querAtacar(const Jogo& jogo, const Monstro& m, float& distancia) {
    const Jogador& j = jogo.jogador;
    const Heroi& h = E.heroi;
    if (!m.vivo || m.estado != CACANDO || m.turnosDeTregua > 0 || E.fumaca > 0) return false;
    if (j.vida <= 0 || h.invencivel > 0 || jogo.morto || jogo.venceu) return false;
    if (andarAtual(jogo).zonaSegura[j.y][j.x]) return false;   // a lojinha protege
    distancia = std::hypot(h.x - m.x, h.y - m.y);
    if (distancia > 9) return false;
    return Acao::linhaLivre(mapaAtual(jogo), (float)m.x, (float)m.y, h.x, h.y);
}

// Escolhe, ao acaso, um golpe que alcance o herói (os de dano têm mais peso;
// status só se o herói estiver sem; os em si mesmo, só quando servem).
int escolherGolpeDoMonstro(Jogo& jogo, int i, float distancia) {
    Monstro& m = monstro(jogo, i);
    const MonstroEmCombate& mc = E.monstros[i];
    const Heroi& h = E.heroi;
    int golpes[MAX_GOLPES], n = 0;
    golpesNaLuta(jogo, i, golpes, n);
    int opcoes[MAX_GOLPES], pesos[MAX_GOLPES], k = 0, soma = 0;
    for (int s = 0; s < n; s++) {
        int gi = golpes[s];
        const Golpe& g = GOLPES[gi];
        int peso = 0;
        if (golpeEmSiMesmo(gi)) {
            if (g.efeito == CURAR && m.vida * 2 < vidaMaximaDoMonstro(m)) peso = 2;
            if (g.efeito == SOBE_ATAQUE && mc.efeito.forte <= 0) peso = 1;
            if (g.efeito == SOBE_DEFESA && mc.efeito.resistente <= 0) peso = 1;
            if (distancia > 3) peso = 0;   // longe do herói, não perde tempo com isso
        } else if (distancia <= alcanceUtil(gi) * 0.9f + 0.3f) {
            if (g.poder > 0) peso = 4;
            else if (g.efeito == BAIXA_ATAQUE) peso = h.efeito.ataqueBaixo > 0 ? 0 : 1;
            else if (g.efeito == BAIXA_DEFESA) peso = h.efeito.defesaBaixa > 0 ? 0 : 1;
            else if (g.efeito == SANGUESSUGA) peso = (h.efeito.semente > 0 || jogo.jogador.elemento == PLANTA) ? 0 : 2;
            else {
                int st = statusDoEfeito(g.efeito);
                peso = (h.efeito.status == SEM_STATUS && !imune(st, jogo.jogador.elemento)) ? 2 : 0;
            }
        }
        if (peso > 0) {
            opcoes[k] = gi;
            pesos[k++] = peso;
            soma += peso;
        }
    }
    if (k == 0) return -1;
    int r = sortear(jogo.sorte, 1, soma);
    for (int s = 0; s < k; s++) {
        r -= pesos[s];
        if (r <= 0) return opcoes[s];
    }
    return opcoes[k - 1];
}

// O mini-chefe vivo da sala "tipoDeSala" neste andar (-1 = nenhum).
int miniChefeDaSala(const Jogo& jogo, int tipoDeSala) {
    const Andar& a = andarAtual(jogo);
    for (int i = 0; i < a.numMonstros; i++) {
        const Monstro& m = a.monstros[i];
        if (m.vivo && (tipoDe(m).especial & MINI_CHEFE) && salaDoMiniChefe(m.tipo) == tipoDeSala) return i;
    }
    return -1;
}

void heroiCaiu(Jogo& jogo) {
    if (heroiCaiuAgora) return;
    if (Multi::ligado()) {
        // Multiplayer: ele fica caído (jogo.cpp); o quadro só para se o grupo
        // inteiro desmaiou (aí o combate recomeçou do zero).
        int antes = Multi::sessao().desmaiosDoGrupo;
        perderVidaNoMapa(jogo, E.heroi.ultimoAtacante);
        if (Multi::sessao().desmaiosDoGrupo != antes || jogo.morto) heroiCaiuAgora = true;
        return;
    }
    heroiCaiuAgora = true;
    perderVidaNoMapa(jogo, E.heroi.ultimoAtacante);   // jogo.cpp: perde uma vida e volta à entrada
    depoisDoDesmaio(jogo);
}

void derrotar(Jogo& jogo, int i, int elementoDoGolpe) {
    Monstro& m = monstro(jogo, i);
    MonstroEmCombate& mc = E.monstros[i];
    // O esqueleto se monta de novo uma vez, com 1/3 da vida, a não ser que
    // o golpe final seja de Fogo, Pedra ou Luz.
    if ((tipoDe(m).especial & REMONTA) && m.cornetas == 0 && elementoDoGolpe != FOGO &&
        elementoDoGolpe != PEDRA && elementoDoGolpe != LUZ) {
        m.cornetas = 1;
        m.vida = std::max(1, vidaMaximaDoMonstro(m) / 3);
        mc.efeito = EfeitoDeStatus();
        mc.preparando = 0;
        mc.golpeAtual = -1;
        mc.recarga = 1.2f;
        tocarSom(SOM_REMONTA);
        Multi::ParaTodos paraTodos;
        adicionarMensagem(jogo, maiuscula(nomeDoMonstro(jogo, m)) +
                                " desmonta... e os ossos se juntam de novo! (Fogo, Pedra ou Luz acabam com ele)",
                          MSG_PERIGO);
        mostrarDica(jogo, DICA_ESQUELETO);
        Evento ev;
        ev.tipo = EV_CURA;
        ev.quem = i;
        ev.x = (float)m.x;
        ev.y = (float)m.y;
        ev.valor = m.vida;
        emitir(ev);
        return;
    }
    m.vivo = false;
    m.vida = 0;
    mc = MonstroEmCombate();
    for (Projetil& t : E.tiros)
        if (t.ativo && t.doMonstro && t.dono == i) t.ativo = false;
    tocarSom(SOM_DESMAIO);
    // O esqueleto do Necromante levanta de novo daqui a pouco (até 3 vezes),
    // enquanto o Necromante estiver de pé.
    if (m.guarda && (tipoDe(m).especial & REMONTA) && miniChefeDaSala(jogo, ALTAR_DO_NECROMANTE) >= 0 &&
        E.esqueletosLevantados < 3) {
        for (Estado::Levantar& l : E.levantar)
            if (l.monstro < 0) { l.monstro = i; l.tempo = 4.0f; break; }
    }
    monstroDerrotado(jogo, m);   // jogo.cpp: experiência, prêmios, conquistas
}

// ---- Chefes ----------------------------------------------------------------------
// O balão com a fala de um monstro (o texto precisa ser fixo: fica no evento).
void fala(int i, const Monstro& m, int texto) {
    Evento ev;
    ev.tipo = EV_FALA;
    ev.quem = i;
    ev.x = (float)m.x;
    ev.y = (float)m.y;
    ev.fala = texto;
    emitir(ev);
}

// Uma casa livre dentro da sala do chefe, longe do herói (para quem chega na luta).
bool casaLivreNaSala(Jogo& jogo, int& x, int& y) {
    const Andar& a = andarAtual(jogo);
    const SalaDoChefe& s = a.salaDoChefe;
    if (!s.existe) return false;
    int opcoes[MAPA_LARGURA * 4][2], n = 0;
    for (int yy = s.y + 1; yy < s.y + s.altura - 1; yy++)
        for (int xx = s.x + 1; xx < s.x + s.largura - 1 && n < MAPA_LARGURA * 4; xx++) {
            TipoCelula c = a.mapa.celulas[yy][xx];
            if ((c != CHAO && c != TEIA && c != POCA) || !dentroDaSalaDoChefe(a, xx, yy) || enfeiteSolido(a.enfeites[yy][xx])) continue;
            if (monstroEm(a, xx, yy) >= 0 || Multi::heroiPerto(jogo, xx, yy, 2) || Multi::heroiNaCasa(jogo, xx, yy)) continue;
            opcoes[n][0] = xx;
            opcoes[n][1] = yy;
            n++;
        }
    if (n == 0) return false;
    int k = sortear(jogo.sorte, 0, n - 1);
    x = opcoes[k][0];
    y = opcoes[k][1];
    return true;
}

// Um ajudante novo entra na luta (o guarda do Rei, o filhote da Rainha).
bool chamarReforco(Jogo& jogo, int tipo, Som som, const std::string& aviso) {
    int x, y;
    if (!casaLivreNaSala(jogo, x, y)) return false;
    Andar& a = andarAtual(jogo);
    int folga = dificuldadeAtual().folgaDeNivel > 0 ? dificuldadeAtual().folgaDeNivel : 0;
    int nivel = std::max(1, Multi::nivelDoGrupo(jogo) - folga - FOLGA_DOS_GUARDAS);
    int k = criarMonstroExtra(a, tipo, x, y, nivel, jogo.elementoDaEspecie[tipo]);
    if (k < 0) return false;
    Monstro& m = a.monstros[k];
    m.guarda = true;
    m.estado = CACANDO;
    a.numMonstros = std::max(a.numMonstros, k + 1);
    E.monstros[k] = MonstroEmCombate();
    E.monstros[k].recarga = 1.0f;
    registrarAvistado(jogo, m, true);
    E.reforcos++;
    tocarSom(som);
    Multi::ParaTodos paraTodos;   // v1.36: anúncio para o grupo
    adicionarMensagem(jogo, aviso, MSG_PERIGO);
    Evento ev;
    ev.tipo = EV_CHEGADA;
    ev.quem = k;
    ev.x = (float)x;
    ev.y = (float)y;
    emitir(ev);
    return true;
}

// A "fase 2" de cada chefe, os filhotes e as teias da Rainha e os esqueletos
// do Necromante.
void conferirChefes(Jogo& jogo, float dt) {
    Andar& a = andarAtual(jogo);
    for (int i = 0; i < a.numMonstros; i++) {
        Monstro& m = a.monstros[i];
        MonstroEmCombate& mc = E.monstros[i];
        if (!m.vivo || m.estado != CACANDO || !(tipoDe(m).especial & (CHEFE | MINI_CHEFE))) continue;
        bool metade = m.vida * 2 <= vidaMaximaDoMonstro(m);
        Evento furia;
        furia.tipo = EV_FURIA;
        furia.quem = i;
        furia.x = (float)m.x;
        furia.y = (float)m.y;
        if (tipoDe(m).especial & CHEFE) {
            if (metade && !mc.furioso) {
                mc.furioso = true;
                mc.efeito.forte = 1e9f;   // até o fim da luta
                if (mc.efeito.status == ADORMECIDO || mc.efeito.status == CONGELADO) mc.efeito.status = SEM_STATUS;
                tocarSom(SOM_RUGIDO);
                fala(i, m, FALA_FURIA_DO_CHEFE);
                emitir(furia);
                Multi::ParaTodos paraTodos;
                adicionarMensagem(jogo, "O Senhor das Profundezas fica FURIOSO! Bate mais forte e não dorme mais.", MSG_PERIGO);
            }
            continue;
        }
        switch (salaDoMiniChefe(m.tipo)) {
            case SALA_DO_REI:   // com metade da vida, apita e chama mais um guarda
                if (metade && !mc.furioso) {
                    mc.furioso = true;
                    fala(i, m, FALA_MAIS_GUARDAS);
                    chamarReforco(jogo, tipoDoAjudante(SALA_DO_REI), SOM_CORNETA, "O Rei Goblin sopra o apito: chegou mais um guarda!");
                }
                break;
            case FORJA_DO_GOLEM:   // com metade da vida, a casca de pedra se parte
                if (metade && !mc.cascaQuebrada) {
                    mc.cascaQuebrada = true;
                    mc.efeito.forte = 1e9f;
                    mc.efeito.status = SEM_STATUS;
                    mc.preparando = 0;
                    mc.golpeAtual = -1;
                    tocarSom(SOM_RACHADURA);
                    fala(i, m, FALA_CASCA_PARTIU);
                    emitir(furia);
                    Multi::ParaTodos paraTodos;
                    adicionarMensagem(jogo, "A casca do Golem se parte! Agora ele é de Fogo, mais forte, mas mais fácil de ferir.", MSG_PERIGO);
                }
                break;
            case NINHO_DA_RAINHA: {
                // A cada 8 s desce um filhote (até 3); a cada 5 s, teias perto do herói.
                E.relogioDoNinho += dt;
                E.relogioDaTeia += dt;
                if (E.relogioDoNinho >= 8.0f && E.reforcos < 3) {
                    E.relogioDoNinho = 0;
                    fala(i, m, FALA_FILHOTES);
                    chamarReforco(jogo, tipoDoAjudante(NINHO_DA_RAINHA), SOM_FOLHAS, "Um filhote desce pelo fio da teia!");
                }
                if (E.relogioDaTeia >= 5.0f) {
                    E.relogioDaTeia = 0;
                    // As teias caem perto do herói que ela persegue (v1.36: o mais perto).
                    const Heroi& h = Multi::heroiDe(Multi::alvoDoMonstro(jogo, m.x, m.y));
                    for (int k = 0; k < 2; k++) {
                        int x = casa(h.x) + sortear(jogo.sorte, -2, 2), y = casa(h.y) + sortear(jogo.sorte, -2, 2);
                        if (Multi::heroiNaCasa(jogo, x, y) || !dentroDaSalaDoChefe(a, x, y)) continue;
                        tecerTeia(a, x, y);
                    }
                    tocarSom(SOM_FOLHAS);
                }
                break;
            }
            default: break;
        }
    }
    // Os esqueletos do Necromante voltando.
    int necro = miniChefeDaSala(jogo, ALTAR_DO_NECROMANTE);
    for (Estado::Levantar& l : E.levantar) {
        if (l.monstro < 0) continue;
        if (necro < 0 || E.esqueletosLevantados >= 3) { l.monstro = -1; continue; }
        l.tempo -= dt;
        if (l.tempo > 0) continue;
        Monstro& m = a.monstros[l.monstro];
        int k = l.monstro;
        l.monstro = -1;
        if (m.vivo) continue;
        int x = m.x, y = m.y;
        if (monstroEm(a, x, y) >= 0 || Multi::heroiNaCasa(jogo, x, y)) {
            if (!casaLivreNaSala(jogo, x, y)) continue;
        }
        m.x = x;
        m.y = y;
        m.vivo = true;
        m.vida = vidaMaximaDoMonstro(m);
        m.estado = CACANDO;
        E.monstros[k] = MonstroEmCombate();
        E.monstros[k].recarga = 1.0f;
        E.esqueletosLevantados++;
        tocarSom(SOM_REMONTA);
        fala(necro, a.monstros[necro], FALA_LEVANTA_SERVO);
        Multi::ParaTodos paraTodos;
        adicionarMensagem(jogo, "O Necromante ergue o cajado: o esqueleto se levanta de novo!", MSG_PERIGO);
        Evento ev;
        ev.tipo = EV_CHEGADA;
        ev.quem = k;
        ev.x = (float)x;
        ev.y = (float)y;
        emitir(ev);
    }
}

// O golpe G aprendido ao subir de nível (pausa e escolhe o lugar se já sabe 4).
void aprenderNoNivel(Jogo& jogo, int golpe) {
    Jogador& j = jogo.jogador;
    std::string nome = GOLPES[golpe].nome;
    for (int s = 0; s < j.numGolpes; s++)
        if (j.golpes[s] == golpe) return;
    if (j.numGolpes < MAX_GOLPES) {
        j.golpes[j.numGolpes] = golpe;
        E.heroi.recarga[j.numGolpes] = 0;
        j.numGolpes++;
        adicionarMensagem(jogo, "Você aprendeu " + nome + "! (tecla " + std::to_string(j.numGolpes) + ")", MSG_BOA);
        return;
    }
    // v1.36 (multiplayer): a escolha não para o jogo de ninguém. O golpe fica
    // esperando e o jogador escolhe quando quiser (tecla G).
    if (Multi::ligado()) {
        auto& fila = Multi::sessao().p[Multi::ativo()].golpesNovos;
        for (const auto& g : fila)
            if (g.golpe == golpe) return;
        fila.push_back({ golpe, -1 });
        adicionarMensagem(jogo, "Golpe novo: " + nome + "! Você já sabe 4: aperte G para escolher se aprende.", MSG_BOA);
        return;
    }
    int lugar = -1;
    if (jogo.modoAutomatico) {
        // Testes: troca o golpe de dano mais fraco (nunca o Golpe básico).
        int menor = 1000000;
        for (int s = 0; s < MAX_GOLPES; s++) {
            if (j.golpes[s] == G_GOLPE) continue;
            if (GOLPES[j.golpes[s]].poder < menor) {
                menor = GOLPES[j.golpes[s]].poder;
                lugar = s;
            }
        }
        if (GOLPES[golpe].poder < menor) lugar = -1;
    } else {
        lugar = escolherGolpeParaEsquecer(jogo, golpe, true);
    }
    if (lugar < 0 || lugar >= j.numGolpes) {
        adicionarMensagem(jogo, "Você não aprendeu " + nome + ".");
        return;
    }
    std::string antigo = GOLPES[j.golpes[lugar]].nome;
    j.golpes[lugar] = golpe;
    E.heroi.recarga[lugar] = 0;
    adicionarMensagem(jogo, "Você esqueceu " + antigo + " e aprendeu " + nome + "!", MSG_BOA);
}

}  // namespace

// =============================================================================
// PÚBLICO
// =============================================================================
Estado& estado() { return E; }

void reiniciar(Jogo& jogo) {
    int ultimo = E.ultimoEvento;   // os ids continuam subindo (a tela compara)
    E = Estado();
    E.ultimoEvento = ultimo;
    E.andarDoEstado = jogo.andar;
    E.heroi.x = (float)jogo.jogador.x;
    E.heroi.y = (float)jogo.jogador.y;
}

void reiniciarMundo(Jogo& jogo) {
    Heroi h = E.heroi;
    reiniciar(jogo);
    E.heroi = h;
}

void reiniciarHeroi(Jogo& jogo, float invencivel) {
    int selecionado = E.heroi.selecionado;
    E.heroi = Heroi();
    E.heroi.selecionado = selecionado;
    E.heroi.x = (float)jogo.jogador.x;
    E.heroi.y = (float)jogo.jogador.y;
    E.heroi.invencivel = invencivel;
}

void heroiNoChao(Jogo& jogo) {
    (void)jogo;
    Heroi& h = E.heroi;
    h.efeito = EfeitoDeStatus();
    h.impulso = h.rolando = 0;
    h.focado = false;
    h.escudoErguido = h.eter = 0;
    h.levouDano = 0.3f;
}

void depoisDoDesmaio(Jogo& jogo) {
    if (Multi::ligado()) return;   // multiplayer: o herói fica caído (jogo.cpp)
    int selecionado = E.heroi.selecionado;
    reiniciar(jogo);
    E.heroi.selecionado = selecionado;
    E.heroi.invencivel = 2.0f;
    if (!jogo.morto) tocarMusica(MUSICA_MASMORRA);
}

float alcanceUtil(int golpe) {
    Acao::Alcance a = Acao::alcanceDoGolpe(golpe);
    switch (a.area) {
        case Acao::A_CIRCULO: return a.miraNoMaisPerto ? a.alcance : a.distancia + a.raio;
        case Acao::A_PROJETIL: return std::min(a.alcance, 5.0f);
        default: return a.alcance;
    }
}

bool golpeEmSiMesmo(int golpe) {
    if (golpe < 0 || golpe >= NUM_GOLPES) return false;
    const Golpe& g = GOLPES[golpe];
    return g.poder == 0 && (g.efeito == SOBE_ATAQUE || g.efeito == SOBE_DEFESA || g.efeito == CURAR || g.efeito == FOCO);
}

Mira mirarGolpe(const Jogo& jogo, int golpe, float alvoX, float alvoY) {
    Mira mi;
    if (golpe < 0 || golpe >= NUM_GOLPES) return mi;
    const Heroi& h = E.heroi;
    Acao::Alcance a = Acao::alcanceDoGolpe(golpe);
    mi.golpe = golpe;
    float vx = alvoX - h.x, vy = alvoY - h.y, d = std::hypot(vx, vy);
    float dx = h.mirX, dy = h.mirY;
    if (d > 0.05f) {
        dx = vx / d;
        dy = vy / d;
    }
    mi.ox = h.x;
    mi.oy = h.y;
    mi.dx = dx;
    mi.dy = dy;
    mi.emSi = golpeEmSiMesmo(golpe);
    if (mi.emSi) {
        mi.area = a;
        mi.tx = mi.ox;
        mi.ty = mi.oy;
        return mi;
    }
    const Mapa& mapa = mapaAtual(jogo);
    // Investida e parecidos: o herói avança junto (para antes da parede e do monstro).
    if (a.avanco > 0) {
        float ate = std::min(a.avanco, Acao::distanciaAteParede(mapa, h.x, h.y, dx, dy, a.avanco + 0.5f) - 0.3f);
        const Andar& andar = andarAtual(jogo);
        for (int i = 0; i < andar.numMonstros; i++) {
            const Monstro& m = andar.monstros[i];
            if (!m.vivo) continue;
            float mx = m.x - h.x, my = m.y - h.y;
            float frente = mx * dx + my * dy, lado = std::fabs(mx * dy - my * dx);
            if (frente > 0 && lado < 0.7f) ate = std::min(ate, frente - 0.9f);
        }
        ate = std::max(0.0f, ate);
        mi.ox += dx * ate;
        mi.oy += dy * ate;
    }
    if (a.area == Acao::A_LINHA)
        a.alcance = std::min(a.alcance, Acao::distanciaAteParede(mapa, mi.ox, mi.oy, dx, dy, 8) + 0.3f);
    Acao::Forma forma = Acao::formaDoGolpe(golpe);
    if (a.area == Acao::A_CIRCULO && (forma == Acao::F_COLUNA || forma == Acao::F_RELAMPAGO)) {
        // Coluna e relâmpago caem no cursor (até o alcance; nunca atrás da parede).
        float maximo = a.miraNoMaisPerto ? a.alcance : a.distancia + 0.5f;
        float ate = std::min(d, maximo);
        ate = std::min(ate, Acao::distanciaAteParede(mapa, mi.ox, mi.oy, dx, dy, maximo));
        a.distancia = ate;
        a.miraNoMaisPerto = false;
    }
    bool circulo = a.area == Acao::A_CIRCULO;
    mi.area = a;
    mi.tx = mi.ox + dx * (circulo ? a.distancia : a.alcance);
    mi.ty = mi.oy + dy * (circulo ? a.distancia : a.alcance);
    return mi;
}

void escolherGolpe(Jogo& jogo, int slot) {
    if (slot < 0 || slot >= MAX_GOLPES || slot >= jogo.jogador.numGolpes) return;
    E.heroi.selecionado = slot;
}

void mirar(Jogo&, float alvoX, float alvoY) {
    Heroi& h = E.heroi;
    float vx = alvoX - h.x, vy = alvoY - h.y, d = std::hypot(vx, vy);
    if (d > 0.05f) {
        h.mirX = vx / d;
        h.mirY = vy / d;
    }
}

void pararImpulso(Jogo&) { E.heroi.impulso = 0; }

void posicaoExataDoHeroi(Jogo&, float x, float y) {
    E.heroi.x = x;
    E.heroi.y = y;
}

bool heroiPodeAndar(const Jogo& jogo) {
    const EfeitoDeStatus& e = E.heroi.efeito;
    return jogo.jogador.vida > 0 && !imobilizado(e) && e.status != PRESO;
}
bool heroiPodeAgir(const Jogo& jogo) {
    return jogo.jogador.vida > 0 && !imobilizado(E.heroi.efeito);
}
float fatorDeVelocidade(const Jogo&) {
    return E.heroi.efeito.status == PARALISADO ? 0.5f : 1.0f;
}

bool golpePronto(const Jogo& jogo, int slot) {
    return slot >= 0 && slot < jogo.jogador.numGolpes && E.heroi.recarga[slot] <= 0 && E.heroi.entreGolpes <= 0;
}

int elementoDoMonstro(const Jogo& jogo, int i) {
    if (i < 0 || i >= andarAtual(jogo).numMonstros) return NORMAL;
    if (E.monstros[i].cascaQuebrada) return FOGO;
    return andarAtual(jogo).monstros[i].elemento;
}

const char* nomeDoStatus(int status) {
    if (status <= SEM_STATUS || status > PRESO) return "";
    return NOMES_DOS_STATUS[status];
}

bool usarGolpe(Jogo& jogo, float alvoX, float alvoY) {
    Jogador& j = jogo.jogador;
    Heroi& h = E.heroi;
    if (jogo.morto || jogo.venceu || j.vida <= 0 || !heroiPodeAgir(jogo) || h.rolando > 0) return false;
    int s = h.selecionado;
    if (s < 0 || s >= j.numGolpes || h.recarga[s] > 0 || h.entreGolpes > 0) return false;
    int golpe = j.golpes[s];
    mirar(jogo, alvoX, alvoY);
    Mira mi = mirarGolpe(jogo, golpe, alvoX, alvoY);
    float recarga = Acao::recargaDoGolpe(golpe);
    if (h.efeito.status == PARALISADO) recarga *= 1.5f;
    h.recarga[s] = h.recargaTotal[s] = recarga;
    h.entreGolpes = INTERVALO_ENTRE_GOLPES;
    jogo.descansando = false;
    Evento ev;
    ev.tipo = EV_GOLPE;
    ev.golpe = golpe;
    ev.quem = -1;
    ev.x = mi.ox;
    ev.y = mi.oy;
    ev.dx = mi.dx;
    ev.dy = mi.dy;
    ev.tx = mi.tx;
    ev.ty = mi.ty;
    if (mi.emSi) {
        emitir(ev);
        golpeEmSi(jogo, golpe);
        return true;
    }
    if (mi.area.avanco > 0) {   // o herói avança junto: a tela anda com ele
        float d = std::hypot(mi.ox - h.x, mi.oy - h.y);
        if (d > 0.05f) {
            h.impulso = 0.15f;
            h.impX = mi.dx;
            h.impY = mi.dy;
            h.impVelocidade = d / 0.15f;
        }
    }
    bool certeiro = h.focado;
    if (GOLPES[golpe].poder > 0) h.focado = false;
    if (mi.area.area == Acao::A_PROJETIL) {
        // Projétil: sai voando (o acerto é calculado enquanto ele voa).
        emitir(ev);
        for (Projetil& t : E.tiros)
            if (!t.ativo) {
                t = Projetil();
                t.ativo = true;
                t.golpe = golpe;
                t.dono = -1;
                t.heroi = Multi::ativo();
                t.x = h.x + mi.dx * 0.3f;
                t.y = h.y + mi.dy * 0.3f;
                t.dx = mi.dx;
                t.dy = mi.dy;
                t.restante = mi.area.alcance;
                break;
            }
        return true;
    }
    emitir(ev);
    // Quem está dentro da área leva o golpe. O chicote só pega o primeiro da linha.
    const Mapa& mapa = mapaAtual(jogo);
    Andar& andar = andarAtual(jogo);
    int primeiro = -1;
    float maisPerto = 1e9f;
    Acao::Alcance area = mi.area;
    bool circulo = area.area == Acao::A_CIRCULO;
    if (circulo) area.distancia = 0;   // o centro já é (tx, ty)
    for (int i = 0; i < andar.numMonstros && !heroiCaiuAgora; i++) {
        Monstro& m = andar.monstros[i];
        if (!m.vivo) continue;
        float cx = circulo ? mi.tx : mi.ox, cy = circulo ? mi.ty : mi.oy;
        if (!Acao::dentroDaArea(area, cx, cy, mi.dx, mi.dy, (float)m.x, (float)m.y)) continue;
        if (!Acao::linhaLivre(mapa, cx, cy, (float)m.x, (float)m.y)) continue;
        if (area.area == Acao::A_LINHA && !area.atravessa) {
            float de = std::hypot(m.x - mi.ox, m.y - mi.oy);
            if (de < maisPerto) {
                maisPerto = de;
                primeiro = i;
            }
            continue;
        }
        acertarMonstro(jogo, i, golpe, certeiro);
    }
    if (primeiro >= 0) acertarMonstro(jogo, primeiro, golpe, certeiro);
    return true;
}

bool rolar(Jogo& jogo, float dx, float dy) {
    Heroi& h = E.heroi;
    if (jogo.jogador.vida <= 0 || h.rolarCd > 0 || h.rolando > 0) return false;
    EfeitoDeStatus& e = h.efeito;
    if (imobilizado(e)) return false;
    if (e.status == PRESO) {   // rolar solta da teia
        e.status = SEM_STATUS;
        eventoDeStatus(ST_SOLTOU, true, -1, h.x, h.y);
    }
    float len = std::hypot(dx, dy);
    if (len < 0.01f) {
        dx = h.mirX;
        dy = h.mirY;
        len = std::hypot(dx, dy);
        if (len < 0.01f) return false;
    }
    h.rolando = ROLAR_DURACAO;
    h.rolarCd = ROLAR_RECARGA;
    h.impulso = ROLAR_DURACAO;
    h.impX = dx / len;
    h.impY = dy / len;
    h.impVelocidade = ROLAR_DISTANCIA / ROLAR_DURACAO;
    jogo.descansando = false;
    Evento ev;
    ev.tipo = EV_ROLOU;
    ev.x = h.x;
    ev.y = h.y;
    ev.dx = h.impX;
    ev.dy = h.impY;
    emitir(ev);
    return true;
}

bool curarStatusDoHeroi(Jogo&) {
    EfeitoDeStatus& e = E.heroi.efeito;
    bool tinha = e.status != SEM_STATUS || e.semente > 0 || e.ataqueBaixo > 0 || e.defesaBaixa > 0;
    e.status = SEM_STATUS;
    e.travado = 0;
    e.semente = 0;
    e.ataqueBaixo = 0;
    e.defesaBaixa = 0;
    return tinha;
}

void recarregarGolpes(Jogo& jogo) {
    for (int s = 0; s < MAX_GOLPES; s++) E.heroi.recarga[s] = 0;
    E.heroi.entreGolpes = 0;
    (void)jogo;
}

void beberEter(Jogo& jogo) {
    recarregarGolpes(jogo);
    E.heroi.eter = DURACAO_DO_ETER;
    eventoDeStatus(ST_ETER, true, -1, E.heroi.x, E.heroi.y);
}

void bombaDeFumaca(Jogo& jogo) {
    E.fumaca = DURACAO_DA_FUMACA;
    Andar& andar = andarAtual(jogo);
    for (int i = 0; i < andar.numMonstros; i++) {
        Monstro& m = andar.monstros[i];
        if (!m.vivo) continue;
        E.monstros[i].preparando = 0;
        E.monstros[i].golpeAtual = -1;
        if (m.estado == CACANDO && !(tipoDe(m).especial & MINI_CHEFE)) {
            m.estado = VAGANDO;
            m.turnosSemVerJogador = 0;
        }
    }
    tocarSom(SOM_FUMACA);
    Evento ev;
    ev.tipo = EV_FUMACA;
    ev.x = E.heroi.x;
    ev.y = E.heroi.y;
    emitir(ev);
}

bool beberPocao(Jogo& jogo) {
    Jogador& j = jogo.jogador;
    if (E.heroi.pocaoCd > 0 || j.vida <= 0) return false;
    int pequena = j.mochila[I_POCAO_DE_VIDA], grande = j.mochila[I_POCAO_GRANDE];
    if (pequena <= 0 && grande <= 0) {
        adicionarMensagem(jogo, "Você não tem poções de vida.");
        return false;
    }
    int falta = j.vidaMaxima - j.vida;
    int curaPequena = j.vidaMaxima * TIPOS_DE_ITEM[I_POCAO_DE_VIDA].curaPorcento / 100;
    // A pequena, se ela já enche a vida (ou se for a única); senão, a grande.
    int tipo = (pequena > 0 && (curaPequena >= falta || grande <= 0)) ? I_POCAO_DE_VIDA : I_POCAO_GRANDE;
    if (!usarItem(jogo, tipo)) return false;
    E.heroi.pocaoCd = 1.0f;
    return true;
}

bool monstroOcupado(const Jogo&, int i) {
    if (i < 0 || i >= MAX_MONSTROS) return false;
    const MonstroEmCombate& mc = E.monstros[i];
    return mc.preparando > 0 || imobilizado(mc.efeito) || mc.efeito.status == PRESO;
}

bool segurarPosicao(const Jogo& jogo, int i) {
    if (i < 0 || i >= andarAtual(jogo).numMonstros) return false;
    const Monstro& m = andarAtual(jogo).monstros[i];
    float d;
    if (!querAtacar(jogo, m, d)) return false;
    int golpes[MAX_GOLPES], n = 0;
    golpesNaLuta(jogo, i, golpes, n);
    float maior = 0;
    for (int s = 0; s < n; s++)
        if (!golpeEmSiMesmo(golpes[s])) maior = std::max(maior, alcanceUtil(golpes[s]));
    return d <= std::max(1.5f, maior * 0.8f);
}

bool heroiEscondido(const Jogo&) { return E.fumaca > 0; }

void ganharExperiencia(Jogo& jogo, int pontos, int moedas) {
    Jogador& j = jogo.jogador;
    j.experiencia += pontos;
    j.moedas += moedas;
    if (moedas > 0) tocarSom(SOM_MOEDAS);
    Evento xp;
    xp.tipo = EV_XP;
    xp.noHeroi = true;
    xp.x = E.heroi.x;
    xp.y = E.heroi.y;
    xp.valor = pontos;
    xp.efic = moedas;
    emitir(xp);
    int nivelAntes = j.nivel;
    while (j.nivel < NIVEL_MAXIMO && j.experiencia >= experienciaParaNivel(j.nivel + 1)) {
        int vidaMaximaAntes = j.vidaMaxima;
        j.nivel++;
        recalcularAtributos(j);
        j.vida += j.vidaMaxima - vidaMaximaAntes;   // o aumento vem "cheio"
        j.moedas += MOEDAS_POR_NIVEL;
        tocarSom(SOM_NIVEL);
        Evento ev;
        ev.tipo = EV_NIVEL;
        ev.noHeroi = true;
        ev.x = E.heroi.x;
        ev.y = E.heroi.y;
        ev.valor = j.nivel;
        emitir(ev);
        ganharPontosDeAtributo(jogo, PONTOS_POR_NIVEL);
        int novos[2];
        int n = golpesDoNivel(j.elemento, j.golpes, j.numGolpes, j.nivel, novos);
        for (int k = 0; k < n; k++) aprenderNoNivel(jogo, novos[k]);
    }
    if (j.nivel > nivelAntes) {
        acompanharJogador(jogo);   // os monstros não ficam muito abaixo do seu nível
        int p = j.pontosLivres;
        adicionarMensagem(jogo, "Você subiu para o nível " + std::to_string(j.nivel) + "! (+" +
                                std::to_string(MOEDAS_POR_NIVEL) + " moedas)" +
                                (p > 0 ? " Aperte C para distribuir " + std::to_string(p) +
                                             (p == 1 ? " ponto." : " pontos.") : ""),
                          MSG_BOA);
    }
}

// =============================================================================
// UM PASSO DO COMBATE
// =============================================================================
// A parte de um herói (o ativo) num passo do combate: recargas, efeitos,
// o status passando. No multiplayer, roda uma vez por herói.
static void atualizarHeroi(Jogo& jogo, float dt) {
    Jogador& j = jogo.jogador;
    Heroi& h = E.heroi;
    const Mapa& mapa = mapaAtual(jogo);
    // A tela anda com o herói; sem tela (testes) ou depois de um teleporte,
    // a posição exata é a da casa.
    if (std::fabs(h.x - j.x) > 0.75f || std::fabs(h.y - j.y) > 0.75f) {
        h.x = (float)j.x;
        h.y = (float)j.y;
    }
    // Com o Éter, as recargas dos golpes correm no dobro da velocidade.
    for (int s = 0; s < MAX_GOLPES; s++) h.recarga[s] = std::max(0.0f, h.recarga[s] - (h.eter > 0 ? 2 * dt : dt));
    h.eter = std::max(0.0f, h.eter - dt);
    h.entreGolpes = std::max(0.0f, h.entreGolpes - dt);
    h.rolando = std::max(0.0f, h.rolando - dt);
    h.rolarCd = std::max(0.0f, h.rolarCd - dt);
    h.impulso = std::max(0.0f, h.impulso - dt);
    h.invencivel = std::max(0.0f, h.invencivel - dt);
    h.escudoErguido = std::max(0.0f, h.escudoErguido - dt);
    h.pocaoCd = std::max(0.0f, h.pocaoCd - dt);
    h.levouDano = std::max(0.0f, h.levouDano - dt);
    if (h.selecionado >= j.numGolpes) h.selecionado = 0;
    if (Multi::caido(Multi::ativo())) return;   // caído (multiplayer): espera um colega
    passarOTempo(jogo, h.efeito, j.vida, j.vidaMaxima, true, -1, h.x, h.y, dt);
    if (h.efeito.status == QUEIMADO && mapa.celulas[j.y][j.x] == POCA) {   // a água apaga o fogo
        h.efeito.status = SEM_STATUS;
        eventoDeStatus(ST_APAGOU, true, -1, h.x, h.y);
    }
    if (j.vida <= 0) heroiCaiu(jogo);
}

// Um monstro i num passo do combate (com o herói que ele persegue ativo).
// Devolve a música que ele pede (0 nenhuma, 1 batalha, 2 mini-chefe, 3 chefe).
static int atualizarMonstro(Jogo& jogo, int i, float dt) {
    Andar& andar = andarAtual(jogo);
    const Mapa& mapa = andar.mapa;
    Monstro& m = andar.monstros[i];
    MonstroEmCombate& mc = E.monstros[i];
    if (!m.vivo) {
        mc = MonstroEmCombate();
        return 0;
    }
    mc.recarga -= dt;
    mc.levouDano = std::max(0.0f, mc.levouDano - dt);
    int vida = m.vida;
    int status = mc.efeito.status;
    bool semente = mc.efeito.semente > 0;
    passarOTempo(jogo, mc.efeito, vida, vidaMaximaDoMonstro(m), false, i, (float)m.x, (float)m.y, dt);
    m.vida = std::max(0, vida);
    if (m.vida <= 0) {   // o fogo, o veneno ou a semente derrubaram (conta para quem acertou por último)
        Multi::Como c(jogo, mc.ultimoHeroi);
        derrotar(jogo, i, status == QUEIMADO ? FOGO : status == ENVENENADO ? VENENO : semente ? PLANTA : NORMAL);
        return 0;
    }
    if (mc.efeito.status == QUEIMADO && mapa.celulas[m.y][m.x] == POCA) mc.efeito.status = SEM_STATUS;
    int musica = 0;
    // Quem está caçando à vista decide a música (pelo herói desta tela).
    {
        const Heroi& eu = Multi::heroiDe(Multi::local());
        if (m.estado == CACANDO && monstroAVista(jogo, m) && std::hypot(eu.x - m.x, eu.y - m.y) <= 10)
            musica = (tipoDe(m).especial & CHEFE) ? 3 : (tipoDe(m).especial & MINI_CHEFE) ? 2 : 1;
    }
    if (imobilizado(mc.efeito)) {
        mc.preparando = 0;
        mc.golpeAtual = -1;
        return musica;
    }
    if (mc.preparando > 0) {
        mc.preparando -= dt * (mc.efeito.status == PARALISADO ? 0.67f : 1.0f);
        if (E.fumaca > 0) {
            mc.preparando = 0;
            mc.golpeAtual = -1;
        } else if (mc.preparando <= 0) {
            mc.preparando = 0;
            soltarGolpe(jogo, i);
        }
        return musica;
    }
    float distancia;
    if (mc.recarga > 0 || !querAtacar(jogo, m, distancia)) return musica;
    int golpe = escolherGolpeDoMonstro(jogo, i, distancia);
    if (golpe >= 0) prepararGolpe(jogo, i, golpe);
    else mc.recarga = 0.3f;   // nada alcança: tenta de novo daqui a pouco
    return musica;
}

void atualizar(Jogo& jogo, int ms) {
    if (jogo.morto || jogo.venceu) return;
    float dt = std::clamp(ms / 1000.0f, 0.0f, 0.1f);
    heroiCaiuAgora = false;
    Andar& andar = andarAtual(jogo);
    const Mapa& mapa = andar.mapa;
    if (E.andarDoEstado != jogo.andar) {   // trocou de andar: outro grupo de monstros
        for (MonstroEmCombate& mc : E.monstros) mc = MonstroEmCombate();
        for (Projetil& t : E.tiros) t.ativo = false;
        for (Estado::Levantar& l : E.levantar) l.monstro = -1;
        E.reforcos = E.esqueletosLevantados = 0;
        E.relogioDoNinho = E.relogioDaTeia = 0;
        E.andarDoEstado = jogo.andar;
        Multi::paraCada(jogo, [&](int) {
            E.heroi.x = (float)jogo.jogador.x;
            E.heroi.y = (float)jogo.jogador.y;
        });
    }

    // ---- Os heróis (cada um na sua vez) --------------------------------------------
    Multi::paraCada(jogo, [&](int) {
        if (!heroiCaiuAgora) atualizarHeroi(jogo, dt);
    });
    if (heroiCaiuAgora) return;
    E.fumaca = std::max(0.0f, E.fumaca - dt);

    // ---- Projéteis -------------------------------------------------------------------
    for (Projetil& t : E.tiros) {
        if (!t.ativo || heroiCaiuAgora) continue;
        float vel = Acao::alcanceDoGolpe(t.golpe).velocidade;
        if (vel <= 0) vel = 10;
        float andarAgora = vel * dt;
        for (float s = 0; s < andarAgora && t.ativo && !heroiCaiuAgora; s += 0.1f) {
            float passo = std::min(0.1f, andarAgora - s);
            t.x += t.dx * passo;
            t.y += t.dy * passo;
            t.restante -= passo;
            if (t.restante <= 0 || !ehPassavel(mapa, casa(t.x), casa(t.y))) {
                t.ativo = false;
                break;
            }
            if (t.doMonstro) {
                // Acerta o primeiro herói de pé que estiver no caminho.
                int alvo = -1;
                for (int k = 0; k < Multi::MAX_JOGADORES && alvo < 0; k++) {
                    if (!Multi::ocupado(k) || Multi::caido(k)) continue;
                    const Heroi& hk = Multi::heroiDe(k);
                    if (Multi::jogadorDe(jogo, k).vida > 0 && hk.invencivel <= 0 && hk.rolando <= 0 &&
                        std::hypot(t.x - hk.x, t.y - hk.y) < 0.55f)
                        alvo = k;
                }
                if (alvo >= 0) {
                    t.ativo = false;
                    Multi::Como c(jogo, alvo);
                    acertarHeroi(jogo, t.dono, t.golpe);
                }
            } else {
                for (int i = 0; i < andar.numMonstros; i++) {
                    Monstro& m = andar.monstros[i];
                    if (m.vivo && std::hypot(t.x - m.x, t.y - m.y) < 0.65f) {
                        t.ativo = false;
                        Multi::Como c(jogo, t.heroi);   // o golpe é de quem atirou
                        acertarMonstro(jogo, i, t.golpe, false);
                        break;
                    }
                }
            }
        }
    }
    if (heroiCaiuAgora) return;

    // ---- Monstros --------------------------------------------------------------------
    // Cada monstro luta contra o herói que ele persegue (o mais perto pelo
    // caminho). Os monstros vão em grupos, um grupo por herói, para trocar o
    // herói ativo só uma vez por grupo (no solo, é um grupo só).
    int musica = 0;
    int alvo[MAX_MONSTROS];
    for (int i = 0; i < andar.numMonstros; i++)
        alvo[i] = Multi::ligado() ? Multi::alvoDoMonstro(jogo, andar.monstros[i].x, andar.monstros[i].y) : 0;
    Multi::paraCada(jogo, [&](int k) {
        for (int i = 0; i < andar.numMonstros && !heroiCaiuAgora; i++)
            if (alvo[i] == k) musica = std::max(musica, atualizarMonstro(jogo, i, dt));
    });
    if (heroiCaiuAgora) return;
    conferirChefes(jogo, dt);

    // ---- Música: batalha enquanto alguém caça você; a do chefe na sala dele ----------
    if (musica > 0) E.calmaria = 0;
    else E.calmaria += dt;
    if ((musica > E.musica) || (musica == 0 && E.musica > 0 && E.calmaria > 3.0f)) {
        E.musica = musica;
        static const Musica MUSICAS[4] = { MUSICA_MASMORRA, MUSICA_BATALHA, MUSICA_MINI_CHEFE, MUSICA_CHEFE };
        tocarMusica(MUSICAS[musica]);
    }
}

}  // namespace Combate
