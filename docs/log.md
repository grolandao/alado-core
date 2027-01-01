# Log

São duas coisas diferentes:

| | Linha | Registro |
|---|---|---|
| Quem lê | gente | programa |
| Exemplo | `21:04:05.123 AVISO   não achei a base` | `{"quando":...,"modulo":"loja","dados":{"valor":10}}` |
| Onde | `logs/<módulo>-<dia>.log` e `UE4SS.log` | `logs/registros/<tipo>-<dia>.jsonl` |

Fica tudo em `Mods/AladoCore/logs/` (mude em `log.pasta`). O arquivo `core-<dia>.log` é do core, `api-<dia>.log` da API, e cada módulo e
cada mod Lua tem o seu.

## O que o core faz por você

- põe hora, nível e módulo;
- grava em outra thread: disco lento não trava o jogo;
- junta a mesma linha repetida (`(mais 39 vezes)`), para um erro em laço não encher o disco;
- limita o tamanho por dia (`log.max_mb`) e apaga os arquivos mais velhos que `log.guardar`;
- troca por `***` o valor de campos como `senha` e `token` nos registros e nos pedidos da API (`log.esconder`). No **texto** das
  linhas isso não acontece: não escreva senha em linha;
- guarda as últimas linhas na memória, para ler pela API sem entrar na máquina.

## Escrever

**Módulo em C++**

```cpp
info("ligado");                     // também: erro, aviso, detalhe
registrar("compra", {{"uid", uid}, {"valor", 10}});
```

**Lua**

```lua
local log = require("alado").log("MeuMod")
log.aviso("arquivo não encontrado")
log.registrar("compra", { uid = uid, valor = 10 })
```

**API**: ações `log.escrever` e `registro.gravar`.

## Ler de fora

```
GET /v1/acoes/log.ler?modulo=xp&nivel=aviso&quantos=50
GET /v1/acoes/registro.ler?tipo=compra&dia=2026-12-30&quantos=100
```

`registro.ler` olha só o fim do arquivo do dia, 1 MB de fábrica (`log.ler_max_kb`).

## Ver mais, ou menos

```json
{ "log": { "nivel": "aviso", "modulos": { "xp": "detalhe" }, "eventos": ["chat.*", "jogador.*"] } }
```

Aqui o servidor inteiro mostra só avisos e erros, menos o módulo `xp`, que mostra tudo. `log.eventos` grava os eventos escolhidos como
registros: `logs/registros/chat_mensagem-<dia>.jsonl`.

## Desligar

| Quero | No `config.json` |
|---|---|
| Só erros e avisos no `UE4SS.log`, que o UE4SS não apaga sozinho | `"log": { "ue4ss": false }` |
| Sem os registros, com o log normal | `"log": { "registros": false }` |
| Nenhum arquivo em `logs/` | `"log": { "arquivo": false }` |
| Não anotar os pedidos da API | `"log": { "acoes": false }` |

Sem os registros, `registro.gravar` e `registro.ler` respondem `acao_desligada`, e o `registrar()` dos módulos em C++ não grava nem dá erro.
