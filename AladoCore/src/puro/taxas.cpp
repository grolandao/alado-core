#include "puro/taxas.hpp"

#include <algorithm>
#include <cmath>

namespace alado
{
    void Taxas::pedir(const std::string& taxa, const std::string& nome, double m, double dura_s, double agora)
    {
        t_[taxa][nome] = {m, dura_s > 0 ? agora + dura_s * 1000 : 0};
    }

    bool Taxas::tirar(const std::string& taxa, const std::string& nome)
    {
        const auto i = t_.find(taxa);
        return i != t_.end() && i->second.erase(nome) > 0;
    }

    std::vector<std::string> Taxas::vencer(double agora)
    {
        std::vector<std::string> r;
        for (auto& [taxa, pedidos] : t_)
            if (std::erase_if(pedidos, [&](const auto& p) { return p.second.acaba_ms > 0 && p.second.acaba_ms <= agora; })) r.push_back(taxa);
        return r;
    }

    double Taxas::multiplicador(const std::string& taxa) const
    {
        const auto i = t_.find(taxa);
        if (i == t_.end() || i->second.empty()) return 1;
        // "maior": vale o maior aumento, e as reduções (abaixo de 1) continuam valendo
        double m = 1, aumento = 1;
        for (const auto& [nome, p] : i->second)
            if (maior_ && p.multiplicador > 1) aumento = std::max(aumento, p.multiplicador);
            else m *= p.multiplicador;
        return std::clamp(m * aumento, 0.0, maximo_);
    }

    Json Taxas::pedidos(const std::string& taxa, double agora) const
    {
        Json r = Json::array();
        if (const auto i = t_.find(taxa); i != t_.end())
            for (const auto& [nome, p] : i->second)
                r.push_back({{"quem", nome}, {"multiplicador", p.multiplicador}, {"falta_s", p.acaba_ms > 0 ? Json(std::ceil((p.acaba_ms - agora) / 1000)) : Json()}});
        return r;
    }
}
