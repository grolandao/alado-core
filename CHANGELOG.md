# Changelog

Formato do [Keep a Changelog](https://keepachangelog.com/pt-BR/1.1.0/); versões no estilo
[SemVer](https://semver.org/lang/pt-BR/).

## [1.0.0] - 2026-12-30

Primeira versão, para o **Palworld 1.1.1** com o `alado-ue4ss` 1.0.0.

- Módulos independentes, cada um na sua pasta em `Mods/`, cadastrados no `modulos.json`.
- Um `config.json` só, com todas as opções do core.
- Contrato em C (`alado.h`) e a versão em C++ (`alado.hpp`) para escrever módulos.
- Ações do core: `jogador.*`, `guilda.*`, `item.*`, `pal.*`, `mensagem.*`, `mundo.*`, `log.*`, `registro.*`.
- Eventos de jogador, chat e módulos.
- Um gancho por função do jogo, dividido entre os módulos em fases.
- API HTTP com login, permissões por usuário e pedidos que não se repetem. Desligada de fábrica.
- Log por módulo e por dia, registros em JSON.
- Biblioteca Lua, exemplos de módulo, clientes em PHP, Python e curl, e nginx de exemplo.
