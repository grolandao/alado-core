#!/usr/bin/env bash
# A API na mão. Uso: ALADO_SENHA=... exemplos/clientes/curl.sh usuario acao '{"dados":{...}}'
#   ALADO_SENHA=... exemplos/clientes/curl.sh bot jogador.listar
#   ALADO_SENHA=... exemplos/clientes/curl.sh loja item.dar '{"id":"pedido-1","dados":{"jogador":"Fulano","item":"PalSphere"}}'
set -euo pipefail
API="${ALADO_API:-http://127.0.0.1:8213}"
login="$(U="$1" python3 -c 'import json,os; print(json.dumps({"usuario":os.environ["U"],"senha":os.environ["ALADO_SENHA"]}))')"
# A senha e o token vão pela entrada, e não na linha de comando, que outros usuários da máquina enxergam
token="$(curl -s --data @- "$API/v1/login" <<< "$login" | python3 -c 'import json,sys; r=json.load(sys.stdin); print(r["dados"]["token"]) if r["ok"] else sys.exit(r["mensagem"])')"
curl -s --config - "$API/v1/acoes/$2" --data "${3:-{\}}" <<< "header = \"Authorization: Bearer $token\""
echo
