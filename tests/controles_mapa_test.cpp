// Teste sem janela da função que lê as teclas físicas do mapa.
#include "controles_mapa.h"
#include <cassert>
#include <iostream>
int main() {
    const int teclas[] = {KEY_Q,KEY_I,KEY_C,KEY_G,KEY_E,KEY_J,KEY_M,KEY_Z,KEY_F,KEY_O,
        KEY_SPACE,KEY_ONE,KEY_TWO,KEY_THREE,KEY_FOUR,KEY_EQUAL,KEY_MINUS,KEY_ESCAPE};
    const int saida[] = {'q','i','c','g','e','j','M','z','f','o',' ','1','2','3','4','=','-',TECLA_ESC};
    for (int i=0;i<18;i++) {
        assert(ControlesMapa::comando([&](int k){return k==teclas[i];})==saida[i]);
        assert(ControlesMapa::comando([&](int k){return k==teclas[i]||k==KEY_W||k==KEY_D||k==KEY_LEFT_SHIFT;})==saida[i]);
    }
    assert(ControlesMapa::comando([](int k){return k==KEY_W||k==KEY_A||k==KEY_KP_1;})==TECLA_NENHUMA);
    std::cout<<"OK: 18 atalhos com e sem movimento/Shift; numerico continua movimento\n";
}
