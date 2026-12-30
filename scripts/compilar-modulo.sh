#!/usr/bin/env bash
# =====================================================================================================
# compilar-modulo.sh: compila um módulo, que pode estar em outro repositório.
#
# Uso:  scripts/compilar-modulo.sh exemplos/AladoOla
#       scripts/compilar-modulo.sh ../alado-xp/AladoXp
#
# O resultado fica ao lado da pasta do módulo, em saida/<nome>/ (modulo.so + config.json), pronto para Mods/
#
# Módulo só com src/*.cpp usa apenas o contrato do core e compila em segundos.
# Módulo com CMakeLists.txt pode usar a API do Unreal (exemplos/AladoOlaUnreal) e compila junto do alado-ue4ss.
# Precisa de Docker e do repositório alado-ue4ss ao lado deste (ou ALADO_UE4SS=/caminho).
# =====================================================================================================
set -euo pipefail
RAIZ="$(cd "$(dirname "$0")/.." && pwd)"
UE4SS="${ALADO_UE4SS:-$RAIZ/../alado-ue4ss}"
PASTA="$(cd "${1:?Uso: scripts/compilar-modulo.sh <pasta do módulo>}" && pwd)"
NOME="$(basename "$PASTA")"
DESTINO="$(dirname "$PASTA")/saida/$NOME"
ls "$PASTA"/src/*.cpp > /dev/null 2>&1 || { echo "ERRO: não achei $PASTA/src/*.cpp"; exit 1; }
[[ -d "$UE4SS/docker" ]] || { echo "ERRO: não achei o alado-ue4ss em $UE4SS. Clone ao lado deste ou use ALADO_UE4SS="; exit 1; }
mkdir -p "$DESTINO"

if [[ -f "$PASTA/CMakeLists.txt" ]]; then
  # O alado-ue4ss só enxerga a pasta do módulo: monta uma cópia dela com os cabeçalhos do core dentro
  COPIA="$RAIZ/.trabalho/modulos/$NOME"
  rm -rf "$COPIA"; mkdir -p "$COPIA/ALADO_CORE"
  cp -rp "$PASTA"/. "$COPIA/"
  cp -rp "$RAIZ/AladoCore/include" "$RAIZ/AladoCore/terceiros" "$COPIA/ALADO_CORE/"
  MOD="$COPIA" "$UE4SS/scripts/compilar.sh"
  mv "$UE4SS/saida/Mods/$NOME/libs/main.so" "$DESTINO/modulo.so"
  rm -rf "$UE4SS/saida/Mods/$NOME"
else
  docker image inspect alado-ue4ss-build > /dev/null 2>&1 || docker build --tag alado-ue4ss-build "$UE4SS/docker"
  # O runtime de C++ vai dentro do .so e escondido, para não se misturar com o do jogo
  docker run --rm --user "$(id -u):$(id -g)" --env HOME=/tmp \
    --volume "$PASTA:/modulo:ro" --volume "$RAIZ/AladoCore:/core:ro" --volume "$DESTINO:/saida" alado-ue4ss-build bash -euc '
      g++ -std=c++20 -O2 -Wall -Wextra -fPIC -shared -fvisibility=hidden -fvisibility-inlines-hidden -fno-gnu-unique \
        -I/core/include -I/core/terceiros -I/modulo/src /modulo/src/*.cpp -o /tmp/modulo.so \
        -static-libstdc++ -static-libgcc -Wl,-Bsymbolic,--no-undefined,--exclude-libs,ALL
      cp /tmp/modulo.so /saida/modulo.so'
fi
if [[ -f "$PASTA/config.json" ]]; then cp "$PASTA/config.json" "$DESTINO/"; fi
echo "== pronto: $DESTINO"
