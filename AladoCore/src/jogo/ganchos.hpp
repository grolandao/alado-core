// Um desvio só por função do jogo, com a fila de quem quer ver. Fases: segurança, permissão, valor, função do jogo, depois.
#pragma once

#include <string>
#include <vector>

#include "alado/alado.h"
#include "jogo/ue.hpp"
#include "puro/base.hpp"

namespace alado::ganchos
{
    using Fazer = std::function<void(AladoChamada*)>;
    void configurar(std::vector<std::string> desligados, Json ordem, Log log);
    // Vazio = ligado; senão o motivo
    std::string criar(const std::string& dono, const std::string& funcao, int fase, int ordem, Fazer f);
    void remover_do_dono(const std::string& dono);
    void desfazer(); // devolve as funções do jogo
    Json estado();
}
