#include "puro/base.hpp"

namespace alado
{
    bool casa(const std::string& padrao, const std::string& nome)
    {
        if (padrao == "*" || padrao == nome) return true;
        const size_t n = padrao.size();
        return n > 2 && padrao.compare(n - 2, 2, ".*") == 0 && nome.compare(0, n - 1, padrao, 0, n - 1) == 0;
    }

    std::string minusculas(std::string s)
    {
        for (char& c : s)
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        return s;
    }
}
