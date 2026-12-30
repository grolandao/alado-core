#!/usr/bin/env bash
# =====================================================================================================
# instalar.sh: copia o AladoCore compilado para o servidor, sem trocar o modulos.json e o config.json que já existem.
#
# Uso:  scripts/instalar.sh /caminho/do/PalServer
#
# Rode com o servidor PARADO. É o mesmo que copiar a pasta saida/AladoCore para Mods/ à mão.
# =====================================================================================================
set -euo pipefail
RAIZ="$(cd "$(dirname "$0")/.." && pwd)"
SERVIDOR="$(cd "${1:?Uso: scripts/instalar.sh /caminho/do/PalServer}" && pwd)"
MODS="$SERVIDOR/Pal/Binaries/Linux/ue4ss/Mods"
JOGO="$SERVIDOR/Pal/Binaries/Linux/PalServer-Linux-Shipping"
ORIGEM="$RAIZ/saida/AladoCore"
[[ -f "$ORIGEM/libs/main.so" ]] || { echo "ERRO: não achei $ORIGEM/libs/main.so (rode antes scripts/compilar.sh)"; exit 1; }
[[ -f "$MODS/../libUE4SS.so" ]] || { echo "ERRO: instale antes o alado-ue4ss neste servidor"; exit 1; }
for exe in /proc/[0-9]*/exe; do
  if [[ "$(readlink "$exe" 2>/dev/null || true)" == "$JOGO" ]]; then echo "ERRO: o servidor está rodando. Pare antes de instalar."; exit 1; fi
done

D="$MODS/AladoCore"
mkdir -p "$D"
for f in "$ORIGEM"/*; do
  n="$(basename "$f")"
  if [[ "$n" == *.json && -e "$D/$n" ]]; then echo "  mantido  $n"; else cp -r "$f" "$D/"; fi
done
echo "Instalado em $D"
