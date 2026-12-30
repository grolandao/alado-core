/* alado.h: o contrato entre o AladoCore e os módulos.
 *
 * É C puro de propósito: módulo e core podem ter sido compilados em dias, máquinas e compiladores diferentes.
 * Para escrever um módulo em C++, use alado.hpp, que embrulha tudo isto.
 *
 * Regras:
 *   1. Tudo roda na thread do jogo. Não guarde ponteiros recebidos: valem só durante a chamada.
 *   2. Exceção de C++ NÃO pode sair do módulo: ela não atravessa de um .so para outro e derruba o servidor.
 *      alado.hpp já segura.
 *   3. Texto é UTF-8. Dado estruturado é JSON.
 *   4. O contrato só cresce no fim. Mudança que quebra aumenta ALADO_CONTRATO.
 */
#ifndef ALADO_H
#define ALADO_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ALADO_CONTRATO 1

typedef struct AladoModulo AladoModulo; /* identidade do módulo, dada pelo core */

/* O que o módulo diz de si */
typedef struct AladoFicha
{
    uint32_t contrato;   /* ALADO_CONTRATO */
    const char* nome;    /* minúsculas, sem espaço: "xp" */
    const char* versao;  /* "1.0.0" */
    const char* precisa; /* "comandos,modos": sem eles não liga. Pode ser "" */
    const char* usa;     /* "janela": se existir, liga antes. Pode ser "" */
} AladoFicha;

enum { ALADO_ERRO = 0, ALADO_AVISO = 1, ALADO_INFO = 2, ALADO_DETALHE = 3 };

/* Fases de um gancho, na ordem em que rodam. As três primeiras podem cancelar; ALADO_DEPOIS roda após a função do jogo */
enum { ALADO_SEGURANCA = 1, ALADO_PERMISSAO = 2, ALADO_VALOR = 3, ALADO_DEPOIS = 4 };

enum { ALADO_PLAYERSTATE = 0, ALADO_CONTROLE = 1, ALADO_CORPO = 2 };

typedef struct AladoChamada
{
    void* objeto;       /* UObject* em que a função foi chamada */
    void* parametros;   /* memória dos parâmetros da função */
    void* funcao;       /* UFunction* */
    int32_t cancelada;  /* ponha 1 para a função do jogo não rodar */
} AladoChamada;

typedef void (*AladoDevolver)(void* para, int32_t codigo, const char* json);
/* Uma ação: leia dados_json, chame devolver(para, codigo, json) uma vez. codigo segue o HTTP (200, 404, 409...) */
typedef void (*AladoAcaoFn)(const char* dados_json, const char* quem, AladoDevolver devolver, void* para, void* meu);
typedef void (*AladoEventoFn)(const char* nome, const char* dados_json, void* meu);
typedef void (*AladoTempoFn)(void* meu);
typedef void (*AladoGanchoFn)(AladoChamada* chamada, void* meu);

typedef struct AladoApi
{
    uint32_t contrato;
    uint32_t tamanho; /* sizeof(AladoApi) do core: confira antes de usar um campo novo */

    /* Log: uma linha para gente ler. O core põe data, módulo e nível, separa por arquivo e junta as repetidas */
    void (*log)(AladoModulo*, int32_t nivel, const char* texto);
    /* Registro: um dado para programa ler, em logs/registros/<tipo>-<dia>.jsonl. tipo = minúsculas e _. 1 = aceito */
    int32_t (*registrar)(AladoModulo*, const char* tipo, const char* dados_json);
    const char* (*config)(AladoModulo*); /* config.json da pasta do módulo ("{}" se não há) */
    const char* (*pasta)(AladoModulo*);  /* pasta do módulo, para os arquivos dele */

    /* Ações: viram função do Lua e rota da API. definicao = {"descricao","leitura","api","parametros"}. 1 = criada */
    int32_t (*acao_criar)(AladoModulo*, const char* nome, const char* definicao_json, AladoAcaoFn, void* meu);
    /* Chama a ação de qualquer um. Devolve o código; a resposta vai para `receber` (pode ser nulo) */
    int32_t (*acao_chamar)(AladoModulo*, const char* nome, const char* dados_json, AladoDevolver receber, void* para);

    /* Eventos. ouvir aceita "jogador.*" */
    int32_t (*evento_ouvir)(AladoModulo*, const char* nome, AladoEventoFn, void* meu);
    int32_t (*evento_emitir)(AladoModulo*, const char* nome, const char* dados_json);

    /* Serviços: uma tabela de funções em C que outro módulo usa direto. Nulo se não existe naquela versão */
    int32_t (*servico_publicar)(AladoModulo*, const char* nome, uint32_t versao, const void* tabela);
    const void* (*servico_achar)(AladoModulo*, const char* nome, uint32_t versao);

    /* Relógio. Devolvem um id para parar */
    int32_t (*a_cada)(AladoModulo*, uint32_t ms, AladoTempoFn, void* meu);
    int32_t (*depois)(AladoModulo*, uint32_t ms, AladoTempoFn, void* meu);
    void (*parar)(AladoModulo*, int32_t id);

    /* Ganchos. funcao = "/Script/Pal.PalPlayerController:EnterChat_Receive". ordem desempata dentro da fase (menor antes).
       Só dá para criar em alado_modulo_iniciar. 1 = ligado */
    int32_t (*gancho)(AladoModulo*, const char* funcao, int32_t fase, int32_t ordem, AladoGanchoFn, void* meu);
    /* Endereço de um parâmetro da função, pelo nome. Nulo se não existe. tamanho pode ser nulo */
    void* (*parametro)(const AladoChamada*, const char* nome, int32_t* tamanho);
    /* Parâmetro de texto (FString) em UTF-8. Devolve quantos bytes o texto tem; -1 se o parâmetro não serve */
    int32_t (*parametro_texto)(const AladoChamada*, const char* nome, char* destino, int32_t cabe);

    /* Jogadores. uid = 32 letras hexadecimais. uid_de aceita PlayerState, controle ou corpo. 1 = achou */
    int32_t (*uid_de)(void* objeto, char destino[33]);
    void* (*objeto_do_jogador)(const char* uid, int32_t qual); /* ALADO_PLAYERSTATE, ALADO_CONTROLE, ALADO_CORPO */
} AladoApi;

/* O que o módulo exporta */
#define ALADO_EXPORTAR __attribute__((visibility("default")))
typedef const AladoFicha* (*AladoFichaFn)(void);                      /* alado_modulo_ficha */
typedef int32_t (*AladoIniciarFn)(const AladoApi*, AladoModulo*);     /* alado_modulo_iniciar: 1 = ligado */

#ifdef __cplusplus
}
#endif
#endif
