// rede_multi.h
// -----------------------------------------------------------------------------
// v1.36: A REDE DO MULTIPLAYER (o jogo do solo, com até 4 heróis; ver multi.h).
//
// O ANFITRIÃO roda o jogo de verdade (o mesmo do solo). Os CONVIDADOS mandam
// o que o jogador faz (a direção segurada, a mira, os botões e as ações:
// golpe, rolar, poção, usar um item, comprar...) e recebem o mundo:
//   - ~30 vezes por segundo, uma "foto" do andar, dos heróis e da luta. Só vai
//     o que mudou desde a foto anterior (um "delta"), então pesa pouco;
//   - as mensagens de cada um, os sons, os efeitos, os balões dos NPCs;
//   - as cenas dos chefes e do gnomo, que param o jogo de todos ao mesmo tempo.
//
// Tudo acontece em quadro(), que a tela chama uma vez a cada quadro desenhado
// (Ui::terminarQuadro). Por isso o mundo continua andando mesmo com alguém
// numa tela por cima (mochila, ficha, loja, diário...): no multiplayer nada
// pausa, a não ser as cenas.
//
// Os sockets são os de coop_rede.h (TCP para o jogo, UDP para achar as salas).
// -----------------------------------------------------------------------------
#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct Jogo;
struct Criacao;

namespace RedeMulti {

// Muda sempre que as mensagens mudam: versões diferentes não se conectam.
const int PROTOCOLO = 137;  // novas ações de mochila; todos precisam atualizar

enum Papel { SOLO, ANFITRIAO, CONVIDADO };
Papel papel();
inline bool anfitriao() { return papel() == ANFITRIAO; }
inline bool convidado() { return papel() == CONVIDADO; }

// ---- O que o jogador faz -------------------------------------------------------
// O estado das teclas e do mouse, mandado a cada quadro.
struct Estado {
    int dx = 0, dy = 0;           // direção segurada (-1, 0 ou 1)
    float mirX = 0, mirY = 0;     // onde o mouse aponta no mapa (em casas)
    bool atirar = false;          // botão esquerdo segurado (usa o golpe escolhido)
    bool shift = false;           // furtivo
    bool interagir = false;       // E segurado (levantar um colega)
};
// As ações (uma vez cada).
enum TipoAcao {
    A_NADA, A_GOLPE, A_ROLAR, A_POCAO, A_TECLA, A_USAR_ITEM, A_PONTO, A_GOLPE_NOVO,
    A_COMPRAR, A_VENDER, A_RESPOSTA, A_ACEITAR, A_CENA_OK,
    A_LARGAR_ITEM, A_TROCAR_GOLPES, A_ESQUECER_GOLPE, NUM_ACOES
};
struct Acao {
    int tipo = A_NADA, a = 0, b = 0, c = 0;
};
// O herói desta tela fez algo: no anfitrião vale na hora; no convidado vai
// para o anfitrião.
void acao(Jogo& jogo, const Acao& a);
void estadoLocal(const Estado& e);
// O anfitrião aplica a ação do herói k (k fica ativo durante a ação).
void aplicarAcao(Jogo& jogo, int k, const Acao& a);

// ---- A sala ------------------------------------------------------------------
// Anfitrião: o herói dele já está no Jogo (criado na tela de criação). Abre
// as portas da rede; a sala de espera mostra quem entrou.
bool abrirSala(Jogo& jogo, const std::string& nomeDaSala, std::string& erro);
// Começa a partida (sai da sala de espera; quem chegar depois entra direto).
void comecarPartida(Jogo& jogo);
bool partidaComecou();
// Fecha tudo e volta ao solo.
void fechar();
// Convidado: conecta e se apresenta com o personagem criado.
bool conectar(Jogo& jogo, const std::string& ip, const Criacao& criacao, std::string& erro);
// Convidado: -1 caiu (ver erroDaConexao), 0 conectando, 1 na sala, 2 jogando.
int situacao();
std::string erroDaConexao();

// Chamada a cada quadro desenhado (o mundo, a rede, as fotos).
void quadro();

// ---- Para a tela -----------------------------------------------------------------
// As vagas (para a sala de espera e os nomes no mapa).
struct Vaga {
    bool ocupada = false, remota = false, conectada = true;
    std::string nome;
    int elemento = 0, cor = 0, nivel = 0;
};
std::vector<Vaga> vagas();
// O endereço deste computador, para quem não acha a sala na lista.
std::vector<std::string> meusIps();

// Uma cena que pausa todos: o anfitrião avisa quando ela começa (os
// convidados mostram a mesma cena) e, quando a dele termina, espera os outros.
// "cena" = os bytes da cena (ver tela_grafica.cpp: cenas do multiplayer).
void cenaComecou(const std::vector<uint8_t>& cena);
void cenaTerminou();
// Esperando os colegas terminarem a cena (o jogo continua parado): quantos já
// terminaram e quantos faltam.
bool esperandoCena(int& prontos, int& total);
// O convidado recebeu uma cena para mostrar (a tela tira daqui e mostra).
bool proximaCena(std::vector<uint8_t>& cena);

// O NPC fala (balão em cima dele): no anfitrião vai para todos.
void balaoDoNpc(int npc, int heroi, const std::vector<std::string>& linhas);
// O painel de escolha de um NPC (Tobias) para o herói ativo.
void escolhaParaOAtivo(int npc, const std::string& titulo, const std::vector<std::string>& opcoes,
                       const std::vector<std::string>& descricoes);
// A loja para o herói ativo (se ele é de outro computador, ela abre lá).
bool lojaParaOAtivo(int npc);
// O convidado recebeu um pedido de abrir a loja (-1 = nenhum).
int lojaPedida();

// Sons e efeitos: o anfitrião manda para os convidados.
void aoTocarSom(int som);
bool tocarAqui(int som);   // o som é deste herói ou de perto dele? (senão, não toca)
void aoEfeito(int efeito, int x, int y, int valor);

// Quantas fotos do mundo já chegaram (o convidado espera a próxima depois de
// comprar algo, para a loja mostrar as moedas certas).
int fotosRecebidas();

}  // namespace RedeMulti
