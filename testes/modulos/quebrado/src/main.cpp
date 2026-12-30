// quebrado: falha de propósito em todo lugar onde um módulo pode falhar. O servidor tem de continuar de pé.
#include <alado/alado.hpp>
#include <stdexcept>

struct Quebrado : alado::Modulo
{
    int vezes = 0;
    void iniciar() override
    {
        acao("quebrado.acao", "{}", [](const alado::Json&) -> alado::Resposta { throw std::runtime_error("de propósito"); });
        acao("quebrado.tipo", "{}", [](const alado::Json& d) { return alado::certo(d.at("nao_existe").get<int>()); });
        acao("quebrado.circulo", "{}", [this](const alado::Json&) { return chamar("quebrado.circulo"); });
        acao("quebrado.interna", R"({"api":false})", [](const alado::Json&) { return alado::certo(); });
        acao("quebrado.vezes", R"({"leitura":true})", [this](const alado::Json&) { return alado::certo(vezes); });
        if (acao("item.dar", "{}", [](const alado::Json&) { return alado::certo(); })) erro("tomei a ação de outro");
        if (acao("Nome Ruim", "{}", [](const alado::Json&) { return alado::certo(); })) erro("nome ruim passou");
        ouvir("core.pronto", [](const std::string&, const alado::Json&) { throw 42; });
        a_cada(500, [this] { ++vezes; throw std::runtime_error("relógio de propósito"); });
        depois(100, [] { throw std::runtime_error("uma vez de propósito"); });
        gancho("/Script/Pal.PalNaoExiste:Nada", ALADO_VALOR, [](alado::Chamada&) {});
        gancho("/Script/Pal.PalPlayerController:EnterChat_Receive", ALADO_SEGURANCA, [](alado::Chamada&) { throw std::runtime_error("gancho de propósito"); });
        const auto r = chamar("item.buscar", {{"texto", "PalSphere"}});
        info("item.buscar respondeu " + std::to_string(r.codigo));
    }
};
ALADO_MODULO(Quebrado, "quebrado", "1.0.0", "", "ola")
