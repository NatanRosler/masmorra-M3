#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#else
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
        else {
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
} // namespace CoopRede
