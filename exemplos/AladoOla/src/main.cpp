// ola: um módulo completo, sem nada do Unreal.
//   - dá as boas-vindas a quem termina de carregar;
//   - cria a ação ola.dizer, que o core oferece ao Lua, aos outros módulos e à API: POST /v1/acoes/ola.dizer
//   - lê o chat antes do jogo e segura a mensagem "!ola".
#include <alado/alado.hpp>

using alado::Json;

struct Ola : alado::Modulo
{
    std::string saudacao;
    int vezes = 0;

    void iniciar() override
    {
        saudacao = config.value("saudacao", "Olá");

        // O core confere os parâmetros antes de chamar: aqui o jogador já é um uid de quem está online
        acao("ola.dizer", R"({
                "descricao": "cumprimenta um jogador",
                "parametros": {
                    "jogador": { "tipo": "jogador", "obrigatorio": true },
                    "grito":   { "tipo": "booleano", "padrao": false }
                }
            })",
             [this](const Json& d) { return dizer(d["jogador"], d["grito"]); });

        acao("ola.vezes", R"({ "descricao": "quantas saudações já saíram", "leitura": true })", [this](const Json&) { return alado::certo({{"vezes", vezes}}); });

        if (config.value("avisar_ao_entrar", true))
            ouvir("jogador.pronto", [this](const std::string&, const Json& d) { dizer(d["uid"], false); });

        gancho("/Script/Pal.PalPlayerController:EnterChat_Receive", ALADO_PERMISSAO, [this](alado::Chamada& c) {
            if (c.texto("Message") != "!ola") return;
            c.cancelar(); // a mensagem não vai para o chat
            dizer(c.uid(), true);
        });

        // Vai para logs/ola-<dia>.log. Para ver o detalhe: "log.modulos": { "ola": "detalhe" } em config.json
        info("pronto");
        detalhe("a saudação é: " + saudacao);
    }

    alado::Resposta dizer(const std::string& uid, bool grito)
    {
        const auto r = chamar("mensagem.avisar", {{"jogador", uid}, {"texto", saudacao + (grito ? "!!!" : "!")}});
        if (!r.ok()) return r;
        emitir("ola.disse", {{"uid", uid}, {"vezes", ++vezes}});
        registrar("ola", {{"uid", uid}, {"grito", grito}}); // dado para ler depois: logs/registros/ola-<dia>.jsonl
        return r;
    }
};

ALADO_MODULO(Ola, "ola", "1.0.0", "", "")
