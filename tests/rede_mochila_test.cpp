// Regressão das ações discretas dos convidados: quatro processos reais (TCP local, POSIX).
// g++ -std=c++17 -O0 -Isrc -Isrc/grafico tests/rede_mochila_test.cpp tests/sem_tela.cpp src/*.cpp src/grafico/coop_rede.cpp src/grafico/rede_multi.cpp -o /tmp/rede_mochila_test
// Execute em uma pasta de testes, não na pasta do seu save.
#include "caminhada.h"
#include "rede_multi.h"
#include "multi.h"
#include "monstros.h"
#include "salvar.h"
#include "itens.h"
#include <sys/wait.h>
#include <unistd.h>
#include <cassert>
#include <iostream>

void mostrarBaloesDoNpc(const Jogo&, int, int, const std::vector<std::string>&) {}
void abrirPainelDeEscolha(int, const std::string&, const std::vector<std::string>&, const std::vector<std::string>&) {}
void tocarCenaDoMultiplayer(const Jogo&, const std::vector<uint8_t>&) { RedeMulti::cenaTerminou(); }
void definirPosicaoLivre(float, float, int) {}
static Jogo jogo;
static Criacao personagem(int n) { Criacao c; criacaoPadrao(c); c.nome="Teste"+std::to_string(n); c.cor=n; return c; }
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
    auto& j=jogo.jogador;
    if(j.mochila[I_POCAO_DE_VIDA]!=n+2 || j.numGolpes!=3) return 20;
    using namespace RedeMulti;
    int ultimo=j.golpes[2];
    acao(jogo,{A_LARGAR_ITEM,I_POCAO_DE_VIDA});
    if(!esperar(3,[&]{return j.mochila[I_POCAO_DE_VIDA]==n+1;})) return 21;
    acao(jogo,{A_TROCAR_GOLPES,1,0,G_ESCUDO});
    if(!esperar(3,[&]{return j.golpes[0]==G_ESCUDO && j.golpes[1]==G_GOLPE && Combate::estado().heroi.recargaTotal[0]==50;})) return 22;
    acao(jogo,{A_ESQUECER_GOLPE,0,0,G_ESCUDO});
    if(!esperar(3,[&]{return j.numGolpes==2 && j.golpes[0]==G_GOLPE && j.golpes[1]==ultimo && Combate::estado().heroi.recargaTotal[0]==40;})) return 23;
    acao(jogo,{A_ESQUECER_GOLPE,0,0,G_ESCUDO}); acao(jogo,{A_LARGAR_ITEM,-1});
    esperar(.3,[]{return false;});
    if(j.numGolpes!=2 || j.mochila[I_POCAO_DE_VIDA]!=n+1) return 24;
    // Mantém a sala aberta até todos acabarem; o host decide quando fechar.
    esperar(5,[]{return RedeMulti::situacao()<0;});
    RedeMulti::fechar(); return 0;
}
int main() {
    permitirSaveDoMultiplayer(false);
    iniciarJogo(jogo,913); aplicarCriacao(jogo,personagem(0)); salaVazia();
    auto& j=jogo.jogador; auto& a=andarAtual(jogo); auto& h=Combate::estado().heroi;
    j.mochila[I_POCAO_DE_VIDA]=3; j.mochila[I_CHAVE]=1;
    assert(largarItemDaMochila(jogo,I_POCAO_DE_VIDA));
    assert(j.mochila[I_POCAO_DE_VIDA]==2 && a.numItens==1 && a.itens[0].ativo);
    assert(a.itens[0].x!=j.x || a.itens[0].y!=j.y);
    int x=j.x,y=j.y; j.x=a.itens[0].x; j.y=a.itens[0].y;
    pegarItensDoChao(jogo); assert(j.mochila[I_POCAO_DE_VIDA]==3 && !a.itens[0].ativo); j.x=x; j.y=y;
    assert(!largarItemDaMochila(jogo,I_CHAVE) && j.mochila[I_CHAVE]==1);
    assert(!largarItemDaMochila(jogo,-1));
    for(int d=0;d<8;d++) a.mapa.celulas[y+DIRECOES_DY[d]][x+DIRECOES_DX[d]]=PAREDE;
    assert(!largarItemDaMochila(jogo,I_POCAO_DE_VIDA) && j.mochila[I_POCAO_DE_VIDA]==3);
    salaVazia(); a.numItens=MAX_ITENS_NO_CHAO;
    for(int i=0;i<a.numItens;i++) a.itens[i]={true,I_POCAO_DE_VIDA,1+i,1,true};
    assert(!largarItemDaMochila(jogo,I_POCAO_DE_VIDA) && j.mochila[I_POCAO_DE_VIDA]==3);
    salaVazia(); h.recarga[0]=2; h.recarga[1]=5; h.recargaTotal[0]=3; h.recargaTotal[1]=6; h.selecionado=1;
    assert(trocarGolpesDaMochila(jogo,1,0,G_ESCUDO));
    assert(j.golpes[0]==G_ESCUDO && h.recarga[0]==5 && h.recargaTotal[0]==6 && h.selecionado==0);
    assert(esquecerGolpeDaMochila(jogo,0,G_ESCUDO));
    assert(j.numGolpes==2 && j.golpes[0]==G_GOLPE && h.recarga[0]==2 && h.recargaTotal[0]==3);
    j.numGolpes=2; j.golpes[0]=G_GOLPE; j.golpes[1]=G_ESCUDO;
    assert(!esquecerGolpeDaMochila(jogo,0,G_GOLPE));
    assert(!esquecerGolpeDaMochila(jogo,1,G_GOLPE));
    std::cout<<"OK: solo, descarte, recolha, chave, sem espaco, recargas e ultimo ataque\n"<<std::flush;
    aplicarCriacao(jogo,personagem(0)); salaVazia();
    pid_t filhos[3];
    for(int i=0;i<3;i++) { filhos[i]=fork(); if(filhos[i]==0) _exit(cliente(i+1)); assert(filhos[i]>0); }
    std::string erro; assert(RedeMulti::abrirSala(jogo,"Teste4",erro));
    assert(esperar(8,[]{return Multi::quantos()==4;}));
    for(int k=0;k<4;k++) {
        auto& j=Multi::jogadorDe(jogo,k); auto& h=Multi::heroiDe(k); int n=j.nome.back()-'0';
        j.x=20; j.y=4+3*k; h.x=j.x; h.y=j.y;
        j.mochila[I_POCAO_DE_VIDA]=n+2; j.numGolpes=3; j.golpes[0]=G_GOLPE; j.golpes[1]=G_ESCUDO;
        h.recarga[0]=h.recargaTotal[0]=40; h.recarga[1]=h.recargaTotal[1]=50;
    }
    RedeMulti::comecarPartida(jogo);
    assert(esperar(8,[]{for(int k=1;k<4;k++){const auto& j=Multi::jogadorDe(jogo,k); int n=j.nome.back()-'0'; if(j.mochila[I_POCAO_DE_VIDA]!=n+1 || j.numGolpes!=2 || j.golpes[0]!=G_GOLPE) return false;}return true;}));
    assert(jogo.jogador.mochila[I_POCAO_DE_VIDA]==2 && jogo.jogador.numGolpes==3 && andarAtual(jogo).numItens==3);
    using namespace RedeMulti;
    acao(jogo,{A_LARGAR_ITEM,I_POCAO_DE_VIDA}); acao(jogo,{A_TROCAR_GOLPES,1,0,G_ESCUDO}); acao(jogo,{A_ESQUECER_GOLPE,0,0,G_ESCUDO});
    assert(jogo.jogador.mochila[I_POCAO_DE_VIDA]==1 && jogo.jogador.numGolpes==2 && andarAtual(jogo).numItens==4);
    esperar(1,[]{return false;});
    RedeMulti::fechar();
    for(int i=0;i<3;i++) { int status=0; waitpid(filhos[i],&status,0); if(!WIFEXITED(status)||WEXITSTATUS(status)!=0) { std::cerr<<"Falha cliente "<<i+1<<": "<<(WIFEXITED(status)?WEXITSTATUS(status):-1)<<"\n"; return 1; } }
    std::cout<<"OK: host e tres convidados, mochilas isoladas, golpes e itens no chao\n";
}
