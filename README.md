# alado-core

A base dos mods **alado** para o servidor dedicado de **Palworld no Linux**: carrega os módulos, liga uns aos outros, traz as
ações prontas (item, teleporte, mensagem, XP, nível, atributos, taxas, horário, consultas), cuida do log e, se você quiser, abre uma API HTTP para o site, a loja e o bot.

> **English:** Core library for native C++ mods on the **Palworld dedicated server (Linux)**, running on top of
> [alado-ue4ss](https://github.com/grolandao/alado-ue4ss). It loads independent modules listed in one file, shares function hooks
> between them, and provides ready-made actions (give items, teleport, messages, XP, levels, status points, live world rates, time of day, player, inventory and Pal queries),
> events, per-module logs, a Lua library and an optional HTTP API (off by default, per-user login and permissions).
> Documentation is in Portuguese; coding agents can start at [`AGENTS.md`](AGENTS.md).

**Conteúdo:** [Como funciona](#como-funciona) · [Instalar](#instalar) · [Configurar](#configurar) · [Módulos](#módulos) ·
[Lua](#lua) · [API HTTP](#api-http) · [Log](#log) · [Compilar](#compilar) · [O que foi testado](#o-que-foi-testado) · [Licença](#licença)

## Como funciona

```mermaid
flowchart LR
  subgraph fora["Fora do jogo"]
    site["site, loja, bot"]
  end
  subgraph jogo["Servidor de Palworld"]
    ue["alado-ue4ss"] --> core["AladoCore"]
    core --> m1["AladoXp"]
    core --> m2["AladoOutro"]
    lua["mods Lua"] -->|"alado.chamar"| core
    core --> pal["funções do jogo"]
  end
  site -->|"HTTP + JSON<br/>(desligado de fábrica)"| core
```

Tudo gira em torno de duas ideias:

- **Ação** é algo que se pede pelo nome: `item.dar`, `jogador.teleportar`. O core traz as básicas, cada módulo cria as dele, e
  **qualquer ação já nasce disponível para os outros módulos, para o Lua e para a API**, com os parâmetros conferidos.
- **Evento** é algo que aconteceu: `jogador.pronto`, `chat.mensagem`. Módulos, Lua e API podem ouvir.

O core também divide os ganchos: se três módulos querem ver a mesma função do jogo, ela é desviada uma vez só, e eles rodam em
ordem (segurança, permissão, valor, depois).

| Documento | Para quê |
|---|---|
| [docs/configuracao.md](docs/configuracao.md) | `modulos.json` e `config.json`, opção por opção |
| [docs/acoes.md](docs/acoes.md) | As ações e os eventos que vêm com o core |
| [docs/api.md](docs/api.md) | A API HTTP: login, rotas, respostas, segurança, clientes |
| [docs/criar-modulo.md](docs/criar-modulo.md) | Fazer um módulo em C++ |
| [docs/log.md](docs/log.md) | Linhas, registros e onde ficam |

## Instalar

Precisa do **Palworld 1.1.1** com o [alado-ue4ss](https://github.com/grolandao/alado-ue4ss) já instalado.

1. Baixe o `AladoCore-1.1.0.zip` da [página de Releases](https://github.com/grolandao/alado-core/releases) e extraia.
2. Com o servidor **parado**, copie a pasta `AladoCore` para `Pal/Binaries/Linux/ue4ss/Mods/`.
3. Ligue o servidor.

Não precisa mexer no `mods.txt`: o `enabled.txt` da pasta já liga o mod. Para atualizar, copie a pasta nova por cima, **menos** o
`modulos.json` e o `config.json`, que são seus: os da 1.0.0 continuam valendo como estão. Ao ligar, o `UE4SS.log` mostra:

```
[alado] alado-core 1.1.0, contrato 1
[alado] 37 ações prontas em 25 ms
```

## Configurar

São dois arquivos, em `Mods/AladoCore/`:

| Arquivo | Para quê |
|---|---|
| `modulos.json` | O cadastro dos módulos |
| `config.json` | Tudo o que dá para ajustar no core |

De fábrica funciona sem mexer em nada. Cada parte do core (itens, mensagens, teleporte, taxas, log, Lua, API...) liga e desliga, e cada ação tem
limites ajustáveis. Tempo se escreve `"30s"`, `"10min"`, `"24h"`, `"7d"`:

```json
{ "teleporte": { "intervalo": "30s" }, "guildas": { "ativo": false }, "acoes": { "item.dar": { "limites": { "quantidade": { "max": 100 } } } } }
```

Tudo explicado em [docs/configuracao.md](docs/configuracao.md).

## Módulos

Cada módulo é um **mod independente**: repositório próprio, versão própria e pasta própria em `Mods/`, no mesmo nível do core.
Para ligar um, instale a pasta dele e ponha o nome no `modulos.json`:

```bash
scripts/instalar-modulo.sh /caminho/do/PalServer exemplos/saida/AladoOla
```
```json
{ "pasta": "..", "modulos": ["AladoOla"] }
```

Um módulo inteiro, com ação própria (que já sai na API e no Lua):

```cpp
#include <alado/alado.hpp>

struct Ola : alado::Modulo {
    void iniciar() override {
        acao("ola.dizer", R"({"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true}}})", [this](const alado::Json& d) {
            return chamar("mensagem.avisar", {{"jogador", d["jogador"]}, {"texto", "Olá!"}});
        });
    }
};
ALADO_MODULO(Ola, "ola", "1.0.0", "", "")
```

Para experimentar as ações jogando, compile e instale o [`exemplos/AladoTeste`](exemplos/AladoTeste): ele traz comandos de chat como
`!tele`, `!kit`, `!xp` e `!noite` ([lista completa](docs/criar-modulo.md#aladoteste-os-comandos-de-teste)). O core sozinho não cria
comando nenhum no chat.

Erro (exceção) de um módulo vira linha no log e não derruba o servidor nem os outros. Passo a passo em
[docs/criar-modulo.md](docs/criar-modulo.md).

## Lua

O core põe a biblioteca em `Mods/shared/alado/` quando liga:

```lua
local alado = require("alado")

alado.chamar("mensagem.anunciar", { texto = "Bom dia!" })
alado.ouvir("chat.mensagem", function(e) print(e.dados.nome .. ": " .. e.dados.texto) end)
```

Exemplo completo em [`exemplos/lua/OlaLua`](exemplos/lua/OlaLua).

## API HTTP

**Desligada de fábrica.** Para ligar, no `config.json`: `"ligada": true` e um usuário com senha e permissões. Depois:

```bash
# 1. login: devolve o token (Bearer)
curl -s http://127.0.0.1:8213/v1/login -d '{"usuario":"loja","senha":"..."}'

# 2. consultar
curl -s -H "Authorization: Bearer $TOKEN" "http://127.0.0.1:8213/v1/acoes/jogador.buscar?texto=fulano"

# 3. pedir; com "id", repetir o mesmo pedido não entrega duas vezes
curl -s -H "Authorization: Bearer $TOKEN" http://127.0.0.1:8213/v1/acoes/item.dar \
     -d '{"id":"pedido-123","dados":{"jogador":"Fulano","item":"PalSphere","quantidade":10}}'
```

Clientes prontos em [PHP, Python e curl](exemplos/clientes). Para acesso de outra máquina, use HTTPS com o
[nginx de exemplo](exemplos/nginx/alado.conf). Tudo em [docs/api.md](docs/api.md).

## Log

O core escreve no `UE4SS.log` e em `Mods/AladoCore/logs/`, **um arquivo por módulo e por dia**, apaga os velhos, junta linhas
repetidas e esconde senhas. Para dados que um programa vai ler depois (compras, mortes, punições) há os **registros**, em JSON.
Veja [docs/log.md](docs/log.md).

## Compilar

Precisa de Docker e do `alado-ue4ss` clonado ao lado deste repositório (é dele a API do Unreal e o compilador):

```bash
git clone https://github.com/grolandao/alado-ue4ss
git clone https://github.com/grolandao/alado-core
cd alado-core
scripts/compilar.sh                              # saida/AladoCore/
scripts/compilar-modulo.sh exemplos/AladoOla     # exemplos/saida/AladoOla/
scripts/testar.sh                                # os testes que não precisam do jogo
```

## O que foi testado

| | |
|---|---|
| Configuração (a da 1.0.0 também), tempo, ligar e desligar, login, permissões, ações, eventos, pedidos repetidos, log | testes automáticos (`scripts/testar.sh`) |
| API, módulos, módulo que falha de propósito, ganchos, Lua, os 2.489 itens da tabela | num servidor Palworld 1.1.1 real, **sem jogador** (`testes/api.py`) |
| Cada parte desligada: a resposta de cada ação, os módulos de pé, sem gancho do core | no mesmo servidor, **sem jogador** (`testes/desligado.py`) |
| Os 14 módulos publicados, os mesmos arquivos feitos para a 1.0.0, ligados juntos | sem jogador, três vezes: `config.json` novo, o da 1.0.0 e tudo desligado |
| Avisos, janela, item, inventário, guilda (consulta), Pals, teleporte a pé e montado, XP, nível, atributos, taxas de XP e drop, horário, eventos, módulo e Lua | com **um jogador** conectado, na 1.0.0. **A 1.1.0 ainda não foi testada com jogador** |
| Taxa de captura | o jogo recalculou a chance na mesma proporção (metade e dobro), sem lançar esferas |
| Taxas de spawn e coleta | só o valor escrito e devolvido; o efeito no mundo **não foi medido** |
| Novidades da 1.1.0 que só aparecem com jogador: `teleporte.montado` em `"recusar"` e os tempos de `mensagem.espera` e `teleporte.*` mudados | **ainda não testadas** jogando |
| `guilda.renomear`, vários jogadores ao mesmo tempo, muitas horas no ar | **ainda não testados** |

## Licença

[MIT](LICENSE). Bibliotecas de terceiros e agradecimentos em [CREDITOS.md](CREDITOS.md).

Projeto independente, sem relação com a Pocketpair, a Epic Games ou a Valve. Palworld é marca da Pocketpair, Inc.
