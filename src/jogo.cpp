// jogo.cpp
#include "jogo.h"
#include "combate.h"
#include "loja.h"
#include "sala_do_chefe.h"
#include "conquistas.h"
#include "salvar.h"
#include "tema.h"
#include "aleatorio.h"
#include "terminal.h"
#include "tela.h"
#include "pontuacao.h"
#include "som.h"
#include "dicas.h"
#include "bestiario.h"
#include "dificuldade.h"
#include "opcoes.h"
#include "multi.h"
#include <algorithm>

Mapa& mapaAtual(Jogo& jogo) {
    return jogo.andares[jogo.andar - 1].mapa;
}

const Mapa& mapaAtual(const Jogo& jogo) {
    return jogo.andares[jogo.andar - 1].mapa;
}

Andar& andarAtual(Jogo& jogo) {
    return jogo.andares[jogo.andar - 1];
}

const Andar& andarAtual(const Jogo& jogo) {
    return jogo.andares[jogo.andar - 1];
}

// Gera o andar se for a primeira visita. Cada andar tem sua própria semente,
// derivada da semente da partida — então a mesma partida sempre tem os
// mesmos andares (e os mesmos monstros), não importa a ordem das visitas.
static Andar& prepararAndar(Jogo& jogo, int numero) {
    Andar& a = jogo.andares[numero - 1];
    if (!a.gerado) {
        uint32_t sementeDoAndar = misturar(jogo.semente, (uint32_t)numero);
        gerarAndar(a.mapa, a.escadas, sementeDoAndar, numero == NUM_ANDARES, &a.tesouro);
        for (int y = 0; y < MAPA_ALTURA; y++) {
            for (int x = 0; x < MAPA_LARGURA; x++) {
                a.descoberto[y][x] = false;
                a.cheiro[y][x] = 0;
            }
        }
        a.numMonstros = 0;
        a.numArmadilhas = 0;
        a.numNpcs = 0;
        a.chavesGuardadas = 0;
        a.salaDoChefe.existe = false;
        for (auto& linha : a.enfeites) for (char& e : linha) e = 0;
        prepararSalaDaLoja(a, numero);   // antes dos monstros: lá dentro ninguém nasce
        // Tema do andar: poças d'água (4-6), lápides (7-9) ou poças de lava (10-12).
        decorarAndar(a, numero, misturar(jogo.semente, (uint32_t)numero + 4000));
        int chegadaX = a.escadas.chegadaSobeX, chegadaY = a.escadas.chegadaSobeY;
        if (jogo.comMonstros) {
            // Semente separada: os monstros não mudam o desenho do mapa.
            povoarAndar(a, numero, misturar(jogo.semente, (uint32_t)numero + 1000), chegadaX, chegadaY);
            // No último andar, o chefe final espera no ponto mais distante.
            if (numero == NUM_ANDARES) {
                colocarChefe(a, chegadaX, chegadaY, jogo.elementoDaEspecie[tipoDoChefe()]);
            }
            // Cada monstro recebe o elemento sorteado para a sua espécie.
            for (int i = 0; i < a.numMonstros; i++) {
                a.monstros[i].elemento = jogo.elementoDaEspecie[a.monstros[i].tipo];
            }
        }
        // Itens depois dos monstros: a chave pode ficar com um deles.
        espalharItens(a, numero, misturar(jogo.semente, (uint32_t)numero + 2000));
        // Caixas, armadilhas e NPCs por último, nos lugares que sobraram.
        colocarCenario(a, numero, misturar(jogo.semente, (uint32_t)numero + 3000), chegadaX, chegadaY);
        colocarNpcs(a, numero, chegadaX, chegadaY);
        // Surpresas do andar: fonte, altar, baú dourado, arena, viajante.
        a.numEspeciais = 0;
        if (jogo.comMonstros) colocarSalasEspeciais(a, numero, misturar(jogo.semente, (uint32_t)numero + 5000));
        // v1.24: a sala feita à mão do chefe do andar (3, 6, 9, 12 e 13), por último.
        carimbarSalaDoChefe(jogo, a, numero, misturar(jogo.semente, (uint32_t)numero + 6000));
        a.gerado = true;
    }
    return a;
}

void voltarAoComecoDoAndar(Jogo& jogo, int numero) {
    Andar& a = prepararAndar(jogo, numero);
    jogo.andar = numero;
    jogo.jogador.x = a.escadas.chegadaSobeX;
    jogo.jogador.y = a.escadas.chegadaSobeY;
    jogo.jogador.mochila[I_CHAVE] = a.chavesGuardadas;
    if (numero > jogo.andarMaisFundo) jogo.andarMaisFundo = numero;
}

// -----------------------------------------------------------------------------
// MENSAGENS
// -----------------------------------------------------------------------------
const size_t TAMANHO_DO_HISTORICO = 100;

void adicionarMensagem(Jogo& jogo, const std::string& texto, TipoMensagem tipo) {
    // v1.36: anúncio do mundo no multiplayer (vai para o registro de todos).
    if (Multi::ligado() && Multi::paraTodos()) {
        Multi::mensagemParaTodos(jogo, texto, tipo);
        return;
    }
    if (Multi::ligado()) Multi::guardarParaARede(texto, tipo);
    jogo.mensagensDoTurno.push_back(texto);
    if (tipo > jogo.tipoDoTurno) jogo.tipoDoTurno = tipo;
    jogo.historico.push_back(texto);
    jogo.tiposDoHistorico.push_back(tipo);
    if (jogo.historico.size() > TAMANHO_DO_HISTORICO) {
        jogo.historico.erase(jogo.historico.begin());
        jogo.tiposDoHistorico.erase(jogo.tiposDoHistorico.begin());
    }
    // Mensagem importante: também aparece em destaque no topo do mapa.
    if (tipo != MSG_NORMAL) {
        jogo.faixa = texto;
        jogo.tipoDaFaixa = tipo;
        jogo.faixaAte = relogioMs() + TEMPO_DA_FAIXA_MS;
    }
}

// -----------------------------------------------------------------------------
// ATRIBUTOS DO JOGADOR
// -----------------------------------------------------------------------------
// Atributo final = valor do nível + pontos distribuídos + bônus dos cristais
// + bônus do equipamento.
void recalcularAtributos(Jogador& j) {
    const int* pontos = j.atributos;
    j.vidaMaxima = vidaPeloNivel(BASE_VIDA_JOGADOR, j.nivel) + j.bonusVida + 3 * pontos[CONSTITUICAO];
    j.ataque     = atributoPeloNivel(BASE_ATAQUE_JOGADOR, j.nivel) + j.bonusAtaque + pontos[FORCA];
    j.defesa     = atributoPeloNivel(BASE_DEFESA_JOGADOR, j.nivel) + j.bonusDefesa + pontos[CONSTITUICAO] / 2;
    j.velocidade = atributoPeloNivel(BASE_VELOCIDADE_JOGADOR, j.nivel) + j.bonusVelocidade + pontos[AGILIDADE];
    j.precisaoExtra = 3 * pontos[DESTREZA];
    j.criticoExtra  = pontos[DESTREZA];
    j.esquiva       = pontos[AGILIDADE];          // 1% por ponto (v1.22; antes 2%, até 40%)
    if (j.esquiva > 25) j.esquiva = 25;

    if (j.arma != nullptr) {
        j.ataque += j.arma->bonusAtaque;
    }
    if (j.escudo != nullptr) {
        j.defesa += j.escudo->bonusDefesa;
        j.velocidade += j.escudo->bonusVelocidade;   // negativo no escudo pesado
    }
    if (j.velocidade < 1) j.velocidade = 1;
}

// -----------------------------------------------------------------------------
// VISÃO, LUZ E CHEIRO
// -----------------------------------------------------------------------------
// Alcance da visão "em linha reta". É grande de propósito: o que limita o que
// o jogador vê é a LUZ. Uma sala iluminada por tocha é vista de longe; um
// corredor escuro, só até onde a luz do jogador alcança.
const int ALCANCE_DA_VISAO = 80;

const Luz COR_LUZ_JOGADOR = { 1.00f, 0.96f, 0.88f }; // branco amarelado
const Luz COR_LUZ_LAVA    = { 0.55f, 0.18f, 0.05f }; // vermelho fraco (cada casa de lava)
const int RAIO_LUZ_TOCHA  = 7;

// Como no Brogue, a luz do jogador enfraquece conforme ele desce:
// raio 9 nos andares 1-3, 8 nos andares 4-6, ..., 5 no andar 13.
int raioDaLuzDoJogador(const Jogo& jogo) {
    int raio = 9 - (jogo.andar - 1) / 3;
    if (jogo.jogador.lanterna) raio += 2;
    return raio;
}

void atualizarVisao(Jogo& jogo) {
    const Mapa& mapa = mapaAtual(jogo);
    Andar& andar = andarAtual(jogo);
    int jx = jogo.jogador.x;
    int jy = jogo.jogador.y;

    // 1. Luz: a do jogador + a de todas as tochas do andar.
    // Primeiro só as tochas e a lava (onde a sombra aparece: luzDeTocha),
    // depois a luz do jogador por cima.
    apagarLuzes(jogo.luz);
    // A cor das tochas depende do tema do andar; a lava também ilumina.
    Luz corDaTocha = FICHAS_DOS_TEMAS[temaDoAndar(jogo.andar)].luzDaTocha;
    for (int y = 0; y < MAPA_ALTURA; y++) {
        for (int x = 0; x < MAPA_LARGURA; x++) {
            if (mapa.celulas[y][x] == TOCHA) {
                adicionarLuz(mapa, x, y, RAIO_LUZ_TOCHA, corDaTocha, jogo.luz);
            } else if (mapa.celulas[y][x] == LAVA) {
                adicionarLuz(mapa, x, y, 2, COR_LUZ_LAVA, jogo.luz);
            }
        }
    }
    for (int y = 0; y < MAPA_ALTURA; y++) {
        for (int x = 0; x < MAPA_LARGURA; x++) jogo.luzDeTocha[y][x] = brilho(jogo.luz[y][x]) >= LUZ_MINIMA_PARA_VER;
    }
    adicionarLuz(mapa, jx, jy, raioDaLuzDoJogador(jogo), COR_LUZ_JOGADOR, jogo.luz);
    // v1.36 (multiplayer): os colegas também carregam luz.
    if (Multi::ligado()) {
        for (int k = 0; k < Multi::MAX_JOGADORES; k++) {
            if (k == Multi::ativo() || !Multi::ocupado(k)) continue;
            const Jogador& c = Multi::jogadorDe(jogo, k);
            int raio = raioDaLuzDoJogador(jogo) - (jogo.jogador.lanterna ? 2 : 0) + (c.lanterna ? 2 : 0);
            adicionarLuz(mapa, c.x, c.y, raio, COR_LUZ_JOGADOR, jogo.luz);
        }
    }

    // 2. Linha de visão (também usada pelos monstros para "ver" o jogador).
    calcularCampoDeVisao(mapa, jx, jy, ALCANCE_DA_VISAO, jogo.linhaDeVisao);

    // 3. Visível = em linha reta E iluminado. Tudo o que é visto vai para a memória.
    for (int y = 0; y < MAPA_ALTURA; y++) {
        for (int x = 0; x < MAPA_LARGURA; x++) {
            bool iluminado = brilho(jogo.luz[y][x]) >= LUZ_MINIMA_PARA_VER;
            jogo.visivel[y][x] = jogo.linhaDeVisao[y][x] && iluminado;
            if (jogo.visivel[y][x]) {
                andar.descoberto[y][x] = true;
            }
        }
    }
    jogo.visivel[jy][jx] = true;
    andar.descoberto[jy][jx] = true;
    // v1.36 (multiplayer): cada um vê também o que os colegas veem (a linha de
    // visão deles, iluminada).
    if (Multi::ligado()) {
        for (int k = 0; k < Multi::MAX_JOGADORES; k++) {
            if (k == Multi::ativo() || !Multi::ocupado(k)) continue;
            const Multi::Vez& v = Multi::vezGuardada(k);
            for (int y = 0; y < MAPA_ALTURA; y++)
                for (int x = 0; x < MAPA_LARGURA; x++)
                    if (v.linhaDeVisao[y][x] && brilho(jogo.luz[y][x]) >= LUZ_MINIMA_PARA_VER) jogo.visivel[y][x] = true;
            const Jogador& c = v.jogador;
            if (dentroDoMapa(c.x, c.y)) jogo.visivel[c.y][c.x] = true;
        }
    }

    // Itens vistos ficam na memória do mapa.
    for (int i = 0; i < andar.numItens; i++) {
        ItemNoChao& item = andar.itens[i];
        if (item.ativo && jogo.visivel[item.y][item.x]) item.visto = true;
    }
    // Monstros vistos entram no bestiário.
    for (int i = 0; i < andar.numMonstros; i++) {
        const Monstro& m = andar.monstros[i];
        bool disfarcado = (tipoDe(m).especial & DISFARCADO) && m.estado == DORMINDO;   // o fungo parado
        if (monstroAVista(jogo, m) && !disfarcado) registrarAvistado(jogo, m);
    }

    // 4. Distância (BFS) de cada célula até o jogador: os monstros que estão
    //    caçando seguem esse "mapa" na direção dos números menores.
    calcularDistancias(mapa, jx, jy, jogo.distanciaAteJogador);
}

// O jogador deixa cheiro em tudo o que está na linha de visão dele. O valor
// cresce com o turno (cheiro novo vale mais que cheiro velho) e diminui com a
// distância (perto do jogador, cheiro mais forte). Um monstro que perdeu o
// jogador de vista anda sempre para o vizinho de cheiro mais forte.
static void deixarCheiro(Jogo& jogo) {
    Andar& andar = andarAtual(jogo);
    int jx = jogo.jogador.x, jy = jogo.jogador.y;
    for (int y = 0; y < MAPA_ALTURA; y++) {
        for (int x = 0; x < MAPA_LARGURA; x++) {
            if (!jogo.linhaDeVisao[y][x]) continue;
            int dx = x > jx ? x - jx : jx - x;
            int dy = y > jy ? y - jy : jy - y;
            int maior = dx > dy ? dx : dy, menor = dx > dy ? dy : dx;
            int valor = 1000 + 3 * jogo.passos - (2 * maior + menor);
            if (valor > andar.cheiro[y][x]) andar.cheiro[y][x] = valor;
        }
    }
}

// -----------------------------------------------------------------------------
// ANDARES
// -----------------------------------------------------------------------------
static void casasPerto(const Andar& andar, int x0, int y0, int quantas, int xs[], int ys[]);
static void desmaioDoGrupo(Jogo& jogo, const std::string& causa);

// Leva o jogador para outro andar. Quem desce chega na frente da escada que
// sobe do novo andar; quem sobe chega na frente da escada que desce.
// v1.36: no multiplayer o grupo vai junto (ver grupoNaEscada).
static void irParaAndar(Jogo& jogo, int novoAndar) {
    bool descendo = novoAndar > jogo.andar;
    tocarSom(SOM_ESCADA);
    // A chave só abre a porta do próprio andar: ela fica guardada aqui e
    // volta para a mochila se o jogador voltar. (Multiplayer: as chaves de
    // todos ficam guardadas juntas; quem voltar primeiro leva.)
    Jogador& j = jogo.jogador;
    if (Multi::ligado()) {
        for (int k = 0; k < Multi::MAX_JOGADORES; k++) {
            if (k == Multi::ativo() || !Multi::ocupado(k)) continue;
            Jogador& c = Multi::jogadorDe(jogo, k);
            j.mochila[I_CHAVE] += c.mochila[I_CHAVE];
            c.mochila[I_CHAVE] = 0;
        }
    }
    int andarAnterior = jogo.andar;
    andarAtual(jogo).chavesGuardadas = j.mochila[I_CHAVE];
    Andar& destino = prepararAndar(jogo, novoAndar);
    j.mochila[I_CHAVE] = destino.chavesGuardadas;
    jogo.andar = novoAndar;
    if (novoAndar > jogo.andarMaisFundo) jogo.andarMaisFundo = novoAndar;
    // v1.26: chegou ao último andar sem perder nenhuma vida.
    if (novoAndar == NUM_ANDARES && j.vidas >= dificuldadeAtual().vidas) ganharConquista(jogo, C_SEM_TROPECOS);
    acompanharJogador(jogo);

    if (descendo) {
        jogo.jogador.x = destino.escadas.chegadaSobeX;
        jogo.jogador.y = destino.escadas.chegadaSobeY;
        adicionarMensagem(jogo, "Você desce para o andar " + std::to_string(novoAndar) + ".");
        if (jogo.andares[andarAnterior - 1].chavesGuardadas > 0) {
            adicionarMensagem(jogo, "A chave do andar " + std::to_string(andarAnterior) +
                                    " ficou para trás: ela só abre a porta daquele andar.");
        }
        if (novoAndar == NUM_ANDARES) {
            adicionarMensagem(jogo, "Você chegou ao fundo da masmorra. O Senhor das Profundezas está aqui.", MSG_PERIGO);
        }
    } else {
        jogo.jogador.x = destino.escadas.chegadaDesceX;
        jogo.jogador.y = destino.escadas.chegadaDesceY;
        adicionarMensagem(jogo, "Você sobe para o andar " + std::to_string(novoAndar) + ".");
    }
    // Chegou a um trecho novo da masmorra (minas, caverna, vulcão, trono).
    int tema = temaDoAndar(novoAndar);
    if (descendo && tema != temaDoAndar(andarAnterior)) {
        const FichaDoTema& f = FICHAS_DOS_TEMAS[tema];
        // (Na versão gráfica o nome também aparece grande no meio do mapa.)
        adicionarMensagem(jogo, std::string(f.nome) + ": " + f.frase);
    }
    // v1.36: os colegas chegam junto, nas casas livres mais perto.
    if (Multi::ligado()) {
        Multi::sessao().p[Multi::ativo()].escada = 0;
        int xs[Multi::MAX_JOGADORES], ys[Multi::MAX_JOGADORES];
        casasPerto(destino, j.x, j.y, Multi::MAX_JOGADORES, xs, ys);
        int n = 1;   // a 1a casa é a de quem entrou na escada
        std::string mensagem = descendo ? "Você desce para o andar " + std::to_string(novoAndar) + "."
                                        : "Você sobe para o andar " + std::to_string(novoAndar) + ".";
        int quem = Multi::ativo();
        for (int k = 0; k < Multi::MAX_JOGADORES; k++) {
            if (k == quem || !Multi::ocupado(k)) continue;
            Multi::Como como(jogo, k);
            Multi::sessao().p[k].escada = 0;
            jogo.jogador.x = xs[n];
            jogo.jogador.y = ys[n];
            n++;
            jogo.descansando = false;
            jogo.esperaDoJogadorMs = 0;
            adicionarMensagem(jogo, mensagem);
        }
        Multi::atualizarVisaoDeTodos(jogo);
    }
    // Salva sozinho a cada andar novo (se o jogo fechar de repente, perde pouco).
    salvarPartida(jogo);
}

// O jogador começa no nível 5 com uma adaga. As vidas e as poções
// dependem da dificuldade (ver aplicarCriacao).
static void jogadorInicial(Jogador& j) {
    for (int i = 0; i < NUM_TIPOS_DE_ITEM; i++) j.mochila[i] = 0;
    j.arma = &TIPOS_DE_ITEM[I_ADAGA];
    j.escudo = nullptr;
    j.bonusVida = j.bonusAtaque = j.bonusDefesa = j.bonusVelocidade = 0;
    j.moedas = 0;
    j.mochilaDeCouro = false;
    j.lanterna = false;
    j.nivel = NIVEL_INICIAL;
    j.experiencia = experienciaParaNivel(NIVEL_INICIAL);
}

void entrarNoMultiplayer(Jogo& jogo, int k, const Criacao& criacao) {
    const Jogador& anfitriao = Multi::jogadorDe(jogo, Multi::local());
    int x0 = anfitriao.x, y0 = anfitriao.y, vidas = anfitriao.vidas;
    std::string nome = criacao.nome.empty() ? "Aventureiro" : criacao.nome;
    // Uma casa livre perto do anfitrião, sem outro herói em cima.
    int xs[Multi::MAX_JOGADORES + 1], ys[Multi::MAX_JOGADORES + 1];
    casasPerto(andarAtual(jogo), x0, y0, Multi::MAX_JOGADORES + 1, xs, ys);
    int x = xs[0], y = ys[0];
    for (int q = 0; q <= Multi::MAX_JOGADORES; q++)
        if (!Multi::heroiNaCasa(jogo, xs[q], ys[q])) { x = xs[q]; y = ys[q]; break; }
    bool remoto = Multi::sessao().p[k].remoto;
    Multi::sessao().p[k] = Multi::Participante();
    Multi::sessao().p[k].ocupado = true;
    Multi::sessao().p[k].remoto = remoto;
    {
        Multi::Como como(jogo, k);
        Jogador& j = jogo.jogador;
        jogadorInicial(j);
        Criacao c = criacao;
        c.dificuldade = nivelDaDificuldade();   // vale a do anfitrião
        aplicarCriacao(jogo, c);
        j.vidas = vidas;                        // as vidas são do grupo
        j.x = x;
        j.y = y;
        jogo.esperaDoJogadorMs = 0;
        jogo.descansando = jogo.furtivo = jogo.furtivoLigado = false;
        jogo.msDeDescanso = jogo.segundosDeDescanso = 0;
        jogo.mensagensDoTurno.clear();
        jogo.historico.clear();
        jogo.tiposDoHistorico.clear();
        jogo.tipoDoTurno = MSG_NORMAL;
        jogo.faixa = "";
        jogo.faixaAte = 0;
        jogo.chefeAVista = false;
        Combate::reiniciarHeroi(jogo, 2.0f);
        adicionarMensagem(jogo, "Você entra na masmorra com o grupo. Boa sorte, " + nome + "!");
    }
    for (int q = 0; q < Multi::MAX_JOGADORES; q++) {
        if (q == k || !Multi::ocupado(q)) continue;
        Multi::Como como(jogo, q);
        adicionarMensagem(jogo, nome + " entrou no grupo!", MSG_BOA);
    }
    Multi::atualizarVisaoDeTodos(jogo);
}

void reposicionarNoMultiplayer(Jogo& jogo, int k) {
    const Jogador& anfitriao = Multi::jogadorDe(jogo, Multi::local());
    int xs[Multi::MAX_JOGADORES + 1], ys[Multi::MAX_JOGADORES + 1];
    casasPerto(andarAtual(jogo), anfitriao.x, anfitriao.y, Multi::MAX_JOGADORES + 1, xs, ys);
    Jogador& j = Multi::jogadorDe(jogo, k);
    for (int q = 0; q <= Multi::MAX_JOGADORES; q++)
        if (!Multi::heroiEm(jogo, xs[q], ys[q], k) && !(xs[q] == anfitriao.x && ys[q] == anfitriao.y)) {
            j.x = xs[q];
            j.y = ys[q];
            break;
        }
    Multi::heroiDe(k).x = (float)j.x;
    Multi::heroiDe(k).y = (float)j.y;
}

void conferirGrupoCaido(Jogo& jogo) {
    if (!Multi::ligado() || jogo.morto || jogo.venceu || Multi::alguemDePe(jogo)) return;
    if (Multi::quantos() == 0) return;
    desmaioDoGrupo(jogo, "derrotado nas profundezas");
}

void iniciarJogo(Jogo& jogo, uint32_t semente, bool comMonstros) {
    jogo.semente = semente;
    jogo.comMonstros = comMonstros;
    iniciarGerador(jogo.sorte, misturar(semente, 0xC0FFEEu));
    sortearElementosDasEspecies(jogo, misturar(semente, 777u));
    for (int i = 0; i < NUM_ANDARES; i++) {
        jogo.andares[i].gerado = false;
    }

    jogo.andar = 1;
    Andar& primeiro = prepararAndar(jogo, 1);

    Jogador& j = jogo.jogador;
    jogadorInicial(j);
    j.x = primeiro.escadas.chegadaSobeX;
    j.y = primeiro.escadas.chegadaSobeY;
    // Personagem padrão (os testes usam este; o jogo de verdade troca pelo
    // que o jogador criou, com aplicarCriacao).
    Criacao padrao;
    criacaoPadrao(padrao);
    padrao.atributos[FORCA] = 2;
    padrao.atributos[CONSTITUICAO] = 1;
    padrao.atributos[DESTREZA] = 1;
    padrao.atributos[AGILIDADE] = 1;
    padrao.pontosLivres = 0;
    aplicarCriacao(jogo, padrao);

    jogo.passos = 0;
    jogo.tempoMs = 0;
    jogo.esperaDoJogadorMs = 0;
    jogo.descansando = false;
    jogo.furtivo = false;
    jogo.furtivoLigado = false;
    jogo.especiesVistasNaPartida = 0;
    jogo.especiesEnfrentadasNaPartida = 0;
    jogo.encontrosComOChefe = 0;
    jogo.chefeAVista = false;
    jogo.portaoFechado = false;
    jogo.msDeDescanso = 0;
    jogo.segundosDeDescanso = 0;
    jogo.monstrosMortos = 0;
    jogo.itensColetados = 0;
    jogo.andarMaisFundo = 1;
    jogo.morto = false;
    jogo.venceu = false;
    jogo.rankingRegistrado = false;
    jogo.pontuacaoFinal = 0;
    jogo.posicaoNoRanking = -1;
    jogo.causaDaMorte = "";
    jogo.algoz = -1;
    jogo.conquistasDaPartida = 0;
    jogo.conquistasNovas = 0;
    jogo.rodando = true;
    jogo.mensagensDoTurno.clear();
    jogo.tipoDoTurno = MSG_NORMAL;
    jogo.historico.clear();
    jogo.tiposDoHistorico.clear();
    jogo.faixa = "";
    jogo.faixaAte = 0;
    adicionarMensagem(jogo, "Você desce a escadaria iluminada por tochas. As portas se fecham atrás de você.");
    atualizarVisao(jogo);
}

static std::string comMaiusculaInicial(std::string texto) {
    if (!texto.empty() && texto[0] >= 'a' && texto[0] <= 'z') texto[0] = texto[0] - 'a' + 'A';
    return texto;
}

// -----------------------------------------------------------------------------
// LUTAS E VIDAS
// -----------------------------------------------------------------------------
static std::string umOuUma(const TipoMonstro& t) {
    return (std::string(t.artigo) == "a") ? "uma " : "um ";
}

static std::string nomeComArtigoDoMonstro(const Monstro& m) {
    return std::string(tipoDe(m).artigo) + " " + nomeDaEspecie(m);
}

// O chefe (final ou mini-chefe) e os ajudantes dele: lutam juntos, na sala deles.
static bool doGrupoDoChefe(const Monstro& m) {
    return m.vivo && (m.guarda || (tipoDe(m).especial & (CHEFE | MINI_CHEFE)));
}

// Quem caçava (e o grupo do chefe) se recupera e volta a vagar, e o portão
// da sala do chefe abre de novo (ver desmaiar).
static void monstrosSeRecuperam(Jogo& jogo) {
    desistirDaArena(jogo);
    for (int i = 0; i < andarAtual(jogo).numMonstros; i++) {
        Monstro& m = andarAtual(jogo).monstros[i];
        if (!m.vivo || (m.estado != CACANDO && !doGrupoDoChefe(m))) continue;
        m.vida = vidaMaximaDoMonstro(m);
        m.estado = VAGANDO;
        m.turnosDeTregua = 10;
    }
    jogo.portaoFechado = false;
}

// As casas livres mais perto de (x0, y0), em ordem (sem monstro em cima): a
// 1a é para o herói, as outras para os colegas (multiplayer).
static void casasPerto(const Andar& andar, int x0, int y0, int quantas, int xs[], int ys[]) {
    static int distancia[MAPA_ALTURA][MAPA_LARGURA];
    calcularDistancias(andar.mapa, x0, y0, distancia);
    for (int k = 0; k < quantas; k++) {
        int melhorX = x0, melhorY = y0, melhor = 1000000;
        for (int y = 0; y < MAPA_ALTURA; y++) {
            for (int x = 0; x < MAPA_LARGURA; x++) {
                int d = distancia[y][x];
                if (d == INALCANCAVEL || d >= melhor || monstroEm(andar, x, y) >= 0) continue;
                if (npcEm(andar, x, y) >= 0 || especialEm(andar, x, y) >= 0) continue;
                bool usada = false;
                for (int q = 0; q < k; q++) usada = usada || (xs[q] == x && ys[q] == y);
                if (usada) continue;
                melhor = d;
                melhorX = x;
                melhorY = y;
            }
        }
        xs[k] = melhorX;
        ys[k] = melhorY;
    }
}

// v1.36 (multiplayer): todos caíram. O grupo gasta uma vida e acorda na
// entrada do andar (sem vidas, fim de jogo).
static void desmaioDoGrupo(Jogo& jogo, const std::string& causa) {
    int vidas = jogo.jogador.vidas - 1;
    Multi::paraCada(jogo, [&](int) {
        jogo.jogador.vidas = vidas;
        jogo.descansando = false;
    });
    Multi::sessao().desmaiosDoGrupo++;
    tocarSom(SOM_DERROTA);
    if (vidas <= 0) {
        jogo.morto = true;
        jogo.causaDaMorte = causa;
        tocarMusica(SEM_MUSICA);
        return;
    }
    monstrosSeRecuperam(jogo);
    int xs[Multi::MAX_JOGADORES], ys[Multi::MAX_JOGADORES];
    const Andar& andar = andarAtual(jogo);
    casasPerto(andar, andar.escadas.chegadaSobeX, andar.escadas.chegadaSobeY, Multi::MAX_JOGADORES, xs, ys);
    Combate::reiniciarMundo(jogo);
    int n = 0;
    std::string restam = (vidas == 1) ? "Resta 1 vida." : "Restam " + std::to_string(vidas) + " vidas.";
    Multi::paraCada(jogo, [&](int k) {
        Multi::Participante& p = Multi::sessao().p[k];
        p.caido = false;
        p.resgate = 0;
        p.escada = 0;
        Jogador& j = jogo.jogador;
        j.x = xs[n];
        j.y = ys[n];
        n++;
        j.vida = j.vidaMaxima;
        Combate::reiniciarHeroi(jogo, 2.0f);
        adicionarMensagem(jogo, "O grupo todo caiu e acordou na entrada do andar. " + restam, MSG_PERIGO);
    });
    Multi::atualizarVisaoDeTodos(jogo);
    tocarMusica(MUSICA_MASMORRA);
}

// v1.36 (multiplayer): o herói ativo caiu. Fica no chão até um colega
// levantar (Multi::depoisDoTempo); se ninguém mais estiver de pé, o grupo
// inteiro desmaia.
static void cairNoMultiplayer(Jogo& jogo, const std::string& causa) {
    Multi::Participante& p = Multi::sessao().p[Multi::ativo()];
    if (p.caido) return;
    p.caido = true;
    p.resgate = 0;
    p.escada = 0;
    jogo.jogador.vida = 0;
    jogo.descansando = false;
    Combate::heroiNoChao(jogo);
    if (Multi::alguemDePe(jogo)) {
        tocarSom(SOM_DESMAIO);
        Multi::ParaTodos t;
        adicionarMensagem(jogo, jogo.jogador.nome + " caiu! Segure E perto dele para levantar.", MSG_PERIGO);
        return;
    }
    desmaioDoGrupo(jogo, causa);
}

// Gasta uma vida e volta para a entrada do andar. Sem vidas, é o fim do jogo.
void desmaiar(Jogo& jogo, const std::string& causa) {
    if (Multi::ligado()) {
        cairNoMultiplayer(jogo, causa);
        return;
    }
    Jogador& j = jogo.jogador;
    j.vidas--;
    jogo.descansando = false;
    tocarSom(SOM_DERROTA);
    if (j.vidas <= 0) {
        jogo.morto = true;
        jogo.causaDaMorte = causa;
        tocarMusica(SEM_MUSICA);
        return;
    }
    // Se estava numa arena, o desafio acaba (e a porta abre). Quem caçava
    // (e o grupo do chefe) se recupera e volta a vagar, e o portão da sala do
    // chefe abre de novo. Vale para qualquer desmaio: na luta, na lava ou
    // numa armadilha (senão o herói voltava para a entrada e o portão ficava
    // fechado para sempre, com o chefe lá dentro).
    monstrosSeRecuperam(jogo);
    // Volta para a entrada do andar (ou a célula livre mais perto dela, se
    // houver um monstro parado ali).
    int x, y;
    const Andar& andar = andarAtual(jogo);
    casasPerto(andar, andar.escadas.chegadaSobeX, andar.escadas.chegadaSobeY, 1, &x, &y);
    j.x = x;
    j.y = y;
    j.vida = j.vidaMaxima;

    std::string restam = (j.vidas == 1) ? "Resta 1 vida." : "Restam " + std::to_string(j.vidas) + " vidas.";
    adicionarMensagem(jogo, "Você desmaiou e acordou na entrada do andar. " + restam, MSG_PERIGO);
    atualizarVisao(jogo);
}

static void pararDeDescansar(Jogo& jogo, const std::string& motivo) {
    if (!jogo.descansando) return;
    jogo.descansando = false;
    if (!motivo.empty()) adicionarMensagem(jogo, motivo);
}

// Campeão derrotado: metade das vezes deixa um item bom.
static void premioDoCampeao(Jogo& jogo, const Monstro& m) {
    if (!m.campeao || !chance(jogo.sorte, 50)) return;
    const int PREMIOS[] = { I_POCAO_GRANDE, I_ETER, I_BOMBA_DE_FUMACA, I_CRISTAL_DE_VIDA };
    int tipo = PREMIOS[sortear(jogo.sorte, 0, 3)];
    if (tipo == I_CRISTAL_DE_VIDA) tipo += sortear(jogo.sorte, 0, 3);   // um dos 4 cristais
    adicionarMensagem(jogo, "O campeão deixou cair " + nomeComArtigo(tipo) + "!", MSG_BOA);
    if (TIPOS_DE_ITEM[tipo].categoria == CRISTAL) absorverCristal(jogo, tipo);
    else guardarOuLargar(jogo, tipo);
}

// O que um monstro derrotado deixa: conquistas, a chave, o prêmio do mímico,
// do campeão e do mini-chefe, e a vitória, se for o chefe.
static void premiosDoMonstro(Jogo& jogo, Monstro& m) {
    std::string nome = nomeComArtigoDoMonstro(m);
    jogo.monstrosMortos++;
    adicionarMensagem(jogo, "Você derrotou " + nome + "!");
    // v1.26: conquistas.
    ganharConquista(jogo, C_PRIMEIROS_PASSOS);
    if (m.tipo == tipoDoMimico()) ganharConquista(jogo, C_DESCONFIADO);
    // (v1.36: as dos chefes valem para o grupo todo, no multiplayer.)
    Multi::paraCada(jogo, [&](int) {
        if (tipoDe(m).especial & MINI_CHEFE) {
            static const int DA_SALA[4] = { C_REI_DEPOSTO, C_FIM_DO_NINHO, C_OSSOS_NO_CHAO, C_CORACAO_APAGADO };
            int sala = salaDoMiniChefe(m.tipo);
            if (sala >= 0 && sala < 4) ganharConquista(jogo, DA_SALA[sala]);
        }
        if (tipoDe(m).especial & CHEFE) {
            ganharConquista(jogo, C_LIBERTADOR);
            if (nivelDaDificuldade() >= DIFICIL) ganharConquista(jogo, C_CORAGEM);
            if (nivelDaDificuldade() >= IMPOSSIVEL) ganharConquista(jogo, C_LENDA);
            if (jogo.tempoMs < 45LL * 60 * 1000) ganharConquista(jogo, C_RELAMPAGO);
        }
    });
    if (tipoDe(m).especial & CHEFE) {
        jogo.venceu = true;   // fim de jogo: vitória!
        tocarMusica(SEM_MUSICA);
        tocarSom(SOM_VITORIA);
        adicionarMensagem(jogo, "O Senhor das Profundezas caiu! Valdoria está livre!", MSG_BOA);
        // Vencer o Difícil (ou o próprio Impossível) libera o modo Impossível.
        if (!jogo.modoAutomatico && nivelDaDificuldade() >= DIFICIL && !opcoes().impossivelLiberado) {
            opcoes().impossivelLiberado = true;
            salvarOpcoes();
            adicionarMensagem(jogo, "Modo IMPOSSÍVEL liberado! Ninguém voltou de lá... ainda.", MSG_BOA);
        }
        if (!jogo.modoAutomatico) mostrarFinal(jogo, textoDoFinal(jogo));
    }
    if (m.carregaChave) {
        jogo.jogador.mochila[I_CHAVE]++;
        jogo.itensColetados++;
        adicionarMensagem(jogo, comMaiusculaInicial(nome) + " carregava uma chave! Agora ela é sua.", MSG_BOA);
        revelarPortaDoTesouro(jogo);
    }
    recompensaDoMimico(jogo, m);
    premioDoCampeao(jogo, m);
    if (tipoDe(m).especial & MINI_CHEFE) recompensaDoMiniChefe(jogo, m);   // v1.24
}

// Um monstro caiu no mapa (combate.cpp, v1.33).
void monstroDerrotado(Jogo& jogo, Monstro& m) {
    registrarDerrota(m);
    int experiencia = tipoDe(m).experienciaBase * m.nivel / 6 * dificuldadeAtual().experiencia / 100;
    int moedas = moedasDoMonstro(jogo, m.nivel, (tipoDe(m).especial & CHEFE) != 0);
    if (m.campeao) { experiencia *= 2; moedas *= 3; }      // campeão: prêmio maior
    if (m.cornetas >= 2) moedas *= 2;                       // o gnomo que parou de fugir
    Combate::ganharExperiencia(jogo, experiencia, moedas);
    premiosDoMonstro(jogo, m);
    // O grupo do chefe caiu todo: o portão abre.
    if (jogo.portaoFechado) {
        bool resta = false;
        const Andar& andar = andarAtual(jogo);
        for (int i = 0; i < andar.numMonstros; i++) resta = resta || doGrupoDoChefe(andar.monstros[i]);
        if (!resta) jogo.portaoFechado = false;
    }
    conferirConquistas(jogo);
}

// O herói caiu na luta (v1.33). Quem caçava se recupera e volta a vagar
// (isso vale para qualquer desmaio: veja desmaiar).
void perderVidaNoMapa(Jogo& jogo, int monstro) {
    Andar& andar = andarAtual(jogo);
    std::string causa = "derrotado nas profundezas";
    if (monstro >= 0 && monstro < andar.numMonstros) {
        const TipoMonstro& t = tipoDe(andar.monstros[monstro]);
        jogo.algoz = andar.monstros[monstro].tipo;   // v1.26: aparece no resumo do fim
        causa = "derrotado por " + umOuUma(t) + t.nome;
    }
    desmaiar(jogo, causa);
}

// -----------------------------------------------------------------------------
// TEMPO REAL
// -----------------------------------------------------------------------------
// O mapa anda em tempo real: os monstros agem no ritmo deles (monstros.cpp) e
// o jogador pode dar um passo sempre que o intervalo dele tiver passado.
int intervaloDoJogador(const Jogador& j) {
    int ms = 260 - 3 * j.velocidade;   // mais veloz = passos mais rápidos
    if (ms < 100) ms = 100;
    return ms;
}

bool estaFurtivo(const Jogo& jogo) {
    return jogo.furtivoLigado || (!jogo.modoAutomatico && Multi::shiftDoAtivo());
}

static bool algumMonstroVisivel(const Jogo& jogo) {
    const Andar& andar = andarAtual(jogo);
    for (int i = 0; i < andar.numMonstros; i++) {
        const Monstro& m = andar.monstros[i];
        if (monstroAVista(jogo, m)) return true;
    }
    return false;
}

// O descanso melhora com o nível: +1 de vida por segundo no começo e +1 a
// cada 5 níveis (nível 5: 2, nível 10: 3...). Assim encher a vida leva uns
// 12 segundos em qualquer fase do jogo.
int curaDoDescanso(const Jogador& j) { return 1 + j.nivel / 5; }

// Tecla Z: começa a descansar. A vida volta só assim.
static void comecarDescanso(Jogo& jogo) {
    const Jogador& j = jogo.jogador;
    if (algumMonstroVisivel(jogo)) {
        adicionarMensagem(jogo, "Não dá para descansar com inimigos por perto!");
        return;
    }
    if (j.vida >= j.vidaMaxima) {
        adicionarMensagem(jogo, "Você já está descansado.");
        return;
    }
    jogo.descansando = true;
    jogo.msDeDescanso = 0;
    jogo.segundosDeDescanso = 0;
    tocarSom(SOM_CURA);
    adicionarMensagem(jogo, "Você descansa... (+" + std::to_string(curaDoDescanso(j)) +
                            " de vida por segundo; qualquer tecla para parar)");
}

// O chefe acabou de aparecer na sua frente? Então tem a cena dele e a luta
// começa ali mesmo (ele não espera você chegar perto).
static void conferirEncontroComOChefe(Jogo& jogo) {
    const Andar& andar = andarAtual(jogo);
    int chefe = -1;
    for (int i = 0; i < andar.numMonstros; i++) {
        const Monstro& m = andar.monstros[i];
        if (m.vivo && (tipoDe(m).especial & CHEFE) && monstroAVista(jogo, m)) chefe = i;
    }
    bool estavaAVista = jogo.chefeAVista;
    jogo.chefeAVista = chefe >= 0;
    if (chefe < 0 || estavaAVista) return;
    if (andar.monstros[chefe].turnosDeTregua > 0) return;   // acabou de vencer você: dá um respiro
    if (andar.monstros[chefe].estado == CACANDO) return;      // v1.33: já está lutando
    bool primeira = jogo.encontrosComOChefe == 0;
    jogo.encontrosComOChefe++;
    pararDeDescansar(jogo, "");
    if (andar.salaDoChefe.existe && dentroDaSalaDoChefe(andar, jogo.jogador.x, jogo.jogador.y)) jogo.portaoFechado = true;
    ajustarNivelDoChefe(andarAtual(jogo).monstros[chefe], Multi::nivelDoGrupo(jogo));   // fica do seu nível (+1)
    if (!jogo.modoAutomatico) cenaDoChefe(jogo, chefe, falasDoChefe(jogo, primeira), primeira);
    // v1.33: a luta começa ali mesmo, no mapa (o chefe e os guardas caçam você).
    for (int i = 0; i < andar.numMonstros; i++) {
        Monstro& g = andarAtual(jogo).monstros[i];
        if (doGrupoDoChefe(g)) { g.estado = CACANDO; g.turnosSemVerJogador = 0; g.turnosDeTregua = 0; }
    }
    registrarAvistado(jogo, andar.monstros[chefe], true);
    Combate::estado().musica = 0;   // a cena trocou a música: o combate escolhe de novo
}

// v1.24: entrou na sala de um mini-chefe? O portão fecha atrás do jogador, a
// cena mostra o mini-chefe e os ajudantes acordando, e a luta começa (os três
// juntos; não dá para fugir). No salão do trono vale o encontro de cima (o
// chefe aparece na luz).
static void conferirSalaDoChefe(Jogo& jogo) {
    Andar& andar = andarAtual(jogo);
    const SalaDoChefe& s = andar.salaDoChefe;
    if (!s.existe || s.tipo == SALAO_DO_TRONO || jogo.portaoFechado) return;
    if (!dentroDaSalaDoChefe(andar, jogo.jogador.x, jogo.jogador.y)) return;
    int chefe = chefeDaSala(andar);
    if (chefe < 0 || andar.monstros[chefe].turnosDeTregua > 0) return;
    Monstro& m = andar.monstros[chefe];
    bool primeira = !(jogo.especiesEnfrentadasNaPartida & (1 << m.tipo));
    pararDeDescansar(jogo, "");
    jogo.portaoFechado = true;
    for (int i = 0; i < andar.numMonstros; i++) {
        Monstro& g = andar.monstros[i];
        if (doGrupoDoChefe(g)) { g.estado = CACANDO; g.turnosDeTregua = 0; }
    }
    ajustarNivelDoChefe(m, Multi::nivelDoGrupo(jogo));
    if (!jogo.modoAutomatico) cenaDoMiniChefe(jogo, chefe, primeira);
    registrarAvistado(jogo, m, true);
    mostrarDica(jogo, DICA_MINI_CHEFE);
    Combate::estado().musica = 0;   // v1.33: a luta é no mapa
}

// O descanso (tecla Z) de um herói: vida a cada segundo.
static void descansar(Jogo& jogo, int ms) {
    if (!jogo.descansando) return;
    Jogador& j = jogo.jogador;
    if (algumMonstroVisivel(jogo)) {
        pararDeDescansar(jogo, "Você para de descansar: algo se aproxima!");
        return;
    }
    jogo.msDeDescanso += ms;
    while (jogo.msDeDescanso >= 1000) {
        jogo.msDeDescanso -= 1000;
        jogo.segundosDeDescanso++;
        if (j.vida < j.vidaMaxima) {
            int cura = std::min(curaDoDescanso(j), j.vidaMaxima - j.vida);
            j.vida += cura;
            efeitoNoMapa(jogo, EFEITO_CURA, j.x, j.y, cura);
        }
    }
    if (j.vida >= j.vidaMaxima) pararDeDescansar(jogo, "Você se sente descansado.");
}

void avancarTempo(Jogo& jogo, int ms) {
    if (jogo.morto || jogo.venceu) return;
    if (ms > 250) ms = 250;   // depois de um menu ou de uma cena, o relógio não "pula"
    jogo.tempoMs += ms;
    // v1.36: no multiplayer, as partes de cada herói rodam uma vez por herói
    // (Multi::paraCada deixa cada um ativo na sua vez; no solo é só o 0).
    Multi::paraCada(jogo, [&](int) {
        if (jogo.esperaDoJogadorMs > 0) jogo.esperaDoJogadorMs -= ms;
        jogo.furtivo = estaFurtivo(jogo);   // o Shift pode ter sido solto
    });
    atualizarSalasEspeciais(jogo);   // arena: próxima onda ou prêmio

    // Os monstros andam (monstros.cpp) e lutam: golpes, projéteis e efeitos
    // de status (combate.cpp, v1.33).
    if (jogo.comMonstros) {
        agirMonstros(jogo, ms);
        Combate::atualizar(jogo, ms);
    }
    if (jogo.morto || jogo.venceu) return;
    Multi::paraCada(jogo, [&](int k) {
        if (Multi::caido(k)) return;
        conferirEncontroComOChefe(jogo);   // o chefe pode ter entrado na sua visão
        conferirSalaDoChefe(jogo);
    });

    // Primeira vez que algo aparece (caixa, altar, vida baixa...): uma dica.
    // (No multiplayer as dicas ficam desligadas: elas pausariam todo mundo.)
    if (!Multi::ligado()) verificarDicasDoMapa(jogo);

    Multi::paraCada(jogo, [&](int k) {
        if (!Multi::caido(k)) descansar(jogo, ms);
    });
    if (Multi::ligado()) Multi::depoisDoTempo(jogo, ms);   // resgates, escada
}

// Depois de um passo do jogador: atualiza visão e cheiro, e ele precisa
// esperar o próprio intervalo para dar o próximo passo.
static void depoisDoPasso(Jogo& jogo) {
    jogo.passos++;
    if (Multi::ligado()) Multi::sessao().p[Multi::ativo()].escada = 0;   // saiu da escada
    armadilhaPegaJogador(jogo);   // pisou numa armadilha? (Etapa 7)
    if (jogo.morto) return;
    Multi::atualizarVisaoDeTodos(jogo);   // v1.36: no multiplayer, a luz dele muda a visão dos colegas
    deixarCheiro(jogo);
    conferirEncontroComOChefe(jogo);
    conferirSalaDoChefe(jogo);
    conferirConquistas(jogo);   // v1.26
    // Na água (caverna alagada), cada passo leva o dobro do tempo.
    jogo.esperaDoJogadorMs = intervaloDoJogador(jogo.jogador) *
                             multiplicadorDoPasso(andarAtual(jogo), jogo.jogador.x, jogo.jogador.y);
    // Furtivo: passos 1,5x mais demorados (é o preço do silêncio).
    if (jogo.furtivo) jogo.esperaDoJogadorMs = jogo.esperaDoJogadorMs * 3 / 2;
    // Teia de aranha (v1.23): fica preso quase um segundo e a teia se rasga.
    Andar& andar = andarAtual(jogo);
    if (andar.mapa.celulas[jogo.jogador.y][jogo.jogador.x] == TEIA) {
        andar.mapa.celulas[jogo.jogador.y][jogo.jogador.x] = CHAO;
        jogo.esperaDoJogadorMs += 900;
        tocarSom(SOM_ATORDOADO);
        efeitoNoMapa(jogo, EFEITO_ATORDOAR, jogo.jogador.x, jogo.jogador.y, 0);
        adicionarMensagem(jogo, "Você ficou preso numa teia de aranha!", MSG_PERIGO);
    }
}

// -----------------------------------------------------------------------------
// Converte a tecla numa direção (dx, dy). Devolve false se não for movimento.
//
// Aceita três esquemas:
//   - setas (e Home/End/PgUp/PgDn para as diagonais)
//   - teclado numérico: 7 8 9 / 4 6 / 1 2 3 (chega como as setas; os números
//     de cima escolhem o golpe, v1.33)
//   - W A S D (v1.26: no lugar das letras do Vim, h j k l / y u b n)
// -----------------------------------------------------------------------------
static bool teclaParaDirecao(int tecla, int& dx, int& dy) {
    switch (tecla) {
        case TECLA_CIMA:      case 'w': dx =  0; dy = -1; return true;
        case TECLA_BAIXO:     case 's': dx =  0; dy =  1; return true;
        case TECLA_ESQUERDA:  case 'a': dx = -1; dy =  0; return true;
        case TECLA_DIREITA:   case 'd': dx =  1; dy =  0; return true;
        case TECLA_HOME:      dx = -1; dy = -1; return true;
        case TECLA_PAGE_UP:   dx =  1; dy = -1; return true;
        case TECLA_END:       dx = -1; dy =  1; return true;
        case TECLA_PAGE_DOWN: dx =  1; dy =  1; return true;
    }
    return false;
}

// v1.36 (multiplayer): o grupo troca de andar junto. Quem entra na escada
// fica esperando ali; quando todos estiverem esperando (e ninguém caído), o
// grupo vai. Andar para qualquer lado desiste (depoisDoPasso). No solo, vai.
static bool grupoNaEscada(Jogo& jogo, int direcao) {
    if (!Multi::ligado()) return true;
    Multi::Sessao& S = Multi::sessao();
    bool novo = S.p[Multi::ativo()].escada != direcao;
    S.p[Multi::ativo()].escada = direcao;
    int prontos = 0, total = 0;
    std::string faltam;
    for (int k = 0; k < Multi::MAX_JOGADORES; k++) {
        if (!S.p[k].ocupado) continue;
        total++;
        if (!S.p[k].caido && S.p[k].escada == direcao) prontos++;
        else faltam += std::string(faltam.empty() ? "" : ", ") + Multi::jogadorDe(jogo, k).nome +
                       (S.p[k].caido ? " (caído)" : "");
    }
    if (prontos == total) return true;
    const char* verbo = direcao > 0 ? "descer" : "subir";
    adicionarMensagem(jogo, "Esperando os colegas para " + std::string(verbo) + " (" + std::to_string(prontos) + "/" +
                            std::to_string(total) + "): falta " + faltam + ".");
    if (novo) {
        std::string aviso = jogo.jogador.nome + " está na escada, esperando para " + verbo + ".";
        for (int k = 0; k < Multi::MAX_JOGADORES; k++) {
            if (k == Multi::ativo() || !S.p[k].ocupado) continue;
            Multi::Como como(jogo, k);
            adicionarMensagem(jogo, aviso, MSG_BOA);
        }
    }
    return false;
}

// Tenta mover o jogador uma casa (a caminhada livre da tela chama ao cruzar
// a casa). Monstros bloqueiam a passagem: a luta é com os golpes.
// Devolve true se ele gastou o passo.
static bool moverJogador(Jogo& jogo, int dx, int dy) {
    Jogador& j = jogo.jogador;
    const Mapa& mapa = mapaAtual(jogo);
    int novoX = j.x + dx;
    int novoY = j.y + dy;

    // Porta da arena durante o desafio: nem a chave abre.
    if (dentroDoMapa(novoX, novoY) && portaDaArenaFechada(andarAtual(jogo), novoX, novoY)) {
        adicionarMensagem(jogo, "A porta da arena só abre quando o desafio terminar!");
        return false;
    }
    // v1.33: o portão da sala do chefe fica fechado durante a luta. (v1.36:
    // no multiplayer, quem ficou do lado de fora ainda pode entrar para ajudar;
    // só não dá para sair.)
    if (dentroDoMapa(novoX, novoY) && jogo.portaoFechado && mapa.celulas[novoY][novoX] == PORTAO &&
        (!Multi::ligado() || dentroDaSalaDoChefe(andarAtual(jogo), j.x, j.y))) {
        adicionarMensagem(jogo, "O portão está fechado! Ele só abre quando a luta acabar.");
        return false;
    }
    // Porta trancada: abre se o jogador tiver uma chave (só de frente).
    if (dentroDoMapa(novoX, novoY) && mapa.celulas[novoY][novoX] == PORTA_TRANCADA &&
        (dx == 0 || dy == 0)) {
        if (j.mochila[I_CHAVE] <= 0) {
            adicionarMensagem(jogo, "A porta está trancada. Você precisa de uma chave.");
            return false;
        }
        j.mochila[I_CHAVE]--;
        mapaAtual(jogo).celulas[novoY][novoX] = PORTA;
        tocarSom(SOM_PORTA);
        adicionarMensagem(jogo, "Você usa a chave e destranca a porta!", MSG_BOA);
        return true;
    }

    // Caixa: empurra (ou quebra, se ela estiver presa).
    if (dentroDoMapa(novoX, novoY) && mapa.celulas[novoY][novoX] == CAIXA) {
        return empurrarCaixa(jogo, dx, dy);
    }

    // Fonte, altar, baú ou gongo: andar na direção dele usa (salas.cpp).
    int especial = especialEm(andarAtual(jogo), novoX, novoY);
    if (especial >= 0) {
        return usarEspecial(jogo, especial);
    }

    // NPC: andar na direção dele abre a conversa (não gasta tempo).
    int npc = npcEm(andarAtual(jogo), novoX, novoY);
    if (npc >= 0) {
        conversarComNpc(jogo, npc);
        return false;
    }

    // Bater na parede (ou tentar cortar uma quina) não gasta turno.
    if (!podeMover(mapa, j.x, j.y, dx, dy)) {
        return false;
    }

    // v1.33: a luta é no mapa (combate.cpp): o monstro só bloqueia a passagem.
    if (monstroEm(andarAtual(jogo), novoX, novoY) >= 0) return false;

    // Escadas, como no Brogue: andar para dentro delas troca de andar.
    TipoCelula destino = mapa.celulas[novoY][novoX];
    if (destino == ESCADA_DESCE) {
        // v1.25: a escada fica lacrada enquanto o mini-chefe do andar está
        // vivo (vale também nos saves da v1.24, em que às vezes ela encostava
        // num corredor de fora da sala).
        int lacre = miniChefeQueLacraAEscada(andarAtual(jogo));
        if (lacre >= 0) {
            adicionarMensagem(jogo, "A escada está lacrada. Só se abre quando " +
                              nomeComArtigoDoMonstro(andarAtual(jogo).monstros[lacre]) + " cair.");
            return false;
        }
        if (!grupoNaEscada(jogo, +1)) return false;
        irParaAndar(jogo, jogo.andar + 1);
        return true;
    }
    if (destino == ESCADA_SOBE) {
        if (jogo.andar == 1) {
            adicionarMensagem(jogo, "As portas estão seladas. A única saída é derrotar o guardião do fundo da masmorra.");
            return false;
        }
        if (!grupoNaEscada(jogo, -1)) return false;
        irParaAndar(jogo, jogo.andar - 1);
        return true;
    }

    j.x = novoX;
    j.y = novoY;
    pegarItensDoChao(jogo);
    return true;
}

static int esperarTecla(const Jogo& jogo, void (*desenharPorCima)(const Jogo&)) {
    int t;
    do {
        desenharJogo(jogo);  // redesenha o fundo (a janela pode ter mudado)
        if (desenharPorCima) desenharPorCima(jogo);
        t = lerTecla();
    } while (t == TECLA_REDIMENSIONOU);
    return t;
}

int escolherEmCaixa(const Jogo& jogo, const std::string& titulo,
                    const std::vector<std::string>& opcoes,
                    const std::vector<std::string>& descricoes, int cursorInicial) {
    int total = (int)opcoes.size();
    int cursor = (cursorInicial >= 0 && cursorInicial < total) ? cursorInicial : 0;
    while (true) {
        desenharJogo(jogo);
        std::string descricao = (cursor < (int)descricoes.size()) ? descricoes[cursor] : "";
        desenharMenuEmCaixa(titulo, opcoes, descricao, cursor);
        int t = lerTecla();
        if (t == TECLA_REDIMENSIONOU) continue;
        if (t == TECLA_ENTER || t == ' ' || t == 'z') { tocarSom(SOM_MENU); return cursor; }
        if (t >= TECLA_CLIQUE_MENU && t < TECLA_CLIQUE_MENU+total) { tocarSom(SOM_MENU); return t-TECLA_CLIQUE_MENU; }
        if (t == TECLA_ESC || t == 'x' || t == 'i') return -1;
        if (t == TECLA_CIMA)  { cursor = (cursor + total - 1) % total; tocarSom(SOM_MENU); }
        if (t == TECLA_BAIXO) { cursor = (cursor + 1) % total; tocarSom(SOM_MENU); }
    }
}

// Tecla i: mostra a mochila e usa/equipa o item escolhido.
// Devolve true se a ação gastou o turno.
static bool abrirMochila(Jogo& jogo) {
    const Jogador& j = jogo.jogador;
    std::vector<int> tipos;
    for (int i = 0; i < NUM_TIPOS_DE_ITEM; i++) if (j.mochila[i] > 0) tipos.push_back(i);
    if (tipos.empty() && !mochilaMostraEquipamento()) {
        std::string arma = (j.arma != nullptr) ? j.arma->nome : "nenhuma";
        std::string escudo = (j.escudo != nullptr) ? j.escudo->nome : "nenhum";
        adicionarMensagem(jogo, "A mochila está vazia. (arma: " + arma + ", escudo: " + escudo + ")");
        return false;
    }
    // v1.25: a tela da mochila fica com a tela (gráfica: desenhada, com o
    // equipamento e os golpes; console: a lista de antes).
    static int cursor = 0;
    const auto escolha = escolherNaMochila(jogo, tipos, cursor);
    switch (escolha.tipo) {
        case EscolhaMochila::USAR: return usarItem(jogo, escolha.a);
        case EscolhaMochila::LARGAR: largarItemDaMochila(jogo, escolha.a); break;
        case EscolhaMochila::TROCAR: trocarGolpesDaMochila(jogo, escolha.a, escolha.b, escolha.esperado); break;
        case EscolhaMochila::ESQUECER: esquecerGolpeDaMochila(jogo, escolha.a, escolha.esperado); break;
        default: break;
    }
    return false;
}

static void confirmarSaida(Jogo& jogo) {
    jogo.mensagensDoTurno.clear();
    jogo.tipoDoTurno = MSG_NORMAL;
    jogo.mensagensDoTurno.push_back("Deseja sair? A partida fica salva para continuar depois. (s/n)");
    int resposta = esperarTecla(jogo, nullptr);
    jogo.mensagensDoTurno.clear();
    jogo.tipoDoTurno = MSG_NORMAL;
    if (resposta == 's' || resposta == 'S') {
        jogo.rodando = false;
    }
}

void processarTecla(Jogo& jogo, int tecla) {
    if (jogo.morto || jogo.venceu) return;
    conferirConquistas(jogo);   // v1.26: o que mudou desde a última tecla (conversas, loja, mochila...)

    // Telas de consulta não gastam tempo nem apagam as mensagens.
    if (tecla == '?') { esperarTecla(jogo, desenharAjuda); return; }
    if (tecla == '\t') { alternarMapaInteiro(); return; }   // v1.25
    if (tecla == 'j' || tecla == 'J') { jogo.descansando = false; mostrarDiario(jogo); return; }   // v1.26
    if (tecla == 'M') { esperarTecla(jogo, desenharHistorico); return; }
    if (tecla == 'c' || tecla == 'C') { jogo.descansando = false; abrirFicha(jogo); return; }
    if (tecla == 'e' || tecla == 'E') { jogo.descansando = false; mostrarBestiario(&jogo); return; }
    if (tecla == '+' || tecla == '=') { mudarZoomDoMapa(+1); return; }
    if (tecla == '-') { mudarZoomDoMapa(-1); return; }

    // Teclas que não fazem nada são ignoradas (e não apagam as mensagens).
    int dx = 0, dy = 0;
    bool ehMovimento = teclaParaDirecao(tecla, dx, dy);
    bool ehDescanso = (tecla == 'z' || tecla == 'Z' || tecla == '.');
    // F liga e desliga o modo furtivo (na versão gráfica também dá para só
    // segurar o Shift enquanto anda).
    if (tecla == 'f' || tecla == 'F') {
        jogo.furtivoLigado = !jogo.furtivoLigado;
        jogo.furtivo = estaFurtivo(jogo);
        adicionarMensagem(jogo, jogo.furtivoLigado ? "Modo furtivo: passos lentos e silenciosos. (F de novo desliga)"
                                                   : "Você volta a andar normalmente.");
        return;
    }
    bool ehComando = ehDescanso || tecla == 'Q' || tecla == 'i';
    if (!ehMovimento && !ehComando) return;

    // O jogador ainda está terminando o passo anterior.
    if (ehMovimento && jogo.esperaDoJogadorMs > 0 && !jogo.descansando) return;

    jogo.mensagensDoTurno.clear();
    jogo.tipoDoTurno = MSG_NORMAL;

    // Qualquer tecla interrompe o descanso (e a tecla de descanso só interrompe).
    if (jogo.descansando) {
        pararDeDescansar(jogo, "Você para de descansar.");
        if (ehDescanso) return;
    }
    if (ehMovimento) {
        jogo.furtivo = estaFurtivo(jogo);
        if (moverJogador(jogo, dx, dy)) depoisDoPasso(jogo);
    } else if (ehDescanso) {
        comecarDescanso(jogo);
    } else if (tecla == 'i') {
        // Usar ou equipar um item leva o tempo de dois passos.
        if (abrirMochila(jogo)) jogo.esperaDoJogadorMs = 2 * intervaloDoJogador(jogo.jogador);
    } else if (tecla == 'Q') {
        confirmarSaida(jogo);
    }
}
