#!/usr/bin/env bash
# gerar-config.sh: refaz o config.json de fábrica e a tabela de docs/configuracao.md a partir de opcoes.cpp.
# Rode depois de mudar uma opção. Com --conferir só diz se estão em dia.
set -euo pipefail
RAIZ="$(cd "$(dirname "$0")/.." && pwd)"
docker run --rm --user "$(id -u):$(id -g)" --env HOME=/tmp --env CONFERIR="${1:-}" --volume "$RAIZ:/repo" gcc:14 bash -euc '
  g++ -std=c++20 -O0 -I/repo/AladoCore/src -I/repo/AladoCore/include -I/repo/AladoCore/terceiros /repo/testes/gerar.cpp /repo/AladoCore/src/puro/{opcoes,base}.cpp -o /tmp/gerar
  /tmp/gerar config > /tmp/config.json; /tmp/gerar tabela > /tmp/tabela
  D=/repo/docs/configuracao.md
  sed "/<!-- tabela -->/q" $D > /tmp/doc; echo >> /tmp/doc; cat /tmp/tabela >> /tmp/doc; echo >> /tmp/doc; sed -n "/<!-- fim da tabela -->/,\$p" $D >> /tmp/doc
  if [[ "$CONFERIR" == --conferir ]]; then
    cmp /tmp/config.json /repo/AladoCore/config.json; cmp /tmp/doc $D; echo "config.json e docs/configuracao.md em dia"
  else
    cp /tmp/config.json /repo/AladoCore/; cp /tmp/doc $D; echo "gerado"
  fi'
