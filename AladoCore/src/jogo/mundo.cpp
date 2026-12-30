// mundo.*: horário e taxas ao vivo.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <map>

#include "jogo/montador.hpp"
#include "puro/taxas.hpp"

namespace alado::acoes_jogo
{
    using namespace ue;

    namespace
    {
        const Ambiente* g = nullptr;
        double agora_ms() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

        // --- Taxas ----------------------------------------------------------------------------------------

        // Só entra aqui a taxa que o jogo lê na hora em que usa. As outras só valem na partida: PalWorldSettings.ini
        struct Taxa { const char* nome; const char16_t* campo; int32_t pos = -1; float base = -1; };
        Taxa g_taxas[] = {{"xp", u"ExpRate"}, {"spawn", u"PalSpawnNumRate"}, {"drop", u"EnemyDropItemRate"}, {"coleta", u"CollectionDropRate"}, {"captura", u"PalCaptureRate"}};
        Taxas g_pedidos;

        // O jogo guarda as opções do mundo em mais de um objeto, todos com a mesma estrutura
        struct Copia { UObject* objeto; int32_t pos; };
        std::vector<Copia> g_copias;

        Taxa* taxa(const std::string& nome)
        {
            for (Taxa& t : g_taxas) if (nome == t.nome) return &t;
            return nullptr;
        }

        // Procurar é caro (varre os objetos do jogo): uma vez na partida, e de novo só se uma cópia sumir
        bool achar_copias()
        {
            if (!g_copias.empty() && std::all_of(g_copias.begin(), g_copias.end(), [](const Copia& c) { return vivo(c.objeto); })) return true;
            g_copias.clear();
            static const struct { const char16_t* classe; const RC::CharType* nome; const char16_t* campo; } onde[] = {
                {u"/Script/Pal.PalOptionSubsystem", STR("PalOptionSubsystem"), u"OptionWorldSettings"}, // a que vale: é a primeira
                {u"/Script/Pal.PalOptionSubsystem", STR("PalOptionSubsystem"), u"OptionWorldSettingsCache"},
                {u"/Script/Pal.PalOptionReplicator", STR("PalOptionReplicator"), u"OptionWorldSettings"},
                {u"/Script/Pal.PalGameWorldSettings", STR("PalGameWorldSettings"), u"OptionSettings"},
            };
            for (const auto& o : onde)
            {
                const int32_t p = posicao(achar<UClass>(o.classe), o.campo);
                std::vector<UObject*> objetos;
                if (p >= 0) RC::Unreal::UObjectGlobals::FindAllOf(o.nome, objetos);
                for (UObject* x : objetos) if (vivo(x)) g_copias.push_back({x, p});
                if (g_copias.empty()) return false; // sem a primeira não dá para saber o valor de verdade
            }
            for (Taxa& t : g_taxas)
                if (t.base < 0) t.base = ler<float>(g_copias[0].objeto, g_copias[0].pos + t.pos, -1);
            return true;
        }

        double valor(const Taxa& t) { return achar_copias() ? ler<float>(g_copias[0].objeto, g_copias[0].pos + t.pos, -1) : -1; }

        bool aplicar(const Taxa& t)
        {
            if (!achar_copias() || t.base < 0) return false;
            const float v = static_cast<float>(t.base * g_pedidos.multiplicador(t.nome));
            const double antes = valor(t);
            for (const Copia& c : g_copias) *campo<float>(c.objeto, c.pos + t.pos) = v;
            if (std::fabs(antes - v) > 1e-6)
            {
                g->log(Nivel::info, std::string("mundo: taxa ") + t.nome + " " + Json(std::round(antes * 1000) / 1000).dump() + " -> " + Json(std::round(v * 1000) / 1000.0).dump());
                g->emitir("mundo.taxa", {{"taxa", t.nome}, {"valor", v}, {"multiplicador", g_pedidos.multiplicador(t.nome)}});
            }
            return true;
        }

        Json taxa_json(const Taxa& t)
        {
            const auto redondo = [](double v) { return std::round(v * 10000) / 10000; };
            return {{"taxa", t.nome}, {"base", redondo(t.base)}, {"multiplicador", redondo(g_pedidos.multiplicador(t.nome))}, {"valor", redondo(valor(t))}, {"pedidos", g_pedidos.pedidos(t.nome, agora_ms())}};
        }

        Resposta mudar_taxa(const Json& d, const Origem& quem)
        {
            Taxa& t = *taxa(d["taxa"]);
            if (!achar_copias()) return Resposta::falha(503, "indisponivel", "o mundo ainda não carregou");
            const std::string nome = quem.texto() + (d["nome"] == "" ? "" : "/" + d["nome"].get<std::string>());
            const double m = d["multiplicador"];
            if (m == 1) g_pedidos.tirar(t.nome, nome);
            else g_pedidos.pedir(t.nome, nome, m, d["minutos"].get<double>() * 60, agora_ms());
            return aplicar(t) ? Resposta::certo(taxa_json(t)) : sem_efeito("não consegui ler esta taxa no jogo");
        }

        // --- Horário --------------------------------------------------------------------------------------

        Gerente g_relogio;
        struct H { UFunction *dia, *hora, *minuto, *periodo, *ir; int32_t v_dia, v_hora, v_minuto, v_periodo, p_ir; } h{};

        Json horario(UObject* r)
        {
            const auto n = [&](UFunction* f, int32_t v) {
                Chamar c(f);
                return c.em(r) ? c.volta<int32_t>(v) : -1;
            };
            Chamar p(h.periodo);
            return {{"dia", n(h.dia, h.v_dia)}, {"hora", n(h.hora, h.v_hora)}, {"minuto", n(h.minuto, h.v_minuto)}, {"noite", p.em(r) && p.volta<uint8_t>(h.v_periodo) == 2}};
        }
    }

    double taxa_agora(const std::string& nome)
    {
        const Taxa* t = taxa(nome);
        const double v = t && t->pos >= 0 ? valor(*t) : -1;
        return v > 0 ? v : 1;
    }

    void mundo_a_cada_segundo()
    {
        for (const auto& nome : g_pedidos.vencer(agora_ms())) aplicar(*taxa(nome));
    }

    void iniciar_mundo(const Ambiente& ambiente, std::vector<std::string>& avisos)
    {
        g = &ambiente;
        g_pedidos.configurar(g->config.texto("taxas.juntar") == "maior", g->config.inteiro("taxas.maximo"));
        Montador m{ambiente, avisos};

        m.comecar("mundo.taxas");
        auto* opcoes_do_mundo = achar<UStruct>(u"/Script/Pal.PalOptionWorldSettings");
        for (Taxa& t : g_taxas) t.pos = m.pos(opcoes_do_mundo, t.campo);
        m.pos_classe(u"/Script/Pal.PalOptionSubsystem", u"OptionWorldSettings");
        m.acao("mundo.taxas", R"({"descricao":"as taxas do mundo que dá para mudar ao vivo, e quem pediu cada mudança","leitura":true})", [](const Json&, const Origem&) {
            if (!achar_copias()) return Resposta::falha(503, "indisponivel", "o mundo ainda não carregou");
            Json r = Json::array();
            for (const Taxa& t : g_taxas) r.push_back(taxa_json(t));
            return Resposta::certo(r);
        });
        m.acao("mundo.mudar_taxa", R"({"descricao":"multiplica uma taxa do mundo na hora, sem reiniciar; 1 tira o pedido","parametros":{
            "taxa":{"tipo":"texto","valores":["xp","spawn","drop","coleta","captura"],"obrigatorio":true},
            "multiplicador":{"tipo":"numero","min":0,"max":100,"obrigatorio":true},
            "minutos":{"tipo":"numero","min":0,"max":525600,"padrao":0},
            "nome":{"tipo":"texto","max":60,"padrao":""}}})", mudar_taxa);

        m.comecar("mundo.horario");
        g_relogio.achar(m, u"/Script/Pal.PalUtility:GetTimeManager");
        const auto leitura = [&](const char16_t* c, int32_t& volta) {
            UFunction* f = m.fn(c);
            volta = m.pos(f, u"ReturnValue");
            return f;
        };
        h.dia = leitura(u"/Script/Pal.PalTimeManager:GetCurrentPalWorldTime_TotalDay", h.v_dia);
        h.hora = leitura(u"/Script/Pal.PalTimeManager:GetCurrentPalWorldTime_Hour", h.v_hora);
        h.minuto = leitura(u"/Script/Pal.PalTimeManager:GetCurrentPalWorldTime_Minute", h.v_minuto);
        h.periodo = leitura(u"/Script/Pal.PalTimeManager:GetCurrentDayTimeType", h.v_periodo);
        m.acao("mundo.horario", R"({"descricao":"dia e hora do jogo, e se é noite","leitura":true})", [](const Json&, const Origem&) {
            UObject* r = g_relogio.pegar();
            return r ? Resposta::certo(horario(r)) : Resposta::falha(503, "indisponivel", "o mundo ainda não carregou");
        });
        h.ir = m.fn(u"/Script/Pal.PalTimeManager:SetGameTime_FixDay");
        h.p_ir = m.pos(h.ir, u"NextHour");
        m.acao("mundo.mudar_horario", R"({"descricao":"muda a hora do jogo","parametros":{"hora":{"tipo":"inteiro","min":0,"max":23,"obrigatorio":true}}})", [](const Json& d, const Origem&) {
            UObject* r = g_relogio.pegar();
            if (!r) return Resposta::falha(503, "indisponivel", "o mundo ainda não carregou");
            const Json antes = horario(r);
            if (!Chamar(h.ir).por(h.p_ir, d["hora"].get<int32_t>()).em(r)) return sem_efeito("não consegui chamar o jogo");
            const Json agora = horario(r);
            if (agora["hora"] != d["hora"]) return sem_efeito("o jogo não aceitou a hora");
            g->emitir("mundo.horario", {{"antes", antes}, {"agora", agora}});
            return Resposta::certo({{"antes", antes}, {"agora", agora}});
        });
    }
}
