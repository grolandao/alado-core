#!/usr/bin/env bash
# testar.sh: testa a parte que não depende do jogo (configuração, login, ações, eventos, pedidos). Usa Docker.
set -euo pipefail
RAIZ="$(cd "$(dirname "$0")/.." && pwd)"
docker run --rm --user "$(id -u):$(id -g)" --volume "$RAIZ:/repo:ro" gcc:14 bash -euc '
  export OPCOES="-std=c++20 -O1 -g -Wall -Wextra -fsanitize=address,undefined -I/repo/AladoCore/src -I/repo/AladoCore/include -I/repo/AladoCore/terceiros"
  mkdir /tmp/o; cd /tmp/o
  ls /repo/testes/puro.cpp /repo/AladoCore/src/puro/*.cpp | xargs -P 6 -I{} sh -c "g++ \$OPCOES -c {} -o \$(basename {} .cpp).\$(basename \$(dirname {})).o"
  g++ -fsanitize=address,undefined *.o -o /tmp/puro
  /tmp/puro'
