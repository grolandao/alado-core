#include "puro/opcoes.hpp"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include "alado/tempo.hpp"

namespace alado
{
    const std::vector<Opcao>& opcoes()
    {
        static const Json vazia = Json::array();
        constexpr double SEG = 1000, MIN = 60 * SEG, HORA = 60 * MIN, DIA = 24 * HORA;
        static const std::vector<Opcao> o = {
            {"log.nivel", "info", 0, 0, {"erro", "aviso", "info", "detalhe"}, "o que é escrito no log: este nível e os mais graves"},
            {"log.modulos", Json::object(), 0, 0, {}, "nível próprio de um módulo, por exemplo {\"xp\": \"detalhe\"}"},
            {"log.ue4ss", true, 0, 0, {}, "escrever também no UE4SS.log; false = só os erros e avisos vão para lá"},
            {"log.arquivo", true, 0, 0, {}, "gravar em logs/, um arquivo por módulo e por dia; false desliga também os registros"},
            {"log.registros", true, 0, 0, {}, "gravar os registros em logs/registros/; false desliga também as ações registro.*"},
            {"log.pasta", "logs", 0, 0, {}, "onde gravar: dentro da pasta do AladoCore, ou um caminho que começa com /"},
            {"log.formato", "texto", 0, 0, {"texto", "json"}, "formato das linhas em logs/"},
            {"log.guardar", "14d", DIA, 3650 * DIA, {}, "apagar os arquivos de log e de registro mais velhos que isto; conta dias inteiros", true, "log.dias", DIA},
            {"log.max_mb", 50, 1, 10000, {}, "tamanho máximo de cada arquivo por dia"},
            {"log.repetidas", "10s", 0, HORA, {}, "juntar a mesma linha repetida dentro deste tempo; \"0s\" = não juntar", true, "log.repetidas_s", SEG},
            {"log.memoria", 500, 0, 10000, {}, "quantas linhas ficam na memória para a ação log.ler"},
            {"log.ler_max_kb", 1024, 16, 65536, {}, "quanto do fim do arquivo do dia a ação registro.ler olha"},
            {"log.esconder", Json::array({"senha", "token", "password", "secret"}), 0, 0, {}, "campos que aparecem como *** no log e nos registros"},
            {"log.eventos", vazia, 0, 0, {}, "eventos gravados em logs/registros/, por exemplo [\"chat.*\", \"jogador.*\"]"},
            {"log.acoes", true, 0, 0, {}, "escrever cada ação pedida pela API: quem pediu, o quê e o resultado (também em logs/registros/api)"},
            {"jogadores.ativo", true, 0, 0, {}, "ações de jogador: listar, ver, buscar, desmontar e renomear. Quase todo módulo usa jogador.ver"},
            {"jogadores.intervalo", "1s", 250, MIN, {}, "de quanto em quanto tempo ver quem entrou, carregou e saiu", true, "jogadores.intervalo_ms", 1},
            {"guildas.ativo", true, 0, 0, {}, "ações guilda.*"},
            {"pals.ativo", true, 0, 0, {}, "ações de Pals: pal.buscar, jogador.time, jogador.caixa e jogador.recolher_pal"},
            {"progresso.ativo", true, 0, 0, {}, "ações de XP, nível e atributos"},
            {"lua.ligado", true, 0, 0, {}, "deixar mods Lua chamarem as ações e lerem os eventos"},
            {"lua.biblioteca", true, 0, 0, {}, "pôr a biblioteca em Mods/shared/alado/ quando o servidor liga; false = você cuida dela"},
            {"lua.permissoes", Json::array({"*"}), 0, 0, {}, "ações que o Lua pode chamar"},
            {"lua.eventos", Json::array({"*"}), 0, 0, {}, "eventos que o Lua pode ler, por exemplo [\"jogador.*\"]"},
            {"eventos.guardar", 2000, 100, 100000, {}, "quantos eventos ficam na memória para a API e o Lua lerem"},
            {"eventos.desligados", vazia, 0, 0, {}, "eventos que não devem acontecer, por exemplo [\"chat.*\"]"},
            {"ganchos.desligados", vazia, 0, 0, {}, "ganchos a desligar: \"modulo\" ou \"modulo:NomeDaFuncao\""},
            {"ganchos.ordem", Json::object(), 0, 0, {}, "mudar a ordem de um módulo dentro da fase, por exemplo {\"modulo\": 5}"},
            {"itens.ativo", true, 0, 0, {}, "ações item.* e jogador.inventario"},
            {"itens.somente_da_tabela", false, 0, 0, {}, "recusar item que não está na tabela de itens, mesmo se o jogo conhecer"},
            {"itens.bloqueados", vazia, 0, 0, {}, "ids de item que nenhuma ação pode dar"},
            {"tabelas.itens", "tabelas/itens.json", 0, 0, {}, "nomes dos itens: um arquivo da pasta do AladoCore, ou um caminho que começa com /; \"\" = sem nomes e sem item.buscar"},
            {"tabelas.pals", "tabelas/pals.json", 0, 0, {}, "nomes dos Pals; \"\" = sem nomes e sem pal.buscar"},
            {"tabelas.passivas", "tabelas/passivas.json", 0, 0, {}, "nomes das passivas; \"\" = só os ids"},
            {"tabelas.idioma", "pt", 0, 0, {"pt", "en"}, "idioma de \"nome\" nos itens e nos Pals; \"nome_en\" vem sempre"},
            {"mensagem.ativo", true, 0, 0, {}, "ações mensagem.*; false deixa os módulos sem falar com os jogadores"},
            {"mensagem.max_caracteres", 80, 20, 200, {}, "tamanho de cada pedaço do aviso privado (o jogo corta texto longo)"},
            {"mensagem.sem_emoji", true, 0, 0, {}, "tirar emoji, que o cliente não mostra"},
            {"mensagem.prioridade", 2, 1, 2, {}, "destaque do aviso privado: 1 normal, 2 importante"},
            {"mensagem.espera", "2min", 0, 10 * MIN, {}, "quanto esperar o jogador terminar de carregar para entregar o aviso; \"0s\" = não esperar", true, "mensagem.espera_s", SEG},
            {"teleporte.ativo", true, 0, 0, {}, "ações jogador.teleportar e jogador.ponto_seguro"},
            {"teleporte.montado", "desmontar", 0, 0, {"desmontar", "recusar"}, "teleporte de quem está montado: fazer descer antes, ou recusar"},
            {"teleporte.espera_desmontar", "3s", 500, 10 * SEG, {}, "quanto esperar o jogador descer da montaria antes de teleportar", true, "teleporte.espera_desmontar_ms", 1},
            {"teleporte.intervalo", "10s", 3 * SEG, MIN, {}, "depois de um teleporte, quanto esperar para aceitar outro do mesmo jogador; dois encavalados prendem o jogador na tela de carregamento", true, "teleporte.intervalo_ms", 1},
            {"horario.ativo", true, 0, 0, {}, "ações mundo.horario e mundo.mudar_horario"},
            {"taxas.ativo", true, 0, 0, {}, "ações mundo.taxas e mundo.mudar_taxa"},
            {"taxas.juntar", "multiplicar", 0, 0, {"multiplicar", "maior"}, "dois pedidos na mesma taxa: multiplicar um pelo outro, ou valer só o maior aumento"},
            {"taxas.maximo", 10, 1, 100, {}, "o maior multiplicador que uma taxa pode ter, com todos os pedidos juntos"},

            {"api.ligada", false, 0, 0, {}, "abrir a API HTTP"},
            {"api.endereco", "127.0.0.1", 0, 0, {}, "onde escutar; 127.0.0.1 = só esta máquina"},
            {"api.porta", 8213, 1, 65535, {}, "porta TCP"},
            {"api.ips", vazia, 0, 0, {}, "só aceitar estes IPs (vazio = qualquer um que alcance o endereço)"},
            {"api.atras_de_proxy", false, 0, 0, {}, "usar o último IP do X-Forwarded-For; ligue só com um nginx seu na frente"},
            {"api.threads", 8, 2, 64, {}, "quantos pedidos são atendidos ao mesmo tempo"},
            {"api.fila_max", 200, 1, 10000, {}, "quantos pedidos podem esperar a vez no jogo"},
            {"api.por_quadro", 20, 1, 1000, {}, "quantos pedidos o jogo executa por quadro"},
            {"api.espera", "5s", 500, MIN, {}, "quanto o cliente espera a resposta", true, "api.espera_ms", 1},
            {"api.conexao_parada", "5s", SEG, MIN, {}, "fechar a conexão que fica este tempo sem mandar nem receber nada", true},
            {"api.corpo_max_kb", 64, 1, 4096, {}, "tamanho máximo do pedido"},
            {"api.limite_por_minuto", 240, 1, 100000, {}, "pedidos por minuto de cada usuário"},
            {"api.eventos.ativo", true, 0, 0, {}, "a rota GET /v1/eventos"},
            {"api.eventos.espera_max", "30s", 0, MIN, {}, "o máximo do espera_s que o cliente pede nessa rota", true},
            {"api.login.validade", "12h", MIN, 365 * DIA, {}, "validade do token do login", true, "api.token_minutos", MIN},
            {"api.login.sessoes", 1000, 1, 100000, {}, "quantos tokens valem ao mesmo tempo; passou disso, sai o que está mais perto de vencer"},
            {"api.login.tentativas", 5, 1, 100, {}, "senhas erradas seguidas antes de bloquear"},
            {"api.login.bloqueio", "1min", 5 * SEG, DIA, {}, "tempo do bloqueio", true, "api.login.bloqueio_s", SEG},
            {"api.pedidos.guardar", "30d", DIA, 3650 * DIA, {}, "por quanto tempo lembrar os ids já executados; conta dias inteiros", true, "api.pedidos.guardar_dias", DIA},
            {"api.usuarios", vazia, 0, 0, {}, "quem entra na API, com que senha e o que pode pedir"},

            {"acoes", Json::object(), 0, 0, {}, "ajuste de qualquer ação, do core ou de um módulo, ou de um grupo (\"item.*\")"},
        };
        return o;
    }

    std::string variavel_de_ambiente(const Opcao& o) { return variavel_de_ambiente(std::string(o.chave)); }
    std::string variavel_de_ambiente(const std::string& chave)
    {
        std::string s = "ALADO_" + chave;
        for (char& c : s) c = c == '.' ? '_' : (c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c);
        return s;
    }

    // O formato do tempo só vai até o segundo: menos que isso só pelo nome antigo, em milissegundos
    static std::string tempo_ms(double ms)
    {
        const auto n = static_cast<int64_t>(ms);
        return n % 1000 ? std::to_string(n) + " ms" : "\"" + tempo::escrever(n / 1000) + "\"";
    }

    std::string limites(const Opcao& o)
    {
        const auto n = [](double v) { return std::to_string(static_cast<long long>(v)); };
        if (o.tempo) return tempo_ms(std::max(o.min, o.min > 0 ? 1000.0 : 0.0)) + " a " + tempo_ms(o.max);
        if (o.min != o.max) return n(o.min) + " a " + n(o.max);
        std::string r;
        for (const auto& v : o.valores) r += (r.empty() ? "" : ", ") + v;
        return r;
    }

    bool ler_json(const std::string& caminho, Json& saida, std::string& motivo)
    {
        std::ifstream f(caminho);
        if (!f)
        {
            motivo = "não existe";
            return false;
        }
        try
        {
            saida = Json::parse(f, nullptr, true, true);
            return true;
        }
        catch (const Json::exception& e)
        {
            motivo = e.what();
            return false;
        }
    }

    bool gravar(const std::string& caminho, const std::string& conteudo, int modo, std::string& motivo)
    {
        const std::string novo = caminho + ".novo";
        const int fd = ::open(novo.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, modo);
        if (fd < 0)
        {
            motivo = std::strerror(errno);
            return false;
        }
        ::fchmod(fd, static_cast<mode_t>(modo));
        size_t feito = 0;
        bool ok = true;
        while (ok && feito < conteudo.size())
        {
            const ssize_t n = ::write(fd, conteudo.data() + feito, conteudo.size() - feito);
            if (n > 0) feito += static_cast<size_t>(n);
            else if (errno != EINTR) ok = false;
        }
        ok = ok && ::fsync(fd) == 0;
        if (!ok) motivo = std::strerror(errno);
        ::close(fd);
        if (ok && ::rename(novo.c_str(), caminho.c_str()) != 0)
        {
            motivo = std::strerror(errno);
            ok = false;
        }
        if (!ok) ::unlink(novo.c_str());
        return ok;
    }

    namespace
    {
        const char* nome_do_tipo(const Json& j)
        {
            if (j.is_boolean()) return "true ou false";
            if (j.is_number()) return "um número inteiro";
            if (j.is_string()) return "um texto";
            if (j.is_array()) return "uma lista de textos";
            return "um objeto";
        }

        // Motivo da recusa, ou vazio se o valor serve
        std::string conferir(const Opcao& o, const Json& v)
        {
            const bool mesmo = o.padrao.is_boolean() ? v.is_boolean()
                               : o.padrao.is_number() ? v.is_number_integer()
                               : o.padrao.is_string() ? v.is_string()
                               : o.padrao.is_array()  ? v.is_array() && std::all_of(v.begin(), v.end(), [&](const Json& x) { return x.is_string() || std::strcmp(o.chave, "api.usuarios") == 0; })
                                                      : v.is_object();
            if (!mesmo) return std::string("esperava ") + nome_do_tipo(o.padrao);
            if (v.is_number() && o.min != o.max && (v.get<double>() < o.min || v.get<double>() > o.max))
                return "tem de ficar entre " + std::to_string(static_cast<long long>(o.min)) + " e " + std::to_string(static_cast<long long>(o.max));
            if (v.is_string() && !o.valores.empty() && std::find(o.valores.begin(), o.valores.end(), v.get<std::string>()) == o.valores.end())
            {
                std::string s = "aceita só";
                for (const auto& x : o.valores) s += " " + x;
                return s;
            }
            return {};
        }

        bool do_ambiente(const Opcao& o, const std::string& texto, Json& v)
        {
            if (o.padrao.is_string())
            {
                v = texto;
                return true;
            }
            if (o.padrao.is_boolean() && (texto == "1" || texto == "0"))
            {
                v = texto == "1";
                return true;
            }
            v = Json::parse(texto, nullptr, false);
            if (v.is_discarded() && o.padrao.is_array()) // a,b,c
            {
                v = Json::array();
                std::stringstream s(texto);
                for (std::string p; std::getline(s, p, ',');)
                    if (!p.empty()) v.push_back(p);
            }
            return !v.is_discarded();
        }

        struct Tempo { Json valor; int64_t ms; };

        // O valor de uma opção de tempo, no nome de agora ("espera": "2min") ou no da 1.0.0 ("espera_s": 120). Motivo da recusa, ou vazio
        std::string ler_tempo(const Opcao& o, bool nome_antigo, const Json& v, Tempo& r)
        {
            int64_t s = 0;
            if (nome_antigo && v.is_number_integer())
            {
                const double n = v.get<double>();
                if (n * o.unidade_ms < o.min || n * o.unidade_ms > o.max)
                    return std::string(o.antiga) + " tem de ficar entre " + std::to_string(static_cast<long long>(o.min / o.unidade_ms)) + " e " + std::to_string(static_cast<long long>(o.max / o.unidade_ms));
                r.ms = static_cast<int64_t>(n * o.unidade_ms);
                r.valor = r.ms % 1000 ? v : Json(tempo::escrever(r.ms / 1000));
                return {};
            }
            if (const std::string m = tempo::conferir(nome_antigo ? o.antiga : o.chave, v, s); !m.empty()) return m;
            if (static_cast<double>(s) * 1000 < o.min || static_cast<double>(s) * 1000 > o.max) return std::string(nome_antigo ? o.antiga : o.chave) + " tem de ficar entre " + tempo_ms(o.min) + " e " + tempo_ms(o.max);
            r = {v, s * 1000};
            return {};
        }

        const Json* achar(const Json& j, const std::string& chave)
        {
            const Json* no = &j;
            std::stringstream partes(chave);
            for (std::string p; no && std::getline(partes, p, '.');) no = no->is_object() && no->contains(p) ? &(*no)[p] : nullptr;
            return no;
        }

        // Chaves que nenhuma opção usa: quase sempre erro de digitação
        void desconhecidas(const Json& j, const std::string& prefixo, std::vector<std::string>& avisos)
        {
            if (!j.is_object()) return;
            for (const auto& [k, v] : j.items())
            {
                const std::string chave = prefixo + k;
                bool exata = false, caminho = false;
                for (const auto& o : opcoes())
                {
                    for (const char* c : {o.chave, o.antiga})
                    {
                        if (!c) continue;
                        if (chave == c) exata = true;
                        if (std::string(c).rfind(chave + ".", 0) == 0) caminho = true;
                    }
                }
                if (exata) continue;
                if (caminho) desconhecidas(v, chave + ".", avisos);
                else avisos.push_back("config.json: não conheço a opção " + chave);
            }
        }
    }

    void Config::carregar(const std::string& caminho, const Ambiente& ambiente)
    {
        valores_.clear();
        ms_.clear();
        avisos_.clear();
        antigas_.clear();
        Json j;
        std::string motivo;
        if (!ler_json(caminho, j, motivo) || !j.is_object())
        {
            avisos_.push_back("config.json: " + (motivo.empty() ? "tem de ser um objeto { }" : motivo) + ". Usando o padrão em tudo");
            j = Json::object();
        }
        desconhecidas(j, "", avisos_);
        for (const auto& o : opcoes())
        {
            if (o.tempo)
            {
                Tempo t;
                ler_tempo(o, false, o.padrao, t);
                const auto usar = [&](bool antigo, const Json& v, const std::string& onde) {
                    Tempo novo;
                    if (const std::string m = ler_tempo(o, antigo, v, novo); !m.empty()) return avisos_.push_back(onde + ": " + m + ". Usando " + t.valor.dump());
                    t = std::move(novo);
                    if (antigo && onde == "config.json" && t.ms % 1000 == 0) antigas_.push_back("\"" + std::string(o.antiga) + "\": " + v.dump() + " se escreve \"" + o.chave + "\": " + t.valor.dump());
                };
                const Json *novo = achar(j, o.chave), *velho = o.antiga ? achar(j, o.antiga) : nullptr;
                if (novo && velho) avisos_.push_back(std::string("config.json: ") + o.chave + " e " + o.antiga + " juntas: vale " + o.chave + "; apague a outra");
                if (novo) usar(false, *novo, "config.json");
                else if (velho) usar(true, *velho, "config.json");
                for (const char* c : {o.antiga, o.chave}) // as duas: ganha a de nome novo
                {
                    const std::string var = c ? variavel_de_ambiente(std::string(c)) : "";
                    const char* x = c && ambiente ? ambiente(var.c_str()) : nullptr;
                    if (!x || !*x) continue;
                    Json v = Json::parse(x, nullptr, false);
                    usar(c == o.antiga, v.is_number() ? v : Json(x), var);
                }
                ms_[o.chave] = t.ms;
                valores_[o.chave] = std::move(t.valor);
                continue;
            }
            Json valor = o.padrao;
            if (const Json* no = achar(j, o.chave))
            {
                if (const std::string m = conferir(o, *no); m.empty()) valor = *no;
                else avisos_.push_back("config.json: " + std::string(o.chave) + " " + m + ". Usando " + o.padrao.dump());
            }
            const std::string var = variavel_de_ambiente(o);
            if (const char* t = ambiente ? ambiente(var.c_str()) : nullptr; t && *t)
            {
                Json v;
                const std::string m = do_ambiente(o, t, v) ? conferir(o, v) : std::string("não entendi o valor");
                if (m.empty()) valor = std::move(v);
                else avisos_.push_back(var + ": " + m + ". Usando " + (std::strcmp(o.chave, "api.usuarios") == 0 ? "o do config.json" : valor.dump()));
            }
            valores_[o.chave] = std::move(valor);
        }
    }

    const Json& Config::valor(const std::string& chave) const
    {
        static const Json nada;
        const auto i = valores_.find(chave);
        return i == valores_.end() ? nada : i->second;
    }

    int64_t Config::ms(const std::string& chave) const
    {
        const auto i = ms_.find(chave);
        return i == ms_.end() ? 0 : i->second;
    }
}
