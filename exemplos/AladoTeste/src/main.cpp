// teste: comandos no chat para conferir, jogando, as ações do core. É também o exemplo de um módulo de comandos.
// Digite !ajuda. Cada comando chama uma ação e mostra a resposta na tela; o detalhe vai para logs/teste-<dia>.log
#include <map>

#include <alado/alado.hpp>

using alado::Json;

struct Teste : alado::Modulo
{
    using Comando = std::function<void(const std::string&)>;
    std::map<std::string, Comando> comandos;
    std::string ajuda;

    void iniciar() override
    {
        comando("tele", "30 m à frente", [this](const std::string& u) {
            const Json j = chamar("jogador.ver", {{"jogador", u}}).dados();
            if (!j.contains("posicao") || !j["posicao"].is_object()) return avisar(u, "sem posição agora");
            const Json p = j["posicao"];
            pedir(u, "jogador.teleportar", {{"x", p["x"].get<double>() + 3000}, {"y", p["y"]}, {"z", p["z"].get<double>() + 300}});
        });
        comando("seguro", "ponto seguro", [this](const std::string& u) { pedir(u, "jogador.ponto_seguro"); });
        comando("desmontar", "desce da montaria", [this](const std::string& u) { pedir(u, "jogador.desmontar"); });
        comando("recolher", "guarda o Pal", [this](const std::string& u) { pedir(u, "jogador.recolher_pal"); });
        comando("pals", "Pals do time", [this](const std::string& u) {
            std::string nomes;
            for (const Json& p : pedir(u, "jogador.time").value("pals", Json::array())) nomes += (nomes.empty() ? "" : ", ") + p.value("nome", "?") + " " + std::to_string(p.value("nivel", 0));
            avisar(u, nomes.empty() ? "nenhum Pal no time" : nomes);
        });
        comando("nome", "troca o nome por 8 s", [this](const std::string& u) {
            const std::string nome = chamar("jogador.ver", {{"jogador", u}}).dados().value("nome", "");
            if (nome.empty()) return;
            pedir(u, "jogador.renomear", {{"nome", "Alado Teste"}});
            depois(8000, [this, u, nome] { pedir(u, "jogador.renomear", {{"nome", nome}}); });
        });
        comando("kit", "itens do config.json", [this](const std::string& u) {
            const Json kit = config.value("kit", Json::object());
            for (const auto& [item, quantos] : kit.items()) pedir(u, "item.dar", {{"item", item}, {"quantidade", quantos}});
        });
        comando("janela", "janela no meio da tela", [this](const std::string& u) {
            std::string t = "Acentos: ação, coração, você.\n";
            for (int i = 1; i <= 25; ++i) t += "\n" + std::to_string(i) + ". linha para testar a rolagem";
            pedir(u, "mensagem.janela", {{"titulo", "AladoTeste"}, {"texto", t + "\n\nFim."}});
        });
        comando("atrib", "nível, XP e pontos", [this](const std::string& u) {
            const Json a = pedir(u, "jogador.atributos");
            if (a.contains("nivel")) avisar(u, "nível " + a["nivel"].dump() + ", XP " + a["xp"].dump() + ", livres " + a["pontos_livres"].dump() + ", vida " + a["atributos"]["vida"].dump());
        });
        comando("xp", "+5000 de XP", [this](const std::string& u) { pedir(u, "jogador.dar_xp", {{"quantidade", 5000}}); });
        comando("nivel", "+5 níveis", [this](const std::string& u) {
            pedir(u, "jogador.mudar_nivel", {{"nivel", chamar("jogador.atributos", {{"jogador", u}}).dados().value("nivel", 1) + 5}});
        });
        comando("desce", "volta ao nível 10 e zera os atributos (não é da montaria: use !desmontar)", [this](const std::string& u) { pedir(u, "jogador.mudar_nivel", {{"nivel", 10}}); });
        comando("pontos", "+5 em vida, +3 livres", [this](const std::string& u) { pedir(u, "jogador.mudar_atributos", {{"modo", "somar"}, {"vida", 5}, {"livres", 3}}); });
        comando("redist", "devolve os pontos", [this](const std::string& u) { pedir(u, "jogador.redistribuir"); });
        comando("taxa", "XP 2x e drop 5x por 1 min", [this](const std::string& u) {
            pedir(u, "mundo.mudar_taxa", {{"taxa", "xp"}, {"multiplicador", 2}, {"minutos", 1}}, false);
            pedir(u, "mundo.mudar_taxa", {{"taxa", "drop"}, {"multiplicador", 5}, {"minutos", 1}}, false);
        });
        comando("noite", "23h", [this](const std::string& u) { pedir(u, "mundo.mudar_horario", {{"hora", 23}}, false); });
        comando("dia", "12h", [this](const std::string& u) { pedir(u, "mundo.mudar_horario", {{"hora", 12}}, false); });
        comando("ajuda", "esta lista", [this](const std::string& u) { chamar("mensagem.janela", {{"jogador", u}, {"titulo", "AladoTeste"}, {"texto", ajuda}}); });

        gancho("/Script/Pal.PalPlayerController:EnterChat_Receive", ALADO_PERMISSAO, [this](alado::Chamada& c) {
            const auto i = comandos.find(c.texto("Message"));
            if (i == comandos.end()) return;
            c.cancelar();
            const std::string u = c.uid();
            if (u.empty()) return;
            if (!pode(u)) return avisar(u, "sem permissão. Seu uid: " + u);
            info(u + " " + i->first);
            depois(1, [f = i->second, u] { f(u); }); // no próximo quadro: a ação não roda no meio da função do chat
        });
        if (config.value("quem", Json::array()).empty()) aviso("ninguém pode usar os comandos: preencha \"quem\" no config.json");
    }

    void comando(const std::string& nome, const std::string& o_que, Comando f)
    {
        comandos["!" + nome] = std::move(f);
        ajuda += "!" + nome + ": " + o_que + "\n";
    }
    bool pode(const std::string& uid) const
    {
        for (const Json& q : config.value("quem", Json::array()))
            if (q == "*" || q == uid) return true;
        return false;
    }
    void avisar(const std::string& uid, const std::string& t) const { chamar("mensagem.avisar", {{"jogador", uid}, {"texto", t}}); }
    // Chama a ação, mostra o resultado a quem digitou e devolve os dados
    Json pedir(const std::string& uid, const std::string& acao, Json d = Json::object(), bool do_jogador = true) const
    {
        if (do_jogador) d["jogador"] = uid;
        const auto r = chamar(acao, d);
        info(acao + " " + std::to_string(r.codigo) + " " + r.corpo.dump(-1, ' ', false, Json::error_handler_t::replace));
        avisar(uid, acao + ": " + (r.ok() ? "certo" : std::to_string(r.codigo) + " " + r.corpo.value("mensagem", r.erro())));
        return r.ok() && r.dados().is_object() ? r.dados() : Json::object();
    }
};

ALADO_MODULO(Teste, "teste", "1.0.0", "", "")
