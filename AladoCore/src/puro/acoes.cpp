#include "puro/acoes.hpp"

#include <algorithm>
#include <cmath>

namespace alado
{
    namespace
    {
        bool nome_certo(const std::string& n) // "grupo.acao": minúsculas, números e _
        {
            const size_t p = n.find('.');
            if (p == std::string::npos || p == 0 || p + 1 == n.size() || n.size() > 64 || n.find('.', p + 1) != std::string::npos) return false;
            return std::all_of(n.begin(), n.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '.'; });
        }

        size_t caracteres(const std::string& s)
        {
            return static_cast<size_t>(std::count_if(s.begin(), s.end(), [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }));
        }

        Resposta invalido(const std::string& p, const std::string& m)
        {
            Resposta r = Resposta::falha(400, "parametro_invalido", p + ": " + m);
            r.corpo["parametro"] = p;
            return r;
        }

        std::string numero(const Json& j) { return j.dump(); }
    }

    std::string Origem::texto() const
    {
        static const char* t[] = {"core", "módulo ", "Lua", "API "};
        return tipo == core || tipo == lua ? t[tipo] : t[tipo] + nome;
    }

    std::vector<std::string> Acoes::ajustes(const Json& j)
    {
        std::vector<std::string> avisos;
        ajustes_ = Json::object();
        if (!j.is_object()) return {"config.json: acoes tem de ser um objeto { }"};
        for (const auto& [nome, a] : j.items())
        {
            if (!a.is_object()) { avisos.push_back("config.json: acoes." + nome + " tem de ser um objeto { }"); continue; }
            Json bom = Json::object();
            for (const auto& [k, v] : a.items())
            {
                const bool serve = ((k == "ativa" || k == "api") && v.is_boolean()) || (k == "intervalo_ms" && v.is_number_integer() && v >= 0 && v <= 86400000) ||
                                   (k == "limites" && v.is_object());
                if (serve) bom[k] = v;
                else avisos.push_back("config.json: acoes." + nome + "." + k + " não vale; ignorei");
            }
            ajustes_[nome] = bom;
        }
        return avisos;
    }

    std::vector<std::string> Acoes::ajustes_sem_acao() const
    {
        std::vector<std::string> r;
        for (const auto& [nome, a] : ajustes_.items())
            if (!acoes_.count(nome)) r.push_back(nome);
        return r;
    }

    std::string Acoes::criar(Acao a)
    {
        if (!nome_certo(a.nome)) return "nome de ação inválido: use grupo.acao, em minúsculas";
        if (acoes_.count(a.nome)) return "a ação " + a.nome + " já é de " + acoes_[a.nome].dono;
        if (!a.parametros.is_object()) return "\"parametros\" tem de ser um objeto";
        for (auto& [p, d] : a.parametros.items())
        {
            const std::string t = d.is_object() && d.contains("tipo") && d["tipo"].is_string() ? d["tipo"].get<std::string>() : "";
            static const char* simples[] = {"texto", "inteiro", "numero", "booleano", "objeto", "lista"};
            if (std::none_of(std::begin(simples), std::end(simples), [&](const char* s) { return t == s; }) && !tipos_.count(t))
                return "parâmetro " + p + ": tipo desconhecido";
            for (const char* k : {"min", "max"})
                if (d.contains(k) && !d[k].is_number()) return "parâmetro " + p + ": " + k + " tem de ser número";
            if (d.contains("obrigatorio") && !d["obrigatorio"].is_boolean()) return "parâmetro " + p + ": obrigatorio é true ou false";
            if (d.contains("valores") && !d["valores"].is_array()) return "parâmetro " + p + ": valores é uma lista";
        }
        if (ajustes_.contains(a.nome))
        {
            const Json& j = ajustes_[a.nome];
            a.ativa = j.value("ativa", a.ativa);
            a.api = j.value("api", a.api);
            a.intervalo_ms = j.value("intervalo_ms", a.intervalo_ms);
            if (j.contains("limites"))
                for (const auto& [p, lim] : j["limites"].items())
                    if (a.parametros.contains(p) && lim.is_object())
                        for (const char* k : {"min", "max"})
                            if (lim.contains(k) && lim[k].is_number()) a.parametros[p][k] = lim[k];
        }
        acoes_[a.nome] = std::move(a);
        return {};
    }

    std::string Acoes::criar(const std::string& nome, const std::string& dono, const std::string& definicao, bool api_do_modulo,
                             std::function<Resposta(const Json&, const Origem&)> fazer)
    {
        const Json d = Json::parse(definicao.empty() ? "{}" : definicao, nullptr, false, true);
        if (!d.is_object()) return "a definição não é um objeto JSON";
        for (const char* k : {"leitura", "api"})
            if (d.contains(k) && !d[k].is_boolean()) return std::string(k) + " é true ou false";
        Acao a;
        a.nome = nome, a.dono = dono, a.fazer = std::move(fazer);
        a.descricao = d.contains("descricao") && d["descricao"].is_string() ? d["descricao"].get<std::string>() : "";
        a.parametros = d.contains("parametros") ? d["parametros"] : Json::object();
        a.leitura = d.value("leitura", false);
        a.api = d.value("api", true) && api_do_modulo;
        if (const std::string m = criar(std::move(a)); !m.empty()) return m;
        if (!api_do_modulo) acoes_[nome].api = false; // modulos.json manda mais que o config.json
        return {};
    }

    void Acoes::remover_do_dono(const std::string& dono)
    {
        for (auto i = acoes_.begin(); i != acoes_.end();) i = i->second.dono == dono ? acoes_.erase(i) : std::next(i);
    }

    const Acao* Acoes::achar(const std::string& nome) const
    {
        const auto i = acoes_.find(nome);
        return i == acoes_.end() ? nullptr : &i->second;
    }

    bool Acoes::alcanca(const Acao& a, const Origem& q) const
    {
        if (!a.ativa) return false;
        if (q.tipo == Origem::core || q.tipo == Origem::modulo) return true;
        if (q.tipo == Origem::api && !a.api) return false;
        return std::any_of(q.permissoes.begin(), q.permissoes.end(), [&](const std::string& p) { return casa(p, a.nome); });
    }

    Json Acoes::lista(const Origem& q) const
    {
        Json r = Json::array();
        for (const auto& [n, a] : acoes_)
            if (alcanca(a, q)) r.push_back({{"nome", n}, {"modulo", a.dono}, {"descricao", a.descricao}, {"leitura", a.leitura}, {"parametros", a.parametros}});
        return r;
    }

    Resposta Acoes::executar(const std::string& nome, const Json& dados, const Origem& quem, double agora)
    {
        const auto i = acoes_.find(nome);
        // Ação desligada ou fechada para a API responde como se não existisse
        if (i == acoes_.end() || !i->second.ativa || (quem.tipo == Origem::api && !i->second.api))
            return Resposta::falha(404, "acao_desconhecida", "não existe a ação " + nome.substr(0, 64));
        const Acao& a = i->second;
        if (!alcanca(a, quem)) return Resposta::falha(403, "sem_permissao", "sem permissão para " + nome);
        if (!dados.is_object()) return Resposta::falha(400, "parametro_invalido", "os dados têm de ser um objeto JSON");

        Json certos = Json::object();
        for (const auto& [p, v] : dados.items())
            if (!a.parametros.contains(p)) return invalido(p.substr(0, 64), "esta ação não tem este parâmetro");
        for (const auto& [p, d] : a.parametros.items())
        {
            if (!dados.contains(p) || dados[p].is_null())
            {
                if (d.value("obrigatorio", false)) return invalido(p, "é obrigatório");
                if (d.contains("padrao")) certos[p] = d["padrao"];
                continue;
            }
            Json v = dados[p];
            const std::string t = d["tipo"];
            if (const auto c = tipos_.find(t); c != tipos_.end())
            {
                Resposta recusa = invalido(p, "valor inválido");
                if (!c->second(v, recusa))
                {
                    recusa.corpo["parametro"] = p;
                    return recusa;
                }
            }
            else if (t == "texto")
            {
                if (!v.is_string()) return invalido(p, "tem de ser um texto");
                const size_t n = caracteres(v.get_ref<const std::string&>());
                if (d.contains("min") && n < d["min"].get<double>()) return invalido(p, "precisa de pelo menos " + numero(d["min"]) + " caracteres");
                if (n > d.value("max", 1000.0)) return invalido(p, "passa do máximo de caracteres");
            }
            else if (t == "inteiro" || t == "numero")
            {
                if (t == "inteiro" ? !v.is_number_integer() : !v.is_number()) return invalido(p, t == "inteiro" ? "tem de ser um número inteiro" : "tem de ser um número");
                const double n = v.get<double>();
                if (!std::isfinite(n) || (t == "inteiro" && std::fabs(n) > 9007199254740991.0)) return invalido(p, "número fora do que é aceito");
                if (d.contains("min") && n < d["min"].get<double>()) return invalido(p, "o mínimo é " + numero(d["min"]));
                if (d.contains("max") && n > d["max"].get<double>()) return invalido(p, "o máximo é " + numero(d["max"]));
            }
            else if (t == "booleano" ? !v.is_boolean() : t == "objeto" ? !v.is_object() : !v.is_array())
                return invalido(p, "tem de ser " + std::string(t == "booleano" ? "true ou false" : t == "objeto" ? "um objeto" : "uma lista"));
            if (d.contains("valores") && std::find(d["valores"].begin(), d["valores"].end(), v) == d["valores"].end())
                return invalido(p, "aceita só " + d["valores"].dump());
            certos[p] = std::move(v);
        }

        const std::string uso = nome + "|" + quem.texto();
        if (a.intervalo_ms > 0)
            if (const auto u = ultimo_uso_.find(uso); u != ultimo_uso_.end() && agora - u->second < a.intervalo_ms)
            {
                Resposta r = Resposta::falha(429, "espere", "esta ação tem intervalo entre usos");
                r.corpo["espere_ms"] = static_cast<int>(a.intervalo_ms - (agora - u->second));
                return r;
            }
        try
        {
            Resposta r = a.fazer(certos, quem);
            if (a.intervalo_ms > 0 && r.ok()) ultimo_uso_[uso] = agora;
            return r;
        }
        catch (const std::exception& e)
        {
            return Resposta::falha(500, "erro_interno", e.what());
        }
    }
}
