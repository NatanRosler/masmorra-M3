#pragma once
// =============================================================================
// REDE DO MODO COOPERATIVO (v1.28)
// =============================================================================
// Camada fina sobre sockets TCP, igual no Windows (Winsock) e no Linux/Mac
// (sockets POSIX). Os cabeçalhos do Winsock ficam só em coop_rede.cpp, porque
// eles brigam com nomes da raylib (Rectangle, CloseWindow...).
//
// Tudo é NÃO BLOQUEANTE: nenhuma função fica esperando a rede, então o jogo
// continua desenhando 60 quadros por segundo enquanto os dados chegam.
//
// Formato das mensagens: [tamanho em 4 bytes][conteúdo]. O conteúdo é uma
// sequência de inteiros de 32 bits em "ordem de rede" (o byte mais alto
// primeiro), o que funciona igual em qualquer processador.
// =============================================================================
#include <cstdint>
#include <vector>
#include <string>
#include <algorithm>
namespace CoopRede {
// O "socket" é um número no Linux e um ponteiro-inteiro no Windows.
#ifdef _WIN32
using Sock = uintptr_t;
constexpr Sock invalido = ~Sock(0);
#else
using Sock = int;
constexpr Sock invalido = -1;
#endif
constexpr int PORTA_TCP = 27855,   // porta que o host abre
    PORTA_BUSCA = 27856,           // v1.31: porta UDP onde o host responde "tem sala aqui"
    LIMITE = 1 << 20;              // tamanho máximo de uma mensagem (v1.36: 1 MB; o andar inteiro cabe)

// Liga a rede ao criar e desliga ao destruir (o Windows exige WSAStartup).
struct Sistema {
    bool ok;
    Sistema();
    ~Sistema();
};
void fechar(Sock s);
Sock ouvir();                                        // host: abre a porta
Sock aceitar(Sock s);                                // host: aceita um jogador (ou invalido)
Sock conectar(const std::string& ip, bool& pronto);  // cliente: começa a conectar
int conectado(Sock s);  // cliente: 1 conectou, 0 ainda tentando, -1 falhou

// Grava/lê um inteiro de 32 bits em ordem de rede (byte mais alto primeiro).
inline void put(std::vector<uint8_t>& b, int v) {
    uint32_t u = (uint32_t)v;
    for (int i = 3; i >= 0; --i)
        b.push_back((uint8_t)(u >> (i * 8)));
}
inline uint32_t get(const uint8_t* b) {
    return (uint32_t(b[0]) << 24) | (uint32_t(b[1]) << 16) | (uint32_t(b[2]) << 8) | b[3];
}
// Lê os inteiros de uma mensagem em ordem. Se faltar dado, "ok" vira false
// (em vez de ler lixo além do fim).
struct Leitor {
    const std::vector<uint8_t>& b;
    size_t i = 0;
    bool ok = true;
    int ler() {
        if (i + 4 > b.size()) {
            ok = false;
            return 0;
        }
        uint32_t v = get(b.data() + i);
        i += 4;
        return (int32_t)v;
    }
    bool fim() const { return ok && i == b.size(); }
};
// Uma conexão com fila de saída e de entrada. Por quadro:
//   enviar(msg)  -> põe a mensagem (com o tamanho na frente) na fila de saída;
//   bomba()      -> manda o que der da fila e lê o que chegou;
//   receber(msg) -> tira uma mensagem completa da entrada, se já chegou toda.
// Qualquer erro fecha o canal (vivo() passa a ser false).
struct Canal {
    Sock s = invalido;
    std::vector<uint8_t> entrada, saida;
    bool vivo() const { return s != invalido; }
    void limpar();
    ~Canal() { limpar(); }
    Canal() = default;
    Canal(const Canal&) = delete;
    Canal& operator=(const Canal&) = delete;
    bool enviar(const std::vector<uint8_t>& b);
    bool bomba();
    bool receber(std::vector<uint8_t>& b);
};

// ---- v1.31: busca de salas na rede (UDP) ---------------------------------------
// Quem quer entrar manda uma pergunta por "broadcast" (para todos os
// computadores da rede de casa e da rede do Radmin VPN de uma vez); cada host
// responde direto para quem perguntou, com o nome do computador e a sala.
// Assim ninguém precisa digitar IP. Mensagens pequenas, num pacote só.
Sock udpAbrir(int porta);   // porta 0 = qualquer uma (quem procura)
bool udpEnviar(Sock s, uint32_t ip, int porta, const std::vector<uint8_t>& b);
// Lê um pacote, se chegou algum; "ip" e "porta" recebem quem mandou.
bool udpReceber(Sock s, std::vector<uint8_t>& b, uint32_t& ip, int& porta);
// Para onde mandar a pergunta: 255.255.255.255, o broadcast de cada rede do
// computador (ex.: 192.168.0.255 e 26.255.255.255 do Radmin) e 127.0.0.1
// (para testar com duas janelas no mesmo computador).
std::vector<uint32_t> enderecosDaBusca();
// Os IPs deste computador (sem o 127.0.0.1), para mostrar na sala de espera.
std::vector<uint32_t> meusEnderecos();
std::string nomeDoComputador();
std::string ipParaTexto(uint32_t ip);
// "26.117.96.64" -> número (false se não for um IP com 4 partes).
bool textoParaIp(const std::string& s, uint32_t& ip);
} // namespace CoopRede
