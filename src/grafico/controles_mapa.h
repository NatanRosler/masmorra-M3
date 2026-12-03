// Atalhos de jogo independentes do texto digitado e das teclas de andar.
#pragma once
#include "raylib.h"
#include "terminal.h"
namespace ControlesMapa {
template<class Pressionada> int comando(Pressionada pressionada) {
    if (pressionada(KEY_ESCAPE)) return TECLA_ESC;
    constexpr int teclas[] = {KEY_Q, KEY_I, KEY_C, KEY_G, KEY_E, KEY_J, KEY_M,
        KEY_Z, KEY_F, KEY_O, KEY_SPACE, KEY_PERIOD, KEY_EQUAL, KEY_MINUS,
        KEY_KP_ADD, KEY_KP_SUBTRACT, KEY_ONE, KEY_TWO, KEY_THREE, KEY_FOUR,
        KEY_FIVE, KEY_SIX, KEY_SEVEN, KEY_EIGHT, KEY_NINE, KEY_ZERO};
    constexpr int comandos[] = {'q','i','c','g','e','j','M','z','f','o',' ','.','=','-',
        '+','-','1','2','3','4','5','6','7','8','9','0'};
    for (unsigned i=0; i<sizeof(teclas)/sizeof(teclas[0]); ++i)
        if (pressionada(teclas[i])) return comandos[i];
    return TECLA_NENHUMA;
}
}
