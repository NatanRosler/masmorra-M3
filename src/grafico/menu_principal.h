#pragma once

// Apenas apresentacao. Nao altera as regras do jogo original.
// O que o jogador escolheu no menu principal.
enum EscolhaDoMenu { MENU_SAIR, MENU_NOVO_JOGO, MENU_CONTINUAR, MENU_MULTIPLAYER };
// Mostra o menu (com "Continuar" se houver partida salva) e devolve a escolha.
// MENU_SAIR quando o jogador fecha a janela ou escolhe Sair.
int mostrarMenuPrincipal();
// Retorna 0 para continuar, 1 para voltar ao menu inicial, 2 para sair.
// v1.36: no multiplayer o jogo não para (o título e os botões mudam).
int mostrarMenuDePausa(bool multiplayer = false);
// Tela de Opções (volumes, tela cheia, zoom, animações, velocidade do texto,
// dicas e zerar o bestiário), em opcoes.txt.
void mostrarOpcoes();
