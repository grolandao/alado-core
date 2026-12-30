// As ações que vêm com o core: jogador.*, guilda.*, item.*, pal.*, mensagem.*, mundo.*. docs/acoes.md
#pragma once

#include <string>
#include <vector>

#include "puro/acoes.hpp"
#include "puro/eventos.hpp"
#include "puro/opcoes.hpp"

namespace alado::acoes_jogo
{
    struct Ambiente
    {
        const Config& config;
        Acoes& acoes;
        Log log;
        std::function<void(const std::string&, Json)> emitir;
        std::function<void(uint32_t ms, std::function<void()>)> depois;
    };
    // Procura as funções do jogo e cria as ações. Ação sem a função dela não é criada. Devolve os avisos.
    std::vector<std::string> iniciar(const Ambiente& a, const std::string& pasta_mod);
    void a_cada_segundo(); // avisos à espera de o jogador carregar
}
