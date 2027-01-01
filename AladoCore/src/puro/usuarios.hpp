// Quem pode usar a API: usuário e senha viram um token (Bearer) com validade. Pode ser usado de várias threads.
#pragma once

#include <deque>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "puro/base.hpp"

namespace alado
{
    struct Usuario
    {
        std::string nome, senha; // senha = o resumo, nunca o texto
        std::vector<std::string> permissoes;
        bool ativo = true;
        bool pode(const std::string& o_que) const;
    };

    // Troca, no próprio arquivo, cada "senha": "texto" pelo resumo dela, e fecha o arquivo para os outros usuários da máquina.
    // O resto, comentários inclusive, fica como estava. Devolve o motivo se não conseguiu.
    std::string proteger_senhas(const std::string& caminho);

    class Usuarios
    {
      public:
        struct Limites
        {
            int token_s = 43200, tentativas = 5, bloqueio_s = 60, por_minuto = 240, sessoes = 1000;
        };

        // A lista "api.usuarios" do config.json. Devolve os avisos.
        std::vector<std::string> carregar(const Json& lista, const Limites& l);
        size_t quantos() const { return lista_.size(); }

        // agora = segundos. ip só serve para contar as tentativas.
        Resposta entrar(const std::string& nome, const std::string& senha, const std::string& ip, double agora);
        std::optional<Usuario> do_token(const std::string& token, double agora);
        bool sair(const std::string& token);
        bool dentro_do_limite(const std::string& nome, double agora); // conta um pedido

      private:
        struct Sessao { std::string usuario; double ate; };
        struct Erros { int quantos = 0; double ate = 0, ultimo = 0; };
        std::mutex m_;
        Limites l_;
        std::map<std::string, Usuario> lista_;
        std::map<std::string, Sessao> sessoes_; // pelo resumo do token: o token em si não fica na memória
        std::map<std::string, Erros> erros_;
        std::map<std::string, std::deque<double>> pedidos_;
    };
}
