// Pedidos com id: o mesmo id do mesmo usuário nunca é executado duas vezes, nem depois de reiniciar o servidor.
// É o que impede a loja de entregar em dobro quando a resposta se perde no caminho.
#pragma once

#include <map>
#include <string>

#include "puro/base.hpp"

namespace alado
{
    class Pedidos
    {
      public:
        // Uma linha por pedido em dados/pedidos.jsonl. Linhas mais velhas que `dias` saem. Vazio = ok; senão o motivo.
        std::string abrir(const std::string& caminho, int dias, int64_t agora);

        // Antes de executar. true = pode seguir; false = `resposta` já diz o que houve com este id
        bool comecar(const std::string& usuario, const std::string& id, const std::string& acao, const Json& dados, int64_t agora, Resposta& resposta);
        // Depois. Falha libera o id para uma nova tentativa
        void terminar(const std::string& usuario, const std::string& id, const Resposta& r, int64_t agora);

      private:
        struct Feito { std::string marca; int64_t quando = 0; bool terminou = false; Json resposta; int codigo = 0; };
        bool anotar(const Json& linha);
        std::string caminho_;
        std::map<std::string, Feito> feitos_;
    };
}
