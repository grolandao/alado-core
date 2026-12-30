#include "carregador.hpp"

#include <algorithm>
#include <chrono>
#include <deque>
#include <map>
#include <memory>
#include <optional>

#include <dlfcn.h>
#include <sys/stat.h>

#include "alado/alado.h"
#include "jogo/ganchos.hpp"
#include "jogo/jogadores.hpp"
#include "puro/modulos.hpp"

struct AladoModulo
{
    std::string nome, versao, pasta, config;
    std::vector<std::string> precisa;
    bool api = true, iniciando = false, ligado = false;
    AladoIniciarFn iniciar = nullptr;
};

namespace alado::carregador
{
    using namespace ue;

    namespace
    {
        std::optional<Ambiente> g;
        std::deque<AladoModulo> g_modulos; // deque: o endereço é a identidade do módulo
        Json g_fora = Json::array();
        std::map<std::string, std::pair<uint32_t, const void*>> g_servicos;
        std::map<std::string, std::string> g_dono_servico;

        // --- Relógio ---
        struct Tarefa { int32_t id; std::string dono; double quando, cada; std::function<void()> f; };
        std::vector<Tarefa> g_tarefas;
        int32_t g_id = 0;
        double g_agora = 0;

        int32_t agendar(const std::string& dono, uint32_t ms, bool repetir, std::function<void()> f)
        {
            if (repetir && ms < 10) ms = 10;
            if (++g_id <= 0) g_id = 1;
            g_tarefas.push_back({g_id, dono, g_agora + ms, repetir ? static_cast<double>(ms) : 0, std::move(f)});
            return g_id;
        }

        const char* seguro(const char* t) { return t ? t : ""; }

        // --- O contrato -----------------------------------------------------------------------------------

        void c_log(AladoModulo* m, int32_t n, const char* t) { g->log(static_cast<Nivel>(std::clamp(n, 0, 3)), m->nome, seguro(t)); }
        int32_t c_registrar(AladoModulo* m, const char* tipo, const char* dados)
        {
            Json d = Json::parse(seguro(dados), nullptr, false);
            if (!d.is_discarded() && g->registrar(seguro(tipo), m->nome, std::move(d))) return 1;
            g->log(Nivel::erro, m->nome, "registro " + std::string(seguro(tipo)) + " recusado: use um tipo em minúsculas e dados em JSON");
            return 0;
        }
        const char* c_config(AladoModulo* m) { return m->config.c_str(); }
        const char* c_pasta(AladoModulo* m) { return m->pasta.c_str(); }

        void guardar_resposta(void* para, int32_t codigo, const char* json)
        {
            auto* r = static_cast<Resposta*>(para);
            Json j = Json::parse(seguro(json), nullptr, false);
            r->codigo = codigo >= 200 && codigo <= 599 ? codigo : 500;
            r->corpo = j.is_object() ? std::move(j) : Json{{"dados", nullptr}};
        }

        int32_t c_acao_criar(AladoModulo* m, const char* nome, const char* definicao, AladoAcaoFn f, void* meu)
        {
            const std::string erro = !f ? "sem função" : g->acoes.criar(seguro(nome), m->nome, seguro(definicao), m->api, [f, meu](const Json& d, const Origem& quem) {
                Resposta r = Resposta::falha(500, "sem_resposta", "o módulo não respondeu");
                f(texto_json(d).c_str(), quem.texto().c_str(), &guardar_resposta, &r, meu);
                return r;
            });
            if (erro.empty()) return 1;
            g->log(Nivel::erro, m->nome, "ação " + std::string(seguro(nome)) + " recusada: " + erro);
            return 0;
        }

        int32_t c_acao_chamar(AladoModulo* m, const char* nome, const char* dados, AladoDevolver receber, void* para)
        {
            static int fundo = 0; // ação que chama ação que chama ação...
            const Json d = Json::parse(seguro(dados), nullptr, false);
            Resposta r = Resposta::falha(500, "circulo", "ações demais, uma dentro da outra");
            if (fundo < 16)
            {
                ++fundo;
                r = g->acoes.executar(seguro(nome), d, {Origem::modulo, m->nome, {}}, g_agora);
                --fundo;
            }
            if (receber) receber(para, r.codigo, texto_json(r.corpo).c_str());
            return r.codigo;
        }

        int32_t c_evento_ouvir(AladoModulo* m, const char* nome, AladoEventoFn f, void* meu)
        {
            if (!f || !nome) return 0;
            g->eventos.ouvir(m->nome, nome, [f, meu](const std::string& n, const Json& d) { f(n.c_str(), texto_json(d).c_str(), meu); });
            return 1;
        }
        int32_t c_evento_emitir(AladoModulo* m, const char* nome, const char* dados)
        {
            const Json d = Json::parse(seguro(dados), nullptr, false);
            const std::string n = seguro(nome);
            if (d.is_discarded() || n.empty() || n.find('.') == std::string::npos || n.size() > 64)
            {
                g->log(Nivel::erro, m->nome, "evento " + n.substr(0, 64) + " recusado: use grupo.nome e dados em JSON");
                return 0;
            }
            return g->eventos.emitir(n, d, agora_unix_ms());
        }

        int32_t c_servico_publicar(AladoModulo* m, const char* nome, uint32_t versao, const void* tabela)
        {
            if (!nome || !tabela || !g_servicos.emplace(nome, std::pair{versao, tabela}).second) return 0;
            g_dono_servico[nome] = m->nome;
            return 1;
        }
        const void* c_servico_achar(AladoModulo*, const char* nome, uint32_t versao)
        {
            const auto i = g_servicos.find(seguro(nome));
            return i != g_servicos.end() && i->second.first == versao ? i->second.second : nullptr;
        }

        int32_t c_a_cada(AladoModulo* m, uint32_t ms, AladoTempoFn f, void* meu) { return f ? agendar(m->nome, ms, true, [f, meu] { f(meu); }) : 0; }
        int32_t c_depois(AladoModulo* m, uint32_t ms, AladoTempoFn f, void* meu) { return f ? agendar(m->nome, ms, false, [f, meu] { f(meu); }) : 0; }
        void c_parar(AladoModulo* m, int32_t id)
        {
            for (auto& t : g_tarefas)
                if (t.id == id && t.dono == m->nome) t.f = nullptr; // sai da lista no próximo tique
        }

        int32_t c_gancho(AladoModulo* m, const char* funcao, int32_t fase, int32_t ordem, AladoGanchoFn f, void* meu)
        {
            const std::string erro = !f ? "sem função" : !m->iniciando ? "gancho só pode ser criado ao iniciar" : ganchos::criar(m->nome, seguro(funcao), fase, ordem, [f, meu](AladoChamada* c) { f(c, meu); });
            if (erro.empty()) return 1;
            g->log(Nivel::aviso, m->nome, "gancho em " + std::string(seguro(funcao)) + " não ligou: " + erro);
            return 0;
        }

        RC::Unreal::FProperty* propriedade(const AladoChamada* c, const char* nome)
        {
            auto* f = c ? static_cast<UFunction*>(c->funcao) : nullptr;
            return f && nome ? f->GetPropertyByNameInChain(para_utf16(nome).c_str()) : nullptr;
        }
        void* c_parametro(const AladoChamada* c, const char* nome, int32_t* tamanho)
        {
            auto* p = propriedade(c, nome);
            if (!p || !c->parametros) return nullptr;
            if (tamanho) *tamanho = p->GetSize();
            return static_cast<uint8_t*>(c->parametros) + p->GetOffset_Internal();
        }
        int32_t c_parametro_texto(const AladoChamada* c, const char* nome, char* destino, int32_t cabe)
        {
            auto* p = propriedade(c, nome);
            if (!p || !c->parametros || texto(p->GetClass().GetName()) != "StrProperty") return -1;
            const std::string s = texto(campo<Lista>(c->parametros, p->GetOffset_Internal()));
            if (destino && cabe > 0)
            {
                const size_t n = std::min(s.size(), static_cast<size_t>(cabe - 1));
                std::memcpy(destino, s.data(), n);
                destino[n] = 0;
            }
            return static_cast<int32_t>(s.size());
        }

        int32_t c_uid_de(void* objeto, char destino[33])
        {
            const std::string u = jogadores::uid_de(static_cast<UObject*>(objeto));
            if (u.size() != 32) return 0;
            std::memcpy(destino, u.c_str(), 33);
            return 1;
        }
        void* c_objeto(const char* uid, int32_t qual)
        {
            jogadores::Jogador j;
            if (!jogadores::ler(jogadores::estado(seguro(uid)), j)) return nullptr;
            return qual == ALADO_PLAYERSTATE ? j.estado : qual == ALADO_CONTROLE ? j.controle : qual == ALADO_CORPO ? j.corpo : nullptr;
        }

        const AladoApi g_api = {ALADO_CONTRATO, sizeof(AladoApi), c_log, c_registrar, c_config, c_pasta, c_acao_criar, c_acao_chamar, c_evento_ouvir, c_evento_emitir, c_servico_publicar,
                                c_servico_achar, c_a_cada, c_depois, c_parar, c_gancho, c_parametro, c_parametro_texto, c_uid_de, c_objeto};

        // --- Carga ------------------------------------------------------------------------------------------

        void fora(const std::string& quem, const std::string& motivo)
        {
            g_fora.push_back({{"modulo", quem}, {"motivo", motivo}});
            g->log(Nivel::aviso, "core", "módulo " + quem + " desligado: " + motivo);
            g->eventos.emitir("modulo.desligado", {{"modulo", quem}, {"motivo", motivo}}, agora_unix_ms());
        }

        bool abrir(const EntradaDeModulo& e, AladoModulo& m, std::string& motivo)
        {
            const std::string so = e.pasta + "/modulo.so";
            struct stat s{};
            if (::stat(so.c_str(), &s) != 0) return motivo = "não achei " + so, false;
            if (s.st_mode & S_IWOTH) return motivo = "qualquer usuário da máquina pode trocar o modulo.so; tire a permissão (chmod o-w)", false;
            // RTLD_LOCAL: nome igual em dois módulos não se mistura. RTLD_NOW: símbolo que falta aparece aqui, e não no meio do jogo
            void* lib = ::dlopen(so.c_str(), RTLD_NOW | RTLD_LOCAL);
            if (!lib) return motivo = seguro(::dlerror()), false;
            const auto ficha = reinterpret_cast<AladoFichaFn>(::dlsym(lib, "alado_modulo_ficha"));
            m.iniciar = reinterpret_cast<AladoIniciarFn>(::dlsym(lib, "alado_modulo_iniciar"));
            const AladoFicha* f = ficha && m.iniciar ? ficha() : nullptr;
            if (!f) return motivo = "não é um módulo do alado-core", false;
            if (f->contrato != ALADO_CONTRATO) return motivo = "foi feito para o contrato " + std::to_string(f->contrato) + " e este core usa o " + std::to_string(ALADO_CONTRATO), false;
            m.nome = seguro(f->nome), m.versao = seguro(f->versao), m.precisa = separar(seguro(f->precisa)), m.api = e.api, m.pasta = e.pasta;
            if (m.nome.empty() || m.nome == "core" || m.nome.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-") != std::string::npos) return motivo = "nome de módulo inválido", false;
            Json c = Json::object();
            std::string erro;
            if (::stat((e.pasta + "/config.json").c_str(), &s) == 0 && (!ler_json(e.pasta + "/config.json", c, erro) || !c.is_object())) return motivo = "config.json: " + (erro.empty() ? "tem de ser um objeto { }" : erro), false;
            m.config = c.dump();
            return true;
        }
    }

    int64_t agora_unix_ms() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count(); }
    void depois(uint32_t ms, std::function<void()> f) { agendar("core", ms, false, std::move(f)); }

    void ligar(const Ambiente& a)
    {
        g.emplace(a);
        Json j;
        std::string motivo;
        std::vector<std::string> avisos;
        if (!ler_json(a.pasta_mod + "/modulos.json", j, motivo))
        {
            g->log(Nivel::aviso, "core", "modulos.json: " + motivo + ". Nenhum módulo ligado");
            return;
        }
        const auto entradas = ler_modulos(j, a.pasta_mod, avisos);
        for (const auto& x : avisos) g->log(Nivel::aviso, "core", x);
        std::vector<Ficha> fichas;
        std::map<std::string, AladoModulo*> por_nome;
        for (const auto& e : entradas)
        {
            const std::string curto = e.pasta.substr(e.pasta.rfind('/') + 1);
            if (!e.ativo) continue;
            AladoModulo m;
            if (!abrir(e, m, motivo)) { fora(m.nome.empty() ? curto : m.nome, motivo); continue; }
            if (por_nome.count(m.nome)) { fora(curto, "já há um módulo chamado " + m.nome); continue; }
            g_modulos.push_back(m);
            por_nome[m.nome] = &g_modulos.back();
            const auto* f = reinterpret_cast<AladoFichaFn>(::dlsym(::dlopen((e.pasta + "/modulo.so").c_str(), RTLD_NOW | RTLD_NOLOAD), "alado_modulo_ficha"))();
            fichas.push_back({m.nome, m.precisa, separar(seguro(f->usa))});
        }
        const Ordem ordem = ordenar(fichas);
        for (const auto& [n, m] : ordem.fora) fora(n, m);
        for (const auto& n : ordem.ligar)
        {
            AladoModulo& m = *por_nome[n];
            const auto falta = std::find_if(m.precisa.begin(), m.precisa.end(), [&](const std::string& p) { return !por_nome.count(p) || !por_nome[p]->ligado; });
            if (falta != m.precisa.end()) { fora(n, "precisa de " + *falta + ", que não ligou"); continue; }
            m.iniciando = true;
            m.ligado = m.iniciar(&g_api, &m) == 1;
            m.iniciando = false;
            if (!m.ligado) // desfaz o que ele já tinha pedido
            {
                g->acoes.remover_do_dono(n);
                g->eventos.remover_do_dono(n);
                ganchos::remover_do_dono(n);
                for (auto& t : g_tarefas) if (t.dono == n) t.f = nullptr;
                for (const auto& [s, d] : g_dono_servico) if (d == n) g_servicos.erase(s);
                fora(n, "não iniciou");
                continue;
            }
            g->log(Nivel::info, "core", "módulo " + n + " " + m.versao + " ligado");
            g->eventos.emitir("modulo.ligado", {{"modulo", n}, {"versao", m.versao}}, agora_unix_ms());
        }
    }

    void tique(double agora)
    {
        g_agora = agora;
        g_tarefas.erase(std::remove_if(g_tarefas.begin(), g_tarefas.end(), [](const Tarefa& t) { return !t.f; }), g_tarefas.end());
        for (size_t i = 0, n = g_tarefas.size(); i < n; ++i) // por índice: a tarefa pode criar outra
        {
            if (!g_tarefas[i].f || agora < g_tarefas[i].quando) continue;
            const auto f = g_tarefas[i].f;
            if (g_tarefas[i].cada > 0) g_tarefas[i].quando = std::max(g_tarefas[i].quando + g_tarefas[i].cada, agora); // atrasou muito: não corre atrás
            else g_tarefas[i].f = nullptr;
            f();
        }
    }

    Json estado()
    {
        Json l = Json::array();
        for (const auto& m : g_modulos)
            if (m.ligado) l.push_back({{"modulo", m.nome}, {"versao", m.versao}});
        return {{"ligados", std::move(l)}, {"desligados", g_fora}};
    }
}
