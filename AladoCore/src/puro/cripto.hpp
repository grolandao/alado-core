// SHA-256, HMAC e PBKDF2 (FIPS 180-4, RFC 2104 e RFC 8018), para guardar senha e token sem depender de biblioteca.
// Conferidos com os vetores oficiais em testes/.
#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace alado
{
    using Resumo = std::array<uint8_t, 32>;

    Resumo sha256(const std::string& dados);
    Resumo hmac_sha256(const std::string& chave, const std::string& dados);
    Resumo pbkdf2_sha256(const std::string& senha, const std::string& sal, int voltas);

    std::string hex(const uint8_t* dados, size_t tamanho);
    inline std::string hex(const Resumo& r) { return hex(r.data(), r.size()); }
    bool de_hex(const std::string& h, std::string& saida);
    bool iguais(const std::string& a, const std::string& b); // tempo não depende de onde está a diferença
    std::string sorteio(size_t bytes);                       // do sistema (getrandom); lança se o sistema falhar

    std::string guardar_senha(const std::string& senha, int voltas = 100000); // "pbkdf2-sha256$voltas$sal$resumo"
    bool conferir_senha(const std::string& senha, const std::string& guardada);
}
