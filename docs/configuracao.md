# Configuração

São dois arquivos, em `Mods/AladoCore/`:

| Arquivo | Para quê |
|---|---|
| `modulos.json` | O cadastro dos módulos: quais ligam e a pasta de cada um |
| `config.json` | Tudo o que dá para ajustar no core: log, API, usuários, permissões, ações, itens, mensagens |

Cada módulo tem ainda o `config.json` **dele**, na pasta dele.

Os arquivos são lidos **quando o servidor liga** e aceitam comentários (`//` e `/* */`). Um valor errado nunca impede o
servidor de subir: vale o padrão, e o motivo aparece no log. Toda opção também pode vir de uma variável de ambiente, que ganha
do arquivo (serve para Docker).

```
Pal/Binaries/Linux/ue4ss/Mods/
  AladoCore/
    enabled.txt         liga o core no UE4SS (os módulos NÃO usam enabled.txt nem mods.txt)
    modulos.json        o cadastro dos módulos
    config.json         todo o resto
    libs/main.so
    lua/                a biblioteca Lua, que o core copia para Mods/shared/alado/
    tabelas/            nomes de itens, Pals e passivas
    logs/               criado pelo core
    dados/              criado pelo core
  AladoOla/             um módulo, no mesmo nível do core
    modulo.so
    config.json
```

## modulos.json

```json
{
  "pasta": "..",
  "modulos": [
    "AladoOla",
    "/srv/meus-modulos/AladoXp",
    { "pasta": "AladoTeste", "ativo": false },
    { "pasta": "AladoInterno", "api": false }
  ]
}
```

`"pasta"` é onde ficam as pastas dos módulos, a partir da pasta do AladoCore (`..` é a `Mods/`), ou um caminho completo.

O core liga antes quem é usado por outro. Módulo que falta, quebrado ou feito para outro contrato fica de fora com o motivo no
log, e os outros seguem.

## config.json

<!-- tabela -->

| Opção | Padrão | Aceita | O que faz | Variável de ambiente |
|---|---|---|---|---|
| `log.nivel` | `"info"` | erro, aviso, info, detalhe | o que é escrito no log: este nível e os mais graves | `ALADO_LOG_NIVEL` |
| `log.modulos` | `{}` |  | nível próprio de um módulo, por exemplo {"xp": "detalhe"} | `ALADO_LOG_MODULOS` |
| `log.ue4ss` | `true` |  | escrever também no UE4SS.log; false = só os erros e avisos vão para lá | `ALADO_LOG_UE4SS` |
| `log.arquivo` | `true` |  | gravar em logs/, um arquivo por módulo e por dia; false desliga também os registros | `ALADO_LOG_ARQUIVO` |
| `log.registros` | `true` |  | gravar os registros em logs/registros/; false desliga também as ações registro.* | `ALADO_LOG_REGISTROS` |
| `log.pasta` | `"logs"` |  | onde gravar: dentro da pasta do AladoCore, ou um caminho que começa com / | `ALADO_LOG_PASTA` |
| `log.formato` | `"texto"` | texto, json | formato das linhas em logs/ | `ALADO_LOG_FORMATO` |
| `log.guardar` | `"14d"` | "1d" a "3650d" | apagar os arquivos de log e de registro mais velhos que isto; conta dias inteiros | `ALADO_LOG_GUARDAR` |
| `log.max_mb` | `50` | 1 a 10000 | tamanho máximo de cada arquivo por dia | `ALADO_LOG_MAX_MB` |
| `log.repetidas` | `"10s"` | "0s" a "1h" | juntar a mesma linha repetida dentro deste tempo; "0s" = não juntar | `ALADO_LOG_REPETIDAS` |
| `log.memoria` | `500` | 0 a 10000 | quantas linhas ficam na memória para a ação log.ler | `ALADO_LOG_MEMORIA` |
| `log.ler_max_kb` | `1024` | 16 a 65536 | quanto do fim do arquivo do dia a ação registro.ler olha | `ALADO_LOG_LER_MAX_KB` |
| `log.esconder` | `["senha","token","password","secret"]` |  | campos que aparecem como *** no log e nos registros | `ALADO_LOG_ESCONDER` |
| `log.eventos` | `[]` |  | eventos gravados em logs/registros/, por exemplo ["chat.*", "jogador.*"] | `ALADO_LOG_EVENTOS` |
| `log.acoes` | `true` |  | escrever cada ação pedida pela API: quem pediu, o quê e o resultado (também em logs/registros/api) | `ALADO_LOG_ACOES` |
| `jogadores.ativo` | `true` |  | ações de jogador: listar, ver, buscar, desmontar e renomear. Quase todo módulo usa jogador.ver | `ALADO_JOGADORES_ATIVO` |
| `jogadores.intervalo` | `"1s"` | "1s" a "1min" | de quanto em quanto tempo ver quem entrou, carregou e saiu. Menos de 1 segundo: "intervalo_ms": 250, em milissegundos | `ALADO_JOGADORES_INTERVALO` |
| `guildas.ativo` | `true` |  | ações guilda.* | `ALADO_GUILDAS_ATIVO` |
| `pals.ativo` | `true` |  | ações de Pals: pal.buscar, jogador.time, jogador.caixa e jogador.recolher_pal | `ALADO_PALS_ATIVO` |
| `progresso.ativo` | `true` |  | ações de XP, nível e atributos | `ALADO_PROGRESSO_ATIVO` |
| `lua.ligado` | `true` |  | deixar mods Lua chamarem as ações e lerem os eventos | `ALADO_LUA_LIGADO` |
| `lua.biblioteca` | `true` |  | pôr a biblioteca em Mods/shared/alado/ quando o servidor liga; false = você cuida dela | `ALADO_LUA_BIBLIOTECA` |
| `lua.permissoes` | `["*"]` |  | ações que o Lua pode chamar | `ALADO_LUA_PERMISSOES` |
| `lua.eventos` | `["*"]` |  | eventos que o Lua pode ler, por exemplo ["jogador.*"] | `ALADO_LUA_EVENTOS` |
| `eventos.guardar` | `2000` | 100 a 100000 | quantos eventos ficam na memória para a API e o Lua lerem | `ALADO_EVENTOS_GUARDAR` |
| `eventos.desligados` | `[]` |  | eventos que não devem acontecer, por exemplo ["chat.*"] | `ALADO_EVENTOS_DESLIGADOS` |
| `ganchos.desligados` | `[]` |  | ganchos a desligar: "modulo" ou "modulo:NomeDaFuncao" | `ALADO_GANCHOS_DESLIGADOS` |
| `ganchos.ordem` | `{}` |  | mudar a ordem de um módulo dentro da fase, por exemplo {"modulo": 5} | `ALADO_GANCHOS_ORDEM` |
| `itens.ativo` | `true` |  | ações item.* e jogador.inventario | `ALADO_ITENS_ATIVO` |
| `itens.somente_da_tabela` | `false` |  | recusar item que não está na tabela de itens, mesmo se o jogo conhecer | `ALADO_ITENS_SOMENTE_DA_TABELA` |
| `itens.bloqueados` | `[]` |  | ids de item que nenhuma ação pode dar | `ALADO_ITENS_BLOQUEADOS` |
| `tabelas.itens` | `"tabelas/itens.json"` |  | nomes dos itens: um arquivo da pasta do AladoCore, ou um caminho que começa com /; "" = sem nomes e sem item.buscar | `ALADO_TABELAS_ITENS` |
| `tabelas.pals` | `"tabelas/pals.json"` |  | nomes dos Pals; "" = sem nomes e sem pal.buscar | `ALADO_TABELAS_PALS` |
| `tabelas.passivas` | `"tabelas/passivas.json"` |  | nomes das passivas; "" = só os ids | `ALADO_TABELAS_PASSIVAS` |
| `tabelas.idioma` | `"pt"` | pt, en | idioma de "nome" nos itens e nos Pals; "nome_en" vem sempre | `ALADO_TABELAS_IDIOMA` |
| `mensagem.ativo` | `true` |  | ações mensagem.*; false deixa os módulos sem falar com os jogadores | `ALADO_MENSAGEM_ATIVO` |
| `mensagem.max_caracteres` | `80` | 20 a 200 | tamanho de cada pedaço do aviso privado (o jogo corta texto longo) | `ALADO_MENSAGEM_MAX_CARACTERES` |
| `mensagem.sem_emoji` | `true` |  | tirar emoji, que o cliente não mostra | `ALADO_MENSAGEM_SEM_EMOJI` |
| `mensagem.prioridade` | `2` | 1 a 2 | destaque do aviso privado: 1 normal, 2 importante | `ALADO_MENSAGEM_PRIORIDADE` |
| `mensagem.espera` | `"2min"` | "0s" a "10min" | quanto esperar o jogador terminar de carregar para entregar o aviso; "0s" = não esperar | `ALADO_MENSAGEM_ESPERA` |
| `teleporte.ativo` | `true` |  | ações jogador.teleportar e jogador.ponto_seguro | `ALADO_TELEPORTE_ATIVO` |
| `teleporte.montado` | `"desmontar"` | desmontar, recusar | teleporte de quem está montado: fazer descer antes, ou recusar | `ALADO_TELEPORTE_MONTADO` |
| `teleporte.espera_desmontar` | `"3s"` | "1s" a "10s" | quanto esperar o jogador descer da montaria antes de teleportar. Menos de 1 segundo: "espera_desmontar_ms": 500, em milissegundos | `ALADO_TELEPORTE_ESPERA_DESMONTAR` |
| `teleporte.intervalo` | `"10s"` | "3s" a "1min" | depois de um teleporte, quanto esperar para aceitar outro do mesmo jogador; dois encavalados prendem o jogador na tela de carregamento | `ALADO_TELEPORTE_INTERVALO` |
| `horario.ativo` | `true` |  | ações mundo.horario e mundo.mudar_horario | `ALADO_HORARIO_ATIVO` |
| `taxas.ativo` | `true` |  | ações mundo.taxas e mundo.mudar_taxa | `ALADO_TAXAS_ATIVO` |
| `taxas.juntar` | `"multiplicar"` | multiplicar, maior | dois pedidos na mesma taxa: multiplicar um pelo outro, ou valer só o maior aumento | `ALADO_TAXAS_JUNTAR` |
| `taxas.maximo` | `10` | 1 a 100 | o maior multiplicador que uma taxa pode ter, com todos os pedidos juntos | `ALADO_TAXAS_MAXIMO` |
| `api.ligada` | `false` |  | abrir a API HTTP | `ALADO_API_LIGADA` |
| `api.endereco` | `"127.0.0.1"` |  | onde escutar; 127.0.0.1 = só esta máquina | `ALADO_API_ENDERECO` |
| `api.porta` | `8213` | 1 a 65535 | porta TCP | `ALADO_API_PORTA` |
| `api.ips` | `[]` |  | só aceitar estes IPs (vazio = qualquer um que alcance o endereço) | `ALADO_API_IPS` |
| `api.atras_de_proxy` | `false` |  | usar o último IP do X-Forwarded-For; ligue só com um nginx seu na frente | `ALADO_API_ATRAS_DE_PROXY` |
| `api.threads` | `8` | 2 a 64 | quantos pedidos são atendidos ao mesmo tempo | `ALADO_API_THREADS` |
| `api.fila_max` | `200` | 1 a 10000 | quantos pedidos podem esperar a vez no jogo | `ALADO_API_FILA_MAX` |
| `api.por_quadro` | `20` | 1 a 1000 | quantos pedidos o jogo executa por quadro | `ALADO_API_POR_QUADRO` |
| `api.espera` | `"5s"` | "1s" a "1min" | quanto o cliente espera a resposta. Menos de 1 segundo: "espera_ms": 500, em milissegundos | `ALADO_API_ESPERA` |
| `api.conexao_parada` | `"5s"` | "1s" a "1min" | fechar a conexão que fica este tempo sem mandar nem receber nada | `ALADO_API_CONEXAO_PARADA` |
| `api.corpo_max_kb` | `64` | 1 a 4096 | tamanho máximo do pedido | `ALADO_API_CORPO_MAX_KB` |
| `api.limite_por_minuto` | `240` | 1 a 100000 | pedidos por minuto de cada usuário | `ALADO_API_LIMITE_POR_MINUTO` |
| `api.eventos.ativo` | `true` |  | a rota GET /v1/eventos | `ALADO_API_EVENTOS_ATIVO` |
| `api.eventos.espera_max` | `"30s"` | "0s" a "1min" | o máximo do espera_s que o cliente pede nessa rota | `ALADO_API_EVENTOS_ESPERA_MAX` |
| `api.login.validade` | `"12h"` | "1min" a "365d" | validade do token do login | `ALADO_API_LOGIN_VALIDADE` |
| `api.login.sessoes` | `1000` | 1 a 100000 | quantos tokens valem ao mesmo tempo; passou disso, sai o que está mais perto de vencer | `ALADO_API_LOGIN_SESSOES` |
| `api.login.tentativas` | `5` | 1 a 100 | senhas erradas seguidas antes de bloquear | `ALADO_API_LOGIN_TENTATIVAS` |
| `api.login.bloqueio` | `"1min"` | "5s" a "1d" | tempo do bloqueio | `ALADO_API_LOGIN_BLOQUEIO` |
| `api.pedidos.guardar` | `"30d"` | "1d" a "3650d" | por quanto tempo lembrar os ids já executados; conta dias inteiros | `ALADO_API_PEDIDOS_GUARDAR` |
| `api.usuarios` | `[]` |  | quem entra na API, com que senha e o que pode pedir | `ALADO_API_USUARIOS` |
| `acoes` | `{}` |  | ajuste de qualquer ação, do core ou de um módulo, ou de um grupo ("item.*") | `ALADO_ACOES` |

Os nomes da 1.0.0 continuam valendo, com o número de antes, no arquivo e na variável de ambiente:

| Na 1.0.0 | Agora |
|---|---|
| `log.dias`, `ALADO_LOG_DIAS` | `log.guardar` |
| `log.repetidas_s`, `ALADO_LOG_REPETIDAS_S` | `log.repetidas` |
| `jogadores.intervalo_ms`, `ALADO_JOGADORES_INTERVALO_MS` | `jogadores.intervalo` |
| `mensagem.espera_s`, `ALADO_MENSAGEM_ESPERA_S` | `mensagem.espera` |
| `teleporte.espera_desmontar_ms`, `ALADO_TELEPORTE_ESPERA_DESMONTAR_MS` | `teleporte.espera_desmontar` |
| `teleporte.intervalo_ms`, `ALADO_TELEPORTE_INTERVALO_MS` | `teleporte.intervalo` |
| `api.espera_ms`, `ALADO_API_ESPERA_MS` | `api.espera` |
| `api.token_minutos`, `ALADO_API_TOKEN_MINUTOS` | `api.login.validade` |
| `api.login.bloqueio_s`, `ALADO_API_LOGIN_BLOQUEIO_S` | `api.login.bloqueio` |
| `api.pedidos.guardar_dias`, `ALADO_API_PEDIDOS_GUARDAR_DIAS` | `api.pedidos.guardar` |

<!-- fim da tabela -->

### Tempo

Número colado na unidade, e só estas: `s`, `min`, `h` e `d`. `"30s"`, `"10min"`, `"24h"`, `"7d"`, juntando com espaço `"1d 12h"`. `"0s"` é zero. Outra
grafia fica no padrão, e o aviso no log diz o certo: `"mensagem.espera": "2 minutos" se escreve "2min"`.

**Menos de um segundo** não cabe nesse formato: use o nome com `_ms` e um número, `"intervalo_ms": 250`. Existe em `jogadores`,
`teleporte.espera_desmontar`, `api.espera` e no `intervalo` das ações.

**O `config.json` da 1.0.0 continua valendo como está.** Ao ligar, uma linha no log mostra cada opção antiga já no formato novo, para trocar
quando quiser. Com as duas escritas, vale a nova, com aviso.

### Ligar e desligar

Cada parte do core tem a sua opção. Desligada, as ações dela respondem 404 `acao_desligada` para módulos, Lua e API, com o nome da opção na
mensagem, e o resto segue. Quem está desligado aparece em `acoes_desligadas`, na ação `core.status`.

| Opção | O que sai |
|---|---|
| `jogadores.ativo` | `jogador.listar`, `ver`, `buscar`, `desmontar`, `renomear`. **Quase todo módulo usa `jogador.ver`** |
| `guildas.ativo` | `guilda.*` |
| `pals.ativo` | `pal.buscar`, `jogador.time`, `jogador.caixa`, `jogador.recolher_pal` |
| `progresso.ativo` | `jogador.atributos`, `mudar_atributos`, `redistribuir`, `dar_xp`, `mudar_nivel` |
| `itens.ativo` | `item.*` e `jogador.inventario` |
| `tabelas.itens`, `tabelas.pals`, `tabelas.passivas` | com `""`, os nomes; e `item.buscar` ou `pal.buscar` |
| `mensagem.ativo` | `mensagem.*`: nenhum módulo fala com os jogadores |
| `teleporte.ativo` | `jogador.teleportar`, `jogador.ponto_seguro` |
| `horario.ativo`, `taxas.ativo` | `mundo.horario` e `mudar_horario`; `mundo.taxas` e `mudar_taxa` |
| `log.arquivo`, `log.registros` | os arquivos de log; os registros e `registro.*` ([log.md](log.md#desligar)) |
| `eventos.desligados` | os eventos da lista. Sem `chat.mensagem` ou `jogador.morreu`, o core nem cria o gancho deles |
| `ganchos.desligados` | os ganchos de um módulo |
| `lua.ligado`, `lua.biblioteca` | as ações e os eventos para o Lua; a cópia da biblioteca |
| `api.ligada`, `api.eventos.ativo` | a API inteira; só a rota de eventos |
| `acoes` | uma ação ou um grupo, pelo nome (abaixo) |

Antes de desligar uma parte, veja quem a usa: um módulo de kits sem `itens.ativo` liga, mas não entrega nada.

### Usuários da API

```json
{
  "api": {
    "ligada": true,
    "usuarios": [
      { "usuario": "loja", "senha": "uma senha longa", "permissoes": ["item.dar", "jogador.buscar"] }
    ]
  }
}
```

Quando o servidor liga, o core troca a senha por um resumo (PBKDF2-SHA256, não dá para desfazer) no próprio arquivo, sem mexer no
resto, e fecha o arquivo para outros usuários da máquina. Para mudar a senha, escreva a nova por cima.

Permissões: `item.dar` é uma ação, `item.*` é o grupo, `*` é tudo. Eventos usam `evento.` na frente: `evento.chat.mensagem`,
`evento.*`.

### Ajuste das ações

Pelo nome da ação, seja do core ou de um módulo, ou pelo grupo:

```json
{
  "acoes": {
    "item.dar": { "limites": { "quantidade": { "max": 100 } } },
    "mundo.mudar_taxa": { "limites": { "taxa": { "valores": ["xp", "drop"] } } },
    "item.buscar": { "limites": { "quantos": { "padrao": 50 } } },
    "mensagem.anunciar": { "intervalo": "5s" },
    "jogador.renomear": { "api": false },
    "guilda.*": { "ativa": false },
    "guilda.listar": { "ativa": true }
  }
}
```

| Ajuste | Para quê |
|---|---|
| `ativa` | `false` desliga para todos |
| `api` | `false` tira da API; módulos e Lua continuam usando |
| `intervalo` | tempo mínimo entre duas chamadas de quem pede, até `"1d"`. Menos de um segundo: `"intervalo_ms": 250` |
| `limites` | por parâmetro: `min` e `max` (número, ou tamanho do texto), `valores` (só estes) e `padrao` (quando ninguém diz) |

O nome exato ganha do grupo (`"guilda.*"`), e o grupo ganha de `"*"`, que é toda ação. A opção da parte ganha de todos: com `"itens": { "ativo": false }`,
`"item.dar": { "ativa": true }` não religa a ação.
