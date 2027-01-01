# Changelog

Formato do [Keep a Changelog](https://keepachangelog.com/pt-BR/1.1.0/); versões no estilo
[SemVer](https://semver.org/lang/pt-BR/).

## [1.1.0] - 2026-12-31

### Novo
- **Cada parte do core liga e desliga** no `config.json`: `jogadores`, `guildas`, `pals`, `progresso`, `itens`, `mensagem`, `teleporte`, `horario` e
  `taxas` têm `"ativo"`; também `log.registros`, `log.ue4ss`, `lua.biblioteca`, `api.eventos.ativo` e as três `tabelas`.
- Ação desligada responde `acao_desligada`, com o nome da opção que a desligou. O código continua 404, o mesmo de antes.
- Em `acoes`, o nome pode ser de um grupo (`"item.*"`) ou `"*"`, e os limites de um parâmetro aceitam também `valores` e `padrao`. Limite que não
  serve gera aviso; antes era ignorado calado.
- Passaram a ser opção: `tabelas.itens`, `tabelas.pals`, `tabelas.passivas` e `tabelas.idioma`, `teleporte.montado`, `lua.eventos`, `log.ler_max_kb`,
  `api.conexao_parada`, `api.login.sessoes` e `api.eventos.espera_max`.
- `core.status` mostra as ações desligadas em `acoes_desligadas`.
- `alado/tempo.hpp`: a leitura do tempo dos arquivos JSON, para os módulos que quiserem.
- No guia de módulos: quem barra, quem muda e quem só lê um golpe; ligar e desligar cada parte; e testar junto com os outros módulos.

### Mudou
- **O tempo tem um formato só**, o mesmo dos módulos: `"espera": "2min"`, no lugar de `"espera_s": 120`. É o número colado na unidade (`s`, `min`, `h`, `d`).
  A lista dos nomes novos está em `docs/configuracao.md`. Menos de um segundo continua em `_ms`, com número.
- Evento em `eventos.desligados` não cria mais o gancho dele no jogo.
- Com `log.arquivo` desligado, `registro.gravar` e `registro.ler` respondem `acao_desligada`; antes respondiam certo, sem gravar nada.
- Uma variável de ambiente errada para `api.usuarios` não mostra mais no log o conteúdo da lista.

### Quem vem da 1.0.0
- Copie a pasta nova por cima, com o servidor parado, menos o `modulos.json` e o `config.json`. **Os dois continuam valendo como estão**, e as
  variáveis de ambiente também. O log mostra como se escreve cada opção que mudou de nome.
- Os módulos já instalados não precisam ser trocados nem recompilados: o contrato continua o 1.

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
