// AladoCore: a base dos mods alado. Junta as peças e liga tudo no primeiro quadro do jogo, já na thread dele.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <thread>

#include <dlfcn.h>

#include <DynamicOutput/DynamicOutput.hpp>
#include <Helpers/String.hpp>
#include <LuaMadeSimple/LuaMadeSimple.hpp>
#include <Mod/CppUserModBase.hpp>
#include <Unreal/Hooks/Hooks.hpp>

#include "alado/alado.h"
#include "api.hpp"
#include "carregador.hpp"
#include "jogo/acoes_jogo.hpp"
#include "jogo/ganchos.hpp"
#include "jogo/jogadores.hpp"
#include "puro/cripto.hpp"
#include "puro/registro.hpp"

using namespace alado;
using namespace RC;

namespace
{
    constexpr const char* VERSAO = "1.1.0";

    double agora_ms() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

    // Mods/AladoCore/libs/main.so -> Mods/AladoCore
    std::string pasta_do_mod()
    {
        Dl_info i{};
        if (!::dladdr(reinterpret_cast<void*>(&pasta_do_mod), &i) || !i.dli_fname) return ".";
        return std::filesystem::absolute(i.dli_fname).parent_path().parent_path().string();
    }

    struct Core
    {
        const std::string pasta = pasta_do_mod();
        bool lua_no_lugar = false;
        Config config;
        Acoes acoes;
        Eventos eventos;
        std::unique_ptr<Api> api;
        std::thread::id jogo;
        std::atomic<bool> pronto{false};
        Registro registro;
        double proximo_jogadores = 0, proximo_segundo = 0, comeco = 0;
        struct Online { bool pronto; std::string nome; };
        std::map<std::string, Online> online; // por uid
        double gasto_ms = 0, pior_ms = 0; // o que o core custa por quadro
        uint64_t quadros = 0;
        std::vector<std::string> lua_permissoes, lua_eventos;

        void log(Nivel n, const std::string& modulo, const std::string& t) { registro.linha(n, modulo, t, carregador::agora_unix_ms()); }
        static void tela(Nivel n, const std::string& t)
        {
            const auto s = ensure_str(t);
            if (n == Nivel::erro) Output::send<LogLevel::Error>(STR("[alado] {}\n"), s);
            else if (n == Nivel::aviso) Output::send<LogLevel::Warning>(STR("[alado] {}\n"), s);
            else Output::send(STR("[alado] {}\n"), s);
        }
        void emitir(const std::string& nome, Json d) { eventos.emitir(nome, std::move(d), carregador::agora_unix_ms()); }

        void ligar();
        void ver_jogadores();
        void quadro();
        void acoes_do_core();
        void ganchos_do_core();
        Resposta do_lua(const std::string& nome, const std::string& dados);
    };
    Core* g = nullptr; // nunca é apagado: no fim do processo ainda pode haver um gancho no meio

    void Core::acoes_do_core()
    {
        const auto criar = [&](const char* nome, const char* def, std::function<Resposta(const Json&, const Origem&)> f) {
            if (const std::string m = acoes.criar(nome, "core", def, true, std::move(f)); !m.empty()) log(Nivel::erro, "core", std::string(nome) + ": " + m);
        };
        criar("core.status", R"({"descricao":"versão, módulos, ganchos e números do servidor","leitura":true})", [this](const Json&, const Origem&) {
            Json r{{"versao", VERSAO}, {"contrato", ALADO_CONTRATO}, {"ligado_ha_s", static_cast<int64_t>((agora_ms() - comeco) / 1000)}, {"jogadores", jogadores::todos().size()},
                   {"acoes", acoes.quantas()}, {"ultimo_evento", eventos.ultimo()}, {"api", api->onde().empty() ? Json() : Json(api->onde())}};
            r["custo_por_quadro_us"] = {{"medio", quadros ? std::round(gasto_ms / static_cast<double>(quadros) * 1000) : 0}, {"pior", std::round(pior_ms * 1000)}};
            r["acoes_desligadas"] = acoes.desligadas();
            r["modulos"] = carregador::estado();
            r["ganchos"] = ganchos::estado();
            return Resposta::certo(r);
        });

        // --- Log, para o Lua, a API e quem mais chamar ação. Módulo em C++ usa info(), aviso(), registrar()... direto
        const auto de_quem = [](const Json& d, const Origem& q) {
            const std::string t = q.tipo == Origem::lua ? "lua" : q.tipo == Origem::api ? "api" : q.nome.empty() ? "core" : q.nome;
            return d.contains("nome") ? t + "-" + d["nome"].get<std::string>() : q.tipo == Origem::api ? t + "-" + q.nome : t;
        };
        const auto nome_ruim = [](const Json& d) {
            return d.contains("nome") && d["nome"].get<std::string>().find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") != std::string::npos;
        };
        criar("log.escrever", R"({"descricao":"escreve uma linha no log, no arquivo de quem escreveu","parametros":{"texto":{"tipo":"texto","min":1,"max":4000,"obrigatorio":true},
            "nivel":{"tipo":"texto","valores":["erro","aviso","info","detalhe"],"padrao":"info"},"nome":{"tipo":"texto","min":1,"max":40}}})", [=, this](const Json& d, const Origem& q) {
            if (nome_ruim(d)) return Resposta::falha(400, "parametro_invalido", "nome: use só letras, números e _");
            Nivel nv = Nivel::info;
            Registro::nivel_de(d["nivel"], nv);
            log(nv, de_quem(d, q), d["texto"]);
            return Resposta::certo();
        });
        criar("log.ler", R"({"descricao":"as últimas linhas do log, da mais velha para a mais nova","leitura":true,"parametros":{"modulo":{"tipo":"texto","max":60,"padrao":""},
            "nivel":{"tipo":"texto","valores":["erro","aviso","info","detalhe"],"padrao":"detalhe"},"quantos":{"tipo":"inteiro","min":1,"max":1000,"padrao":100}}})", [this](const Json& d, const Origem&) {
            Nivel nv = Nivel::detalhe;
            Registro::nivel_de(d["nivel"], nv);
            return Resposta::certo(registro.ultimas(d["modulo"], nv, d["quantos"]));
        });
        criar("registro.gravar", R"({"descricao":"grava um dado em logs/registros/<tipo>-<dia>.jsonl","parametros":{"tipo":{"tipo":"texto","min":1,"max":48,"obrigatorio":true},
            "dados":{"tipo":"objeto","obrigatorio":true},"nome":{"tipo":"texto","min":1,"max":40}}})", [=, this](const Json& d, const Origem& q) {
            if (nome_ruim(d)) return Resposta::falha(400, "parametro_invalido", "nome: use só letras, números e _");
            return registro.registrar(d["tipo"], de_quem(d, q), d["dados"], carregador::agora_unix_ms()) ? Resposta::certo()
                                                                                                        : Resposta::falha(400, "parametro_invalido", "tipo: use minúsculas, números e _");
        });
        criar("registro.ler", R"({"descricao":"os últimos registros de um tipo, num dia","leitura":true,"parametros":{"tipo":{"tipo":"texto","min":1,"max":48,"obrigatorio":true},
            "dia":{"tipo":"texto","max":10,"padrao":""},"quantos":{"tipo":"inteiro","min":1,"max":1000,"padrao":100}}})", [this](const Json& d, const Origem&) {
            return Resposta::certo(registro.ler(d["tipo"], d["dia"], d["quantos"], carregador::agora_unix_ms()));
        });
    }

    void Core::ganchos_do_core()
    {
        const auto criar = [&](const char* evento, const char* funcao, ganchos::Fazer f) {
            if (!eventos.ligado(evento)) return; // ninguém vai receber: nem desvia a função do jogo
            if (const std::string m = ganchos::criar("core", funcao, ALADO_DEPOIS, 0, std::move(f)); !m.empty()) log(Nivel::aviso, "core", std::string("sem o evento ") + evento + ": " + m);
        };
        auto* chat = ue::achar<ue::UFunction>(u"/Script/Pal.PalPlayerController:EnterChat_Receive");
        const int32_t texto = ue::posicao(chat, u"Message"), canal = ue::posicao(chat, u"Category");
        criar("chat.mensagem", "/Script/Pal.PalPlayerController:EnterChat_Receive", [this, texto, canal](AladoChamada* c) {
            jogadores::Jogador j;
            jogadores::ler(jogadores::estado(jogadores::uid_de(static_cast<ue::UObject*>(c->objeto))), j);
            const int n = ue::ler<uint8_t>(c->parametros, canal, 0);
            emitir("chat.mensagem", {{"uid", j.uid}, {"nome", j.nome}, {"canal", n == 1 ? "global" : n == 2 ? "guilda" : n == 3 ? "perto" : "outro"},
                                     {"texto", ue::texto(ue::campo<ue::Lista>(c->parametros, texto))}});
        });
        criar("jogador.morreu", "/Script/Pal.PalPlayerCharacter:OnDeadPlayer_Server", [this](AladoChamada* c) {
            jogadores::Jogador j;
            const std::string uid = jogadores::uid_de(static_cast<ue::UObject*>(c->objeto));
            if (uid.empty()) return;
            jogadores::ler(jogadores::estado(uid), j);
            emitir("jogador.morreu", {{"uid", uid}, {"nome", j.nome}, {"posicao", j.json()["posicao"]}});
        });
    }

    void Core::ligar()
    {
        comeco = agora_ms();
        jogo = std::this_thread::get_id();
        const std::string senhas = proteger_senhas(pasta + "/config.json");
        config.carregar(pasta + "/config.json", [](const char* n) { return std::getenv(n); });
        Registro::Opcoes o;
        std::string onde = config.texto("log.pasta");
        if (onde.empty() || onde[0] != '/') onde = pasta + "/" + (onde.empty() ? "logs" : onde);
        if (config.ligado("log.arquivo")) o.pasta = onde;
        Registro::nivel_de(config.texto("log.nivel"), o.nivel);
        o.niveis = config.valor("log.modulos");
        o.json = config.texto("log.formato") == "json";
        o.dias = config.dias("log.guardar"), o.max_mb = config.inteiro("log.max_mb");
        o.repetidas_s = config.segundos("log.repetidas"), o.memoria = config.inteiro("log.memoria");
        o.registros = config.ligado("log.registros"), o.ler_max_kb = config.inteiro("log.ler_max_kb");
        o.esconder = config.lista("log.esconder");
        const auto avisos_do_log = registro.configurar(std::move(o), [tudo = config.ligado("log.ue4ss")](Nivel n, const std::string& t) { if (tudo || n <= Nivel::aviso) tela(n, t); });
        log(Nivel::info, "core", std::string("alado-core ") + VERSAO + ", contrato " + std::to_string(ALADO_CONTRATO));
        for (const auto& a : config.avisos()) log(Nivel::aviso, "core", a);
        if (!config.antigas().empty())
        {
            std::string t = "config.json: opções com o nome da 1.0.0, que continuam valendo. Quando quiser, troque: ";
            for (size_t i = 0; i < config.antigas().size(); ++i) t += (i ? "; " : "") + config.antigas()[i];
            log(Nivel::info, "core", t);
        }
        if (!lua_no_lugar) log(Nivel::aviso, "core", "não consegui gravar Mods/shared/alado/alado.lua: copie da pasta lua/ do AladoCore");
        if (!senhas.empty()) log(Nivel::aviso, "core", "config.json: não consegui trocar a senha pelo resumo (" + senhas + "). Ela continua em texto no arquivo");
        for (const auto& a : avisos_do_log) log(Nivel::aviso, "core", a);
        std::error_code erro;
        std::filesystem::create_directories(pasta + "/dados", erro);
        std::filesystem::permissions(pasta + "/dados", std::filesystem::perms::owner_all, erro);

        const auto do_core = [this](Nivel nv, const std::string& t) { log(nv, "core", t); };
        eventos.configurar(static_cast<size_t>(config.inteiro("eventos.guardar")), config.lista("eventos.desligados"),
                           hex(reinterpret_cast<const uint8_t*>(sorteio(8).data()), 8));
        for (const auto& padrao : config.lista("log.eventos"))
            eventos.ouvir("core", padrao, [this](const std::string& nome, const Json& d) {
                std::string tipo = nome;
                std::replace(tipo.begin(), tipo.end(), '.', '_');
                registro.registrar(tipo, "core", d, carregador::agora_unix_ms());
            });
        ganchos::configurar(config.lista("ganchos.desligados"), config.valor("ganchos.ordem"), do_core);
        lua_permissoes = config.lista("lua.permissoes");
        for (const auto& p : config.lista("lua.eventos")) lua_eventos.push_back("evento." + p);

        for (const auto& a : acoes.ajustes(config.valor("acoes"))) log(Nivel::aviso, "core", a);
        std::string fora;
        for (const auto& p : partes())
            if (!config.ligado(p.opcao)) acoes.desligar(p.acoes, p.opcao), fora += (fora.empty() ? "" : ", ") + std::string(p.opcao);
        if (!fora.empty()) log(Nivel::info, "core", "partes desligadas no config.json: " + fora);
        if (config.texto("tabelas.itens").empty()) acoes.desligar({"item.buscar"}, "tabelas.itens");
        if (config.texto("tabelas.pals").empty()) acoes.desligar({"pal.buscar"}, "tabelas.pals");

        for (const auto& f : jogadores::iniciar()) log(Nivel::aviso, "core", "jogadores: o jogo não tem " + f);
        api = std::make_unique<Api>(config, acoes, eventos, registro);
        acoes_do_core();
        for (const auto& a : acoes_jogo::iniciar({config, acoes, do_core, [this](const std::string& nome, Json d) { emitir(nome, std::move(d)); }, &carregador::depois}, pasta))
            log(Nivel::aviso, "core", a);
        ganchos_do_core();
        carregador::ligar({acoes, eventos, pasta, [this](Nivel nv, const std::string& m, const std::string& t) { log(nv, m, t); },
                           [this](const std::string& tipo, const std::string& m, Json d) { return registro.registrar(tipo, m, std::move(d), carregador::agora_unix_ms()); }});
        for (const auto& a : acoes.avisos()) log(Nivel::aviso, "core", a);
        for (const auto& a : acoes.ajustes_sem_acao()) log(Nivel::aviso, "core", "config.json: acoes: não existe a ação " + a);
        api->ligar(pasta + "/dados");
        log(Nivel::info, "core", std::to_string(acoes.quantas()) + " ações prontas em " + std::to_string(static_cast<int>(agora_ms() - comeco)) + " ms");
        emitir("core.pronto", {{"versao", VERSAO}});
    }

    void Core::ver_jogadores()
    {
        if (!eventos.ligado("jogador.entrou") && !eventos.ligado("jogador.pronto") && !eventos.ligado("jogador.saiu")) return;
        std::map<std::string, Online> agora;
        for (const auto& j : jogadores::todos())
        {
            agora[j.uid] = {j.pronto, j.nome};
            const auto antes = online.find(j.uid);
            const Json d{{"uid", j.uid}, {"nome", j.nome}};
            if (antes == online.end()) emitir("jogador.entrou", d);
            if (j.pronto && (antes == online.end() || !antes->second.pronto)) emitir("jogador.pronto", d);
        }
        for (const auto& [uid, x] : online)
            if (!agora.count(uid)) emitir("jogador.saiu", {{"uid", uid}, {"nome", x.nome}});
        online = std::move(agora);
    }

    void Core::quadro()
    {
        const double t = agora_ms();
        carregador::tique(t);
        if (t >= proximo_jogadores)
        {
            proximo_jogadores = t + static_cast<double>(config.ms("jogadores.intervalo"));
            ver_jogadores();
        }
        if (t >= proximo_segundo)
        {
            proximo_segundo = t + 1000;
            acoes_jogo::a_cada_segundo();
            registro.tique(carregador::agora_unix_ms());
        }
        api->atender();
        const double gasto = agora_ms() - t;
        gasto_ms += gasto, pior_ms = std::max(pior_ms, gasto), ++quadros;
    }

    void no_quadro()
    {
        try
        {
            if (!g->pronto)
            {
                static bool tentou = false;
                if (tentou) return;
                tentou = true;
                g->ligar();
                g->pronto = true;
            }
            g->quadro();
        }
        catch (const std::exception& e) { g->log(Nivel::erro, "core", e.what()); }
    }

    Resposta Core::do_lua(const std::string& nome, const std::string& dados)
    {
        if (!pronto) return Resposta::falha(503, "carregando", "o core ainda está ligando");
        if (std::this_thread::get_id() != jogo) return Resposta::falha(400, "thread_errada", "chame de dentro de ExecuteInGameThread");
        if (!config.ligado("lua.ligado")) return Resposta::falha(403, "sem_permissao", "o Lua está desligado em config.json");
        const Json d = dados.empty() ? Json::object() : Json::parse(dados, nullptr, false);
        return acoes.executar(nome, d, {Origem::lua, "", lua_permissoes}, agora_ms());
    }

    // Alado_Chamar(nome, json) -> json. Uma exceção de C++ não pode chegar ao Lua
    int lua_chamar(const LuaMadeSimple::Lua& lua)
    {
        std::string r;
        try
        {
            const std::string nome = lua.is_string() ? std::string(lua.get_string()) : "", dados = lua.is_string() ? std::string(lua.get_string()) : "";
            const Resposta x = g->do_lua(nome, dados);
            Json j = x.json();
            j["codigo"] = x.codigo;
            r = texto_json(j);
        }
        catch (const std::exception&) { r = R"({"ok":false,"codigo":500,"erro":"erro_interno"})"; }
        lua.set_string(r);
        return 1;
    }

    // Alado_Eventos(desde) -> json, igual a GET /v1/eventos. desde negativo = primeira leitura: quem carregou junto com o
    // servidor recebe tudo desde o começo (core.pronto inclusive); quem foi recarregado depois, só o que vier
    int lua_eventos(const LuaMadeSimple::Lua& lua)
    {
        std::string r = "{}";
        try
        {
            const int64_t desde = lua.is_integer() ? lua.get_integer() : 0;
            const uint64_t de = desde >= 0 ? static_cast<uint64_t>(desde) : g->pronto && agora_ms() - g->comeco > 10000 ? g->eventos.ultimo() : 0;
            if (g->pronto && g->config.ligado("lua.ligado")) r = texto_json(g->eventos.ler(de, 200, g->lua_eventos, 0));
        }
        catch (const std::exception&) {}
        lua.set_string(r);
        return 1;
    }
}

// O Lua só procura bibliotecas em Mods/shared/. Os mods em C++ ligam antes dos em Lua: quando um chamar require("alado"), já está lá
static bool por_biblioteca_lua(const std::string& pasta)
{
    const auto ler = [](const std::filesystem::path& p) {
        std::ifstream f(p, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(f), {});
    };
    std::error_code erro;
    const std::filesystem::path destino = std::filesystem::path(pasta) / "../shared/alado";
    const std::string nova = ler(pasta + "/lua/alado.lua");
    if (!nova.empty() && nova == ler(destino / "alado.lua")) return true;
    std::filesystem::create_directories(destino, erro);
    { std::ofstream(destino / "alado.lua.novo", std::ios::binary) << nova; }
    if (ler(destino / "alado.lua.novo") == nova) std::filesystem::rename(destino / "alado.lua.novo", destino / "alado.lua", erro);
    return !nova.empty() && ler(destino / "alado.lua") == nova;
}

class AladoCore : public CppUserModBase
{
  public:
    AladoCore()
    {
        ModName = STR("AladoCore");
        ModVersion = STR("1.1.0");
        ModDescription = STR("Base dos mods alado");
        ModAuthors = STR("Dominio Alado");
        g = new Core();
        Config c; // os mods em Lua ligam antes do primeiro quadro: esta opção se lê já
        c.carregar(g->pasta + "/config.json", [](const char* n) { return std::getenv(n); });
        g->lua_no_lugar = !c.ligado("lua.biblioteca") || por_biblioteca_lua(g->pasta);
    }
    ~AladoCore() override
    {
        if (g->api) g->api->desligar();
        ganchos::desfazer();
        g->registro.encerrar(); // grava o que falta
    }
    auto on_unreal_init() -> void override
    {
        Unreal::Hook::RegisterEngineTickPostCallback([](auto&, ...) { no_quadro(); }, {false, false, STR("AladoCore"), STR("quadro")});
    }
    auto on_lua_start(StringViewType, LuaMadeSimple::Lua& lua, LuaMadeSimple::Lua&, LuaMadeSimple::Lua&, LuaMadeSimple::Lua*) -> void override
    {
        lua.register_function("Alado_Chamar", &lua_chamar);
        lua.register_function("Alado_Eventos", &lua_eventos);
    }
};

extern "C"
{
    ALADO_EXPORTAR CppUserModBase* start_mod() { return new AladoCore(); }
    ALADO_EXPORTAR void uninstall_mod(CppUserModBase* m) { delete m; }
}
