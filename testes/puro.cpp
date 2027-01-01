// Testes da parte sem Unreal: scripts/testar.sh
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <thread>

#include <sys/stat.h>

#include "alado/tempo.hpp"

#include "puro/acoes.hpp"
#include "puro/cripto.hpp"
#include "puro/eventos.hpp"
#include "puro/modulos.hpp"
#include "puro/opcoes.hpp"
#include "puro/pedidos.hpp"
#include "puro/registro.hpp"
#include "puro/taxas.hpp"
#include "puro/texto.hpp"
#include "puro/usuarios.hpp"

using namespace alado;

static int g_feitos = 0, g_erros = 0;
#define CONFERE(x) do { ++g_feitos; if (!(x)) { ++g_erros; std::printf("ERRO %s:%d  %s\n", __func__, __LINE__, #x); } } while (0)

static std::string pasta()
{
    char t[] = "/tmp/aladoXXXXXX";
    return ::mkdtemp(t);
}
static void escrever(const std::string& c, const std::string& t) { std::ofstream(c) << t; }
static std::string ler(const std::string& c)
{
    std::stringstream s;
    s << std::ifstream(c).rdbuf();
    return s.str();
}

static void cripto()
{
    CONFERE(hex(sha256("abc")) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"); // FIPS 180-4
    CONFERE(hex(sha256("")) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CONFERE(hex(sha256(std::string(1000000, 'a'))) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    CONFERE(hex(hmac_sha256("Jefe", "what do ya want for nothing?")) == "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843"); // RFC 4231
    CONFERE(hex(hmac_sha256(std::string(131, '\xaa'), "Test Using Larger Than Block-Size Key - Hash Key First")) == "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54");
    CONFERE(hex(pbkdf2_sha256("password", "salt", 1)) == "120fb6cffcf8b32c43e7225256c4f837a86548c92ccc35480805987cb70be17b");
    CONFERE(hex(pbkdf2_sha256("password", "salt", 4096)) == "c5e478d59288c841aa530db6845c4c8d962893a001ce4e11a4963873aa98134a");
    const std::string g = guardar_senha("senha boa", 10);
    CONFERE(conferir_senha("senha boa", g) && !conferir_senha("senha ruim", g) && !conferir_senha("", g));
    CONFERE(!conferir_senha("x", "") && !conferir_senha("x", "pbkdf2-sha256$1$zz$00") && !conferir_senha("x", "a$b$c$d"));
    CONFERE(sorteio(32) != sorteio(32) && sorteio(32).size() == 32);
}

static void config()
{
    const std::string p = pasta();
    escrever(p + "/config.json", "{ // comentário\n \"log\": {\"nivel\": \"detalhe\", \"acoes\": \"sim\"}, \"jogadores\": {\"intervalo_ms\": 1}, \"erro_de_digitacao\": 1, \"api\": {\"login\": {\"tentativas\": 9}, \"usuarios\": [{\"usuario\": \"x\"}], \"outra\": 1} }");
    escrever(p + "/quebrado.json", "{ quebrado");
    std::map<std::string, std::string> amb{{"ALADO_API_PORTA", "9000"}, {"ALADO_API_LIGADA", "1"}, {"ALADO_API_IPS", "10.0.0.1,10.0.0.2"}, {"ALADO_API_THREADS", "999"}};
    Config c;
    c.carregar(p + "/config.json", [&](const char* n) { const auto i = amb.find(n); return i == amb.end() ? nullptr : i->second.c_str(); });
    CONFERE(c.texto("log.nivel") == "detalhe");
    CONFERE(c.ligado("log.acoes") && c.ms("jogadores.intervalo") == 1000); // valor errado: fica o padrão
    CONFERE(c.inteiro("api.porta") == 9000 && c.ligado("api.ligada") && c.lista("api.ips").size() == 2 && c.inteiro("api.threads") == 8);
    std::string a;
    for (const auto& x : c.avisos()) a += x + "\n";
    CONFERE(a.find("erro_de_digitacao") != std::string::npos && a.find("log.acoes esperava true ou false") != std::string::npos);
    CONFERE(c.inteiro("api.login.tentativas") == 9 && c.valor("api.usuarios").size() == 1);
    CONFERE(a.find("api.outra") != std::string::npos && a.find("ALADO_API_THREADS") != std::string::npos);
    Config vazio;
    vazio.carregar(p + "/quebrado.json", nullptr);
    CONFERE(vazio.avisos().size() == 1);
    CONFERE(!vazio.ligado("api.ligada") && vazio.texto("api.endereco") == "127.0.0.1"); // de fábrica: desligada e só local
    for (const auto& o : opcoes()) CONFERE(vazio.valor(o.chave) == o.padrao);
}

static std::string juntar(const std::vector<std::string>& l)
{
    std::string r;
    for (const auto& x : l) r += x + "\n";
    return r;
}

static void tempos()
{
    int64_t s = -1;
    for (const auto& [t, v] : std::vector<std::pair<std::string, int64_t>>{{"0s", 0}, {"30s", 30}, {"10min", 600}, {"24h", 86400}, {"7d", 604800}, {"1d 12h", 129600}, {"1h 30min 5s", 5405}, {"90s", 90}})
        CONFERE(tempo::ler(t, s) && s == v);
    s = 7;
    for (const char* t : {"", "30", "30 s", "2 minutos", "-5s", "1.5h", "0min", "05s", "12h 1d", "1h 1h", "1h  5s", "1h ", " 1h", "1H", "1m", "sempre", "999999999d", "9999999999s", "s"}) CONFERE(!tempo::ler(t, s) && s == 7);
    for (const int64_t v : {0, 1, 59, 60, 3600, 86399, 129600, 31536000}) CONFERE(tempo::ler(tempo::escrever(v), s) && s == v);
    CONFERE(tempo::adivinhar("1 dia e 12 horas") == "1d 12h" && tempo::adivinhar("2 minutos") == "2min" && tempo::adivinhar("20H") == "20h" && tempo::adivinhar("já").empty() && tempo::adivinhar("").empty());
    CONFERE(tempo::conferir("espera", "2min", s).empty() && s == 120);
    CONFERE(tempo::conferir("espera", "2 minutos", s) == "\"espera\": \"2 minutos\" se escreve \"2min\"");
    CONFERE(tempo::conferir("espera", 120, s).find("se escreve \"2min\"") != std::string::npos && s == 120);
    for (const Json& v : {Json(-1), Json(1.5), Json(true), Json(), Json::array({"30s"}), Json(18446744073709551615ull), Json("\xff")}) CONFERE(tempo::conferir("espera", v, s).find("não serve") != std::string::npos);
}

static void config_de_tempo()
{
    const std::string p = pasta(), arq = p + "/config.json";
    std::map<std::string, std::string> amb;
    const auto ler_config = [&](const std::string& j) {
        escrever(arq, j);
        Config c;
        c.carregar(arq, [&](const char* n) { const auto i = amb.find(n); return i == amb.end() ? nullptr : i->second.c_str(); });
        return c;
    };
    // a de fábrica da 1.0.0, inteira: nenhum aviso e os mesmos valores
    Config velha;
    velha.carregar("/repo/testes/config-1.0.0.json", nullptr);
    CONFERE(velha.avisos().empty() && velha.antigas().size() == 10);
    for (const auto& o : opcoes()) CONFERE(velha.valor(o.chave) == o.padrao && (!o.tempo || velha.ms(o.chave) > 0));
    // as de agora
    Config c;
    c.carregar("/repo/AladoCore/config.json", nullptr);
    CONFERE(c.avisos().empty() && c.antigas().empty());
    for (const auto& o : opcoes()) CONFERE(c.valor(o.chave) == o.padrao);
    CONFERE(c.ms("mensagem.espera") == 120000 && c.segundos("mensagem.espera") == 120 && c.dias("log.guardar") == 14 && c.dias("api.pedidos.guardar") == 30 && c.segundos("api.login.validade") == 43200);
    // valores mudados com o nome antigo
    c = ler_config(R"({"log":{"dias":7,"repetidas_s":0},"jogadores":{"intervalo_ms":250},"mensagem":{"espera_s":0},"teleporte":{"espera_desmontar_ms":1500,"intervalo_ms":3000},
        "api":{"espera_ms":500,"token_minutos":1,"login":{"bloqueio_s":5},"pedidos":{"guardar_dias":3650}}})");
    CONFERE(c.avisos().empty() && c.dias("log.guardar") == 7 && c.ms("log.repetidas") == 0 && c.ms("jogadores.intervalo") == 250 && c.ms("mensagem.espera") == 0);
    CONFERE(c.ms("teleporte.espera_desmontar") == 1500 && c.ms("teleporte.intervalo") == 3000 && c.ms("api.espera") == 500 && c.segundos("api.login.validade") == 60 && c.segundos("api.login.bloqueio") == 5 && c.dias("api.pedidos.guardar") == 3650);
    CONFERE(c.antigas().size() == 7 && juntar(c.antigas()).find("\"log.dias\": 7 se escreve \"log.guardar\": \"7d\"") != std::string::npos); // 250, 1500 e 500 ms não têm outro jeito de escrever
    // o nome novo; o antigo com o formato novo; os dois juntos
    c = ler_config(R"({"mensagem":{"espera":"5min","espera_s":30},"log":{"repetidas_s":"1min","guardar":"36h"},"api":{"login":{"validade":"30d"}}})");
    CONFERE(c.segundos("mensagem.espera") == 300 && c.segundos("log.repetidas") == 60 && c.dias("log.guardar") == 2 && c.segundos("api.login.validade") == 2592000);
    CONFERE(c.avisos().size() == 1 && c.avisos()[0].find("juntas") != std::string::npos);
    // errados: ficam no padrão, e o aviso diz o certo
    c = ler_config(R"({"mensagem":{"espera":"2 minutos"},"log":{"guardar":14,"repetidas_s":3601},"teleporte":{"intervalo":"1s","espera_desmontar_ms":"3 s"},"api":{"espera_ms":true}})");
    const std::string a = juntar(c.avisos());
    CONFERE(c.avisos().size() == 6 && c.ms("mensagem.espera") == 120000 && c.dias("log.guardar") == 14 && c.ms("teleporte.intervalo") == 10000 && c.ms("api.espera") == 5000);
    CONFERE(a.find("se escreve \"2min\"") != std::string::npos && a.find("log.repetidas_s tem de ficar entre 0 e 3600") != std::string::npos && a.find("teleporte.intervalo tem de ficar entre \"3s\" e \"1min\"") != std::string::npos);
    // ambiente: ganha do arquivo, com os dois nomes
    amb = {{"ALADO_MENSAGEM_ESPERA_S", "45"}, {"ALADO_LOG_GUARDAR", "3d"}, {"ALADO_LOG_DIAS", "9"}, {"ALADO_API_ESPERA_MS", "750"}, {"ALADO_LOG_REPETIDAS", "10 s"}, {"ALADO_API_USUARIOS", "5"}};
    c = ler_config(R"({"mensagem":{"espera":"5min"},"api":{"usuarios":[{"usuario":"x","senha":"nao-mostrar"}]}})");
    CONFERE(c.ms("mensagem.espera") == 45000 && c.dias("log.guardar") == 3 && c.ms("api.espera") == 750 && c.ms("log.repetidas") == 10000 && c.antigas().empty());
    CONFERE(c.avisos().size() == 2 && juntar(c.avisos()).find("nao-mostrar") == std::string::npos && c.valor("api.usuarios").size() == 1);
}

static void login()
{
    const std::string arq = pasta() + "/config.json";
    const auto lista = [&] {
        Json j;
        std::string m;
        CONFERE(ler_json(arq, j, m));
        return j["usuarios"];
    };
    escrever(arq, R"({ // "senha": "de-comentario-1"
      "esconder": ["senha", "token"], /* "senha": "de-comentario-2" */
      "usuarios":[ {"usuario":"loja", "senha" : "segredo-da-\"loja\"","permissoes":["item.dar"]},
        {"usuario":"curta","senha":"123","permissoes":["*"]}, {"usuario":"parado","senha":"segredo-parado","ativo":false,"permissoes":["*"]} ]})");
    Usuarios so_na_memoria; // o arquivo é só de leitura: a senha em texto ainda vale
    CONFERE(so_na_memoria.carregar(lista(), {}).size() == 1 && so_na_memoria.entrar("loja", "segredo-da-\"loja\"", "ip", 0).codigo == 200);
    CONFERE(proteger_senhas(arq).empty());
    Usuarios u;
    const auto avisos = u.carregar(lista(), {100, 3, 60, 2});
    CONFERE(u.quantos() == 2 && avisos.size() == 1);
    CONFERE(ler(arq).find("segredo-") == std::string::npos && ler(arq).find("pbkdf2-sha256") != std::string::npos);
    CONFERE(ler(arq).find("de-comentario-1") != std::string::npos && ler(arq).find("de-comentario-2") != std::string::npos && ler(arq).find("[\"senha\", \"token\"]") != std::string::npos);
    const std::string antes = ler(arq);
    CONFERE(proteger_senhas(arq).empty() && ler(arq) == antes); // na segunda partida não muda mais nada
    struct stat s{};
    CONFERE(::stat(arq.c_str(), &s) == 0 && (s.st_mode & 0777) == 0600);
    CONFERE(u.entrar("loja", "errada", "ip", 0).codigo == 401 && u.entrar("ninguem", "x", "ip", 0).codigo == 401);
    CONFERE(u.entrar("parado", "segredo-parado", "ip", 0).codigo == 401);
    const Resposta r = u.entrar("loja", "segredo-da-\"loja\"", "ip", 0);
    CONFERE(r.codigo == 200);
    const std::string t = r.corpo["dados"]["token"];
    CONFERE(t.size() == 64 && u.do_token(t, 99) && !u.do_token(std::string(64, '0'), 1) && !u.do_token("", 1));
    CONFERE(u.do_token(t, 99)->pode("item.dar") && !u.do_token(t, 99)->pode("item.cobrar"));
    CONFERE(!u.do_token(t, 100)); // venceu
    for (int i = 0; i < 3; ++i) u.entrar("loja", "errada", "ip", 10);
    CONFERE(u.entrar("loja", "segredo-da-\"loja\"", "ip", 11).codigo == 429);      // bloqueado mesmo com a senha certa
    CONFERE(u.entrar("loja", "segredo-da-\"loja\"", "outro", 11).codigo == 200);   // só para aquele IP
    CONFERE(u.entrar("loja", "segredo-da-\"loja\"", "ip", 71).codigo == 200);
    CONFERE(u.dentro_do_limite("loja", 0) && u.dentro_do_limite("loja", 1) && !u.dentro_do_limite("loja", 2) && u.dentro_do_limite("loja", 61));
    const std::string t2 = u.entrar("loja", "segredo-da-\"loja\"", "ip", 200).corpo["dados"]["token"];
    CONFERE(u.sair(t2) && !u.do_token(t2, 201));
    Usuarios poucas;
    Usuarios::Limites duas;
    duas.sessoes = 2;
    poucas.carregar(lista(), duas);
    std::vector<std::string> ts;
    for (int i = 0; i < 3; ++i) ts.push_back(poucas.entrar("loja", "segredo-da-\"loja\"", "ip", i).corpo["dados"]["token"]);
    CONFERE(!poucas.do_token(ts[0], 3) && poucas.do_token(ts[1], 3) && poucas.do_token(ts[2], 3));
    Usuarios de_novo; // na segunda partida a senha já é o resumo
    CONFERE(de_novo.carregar(lista(), {}).size() == 1 && de_novo.entrar("loja", "segredo-da-\"loja\"", "ip", 0).codigo == 200);
}

static void acoes()
{
    Acoes a;
    a.tipo("item", [](Json& v, Resposta& r) {
        if (v == "Pedra") { v = "Stone"; return true; }
        r = Resposta::falha(404, "item_desconhecido", "não existe");
        return false;
    });
    const auto av = a.ajustes(Json::parse(R"({"xp.dar":{"api":true}, "item.dar":{"limites":{"quantidade":{"max":50}},"intervalo_ms":100}, "item.sumiu":{"ativa":false}, "x.y":{"api":"sim"}})"));
    CONFERE(av.size() == 1);
    int vezes = 0;
    Json ultimo;
    const char* def = R"({"descricao":"dá um item","parametros":{"item":{"tipo":"item","obrigatorio":true},"quantidade":{"tipo":"inteiro","min":1,"max":9999,"padrao":1}}})";
    const auto fazer = [&](const Json& d, const Origem&) { ++vezes; ultimo = d; return Resposta::certo(); };
    CONFERE(a.criar("item.dar", "core", def, true, fazer).empty());
    CONFERE(!a.criar("item.dar", "outro", def, true, fazer).empty());
    CONFERE(!a.criar("Item", "x", "{}", true, fazer).empty() && !a.criar("a.b.c", "x", "{}", true, fazer).empty() && !a.criar("a.b", "x", "{oi", true, fazer).empty());
    CONFERE(!a.criar("a.b", "x", R"({"parametros":{"p":{"tipo":"nada"}}})", true, fazer).empty());
    CONFERE(a.criar("xp.dar", "xp", "{}", false, fazer).empty());
    CONFERE(a.criar("ruim.lanca", "x", "{}", true, [](const Json&, const Origem&) -> Resposta { throw std::runtime_error("ops"); }).empty());
    const Origem loja{Origem::api, "loja", {"item.dar", "xp.dar"}}, bot{Origem::api, "bot", {"evento.*"}}, core;
    CONFERE(a.executar("item.dar", {{"item", "Pedra"}}, loja, 1000).codigo == 200 && ultimo["item"] == "Stone" && ultimo["quantidade"] == 1);
    CONFERE(a.executar("item.dar", {{"item", "Pedra"}}, loja, 1050).codigo == 429);
    CONFERE(a.executar("item.dar", {{"item", "Pedra"}, {"quantidade", 50}}, loja, 1200).codigo == 200);
    CONFERE(a.executar("item.dar", {{"item", "Pedra"}, {"quantidade", 51}}, loja, 2000).codigo == 400); // limite do dono
    CONFERE(a.executar("item.dar", {{"item", "Pedra"}, {"quantidade", 1.5}}, loja, 2000).codigo == 400);
    CONFERE(a.executar("item.dar", {{"item", "Pedra"}, {"quantidade", "1"}}, loja, 2000).codigo == 400);
    CONFERE(a.executar("item.dar", {{"item", "Pedra"}, {"quantidade", 18446744073709551615ull}}, loja, 2000).codigo == 400);
    CONFERE(a.executar("item.dar", {{"item", "Pedra"}, {"extra", 1}}, loja, 2000).codigo == 400);
    CONFERE(a.executar("item.dar", Json::object(), loja, 2000).codigo == 400 && a.executar("item.dar", 5, loja, 2000).codigo == 400);
    CONFERE(a.executar("item.dar", {{"item", "Nada"}}, loja, 2000).corpo["erro"] == "item_desconhecido");
    CONFERE(a.executar("item.dar", {{"item", "Pedra"}}, bot, 3000).codigo == 403);
    CONFERE(a.executar("xp.dar", Json::object(), loja, 3000).codigo == 404); // modulos.json fechou a API do módulo
    CONFERE(a.executar("xp.dar", Json::object(), core, 3000).codigo == 200);
    CONFERE(a.executar("ruim.lanca", Json::object(), core, 0).codigo == 500);
    CONFERE(vezes == 3);
    CONFERE(a.lista(loja).size() == 1 && a.lista(bot).empty() && a.lista(core).size() == 3);
    CONFERE(a.ajustes_sem_acao().size() == 2);
    a.remover_do_dono("xp");
    CONFERE(!a.achar("xp.dar") && a.achar("item.dar"));
}

static void partes_desligadas()
{
    const auto fazer = [](const Json& d, const Origem&) { return Resposta::certo(d); };
    const Origem loja{Origem::api, "loja", {"item.*", "log.*"}}, curioso{Origem::api, "x", {"pal.*"}}, kits{Origem::modulo, "kits", {}}, lua{Origem::lua, "", {"*"}};
    for (const auto& p : partes()) // toda parte tem a opção dela, ligada de fábrica
        CONFERE(std::any_of(opcoes().begin(), opcoes().end(), [&](const Opcao& o) { return std::string(o.chave) == p.opcao && o.padrao == true; }));
    Acoes a;
    a.tipo("item", [](Json&, Resposta&) { return true; });
    const auto av = a.ajustes(Json::parse(R"({"*":{"intervalo":"1s"}, "log.*":{"ativa":false,"api":false}, "log.ler":{"ativa":true}, "item.*":{"ativa":true,"limites":{"quantos":{"max":50}}},
        "item.buscar":{"limites":{"quantos":{"min":5},"modo":{"valores":["a","b"]},"nada":{"max":1}}}, "x.a":{"intervalo":"5 s"}, "x.b":{"intervalo":"5s","intervalo_ms":100}, "x.c":{"intervalo_ms":300},
        "x.d":{"limites":{"n":{"padrao":7,"max":8},"m":{"padrao":99},"t":{"valores":["fora"]},"i":{"valores":["Stone"]},"q":{"tamanho":1}}}, "nada.*":{"ativa":false}})"));
    CONFERE(av.size() == 2);
    a.desligar({"mensagem.*", "jogador.time"}, "mensagem.ativo");
    const std::string busca = R"({"parametros":{"quantos":{"tipo":"inteiro","min":1,"max":200,"padrao":1},"modo":{"tipo":"texto","valores":["a","b","c"],"padrao":"a"}}})";
    for (const char* n : {"log.ler", "log.escrever", "mensagem.avisar", "jogador.time", "jogador.ver", "x.a", "x.b", "x.c"}) CONFERE(a.criar(n, "core", "{}", true, fazer).empty());
    CONFERE(a.criar("item.buscar", "core", busca, true, fazer).empty());
    CONFERE(a.criar("x.d", "x", R"({"parametros":{"n":{"tipo":"inteiro","padrao":1},"m":{"tipo":"inteiro","max":9,"padrao":1},"t":{"tipo":"texto","valores":["dentro"],"padrao":"dentro"},"i":{"tipo":"item"},"q":{"tipo":"inteiro"}}})", true, fazer).empty());
    CONFERE(a.quantas() == 7 && a.desligadas().size() == 3 && a.lista(lua).size() == 7);
    // desligada: 404 como a que não existe, com outro erro e o nome da opção. Igual para módulo, Lua e core
    for (const Origem& q : {kits, lua, Origem{}})
    {
        const Resposta r = a.executar("mensagem.avisar", Json::object(), q, 0);
        CONFERE(r.codigo == 404 && r.corpo["erro"] == "acao_desligada" && r.corpo["mensagem"].get<std::string>().find("mensagem.ativo") != std::string::npos);
    }
    CONFERE(a.executar("log.escrever", Json::object(), kits, 0).corpo["mensagem"].get<std::string>().find("acoes.log.*.ativa") != std::string::npos);
    CONFERE(a.executar("mensagem.avisar", 5, kits, 0).corpo["erro"] == "acao_desligada");
    CONFERE(a.executar("mensagem.avisar", Json::object(), curioso, 0).codigo == 403 && a.executar("log.escrever", Json::object(), loja, 0).corpo["erro"] == "acao_desconhecida"); // sem permissão ou fechada: não conta nada
    CONFERE(a.executar("log.ler", Json::object(), kits, 0).codigo == 200 && a.executar("jogador.ver", Json::object(), kits, 0).codigo == 200); // o nome exato ganha do grupo
    // intervalo: "1s" veio do "*"
    CONFERE(a.executar("jogador.ver", Json::object(), kits, 999).codigo == 429 && a.executar("jogador.ver", Json::object(), kits, 1000).codigo == 200);
    CONFERE(a.achar("x.a")->intervalo_ms == 1000 && a.achar("x.b")->intervalo_ms == 5000 && a.achar("x.c")->intervalo_ms == 300);
    // limites: min do exato, max do grupo; o padrão 1 ficou de fora
    CONFERE(a.executar("item.buscar", {{"quantos", 50}}, kits, 0).corpo["dados"]["modo"] == "a" && a.executar("item.buscar", {{"quantos", 51}}, kits, 5000).codigo == 400);
    CONFERE(a.executar("item.buscar", {{"quantos", 5}, {"modo", "c"}}, kits, 5000).codigo == 400 && a.executar("item.buscar", Json::object(), kits, 5000).corpo["parametro"] == "quantos");
    const Resposta d = a.executar("x.d", {{"i", "Stone"}}, kits, 0);
    CONFERE(d.codigo == 200 && d.corpo["dados"]["n"] == 7 && d.corpo["dados"]["m"] == 1 && d.corpo["dados"]["t"] == "dentro");
    CONFERE(a.executar("x.d", {{"i", "Wood"}}, kits, 5000).codigo == 400 && a.executar("x.d", {{"n", 9}}, kits, 5000).codigo == 400);
    CONFERE(a.avisos().size() == 5); // buscar: padrão fora, nada; x.d: m, t, q
    CONFERE(a.ajustes_sem_acao() == std::vector<std::string>{"nada.*"});
}

static void eventos()
{
    Eventos e;
    e.configurar(3, {"segredo.*"}, "p1");
    int ouvidos = 0;
    e.ouvir("m", "chat.*", [&](const std::string&, const Json&) { ++ouvidos; });
    e.ouvir("m", "volta.eterna", [&](const std::string& n, const Json&) { e.emitir(n, {}, 0); });
    CONFERE(e.ligado("chat.mensagem") && !e.ligado("segredo.x"));
    CONFERE(e.emitir("chat.mensagem", {{"texto", "oi"}}, 1) && !e.emitir("segredo.x", {}, 1) && ouvidos == 1);
    CONFERE(e.ler(0, 10, {"*"}, 0)["eventos"].size() == 1 && e.ler(1, 10, {"*"}, 0)["eventos"].empty());
    CONFERE(e.ler(0, 10, {"evento.jogador.*"}, 0)["eventos"].empty() && e.ler(0, 10, {"evento.chat.*"}, 0)["eventos"].size() == 1);
    e.emitir("volta.eterna", {}, 0); // não pode travar
    CONFERE(e.ultimo() == 9 && e.ler(0, 10, {"*"}, 0)["eventos"].size() == 3 && e.ler(1, 10, {"*"}, 0)["perdeu"] == true);
    std::thread t([&] { std::this_thread::sleep_for(std::chrono::milliseconds(50)); e.emitir("chat.fim", {}, 0); });
    CONFERE(e.ler(9, 10, {"*"}, 2000)["eventos"].size() == 1);
    t.join();
    CONFERE(e.ler(10, 10, {"*"}, 30)["ate"] == 10);
}

static void taxas()
{
    Taxas t;
    t.configurar(false, 10);
    CONFERE(t.multiplicador("xp") == 1 && t.vencer(0).empty() && !t.tirar("xp", "a"));
    t.pedir("xp", "a", 2, 60, 0);
    t.pedir("xp", "b", 1.5, 0, 0);
    CONFERE(t.multiplicador("xp") == 3 && t.multiplicador("drop") == 1 && t.pedidos("xp", 0).size() == 2 && t.pedidos("xp", 1000)[0]["falta_s"] == 59);
    CONFERE(t.vencer(59999).empty() && t.vencer(60000) == std::vector<std::string>{"xp"} && t.multiplicador("xp") == 1.5); // acabou o de A, o de B fica
    t.pedir("xp", "b", 0, 0, 0); // o mesmo nome troca
    CONFERE(t.multiplicador("xp") == 0 && t.pedidos("xp", 0).size() == 1 && t.tirar("xp", "b") && t.multiplicador("xp") == 1);
    t.pedir("xp", "a", 8, 0, 0), t.pedir("xp", "b", 8, 0, 0);
    CONFERE(t.multiplicador("xp") == 10); // teto
    t.configurar(true, 10);
    t.pedir("xp", "b", 3, 0, 0), t.pedir("xp", "c", 0.5, 0, 0);
    CONFERE(t.multiplicador("xp") == 4); // o maior aumento, e a redução continua
}

static void pedido_que_falha()
{
    const std::string arq = pasta() + "/falhas.jsonl";
    Resposta r;
    Pedidos p;
    p.abrir(arq, 30, 1000);
    p.comecar("loja", "a", "item.dar", {}, 1000, r);
    p.terminar("loja", "a", Resposta::falha(409, "jogador_offline", ""), 1000);
    CONFERE(p.comecar("loja", "a", "item.dar", {}, 1001, r)); // recusado: pode tentar de novo com o mesmo id
    p.terminar("loja", "a", Resposta::falha(500, "cobranca_incompleta", ""), 1001);
    CONFERE(!p.comecar("loja", "a", "item.dar", {}, 1002, r) && r.codigo == 500 && r.corpo["repetido"] == true);
    Pedidos de_novo; // depois de reiniciar também
    de_novo.abrir(arq, 30, 1003);
    CONFERE(!de_novo.comecar("loja", "a", "item.dar", {}, 1003, r) && r.codigo == 500);
}

static void pedidos()
{
    const std::string arq = pasta() + "/pedidos.jsonl";
    const Json d{{"item", "Stone"}};
    Resposta r;
    {
        Pedidos p;
        CONFERE(p.abrir(arq, 30, 1000).empty());
        CONFERE(p.comecar("loja", "1", "item.dar", d, 1000, r));
        p.terminar("loja", "1", Resposta::certo({{"entregue", 5}}), 1000);
        CONFERE(!p.comecar("loja", "1", "item.dar", d, 1001, r) && r.codigo == 200 && r.corpo["repetido"] == true && r.corpo["dados"]["entregue"] == 5);
        CONFERE(!p.comecar("loja", "1", "item.dar", {{"item", "Wood"}}, 1001, r) && r.codigo == 409);
        CONFERE(p.comecar("bot", "1", "item.dar", d, 1001, r)); // outro usuário, outro id
        p.terminar("bot", "1", Resposta::falha(409, "offline", ""), 1001);
        CONFERE(p.comecar("bot", "1", "item.dar", d, 1002, r)); // falhou: pode tentar de novo. E aqui o servidor "cai"
    }
    escrever(arq + ".x", "");
    std::ofstream(arq, std::ios::app) << "{\"chave\":\"lo"; // linha cortada
    Pedidos p;
    CONFERE(p.abrir(arq, 30, 2000).empty());
    CONFERE(!p.comecar("loja", "1", "item.dar", d, 2000, r) && r.codigo == 200);
    CONFERE(!p.comecar("bot", "1", "item.dar", d, 2000, r) && r.corpo["erro"] == "resultado_desconhecido");
    Pedidos velho;
    velho.abrir(arq, 30, 1000 + 31 * 86400);
    CONFERE(velho.comecar("loja", "1", "item.dar", d, 1000 + 31 * 86400, r));
    Pedidos sem_disco;
    CONFERE(!sem_disco.abrir("/nao/existe/p", 30, 0).empty() && !sem_disco.comecar("a", "1", "x.y", d, 0, r) && r.codigo == 503);
}

static void modulos()
{
    std::vector<std::string> av;
    const auto l = ler_modulos(Json::parse(R"({"pasta":"mods","modulos":["a",{"pasta":"/x/y/../b/","api":false},{"pasta":"c","ativo":false},{},{"pasta":"d","ativa":true}]})"), "/base", av);
    CONFERE(l.size() == 4 && l[0].pasta == "/base/mods/a" && l[1].pasta == "/x/b" && !l[1].api && !l[2].ativo && av.size() == 2);
    std::vector<std::string> nada;
    CONFERE(ler_modulos(Json::parse(R"({"modulos":["AladoXp"]})"), "/ue4ss/Mods/AladoCore", nada)[0].pasta == "/ue4ss/Mods/AladoXp");
    const Ordem o = ordenar({{"kits", {"comandos"}, {"janela"}}, {"janela", {}, {}}, {"comandos", {}, {}}, {"tags", {"modos"}, {}}, {"neto", {"tags"}, {}}});
    CONFERE((o.ligar == std::vector<std::string>{"janela", "comandos", "kits"}));
    CONFERE(o.fora.size() == 2 && o.fora.at("tags").find("não está") != std::string::npos && o.fora.at("neto").find("não ligou") != std::string::npos);
    CONFERE(ordenar({{"a", {"b"}, {}}, {"b", {"a"}, {}}, {"c", {}, {}}}).ligar.size() == 1);
    CONFERE(ordenar({{"a", {}, {"b"}}, {"b", {}, {"a"}}}).ligar.size() == 2);
    CONFERE(separar(" a, b ,,c").size() == 3 && separar("").empty());
}

static void texto()
{
    CONFERE(sem_emoji("oi ⚔ João 🦅!") == "oi  João !");
    bool cortado = true;
    CONFERE(montar_janela("Título", "\num\ndois\n", cortado) == "Título\n\num\ndois" && !cortado);
    CONFERE(montar_janela("", "só o corpo", cortado) == "só o corpo" && montar_janela("só o título", "", cortado) == "só o título" && montar_janela("", "\n \n", cortado).empty());
    CONFERE(para_utf16(montar_janela("", std::string(1000, 'a'), cortado)).size() == 1000 && !cortado);
    std::string linhas, acentos, emojis;
    for (int i = 0; i < 300; ++i) linhas += "linha " + std::to_string(i) + "\n", acentos += "ação", emojis += "🦅🦅🦅";
    for (const auto& longo : {linhas, acentos, emojis, "x" + emojis})
    {
        const std::string j = montar_janela("T", longo, cortado);
        CONFERE(cortado && para_utf16(j).size() <= JANELA_MAX && j.ends_with("\n...") && j.find("\xEF\xBF\xBD") == std::string::npos);
    }
    CONFERE(quebrar("um dois tres", 7).size() == 2 && quebrar("ação ação", 9).size() == 1 && quebrar("", 80).empty() && quebrar("aaaaaaaaaa", 4).size() == 3);
    const std::u16string w = para_utf16("João 🦅");
    CONFERE(de_utf16(w.data(), w.size()) == "João 🦅" && w.size() == 7);
    CONFERE(casa("*", "a.b") && casa("a.*", "a.b") && !casa("a.*", "ab.c") && !casa("a.b", "a.bc") && !casa("", "a.b") && !casa(".*", "a.b"));
    CONFERE(texto_json({{"x", "\xff"}}).find("\xef\xbf\xbd") != std::string::npos);
}

static std::string conteudo(const std::string& arq)
{
    std::ifstream f(arq);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}

static void registro()
{
    const std::string p = pasta() + "/logs";
    const int64_t t0 = 1767100000000; // qualquer dia
    const std::string dia = Registro::dia_de(t0);
    ::mkdir(p.c_str(), 0755);
    std::ofstream(p + "/xp-2001-01-01.log") << "velho";
    std::ofstream(p + "/meu-arquivo.log") << "não é nosso";
    std::ofstream(p + "/xp-2001-01-01.txt") << "não é nosso";
    std::vector<std::string> tela;
    Registro r;
    Registro::Opcoes o;
    o.pasta = p, o.niveis = {{"xp", "detalhe"}, {"ruim", "muito"}}, o.memoria = 5, o.esconder = {"Senha"};
    CONFERE(r.configurar(o, [&](Nivel, const std::string& l) { tela.push_back(l); }).size() == 1);
    r.linha(Nivel::detalhe, "kits", "não aparece", t0);
    r.linha(Nivel::detalhe, "xp", "aparece", t0);
    r.linha(Nivel::erro, "core", "a\nb", t0);
    CONFERE((tela == std::vector<std::string>{"xp: aparece", "a b"}));
    for (int i = 0; i < 40; ++i) r.linha(Nivel::aviso, "xp", "igual", t0 + i);
    CONFERE(tela.size() == 3);
    r.tique(t0 + 5000);
    CONFERE(tela.size() == 3);
    r.tique(t0 + 10000);
    CONFERE(tela.size() == 4 && tela[3] == "xp: igual (mais 39 vezes)");
    CONFERE(r.registrar("compra", "loja", {{"valor", 10}, {"senha", "x"}, {"d", {{{"SENHA", 1}}}}}, t0) && !r.registrar("../fora", "loja", {}, t0) && !r.registrar("", "loja", {}, t0));
    r.registrar("compra", "loja", {{"valor", 11}}, t0);
    r.esvaziar();
    const Json c = r.ler("compra", "", 10, t0);
    CONFERE(c.size() == 2 && c[0]["dados"]["senha"] == "***" && c[0]["dados"]["d"][0]["SENHA"] == "***" && c[0]["dados"]["valor"] == 10 && c[0]["modulo"] == "loja");
    CONFERE(r.ler("compra", "", 1, t0)[0]["dados"]["valor"] == 11 && r.ler("compra", "../../etc", 1, t0).empty() && r.ler("nada", dia, 1, t0).empty());
    const std::string xp = conteudo(p + "/xp-" + dia + ".log");
    CONFERE(xp.find("detalhe aparece") != std::string::npos && xp.find("AVISO   igual (mais 39 vezes)") != std::string::npos);
    CONFERE(r.ultimas("xp", Nivel::detalhe, 10).size() == 3 && r.ultimas("", Nivel::erro, 10).size() == 1 && r.ultimas("", Nivel::detalhe, 2).size() == 2);
    CONFERE(conteudo(p + "/xp-2001-01-01.log").empty() && !conteudo(p + "/meu-arquivo.log").empty() && !conteudo(p + "/xp-2001-01-01.txt").empty());
    std::vector<std::thread> ts; // de várias threads ao mesmo tempo
    for (int k = 0; k < 4; ++k) ts.emplace_back([&, k] { for (int i = 0; i < 500; ++i) r.linha(Nivel::info, "muitas", std::to_string(k * 1000 + i), t0); });
    for (auto& x : ts) x.join();
    r.encerrar(); // grava tudo antes de sair
    const std::string m = conteudo(p + "/muitas-" + dia + ".log");
    CONFERE(std::count(m.begin(), m.end(), '\n') == 2000);
    Registro::Opcoes sem = o;
    sem.registros = false, sem.dias = 3650; // t0 é antigo
    Registro sr;
    sr.configurar(sem, nullptr);
    CONFERE(sr.registrar("naograva", "loja", {{"a", 1}}, t0) && !sr.registrar("../x", "loja", {}, t0));
    sr.linha(Nivel::info, "aindagrava", "sim", t0);
    sr.encerrar();
    CONFERE(conteudo(p + "/registros/naograva-" + dia + ".jsonl").empty() && !conteudo(p + "/aindagrava-" + dia + ".log").empty());
}

static void encerrar()
{
    Eventos e;
    e.configurar(100, {}, "p");
    const auto t = std::chrono::steady_clock::now();
    std::thread x([&] { e.ler(0, 10, {"*"}, 20000); });
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    e.encerrar();
    x.join();
    CONFERE(std::chrono::steady_clock::now() - t < std::chrono::seconds(5));
}

int main()
{
    cripto(), config(), tempos(), config_de_tempo(), partes_desligadas(), login(), acoes(), eventos(), pedidos(), pedido_que_falha(), taxas(), modulos(), texto(), encerrar(), registro();
    std::printf("%d conferências, %d erros\n", g_feitos, g_erros);
    return g_erros != 0;
}
