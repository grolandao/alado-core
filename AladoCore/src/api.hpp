// A API HTTP. Cada pedido é conferido nas threads daqui e executado na thread do jogo, que chama atender() por quadro.
#pragma once

#include <memory>
#include <string>
#include <thread>

#include "puro/acoes.hpp"
#include "puro/eventos.hpp"
#include "puro/opcoes.hpp"
#include "puro/pedidos.hpp"
#include "puro/registro.hpp"
#include "puro/usuarios.hpp"

namespace alado
{
    class Api
    {
      public:
        Api(const Config& c, Acoes& a, Eventos& e, Registro& r);
        ~Api();
        bool ligar(const std::string& pasta_dados); // false = ficou desligada; motivo no log
        void atender();                                                              // thread do jogo
        void desligar();
        std::string onde() const;                                                    // "127.0.0.1:8213" ou ""

      private:
        struct Dentro;
        std::unique_ptr<Dentro> d_;
    };
}
