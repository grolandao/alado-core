#include "api.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <ctime>
#include <deque>
#include <mutex>

#include <sys/socket.h>

#include <httplib/httplib.h>

namespace alado
{
    namespace
    {
        double agora_s() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

        // Um pedido esperando a vez no jogo
        struct Pedido
        {
            enum Fase { esperando, rodando, pronto, desistiu };
            std::function<Resposta()> fazer;
            std::mutex m;
            std::condition_variable mudou;
            Fase fase = esperando;
            Resposta resposta;
        };
    }

    struct Api::Dentro
    {
        const Config& c;
        Acoes& acoes;
        Eventos& eventos;
        Registro& registro;
        Usuarios usuarios;
        Pedidos pedidos;
        httplib::Server http;
        std::thread escuta;
        std::string onde;
        std::atomic<bool> ligada{false};
        std::mutex m;
        std::deque<std::shared_ptr<Pedido>> fila;
        std::atomic<int> esperando_eventos{0};

        Dentro(const Config& c_, Acoes& a, Eventos& e, Registro& r) : c(c_), acoes(a), eventos(e), registro(r) {}

        static int64_t unix_ms() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count(); }
        void log(Nivel n, const std::string& t) { registro.linha(n, "api", t, unix_ms()); }

        static void responder(httplib::Response& r, const Resposta& x)
        {
            r.status = x.codigo;
            r.set_header("Cache-Control", "no-store");
            for (const char* k : {"espere_s", "espere_ms"})
                if (x.corpo.is_object() && x.corpo.contains(k))
                    r.set_header("Retry-After", std::to_string(std::max(1, x.corpo[k].get<int>() / (k[7] == 'm' ? 1000 : 1))));
            if (x.codigo == 401) r.set_header("WWW-Authenticate", "Bearer");
            r.set_content(texto_json(x.json()), "application/json; charset=utf-8");
        }

        // Atrás de um nginx nosso, o último IP da lista é o que ele viu
        std::string ip(const httplib::Request& q) const
        {
            if (!c.ligado("api.atras_de_proxy")) return q.remote_addr;
            const std::string x = q.get_header_value("X-Forwarded-For");
            const size_t v = x.rfind(',');
            std::string u = v == std::string::npos ? x : x.substr(v + 1);
            u.erase(0, u.find_first_not_of(' ') == std::string::npos ? u.size() : u.find_first_not_of(' '));
            return u.empty() ? q.remote_addr : u.substr(0, 64);
        }

        static std::string token(const httplib::Request& q)
        {
            const std::string a = q.get_header_value("Authorization");
            return a.size() > 7 && minusculas(a.substr(0, 7)) == "bearer " ? a.substr(7) : "";
        }

        using Rota = std::function<Resposta(const httplib::Request&, const Usuario&)>;
        httplib::Server::Handler com_login(Rota f)
        {
            return [this, f = std::move(f)](const httplib::Request& q, httplib::Response& r) {
                const auto u = usuarios.do_token(token(q), agora_s());
                if (!u) return responder(r, Resposta::falha(401, "sem_login", "entre em POST /v1/login e mande Authorization: Bearer <token>"));
                if (!usuarios.dentro_do_limite(u->nome, agora_s()))
                {
                    Resposta x = Resposta::falha(429, "limite", "pedidos demais por minuto");
                    x.corpo["espere_s"] = 5;
                    return responder(r, x);
                }
                responder(r, f(q, *u));
            };
        }

        static bool corpo(const httplib::Request& q, Json& j)
        {
            j = q.body.empty() ? Json::object() : Json::parse(q.body, nullptr, false);
            return j.is_object();
        }

        // Põe na fila do jogo e espera
        Resposta no_jogo(std::function<Resposta()> f)
        {
            auto p = std::make_shared<Pedido>();
            p->fazer = std::move(f);
            {
                std::lock_guard t(m);
                if (fila.size() >= static_cast<size_t>(c.inteiro("api.fila_max"))) return Resposta::falha(503, "fila_cheia", "pedidos demais esperando; tente de novo");
                fila.push_back(p);
            }
            std::unique_lock t(p->m);
            p->mudou.wait_for(t, std::chrono::milliseconds(c.ms("api.espera")), [&] { return p->fase >= Pedido::rodando; });
            if (p->fase == Pedido::esperando) // o jogo nem começou: cancela, e nada foi feito
            {
                p->fase = Pedido::desistiu;
                return Resposta::falha(504, "tempo_esgotado", "o jogo não respondeu a tempo; nada foi feito");
            }
            p->mudou.wait(t, [&] { return p->fase == Pedido::pronto; }); // já começou: sai com o resultado certo
            return p->resposta;
        }

        void rotas()
        {
            http.Get("/v1/saude", [this](const httplib::Request&, httplib::Response& r) { responder(r, Resposta::certo()); });

            http.Post("/v1/login", [this](const httplib::Request& q, httplib::Response& r) {
                Json j;
                if (!corpo(q, j) || !j.contains("usuario") || !j.contains("senha") || !j["usuario"].is_string() || !j["senha"].is_string())
                    return responder(r, Resposta::falha(400, "pedido_invalido", "mande {\"usuario\":\"...\",\"senha\":\"...\"}"));
                const Resposta x = usuarios.entrar(j["usuario"], j["senha"], ip(q), agora_s());
                if (x.codigo != 200) log(Nivel::aviso, "login recusado (" + x.corpo.value("erro", "") + ") de " + ip(q));
                responder(r, x);
            });
            http.Post("/v1/sair", com_login([this](const httplib::Request& q, const Usuario&) {
                usuarios.sair(token(q));
                return Resposta::certo();
            }));

            http.Get("/v1/acoes", com_login([this](const httplib::Request&, const Usuario& u) {
                const Origem o{Origem::api, u.nome, u.permissoes};
                return no_jogo([this, o] { return Resposta::certo(acoes.lista(o)); });
            }));
            http.Get(R"(/v1/acoes/([a-z0-9_.]{1,64}))", com_login([this](const httplib::Request& q, const Usuario& u) { return consulta(q, u); }));
            http.Post(R"(/v1/acoes/([a-z0-9_.]{1,64}))", com_login([this](const httplib::Request& q, const Usuario& u) { return pedido(q, u); }));

            http.Get("/v1/eventos", com_login([this](const httplib::Request& q, const Usuario& u) {
                if (!c.ligado("api.eventos.ativo")) return Resposta::falha(404, "eventos_desligados", "a leitura de eventos está desligada no config.json do AladoCore (api.eventos.ativo)");
                const auto n = [&](const char* k, long long padrao, long long max) {
                    if (!q.has_param(k)) return padrao;
                    const std::string t = q.get_param_value(k);
                    if (t.empty() || t.size() > 18 || t.find_first_not_of("0123456789") != std::string::npos) return -1LL;
                    return std::min(max, std::stoll(t));
                };
                const long long desde = n("desde", 0, 1LL << 60), quantos = n("quantos", 100, 1000);
                long long espera = n("espera_s", 0, c.segundos("api.eventos.espera_max"));
                if (desde < 0 || quantos < 1 || espera < 0) return Resposta::falha(400, "pedido_invalido", "desde, quantos e espera_s são números");
                // Quem espera ocupa uma thread: metade delas fica livre para os outros pedidos
                struct Vaga { std::atomic<int>& n; int eu = ++n; ~Vaga() { --n; } } vaga{esperando_eventos};
                if (vaga.eu > c.inteiro("api.threads") / 2) espera = 0;
                return Resposta::certo(eventos.ler(static_cast<uint64_t>(desde), static_cast<size_t>(quantos), u.permissoes, static_cast<int>(espera * 1000)));
            }));
        }

        // GET /v1/acoes/<nome>?a=1: só ação de leitura
        Resposta consulta(const httplib::Request& q, const Usuario& u)
        {
            const std::string nome = q.matches[1];
            const Origem o{Origem::api, u.nome, u.permissoes};
            std::map<std::string, std::string> p;
            for (const auto& [k, v] : q.params) p[k] = v;
            return no_jogo([this, nome, o, p] {
                const Acao* a = acoes.achar(nome);
                if (a && a->ativa && a->api && !a->leitura) return Resposta::falha(405, "use_post", "esta ação muda o jogo: use POST");
                Json d = Json::object();
                for (const auto& [k, v] : p) // na URL tudo é texto: usa o tipo que a ação espera
                {
                    const std::string t = a && a->parametros.contains(k) ? a->parametros[k].value("tipo", "") : "";
                    d[k] = v;
                    if (t == "inteiro" || t == "numero" || t == "booleano")
                        if (Json n = Json::parse(v, nullptr, false); !n.is_discarded()) d[k] = n;
                }
                return acoes.executar(nome, d, o, agora_s() * 1000);
            });
        }

        // POST /v1/acoes/<nome> {"id":"...", "dados":{...}}
        Resposta pedido(const httplib::Request& q, const Usuario& u)
        {
            const std::string nome = q.matches[1];
            Json j;
            if (!corpo(q, j)) return Resposta::falha(400, "pedido_invalido", "o corpo tem de ser um objeto JSON");
            for (const auto& [k, v] : j.items())
                if (k != "id" && k != "dados") return Resposta::falha(400, "pedido_invalido", "o corpo aceita só \"id\" e \"dados\"");
            std::string id;
            if (j.contains("id"))
            {
                if (!j["id"].is_string() || (id = j["id"]).empty() || id.size() > 100) return Resposta::falha(400, "pedido_invalido", "\"id\" é um texto de 1 a 100 letras");
            }
            const Json dados = j.contains("dados") ? j["dados"] : Json::object();
            const Origem o{Origem::api, u.nome, u.permissoes};
            return no_jogo([this, nome, id, dados, o] {
                const int64_t t = std::time(nullptr);
                Resposta r;
                const bool novo = id.empty() || pedidos.comecar(o.nome, id, nome, dados, t, r);
                if (novo)
                {
                    r = acoes.executar(nome, dados, o, agora_s() * 1000);
                    if (!id.empty()) pedidos.terminar(o.nome, id, r, t);
                }
                if (c.ligado("log.acoes"))
                {
                    registro.registrar("api", "api", {{"usuario", o.nome}, {"acao", nome}, {"id", id.empty() ? Json() : Json(id)}, {"dados", dados}, {"codigo", r.codigo}, {"repetido", !novo}, {"erro", r.corpo.value("erro", "")}}, unix_ms());
                    log(r.ok() ? Nivel::info : Nivel::aviso, o.nome + " " + nome + " " + texto_json(registro.esconder(dados)).substr(0, 300) + (id.empty() ? "" : " id=" + id) + " -> " +
                                                                 std::to_string(r.codigo) + (r.ok() ? (novo ? "" : " (repetido)") : " " + r.corpo.value("erro", "")));
                }
                return r;
            });
        }
    };

    Api::Api(const Config& c, Acoes& a, Eventos& e, Registro& r) : d_(new Dentro(c, a, e, r)) {}
    Api::~Api() { desligar(); }

    bool Api::ligar(const std::string& pasta_dados)
    {
        Dentro& d = *d_;
        const Config& c = d.c;
        if (!c.ligado("api.ligada")) return false;
        const auto nao = [&](const std::string& m) {
            d.log(Nivel::erro, "API desligada: " + m);
            return false;
        };
        Usuarios::Limites l;
        l.token_s = c.segundos("api.login.validade");
        l.tentativas = c.inteiro("api.login.tentativas");
        l.bloqueio_s = c.segundos("api.login.bloqueio");
        l.por_minuto = c.inteiro("api.limite_por_minuto");
        l.sessoes = c.inteiro("api.login.sessoes");
        for (const auto& a : d.usuarios.carregar(c.valor("api.usuarios"), l)) d.log(Nivel::aviso, a);
        if (!d.usuarios.quantos()) return nao("nenhum usuário válido em api.usuarios, no config.json");
        if (const std::string m = d.pedidos.abrir(pasta_dados + "/pedidos.jsonl", c.dias("api.pedidos.guardar"), std::time(nullptr)); !m.empty())
            return nao("não consigo gravar em dados/pedidos.jsonl: " + m);

        const std::string endereco = c.texto("api.endereco");
        const int porta = c.inteiro("api.porta");
        const int threads = c.inteiro("api.threads");
        d.http.new_task_queue = [threads] { return new httplib::ThreadPool(static_cast<size_t>(threads), 0, 256); };
        d.http.set_payload_max_length(static_cast<size_t>(c.inteiro("api.corpo_max_kb")) * 1024);
        const int parada = c.segundos("api.conexao_parada");
        d.http.set_read_timeout(parada);
        d.http.set_write_timeout(parada);
        d.http.set_keep_alive_max_count(100);
        d.http.set_keep_alive_timeout(parada);
        d.http.set_socket_options([](auto s) { // sem SO_REUSEPORT: porta já usada tem de dar erro
            const int um = 1;
            ::setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &um, sizeof(um));
        });
        const auto ips = c.lista("api.ips");
        d.http.set_pre_routing_handler([this, ips](const httplib::Request& q, httplib::Response& r) {
            if (ips.empty() || std::find(ips.begin(), ips.end(), d_->ip(q)) != ips.end()) return httplib::Server::HandlerResponse::Unhandled;
            Dentro::responder(r, Resposta::falha(403, "ip_recusado", "este endereço não pode usar a API"));
            return httplib::Server::HandlerResponse::Handled;
        });
        d.http.set_error_handler([](const httplib::Request&, httplib::Response& r) {
            if (r.body.empty()) Dentro::responder(r, Resposta::falha(r.status, r.status == 404 ? "rota_desconhecida" : r.status == 413 ? "grande_demais" : "pedido_invalido", "veja docs/api.md"));
        });
        d.http.set_exception_handler([](const httplib::Request&, httplib::Response& r, std::exception_ptr) { Dentro::responder(r, Resposta::falha(500, "erro_interno", "veja o log do servidor")); });
        d.rotas();
        if (!d.http.bind_to_port(endereco, porta)) return nao("não consegui abrir " + endereco + ":" + std::to_string(porta) + " (porta em uso?)");
        d.onde = endereco + ":" + std::to_string(porta);
        d.ligada = true;
        d.escuta = std::thread([&d] { d.http.listen_after_bind(); });
        d.log(Nivel::info, "API ligada em http://" + d.onde + " com " + std::to_string(d.usuarios.quantos()) + " usuário(s)");
        if (endereco != "127.0.0.1" && endereco != "localhost" && endereco != "::1")
            d.log(Nivel::aviso, "API aberta para fora desta máquina e sem HTTPS: senha e token passam em texto. Prefira 127.0.0.1 com um nginx na frente (docs/api.md)");
        return true;
    }

    void Api::atender()
    {
        Dentro& d = *d_;
        if (!d.ligada) return;
        for (int n = d.c.inteiro("api.por_quadro"); n > 0; --n)
        {
            std::shared_ptr<Pedido> p;
            {
                std::lock_guard t(d.m);
                if (d.fila.empty()) return;
                p = d.fila.front();
                d.fila.pop_front();
            }
            {
                std::lock_guard t(p->m);
                if (p->fase == Pedido::desistiu)
                {
                    ++n; // não gastou a vez
                    continue;
                }
                p->fase = Pedido::rodando;
            }
            Resposta r;
            try { r = p->fazer(); }
            catch (const std::exception& e) { r = Resposta::falha(500, "erro_interno", "veja o log do servidor"); d.log(Nivel::erro, e.what()); }
            {
                std::lock_guard t(p->m);
                p->resposta = std::move(r);
                p->fase = Pedido::pronto;
            }
            p->mudou.notify_all();
        }
    }

    void Api::desligar()
    {
        if (!d_->ligada.exchange(false)) return;
        d_->eventos.encerrar();
        d_->http.stop();
        {
            std::lock_guard t(d_->m);
            for (auto& p : d_->fila)
            {
                std::lock_guard u(p->m);
                p->resposta = Resposta::falha(503, "desligando", "o servidor está desligando; nada foi feito");
                p->fase = Pedido::pronto;
                p->mudou.notify_all();
            }
            d_->fila.clear();
        }
        if (d_->escuta.joinable()) d_->escuta.join();
    }

    std::string Api::onde() const { return d_->ligada ? d_->onde : ""; }
}
