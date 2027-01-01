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
        double min, max;     // só para número (min == max: sem limite) e tempo (em milissegundos)
        std::vector<std::string> valores; // só para texto: os aceitos (vazio = qualquer um)
        const char* descricao;
        bool tempo = false;            // o valor é um tempo: "30s", "10min", "1d 12h"
        const char* antiga = nullptr;  // o nome até a 1.0.0, com a unidade no nome e um número: "mensagem.espera_s"
        double unidade_ms = 0;         // quanto vale 1 no nome antigo
    };

    const std::vector<Opcao>& opcoes();
    std::string limites(const Opcao& o); // o que ela aceita, para a documentação

    // api.porta -> ALADO_API_PORTA
    std::string variavel_de_ambiente(const Opcao& o);
    std::string variavel_de_ambiente(const std::string& chave);

    class Config
    {
      public:
        using Ambiente = std::function<const char*(const char*)>;

        // Lê o config.json. Arquivo ou valor errado nunca impede a partida: fica o padrão, e o
        // motivo vai para avisos().
        void carregar(const std::string& caminho, const Ambiente& ambiente);

        const Json& valor(const std::string& chave) const;
        // Só para as opções de tempo. dias() arredonda para cima
        int64_t ms(const std::string& c) const;
        int segundos(const std::string& c) const { return static_cast<int>((ms(c) + 999) / 1000); }
        int dias(const std::string& c) const { return static_cast<int>((ms(c) + 86399999) / 86400000); }
        int inteiro(const std::string& c) const { return valor(c).get<int>(); }
        bool ligado(const std::string& c) const { return valor(c).get<bool>(); }
        std::string texto(const std::string& c) const { return valor(c).get<std::string>(); }
        std::vector<std::string> lista(const std::string& c) const { return valor(c).get<std::vector<std::string>>(); }

        const std::vector<std::string>& avisos() const { return avisos_; }
        // As opções escritas com o nome da 1.0.0, já no formato de agora: "log.dias": 14 se escreve "log.guardar": "14d"
        const std::vector<std::string>& antigas() const { return antigas_; }

      private:
        std::map<std::string, Json> valores_;
        std::map<std::string, int64_t> ms_;
        std::vector<std::string> avisos_, antigas_;
    };

    // JSON com comentários (// e /* */). false + motivo quando não existe ou está quebrado.
    bool ler_json(const std::string& caminho, Json& saida, std::string& motivo);
    // Grava num arquivo ao lado e troca: uma queda no meio não deixa o arquivo pela metade. modo = permissões (0600)
    bool gravar(const std::string& caminho, const std::string& conteudo, int modo, std::string& motivo);
}
