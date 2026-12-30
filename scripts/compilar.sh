#!/usr/bin/env bash
# =====================================================================================================
# compilar.sh: compila o AladoCore. O resultado fica em saida/AladoCore/, pronto para Mods/
#
# Uso:  scripts/compilar.sh
#       ALADO_UE4SS=/caminho/do/alado-ue4ss scripts/compilar.sh
#
# Precisa de Docker e do repositório alado-ue4ss ao lado deste (é dele a API do Unreal e o compilador).
# =====================================================================================================
set -euo pipefail
RAIZ="$(cd "$(dirname "$0")/.." && pwd)"
UE4SS="${ALADO_UE4SS:-$RAIZ/../alado-ue4ss}"
[[ -x "$UE4SS/scripts/compilar.sh" ]] || { echo "ERRO: não achei o alado-ue4ss em $UE4SS. Clone ao lado deste ou use ALADO_UE4SS="; exit 1; }

MOD="$RAIZ/AladoCore" "$UE4SS/scripts/compilar.sh"

DESTINO="$RAIZ/saida/AladoCore"
rm -rf "$DESTINO"
mkdir -p "$DESTINO/libs"
mv "$UE4SS/saida/Mods/AladoCore/libs/main.so" "$DESTINO/libs/main.so"
rm -rf "$UE4SS/saida/Mods/AladoCore"
cp -r "$RAIZ/AladoCore/tabelas" "$RAIZ"/AladoCore/*.json "$RAIZ/AladoCore/LEIA.txt" "$RAIZ/lua" "$DESTINO/"
echo "Este arquivo liga o AladoCore no UE4SS. Para desligar, apague." > "$DESTINO/enabled.txt"
mkdir "$DESTINO/licencas"
cp "$RAIZ/LICENSE" "$DESTINO/licencas/alado-core.txt"
cp "$RAIZ/AladoCore/terceiros/httplib/LICENSE" "$DESTINO/licencas/cpp-httplib.txt"
cp "$RAIZ/AladoCore/terceiros/nlohmann/LICENSE.MIT" "$DESTINO/licencas/nlohmann-json.txt"
echo "== pronto: $DESTINO"
