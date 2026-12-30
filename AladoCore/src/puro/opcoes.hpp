// Configuração: a lista de opções (opcoes.cpp) é a única fonte. Dela saem o valor padrão, a conferência, o nome da
// variável de ambiente e a tabela de docs/configuracao.md.
#pragma once

#include <map>
#include <string>
#include <vector>

#include "puro/base.hpp"

namespace alado
{
    struct Opcao
    {
        const char* chave;   // no config.json: "log.nivel" = { "log": { "nivel": ... } }
        Json padrao;         // o tipo do padrão é o tipo da opção
        double min, max;     // só para número (min == max: sem limite)
        std::vector<std::string> valores; // só para texto: os aceitos (vazio = qualquer um)
        const char* descricao;
    };

    const std::vector<Opcao>& opcoes();

    // api.porta -> ALADO_API_PORTA
    std::string variavel_de_ambiente(const Opcao& o);

    class Config
    {
      public:
        using Ambiente = std::function<const char*(const char*)>;

        // Lê o config.json. Arquivo ou valor errado nunca impede a partida: fica o padrão, e o
        // motivo vai para avisos().
        void carregar(const std::string& caminho, const Ambiente& ambiente);

        const Json& valor(const std::string& chave) const;
        int inteiro(const std::string& c) const { return valor(c).get<int>(); }
        bool ligado(const std::string& c) const { return valor(c).get<bool>(); }
        std::string texto(const std::string& c) const { return valor(c).get<std::string>(); }
        std::vector<std::string> lista(const std::string& c) const { return valor(c).get<std::vector<std::string>>(); }

        const std::vector<std::string>& avisos() const { return avisos_; }

      private:
        std::map<std::string, Json> valores_;
        std::vector<std::string> avisos_;
    };

    // JSON com comentários (// e /* */). false + motivo quando não existe ou está quebrado.
    bool ler_json(const std::string& caminho, Json& saida, std::string& motivo);
    // Grava num arquivo ao lado e troca: uma queda no meio não deixa o arquivo pela metade. modo = permissões (0600)
    bool gravar(const std::string& caminho, const std::string& conteudo, int modo, std::string& motivo);
}
