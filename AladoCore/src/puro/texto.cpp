#include "puro/texto.hpp"

#include <algorithm>
#include <cstdint>

namespace alado
{
    namespace
    {
        auto len(const std::string& s) -> size_t // caracteres UTF-8
        {
            size_t n = 0;
            for (unsigned char c : s)
                if ((c & 0xC0) != 0x80) ++n;
            return n;
        }

        // posição em bytes do caractere de índice i
        auto offset(const std::string& s, size_t i) -> size_t
        {
            size_t n = 0;
            for (size_t b = 0; b < s.size(); ++b)
                if ((static_cast<unsigned char>(s[b]) & 0xC0) != 0x80)
                {
                    if (n == i) return b;
                    ++n;
                }
            return s.size();
        }
    }

    auto sem_emoji(const std::string& s) -> std::string
    {
        std::string out;
        out.reserve(s.size());
        for (size_t i = 0; i < s.size();)
        {
            const unsigned char c = static_cast<unsigned char>(s[i]);
            // U+10000+ (quase todo emoji): 4 bytes F0..F4
            if (c >= 0xF0 && c <= 0xF4 && i + 3 < s.size())
            {
                i += 4;
                continue;
            }
            // U+2600–U+27BF (☀ ⚔ ✅ ✈): E2 98..9E xx
            if (c == 0xE2 && i + 2 < s.size() && static_cast<unsigned char>(s[i + 1]) >= 0x98 &&
                static_cast<unsigned char>(s[i + 1]) <= 0x9E)
            {
                i += 3;
                continue;
            }
            // U+FE0F (seletor de variação): EF B8 8F
            if (c == 0xEF && i + 2 < s.size() && static_cast<unsigned char>(s[i + 1]) == 0xB8 &&
                static_cast<unsigned char>(s[i + 2]) == 0x8F)
            {
                i += 3;
                continue;
            }
            out += s[i++];
        }
        return out;
    }

    auto quebrar(const std::string& text, size_t max) -> std::vector<std::string>
    {
        std::vector<std::string> out;
        if (max == 0) max = 80;
        size_t start = 0;
        while (start <= text.size())
        {
            size_t nl = text.find('\n', start);
            std::string line = text.substr(start, nl == std::string::npos ? std::string::npos : nl - start);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            std::string cur;
            size_t p = 0;
            while (p < line.size())
            {
                while (p < line.size() && (line[p] == ' ' || line[p] == '\t')) ++p;
                size_t q = p;
                while (q < line.size() && line[q] != ' ' && line[q] != '\t') ++q;
                if (q == p) break;
                std::string word = line.substr(p, q - p);
                p = q;
                while (len(word) > max) // palavra maior que o limite: corta
                {
                    if (!cur.empty())
                    {
                        out.push_back(cur);
                        cur.clear();
                    }
                    const size_t cut = offset(word, max);
                    out.push_back(word.substr(0, cut));
                    word = word.substr(cut);
                }
                const std::string cand = cur.empty() ? word : cur + " " + word;
                if (len(cand) > max)
                {
                    out.push_back(cur);
                    cur = word;
                }
                else
                    cur = cand;
            }
            if (!cur.empty()) out.push_back(cur);
            if (nl == std::string::npos) break;
            start = nl + 1;
        }
        return out;
    }

    std::string montar_janela(const std::string& titulo, const std::string& corpo, bool& cortado)
    {
        const auto aparar = [](std::string s) {
            while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ')) s.pop_back();
            return s.substr(std::min(s.find_first_not_of("\r\n"), s.size()));
        };
        const std::string t = aparar(titulo), c = aparar(corpo);
        const std::u16string tudo = para_utf16(t.empty() ? c : c.empty() ? t : t + "\n\n" + c);
        cortado = tudo.size() > JANELA_MAX;
        if (!cortado) return de_utf16(tudo.data(), tudo.size());
        size_t ate = JANELA_MAX - 4; // cabe "\n..."
        if (const size_t linha = tudo.rfind(u'\n', ate); linha != std::u16string::npos && linha > ate / 2) ate = linha;
        else if (tudo[ate - 1] >= 0xD800 && tudo[ate - 1] <= 0xDBFF) --ate; // não parte um caractere ao meio
        return aparar(de_utf16(tudo.data(), ate)) + "\n...";
    }

    auto para_utf16(const std::string& s) -> std::u16string
    {
        std::u16string out;
        out.reserve(s.size());
        for (size_t i = 0; i < s.size();)
        {
            uint32_t cp;
            const unsigned char c = static_cast<unsigned char>(s[i]);
            size_t n = c < 0x80 ? 1 : (c >> 5) == 0x6 ? 2 : (c >> 4) == 0xE ? 3 : (c >> 3) == 0x1E ? 4 : 1;
            if (i + n > s.size()) n = 1;
            if (n == 1) cp = c < 0x80 ? c : 0xFFFD;
            else
            {
                cp = c & (0xFF >> (n + 1));
                for (size_t k = 1; k < n; ++k) cp = (cp << 6) | (static_cast<unsigned char>(s[i + k]) & 0x3F);
            }
            i += n;
            if (cp >= 0x10000)
            {
                cp -= 0x10000;
                out += static_cast<char16_t>(0xD800 + (cp >> 10));
                out += static_cast<char16_t>(0xDC00 + (cp & 0x3FF));
            }
            else
                out += static_cast<char16_t>(cp);
        }
        return out;
    }

    std::string de_utf16(const char16_t* s, size_t n)
    {
        std::string out;
        for (size_t i = 0; i < n; ++i)
        {
            uint32_t c = s[i];
            if (c >= 0xD800 && c <= 0xDBFF && i + 1 < n && s[i + 1] >= 0xDC00 && s[i + 1] <= 0xDFFF) c = 0x10000 + ((c - 0xD800) << 10) + (s[++i] - 0xDC00);
            else if (c >= 0xD800 && c <= 0xDFFF) c = 0xFFFD; // metade solta
            if (c < 0x80) out += static_cast<char>(c);
            else
            {
                const int resto = c < 0x800 ? 1 : c < 0x10000 ? 2 : 3;
                out += static_cast<char>((resto == 1 ? 0xC0 : resto == 2 ? 0xE0 : 0xF0) | (c >> (6 * resto)));
                for (int k = resto - 1; k >= 0; --k) out += static_cast<char>(0x80 | ((c >> (6 * k)) & 0x3F));
            }
        }
        return out;
    }
}
