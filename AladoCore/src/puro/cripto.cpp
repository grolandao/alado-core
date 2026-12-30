#include "puro/cripto.hpp"

#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <stdexcept>

#include <sys/random.h>

namespace alado
{
    namespace
    {
        constexpr uint32_t K[64] = {
            0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be,
            0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa,
            0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85,
            0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3,
            0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f,
            0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

        uint32_t gira(uint32_t v, int n) { return (v >> n) | (v << (32 - n)); }

        struct Sha
        {
            uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
            uint8_t bloco[64];
            size_t cheio = 0;
            uint64_t total = 0;

            void misturar()
            {
                uint32_t w[64];
                for (int i = 0; i < 16; ++i)
                    w[i] = uint32_t(bloco[i * 4]) << 24 | uint32_t(bloco[i * 4 + 1]) << 16 | uint32_t(bloco[i * 4 + 2]) << 8 | bloco[i * 4 + 3];
                for (int i = 16; i < 64; ++i)
                    w[i] = w[i - 16] + (gira(w[i - 15], 7) ^ gira(w[i - 15], 18) ^ (w[i - 15] >> 3)) + w[i - 7] +
                           (gira(w[i - 2], 17) ^ gira(w[i - 2], 19) ^ (w[i - 2] >> 10));
                uint32_t v[8];
                std::memcpy(v, h, sizeof(v));
                for (int i = 0; i < 64; ++i)
                {
                    const uint32_t a = v[7] + (gira(v[4], 6) ^ gira(v[4], 11) ^ gira(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i];
                    const uint32_t b = (gira(v[0], 2) ^ gira(v[0], 13) ^ gira(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
                    std::memmove(v + 1, v, 7 * sizeof(uint32_t));
                    v[4] += a;
                    v[0] = a + b;
                }
                for (int i = 0; i < 8; ++i) h[i] += v[i];
                cheio = 0;
            }
            void por(const uint8_t* d, size_t n)
            {
                total += n;
                while (n)
                {
                    const size_t c = std::min(n, sizeof(bloco) - cheio);
                    std::memcpy(bloco + cheio, d, c);
                    cheio += c, d += c, n -= c;
                    if (cheio == sizeof(bloco)) misturar();
                }
            }
            Resumo fim()
            {
                const uint64_t bits = total * 8;
                const uint8_t um = 0x80, zero = 0;
                por(&um, 1);
                while (cheio != 56) por(&zero, 1);
                uint8_t t[8];
                for (int i = 0; i < 8; ++i) t[i] = static_cast<uint8_t>(bits >> (56 - 8 * i));
                por(t, 8);
                Resumo r;
                for (int i = 0; i < 32; ++i) r[i] = static_cast<uint8_t>(h[i / 4] >> (24 - 8 * (i % 4)));
                return r;
            }
        };

        // As duas metades do HMAC já com a chave: o PBKDF2 reaproveita em cada volta
        struct Hmac
        {
            Sha dentro, fora;
            explicit Hmac(const std::string& chave)
            {
                uint8_t k[64] = {};
                if (chave.size() > 64)
                {
                    const Resumo r = sha256(chave);
                    std::memcpy(k, r.data(), r.size());
                }
                else
                    std::memcpy(k, chave.data(), chave.size());
                uint8_t i[64], o[64];
                for (int n = 0; n < 64; ++n) i[n] = k[n] ^ 0x36, o[n] = k[n] ^ 0x5c;
                dentro.por(i, 64);
                fora.por(o, 64);
            }
            Resumo de(const uint8_t* d, size_t n) const
            {
                Sha a = dentro, b = fora;
                a.por(d, n);
                const Resumo r = a.fim();
                b.por(r.data(), r.size());
                return b.fim();
            }
        };
    }

    Resumo sha256(const std::string& d)
    {
        Sha s;
        s.por(reinterpret_cast<const uint8_t*>(d.data()), d.size());
        return s.fim();
    }

    Resumo hmac_sha256(const std::string& chave, const std::string& d) { return Hmac(chave).de(reinterpret_cast<const uint8_t*>(d.data()), d.size()); }

    Resumo pbkdf2_sha256(const std::string& senha, const std::string& sal, int voltas)
    {
        const Hmac h(senha);
        const std::string primeiro = sal + std::string("\0\0\0\1", 4);
        Resumo u = h.de(reinterpret_cast<const uint8_t*>(primeiro.data()), primeiro.size()), r = u;
        for (int i = 1; i < voltas; ++i)
        {
            u = h.de(u.data(), u.size());
            for (size_t n = 0; n < r.size(); ++n) r[n] ^= u[n];
        }
        return r;
    }

    std::string hex(const uint8_t* d, size_t n)
    {
        static const char* c = "0123456789abcdef";
        std::string s;
        for (size_t i = 0; i < n; ++i) s += c[d[i] >> 4], s += c[d[i] & 15];
        return s;
    }

    bool de_hex(const std::string& h, std::string& saida)
    {
        saida.clear();
        if (h.size() % 2) return false;
        const auto v = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; };
        for (size_t i = 0; i < h.size(); i += 2)
        {
            const int a = v(h[i]), b = v(h[i + 1]);
            if (a < 0 || b < 0) return false;
            saida += static_cast<char>(a << 4 | b);
        }
        return true;
    }

    bool iguais(const std::string& a, const std::string& b)
    {
        if (a.size() != b.size()) return false;
        volatile uint8_t d = 0;
        for (size_t i = 0; i < a.size(); ++i) d = d | static_cast<uint8_t>(a[i] ^ b[i]);
        return d == 0;
    }

    std::string sorteio(size_t bytes)
    {
        std::string s(bytes, '\0');
        size_t feito = 0;
        while (feito < bytes)
        {
            const ssize_t n = ::getrandom(&s[feito], bytes - feito, 0);
            if (n > 0) feito += static_cast<size_t>(n);
            else if (errno != EINTR) throw std::runtime_error("o sistema não deu números aleatórios");
        }
        return s;
    }

    std::string guardar_senha(const std::string& senha, int voltas)
    {
        const std::string sal = sorteio(16);
        return "pbkdf2-sha256$" + std::to_string(voltas) + "$" + hex(reinterpret_cast<const uint8_t*>(sal.data()), sal.size()) + "$" +
               hex(pbkdf2_sha256(senha, sal, voltas));
    }

    bool conferir_senha(const std::string& senha, const std::string& g)
    {
        const size_t a = g.find('$'), b = a == std::string::npos ? a : g.find('$', a + 1), c = b == std::string::npos ? b : g.find('$', b + 1);
        if (c == std::string::npos || g.compare(0, a, "pbkdf2-sha256") != 0) return false;
        const int voltas = std::atoi(g.substr(a + 1, b - a - 1).c_str());
        std::string sal;
        if (voltas < 1 || voltas > 10000000 || !de_hex(g.substr(b + 1, c - b - 1), sal)) return false;
        return iguais(hex(pbkdf2_sha256(senha, sal, voltas)), g.substr(c + 1));
    }
}
