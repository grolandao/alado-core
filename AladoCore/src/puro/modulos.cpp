#include "puro/modulos.hpp"

#include <algorithm>
#include <filesystem>
#include <sstream>

namespace alado
{
    std::vector<std::string> separar(const std::string& lista)
    {
        std::vector<std::string> r;
        std::stringstream s(lista);
        for (std::string p; std::getline(s, p, ',');)
        {
            const size_t a = p.find_first_not_of(' ');
            if (a != std::string::npos) r.push_back(p.substr(a, p.find_last_not_of(' ') - a + 1));
        }
        return r;
    }

    std::vector<EntradaDeModulo> ler_modulos(const Json& j, const std::string& base, std::vector<std::string>& avisos)
    {
        std::vector<EntradaDeModulo> r;
        if (!j.is_object() || !j.contains("modulos") || !j["modulos"].is_array())
        {
            avisos.push_back("modulos.json: falta a lista \"modulos\"");
            return r;
        }
        std::string raiz = j.contains("pasta") && j["pasta"].is_string() ? j["pasta"].get<std::string>() : "..";
        if (raiz.empty() || raiz[0] != '/') raiz = base + "/" + raiz;
        for (const auto& m : j["modulos"])
        {
            EntradaDeModulo e;
            if (m.is_string()) e.pasta = m; // atalho: só o nome da pasta
            else if (m.is_object() && m.contains("pasta") && m["pasta"].is_string())
            {
                e.pasta = m["pasta"];
                for (const auto& [k, v] : m.items())
                    if (k != "pasta" && !((k == "ativo" || k == "api") && v.is_boolean())) avisos.push_back("modulos.json: " + e.pasta + ": não entendi " + k);
                e.ativo = !m.contains("ativo") || !m["ativo"].is_boolean() || m["ativo"].get<bool>();
                e.api = !m.contains("api") || !m["api"].is_boolean() || m["api"].get<bool>();
            }
            if (e.pasta.empty())
            {
                avisos.push_back("modulos.json: há um módulo sem \"pasta\"");
                continue;
            }
            if (e.pasta[0] != '/') e.pasta = raiz + "/" + e.pasta;
            e.pasta = std::filesystem::path(e.pasta).lexically_normal().string();
            while (e.pasta.size() > 1 && e.pasta.back() == '/') e.pasta.pop_back();
            r.push_back(e);
        }
        return r;
    }

    Ordem ordenar(const std::vector<Ficha>& fichas)
    {
        Ordem o;
        std::map<std::string, const Ficha*> todos;
        for (const auto& f : fichas) todos[f.nome] = &f;
        // 1. quem precisa de algo que não existe sai; quem precisava dele sai também
        for (bool mudou = true; mudou;)
        {
            mudou = false;
            for (const auto& f : fichas)
            {
                if (!todos.count(f.nome)) continue;
                for (const auto& p : f.precisa)
                    if (!todos.count(p))
                    {
                        o.fora[f.nome] = "precisa de " + p + (o.fora.count(p) ? ", que não ligou" : ", que não está em modulos.json");
                        todos.erase(f.nome);
                        mudou = true;
                        break;
                    }
            }
        }
        // 2. liga quem já tem tudo pronto. "usa" também espera, mas não trava: num círculo, vai o primeiro da lista
        std::vector<std::string> falta;
        for (const auto& f : fichas)
            if (todos.count(f.nome)) falta.push_back(f.nome);
        const auto pronto = [&](const std::string& n) { return std::find(falta.begin(), falta.end(), n) == falta.end(); };
        while (!falta.empty())
        {
            const auto serve = [&](const std::string& n, bool com_usa) {
                const Ficha& f = *todos[n];
                return std::all_of(f.precisa.begin(), f.precisa.end(), pronto) && (!com_usa || std::all_of(f.usa.begin(), f.usa.end(), pronto));
            };
            auto i = std::find_if(falta.begin(), falta.end(), [&](const std::string& n) { return serve(n, true); });
            if (i == falta.end()) i = std::find_if(falta.begin(), falta.end(), [&](const std::string& n) { return serve(n, false); });
            if (i == falta.end())
            {
                for (const auto& n : falta) o.fora[n] = "está num círculo de dependências";
                break;
            }
            o.ligar.push_back(*i);
            falta.erase(i);
        }
        return o;
    }
}
