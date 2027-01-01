# Ações e eventos do core

Uma ação se chama do mesmo jeito em qualquer lugar:

| De onde | Como |
|---|---|
| Módulo em C++ | `chamar("item.dar", {{"jogador", uid}, {"item", "PalSphere"}})` |
| Lua | `alado.chamar("item.dar", { jogador = uid, item = "PalSphere" }, function(r) ... end)` |
| API | `POST /v1/acoes/item.dar` com `{"dados": {"jogador": "...", "item": "PalSphere"}}` |

- **`jogador`** aceita o uid (32 letras e números) ou o nome exato de quem está online. Dois com o mesmo nome: responde
  `jogador_repetido`, use o uid.
- **`item`** é o id do item, sem diferenciar maiúsculas. O core confere no próprio jogo se ele existe. Ache o id com `item.buscar`.
- 👁 = só consulta: na API também aceita GET.

Cada ação, ou um grupo inteiro, pode ser desligada, escondida da API ou ter os limites mudados no [`config.json`](configuracao.md#ligar-e-desligar).
Ação desligada responde 404 `acao_desligada`, e a mensagem diz qual opção a desligou.
Os módulos trazem mais ações; a lista completa do seu servidor está em `GET /v1/acoes`.

## Ações

<!-- acoes -->

### `core`

| Ação | O que faz | Parâmetros |
|---|---|---|
| `core.status` 👁 | versão, módulos, ganchos e números do servidor |  |

### `guilda`

| Ação | O que faz | Parâmetros |
|---|---|---|
| `guilda.listar` 👁 | as guildas e os membros |  |
| `guilda.renomear` | troca o nome da guilda; o líder precisa estar online | `guilda` (texto, obrigatório)<br>`nome` (texto, obrigatório) |

### `item`

| Ação | O que faz | Parâmetros |
|---|---|---|
| `item.buscar` 👁 | procura itens pelo nome ou pelo id | `quantos` (inteiro, 1 a 200, padrão 20)<br>`texto` (texto, obrigatório) |
| `item.cobrar` | tira um item do inventário: ou tudo o que foi pedido, ou nada | `item` (item, obrigatório)<br>`jogador` (jogador, obrigatório)<br>`quantidade` (inteiro, obrigatório, 1 a 999999) |
| `item.contar` 👁 | quantos o jogador tem | `item` (item, obrigatório)<br>`jogador` (jogador, obrigatório) |
| `item.dar` | põe um item no inventário | `avisar` (booleano, padrão true)<br>`item` (item, obrigatório)<br>`jogador` (jogador, obrigatório)<br>`quantidade` (inteiro, 1 a 9999, padrão 1) |
| `item.ver` 👁 | um item: nome e tamanho da pilha | `item` (item, obrigatório) |

### `jogador`

| Ação | O que faz | Parâmetros |
|---|---|---|
| `jogador.atributos` 👁 | nível, XP, pontos livres, pontos em cada atributo e pontos de tecnologia | `jogador` (jogador, obrigatório) |
| `jogador.buscar` 👁 | acha o uid pelo nome ou por um pedaço dele; quem está fora aparece se tiver guilda | `quantos` (inteiro, 1 a 200, padrão 20)<br>`texto` (texto, obrigatório) |
| `jogador.caixa` 👁 | os Pals guardados na caixa, uma página por vez | `jogador` (jogador, obrigatório)<br>`pagina` (inteiro, 1 a 1000, padrão 1) |
| `jogador.dar_xp` | dá XP ao jogador e aos Pals do time; a quantidade é a que chega, já descontada a taxa do servidor | `jogador` (jogador, obrigatório)<br>`quantidade` (inteiro, obrigatório, 1 a 1000000000) |
| `jogador.desmontar` | tira o jogador da montaria | `jogador` (jogador, obrigatório) |
| `jogador.inventario` 👁 | o que o jogador carrega | `jogador` (jogador, obrigatório)<br>`parte` (texto, tudo ou comum ou essencial ou armas ou armadura ou comida, padrão tudo) |
| `jogador.listar` 👁 | quem está online |  |
| `jogador.mudar_atributos` | muda os pontos de atributo, os livres ou os de tecnologia; só o que for mandado | `ataque` (inteiro, -9999 a 9999)<br>`captura` (inteiro, -9999 a 9999)<br>`jogador` (jogador, obrigatório)<br>`livres` (inteiro, -9999 a 9999)<br>`modo` (texto, definir ou somar, padrão definir)<br>`peso` (inteiro, -9999 a 9999)<br>`stamina` (inteiro, -9999 a 9999)<br>`tecnologia` (inteiro, -9999 a 9999)<br>`tecnologia_antiga` (inteiro, -9999 a 9999)<br>`trabalho` (inteiro, -9999 a 9999)<br>`vida` (inteiro, -9999 a 9999) |
| `jogador.mudar_nivel` | leva o jogador a um nível. Subir dá o XP que falta; descer zera os atributos, devolve os pontos do nível novo e mantém as tecnologias liberadas | `jogador` (jogador, obrigatório)<br>`nivel` (inteiro, obrigatório, 1 a 250) |
| `jogador.ponto_seguro` | tira de dentro de parede ou de buraco: leva ao ponto seguro que o jogo escolhe, às vezes longe, como o ponto inicial | `jogador` (jogador, obrigatório) |
| `jogador.recolher_pal` | guarda o Pal que está fora da esfera | `jogador` (jogador, obrigatório) |
| `jogador.redistribuir` | devolve os pontos dos atributos para o jogador distribuir de novo; captura não entra, vem das estátuas | `jogador` (jogador, obrigatório) |
| `jogador.renomear` | troca o nome do jogador; o jogo ainda passa o filtro de palavras | `jogador` (jogador, obrigatório)<br>`nome` (texto, obrigatório) |
| `jogador.teleportar` | leva o jogador a um ponto (x, y, z em centímetros) ou até outro jogador, com a tela de carregamento do jogo | `ate` (jogador)<br>`giro` (numero, -360 a 360)<br>`jogador` (jogador, obrigatório)<br>`x` (numero, -2000000 a 2000000)<br>`y` (numero, -2000000 a 2000000)<br>`z` (numero, -200000 a 500000) |
| `jogador.time` 👁 | os Pals que o jogador leva com ele | `jogador` (jogador, obrigatório) |
| `jogador.ver` 👁 | um jogador online | `jogador` (jogador, obrigatório) |

### `log`

| Ação | O que faz | Parâmetros |
|---|---|---|
| `log.escrever` | escreve uma linha no log, no arquivo de quem escreveu | `nivel` (texto, erro ou aviso ou info ou detalhe, padrão info)<br>`nome` (texto)<br>`texto` (texto, obrigatório) |
| `log.ler` 👁 | as últimas linhas do log, da mais velha para a mais nova | `modulo` (texto)<br>`nivel` (texto, erro ou aviso ou info ou detalhe, padrão detalhe)<br>`quantos` (inteiro, 1 a 1000, padrão 100) |

### `mensagem`

| Ação | O que faz | Parâmetros |
|---|---|---|
| `mensagem.anunciar` | mensagem para todos, no meio da tela ou no chat | `onde` (texto, tela ou chat, padrão tela)<br>`texto` (texto, obrigatório) |
| `mensagem.avisar` | aviso no canto da tela, só para um jogador | `jogador` (jogador, obrigatório)<br>`texto` (texto, obrigatório) |
| `mensagem.falar` | escreve no chat como se o jogador tivesse digitado | `canal` (texto, global ou guilda ou perto, padrão global)<br>`jogador` (jogador, obrigatório)<br>`texto` (texto, obrigatório) |
| `mensagem.janela` | abre uma janela no meio da tela de um jogador, com rolagem e botão OK | `jogador` (jogador, obrigatório)<br>`texto` (texto, obrigatório)<br>`titulo` (texto) |

### `mundo`

| Ação | O que faz | Parâmetros |
|---|---|---|
| `mundo.horario` 👁 | dia e hora do jogo, e se é noite |  |
| `mundo.mudar_horario` | muda a hora do jogo | `hora` (inteiro, obrigatório, 0 a 23) |
| `mundo.mudar_taxa` | multiplica uma taxa do mundo na hora, sem reiniciar; 1 tira o pedido | `minutos` (numero, 0 a 525600, padrão 0)<br>`multiplicador` (numero, obrigatório, 0 a 100)<br>`nome` (texto)<br>`taxa` (texto, obrigatório, xp ou spawn ou drop ou coleta ou captura) |
| `mundo.taxas` 👁 | as taxas do mundo que dá para mudar ao vivo, e quem pediu cada mudança |  |

### `pal`

| Ação | O que faz | Parâmetros |
|---|---|---|
| `pal.buscar` 👁 | procura espécies de Pal pelo nome ou pelo id | `quantos` (inteiro, 1 a 200, padrão 20)<br>`texto` (texto, obrigatório) |

### `registro`

| Ação | O que faz | Parâmetros |
|---|---|---|
| `registro.gravar` | grava um dado em logs/registros/&lt;tipo>-&lt;dia>.jsonl | `dados` (objeto, obrigatório)<br>`nome` (texto)<br>`tipo` (texto, obrigatório) |
| `registro.ler` 👁 | os últimos registros de um tipo, num dia | `dia` (texto)<br>`quantos` (inteiro, 1 a 1000, padrão 100)<br>`tipo` (texto, obrigatório) |

<!-- fim das acoes -->

### Detalhes que importam

| Ação | |
|---|---|
| `item.dar` | Confere a contagem antes e depois. A resposta traz `entregue` e `faltou`: com o inventário quase cheio pode entrar só uma parte |
| `item.cobrar` | Ou tira tudo o que foi pedido, ou nada. Olha o inventário comum e o de itens essenciais, não o que está equipado |
| `jogador.teleportar` | Usa a tela de carregamento do jogo. Outro teleporte do mesmo jogador só é aceito depois de `teleporte.intervalo` (10 s): dois encavalados prendem o jogador na tela de carregamento. Montado, o jogador desce antes (ou o pedido é recusado, com `teleporte.montado`): a resposta é 202 e o fim vem no evento `jogador.teleportou` ou `jogador.teleporte_falhou` |
| `mensagem.janela` | Abre no meio da tela, com rolagem e OK. Título e texto juntos vão até 1000 caracteres; o que passar é cortado no fim de uma linha e a resposta traz `cortado: true`. O servidor não fica sabendo quando o jogador aperta OK. Use em comandos e eventos, não em algo que dispara toda hora: cada texto diferente ocupa a memória do jogo até reiniciar |
| `mensagem.avisar` | Quem ainda está carregando recebe quando terminar (até `mensagem.espera`). Texto longo vira vários avisos |
| `jogador.inventario`, `jogador.time`, `jogador.caixa` | Só para quem está online. No time, `fora: true` é o Pal que está fora da esfera |
| `mundo.mudar_taxa` | Vale na hora e volta sozinho depois de `minutos` (0 = até você tirar com `multiplicador: 1`, ou até reiniciar: nada fica gravado). Cada módulo ou usuário tem o próprio pedido; use `nome` para ter mais de um. Os pedidos se multiplicam (`taxas.juntar`) até `taxas.maximo`. `spawn` só muda os grupos que nascem depois |
| `mundo.mudar_horario` | `noite` é o que o próprio jogo responde: nos testes, verdadeiro às 23h e à meia-noite, falso das 3h às 22h |
| `jogador.dar_xp` | A quantidade é a que chega, já descontada a taxa do servidor. Com taxa alta, um pedido menor que ela passa um pouco: veja `ganhou`. Os Pals do time também ganham |
| `jogador.mudar_nivel` | Subir dá o XP que falta, com os pontos normais do jogo. **Descer zera os atributos** e devolve os pontos do nível novo; as tecnologias liberadas ficam |
| `jogador.mudar_atributos` | Só muda o que for mandado, e não confere se o total combina com o nível: isso é regra do seu módulo |
| `jogador.recolher_pal` | Confere se o Pal voltou mesmo. `recolhido: false` = não havia nenhum fora |
| `jogador.buscar` | Quem está fora aparece se tiver guilda, com o último nome que o jogo guardou |

## Eventos

| Evento | Quando | Dados |
|---|---|---|
| `core.pronto` | o core terminou de ligar | `versao` |
| `modulo.ligado`, `modulo.desligado` | um módulo ligou, ou ficou de fora | `modulo`, `versao` ou `motivo` |
| `jogador.entrou` | conectou; ainda carregando | `uid`, `nome` |
| `jogador.pronto` | terminou de carregar o mundo | `uid`, `nome` |
| `jogador.saiu` | desconectou | `uid`, `nome` |
| `jogador.morreu` | morreu | `uid`, `nome`, `posicao` |
| `jogador.teleportou` | um teleporte pedido ao core começou | `uid`, `x`, `y`, `z` |
| `jogador.teleporte_falhou` | o teleporte agendado não deu | `uid`, `motivo` |
| `jogador.nivel` | uma ação do core mudou o nível (subir jogando não avisa) | `uid`, `antes`, `agora` |
| `jogador.atributos` | uma ação do core mudou os pontos | `uid`, `antes`, `agora` |
| `mundo.taxa` | uma taxa mudou, ou o pedido venceu | `taxa`, `valor`, `multiplicador` |
| `mundo.horario` | uma ação mudou a hora | `antes`, `agora` |
| `chat.mensagem` | alguém escreveu no chat | `uid`, `nome`, `canal`, `texto` |

Para ler eventos pela API o usuário precisa da permissão com `evento.` na frente: `evento.jogador.*`.
