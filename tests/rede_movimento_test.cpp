// Regressão do movimento livre: quatro processos reais (TCP local, POSIX).
// g++ -std=c++17 -O0 -Isrc -Isrc/grafico tests/rede_movimento_test.cpp tests/sem_tela.cpp src/*.cpp src/grafico/coop_rede.cpp src/grafico/rede_multi.cpp -o /tmp/rede_movimento_test
// Execute em uma pasta de testes, não na pasta do seu save.
#include "caminhada.h"
#include "posicao_suave.h"
#include "rede_multi.h"
#include "multi.h"
#include "monstros.h"
#include "salvar.h"
#include <sys/wait.h>
#include <unistd.h>
#include <cassert>
#include <iostream>
#include <array>

void mostrarBaloesDoNpc(const Jogo&, int, int, const std::vector<std::string>&) {}
void abrirPainelDeEscolha(int, const std::string&, const std::vector<std::string>&, const std::vector<std::string>&) {}
void tocarCenaDoMultiplayer(const Jogo&, const std::vector<uint8_t>&) { RedeMulti::cenaTerminou(); }
void definirPosicaoLivre(float, float, int) {}
static Jogo jogo;
static Criacao personagem(int n) { Criacao c; criacaoPadrao(c); c.nome="Teste"+std::to_string(n); c.cor=n; return c; }
static bool fracionario(float x) { return std::fabs(x-std::round(x)) > 0.03f; }
template<class F> static bool esperar(double segundos, F cond) {
    auto fim=relogioMs()+(long long)(segundos*1000);
    while(relogioMs()<fim) { RedeMulti::quadro(); if(cond()) return true; esperarMs(16); }
    return false;
}
static void salaVazia() {
    auto& a=andarAtual(jogo);
    a.numMonstros=a.numNpcs=a.numEspeciais=a.numArmadilhas=a.numItens=0;
    for(int y=1;y<MAPA_ALTURA-1;y++) for(int x=1;x<MAPA_LARGURA-1;x++) { a.mapa.celulas[y][x]=CHAO; a.zonaSegura[y][x]=false; }
    jogo.jogador.x=20; jogo.jogador.y=8; Combate::reiniciar(jogo);
}
static int cliente(int n) {
    esperarMs(150+100*n);
    std::string erro;
    if(!RedeMulti::conectar(jogo,"127.0.0.1",personagem(n),erro)) return 10;
    if(!esperar(8,[]{return RedeMulti::situacao()==2;})) return 11;
    if(Multi::quantos()!=4) return 12;
    int k=Multi::local();
    auto inicio=Multi::heroiDe(k);
    RedeMulti::Estado e; e.dx=1; e.dy=1; RedeMulti::estadoLocal(e);
    std::array<PosicaoInterpolada,4> visuais;
    std::array<bool,4> fraq{},moveu{};
    std::array<float,4> xs{};
    for(int i=0;i<4;i++) xs[i]=Multi::heroiDe(i).x;
    auto fim=relogioMs()+1150;
    while(relogioMs()<fim) {
        RedeMulti::quadro();
        for(int i=0;i<4;i++) {
            auto& h=Multi::heroiDe(i); auto& v=visuais[i];
            float antes=v.x; bool valida=v.valida;
            v.atualizar(h.x,h.y,0.016f);
            if(valida && std::fabs(v.x-antes)>0.45f) return 13;
            fraq[i]=fraq[i]||fracionario(h.x);
            moveu[i]=moveu[i]||h.x-xs[i]>0.8f;
        }
        esperarMs(16);
    }
    auto final=Multi::heroiDe(k);
    if(final.x-inicio.x<1.0f || final.y-inicio.y<1.0f || std::fabs((final.x-inicio.x)-(final.y-inicio.y))>0.4f) return 14;
    for(int i=0;i<4;i++) if(!fraq[i] || !moveu[i]) return 15;
    // O primeiro convidado simula a rede congelada mantendo a última direção.
    if(n==1) esperarMs(950);
    RedeMulti::estadoLocal({});
    esperar(0.5,[]{return false;});
    float parado=Multi::heroiDe(k).x;
    esperar(0.4,[]{return false;});
    if(std::fabs(Multi::heroiDe(k).x-parado)>0.01f) return 16;
    // Mantém a sala aberta até todos acabarem; o host decide quando fechar.
    esperar(5,[]{return RedeMulti::situacao()<0;});
    RedeMulti::fechar(); return 0;
}
int main() {
    // A interpolação cruza o limite da casa sem saltar para o centro seguinte.
    PosicaoInterpolada p; p.atualizar(10.48f,7,0.016f); p.atualizar(10.64f,7,0.016f);
    assert(p.x>10.48f && p.x<10.64f);
    for(int i=0;i<50;i++) p.atualizar(10.64f,7,0.016f);
    assert(std::fabs(p.x-10.64f)<0.002f);
    p.atualizar(11,8,0.016f,true); assert(p.x==11 && p.y==8);
    std::cout<<"OK: interpolacao sem arredondamento e troca de andar\n"<<std::flush;
    permitirSaveDoMultiplayer(false);
    iniciarJogo(jogo,913); aplicarCriacao(jogo,personagem(0)); salaVazia();
    // Mesma caminhada que o host usa: velocidade diagonal, parada e parede.
    CaminhadaLivre w; w.local=false; w.reiniciar(jogo);
    for(int i=0;i<20;i++) w.atualizar(jogo,1,0,0.016f);
    float reto=w.x-20;
    jogo.jogador.x=20; jogo.jogador.y=8; jogo.esperaDoJogadorMs=0; w.reiniciar(jogo);
    for(int i=0;i<20;i++) w.atualizar(jogo,1,1,0.016f);
    assert(std::fabs(std::hypot(w.x-20,w.y-8)-reto)<0.01f);
    float x=w.x,y=w.y; w.atualizar(jogo,0,0,0.016f); assert(w.x==x && w.y==y);
    jogo.jogador.x=20; jogo.jogador.y=8; jogo.esperaDoJogadorMs=0; w.reiniciar(jogo);
    andarAtual(jogo).mapa.celulas[8][21]=PAREDE;
    for(int i=0;i<40;i++) w.atualizar(jogo,1,0,0.016f);
    assert(w.x<=20.301f && jogo.jogador.x==20);
    std::cout<<"OK: caminhada, diagonal normalizada, parada e parede\n"<<std::flush;
    salaVazia();
    pid_t filhos[3];
    for(int i=0;i<3;i++) { filhos[i]=fork(); if(filhos[i]==0) _exit(cliente(i+1)); assert(filhos[i]>0); }
    std::string erro; assert(RedeMulti::abrirSala(jogo,"Teste4",erro));
    assert(esperar(8,[]{return Multi::quantos()==4;}));
    // Coloca cada heroi em uma posicao de teste livre antes do inicio.
    for(int i=0;i<4;i++) { auto& j=Multi::jogadorDe(jogo,i); j.x=20; j.y=4+3*i; auto& h=Multi::heroiDe(i); h.x=j.x; h.y=j.y; }
    w.reiniciar(jogo); RedeMulti::comecarPartida(jogo); assert(vidaDoGrupoPorcento()==250);
    bool frac[4]={}; auto fim=relogioMs()+1500; long long ultimo=relogioMs();
    while(relogioMs()<fim) {
        long long agora=relogioMs(); w.atualizar(jogo,1,1,(agora-ultimo)/1000.0f); ultimo=agora;
        Combate::posicaoExataDoHeroi(jogo,w.x,w.y); RedeMulti::quadro();
        for(int i=0;i<4;i++) frac[i]=frac[i]||fracionario(Multi::heroiDe(i).x);
        esperarMs(16);
    }
    for(int i=0;i<4;i++) assert(frac[i]);
    esperar(0.5,[]{return false;});
    int semRede=1;
    for(int i=1;i<4;i++) if(Multi::jogadorDe(jogo,i).nome=="Teste1") semRede=i;
    float parado=Multi::heroiDe(semRede).x;
    esperar(0.4,[]{return false;});
    assert(std::fabs(Multi::heroiDe(semRede).x-parado)<0.01f);
    std::cout<<"OK: o comando antigo expira quando a rede congela\n"<<std::flush;
    esperar(1.4,[]{return false;});
    RedeMulti::fechar();
    for(int i=0;i<3;i++) { int status=0; waitpid(filhos[i],&status,0); if(!WIFEXITED(status)||WEXITSTATUS(status)!=0) { std::cerr<<"Falha cliente "<<i+1<<": "<<(WIFEXITED(status)?WEXITSTATUS(status):-1)<<"\n"; return 1; } }
    std::cout<<"OK: quatro jogadores, posicoes fracionarias de todos nas tres telas clientes, movimento diagonal, parada e dificuldade\n";
}
