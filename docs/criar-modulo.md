# Criar um módulo

Um módulo é um mod em C++, com repositório e pasta próprios, que o AladoCore carrega. Ele não aparece no `mods.txt`: quem liga é o
`modulos.json` do core.

## O repositório

```
alado-ola/
  AladoOla/            o nome da pasta é o nome que vai no servidor
    src/main.cpp
    config.json        opcional; a configuração é sua
    CMakeLists.txt     só se usar a API do Unreal
  scripts/instalar.sh  uma cópia de scripts/instalar-modulo.sh do alado-core
  README.md
```

Comece copiando [`exemplos/AladoOla`](../exemplos/AladoOla). Com o `alado-core` e o `alado-ue4ss` clonados ao lado:

```bash
../alado-core/scripts/compilar-modulo.sh AladoOla          # sai em saida/AladoOla/
scripts/instalar.sh /caminho/do/PalServer saida/AladoOla
```

Depois ponha `"AladoOla"` no `modulos.json` e ligue o servidor.

## A classe

```cpp
#include <alado/alado.hpp>
using alado::Json;

struct Xp : alado::Modulo {
    void iniciar() override { /* tudo é criado aqui */ }
};
//           classe  nome  versão   precisa      usa se tiver
ALADO_MODULO(Xp,     "xp", "1.0.0", "comandos",  "janela")
```

`precisa`: sem eles o módulo não liga. `usa`: se existirem, ligam antes. Nomes separados por vírgula.

| Quero | Uso |
|---|---|
| Minha configuração | `config.value("taxa", 1.5)` (o `config.json` da pasta do módulo) |
| Minha pasta | `pasta()` |
| Log | `info`, `aviso`, `erro`, `detalhe`, `registrar` ([log.md](log.md)) |
| Criar uma ação | `acao(nome, definição, função)` |
| Chamar uma ação de qualquer um | `chamar("item.dar", {{"jogador", uid}, {"item", "PalSphere"}})` |
| Avisar que algo aconteceu | `emitir("xp.subiu", {{"uid", uid}})` |
| Ouvir | `ouvir("jogador.*", função)` |
| Repetir, ou esperar | `a_cada(ms, função)`, `depois(ms, função)`, `parar(id)` |
| Ver ou barrar uma função do jogo | `gancho(função, fase, função)` |
| Oferecer funções C a outro módulo | `publicar`, `servico` |

## Ações: a sua API de graça

```cpp
acao("xp.dar", R"({
    "descricao": "dá experiência",
    "parametros": {
        "jogador":    { "tipo": "jogador", "obrigatorio": true },
        "quantidade": { "tipo": "inteiro", "min": 1, "max": 100000, "padrao": 100 }
    }
})", [this](const Json& d) {
    if (!dar(d["jogador"], d["quantidade"])) return alado::falha(422, "recusado", "o jogo não aceitou");
    return alado::certo({{"dado", d["quantidade"]}});
});
```

Só com isso existem `POST /v1/acoes/xp.dar`, `alado.chamar("xp.dar", ...)` no Lua e `chamar("xp.dar", ...)` nos outros módulos. O core
confere os parâmetros **antes** de chamar você, cuida da permissão, do intervalo e do log.

| Tipo | Chega para você |
|---|---|
| `texto`, `inteiro`, `numero`, `booleano`, `objeto`, `lista` | o próprio, dentro de `min`/`max`/`valores` |
| `jogador` | sempre o uid de quem está online, mesmo que tenham mandado o nome |
| `item` | o id certo de um item que existe no jogo |

`"leitura": true` libera o GET e marca que a ação não muda nada. `"api": false` deixa a ação fora da API. O nome é `grupo.acao`, em
minúsculas; use o nome do seu módulo como grupo.

## Ganchos

```cpp
gancho("/Script/Pal.PalPlayerController:EnterChat_Receive", ALADO_PERMISSAO, [this](alado::Chamada& c) {
    if (c.texto("Message") != "!ola") return;
    c.cancelar();              // a função do jogo não roda, nem os ganchos seguintes
    info(c.uid() + " disse olá");
});
```

| Fase | Para quê |
|---|---|
| `ALADO_SEGURANCA` | barrar abuso |
| `ALADO_PERMISSAO` | regras: pode ou não pode |
| `ALADO_VALOR` | mudar um valor: `if (auto* v = c.parametro<int>("Damage")) *v = 0;` |
| `ALADO_DEPOIS` | reagir ao que já aconteceu |

### Quando vários módulos mexem no mesmo golpe

O core desvia cada função do jogo uma vez só e chama os módulos por fase e, dentro da fase, por ordem (o último número de `gancho()`, do
menor para o maior; de fábrica, 0). Para um não desfazer o trabalho do outro, todos seguem a mesma divisão:

| O que o seu módulo faz com o golpe | Fase | Ordem |
|---|---|---|
| **Barra**: aqui não pode, este jogador não pode | `ALADO_PERMISSAO`, com `c.cancelar()` | qualquer uma |
| **Muda o valor**: dobra, reduz, põe um teto | `ALADO_VALOR` | abaixo de 1000 |
| **Só lê ou anota**: registro, aviso, contagem | `ALADO_VALOR` com o valor já final, ou `ALADO_DEPOIS` com o golpe já dado | na `ALADO_VALOR`, de 1000 para cima |

```cpp
const char* GOLPE = "/Script/...";                                                        // a função do jogo
gancho(GOLPE, ALADO_PERMISSAO, [this](alado::Chamada& c) { if (!pode(c)) c.cancelar(); });
gancho(GOLPE, ALADO_VALOR, [this](alado::Chamada& c) { mudar(c); }, 100);
gancho(GOLPE, ALADO_VALOR, [this](alado::Chamada& c) { anotar(c); }, 1000);               // vê o valor já mudado
```

- Golpe barrado não chega às fases seguintes: quem muda ou anota não vê o que não aconteceu.
- Não mude valor na `ALADO_PERMISSAO`, nem barre na `ALADO_VALOR`: quem vem antes já terá contado o golpe.
- **Nunca faça o seu próprio desvio na memória** de uma função do jogo que outro módulo usa. Peça ao core com `gancho()`.
- Dois módulos que mudam o mesmo valor: combinem a ordem e escrevam no README de cada um. O dono do servidor pode trocar em
  `ganchos.ordem`, no `config.json` do core.
- A ação `core.status` mostra, em `ganchos`, quem está em cada função, a fase e a ordem.

Só vale para função **nativa** (`/Script/...`) chamada pela rede ou pelo motor. Quando um Blueprint chama a função direto, o core deixa
passar sem avisar. Ganchos só podem ser criados em `iniciar()`.

## Tudo liga e desliga

Quem instala o módulo decide o que ele faz, sem mexer no código:

- O módulo **e cada coisa que ele faz** têm `"ativo": true` ou `false`. Parte desligada não cria gancho nem comando.
- Tempo, distância, quantidade, lista, texto e quem pode: tudo na configuração. Nada de nome, coordenada ou id de item fixo no código.
- O que muda a jogabilidade vem desligado ou neutro de fábrica.
- Desligar uma parte não quebra as outras, nem o módulo que consulta o seu: responda com um erro claro.

Vale também para o que você usa dos outros. Uma ação pode não existir (`acao_desconhecida`: o módulo não está instalado) ou estar desligada
pelo dono do servidor (`acao_desligada`). As duas respondem **404**; confira antes de usar a resposta:

```cpp
const auto r = chamar("mundo.taxas");
if (!r.ok()) return aviso("sem as taxas: " + r.corpo.value("mensagem", r.erro())); // a mensagem diz onde ligar
```

## Arquivos JSON

Quem escreve a configuração não é programador. O mesmo padrão em todos os módulos evita erro:

- **Um arquivo por coisa** (um kit, um boost, um modo), com um `_modelo.json` que tem todas as chaves comentadas.
- **Chaves fixas**, em português, minúsculas, sem acento e com `_`. Use as mesmas dos outros módulos: `ativo`, `nome`, `descricao`, `quem`, `aviso`.
- **Valor em lista fechada**, nunca frase livre. Se o jogo já tem o valor, use o dele, igual: `"ItemAndEquipment"`. Errou? O erro mostra os que existem.
- **Item, Pal, passiva e golpe só pelo id**: `"PalSphere_Mega"`. O nome serve para procurar numa lista e nos comandos do chat. Escreveu o nome ou errou o
  id? O erro diz o id certo.
- **Tempo é o número colado na unidade**, e só `s`, `min`, `h` e `d`: `"30min"`, `"24h"`, `"7d"`, `"1d 12h"`. Um mês é `"30d"`. Quando fizer sentido, também
  `"uma_vez"` e `"sempre"`. Outra grafia (`"7 dias"`) é erro, e o erro mostra o valor pronto para copiar. No chat o comando pode aceitar mais.
  O core traz a leitura pronta, com o erro escrito, para o módulo que quiser: `#include <alado/tempo.hpp>` (desde a 1.1.0).
- **Sim e não** é `true` e `false`; número é número, sem aspas.
- **Toda chave tem padrão**, e o padrão é o mais seguro. Um arquivo errado fica de fora sem atrapalhar os outros.
- **O erro diz** o arquivo, o problema e o que fazer.

Exemplo: o [alado-kits](https://github.com/grolandao/alado-kits), desde a 1.1.0.

## Usar a API do Unreal

O contrato (`alado.hpp`) não depende do UE4SS: o módulo compila em segundos e não quebra quando o UE4SS muda. Para ler o jogo direto,
ponha um `CMakeLists.txt` como o de [`exemplos/AladoOlaUnreal`](../exemplos/AladoOlaUnreal). `objeto(uid, ALADO_CORPO)` dá o ponteiro do
jogador. As regras de quem mexe na memória do jogo estão no
[guia do alado-ue4ss](https://github.com/grolandao/alado-ue4ss/blob/main/docs/guia-de-mods.md).

## Regras

1. Tudo roda na thread do jogo. Não demore: 1 ms aqui é 1 ms para todos os jogadores.
2. Exceção de C++ é segurada e vai para o log. **Ponteiro errado derruba o servidor**: disso ninguém protege.
3. Não guarde ponteiro do jogo nem o que recebeu numa chamada. Guarde o uid e peça de novo.
4. Não crie thread que chame o core.
5. Teste num servidor separado antes do de verdade.
6. Teste **junto com os outros módulos**, não só sozinho (veja abaixo).

## Testar junto com os outros módulos

Um módulo que funciona sozinho pode quebrar outro. Ele só está pronto depois de ligar com todos os que as pessoas usam junto. Num servidor de
teste, com o `UE4SS.log` aberto, ligue três vezes:

1. só o core, os módulos de que o seu precisa e o seu;
2. o seu com a configuração de fábrica e todos os outros instalados;
3. o mesmo, com **todas as partes** do seu ligadas (`"ativo": true` em tudo).

Em cada uma, confira:

- o servidor continua de pé um minuto depois e desliga sem travar;
- cada módulo tem a linha `módulo <nome> <versão> ligado`;
- os avisos do `[alado]` no log: ação repetida (`já é de`), comando repetido, gancho que não ligou, módulo desligado;
- em `core.status`, quem está nas mesmas funções que o seu, e se a fase e a ordem são as da tabela dos golpes.

Depois desligue uma parte de que o seu módulo depende (por exemplo `"mensagem": { "ativo": false }` no `config.json` do core) e veja se ele
continua ligado e diz no log o que falta. Seu módulo mexe no mesmo golpe que outro? Teste os dois com um jogador e confira o dano final.

## AladoTeste: os comandos de teste

[`exemplos/AladoTeste`](../exemplos/AladoTeste) serve para conferir as ações jogando e de modelo para um módulo de comandos. Compile, copie
a pasta `exemplos/saida/AladoTeste` para `Mods/`, ponha `"AladoTeste"` no `modulos.json` e o seu uid em `"quem"`, no `config.json` dele.
Quem não está na lista recebe o próprio uid na tela ao digitar um comando.

| Comando | O que faz | Ação do core |
|---|---|---|
| `!ajuda` | abre uma janela com esta lista | `mensagem.janela` |
| `!tele` | teleporta 30 m à frente; montado, desce antes | `jogador.teleportar` |
| `!seguro` | leva ao ponto seguro que o jogo escolhe | `jogador.ponto_seguro` |
| `!desmontar` | **desce da montaria** | `jogador.desmontar` |
| `!recolher` | guarda o Pal que está fora | `jogador.recolher_pal` |
| `!pals` | mostra os Pals do time | `jogador.time` |
| `!nome` | troca o nome por 8 segundos e devolve | `jogador.renomear` |
| `!kit` | dá os itens de `"kit"`, no `config.json` | `item.dar` |
| `!janela` | abre uma janela longa, para testar a rolagem | `mensagem.janela` |
| `!atrib` | mostra nível, XP e pontos | `jogador.atributos` |
| `!xp` | dá 5.000 de XP | `jogador.dar_xp` |
| `!nivel` | sobe 5 níveis | `jogador.mudar_nivel` |
| `!desce` | **desce de nível**: volta ao 10 e zera os atributos (não tem a ver com a montaria) | `jogador.mudar_nivel` |
| `!pontos` | +5 em vida e +3 pontos livres | `jogador.mudar_atributos` |
| `!redist` | devolve os pontos dos atributos | `jogador.redistribuir` |
| `!taxa` | XP 2x e drop 5x por 1 minuto | `mundo.mudar_taxa` |
| `!noite`, `!dia` | 23h e 12h | `mundo.mudar_horario` |

Os comandos mudam o personagem de verdade: não deixe este módulo ligado num servidor aberto ao público.
