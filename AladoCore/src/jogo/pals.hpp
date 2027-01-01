// Leitura dos Pals de quem está online: o time e a caixa.
#pragma once

#include <string>
#include <vector>

#include "jogo/ue.hpp"
#include "puro/base.hpp"

namespace alado::pals
{
    std::vector<std::string> iniciar(const std::string& nomes, const std::string& passivas, bool ingles); // arquivos das tabelas, "" = sem. Devolve o que faltou: tabelas e campos do jogo
    bool pronto();
    // Vagas do time (5) ou da caixa. false = não deu para ler
    bool time(ue::UObject* estado, Json& vagas);
    bool caixa(ue::UObject* estado, int pagina, Json& saida); // 1 = primeira
    std::string id_do_punho(ue::UObject* punho);              // vazio se não deu
    Json individuo(ue::UObject* parametro);                   // um Pal; nulo se não deu
    Json buscar(const std::string& texto, size_t quantos);    // espécies pela tabela
}
