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
| `log.arquivo` | `true` |  | gravar também em logs/, um arquivo por módulo e por dia (o UE4SS.log recebe sempre) | `ALADO_LOG_ARQUIVO` |
| `log.pasta` | `"logs"` |  | onde gravar: dentro da pasta do AladoCore, ou um caminho que começa com / | `ALADO_LOG_PASTA` |
| `log.formato` | `"texto"` | texto, json | formato das linhas em logs/ | `ALADO_LOG_FORMATO` |
| `log.dias` | `14` | 1 a 3650 | apagar os arquivos de log mais velhos que isto | `ALADO_LOG_DIAS` |
| `log.max_mb` | `50` | 1 a 10000 | tamanho máximo de cada arquivo por dia | `ALADO_LOG_MAX_MB` |
| `log.repetidas_s` | `10` | 0 a 3600 | juntar a mesma linha repetida dentro deste tempo (0 = não juntar) | `ALADO_LOG_REPETIDAS_S` |
| `log.memoria` | `500` | 0 a 10000 | quantas linhas ficam na memória para a ação log.ler | `ALADO_LOG_MEMORIA` |
| `log.esconder` | `["senha","token","password","secret"]` |  | campos que aparecem como *** no log e nos registros | `ALADO_LOG_ESCONDER` |
| `log.eventos` | `[]` |  | eventos gravados em logs/registros/, por exemplo ["chat.*", "jogador.*"] | `ALADO_LOG_EVENTOS` |
| `log.acoes` | `true` |  | escrever cada ação pedida pela API: quem pediu, o quê e o resultado (também em logs/registros/api) | `ALADO_LOG_ACOES` |
| `jogadores.intervalo_ms` | `1000` | 250 a 60000 | de quanto em quanto tempo ver quem entrou, carregou e saiu | `ALADO_JOGADORES_INTERVALO_MS` |
| `lua.ligado` | `true` |  | deixar mods Lua chamarem as ações | `ALADO_LUA_LIGADO` |
| `lua.permissoes` | `["*"]` |  | ações que o Lua pode chamar | `ALADO_LUA_PERMISSOES` |
| `eventos.guardar` | `2000` | 100 a 100000 | quantos eventos ficam na memória para a API e o Lua lerem | `ALADO_EVENTOS_GUARDAR` |
| `eventos.desligados` | `[]` |  | eventos que não devem acontecer, por exemplo ["chat.*"] | `ALADO_EVENTOS_DESLIGADOS` |
| `ganchos.desligados` | `[]` |  | ganchos a desligar: "modulo" ou "modulo:NomeDaFuncao" | `ALADO_GANCHOS_DESLIGADOS` |
| `ganchos.ordem` | `{}` |  | mudar a ordem de um módulo dentro da fase, por exemplo {"modulo": 5} | `ALADO_GANCHOS_ORDEM` |
| `itens.somente_da_tabela` | `false` |  | recusar item que não está em tabelas/itens.json, mesmo se o jogo conhecer | `ALADO_ITENS_SOMENTE_DA_TABELA` |
| `itens.bloqueados` | `[]` |  | ids de item que nenhuma ação pode dar | `ALADO_ITENS_BLOQUEADOS` |
| `mensagem.max_caracteres` | `80` | 20 a 200 | tamanho de cada pedaço do aviso privado (o jogo corta texto longo) | `ALADO_MENSAGEM_MAX_CARACTERES` |
| `mensagem.sem_emoji` | `true` |  | tirar emoji, que o cliente não mostra | `ALADO_MENSAGEM_SEM_EMOJI` |
| `mensagem.prioridade` | `2` | 1 a 2 | destaque do aviso privado: 1 normal, 2 importante | `ALADO_MENSAGEM_PRIORIDADE` |
| `mensagem.espera_s` | `120` | 0 a 600 | quanto esperar o jogador terminar de carregar para entregar o aviso | `ALADO_MENSAGEM_ESPERA_S` |
| `teleporte.espera_desmontar_ms` | `3000` | 500 a 10000 | quanto esperar o jogador descer da montaria antes de teleportar | `ALADO_TELEPORTE_ESPERA_DESMONTAR_MS` |
| `teleporte.intervalo_ms` | `10000` | 3000 a 60000 | depois de um teleporte, quanto esperar para aceitar outro do mesmo jogador; dois encavalados prendem o jogador na tela de carregamento | `ALADO_TELEPORTE_INTERVALO_MS` |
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
| `api.espera_ms` | `5000` | 500 a 60000 | quanto o cliente espera a resposta | `ALADO_API_ESPERA_MS` |
| `api.corpo_max_kb` | `64` | 1 a 4096 | tamanho máximo do pedido | `ALADO_API_CORPO_MAX_KB` |
| `api.limite_por_minuto` | `240` | 1 a 100000 | pedidos por minuto de cada usuário | `ALADO_API_LIMITE_POR_MINUTO` |
| `api.token_minutos` | `720` | 1 a 525600 | validade do token do login | `ALADO_API_TOKEN_MINUTOS` |
| `api.login.tentativas` | `5` | 1 a 100 | senhas erradas seguidas antes de bloquear | `ALADO_API_LOGIN_TENTATIVAS` |
| `api.login.bloqueio_s` | `60` | 5 a 86400 | tempo do bloqueio | `ALADO_API_LOGIN_BLOQUEIO_S` |
| `api.pedidos.guardar_dias` | `30` | 1 a 3650 | por quantos dias lembrar os ids já executados | `ALADO_API_PEDIDOS_GUARDAR_DIAS` |
| `api.usuarios` | `[]` |  | quem entra na API, com que senha e o que pode pedir | `ALADO_API_USUARIOS` |
| `acoes` | `{}` |  | ajuste de qualquer ação, do core ou de um módulo | `ALADO_ACOES` |

<!-- fim da tabela -->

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

Pelo nome da ação, seja do core ou de um módulo:

```json
{
  "acoes": {
    "item.dar": { "limites": { "quantidade": { "max": 100 } } },
    "mensagem.anunciar": { "intervalo_ms": 5000 },
    "jogador.renomear": { "api": false },
    "item.cobrar": { "ativa": false }
  }
}
```
