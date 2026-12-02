#pragma once
// Interface portavel: Winsock fica isolado do raylib em coop_rede.cpp.
#include <cstdint>
#include <vector>
#include <string>
#include <algorithm>
namespace CoopRede {
#ifdef _WIN32
using Sock=uintptr_t; constexpr Sock invalido=~Sock(0);
#else
using Sock=int; constexpr Sock invalido=-1;
#endif
constexpr int PORTA_TCP=27855, LIMITE=32768;
struct Sistema{bool ok;Sistema();~Sistema();};
void fechar(Sock s);
Sock ouvir();
Sock aceitar(Sock s);
Sock conectar(const std::string& ip,bool& pronto);
int conectado(Sock s);
inline void put(std::vector<uint8_t>& b,int v){uint32_t u=(uint32_t)v;for(int i=3;i>=0;--i)b.push_back((uint8_t)(u>>(i*8)));}
inline uint32_t get(const uint8_t* b){return (uint32_t(b[0])<<24)|(uint32_t(b[1])<<16)|(uint32_t(b[2])<<8)|b[3];}
struct Leitor{const std::vector<uint8_t>& b;size_t i=0;bool ok=true;int ler(){if(i+4>b.size()){ok=false;return 0;}uint32_t v=get(b.data()+i);i+=4;return (int32_t)v;}bool fim()const{return ok&&i==b.size();}};
struct Canal{Sock s=invalido;std::vector<uint8_t> entrada,saida;bool vivo()const{return s!=invalido;}void limpar();~Canal(){limpar();}Canal()=default;Canal(const Canal&)=delete;Canal& operator=(const Canal&)=delete;
 bool enviar(const std::vector<uint8_t>& b);
 bool bomba();
 bool receber(std::vector<uint8_t>& b);
};
}
