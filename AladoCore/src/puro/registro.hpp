// O log do core, para ele e para os módulos. Duas coisas diferentes:
//   linha     texto para gente ler: logs/<módulo>-2026-12-30.log
//   registro  dado para programa ler: logs/registros/<tipo>-2026-12-30.jsonl (compra, morte, punição...)
// Quem chama só põe na fila; quem grava no disco é uma thread daqui, para o disco lento não travar o jogo.
#pragma once

#include <condition_variable>
#include <deque>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "puro/base.hpp"

namespace alado
{
    class Registro
    {
      public:
        struct Opcoes
        {
            std::string pasta;      // "" = não grava arquivo
            Nivel nivel = Nivel::info;
            Json niveis = Json::object(); // {"xp": "detalhe"}: nível próprio de um módulo
            bool json = false;      // linhas em JSON em vez de texto
            int dias = 14;          // apaga os arquivos mais velhos que isto
            int max_mb = 50;        // por arquivo e por dia
            int repetidas_s = 10;   // junta a mesma linha repetida neste tempo (0 = não junta)
            bool registros = true;  // false = não grava os registros
            int ler_max_kb = 1024;  // quanto do fim do arquivo ler() olha
            int memoria = 500;      // linhas guardadas para log.ler
            std::vector<std::string> esconder; // chaves cujo valor vira "***"
        };
        using Tela = std::function<void(Nivel, const std::string& linha)>; // o UE4SS.log

        ~Registro();
        std::vector<std::string> configurar(Opcoes o, Tela tela);
        void linha(Nivel n, const std::string& modulo, const std::string& texto, int64_t agora_ms);
        bool registrar(const std::string& tipo, const std::string& modulo, Json dados, int64_t agora_ms); // false = nome de tipo inválido
        void tique(int64_t agora_ms); // solta as repetidas que já esperaram
        Json ultimas(const std::string& modulo, Nivel ate, size_t quantas) const;
        // Os últimos registros de um tipo num dia ("" = hoje). Lê só o fim do arquivo
        Json ler(const std::string& tipo, const std::string& dia, size_t quantos, int64_t agora_ms) const;
        Json esconder(Json j) const;
        void esvaziar(); // espera gravar tudo
        void encerrar();

        static bool nivel_de(const std::string& nome, Nivel& n);
        static const char* nome_do(Nivel n);
        static std::string dia_de(int64_t ms);  // 2026-12-30, na hora da máquina
        static std::string hora_de(int64_t ms); // 21:04:05.123

      private:
        struct Escrita { std::string arquivo, texto; };
        struct Repetida { std::string modulo, texto; Nivel nivel; int64_t desde; int vezes; };
        void por(Nivel n, const std::string& modulo, const std::string& texto, int64_t agora_ms);
        void enfileirar(std::string arquivo, std::string texto);
        void gravar();
        void limpar() const;

        Opcoes o_;
        Tela tela_;
        std::map<std::string, Nivel> niveis_;
        std::map<std::string, Repetida> repetidas_;
        std::deque<Json> memoria_;
        mutable std::mutex m_; // linha() também é chamada pelas threads da API
        std::condition_variable tem_, vazia_;
        std::deque<Escrita> fila_;
        size_t perdidas_ = 0;
        bool gravando_ = false, fim_ = false;
        std::thread t_;
    };
}
