#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <ifaddrs.h>
#include <net/if.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <unistd.h>
#include <cerrno>
#endif
// Rede do cooperativo: veja o resumo em coop_rede.h.
#include "coop_rede.h"
namespace CoopRede {
// ---- Diferenças entre Windows e Linux/Mac ----------------------------------
// espera(): o último erro foi só "ainda não dá, tente no próximo quadro"?
#ifdef _WIN32
bool espera() {
    int e = WSAGetLastError();
    return e == WSAEWOULDBLOCK || e == WSAEINPROGRESS || e == WSAEALREADY;
}
void fechar(Sock s) {
    if (s != invalido) closesocket(s);
}
bool naoBloqueante(Sock s) {
    u_long v = 1;
    return ioctlsocket(s, FIONBIO, &v) == 0;
}
Sistema::Sistema() {
    WSADATA d;
    ok = WSAStartup(MAKEWORD(2, 2), &d) == 0;
}
Sistema::~Sistema() {
    if (ok) WSACleanup();
}
#else
bool espera() {
    return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINPROGRESS || errno == EALREADY ||
           errno == EINTR;
}
void fechar(Sock s) {
    if (s != invalido) close(s);
}
bool naoBloqueante(Sock s) {
    int f = fcntl(s, F_GETFL, 0);
    return f >= 0 && fcntl(s, F_SETFL, f | O_NONBLOCK) == 0;
}
Sistema::Sistema() : ok(true) {}
Sistema::~Sistema() = default;
#endif
// ---- Criar, abrir e conectar ------------------------------------------------
// Deixa o socket não bloqueante e sem o atraso de Nagle (TCP_NODELAY: manda
// as mensagens pequenas na hora, em vez de juntar várias).
static bool preparar(Sock s) {
    if (s == invalido || !naoBloqueante(s)) return false;
    int semAtraso = 1;
    setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char*)&semAtraso, sizeof(semAtraso));
#ifdef SO_NOSIGPIPE
    int v = 1;
    setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, (const char*)&v, sizeof(v));
#endif
    return true;
}
static Sock novo() {
    Sock s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (!preparar(s)) {
        fechar(s);
        return invalido;
    }
    return s;
}
// Host: escuta na porta 27855 de todas as placas de rede do computador.
Sock ouvir() {
    Sock s = novo();
    if (s == invalido) return s;
#ifndef _WIN32
    int v = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char*)&v, sizeof(v));
#endif
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons(PORTA_TCP);
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(s, (sockaddr*)&a, sizeof(a)) || listen(s, 4)) {
        fechar(s);
        return invalido;
    }
    return s;
}
// Host: se alguém está entrando, devolve o socket dele; senão, invalido.
Sock aceitar(Sock listener) {
    Sock s = accept(listener, nullptr, nullptr);
    if (!preparar(s)) {
        fechar(s);
        return invalido;
    }
    return s;
}
// Cliente: começa a conectar no IP. Como não bloqueia, normalmente devolve
// com pronto=false e o jogo pergunta a cada quadro com conectado().
Sock conectar(const std::string& ip, bool& pronto) {
    pronto = false;
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons(PORTA_TCP);
    if (inet_pton(AF_INET, ip.c_str(), &a.sin_addr) != 1) return invalido;
    Sock s = novo();
    if (s == invalido) return s;
    int r = connect(s, (sockaddr*)&a, sizeof(a));
    if (r == 0)
        pronto = true;
    else if (!espera()) {
        fechar(s);
        return invalido;
    }
    return s;
}
// Cliente: a conexão terminou? select() com tempo zero só olha, sem esperar.
int conectado(Sock s) {
#ifndef _WIN32
    if (s >= FD_SETSIZE) return -1;
#endif
    fd_set w, e;
    FD_ZERO(&w);
    FD_ZERO(&e);
    FD_SET(s, &w);
    FD_SET(s, &e);
    timeval t{};
#ifdef _WIN32
    int r = select(0, nullptr, &w, &e, &t);
#else
    int r = select(s + 1, nullptr, &w, &e, &t);
#endif
    if (r <= 0) return r;
    int err = 0;
#ifdef _WIN32
    int n = sizeof(err);
#else
    socklen_t n = sizeof(err);
#endif
    if (getsockopt(s, SOL_SOCKET, SO_ERROR, (char*)&err, &n) || err) return -1;
    return 1;
}
// ---- Canal: filas de entrada e saída ----------------------------------------
void Canal::limpar() {
    fechar(s);
    s = invalido;
    entrada.clear();
    saida.clear();
}
// Põe a mensagem na fila. Se a fila crescer demais (o outro lado parou de
// ler), desiste da conexão em vez de gastar memória sem fim.
bool Canal::enviar(const std::vector<uint8_t>& b) {
    if (!vivo() || b.empty() || b.size() > LIMITE || saida.size() + b.size() + 4 > 4 * LIMITE) {
        limpar();
        return false;
    }
    put(saida, (int)b.size());
    saida.insert(saida.end(), b.begin(), b.end());
    return true;
}
// Envia o que o sistema aceitar agora e lê até 8 blocos do que chegou.
bool Canal::bomba() {
    if (!vivo()) return false;
    while (!saida.empty()) {
#ifdef MSG_NOSIGNAL
        int flags = MSG_NOSIGNAL;
#else
        int flags = 0;
#endif
        int n = send(s, (const char*)saida.data(), (int)saida.size(), flags);
        if (n > 0)
            saida.erase(saida.begin(), saida.begin() + n);
        else if (n < 0 && espera())
            break;
        else {
            limpar();
            return false;
        }
    }
    char buf[8192];
    for (int k = 0; k < 8; k++) {
        int n = recv(s, buf, sizeof(buf), 0);
        if (n > 0) {
            entrada.insert(entrada.end(), buf, buf + n);
            if (entrada.size() > 4 * LIMITE) {
                limpar();
                return false;
            }
        } else if (n < 0 && espera())
            break;
        else if (n == 0) {
            // v1.36: o outro lado desligou. O que já chegou inteiro ainda
            // pode ser lido (o último recado, como "a sala fechou").
            fechar(s);
            s = invalido;
            saida.clear();
            return false;
        } else {
            limpar();
            return false;
        }
    }
    return true;
}
// Tira uma mensagem completa da entrada (o TCP pode entregar pedaços: só
// devolve quando o tamanho anunciado já chegou inteiro).
bool Canal::receber(std::vector<uint8_t>& b) {
    if (entrada.size() < 4) return false;
    uint32_t n = get(entrada.data());
    if (n == 0 || n > LIMITE) {
        limpar();
        return false;
    }
    if (entrada.size() < n + 4) return false;
    b.assign(entrada.begin() + 4, entrada.begin() + 4 + n);
    entrada.erase(entrada.begin(), entrada.begin() + 4 + n);
    return true;
}
// ---- v1.31: busca de salas (UDP) ------------------------------------------------
Sock udpAbrir(int porta) {
    Sock s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == invalido) return s;
    if (!naoBloqueante(s)) {
        fechar(s);
        return invalido;
    }
    int v = 1;
    setsockopt(s, SOL_SOCKET, SO_BROADCAST, (const char*)&v, sizeof(v));
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char*)&v, sizeof(v));
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons((uint16_t)porta);
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(s, (sockaddr*)&a, sizeof(a))) {
        fechar(s);
        return invalido;
    }
    return s;
}
bool udpEnviar(Sock s, uint32_t ip, int porta, const std::vector<uint8_t>& b) {
    if (s == invalido || b.empty()) return false;
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons((uint16_t)porta);
    a.sin_addr.s_addr = htonl(ip);
    return sendto(s, (const char*)b.data(), (int)b.size(), 0, (sockaddr*)&a, sizeof(a)) == (int)b.size();
}
bool udpReceber(Sock s, std::vector<uint8_t>& b, uint32_t& ip, int& porta) {
    if (s == invalido) return false;
    char buf[1500];
    sockaddr_in de{};
#ifdef _WIN32
    int tam = sizeof(de);
#else
    socklen_t tam = sizeof(de);
#endif
    int n = recvfrom(s, buf, sizeof(buf), 0, (sockaddr*)&de, &tam);
    if (n <= 0) return false;
    b.assign(buf, buf + n);
    ip = ntohl(de.sin_addr.s_addr);
    porta = ntohs(de.sin_port);
    return true;
}
#ifdef _WIN32
// Broadcast de uma rede sem saber a máscara: o Radmin (26.x) e o Hamachi
// (25.x) usam /8; as redes de casa quase sempre usam /24.
static uint32_t broadcastProvavel(uint32_t ip) {
    int a = ip >> 24;
    if (a == 26 || a == 25) return ip | 0x00FFFFFFu;
    return ip | 0x000000FFu;
}
#endif
// Os IPs deste computador e o broadcast da rede de cada um.
static void minhasRedes(std::vector<uint32_t>& ips, std::vector<uint32_t>& broadcasts) {
#ifdef _WIN32
    char nome[256] = {};
    if (gethostname(nome, sizeof(nome)) == 0) {
        addrinfo dica{}, *lista = nullptr;
        dica.ai_family = AF_INET;
        if (getaddrinfo(nome, nullptr, &dica, &lista) == 0) {
            for (addrinfo* p = lista; p; p = p->ai_next) {
                uint32_t ip = ntohl(((sockaddr_in*)p->ai_addr)->sin_addr.s_addr);
                if ((ip >> 24) == 127) continue;
                ips.push_back(ip);
                broadcasts.push_back(broadcastProvavel(ip));
            }
            freeaddrinfo(lista);
        }
    }
#else
    ifaddrs* lista = nullptr;
    if (getifaddrs(&lista) == 0) {
        for (ifaddrs* p = lista; p; p = p->ifa_next) {
            if (!p->ifa_addr || p->ifa_addr->sa_family != AF_INET || (p->ifa_flags & IFF_LOOPBACK)) continue;
            uint32_t ip = ntohl(((sockaddr_in*)p->ifa_addr)->sin_addr.s_addr);
            uint32_t mascara = p->ifa_netmask ? ntohl(((sockaddr_in*)p->ifa_netmask)->sin_addr.s_addr) : 0xFFFFFF00u;
            ips.push_back(ip);
            broadcasts.push_back(ip | ~mascara);
        }
        freeifaddrs(lista);
    }
#endif
}
std::vector<uint32_t> enderecosDaBusca() {
    std::vector<uint32_t> ips, broadcasts, r = {0xFFFFFFFFu, 0x7F000001u};
    minhasRedes(ips, broadcasts);
    for (uint32_t b : broadcasts)
        if (std::find(r.begin(), r.end(), b) == r.end()) r.push_back(b);
    return r;
}
std::vector<uint32_t> meusEnderecos() {
    std::vector<uint32_t> ips, broadcasts;
    minhasRedes(ips, broadcasts);
    std::vector<uint32_t> r;
    for (uint32_t ip : ips)
        if (std::find(r.begin(), r.end(), ip) == r.end()) r.push_back(ip);
    // O do Radmin (26.x) primeiro: é o que os amigos de fora usam.
    std::stable_sort(r.begin(), r.end(), [](uint32_t a, uint32_t b) { return (a >> 24) == 26 && (b >> 24) != 26; });
    return r;
}
std::string nomeDoComputador() {
    char nome[256] = {};
    if (gethostname(nome, sizeof(nome)) != 0 || !nome[0]) return "SALA";
    std::string s = nome;
    if (s.size() > 20) s = s.substr(0, 20);
    return s;
}
std::string ipParaTexto(uint32_t ip) {
    return std::to_string(ip >> 24) + "." + std::to_string((ip >> 16) & 255) + "." +
           std::to_string((ip >> 8) & 255) + "." + std::to_string(ip & 255);
}
bool textoParaIp(const std::string& s, uint32_t& ip) {
    int partes = 0, valor = -1;
    uint32_t r = 0;
    for (size_t i = 0; i <= s.size(); i++) {
        if (i == s.size() || s[i] == '.') {
            if (valor < 0 || valor > 255) return false;
            r = (r << 8) | (uint32_t)valor;
            partes++;
            valor = -1;
        } else if (s[i] >= '0' && s[i] <= '9') {
            valor = (valor < 0 ? 0 : valor * 10) + (s[i] - '0');
            if (valor > 255) return false;
        } else
            return false;
    }
    if (partes != 4) return false;
    ip = r;
    return true;
}
} // namespace CoopRede
