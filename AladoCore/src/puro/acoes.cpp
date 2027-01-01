#include "puro/acoes.hpp"

#include <algorithm>
#include <cmath>

#include "alado/tempo.hpp"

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

        // O valor serve para o parâmetro? Motivo da recusa, ou vazio. Tipos do jogo ("jogador", "item") só conferem "valores"
        std::string recusa_de(const Json& d, const Json& v)
        {
            const std::string t = d["tipo"];
            if (t == "texto")
            {
                if (!v.is_string()) return "tem de ser um texto";
                const size_t n = caracteres(v.get_ref<const std::string&>());
                if (d.contains("min") && n < d["min"].get<double>()) return "precisa de pelo menos " + numero(d["min"]) + " caracteres";
                if (n > d.value("max", 1000.0)) return "passa do máximo de caracteres";
            }
            else if (t == "inteiro" || t == "numero")
            {
                if (t == "inteiro" ? !v.is_number_integer() : !v.is_number()) return t == "inteiro" ? "tem de ser um número inteiro" : "tem de ser um número";
                const double n = v.get<double>();
                if (!std::isfinite(n) || (t == "inteiro" && std::fabs(n) > 9007199254740991.0)) return "número fora do que é aceito";
                if (d.contains("min") && n < d["min"].get<double>()) return "o mínimo é " + numero(d["min"]);
                if (d.contains("max") && n > d["max"].get<double>()) return "o máximo é " + numero(d["max"]);
            }
            else if (t == "booleano" ? !v.is_boolean() : t == "objeto" ? !v.is_object() : t == "lista" ? !v.is_array() : false)
                return "tem de ser " + std::string(t == "booleano" ? "true ou false" : t == "objeto" ? "um objeto" : "uma lista");
            if (d.contains("valores") && std::find(d["valores"].begin(), d["valores"].end(), v) == d["valores"].end()) return "aceita só " + d["valores"].dump();
            return {};
        }
    }

    const std::vector<Parte>& partes()
    {
        static const std::vector<Parte> p = {
            {"jogadores.ativo", {"jogador.listar", "jogador.ver", "jogador.buscar", "jogador.desmontar", "jogador.renomear"}},
            {"guildas.ativo", {"guilda.*"}},
            {"pals.ativo", {"pal.*", "jogador.time", "jogador.caixa", "jogador.recolher_pal"}},
            {"progresso.ativo", {"jogador.atributos", "jogador.mudar_atributos", "jogador.redistribuir", "jogador.dar_xp", "jogador.mudar_nivel"}},
            {"itens.ativo", {"item.*", "jogador.inventario"}},
            {"mensagem.ativo", {"mensagem.*"}},
            {"teleporte.ativo", {"jogador.teleportar", "jogador.ponto_seguro"}},
            {"horario.ativo", {"mundo.horario", "mundo.mudar_horario"}},
            {"taxas.ativo", {"mundo.taxas", "mundo.mudar_taxa"}},
            {"log.arquivo", {"registro.*"}},
            {"log.registros", {"registro.*"}},
        };
        return p;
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
                if (k == "intervalo") // "5s"; ganha de "intervalo_ms", que continua para menos de um segundo
                {
                    int64_t s = 0;
                    std::string m = tempo::conferir(k, v, s);
                    if (m.empty() && s > 86400) m = "\"intervalo\" vai até \"1d\"";
                    if (m.empty()) bom["intervalo_ms"] = s * 1000;
                    else avisos.push_back("config.json: acoes." + nome + ": " + m + "; ignorei");
                    continue;
                }
                if (k == "intervalo_ms" && bom.contains(k)) { avisos.push_back("config.json: acoes." + nome + ": intervalo e intervalo_ms juntas: vale intervalo"); continue; }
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
            if (std::none_of(acoes_.begin(), acoes_.end(), [&, &n = nome](const auto& x) { return casa(n, x.first); })) r.push_back(nome);
        return r;
    }

    // O que o dono do servidor pediu para esta ação no config.json
    void Acoes::ajustar(Acao& a)
    {
        Json j = Json::object();
        for (const std::string& n : {std::string("*"), a.nome.substr(0, a.nome.find('.')) + ".*", a.nome}) // do geral para o exato
        {
            if (!ajustes_.contains(n)) continue;
            j.merge_patch(ajustes_[n]);
            if (ajustes_[n].contains("ativa")) a.motivo = "acoes." + n + ".ativa";
        }
        a.ativa = j.value("ativa", a.ativa);
        a.api = j.value("api", a.api);
        a.intervalo_ms = j.value("intervalo_ms", a.intervalo_ms);
        for (const auto& [padroes, motivo] : desligadas_)
            if (std::any_of(padroes.begin(), padroes.end(), [&](const std::string& p) { return casa(p, a.nome); })) a.ativa = false, a.motivo = motivo;
        if (!j.contains("limites")) return;
        const bool exato = ajustes_.contains(a.nome) && ajustes_[a.nome].contains("limites");
        const auto reclamar = [&](const std::string& p, const std::string& m) { avisos_.push_back("config.json: acoes." + a.nome + ".limites." + p + ": " + m); };
        const Json limites = j["limites"];
        for (const auto& [p, lim] : limites.items())
        {
            if (!a.parametros.contains(p) || !lim.is_object()) // num grupo, nem toda ação tem o parâmetro
            {
                if (exato && ajustes_[a.nome]["limites"].contains(p)) reclamar(p, lim.is_object() ? "a ação não tem este parâmetro" : "tem de ser um objeto { }");
                continue;
            }
            Json& d = a.parametros[p];
            const std::string t = d["tipo"];
            const bool servia = d.contains("padrao") && recusa_de(d, d["padrao"]).empty();
            for (const auto& [k, v] : lim.items())
            {
                if ((k == "min" || k == "max") && v.is_number() && (t == "texto" || t == "inteiro" || t == "numero")) d[k] = v;
                else if (k == "valores" && v.is_array() && !v.empty() && t != "jogador" && (!d.contains(k) || std::all_of(v.begin(), v.end(), [&](const Json& x) { return std::find(d[k].begin(), d[k].end(), x) != d[k].end(); }))) d[k] = v;
                else if (k != "padrao") reclamar(p, k + " não vale; ignorei");
            }
            if (lim.contains("padrao"))
            {
                const std::string m = tipos_.count(t) ? "não dá para escolher o padrão de um " + t : recusa_de(d, lim["padrao"]);
                if (m.empty()) { d["padrao"] = lim["padrao"]; continue; }
                reclamar(p, "padrao: " + m + "; ignorei");
            }
            if (servia && !recusa_de(d, d["padrao"]).empty())
            {
                a.sem_padrao.push_back(p);
                reclamar(p, "o padrão, " + d["padrao"].dump() + ", ficou fora do limite; diga outro em \"padrao\"");
            }
        }
    }

    size_t Acoes::quantas() const
    {
        return static_cast<size_t>(std::count_if(acoes_.begin(), acoes_.end(), [](const auto& a) { return a.second.ativa; }));
    }

    Json Acoes::desligadas() const
    {
        Json r = Json::array();
        for (const auto& [n, a] : acoes_)
            if (!a.ativa) r.push_back({{"acao", n}, {"motivo", a.motivo}});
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
        ajustar(a);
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
        if (q.tipo == Origem::core || q.tipo == Origem::modulo) return true;
        if (q.tipo == Origem::api && !a.api) return false;
        return std::any_of(q.permissoes.begin(), q.permissoes.end(), [&](const std::string& p) { return casa(p, a.nome); });
    }

    Json Acoes::lista(const Origem& q) const
    {
        Json r = Json::array();
        for (const auto& [n, a] : acoes_)
            if (a.ativa && alcanca(a, q)) r.push_back({{"nome", n}, {"modulo", a.dono}, {"descricao", a.descricao}, {"leitura", a.leitura}, {"parametros", a.parametros}});
        return r;
    }

    Resposta Acoes::executar(const std::string& nome, const Json& dados, const Origem& quem, double agora)
    {
        const auto i = acoes_.find(nome);
        // Ação fechada para a API responde como se não existisse
        if (i == acoes_.end() || (quem.tipo == Origem::api && !i->second.api))
            return Resposta::falha(404, "acao_desconhecida", "não existe a ação " + nome.substr(0, 64));
        const Acao& a = i->second;
        if (!alcanca(a, quem)) return Resposta::falha(403, "sem_permissao", "sem permissão para " + nome);
        // 404 como a que não existe: quem já trata a falta de uma ação trata esta também. O texto diz onde ligar
        if (!a.ativa) return Resposta::falha(404, "acao_desligada", "a ação " + nome + " está desligada no config.json do AladoCore (" + a.motivo + ")");
        if (!dados.is_object()) return Resposta::falha(400, "parametro_invalido", "os dados têm de ser um objeto JSON");

        Json certos = Json::object();
        for (const auto& [p, v] : dados.items())
            if (!a.parametros.contains(p)) return invalido(p.substr(0, 64), "esta ação não tem este parâmetro");
        for (const auto& [p, d] : a.parametros.items())
        {
            if (!dados.contains(p) || dados[p].is_null())
            {
                if (d.value("obrigatorio", false)) return invalido(p, "é obrigatório");
                if (std::find(a.sem_padrao.begin(), a.sem_padrao.end(), p) != a.sem_padrao.end()) return invalido(p, "diga um valor: o padrão ficou fora do limite deste servidor");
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
            if (const std::string m = recusa_de(d, v); !m.empty()) return invalido(p, m);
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
