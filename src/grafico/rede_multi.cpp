// rede_multi.cpp
// -----------------------------------------------------------------------------
// v1.36: a rede do multiplayer (ver rede_multi.h). Sem raylib e sem Winsock
// aqui: os sockets ficam em coop_rede.cpp e a tela em tela_grafica.cpp.
//
// Mensagens: [tipo][conteúdo]. Os números vão com os bytes da memória (todos
// os computadores que rodam o jogo, Windows, Linux e Mac, Intel ou ARM, são
// "little endian"); o aperto de mão confere isso e o tamanho das structs.
// -----------------------------------------------------------------------------
#include "rede_multi.h"
#include "coop_rede.h"
#include "caminhada.h"
#include "jogo.h"
#include "multi.h"
#include "combate.h"
#include "itens.h"
#include "loja.h"
#include "npcs.h"
#include "salas.h"
#include "monstros.h"
#include "dificuldade.h"
#include "conquistas.h"
#include "tela.h"
#include "som.h"
#include "terminal.h"
#include "versao.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <deque>
#include <type_traits>

// Da tela (tela_grafica.cpp): os balões dos NPCs, o painel de escolha e as cenas.
void mostrarBaloesDoNpc(const Jogo& jogo, int npc, int heroi, const std::vector<std::string>& linhas);
void abrirPainelDeEscolha(int npc, const std::string& titulo, const std::vector<std::string>& opcoes,
                          const std::vector<std::string>& descricoes);
void tocarCenaDoMultiplayer(const Jogo& jogo, const std::vector<uint8_t>& cena);

namespace RedeMulti {

using namespace CoopRede;

namespace {

// =============================================================================
// BYTES
// =============================================================================
struct Escrita {
    std::vector<uint8_t> b;
    void bruto(const void* p, size_t n) {
        if (n == 0) return;   // (um vetor vazio pode não ter endereço)
        const uint8_t* c = (const uint8_t*)p;
        b.insert(b.end(), c, c + n);
    }
    template <typename T> void valor(const T& v) {
        static_assert(std::is_trivially_copyable<T>::value, "só tipos simples");
        bruto(&v, sizeof(T));
    }
    void i32(int v) { valor(v); }
    void f32(float v) { valor(v); }
    void texto(const std::string& s) {
        int n = (int)std::min<size_t>(s.size(), 4000);
        i32(n);
        bruto(s.data(), (size_t)n);
    }
    // Texto com tamanho fixo (a foto tem sempre o mesmo tamanho: o delta fica pequeno).
    void textoFixo(const std::string& s, int n) {
        for (int i = 0; i < n; i++) b.push_back(i < (int)s.size() ? (uint8_t)s[i] : 0);
    }
};

struct Leitura {
    const std::vector<uint8_t>& b;
    size_t i = 0;
    bool ok = true;
    explicit Leitura(const std::vector<uint8_t>& v) : b(v) {}
    void bruto(void* p, size_t n) {
        if (!ok || i + n > b.size()) { ok = false; return; }
        std::memcpy(p, b.data() + i, n);
        i += n;
    }
    template <typename T> void valor(T& v) {
        static_assert(std::is_trivially_copyable<T>::value, "só tipos simples");
        bruto(&v, sizeof(T));
    }
    int i32() { int v = 0; valor(v); return v; }
    float f32() { float v = 0; valor(v); return v; }
    // Um número que precisa estar entre min e max (senão a mensagem é recusada).
    int numero(int minimo, int maximo) {
        int v = i32();
        if (v < minimo || v > maximo) ok = false;
        return ok ? v : minimo;
    }
    std::string texto(int maximo = 4000) {
        int n = i32();
        if (!ok || n < 0 || n > maximo || i + (size_t)n > b.size()) { ok = false; return ""; }
        std::string s((const char*)b.data() + i, (size_t)n);
        i += (size_t)n;
        return s;
    }
    std::string textoFixo(int n) {
        if (!ok || i + (size_t)n > b.size()) { ok = false; return ""; }
        std::string s;
        for (int k = 0; k < n && b[i + k]; k++) s += (char)b[i + k];
        i += (size_t)n;
        return s;
    }
    bool fim() const { return ok && i == b.size(); }
};

// =============================================================================
// DELTA: só o que mudou desde a foto anterior
// =============================================================================
// Formato: [tamanho] e depois pares (iguais, diferentes) em "varint", cada par
// seguido dos bytes diferentes. Os iguais vêm da foto anterior.
void varint(std::vector<uint8_t>& b, size_t v) {
    while (v >= 0x80) { b.push_back((uint8_t)(v | 0x80)); v >>= 7; }
    b.push_back((uint8_t)v);
}
bool lerVarint(const std::vector<uint8_t>& b, size_t& i, size_t& v) {
    v = 0;
    for (int s = 0; s < 35; s += 7) {
        if (i >= b.size()) return false;
        uint8_t c = b[i++];
        v |= (size_t)(c & 0x7f) << s;
        if (!(c & 0x80)) return true;
    }
    return false;
}
std::vector<uint8_t> codificarDelta(const std::vector<uint8_t>& antes, const std::vector<uint8_t>& agora) {
    std::vector<uint8_t> d;
    varint(d, agora.size());
    size_t n = agora.size(), i = 0;
    auto igual = [&](size_t k) { return k < antes.size() && antes[k] == agora[k]; };
    while (i < n) {
        size_t z = i;
        while (z < n && igual(z)) z++;
        // Os diferentes vão até aparecerem 8 iguais seguidos (menos pares).
        size_t l = z;
        while (l < n) {
            if (igual(l)) {
                size_t r = l;
                while (r < n && r - l < 8 && igual(r)) r++;
                if (r - l >= 8 || r == n) break;
                l = r;
            } else {
                l++;
            }
        }
        varint(d, z - i);
        varint(d, l - z);
        d.insert(d.end(), agora.begin() + (long)z, agora.begin() + (long)l);
        i = l;
    }
    return d;
}
bool aplicarDelta(const std::vector<uint8_t>& antes, const std::vector<uint8_t>& d, std::vector<uint8_t>& agora) {
    size_t i = 0, n = 0;
    if (!lerVarint(d, i, n) || n > (size_t)LIMITE * 4) return false;
    agora.assign(n, 0);
    size_t p = 0;
    while (i < d.size()) {
        size_t iguais, novos;
        if (!lerVarint(d, i, iguais) || !lerVarint(d, i, novos)) return false;
        if (p + iguais + novos > n || i + novos > d.size()) return false;
        for (size_t k = 0; k < iguais; k++, p++) agora[p] = p < antes.size() ? antes[p] : 0;
        std::memcpy(agora.data() + p, d.data() + i, novos);
        p += novos;
        i += novos;
    }
    return p == n;
}

// =============================================================================
// MENSAGENS
// =============================================================================
enum TipoMsg {
    M_OLA = 1, M_BEM_VINDO, M_RECUSADO, M_FOTO, M_ESTADO, M_ACAO, M_MENSAGEM, M_SOM, M_EFEITO,
    M_BALAO, M_ESCOLHA, M_LOJA, M_CENA, M_FIM_DA_CENA, M_CONQUISTA, M_SALA_FECHADA
};
const int TAMANHO_DO_NOME = 24;

// O aperto de mão confere a versão e o tamanho das structs que vão "brutas".
void tamanhos(Escrita& e) {
    const int t[] = { (int)sizeof(Mapa), (int)sizeof(Monstro), (int)sizeof(ItemNoChao), (int)sizeof(Npc),
                      (int)sizeof(Especial), (int)sizeof(Armadilha), (int)sizeof(SalaDoChefe),
                      (int)sizeof(SalaDoTesouro), (int)sizeof(SalaDaLoja), (int)sizeof(Escadas),
                      (int)sizeof(Combate::Heroi), (int)sizeof(Combate::MonstroEmCombate),
                      (int)sizeof(Combate::Projetil), (int)sizeof(Combate::Evento), MAX_MONSTROS,
                      NUM_TIPOS_DE_ITEM, NUM_GOLPES, 1 };
    for (int v : t) e.i32(v);
    uint16_t marca = 0x0102;   // a ordem dos bytes deste computador
    e.valor(marca);
}
bool tamanhosIguais(Leitura& l) {
    Escrita minha;
    tamanhos(minha);
    std::vector<uint8_t> deles(minha.b.size());
    l.bruto(deles.data(), deles.size());
    return l.ok && deles == minha.b;
}

void escreverCriacao(Escrita& e, const Criacao& c) {
    e.texto(c.nome);
    e.i32(c.elemento);
    e.i32(c.cor);
    for (int a = 0; a < NUM_ATRIBUTOS; a++) e.i32(c.atributos[a]);
    e.i32(c.pontosLivres);
}
bool lerCriacao(Leitura& l, Criacao& c) {
    criacaoPadrao(c);
    c.nome = l.texto(TAMANHO_MAXIMO_DO_NOME * 4);
    c.elemento = l.numero(0, NUM_ELEMENTOS - 1);
    c.cor = l.numero(0, NUM_CORES_DO_JOGADOR - 1);
    int soma = 0;
    for (int a = 0; a < NUM_ATRIBUTOS; a++) soma += (c.atributos[a] = l.numero(0, PONTOS_INICIAIS));
    c.pontosLivres = l.numero(0, PONTOS_INICIAIS);
    // Nome só com letras visíveis (vai para a tela de todos).
    std::string limpo;
    for (char ch : c.nome)
        if ((unsigned char)ch >= 32 && ch != 127) limpo += ch;
    c.nome = limpo.substr(0, TAMANHO_MAXIMO_DO_NOME * 2);
    if (c.nome.empty()) c.nome = "Aventureiro";
    return l.ok && soma + c.pontosLivres <= PONTOS_INICIAIS;
}

// =============================================================================
// A FOTO DO MUNDO (anfitrião -> convidados)
// =============================================================================
struct Cabecalho {
    bool comecou = false, pausado = false;
    int cenaProntos = 0, cenaTotal = 0;
};

void fotografarJogador(Escrita& e, const Jogador& j) {
    e.textoFixo(j.nome, TAMANHO_DO_NOME);
    e.valor(j.elemento);
    e.i32(j.cor);
    e.valor(j.atributos);
    e.i32(j.pontosLivres);
    e.i32(j.precisaoExtra);
    e.i32(j.esquiva);
    e.i32(j.criticoExtra);
    e.i32(j.x);
    e.i32(j.y);
    e.i32(j.nivel);
    e.i32(j.experiencia);
    e.i32(j.vida);
    e.i32(j.vidaMaxima);
    e.i32(j.ataque);
    e.i32(j.defesa);
    e.i32(j.velocidade);
    e.valor(j.golpes);
    e.i32(j.numGolpes);
    e.valor(j.mochila);
    e.i32(j.arma ? (int)(j.arma - TIPOS_DE_ITEM) : -1);
    e.i32(j.escudo ? (int)(j.escudo - TIPOS_DE_ITEM) : -1);
    e.i32(j.bonusVida);
    e.i32(j.bonusAtaque);
    e.i32(j.bonusDefesa);
    e.i32(j.bonusVelocidade);
    e.i32(j.vidas);
    e.i32(j.moedas);
    e.i32(j.mochilaDeCouro);
    e.i32(j.lanterna);
}
void revelarJogador(Leitura& l, Jogador& j) {
    j.nome = l.textoFixo(TAMANHO_DO_NOME);
    l.valor(j.elemento);
    j.cor = l.numero(0, NUM_CORES_DO_JOGADOR - 1);
    l.valor(j.atributos);
    j.pontosLivres = l.i32();
    j.precisaoExtra = l.i32();
    j.esquiva = l.i32();
    j.criticoExtra = l.i32();
    j.x = l.numero(0, MAPA_LARGURA - 1);
    j.y = l.numero(0, MAPA_ALTURA - 1);
    j.nivel = l.i32();
    j.experiencia = l.i32();
    j.vida = l.i32();
    j.vidaMaxima = l.i32();
    j.ataque = l.i32();
    j.defesa = l.i32();
    j.velocidade = l.i32();
    l.valor(j.golpes);
    j.numGolpes = l.numero(0, MAX_GOLPES);
    for (int s = 0; s < MAX_GOLPES; s++)
        if (j.golpes[s] < 0 || j.golpes[s] >= NUM_GOLPES) j.golpes[s] = 0;
    l.valor(j.mochila);
    int arma = l.numero(-1, NUM_TIPOS_DE_ITEM - 1), escudo = l.numero(-1, NUM_TIPOS_DE_ITEM - 1);
    j.arma = arma >= 0 ? &TIPOS_DE_ITEM[arma] : nullptr;
    j.escudo = escudo >= 0 ? &TIPOS_DE_ITEM[escudo] : nullptr;
    j.bonusVida = l.i32();
    j.bonusAtaque = l.i32();
    j.bonusDefesa = l.i32();
    j.bonusVelocidade = l.i32();
    j.vidas = l.i32();
    j.moedas = l.i32();
    j.mochilaDeCouro = l.i32() != 0;
    j.lanterna = l.i32() != 0;
}

const int MAX_GOLPES_NOVOS_NA_FOTO = 8;

std::vector<uint8_t> fotografar(Jogo& jogo, const Cabecalho& c) {
    Escrita e;
    e.b.reserve(48000);
    // Cabeçalho da partida.
    e.i32(jogo.andar);
    e.valor(jogo.tempoMs);
    e.i32(jogo.morto);
    e.i32(jogo.venceu);
    e.i32(jogo.portaoFechado);
    e.i32(jogo.encontrosComOChefe);
    e.i32(jogo.especiesVistasNaPartida);
    e.i32(jogo.especiesEnfrentadasNaPartida);
    e.i32(jogo.monstrosMortos);
    e.i32(jogo.itensColetados);
    e.i32(jogo.andarMaisFundo);
    e.i32(jogo.passos);
    e.i32(jogo.algoz);
    e.valor(jogo.semente);
    e.valor(jogo.elementoDaEspecie);
    e.textoFixo(jogo.causaDaMorte, 64);
    e.i32(vidaDoGrupoPorcento());
    e.i32(nivelDaDificuldade());
    e.i32(c.comecou);
    e.i32(c.pausado);
    e.i32(c.cenaProntos);
    e.i32(c.cenaTotal);
    // O andar (o mapa, os monstros, os itens, os NPCs, as salas...).
    const Andar& a = andarAtual(jogo);
    e.valor(a.mapa);
    e.valor(a.escadas);
    e.valor(a.descoberto);
    e.i32(a.numMonstros);
    e.valor(a.monstros);
    e.i32(a.numItens);
    e.valor(a.itens);
    e.valor(a.tesouro);
    e.i32(a.chavesGuardadas);
    e.valor(a.loja);
    e.valor(a.zonaSegura);
    e.i32(a.numArmadilhas);
    e.valor(a.armadilhas);
    e.valor(a.conteudoDasCaixas);
    e.i32(a.numNpcs);
    e.valor(a.npcs);
    e.i32(a.numEspeciais);
    e.valor(a.especiais);
    e.valor(a.salaDoChefe);
    e.valor(a.enfeites);
    // Os heróis.
    const Multi::Sessao& S = Multi::sessao();
    for (int k = 0; k < Multi::MAX_JOGADORES; k++) {
        const Multi::Participante& p = S.p[k];
        e.i32(p.ocupado);
        e.i32(p.remoto);
        e.i32(p.conectado);
        e.i32(p.caido);
        e.f32(p.resgate);
        e.i32(p.escada);
        int n = std::min((int)p.golpesNovos.size(), MAX_GOLPES_NOVOS_NA_FOTO);
        e.i32(n);
        for (int g = 0; g < MAX_GOLPES_NOVOS_NA_FOTO; g++) {
            e.i32(g < n ? p.golpesNovos[g].golpe : 0);
            e.i32(g < n ? p.golpesNovos[g].pergaminho : 0);
        }
        bool ativo = k == S.ativo;
        fotografarJogador(e, ativo ? jogo.jogador : p.vez.jogador);
        e.valor(ativo ? Combate::estado().heroi : p.vez.heroi);
        e.i32(ativo ? jogo.descansando : p.vez.descansando);
        e.i32(ativo ? jogo.furtivo : p.vez.furtivo);
        e.i32(ativo ? jogo.furtivoLigado : p.vez.furtivoLigado);
    }
    // A luta (monstros, projéteis e os eventos que a tela desenha).
    const Combate::Estado& E = Combate::estado();
    e.valor(E.monstros);
    e.valor(E.tiros);
    e.f32(E.fumaca);
    e.i32(E.musica);
    e.i32(E.ultimoEvento);
    e.valor(E.eventos);
    return e.b;
}

// O convidado põe a foto no Jogo dele. O herói dele (Multi::local) fica no
// Jogo; os colegas, nas vezes guardadas.
bool revelar(Jogo& jogo, const std::vector<uint8_t>& foto, Cabecalho& c) {
    Leitura l(foto);
    int andar = l.numero(1, NUM_ANDARES);
    long long tempo = 0;
    l.valor(tempo);
    bool morto = l.i32() != 0, venceu = l.i32() != 0, portao = l.i32() != 0;
    int encontros = l.i32(), vistas = l.i32(), enfrentadas = l.i32(), mortos = l.i32(), itens = l.i32();
    int maisFundo = l.i32(), passos = l.i32(), algoz = l.i32();
    uint32_t semente = 0;
    l.valor(semente);
    Elemento elementos[MAX_ESPECIES];
    l.valor(elementos);
    std::string causa = l.textoFixo(64);
    int vidaDoGrupo = l.numero(100, 1000);
    int dificuldade = l.numero(0, NUM_DIFICULDADES - 1);
    c.comecou = l.i32() != 0;
    c.pausado = l.i32() != 0;
    c.cenaProntos = l.i32();
    c.cenaTotal = l.i32();
    if (!l.ok) return false;
    jogo.andar = andar;
    Andar& a = jogo.andares[andar - 1];
    a.gerado = true;
    l.valor(a.mapa);
    l.valor(a.escadas);
    l.valor(a.descoberto);
    a.numMonstros = l.numero(0, MAX_MONSTROS);
    l.valor(a.monstros);
    a.numItens = l.numero(0, MAX_ITENS_NO_CHAO);
    l.valor(a.itens);
    l.valor(a.tesouro);
    a.chavesGuardadas = l.i32();
    l.valor(a.loja);
    l.valor(a.zonaSegura);
    a.numArmadilhas = l.numero(0, MAX_ARMADILHAS);
    l.valor(a.armadilhas);
    l.valor(a.conteudoDasCaixas);
    a.numNpcs = l.numero(0, MAX_NPCS);
    l.valor(a.npcs);
    a.numEspeciais = l.numero(0, MAX_ESPECIAIS);
    l.valor(a.especiais);
    l.valor(a.salaDoChefe);
    l.valor(a.enfeites);
    if (!l.ok) return false;
    // Os tipos de monstro, item e NPC precisam ser válidos (para desenhar).
    for (int i = 0; i < a.numMonstros; i++)
        if (a.monstros[i].tipo < 0 || a.monstros[i].tipo >= NUM_TIPOS_DE_MONSTRO) a.monstros[i].vivo = false;
    for (int i = 0; i < a.numItens; i++)
        if (a.itens[i].tipo < 0 || a.itens[i].tipo >= NUM_TIPOS_DE_ITEM) a.itens[i].ativo = false;
    for (int i = 0; i < a.numNpcs; i++)
        if (a.npcs[i].tipo < 0 || a.npcs[i].tipo >= NUM_TIPOS_DE_NPC) a.npcs[i].tipo = 0;
    jogo.tempoMs = tempo;
    jogo.morto = morto;
    jogo.venceu = venceu;
    jogo.portaoFechado = portao;
    jogo.encontrosComOChefe = encontros;
    jogo.especiesVistasNaPartida = vistas;
    jogo.especiesEnfrentadasNaPartida = enfrentadas;
    jogo.monstrosMortos = mortos;
    jogo.itensColetados = itens;
    jogo.andarMaisFundo = maisFundo;
    jogo.passos = passos;
    jogo.algoz = algoz;
    jogo.semente = semente;
    for (int t = 0; t < MAX_ESPECIES; t++) jogo.elementoDaEspecie[t] = elementos[t];
    jogo.causaDaMorte = causa;
    definirVidaDoGrupo(nullptr, vidaDoGrupo);
    if (dificuldade != nivelDaDificuldade()) definirDificuldade(dificuldade);
    // Os heróis.
    Multi::Sessao& S = Multi::sessao();
    for (int k = 0; k < Multi::MAX_JOGADORES; k++) {
        Multi::Participante& p = S.p[k];
        p.ocupado = l.i32() != 0;
        p.remoto = l.i32() != 0;
        p.conectado = l.i32() != 0;
        p.caido = l.i32() != 0;
        p.resgate = l.f32();
        p.escada = l.i32();
        int n = l.numero(0, MAX_GOLPES_NOVOS_NA_FOTO);
        p.golpesNovos.clear();
        for (int g = 0; g < MAX_GOLPES_NOVOS_NA_FOTO; g++) {
            int golpe = l.i32(), pergaminho = l.i32();
            if (g < n && golpe >= 0 && golpe < NUM_GOLPES) p.golpesNovos.push_back({ golpe, pergaminho });
        }
        bool eu = k == S.local;   // o desta tela fica no Jogo
        if (eu) p.remoto = false;
        Jogador& j = eu ? jogo.jogador : p.vez.jogador;
        revelarJogador(l, j);
        Combate::Heroi heroi;
        l.valor(heroi);
        if (heroi.selecionado < 0 || heroi.selecionado >= MAX_GOLPES) heroi.selecionado = 0;
        (eu ? Combate::estado().heroi : p.vez.heroi) = heroi;
        bool descansando = l.i32() != 0, furtivo = l.i32() != 0, ligado = l.i32() != 0;
        if (eu) { jogo.descansando = descansando; jogo.furtivo = furtivo; jogo.furtivoLigado = ligado; }
        else { p.vez.descansando = descansando; p.vez.furtivo = furtivo; p.vez.furtivoLigado = ligado; }
    }
    // A luta.
    Combate::Estado& E = Combate::estado();
    l.valor(E.monstros);
    l.valor(E.tiros);
    E.fumaca = l.f32();
    int musica = l.numero(0, 3);
    E.ultimoEvento = l.i32();
    l.valor(E.eventos);
    for (Combate::Evento& ev : E.eventos) {
        if (ev.golpe < 0 || ev.golpe >= NUM_GOLPES) ev.golpe = 0;
        if (ev.fala >= Combate::NUM_FALAS_DOS_CHEFES) ev.fala = -1;
    }
    for (Combate::Projetil& t : E.tiros)
        if (t.golpe < 0 || t.golpe >= NUM_GOLPES) t.ativo = false;
    for (Combate::MonstroEmCombate& mc : E.monstros)
        if (mc.golpeAtual >= NUM_GOLPES) mc.golpeAtual = -1;
    E.andarDoEstado = jogo.andar;
    if (musica != E.musica) {
        static const Musica MUSICAS[4] = { MUSICA_MASMORRA, MUSICA_BATALHA, MUSICA_MINI_CHEFE, MUSICA_CHEFE };
        E.musica = musica;
        if (!jogo.morto && !jogo.venceu) tocarMusica(MUSICAS[musica]);
    }
    return l.fim();
}

// =============================================================================
// ESTADO DA SESSÃO
// =============================================================================
Papel PAPEL = SOLO;
Jogo* JOGO = nullptr;
Sistema* SISTEMA = nullptr;
const double FOTOS_POR_SEGUNDO = 30;
const int MAX_SONS_POR_QUADRO = 24;

double agora() { return relogioMs() / 1000.0; }

// ---- Anfitrião -------------------------------------------------------------------
struct Convidado {
    Canal canal;
    bool apresentado = false;      // já mandou o OLA certo
    double ultimoContato = 0, ultimoEstado = 0;
    std::vector<uint8_t> fotoAnterior;
    Estado estado;
    std::deque<Acao> acoes;
    CaminhadaLivre caminhada;
    bool cenaPronta = false;
    // Volta ao começo (o canal não copia: fecha e limpa).
    void zerar() {
        canal.limpar();
        apresentado = false;
        ultimoContato = ultimoEstado = 0;
        fotoAnterior.clear();
        estado = Estado();
        acoes.clear();
        caminhada = CaminhadaLivre();
        cenaPronta = false;
    }
};
struct Anfitriao {
    Sock ouvinte = invalido, busca = invalido;
    std::string nomeDaSala;
    Convidado conv[Multi::MAX_JOGADORES];   // conv[k]: a conexão da vaga k (k >= 1)
    bool comecou = false;
    bool pausado = false;          // numa cena (o mundo para)
    double cenaDesde = 0;
    double ultimoPasso = 0, proximaFoto = 0;
    std::vector<std::pair<int, int>> sons;              // (som, herói)
    std::vector<std::vector<uint8_t>> paraTodos;        // efeitos e balões já prontos
    Estado estadoLocal;
} *A = nullptr;

// ---- Convidado -------------------------------------------------------------------
struct Cliente {
    Canal canal;
    bool pronto = false;           // o TCP conectou
    bool apresentado = false;      // o anfitrião respondeu BEM_VINDO
    int vaga = -1;
    std::vector<uint8_t> fotoAnterior;
    Cabecalho cab;
    bool temFoto = false;
    int fotos = 0;
    double ultimoContato = 0, inicio = 0;
    std::string erro;
    std::vector<uint8_t> ola;
    Estado estado;
    std::deque<std::vector<uint8_t>> cenas;
    bool esperandoFimDaCena = false;
    int lojaPedida = -1;
} *C = nullptr;

void enviar(Canal& c, const Escrita& e) {
    if (c.vivo()) c.enviar(e.b);
}

// =============================================================================
// AÇÕES (o anfitrião aplica com o herói k ativo)
// =============================================================================
// O comerciante perto do herói ativo (-1 = nenhum).
int comerciantePerto(const Jogo& jogo, int npc) {
    const Andar& a = andarAtual(jogo);
    if (npc < 0 || npc >= a.numNpcs || a.npcs[npc].tipo != NPC_COMERCIANTE) return -1;
    const Npc& n = a.npcs[npc];
    if (std::abs(n.x - jogo.jogador.x) > 3 || std::abs(n.y - jogo.jogador.y) > 3) return -1;
    return npc;
}
}  // namespace

void aplicarAcao(Jogo& jogo, int k, const Acao& a) {
    if (k < 0 || k >= Multi::MAX_JOGADORES || (Multi::ligado() && !Multi::ocupado(k))) return;
    Multi::Como como(jogo, k);
    Jogador& j = jogo.jogador;
    bool dePe = !Multi::caido(k) && j.vida > 0 && !jogo.morto && !jogo.venceu;
    switch (a.tipo) {
        case A_GOLPE:
            if (a.a >= 0 && a.a < MAX_GOLPES) Combate::escolherGolpe(jogo, a.a);
            break;
        case A_ROLAR:
            if (dePe) Combate::rolar(jogo, a.a / 1000.0f, a.b / 1000.0f);
            break;
        case A_POCAO:
            if (dePe) Combate::beberPocao(jogo);
            break;
        case A_TECLA:
            // Só as teclas que mudam o jogo (as telas de consulta são locais).
            if (dePe && (a.a == 'z' || a.a == 'Z' || a.a == '.' || a.a == 'f' || a.a == 'F')) processarTecla(jogo, a.a);
            break;
        case A_USAR_ITEM:
            if (dePe && a.a >= 0 && a.a < NUM_TIPOS_DE_ITEM && j.mochila[a.a] > 0) {
                jogo.descansando = false;
                if (usarItem(jogo, a.a)) jogo.esperaDoJogadorMs = 2 * intervaloDoJogador(j);
            }
            break;
        case A_LARGAR_ITEM:
            if (dePe) largarItemDaMochila(jogo, a.a);
            break;
        case A_TROCAR_GOLPES:
            if (dePe) trocarGolpesDaMochila(jogo, a.a, a.b, a.c);
            break;
        case A_ESQUECER_GOLPE:
            if (dePe) esquecerGolpeDaMochila(jogo, a.a, a.c);
            break;
        case A_PONTO:
            gastarPontoDeAtributo(jogo, a.a);
            break;
        case A_GOLPE_NOVO:
            resolverGolpeNovo(jogo, a.a, a.b);
            break;
        case A_COMPRAR: {
            int npc = comerciantePerto(jogo, a.a);
            if (npc >= 0 && a.b >= 0 && a.b < NUM_TIPOS_DE_ITEM) comprarNaLoja(jogo, andarAtual(jogo).npcs[npc], a.b);
            break;
        }
        case A_VENDER:
            if (comerciantePerto(jogo, a.a) >= 0) venderNaLoja(jogo, a.b);
            break;
        case A_RESPOSTA:
            if (dePe) responderAoNpc(jogo, a.a, a.b);
            break;
        case A_ACEITAR:
            if (dePe) aceitarEspecial(jogo, a.a);
            break;
        case A_CENA_OK:
            if (A && k >= 0 && k < Multi::MAX_JOGADORES) A->conv[k].cenaPronta = true;
            break;
        default: break;
    }
}

void acao(Jogo& jogo, const Acao& a) {
    if (PAPEL == CONVIDADO && C) {
        Escrita e;
        e.i32(M_ACAO);
        e.i32(a.tipo);
        e.i32(a.a);
        e.i32(a.b);
        e.i32(a.c);
        enviar(C->canal, e);
        return;
    }
    aplicarAcao(jogo, Multi::local(), a);
}

void estadoLocal(const Estado& e) {
    if (PAPEL == CONVIDADO && C) C->estado = e;
    if (PAPEL == ANFITRIAO && A) {
        A->estadoLocal = e;
        Multi::sessao().p[Multi::local()].shift = e.shift;
        Multi::sessao().p[Multi::local()].interagir = e.interagir;
    }
}

Papel papel() { return PAPEL; }

namespace {

// =============================================================================
// ANFITRIÃO
// =============================================================================
void recusar(Canal& c, const std::string& motivo) {
    Escrita e;
    e.i32(M_RECUSADO);
    e.texto(motivo);
    c.enviar(e.b);
    c.bomba();
}

// Resposta da busca de salas (UDP): o mesmo formato da v1.31 (coop_mundo.h),
// com o protocolo novo.
const int MAGICO_DA_BUSCA = 0x4D415353;
std::vector<uint8_t> respostaDaBusca(const Jogo& jogo) {
    std::vector<uint8_t> b;
    int n = Multi::quantos();
    const std::string& nome = A->nomeDaSala;
    for (int v : { MAGICO_DA_BUSCA, 4, PROTOCOLO, n, jogo.andar, (int)Multi::jogadorDe(jogo, 0).elemento, 0,
                   (int)A->comecou, (int)std::min<size_t>(nome.size(), 24) })
        put(b, v);
    for (size_t i = 0; i < nome.size() && i < 24; i++) put(b, (unsigned char)nome[i]);
    return b;
}
bool pedidoDeBusca(const std::vector<uint8_t>& b) {
    CoopRede::Leitor r{ b };
    return r.ler() == MAGICO_DA_BUSCA && r.ler() == 3 && (r.ler(), r.fim());
}

// Alguém se apresentou na vaga k.
void receberOla(Jogo& jogo, int k, Leitura& l) {
    Convidado& cv = A->conv[k];
    if (l.i32() != PROTOCOLO || !tamanhosIguais(l)) {
        recusar(cv.canal, "Versão diferente do jogo. Os dois precisam estar na v" VERSAO_DO_JOGO ".");
        cv.canal.limpar();
        return;
    }
    Criacao criacao;
    if (!lerCriacao(l, criacao) || !l.fim()) {
        recusar(cv.canal, "Dados do personagem inválidos.");
        cv.canal.limpar();
        return;
    }
    // Nome repetido: dois heróis com o mesmo nome confundem a volta pelo nome.
    for (int q = 0; q < Multi::MAX_JOGADORES; q++)
        if (Multi::ocupado(q) && Multi::jogadorDe(jogo, q).nome == criacao.nome) {
            recusar(cv.canal, "Já tem um herói chamado " + criacao.nome + " na sala. Escolha outro nome.");
            cv.canal.limpar();
            return;
        }
    Multi::Participante& p = Multi::sessao().p[k];
    p.remoto = true;
    // Voltou? O herói dele estava guardado.
    auto& reservas = Multi::sessao().reservas;
    auto r = std::find_if(reservas.begin(), reservas.end(), [&](const Multi::Reserva& x) { return x.nome == criacao.nome; });
    if (r != reservas.end()) {
        p = Multi::Participante();
        p.ocupado = true;
        p.remoto = true;
        p.vez = r->vez;
        p.golpesNovos = r->golpesNovos;
        reservas.erase(r);
        // Volta perto do anfitrião (o andar pode ter mudado).
        Jogador& j = p.vez.jogador;
        j.vidas = Multi::jogadorDe(jogo, Multi::local()).vidas;
        reposicionarNoMultiplayer(jogo, k);
        {
            Multi::Como como(jogo, k);
            Combate::reiniciarHeroi(jogo, 2.0f);
            adicionarMensagem(jogo, "Bem-vindo de volta, " + jogo.jogador.nome + "! O seu herói estava esperando.", MSG_BOA);
        }
        Multi::mensagemParaTodos(jogo, criacao.nome + " voltou para o grupo!", MSG_BOA);
        Multi::atualizarVisaoDeTodos(jogo);
    } else {
        entrarNoMultiplayer(jogo, k, criacao);
    }
    cv.apresentado = true;
    if (A->comecou) definirVidaDoGrupo(&jogo, 100 + 50 * (Multi::quantos() - 1));
    cv.fotoAnterior.clear();
    cv.estado = Estado();
    cv.acoes.clear();
    cv.caminhada = CaminhadaLivre();
    cv.caminhada.local = false;
    {
        Multi::Como como(jogo, k);
        cv.caminhada.reiniciar(jogo);
    }
    Escrita e;
    e.i32(M_BEM_VINDO);
    e.i32(k);
    enviar(cv.canal, e);
}

// O convidado da vaga k saiu (ou caiu da rede): o herói dele fica guardado.
void sair(Jogo& jogo, int k) {
    Convidado& cv = A->conv[k];
    cv.canal.limpar();
    bool estava = cv.apresentado;
    cv.apresentado = false;
    Multi::Participante& p = Multi::sessao().p[k];
    if (!estava || !p.ocupado) return;
    Multi::Reserva r;
    {
        Multi::Como como(jogo, Multi::local());   // a vez de k fica guardada em p.vez
    }
    r.nome = p.vez.jogador.nome;
    r.vez = p.vez;
    r.golpesNovos = p.golpesNovos;
    r.vez.jogador.vida = std::max(1, r.vez.jogador.vida);
    Multi::sessao().reservas.push_back(r);
    std::string nome = r.nome;
    p = Multi::Participante();   // a vaga fica livre
    if (A->comecou) definirVidaDoGrupo(&jogo, 100 + 50 * (Multi::quantos() - 1));
    Multi::mensagemParaTodos(jogo, nome + " saiu do grupo. (Se entrar de novo com o mesmo nome, volta para o mesmo herói.)",
                             MSG_PERIGO);
    // Ele pode ter sido o último de pé (ou o que faltava na escada).
    Multi::atualizarVisaoDeTodos(jogo);
    conferirGrupoCaido(jogo);
}

// O mundo anda um quadro: os comandos de cada convidado, depois o tempo.
void passoDoMundo(Jogo& jogo) {
    double t = agora();
    int ms = (int)std::clamp((t - A->ultimoPasso) * 1000.0, 0.0, 100.0);
    A->ultimoPasso = t;
    if (ms <= 0 || jogo.morto || jogo.venceu) return;
    float dt = ms / 1000.0f;
    for (int k = 0; k < Multi::MAX_JOGADORES; k++) {
        Convidado& cv = A->conv[k];
        if (k == Multi::local() || !cv.apresentado || !Multi::ocupado(k)) continue;
        while (!cv.acoes.empty()) {
            Acao a = cv.acoes.front();
            cv.acoes.pop_front();
            aplicarAcao(jogo, k, a);
            if (jogo.morto || jogo.venceu) return;
        }
        Multi::Como como(jogo, k);
        Multi::Participante& p = Multi::sessao().p[k];
        // Sem comandos recentes, não continue andando/atacando sozinho.
        const Estado e = t - cv.ultimoEstado <= 0.35 ? cv.estado : Estado{};
        p.shift = e.shift;
        p.interagir = e.interagir;
        if (Multi::caido(k)) continue;
        cv.caminhada.atualizar(jogo, e.dx, e.dy, dt, true);
        Combate::posicaoExataDoHeroi(jogo, cv.caminhada.x, cv.caminhada.y);
        Combate::mirar(jogo, e.mirX, e.mirY);
        if (e.atirar) Combate::usarGolpe(jogo, e.mirX, e.mirY);
    }
    avancarTempo(jogo, ms);
}

void mandarFotos(Jogo& jogo) {
    double t = agora();
    if (t < A->proximaFoto) return;
    A->proximaFoto = t + 1.0 / FOTOS_POR_SEGUNDO;
    Cabecalho c;
    c.comecou = A->comecou;
    c.pausado = A->pausado;
    for (int k = 0; k < Multi::MAX_JOGADORES; k++) {
        if (k == Multi::local() || !A->conv[k].apresentado) continue;
        c.cenaTotal++;
        if (A->conv[k].cenaPronta) c.cenaProntos++;
    }
    std::vector<uint8_t> foto = fotografar(jogo, c);
    for (int k = 0; k < Multi::MAX_JOGADORES; k++) {
        Convidado& cv = A->conv[k];
        if (!cv.apresentado || !cv.canal.vivo()) continue;
        if (cv.canal.saida.size() > (size_t)LIMITE) continue;   // a rede dele está atrasada: espera
        Escrita e;
        e.i32(M_FOTO);
        std::vector<uint8_t> d = codificarDelta(cv.fotoAnterior, foto);
        e.bruto(d.data(), d.size());
        enviar(cv.canal, e);
        cv.fotoAnterior = foto;
    }
}

// As mensagens, conquistas, sons, efeitos e balões que saíram neste quadro.
void mandarNovidades(Jogo& jogo) {
    Multi::Sessao& S = Multi::sessao();
    for (int k = 0; k < Multi::MAX_JOGADORES; k++) {
        Convidado& cv = A->conv[k];
        Multi::Participante& p = S.p[k];
        if (!cv.apresentado) { p.caixaDeSaida.clear(); p.conquistasNovas.clear(); continue; }
        for (const auto& m : p.caixaDeSaida) {
            Escrita e;
            e.i32(M_MENSAGEM);
            e.i32(m.tipo);
            e.texto(m.texto);
            enviar(cv.canal, e);
        }
        p.caixaDeSaida.clear();
        for (int id : p.conquistasNovas) {
            Escrita e;
            e.i32(M_CONQUISTA);
            e.i32(id);
            enviar(cv.canal, e);
        }
        p.conquistasNovas.clear();
    }
    if (!A->sons.empty()) {
        Escrita e;
        e.i32(M_SOM);
        int n = std::min((int)A->sons.size(), MAX_SONS_POR_QUADRO);
        e.i32(n);
        for (int i = 0; i < n; i++) {
            e.i32(A->sons[i].first);
            e.i32(A->sons[i].second);
        }
        for (int k = 0; k < Multi::MAX_JOGADORES; k++)
            if (A->conv[k].apresentado) enviar(A->conv[k].canal, e);
        A->sons.clear();
    }
    for (const auto& b : A->paraTodos) {
        Escrita e;
        e.b = b;
        for (int k = 0; k < Multi::MAX_JOGADORES; k++)
            if (A->conv[k].apresentado) enviar(A->conv[k].canal, e);
    }
    A->paraTodos.clear();
    (void)jogo;
}

void quadroDoAnfitriao(Jogo& jogo, bool podeSimular) {
    double t = agora();
    // Quem procura salas na rede (a lista do menu MULTIPLAYER).
    if (A->busca != invalido) {
        std::vector<uint8_t> b;
        uint32_t ip = 0;
        int porta = 0;
        for (int i = 0; i < 16 && udpReceber(A->busca, b, ip, porta); i++)
            if (pedidoDeBusca(b)) udpEnviar(A->busca, ip, porta, respostaDaBusca(jogo));
    }
    // Quem chega: a primeira vaga livre.
    for (int k = 0; k < Multi::MAX_JOGADORES; k++) {
        if (k == Multi::local() || A->conv[k].canal.vivo() || Multi::ocupado(k)) continue;
        Sock s = aceitar(A->ouvinte);
        if (s == invalido) break;
        A->conv[k].zerar();
        A->conv[k].canal.s = s;
        A->conv[k].ultimoContato = t;
    }
    {   // Sala cheia: recusa sem deixar pendurado.
        Sock s = aceitar(A->ouvinte);
        if (s != invalido) {
            Canal c;
            c.s = s;
            recusar(c, "A sala está cheia (4 jogadores).");
        }
    }
    // O que cada um mandou.
    for (int k = 0; k < Multi::MAX_JOGADORES; k++) {
        Convidado& cv = A->conv[k];
        if (k == Multi::local()) continue;
        if (!cv.canal.vivo()) { if (cv.apresentado) sair(jogo, k); continue; }
        cv.canal.bomba();
        std::vector<uint8_t> b;
        while (cv.canal.vivo() && cv.canal.receber(b)) {
            cv.ultimoContato = t;
            Leitura l(b);
            int tipo = l.i32();
            if (tipo == M_OLA && !cv.apresentado) {
                receberOla(jogo, k, l);
            } else if (tipo == M_ESTADO && cv.apresentado) {
                Estado e;
                e.dx = std::clamp(l.i32(), -1, 1);
                e.dy = std::clamp(l.i32(), -1, 1);
                e.mirX = l.f32();
                e.mirY = l.f32();
                int botoes = l.i32();
                if (!l.fim() || !std::isfinite(e.mirX) || !std::isfinite(e.mirY)) { sair(jogo, k); break; }
                e.mirX = std::clamp(e.mirX, 0.0f, (float)MAPA_LARGURA);
                e.mirY = std::clamp(e.mirY, 0.0f, (float)MAPA_ALTURA);
                e.atirar = botoes & 1;
                e.shift = botoes & 2;
                e.interagir = botoes & 4;
                cv.estado = e;
                cv.ultimoEstado = t;
            } else if (tipo == M_ACAO && cv.apresentado) {
                Acao a;
                a.tipo = l.numero(A_NADA + 1, NUM_ACOES - 1);
                a.a = l.i32();
                a.b = l.i32();
                a.c = l.i32();
                if (!l.fim()) { sair(jogo, k); break; }
                if (a.tipo == A_CENA_OK) cv.cenaPronta = true;
                else if (cv.acoes.size() < 64) cv.acoes.push_back(a);
            } else {
                sair(jogo, k);   // mensagem estranha: fecha
                break;
            }
        }
        // 8 s sem notícias: caiu.
        if (cv.canal.vivo() && t - cv.ultimoContato > 8) cv.canal.limpar();
        if (!cv.canal.vivo()) {
            if (cv.apresentado) sair(jogo, k);
            else cv.zerar();
        }
    }
    if (podeSimular && A->comecou && !A->pausado) passoDoMundo(jogo);
    else A->ultimoPasso = t;   // parado (sala de espera, cena): o relógio não acumula
    mandarNovidades(jogo);
    mandarFotos(jogo);
    for (int k = 0; k < Multi::MAX_JOGADORES; k++)
        if (A->conv[k].canal.vivo()) A->conv[k].canal.bomba();
    // A última bomba (ou a fila de saída) também pode fechar a conexão.
    for (int k = 0; k < Multi::MAX_JOGADORES; k++)
        if (A->conv[k].apresentado && !A->conv[k].canal.vivo()) sair(jogo, k);
}

// =============================================================================
// CONVIDADO
// =============================================================================
void quadroDoConvidado(Jogo& jogo, bool podeTocarCena) {
    double t = agora();
    if (!C->canal.vivo()) {
        if (C->erro.empty()) C->erro = "A conexão com o anfitrião caiu.";
        return;
    }
    if (!C->pronto) {
        int r = conectado(C->canal.s);
        if (r < 0) {
            C->erro = "Não foi possível conectar. Confira o IP e se o anfitrião está com a sala aberta.";
            C->canal.limpar();
            return;
        }
        if (r == 0) {
            if (t - C->inicio > 8) {
                C->erro = "Tempo esgotado tentando conectar (IP certo? firewall?).";
                C->canal.limpar();
            }
            return;
        }
        C->pronto = true;
        C->ultimoContato = t;
        C->canal.enviar(C->ola);
    }
    // O que eu faço agora (a cada quadro).
    if (C->apresentado) {
        Escrita e;
        e.i32(M_ESTADO);
        e.i32(C->estado.dx);
        e.i32(C->estado.dy);
        e.f32(C->estado.mirX);
        e.f32(C->estado.mirY);
        e.i32((C->estado.atirar ? 1 : 0) | (C->estado.shift ? 2 : 0) | (C->estado.interagir ? 4 : 0));
        enviar(C->canal, e);
    }
    if (!C->canal.bomba()) {
        // O anfitrião pode ter deixado um último recado antes de desligar.
        std::vector<uint8_t> b;
        while (C->canal.receber(b)) {
            Leitura l(b);
            int tipo = l.i32();
            if (tipo == M_SALA_FECHADA) C->erro = "O anfitrião fechou a sala.";
            if (tipo == M_RECUSADO) C->erro = l.texto(400);
        }
        if (C->erro.empty()) C->erro = C->apresentado ? "A conexão com o anfitrião caiu." : "O anfitrião não respondeu.";
        C->canal.limpar();
        return;
    }
    std::vector<uint8_t> b;
    bool novaFoto = false;
    while (C->canal.vivo() && C->canal.receber(b)) {
        C->ultimoContato = t;
        Leitura l(b);
        int tipo = l.i32();
        switch (tipo) {
            case M_BEM_VINDO:
                C->vaga = l.numero(0, Multi::MAX_JOGADORES - 1);
                C->apresentado = l.fim();
                if (C->apresentado) {
                    Multi::ligar(jogo, C->vaga);
                    Multi::sessao().convidado = true;
                } else {
                    C->erro = "Resposta estranha do anfitrião.";
                    C->canal.limpar();
                }
                break;
            case M_RECUSADO:
                C->erro = l.texto(400);
                if (C->erro.empty()) C->erro = "O anfitrião recusou a entrada.";
                C->canal.limpar();
                break;
            case M_SALA_FECHADA:
                C->erro = "O anfitrião fechou a sala.";
                C->canal.limpar();
                break;
            case M_FOTO: {
                if (!C->apresentado) break;
                std::vector<uint8_t> d(b.begin() + 4, b.end()), foto;
                if (!aplicarDelta(C->fotoAnterior, d, foto) || !revelar(jogo, foto, C->cab)) {
                    C->erro = "A foto do mundo chegou estragada (versões diferentes?).";
                    C->canal.limpar();
                    break;
                }
                C->fotoAnterior.swap(foto);
                C->temFoto = true;
                C->fotos++;
                novaFoto = true;
                if (!C->cab.pausado) C->esperandoFimDaCena = false;
                break;
            }
            case M_MENSAGEM: {
                int t2 = l.numero(MSG_NORMAL, MSG_PERIGO);
                std::string s = l.texto();
                if (l.fim()) adicionarMensagem(jogo, s, (TipoMensagem)t2);
                break;
            }
            case M_CONQUISTA: {
                int id = l.numero(0, NUM_CONQUISTAS - 1);
                if (l.fim()) ganharConquista(jogo, id);
                break;
            }
            case M_SOM: {
                int n = l.numero(0, MAX_SONS_POR_QUADRO);
                for (int i = 0; i < n && l.ok; i++) {
                    int som = l.numero(0, NUM_SONS - 1), heroi = l.numero(0, Multi::MAX_JOGADORES - 1);
                    if (!l.ok) break;
                    // Os sons de um colega longe não tocam aqui.
                    const Combate::Heroi& h = Multi::heroiDe(heroi);
                    const Combate::Heroi& eu = Multi::heroiDe(Multi::local());
                    if (heroi == Multi::local() || std::hypot(h.x - eu.x, h.y - eu.y) <= 12) tocarSom((Som)som);
                }
                break;
            }
            case M_EFEITO: {
                int ef = l.i32(), x = l.numero(0, MAPA_LARGURA - 1), y = l.numero(0, MAPA_ALTURA - 1), v = l.i32();
                if (l.fim()) efeitoNoMapa(jogo, ef, x, y, v);
                break;
            }
            case M_BALAO: {
                int npc = l.i32(), heroi = l.numero(-1, Multi::MAX_JOGADORES - 1);
                int n = l.numero(0, 200);
                std::vector<std::string> linhas;
                for (int i = 0; i < n && l.ok; i++) linhas.push_back(l.texto());
                if (l.fim() && C->temFoto) mostrarBaloesDoNpc(jogo, npc, heroi, linhas);
                break;
            }
            case M_ESCOLHA: {
                int npc = l.i32();
                std::string titulo = l.texto();
                int n = l.numero(0, 8);
                std::vector<std::string> opcoes, descricoes;
                for (int i = 0; i < n && l.ok; i++) opcoes.push_back(l.texto());
                for (int i = 0; i < n && l.ok; i++) descricoes.push_back(l.texto());
                if (l.fim()) abrirPainelDeEscolha(npc, titulo, opcoes, descricoes);
                break;
            }
            case M_LOJA:
                C->lojaPedida = l.i32();
                break;
            case M_CENA:
                C->cenas.emplace_back(b.begin() + 4, b.end());
                break;
            case M_FIM_DA_CENA:
                C->esperandoFimDaCena = false;
                break;
            default:
                C->erro = "Mensagem desconhecida do anfitrião (versões diferentes?).";
                C->canal.limpar();
                break;
        }
    }
    if (novaFoto) Multi::atualizarVisaoDeTodos(jogo);
    if (C->canal.vivo() && t - C->ultimoContato > 8) {
        C->erro = "O anfitrião parou de responder.";
        C->canal.limpar();
    }
    // Uma cena chegou: mostra agora (ela pausa todo mundo).
    if (podeTocarCena && C->temFoto && !C->cenas.empty()) {
        std::vector<uint8_t> cena = C->cenas.front();
        C->cenas.pop_front();
        C->esperandoFimDaCena = true;
        tocarCenaDoMultiplayer(jogo, cena);
    }
}

}  // namespace

// =============================================================================
// PÚBLICO
// =============================================================================
bool abrirSala(Jogo& jogo, const std::string& nomeDaSala, std::string& erro) {
    // Uma sala salva já chega com o grupo ligado (os heróis que esperam a
    // volta de cada um e a vida dos monstros): isso fica.
    bool salva = Multi::ligado();
    Multi::Sessao grupo;
    int vidaDoGrupo = vidaDoGrupoPorcento();
    if (salva) grupo = Multi::sessao();
    fechar();
    if (salva) {
        Multi::sessao() = grupo;
        definirVidaDoGrupo(nullptr, vidaDoGrupo);
    }
    SISTEMA = new Sistema();
    if (!SISTEMA->ok) {
        erro = "Não foi possível ligar a rede deste computador.";
        fechar();
        return false;
    }
    A = new Anfitriao();
    A->ouvinte = ouvir();
    if (A->ouvinte == invalido) {
        erro = "Não foi possível abrir a porta " + std::to_string(PORTA_TCP) +
               " (outro jogo já está com uma sala aberta neste computador?).";
        fechar();
        return false;
    }
    A->busca = udpAbrir(PORTA_BUSCA);
    A->nomeDaSala = nomeDaSala;
    A->ultimoPasso = agora();
    PAPEL = ANFITRIAO;
    JOGO = &jogo;
    if (!Multi::ligado()) Multi::ligar(jogo, 0);
    return true;
}

void comecarPartida(Jogo& jogo) {
    if (!A) return;
    A->comecou = true;
    A->ultimoPasso = agora();
    // Mesma proporção da v1.36, inclusive quando uma sala salva é retomada.
    definirVidaDoGrupo(&jogo, 100 + 50 * (Multi::quantos() - 1));
}

bool partidaComecou() {
    if (A) return A->comecou;
    if (C) return C->cab.comecou;
    return true;
}

void fechar() {
    if (A) {
        Escrita e;
        e.i32(M_SALA_FECHADA);
        for (Convidado& cv : A->conv)
            if (cv.canal.vivo()) { cv.canal.enviar(e.b); cv.canal.bomba(); }
        if (A->ouvinte != invalido) CoopRede::fechar(A->ouvinte);
        if (A->busca != invalido) CoopRede::fechar(A->busca);
        delete A;
        A = nullptr;
    }
    if (C) {
        delete C;
        C = nullptr;
    }
    delete SISTEMA;
    SISTEMA = nullptr;
    PAPEL = SOLO;
    JOGO = nullptr;
    Multi::desligar();
    definirVidaDoGrupo(nullptr, 100);
}

bool conectar(Jogo& jogo, const std::string& ip, const Criacao& criacao, std::string& erro) {
    fechar();
    SISTEMA = new Sistema();
    if (!SISTEMA->ok) {
        erro = "Não foi possível ligar a rede deste computador.";
        fechar();
        return false;
    }
    uint32_t numero = 0;
    if (!textoParaIp(ip, numero)) {
        erro = "IP incompleto: use 4 números separados por ponto (ex.: 26.117.96.64).";
        fechar();
        return false;
    }
    C = new Cliente();
    C->canal.s = CoopRede::conectar(ip, C->pronto);
    if (!C->canal.vivo()) {
        erro = "IP inválido ou conexão indisponível.";
        fechar();
        return false;
    }
    // O Jogo do convidado só mostra o que chega do anfitrião.
    iniciarJogo(jogo, 1, false);
    jogo.modoAutomatico = false;
    jogo.historico.clear();
    jogo.tiposDoHistorico.clear();
    jogo.mensagensDoTurno.clear();
    Combate::reiniciar(jogo);
    Escrita e;
    e.i32(M_OLA);
    e.i32(PROTOCOLO);
    tamanhos(e);
    escreverCriacao(e, criacao);
    C->ola = e.b;
    C->inicio = C->ultimoContato = agora();
    if (C->pronto) C->canal.enviar(C->ola);
    PAPEL = CONVIDADO;
    JOGO = &jogo;
    return true;
}

int situacao() {
    if (!C) return A ? 2 : -1;
    if (!C->erro.empty()) return -1;
    if (!C->apresentado || !C->temFoto) return 0;
    return C->cab.comecou ? 2 : 1;
}
std::string erroDaConexao() { return C ? C->erro : ""; }

void quadro() {
    static bool dentro = false;
    if (PAPEL == SOLO || !JOGO) return;
    bool reentrou = dentro;   // uma cena (ou outra tela) aberta dentro do próprio quadro
    dentro = true;
    if (PAPEL == ANFITRIAO && A) quadroDoAnfitriao(*JOGO, !reentrou);
    if (PAPEL == CONVIDADO && C) quadroDoConvidado(*JOGO, !reentrou);
    dentro = reentrou;
}

std::vector<Vaga> vagas() {
    std::vector<Vaga> v(Multi::MAX_JOGADORES);
    if (!JOGO) return v;
    for (int k = 0; k < Multi::MAX_JOGADORES; k++) {
        if (!Multi::ocupado(k)) continue;
        const Jogador& j = Multi::jogadorDe(*JOGO, k);
        const Multi::Participante& p = Multi::sessao().p[k];
        v[k].ocupada = true;
        v[k].remota = p.remoto;
        v[k].conectada = p.conectado;
        v[k].nome = j.nome;
        v[k].elemento = j.elemento;
        v[k].cor = j.cor;
        v[k].nivel = j.nivel;
    }
    return v;
}

std::vector<std::string> meusIps() {
    std::vector<std::string> v;
    for (uint32_t ip : meusEnderecos()) v.push_back(ipParaTexto(ip));
    return v;
}

// ---- Cenas ------------------------------------------------------------------------
void cenaComecou(const std::vector<uint8_t>& cena) {
    if (PAPEL != ANFITRIAO || !A) return;
    A->pausado = true;
    A->cenaDesde = agora();
    for (int k = 0; k < Multi::MAX_JOGADORES; k++) A->conv[k].cenaPronta = !A->conv[k].apresentado;
    Escrita e;
    e.i32(M_CENA);
    e.bruto(cena.data(), cena.size());
    for (int k = 0; k < Multi::MAX_JOGADORES; k++)
        if (A->conv[k].apresentado) enviar(A->conv[k].canal, e);
}
void cenaTerminou() {
    if (PAPEL == CONVIDADO && C) {
        Escrita e;
        e.i32(M_ACAO);
        e.i32(A_CENA_OK);
        e.i32(0);
        e.i32(0);
        e.i32(0);
        enviar(C->canal, e);
    }
}
bool esperandoCena(int& prontos, int& total) {
    prontos = total = 0;
    if (PAPEL == CONVIDADO && C) {
        prontos = C->cab.cenaProntos;
        total = C->cab.cenaTotal;
        return C->esperandoFimDaCena && C->canal.vivo();
    }
    if (PAPEL != ANFITRIAO || !A || !A->pausado) return false;
    for (int k = 0; k < Multi::MAX_JOGADORES; k++) {
        if (!A->conv[k].apresentado) continue;
        total++;
        if (A->conv[k].cenaPronta) prontos++;
    }
    // Todos terminaram (ou passou 1 minuto): o jogo volta para todos.
    if (prontos >= total || agora() - A->cenaDesde > 60) {
        A->pausado = false;
        A->ultimoPasso = agora();
        Escrita e;
        e.i32(M_FIM_DA_CENA);
        for (int k = 0; k < Multi::MAX_JOGADORES; k++)
            if (A->conv[k].apresentado) enviar(A->conv[k].canal, e);
        return false;
    }
    return true;
}
bool proximaCena(std::vector<uint8_t>& cena) {
    if (!C || C->cenas.empty()) return false;
    cena = C->cenas.front();
    C->cenas.pop_front();
    return true;
}

// ---- Balões, escolha e loja ----------------------------------------------------
void balaoDoNpc(int npc, int heroi, const std::vector<std::string>& linhas) {
    if (!JOGO) return;
    mostrarBaloesDoNpc(*JOGO, npc, heroi, linhas);
    if (PAPEL != ANFITRIAO || !A) return;
    Escrita e;
    e.i32(M_BALAO);
    e.i32(npc);
    e.i32(heroi);
    e.i32((int)std::min<size_t>(linhas.size(), 200));
    for (size_t i = 0; i < linhas.size() && i < 200; i++) e.texto(linhas[i]);
    A->paraTodos.push_back(e.b);
}

void escolhaParaOAtivo(int npc, const std::string& titulo, const std::vector<std::string>& opcoes,
                       const std::vector<std::string>& descricoes) {
    int k = Multi::ativo();
    if (!Multi::ativoRemoto()) {
        abrirPainelDeEscolha(npc, titulo, opcoes, descricoes);
        return;
    }
    if (!A || !A->conv[k].apresentado) return;
    Escrita e;
    e.i32(M_ESCOLHA);
    e.i32(npc);
    e.texto(titulo);
    int n = (int)std::min<size_t>(opcoes.size(), 8);
    e.i32(n);
    for (int i = 0; i < n; i++) e.texto(opcoes[i]);
    for (int i = 0; i < n; i++) e.texto(i < (int)descricoes.size() ? descricoes[i] : "");
    enviar(A->conv[k].canal, e);
}

bool lojaParaOAtivo(int npc) {
    if (!Multi::ativoRemoto()) return false;   // o anfitrião abre a dele ali mesmo
    int k = Multi::ativo();
    if (A && A->conv[k].apresentado) {
        Escrita e;
        e.i32(M_LOJA);
        e.i32(npc);
        enviar(A->conv[k].canal, e);
    }
    return true;
}
int lojaPedida() {
    if (!C) return -1;
    int n = C->lojaPedida;
    C->lojaPedida = -1;
    return n;
}

// ---- Sons e efeitos ---------------------------------------------------------------
void aoTocarSom(int som) {
    if (PAPEL != ANFITRIAO || !A || som == SOM_MENU) return;
    if (A->sons.size() < 64) A->sons.push_back({ som, Multi::ativo() });
}
bool tocarAqui(int som) {
    (void)som;
    if (PAPEL != ANFITRIAO || !JOGO || Multi::ativo() == Multi::local()) return true;
    const Combate::Heroi& h = Multi::heroiDe(Multi::ativo());
    const Combate::Heroi& eu = Multi::heroiDe(Multi::local());
    return std::hypot(h.x - eu.x, h.y - eu.y) <= 12;
}
void aoEfeito(int efeito, int x, int y, int valor) {
    if (PAPEL != ANFITRIAO || !A) return;
    Escrita e;
    e.i32(M_EFEITO);
    e.i32(efeito);
    e.i32(x);
    e.i32(y);
    e.i32(valor);
    if (A->paraTodos.size() < 256) A->paraTodos.push_back(e.b);
}

int fotosRecebidas() { return C ? C->fotos : 0; }

}  // namespace RedeMulti
