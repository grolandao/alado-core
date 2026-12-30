// Carrega os módulos de modulos.json e atende o contrato (alado.h). Thread do jogo.
#pragma once

#include <string>

#include "puro/acoes.hpp"
#include "puro/eventos.hpp"
#include "puro/opcoes.hpp"

namespace alado::carregador
{
    struct Ambiente
    {
        Acoes& acoes;
        Eventos& eventos;
        std::string pasta_mod;
        std::function<void(Nivel, const std::string& modulo, const std::string&)> log;
        std::function<bool(const std::string& tipo, const std::string& modulo, Json)> registrar;
    };
    void ligar(const Ambiente& a);
    void tique(double agora_ms);
    void depois(uint32_t ms, std::function<void()> f); // para o próprio core
    int64_t agora_unix_ms();
    Json estado();
}
