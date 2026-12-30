#include "jogo/ganchos.hpp"

#include <algorithm>
#include <map>
#include <memory>

namespace alado::ganchos
{
    using namespace ue;

    namespace
    {
        struct Ouvinte { std::string dono; int fase, ordem; Fazer f; };
        struct Alvo
        {
            std::string caminho;
            RC::Unreal::FNativeFuncPtr original = nullptr;
            std::vector<Ouvinte> ouvintes;
            uint64_t chamadas = 0, canceladas = 0;
        };
        std::map<UFunction*, std::unique_ptr<Alvo>> g;
        std::vector<std::string> g_desligados;
        Json g_ordem = Json::object();
        Log g_log;

        void despachar(UObject* objeto, RC::Unreal::FFrame& pilha, void* RESULT_DECL)
        {
            // Code() nulo: veio da rede ou de ProcessEvent, e os parâmetros já estão em Locals().
            // Senão veio de um Blueprint, com os parâmetros ainda por ler: só passamos adiante.
            const bool nossa = pilha.Code() == nullptr;
            auto i = g.find(nossa ? pilha.Node() : pilha.CurrentNativeFunction());
            if (i == g.end()) i = g.find(nossa ? pilha.CurrentNativeFunction() : pilha.Node());
            if (i == g.end())
            {
                g_log(Nivel::erro, "gancho chamado por uma função que não é nossa; ignorei a chamada");
                return;
            }
            Alvo& a = *i->second;
            if (!nossa) return a.original(objeto, pilha, RESULT_DECL);
            ++a.chamadas;
            AladoChamada c{objeto, pilha.Locals(), i->first, 0};
            size_t n = 0;
            for (; n < a.ouvintes.size() && a.ouvintes[n].fase < ALADO_DEPOIS; ++n)
            {
                a.ouvintes[n].f(&c);
                if (c.cancelada)
                {
                    ++a.canceladas;
                    return;
                }
            }
            a.original(objeto, pilha, RESULT_DECL);
            for (; n < a.ouvintes.size(); ++n) a.ouvintes[n].f(&c);
        }
    }

    void configurar(std::vector<std::string> desligados, Json ordem, Log log) { g_desligados = std::move(desligados), g_ordem = std::move(ordem), g_log = std::move(log); }

    std::string criar(const std::string& dono, const std::string& funcao, int fase, int ordem, Fazer f)
    {
        const std::string curto = funcao.substr(funcao.rfind(':') + 1);
        for (const auto& d : g_desligados)
            if (d == dono || d == dono + ":" + curto) return "desligado em config.json";
        if (fase < ALADO_SEGURANCA || fase > ALADO_DEPOIS) return "fase inválida";
        auto* fn = achar<UFunction>(para_utf16(funcao).c_str());
        if (!fn) return "o jogo não tem essa função";
        if (!fn->HasAnyFunctionFlags(RC::Unreal::EFunctionFlags::FUNC_Native)) return "a função é de Blueprint, não nativa";
        if (g_ordem.contains(dono) && g_ordem[dono].is_number_integer()) ordem = g_ordem[dono];
        auto& a = g[fn];
        if (!a)
        {
            a = std::make_unique<Alvo>();
            a->caminho = funcao;
            a->original = fn->GetFuncPtr();
            fn->SetFuncPtr(&despachar);
        }
        a->ouvintes.push_back({dono, fase, ordem, std::move(f)});
        std::stable_sort(a->ouvintes.begin(), a->ouvintes.end(), [](const Ouvinte& x, const Ouvinte& y) { return x.fase != y.fase ? x.fase < y.fase : x.ordem < y.ordem; });
        return {};
    }

    void remover_do_dono(const std::string& dono)
    {
        for (auto& [fn, a] : g)
            a->ouvintes.erase(std::remove_if(a->ouvintes.begin(), a->ouvintes.end(), [&](const Ouvinte& o) { return o.dono == dono; }), a->ouvintes.end());
    }

    void desfazer()
    {
        for (auto& [fn, a] : g)
            if (fn->GetFuncPtr() == &despachar) fn->SetFuncPtr(a->original); // só se ninguém trocou depois de nós
    }

    Json estado()
    {
        static const char* fases[] = {"", "seguranca", "permissao", "valor", "depois"};
        Json r = Json::array();
        for (const auto& [fn, a] : g)
        {
            Json o = Json::array();
            for (const auto& x : a->ouvintes) o.push_back({{"modulo", x.dono}, {"fase", fases[x.fase]}, {"ordem", x.ordem}});
            r.push_back({{"funcao", a->caminho}, {"chamadas", a->chamadas}, {"canceladas", a->canceladas}, {"quem", std::move(o)}});
        }
        return r;
    }
}
