// O registro de ações. Core, módulos, Lua e API chamam as mesmas ações por aqui, com a mesma conferência.
// Só a thread do jogo usa.
#pragma once

#include <map>
#include <string>
#include <vector>

#include "puro/base.hpp"

namespace alado
{
    // Quem está pedindo
    struct Origem
    {
        enum Tipo { core, modulo, lua, api } tipo = core;
        std::string nome;                    // nome do módulo ou do usuário
        std::vector<std::string> permissoes; // só conta para lua e api
        std::string texto() const;
    };

    struct Acao
    {
        std::string nome, dono, descricao;
        Json parametros = Json::object(); // {"quantidade": {"tipo":"inteiro","min":1,"max":9999,"padrao":1,"obrigatorio":false}}
        bool leitura = false;             // não muda nada: a API aceita GET
        bool api = true;                  // pode ser chamada de fora
        bool ativa = true;
        int intervalo_ms = 0;             // descanso entre dois usos do mesmo pedinte
        std::function<Resposta(const Json&, const Origem&)> fazer;
    };

    class Acoes
    {
      public:
        // Tipos que dependem do jogo ("jogador", "item"): trocam o valor pelo definitivo ou preenchem a recusa e devolvem false
        void tipo(const std::string& nome, std::function<bool(Json&, Resposta&)> conversor) { tipos_[nome] = std::move(conversor); }

        // Ajustes do dono do servidor (config/config.json, em "acoes"). Vale para o que for criado depois. Devolve os avisos.
        std::vector<std::string> ajustes(const Json& j);
        // Vazio = criada; senão o motivo
        std::string criar(Acao a);
        // Cria a partir da definição em JSON que o módulo manda
        std::string criar(const std::string& nome, const std::string& dono, const std::string& definicao, bool api_do_modulo,
                          std::function<Resposta(const Json&, const Origem&)> fazer);
        void remover_do_dono(const std::string& dono);

        Resposta executar(const std::string& nome, const Json& dados, const Origem& quem, double agora_ms);
        const Acao* achar(const std::string& nome) const;
        Json lista(const Origem& quem) const; // só o que ele pode chamar
        size_t quantas() const { return acoes_.size(); }
        std::vector<std::string> ajustes_sem_acao() const; // nomes em config.json, em "acoes" que ninguém criou

      private:
        bool alcanca(const Acao& a, const Origem& quem) const;
        std::map<std::string, Acao> acoes_;
        std::map<std::string, std::function<bool(Json&, Resposta&)>> tipos_;
        Json ajustes_ = Json::object();
        std::map<std::string, double> ultimo_uso_;
    };
}
