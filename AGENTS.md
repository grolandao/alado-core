# AGENTS.md — alado-core

Machine-oriented context for coding agents. Human docs are in Portuguese. When this file and a source file disagree, the source file
wins: report the mismatch.

## 0. FACTS

```yaml
what: C++ mod for UE4SS (Palworld dedicated server, Linux x86_64) that loads and connects independent modules
runs_on: {alado_ue4ss: 1.0.0, palworld: 1.1.1}
installed_at: Pal/Binaries/Linux/ue4ss/Mods/AladoCore/   # loaded by UE4SS through its enabled.txt
modules_at: Pal/Binaries/Linux/ue4ss/Mods/<Module>/modulo.so   # NOT in mods.txt; listed in AladoCore/modulos.json
config: [modulos.json (module registry), config.json (every core option)]   # read once, at server start; JSON with comments
durations: '"30s", "10min", "24h", "1d 12h" (s, min, h, d); sub-second only through the old *_ms key with a number'   # alado/tempo.hpp
module_contract: AladoCore/include/alado/alado.h (C ABI, ALADO_CONTRATO=1); alado.hpp (C++ wrapper)
threading: everything runs on the game thread; HTTP threads only parse, authenticate and wait on a queue
log_tag: "[alado]"
```

## 1. HARD RULES

1. No C++ exception may cross from one `.so` to another: it aborts the server (exit 134). `alado.hpp` catches on the module side.
   Any new callback added to the contract must be caught there too.
2. No C++ type crosses the contract: only C types, UTF-8 text and JSON text. Append new fields to the END of `AladoApi`; anything else
   bumps `ALADO_CONTRATO`.
3. Field offsets are resolved by name at start (`ue::posicao`). Never hardcode one. `ue::vivo()` every pointer read from a field.
4. A missing game function must disable only the action that needs it, with a warning, never the core.
5. Never `dlclose` a module. Never delete the `Core` singleton: hooks may still be running at exit.
6. Every option lives in `AladoCore/src/puro/opcoes.cpp`. After changing it run `scripts/gerar-config.sh`; do not hand-edit
   `AladoCore/config.json` or the tables in `docs/configuracao.md`. Renaming an option: keep the old name in `Opcao::antiga`; the 1.0.0
   file and its environment variables must keep working (`testes/config-1.0.0.json`).
7. The API stays off and bound to 127.0.0.1 by default.
8. Do not test on a live server, and do not start/stop/install into a server the user did not point to.
9. Never print or commit passwords, tokens, IPs or player uids. No AI attribution in commits, PRs or docs. Commit/push only when asked.
10. Every part of the core has an on/off option (`partes()` in `puro/acoes.cpp`). A new action goes into a part. A disabled action answers
    404 `acao_desligada`, never disappears silently, and must not break the module that calls it.
11. Hooks on the same hit: block in `ALADO_PERMISSAO`; change the value in `ALADO_VALOR` with order < 1000; read-only in `ALADO_VALOR` with
    order >= 1000 or in `ALADO_DEPOIS`. A module is done only after passing together with the other modules (`docs/criar-modulo.md`).
12. "Loads" is not "works": actions on players need a connected player. Say what was not tested.

## 2. MAP

| Path | Contents |
|---|---|
| `AladoCore/src/puro/` | no Unreal: config, users, actions, events, idempotent requests, module list, log, text. Unit-tested |
| `AladoCore/include/alado/tempo.hpp` | durations as written in the JSON files; used by the core and offered to modules (optional header) |
| `AladoCore/src/jogo/ue.hpp` | Unreal reads and `Chamar` (build UFunction params by offset, ProcessEvent) |
| `AladoCore/src/jogo/{jogadores,pals,acoes_jogo,mundo,progresso,ganchos}.cpp` | players/guilds, Pals, built-in actions, live world rates and time, XP/level/status points, hook dispatcher |
| `AladoCore/src/carregador.cpp` | implements `AladoApi`, loads modules, timers |
| `AladoCore/src/api.cpp` | HTTP routes and the queue to the game thread |
| `AladoCore/src/main.cpp` | wiring, core events, Lua functions `Alado_Chamar` / `Alado_Eventos` |
| `AladoCore/tabelas/` | item / Pal / passive names: `{"id": ["pt", "en"]}` |
| `lua/alado.lua` | Lua library, ships in `AladoCore/lua/`; the core copies it to `Mods/shared/alado/` on start |
| `exemplos/`, `testes/` | samples; unit tests, API battery, deliberately broken modules |

## 3. TASKS

| Task | Do |
|---|---|
| Build | `scripts/compilar.sh` (needs `../alado-ue4ss` and Docker) |
| Unit tests | `scripts/testar.sh` |
| Factory config in sync | `scripts/gerar-config.sh --conferir` |
| Build a module | `scripts/compilar-modulo.sh <folder>` → `<parent>/saida/<name>/` |
| Test against a running test server | install with `testes/config.json`, then `python3 testes/api.py http://127.0.0.1:8213 AladoCore/tabelas/itens.json` |
| Test with every part off | install with `testes/config-desligado.json`, then `python3 testes/desligado.py http://127.0.0.1:8213` |
| Add an action | `acao(...)` in `acoes_jogo.cpp`, then refresh `docs/acoes.md` with `scripts/gerar-acoes.py` |
| Write a module | `docs/criar-modulo.md`, `exemplos/AladoOla`, `exemplos/AladoTeste` (chat commands) |

## 4. PITFALLS

- Hook dispatch: `Stack.Code() == nullptr` means network/ProcessEvent, params are in `Stack.Locals()`. Otherwise a Blueprint is calling
  and params are not parsed yet: only forward.
- `TeleportTo` on a mounted player crashed servers before: dismount, wait, then `SyncTeleport`.
- ProcessEvent does not dispatch virtually: a base `/Script/...` UFunction with FUNC_BlueprintEvent runs the (often empty) base version
  even when the Blueprint overrides it. `ue::Chamar` resolves the override by name on the object; do not bypass it.
- World rates exist in several objects with the same struct; `mundo.cpp` writes all of them. Modules must use `mundo.mudar_taxa`, never
  write a rate directly: two writers erase each other.
- `IsTeleporting()` turns true only some time after `SyncTeleport`. A second call in between leaves the client stuck on the loading
  screen until relog: always go through `ja_viajando()` / `em_viagem()`.
- `SendLog_ToClient` and `SendAlertDialog_ToClient` take an FName (max 1023 UTF-16 units, longer aborts): every distinct text stays in the game's name pool until restart. Do not send unique text in a loop.
- Raw strings: `)"` inside an action description ends `R"(...)"`.
- nlohmann/json 3.12.0 accepts comments but not trailing commas.
- Log files hold chat and IPs: keep directory permissions closed.
