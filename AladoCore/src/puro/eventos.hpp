// O que aconteceu no jogo, numerado. Quem é de fora pergunta "o que houve depois do número N?".
// emitir só na thread do jogo; ler de qualquer uma.
#pragma once

#include <condition_variable>
#include <deque>
#include <mutex>
#include <string>
#include <vector>

#include "puro/base.hpp"

namespace alado
{
    class Eventos
    {
      public:
        using Ouvinte = std::function<void(const std::string& nome, const Json& dados)>;
        void configurar(size_t guardar, std::vector<std::string> desligados, const std::string& partida);
        void ouvir(const std::string& dono, const std::string& padrao, Ouvinte f);
        void remover_do_dono(const std::string& dono);
        bool emitir(const std::string& nome, Json dados, int64_t quando); // false = desligado
        bool ligado(const std::string& nome) const; // false: nem vale a pena criar o gancho dele

        // Os eventos depois de `desde` que as permissões alcançam ("evento.chat.mensagem"). Se não há nenhum, espera até espera_ms.
        Json ler(uint64_t desde, size_t maximo, const std::vector<std::string>& permissoes, int espera_ms);
        uint64_t ultimo() const;
        void encerrar(); // solta quem está esperando em ler(): o servidor vai desligar

      private:
        struct Item { uint64_t n; std::string nome; Json json; };
        struct Escuta { std::string dono, padrao; Ouvinte f; };
        mutable std::mutex m_;
        std::condition_variable novo_;
        std::deque<Item> itens_;
        std::vector<Escuta> ouvintes_;
        std::vector<std::string> desligados_;
        std::string partida_;
        uint64_t n_ = 0;
        size_t guardar_ = 2000;
        int fundo_ = 0;
        bool fim_ = false;
    };
}
