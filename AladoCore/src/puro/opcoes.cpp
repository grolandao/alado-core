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

namespace alado
{
    const std::vector<Opcao>& opcoes()
    {
        static const Json vazia = Json::array();
        static const std::vector<Opcao> o = {
            {"log.nivel", "info", 0, 0, {"erro", "aviso", "info", "detalhe"}, "o que é escrito no log: este nível e os mais graves"},
            {"log.modulos", Json::object(), 0, 0, {}, "nível próprio de um módulo, por exemplo {\"xp\": \"detalhe\"}"},
            {"log.arquivo", true, 0, 0, {}, "gravar também em logs/, um arquivo por módulo e por dia (o UE4SS.log recebe sempre)"},
            {"log.pasta", "logs", 0, 0, {}, "onde gravar: dentro da pasta do AladoCore, ou um caminho que começa com /"},
            {"log.formato", "texto", 0, 0, {"texto", "json"}, "formato das linhas em logs/"},
            {"log.dias", 14, 1, 3650, {}, "apagar os arquivos de log mais velhos que isto"},
            {"log.max_mb", 50, 1, 10000, {}, "tamanho máximo de cada arquivo por dia"},
            {"log.repetidas_s", 10, 0, 3600, {}, "juntar a mesma linha repetida dentro deste tempo (0 = não juntar)"},
            {"log.memoria", 500, 0, 10000, {}, "quantas linhas ficam na memória para a ação log.ler"},
            {"log.esconder", Json::array({"senha", "token", "password", "secret"}), 0, 0, {}, "campos que aparecem como *** no log e nos registros"},
            {"log.eventos", vazia, 0, 0, {}, "eventos gravados em logs/registros/, por exemplo [\"chat.*\", \"jogador.*\"]"},
            {"log.acoes", true, 0, 0, {}, "escrever cada ação pedida pela API: quem pediu, o quê e o resultado (também em logs/registros/api)"},
            {"jogadores.intervalo_ms", 1000, 250, 60000, {}, "de quanto em quanto tempo ver quem entrou, carregou e saiu"},
            {"lua.ligado", true, 0, 0, {}, "deixar mods Lua chamarem as ações"},
            {"lua.permissoes", Json::array({"*"}), 0, 0, {}, "ações que o Lua pode chamar"},
            {"eventos.guardar", 2000, 100, 100000, {}, "quantos eventos ficam na memória para a API e o Lua lerem"},
            {"eventos.desligados", vazia, 0, 0, {}, "eventos que não devem acontecer, por exemplo [\"chat.*\"]"},
            {"ganchos.desligados", vazia, 0, 0, {}, "ganchos a desligar: \"modulo\" ou \"modulo:NomeDaFuncao\""},
            {"ganchos.ordem", Json::object(), 0, 0, {}, "mudar a ordem de um módulo dentro da fase, por exemplo {\"modulo\": 5}"},
            {"itens.somente_da_tabela", false, 0, 0, {}, "recusar item que não está em tabelas/itens.json, mesmo se o jogo conhecer"},
            {"itens.bloqueados", vazia, 0, 0, {}, "ids de item que nenhuma ação pode dar"},
            {"mensagem.max_caracteres", 80, 20, 200, {}, "tamanho de cada pedaço do aviso privado (o jogo corta texto longo)"},
            {"mensagem.sem_emoji", true, 0, 0, {}, "tirar emoji, que o cliente não mostra"},
            {"mensagem.prioridade", 2, 1, 2, {}, "destaque do aviso privado: 1 normal, 2 importante"},
            {"mensagem.espera_s", 120, 0, 600, {}, "quanto esperar o jogador terminar de carregar para entregar o aviso"},
            {"teleporte.espera_desmontar_ms", 3000, 500, 10000, {}, "quanto esperar o jogador descer da montaria antes de teleportar"},
            {"teleporte.intervalo_ms", 10000, 3000, 60000, {}, "depois de um teleporte, quanto esperar para aceitar outro do mesmo jogador; dois encavalados prendem o jogador na tela de carregamento"},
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
            {"api.espera_ms", 5000, 500, 60000, {}, "quanto o cliente espera a resposta"},
            {"api.corpo_max_kb", 64, 1, 4096, {}, "tamanho máximo do pedido"},
            {"api.limite_por_minuto", 240, 1, 100000, {}, "pedidos por minuto de cada usuário"},
            {"api.token_minutos", 720, 1, 525600, {}, "validade do token do login"},
            {"api.login.tentativas", 5, 1, 100, {}, "senhas erradas seguidas antes de bloquear"},
            {"api.login.bloqueio_s", 60, 5, 86400, {}, "tempo do bloqueio"},
            {"api.pedidos.guardar_dias", 30, 1, 3650, {}, "por quantos dias lembrar os ids já executados"},
            {"api.usuarios", vazia, 0, 0, {}, "quem entra na API, com que senha e o que pode pedir"},

            {"acoes", Json::object(), 0, 0, {}, "ajuste de qualquer ação, do core ou de um módulo"},
        };
        return o;
    }

    std::string variavel_de_ambiente(const Opcao& o)
    {
        std::string s = std::string("ALADO_") + o.chave;
        for (char& c : s) c = c == '.' ? '_' : (c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c);
        return s;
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
                    if (chave == o.chave) exata = true;
                    if (std::string(o.chave).rfind(chave + ".", 0) == 0) caminho = true;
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
        avisos_.clear();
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
            Json valor = o.padrao;
            const Json* no = &j;
            std::stringstream partes(o.chave);
            for (std::string p; no && std::getline(partes, p, '.');) no = no->is_object() && no->contains(p) ? &(*no)[p] : nullptr;
            if (no)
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
                else avisos_.push_back(var + ": " + m + ". Usando " + valor.dump());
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
}
