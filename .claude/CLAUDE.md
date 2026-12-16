# Masmorra — instruções para o Claude

Roguelike em C++17 com raylib, trabalho da disciplina Algoritmos e Programação II (UNIVALI, M3). Grupo: Natã, Marcel e Murilo.

## Regras
- Código, comentários e textos do jogo em português do Brasil.
- A lógica fica em `src/` e não depende de tela. Desenho, som, teclado e mouse ficam em `src/grafico/`. A lógica só pede coisas à parte gráfica por `tela.h`, `terminal.h` e `som.h`.
- Não mexer em `externo/` (raylib 5.5 vendorizada).
- Ao mudar regra de jogo, rodar os testes de `tests/` e atualizar o README se mudar comando ou regra visível.

## Onde fica cada coisa
- `src/jogo.*` estado e regras · `src/mapa.*` mapa e BFS · `src/gerador.*` andares · `src/visao.*` visão e luz
- `src/combate.*`, `src/golpes.*`, `src/monstros.*`, `src/itens.*` · multiplayer em `src/grafico/coop_rede.cpp` e `rede_multi.cpp`
- `tests/`: a maioria dos arquivos tem no topo o comando para compilar e rodar (`tests/sem_tela.cpp` substitui a tela)

## Comandos
- Linux/Mac: `./compilar_linux_macos.sh` · Windows: `compilar_windows.bat`
- Teste (exemplo): `g++ -std=c++17 -O0 -Isrc tests/combate_test.cpp tests/sem_tela.cpp src/*.cpp -o /tmp/combate_test && /tmp/combate_test`

## Publicação
- `main` é a versão oficial. Uma tag `v*` faz o GitHub Actions (`release.yml`) compilar Windows, Linux e Mac e publicar nos Releases.
