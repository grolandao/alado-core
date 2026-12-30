// Quem pediu qual multiplicador para cada taxa do mundo, e até quando. Vários módulos podem mexer na mesma taxa: o core junta
// os pedidos e um não apaga o do outro. Sem Unreal: quem escreve no jogo é jogo/mundo.cpp.
#pragma once

#include <map>
#include <string>
#include <vector>

#include "puro/base.hpp"

namespace alado
{
    class Taxas
    {
      public:
        void configurar(bool maior, double maximo) { maior_ = maior, maximo_ = maximo; }
        // De novo com o mesmo nome troca o pedido. dura_s = 0: até tirar, ou até reiniciar
        void pedir(const std::string& taxa, const std::string& nome, double multiplicador, double dura_s, double agora_ms);
        bool tirar(const std::string& taxa, const std::string& nome);
        std::vector<std::string> vencer(double agora_ms); // tira os vencidos; devolve as taxas que mudaram
        double multiplicador(const std::string& taxa) const;
        Json pedidos(const std::string& taxa, double agora_ms) const;

      private:
        struct Pedido { double multiplicador, acaba_ms; };
        std::map<std::string, std::map<std::string, Pedido>> t_;
        bool maior_ = false;
        double maximo_ = 10;
    };
}
