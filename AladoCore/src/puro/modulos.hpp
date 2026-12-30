// A lista modulos.json (cada módulo é um mod separado, na pasta dele) e a ordem de ligar: quem é usado por outro liga antes.
#pragma once

#include <map>
#include <string>
#include <vector>

#include "puro/base.hpp"

namespace alado
{
    struct EntradaDeModulo
    {
        std::string pasta; // caminho completo
        bool ativo = true, api = true;
    };
    std::vector<EntradaDeModulo> ler_modulos(const Json& j, const std::string& base, std::vector<std::string>& avisos);

    struct Ficha
    {
        std::string nome;
        std::vector<std::string> precisa, usa;
    };
    struct Ordem
    {
        std::vector<std::string> ligar;
        std::map<std::string, std::string> fora; // nome -> motivo
    };
    Ordem ordenar(const std::vector<Ficha>& fichas);
    std::vector<std::string> separar(const std::string& lista); // "a, b" -> a b
}
