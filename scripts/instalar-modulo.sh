#!/usr/bin/env bash
# =====================================================================================================
# instalar-modulo.sh: põe um módulo compilado na pasta dele, em Mods/<nome>/. Não depende de mais nada deste
# repositório: copie para o repositório do seu módulo.
#
# Uso:  scripts/instalar-modulo.sh /caminho/do/PalServer exemplos/saida/AladoOla
#
# Rode com o servidor PARADO. O config.json que já existe no servidor nunca é trocado.
# =====================================================================================================
set -euo pipefail
SERVIDOR="$(cd "${1:?Uso: scripts/instalar-modulo.sh /caminho/do/PalServer <pasta do módulo compilado>}" && pwd)"
ORIGEM="$(cd "${2:?Falta a pasta do módulo compilado}" && pwd)"
NOME="$(basename "$ORIGEM")"
MODS="$SERVIDOR/Pal/Binaries/Linux/ue4ss/Mods"
JOGO="$SERVIDOR/Pal/Binaries/Linux/PalServer-Linux-Shipping"
LISTA="$MODS/AladoCore/modulos.json"
[[ -f "$ORIGEM/modulo.so" ]] || { echo "ERRO: $ORIGEM não tem modulo.so (compile antes)"; exit 1; }
[[ -f "$LISTA" ]] || { echo "ERRO: instale antes o alado-core neste servidor"; exit 1; }
for exe in /proc/[0-9]*/exe; do
  if [[ "$(readlink "$exe" 2>/dev/null || true)" == "$JOGO" ]]; then echo "ERRO: o servidor está rodando. Pare antes de instalar."; exit 1; fi
done

mkdir -p "$MODS/$NOME"
for f in "$ORIGEM"/*; do
  n="$(basename "$f")"
  if [[ "$n" == config.json && -e "$MODS/$NOME/$n" ]]; then echo "  mantido  $NOME/config.json"; continue; fi
  cp -r "$f" "$MODS/$NOME/"
done
chmod 755 "$MODS/$NOME/modulo.so"
echo "Instalado em $MODS/$NOME"
grep -vE '^\s*//' "$LISTA" | grep -q "[\"/]$NOME\"" || echo "FALTA LIGAR: ponha \"$NOME\" na lista \"modulos\" de $LISTA"
