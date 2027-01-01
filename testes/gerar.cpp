// Gera da lista de opções (opcoes.cpp) o config.json de fábrica e a tabela da documentação: gerar config|tabela
#include <cstdio>
#include <cstring>

#include "puro/opcoes.hpp"

using namespace alado;

static const char* USUARIOS = R"(    // Escreva a senha em texto (10 a 256 caracteres). Quando o servidor liga, o core troca por um resumo que não dá para
    // desfazer, aqui mesmo. Para mudar a senha, escreva por cima.
    // "permissoes": "item.dar" = uma ação; "jogador.*" = o grupo; "*" = tudo; "evento.chat.*" = ler eventos
    "usuarios": [
      // { "usuario": "loja", "senha": "", "permissoes": ["item.dar", "jogador.buscar", "mensagem.avisar"] },
      // { "usuario": "bot", "senha": "", "ativo": false, "permissoes": ["core.status", "jogador.*", "evento.*"] }
    ])";
static const char* ACOES = R"(  // a lista está em docs/acoes.md, e em GET /v1/acoes com os módulos que você ligou
  "acoes": {
    // "mensagem.anunciar": { "intervalo": "5s" },                        tempo mínimo entre duas chamadas de quem pede
    // "item.dar": { "limites": { "quantidade": { "max": 100 } } },       aperta ou afrouxa um parâmetro; também "min", "padrao" e "valores"
    // "jogador.renomear": { "api": false },                              existe só para os módulos e o Lua
    // "item.cobrar": { "ativa": false },                                 desligada para todos: quem pede recebe o erro acao_desligada
    // "log.*": { "api": false }                                          o grupo inteiro; o nome exato ganha do grupo
  })";

// Menos de um segundo não cabe no formato do tempo: fica o nome antigo, em milissegundos
static std::string mais_fino(const Opcao& o)
{
    if (!o.tempo || !o.antiga || o.min >= 1000 || o.min <= 0) return "";
    const std::string a = o.antiga;
    char t[160];
    std::snprintf(t, sizeof(t), ". Menos de 1 segundo: \"%s\": %.0f, em milissegundos", a.substr(a.rfind('.') + 1).c_str(), o.min);
    return t;
}

// Escreve as opções que começam com `prefixo`, na ordem da lista. Grupo = o pedaço até o próximo ponto
static void escrever(const std::string& prefixo, int fundo)
{
    const std::string e(static_cast<size_t>(fundo) * 2, ' ');
    std::vector<std::string> feitos;
    for (const auto& o : opcoes())
    {
        const std::string c = o.chave;
        if (c.rfind(prefixo, 0) != 0) continue;
        const std::string resto = c.substr(prefixo.size()), nome = resto.substr(0, resto.find('.'));
        bool ja = false;
        for (const auto& f : feitos) ja = ja || f == nome;
        if (ja) continue;
        if (!feitos.empty()) std::printf(",\n\n");
        feitos.push_back(nome);
        if (nome != resto)
        {
            std::printf("%s\"%s\": {\n", e.c_str(), nome.c_str());
            escrever(prefixo + nome + ".", fundo + 1);
            std::printf("\n%s}", e.c_str());
            continue;
        }
        const std::string l = limites(o);
        std::printf("%s// %s%s\n", e.c_str(), o.descricao, ((l.empty() ? "" : " (" + l + ")") + mais_fino(o)).c_str());
        if (c == "api.usuarios") std::printf("%s", USUARIOS);
        else if (c == "acoes") std::printf("%s", ACOES);
        else std::printf("%s\"%s\": %s", e.c_str(), nome.c_str(), o.padrao.dump().c_str());
    }
}

int main(int n, char** a)
{
    if (n > 1 && !std::strcmp(a[1], "tabela"))
    {
        std::printf("| Opção | Padrão | Aceita | O que faz | Variável de ambiente |\n|---|---|---|---|---|\n");
        for (const auto& o : opcoes())
            std::printf("| `%s` | `%s` | %s | %s | `%s` |\n", o.chave, o.padrao.dump().c_str(), limites(o).c_str(), (o.descricao + mais_fino(o)).c_str(), variavel_de_ambiente(o).c_str());
        std::printf("\nOs nomes da 1.0.0 continuam valendo, com o número de antes, no arquivo e na variável de ambiente:\n\n| Na 1.0.0 | Agora |\n|---|---|\n");
        for (const auto& o : opcoes())
            if (o.antiga) std::printf("| `%s`, `%s` | `%s` |\n", o.antiga, variavel_de_ambiente(std::string(o.antiga)).c_str(), o.chave);
        return 0;
    }
    std::printf("// config.json: tudo o que dá para ajustar no AladoCore. Aceita comentários. Lido quando o servidor liga.\n"
                "// Opção apagada daqui volta ao padrão, que é o valor abaixo. Os módulos são cadastrados no modulos.json.\n{\n");
    escrever("", 1);
    std::printf("\n}\n");
}
