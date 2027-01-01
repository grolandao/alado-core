# API HTTP

HTTP com JSON, dentro do próprio core: não precisa de outro programa. **Desligada de fábrica.**

## Ligar

No `Mods/AladoCore/config.json`:

```json
{
  "api": {
    "ligada": true,
    "usuarios": [
      { "usuario": "loja", "senha": "uma senha longa", "permissoes": ["item.dar", "item.buscar", "jogador.buscar"] },
      { "usuario": "bot",  "senha": "outra senha",     "permissoes": ["core.status", "jogador.*", "evento.*"] }
    ]
  }
}
```

Reinicie o servidor. Sem nenhum usuário válido a API não abre. Um usuário para cada programa, só com o que ele precisa.

## Rotas

| Rota | Para quê |
|---|---|
| `GET /v1/saude` | Está no ar? Não precisa de login |
| `POST /v1/login` | `{"usuario","senha"}` → `{"token","validade_s","permissoes"}` |
| `POST /v1/sair` | Encerra o token |
| `GET /v1/acoes` | As ações que **este** usuário pode pedir, com os parâmetros de cada uma |
| `GET /v1/acoes/<nome>?a=1&b=2` | Consulta. Só para ação de leitura |
| `POST /v1/acoes/<nome>` | Pede uma ação: `{"id": "opcional", "dados": {...}}` |
| `GET /v1/eventos?desde=N&espera_s=25` | O que aconteceu depois do evento `N` |

Fora `saude` e `login`, toda rota pede `Authorization: Bearer <token>`. As ações do core estão em [acoes.md](acoes.md); as de
um módulo aparecem sozinhas quando ele liga.

O token vale 12 h (`api.login.validade`) e **morre quando o servidor reinicia**. Recebeu 401: entre de novo e repita. Os clientes
de exemplo já fazem isso.

## Consultas comuns

| Preciso de | Rota |
|---|---|
| O id (uid) de alguém | `GET /v1/acoes/jogador.buscar?texto=fulano` |
| Quem está online | `GET /v1/acoes/jogador.listar` |
| Posição, nível, guilda | `GET /v1/acoes/jogador.ver?jogador=<uid ou nome>` |
| Inventário | `GET /v1/acoes/jogador.inventario?jogador=<uid ou nome>&parte=comum` |
| Time de Pals | `GET /v1/acoes/jogador.time?jogador=<uid ou nome>` |
| Caixa de Pals | `GET /v1/acoes/jogador.caixa?jogador=<uid ou nome>&pagina=1` |
| Guildas e membros | `GET /v1/acoes/guilda.listar` |
| Nível, XP e atributos | `GET /v1/acoes/jogador.atributos?jogador=<uid ou nome>` |
| Taxas de agora, hora do jogo | `GET /v1/acoes/mundo.taxas`, `GET /v1/acoes/mundo.horario` |
| Id de um item | `GET /v1/acoes/item.buscar?texto=esfera` |

Inventário, Pals e posição só existem para **quem está online**: o jogo não carrega o resto. `jogador.buscar` também acha quem está
fora, se tiver guilda.

## Respostas

```json
{ "ok": true,  "dados": { } }
{ "ok": false, "erro": "jogador_offline", "mensagem": "o jogador não está no servidor" }
```

Use `erro` no código e `mensagem` para gente. Os códigos HTTP:

| Código | Quer dizer | O que fazer |
|---|---|---|
| 200 | Feito | |
| 202 | Aceito, termina daqui a pouco (jogador montado, jogador carregando) | Se importa, acompanhe pelo evento |
| 400 | Pedido errado; `parametro` diz qual | Corrigir |
| 401 | Sem token, token vencido ou senha errada | Entrar de novo |
| 403 | O usuário não tem essa permissão, ou o IP não está na lista | |
| 404 | Ação ou item que não existe, ou ação desligada no `config.json` (`acao_desligada`) | |
| 405 | GET em ação que muda o jogo | Usar POST |
| 409 | Agora não dá: jogador offline, já teleportando, `id` já usado | Tentar depois, conforme o `erro` |
| 422 | O jogo recusou (inventário cheio, por exemplo) | |
| 429 | Pedidos demais; veja `Retry-After` | Esperar |
| 500 | Erro no módulo | Ver o log |
| 503 / 504 | Fila cheia ou jogo ocupado: **nada foi feito** | Repetir |

## Loja: nunca entregar duas vezes

Mande o número do pedido em `id`. Repetir o mesmo `id` devolve a resposta guardada, com `"repetido": true`, sem fazer de novo.

| Aconteceu | Faça |
|---|---|
| Sem resposta (queda, tempo esgotado) | Repita com o **mesmo** `id` |
| 409 `resultado_desconhecido` | O servidor caiu no meio do pedido. Confira à mão antes de repetir |
| 409 `id_repetido` | Esse `id` já foi usado com outros dados: erro no seu sistema |
| 409 `jogador_offline` | Guarde e tente quando ele entrar (evento `jogador.pronto`) |
| 500 com `repetido: true` | Deu erro no meio e pode ter feito uma parte. Confira à mão; para tentar outra vez, use outro `id` |

Uma recusa (jogador offline, inventário cheio, jogo ocupado) não gasta o `id`: tente de novo com o mesmo. Em `item.dar`, veja sempre
`entregue` e `faltou` na resposta.

## Eventos

`GET /v1/eventos?desde=0` devolve `{"partida","ate","perdeu","eventos":[{"n","quando","nome","dados"}]}`. Na chamada seguinte mande
`desde=<ate>`. Com `espera_s` (até 30; mude em `api.eventos.espera_max`) a resposta só vem quando houver algo novo: não precisa ficar perguntando.

`partida` muda quando o servidor reinicia; aí recomece de `desde=0`. `perdeu: true` quer dizer que você demorou e alguns já saíram
da memória (`eventos.guardar`).

## Segurança

- De fábrica a API só escuta em `127.0.0.1`: ninguém de fora da máquina alcança.
- O site ou o bot fica em outra máquina? **Não** abra a porta. Ponha um nginx com HTTPS na frente
  ([exemplo](../exemplos/nginx/alado.conf)), libere só os IPs certos e ligue `api.atras_de_proxy`.
- A senha fica guardada como resumo (PBKDF2-SHA256). Senha errada várias vezes bloqueia aquele usuário naquele IP.
- Cada pedido fica no log com o usuário, a ação e o resultado; campos como `senha` e `token` saem como `***`.
- `api.ips` aceita só os endereços da lista.
- Não usa a rota de eventos? Desligue com `api.eventos.ativo`.

## Clientes

| Linguagem | Arquivo |
|---|---|
| PHP 8.1+ | [`exemplos/clientes/alado.php`](../exemplos/clientes/alado.php) |
| Python 3.8+ | [`exemplos/clientes/alado.py`](../exemplos/clientes/alado.py) |
| Terminal | [`exemplos/clientes/curl.sh`](../exemplos/clientes/curl.sh) |
