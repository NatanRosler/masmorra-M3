// Regressão das ações discretas dos convidados: quatro processos reais (TCP local, POSIX).
// g++ -std=c++17 -O0 -Isrc -Isrc/grafico tests/rede_controles_test.cpp tests/sem_tela.cpp src/*.cpp src/grafico/coop_rede.cpp src/grafico/rede_multi.cpp -o /tmp/rede_controles_test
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
    const int vida=jogo.jogador.vida, forca=jogo.jogador.atributos[FORCA];
    if(jogo.jogador.mochila[I_POCAO_DE_VIDA]!=n+2 || jogo.jogador.mochila[I_ETER]!=n+1) return 20;
    using namespace RedeMulti;
    RedeMulti::Estado e; e.dx=1; RedeMulti::estadoLocal(e);
    acao(jogo,{A_POCAO}); acao(jogo,{A_GOLPE,1}); acao(jogo,{A_USAR_ITEM,I_ETER}); acao(jogo,{A_PONTO,FORCA}); acao(jogo,{A_TECLA,'f'});
    if(!esperar(3,[&]{return jogo.jogador.vida>vida && jogo.jogador.mochila[I_POCAO_DE_VIDA]==n+1 && jogo.jogador.mochila[I_ETER]==n && jogo.jogador.atributos[FORCA]==forca+1 && jogo.jogador.pontosLivres==1 && Combate::estado().heroi.selecionado==1 && jogo.furtivoLigado;})) return 21;
    acao(jogo,{A_TECLA,'f'});
    if(!esperar(2,[]{return !jogo.furtivoLigado;})) return 22;
    estadoLocal({}); acao(jogo,{A_ROLAR,1000,0});
    if(!esperar(2,[]{return Combate::estado().heroi.rolarCd>0;})) return 24;
    esperar(0.7,[]{return false;}); acao(jogo,{A_TECLA,'z'});
    if(!esperar(3,[]{return jogo.descansando || jogo.jogador.vida==jogo.jogador.vidaMaxima;})) return 25;
    // Mantém a sala aberta até todos acabarem; o host decide quando fechar.
    esperar(5,[]{return RedeMulti::situacao()<0;});
    RedeMulti::fechar(); return 0;
}
int main() {
    permitirSaveDoMultiplayer(false);
    iniciarJogo(jogo,913); aplicarCriacao(jogo,personagem(0)); salaVazia();
    pid_t filhos[3];
    for(int i=0;i<3;i++) { filhos[i]=fork(); if(filhos[i]==0) _exit(cliente(i+1)); assert(filhos[i]>0); }
    std::string erro; assert(RedeMulti::abrirSala(jogo,"Teste4",erro));
    assert(esperar(8,[]{return Multi::quantos()==4;}));
    for(int k=0;k<4;k++) {
        auto& j=Multi::jogadorDe(jogo,k); int n=j.nome.back()-'0';
        j.vida=j.vidaMaxima/2; j.mochila[I_POCAO_DE_VIDA]=n+2; j.mochila[I_POCAO_GRANDE]=0;
        j.mochila[I_ETER]=n+1; j.pontosLivres=2;
    }
    RedeMulti::comecarPartida(jogo);
    assert(esperar(8,[]{for(int k=1;k<4;k++){const auto& j=Multi::jogadorDe(jogo,k); int n=j.nome.back()-'0'; if(j.mochila[I_POCAO_DE_VIDA]!=n+1 || j.mochila[I_ETER]!=n || j.pontosLivres!=1) return false;}return true;}));
    assert(jogo.jogador.mochila[I_POCAO_DE_VIDA]==2 && jogo.jogador.mochila[I_ETER]==1 && jogo.jogador.pontosLivres==2);
    using namespace RedeMulti;
    acao(jogo,{A_POCAO}); acao(jogo,{A_GOLPE,1}); acao(jogo,{A_USAR_ITEM,I_ETER}); acao(jogo,{A_PONTO,FORCA}); acao(jogo,{A_ROLAR,1000,0});
    assert(jogo.jogador.mochila[I_POCAO_DE_VIDA]==1 && jogo.jogador.mochila[I_ETER]==0 && jogo.jogador.pontosLivres==1 && Combate::estado().heroi.selecionado==1 && Combate::estado().heroi.rolarCd>0);
    esperar(3,[]{return false;});
    RedeMulti::fechar();
    for(int i=0;i<3;i++) { int status=0; waitpid(filhos[i],&status,0); if(!WIFEXITED(status)||WEXITSTATUS(status)!=0) { std::cerr<<"Falha cliente "<<i+1<<": "<<(WIFEXITED(status)?WEXITSTATUS(status):-1)<<"\n"; return 1; } }
    std::cout<<"OK: host e tres convidados, pocao, mochila, atributos, golpe, rolamento, furtividade e descanso\n";
}
