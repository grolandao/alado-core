// tempo.hpp: o tempo como se escreve nos arquivos JSON dos módulos alado. O core usa este mesmo código no config.json dele.
//
//   #include <alado/tempo.hpp>
//   int64_t s = 0;
//   if (const std::string e = alado::tempo::conferir("espera", config["espera"], s); !e.empty()) aviso("config.json: " + e);
//
// É o número colado na unidade, da maior para a menor, com um espaço entre elas: "30s", "10min", "24h", "7d", "1d 12h".
// "0s" é zero. Outra grafia ("2 minutos", 120) não vale, e conferir() diz o valor certo quando dá para adivinhar.
#pragma once

#include <cstdint>
#include <string>
#include <utility>

#include <nlohmann/json.hpp>

namespace alado::tempo
{
    inline constexpr int64_t MAXIMO = 10 * int64_t{366} * 86400; // dez anos
    inline constexpr std::pair<const char*, int64_t> UNIDADES[] = {{"d", 86400}, {"h", 3600}, {"min", 60}, {"s", 1}};

    // Como se escreve: 129600 -> "1d 12h"; 0 -> "0s"
    inline std::string escrever(int64_t segundos)
    {
        std::string r;
        for (const auto& [u, vale] : UNIDADES)
            if (const int64_t n = segundos / vale; n > 0) r += (r.empty() ? "" : " ") + std::to_string(n) + u, segundos %= vale;
        return r.empty() ? "0s" : r;
    }

    // false = outra grafia, ou passa de MAXIMO. Aí segundos fica como estava
    inline bool ler(const std::string& t, int64_t& segundos)
    {
        if (t == "0s") return segundos = 0, true;
        int64_t total = 0;
        size_t i = 0;
        for (const auto& [unidade, vale] : UNIDADES)
        {
            if (i >= t.size() || t[i] < '1' || t[i] > '9') return false;
            int64_t n = 0;
            size_t f = i;
            for (; f < t.size() && t[f] >= '0' && t[f] <= '9' && f - i < 9; ++f) n = n * 10 + (t[f] - '0');
            const size_t fim = t.find(' ', f) == std::string::npos ? t.size() : t.find(' ', f);
            if (t.compare(f, fim - f, unidade) != 0) continue;
            total += n * vale;
            if (fim == t.size()) return total <= MAXIMO ? (segundos = total, true) : false;
            i = fim + 1;
        }
        return false;
    }

    // "2 minutos", "1 dia e 12 horas", "24H" -> "2min", "1d 12h", "24h". Vazio = não deu para adivinhar
    inline std::string adivinhar(const std::string& t)
    {
        static constexpr std::pair<const char*, int64_t> NOMES[] = {
            {"s", 1}, {"seg", 1}, {"segundo", 1}, {"segundos", 1}, {"m", 60}, {"min", 60}, {"mins", 60}, {"minuto", 60}, {"minutos", 60}, {"h", 3600}, {"hs", 3600},
            {"hora", 3600}, {"horas", 3600}, {"d", 86400}, {"dia", 86400}, {"dias", 86400}, {"semana", 604800}, {"semanas", 604800}, {"mes", 2592000}, {"meses", 2592000}};
        int64_t total = 0;
        bool leu = false;
        for (size_t i = 0; i < t.size();)
        {
            if (t[i] == ' ') { ++i; continue; }
            if (leu && t.compare(i, 2, "e ") == 0) { i += 2; continue; }
            int64_t n = 0;
            const size_t a = i;
            for (; i < t.size() && t[i] >= '0' && t[i] <= '9' && i - a < 9; ++i) n = n * 10 + (t[i] - '0');
            if (i == a) return {};
            while (i < t.size() && t[i] == ' ') ++i;
            std::string u;
            for (; i < t.size() && ((t[i] | 32) >= 'a' && (t[i] | 32) <= 'z'); ++i) u += static_cast<char>(t[i] | 32);
            int64_t vale = 0;
            for (const auto& [nome, v] : NOMES)
                if (u == nome) vale = v;
            if (!vale || (total += n * vale) > MAXIMO) return {};
            leu = true;
        }
        return leu ? escrever(total) : std::string();
    }

    // Vazio = certo, e segundos tem o valor. Senão, o erro pronto para mostrar: "espera": "2 minutos" se escreve "2min"
    inline std::string conferir(const std::string& chave, const nlohmann::json& v, int64_t& segundos)
    {
        if (v.is_string() && ler(v.get_ref<const std::string&>(), segundos)) return {};
        std::string valor = v.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
        if (valor.size() > 80) valor = "...";
        const std::string escreveu = "\"" + chave + "\": " + valor;
        if (v.is_number_integer() && v.get<int64_t>() >= 0 && v.get<int64_t>() <= MAXIMO)
            return escreveu + " está sem a unidade; em segundos, se escreve \"" + escrever(v.get<int64_t>()) + "\"";
        const std::string certo = v.is_string() ? adivinhar(v.get_ref<const std::string&>()) : "";
        return escreveu + (certo.empty() ? " não serve; use, por exemplo, \"30s\", \"10min\", \"24h\", \"7d\" ou \"1d 12h\"" : " se escreve \"" + certo + "\"");
    }
}
