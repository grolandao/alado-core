#include "jogo/acoes_jogo.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <deque>
#include <map>
#include <optional>
#include <unordered_map>
#include <unordered_set>

#include "jogo/montador.hpp"
#include "jogo/pals.hpp"
#include "puro/modulos.hpp"

namespace alado::acoes_jogo
{
    using namespace ue;
    using jogadores::Jogador;
    using RC::Unreal::FString;

    namespace
    {
        std::optional<Ambiente> g;

        // --- Itens -------------------------------------------------------------------------------------

        struct Item { std::string id, pt, en; };
        std::vector<Item> g_itens;
        std::unordered_map<std::string, size_t> g_por_id; // id em minúsculas: o jogo não diferencia
        std::unordered_set<std::string> g_bloqueados;
        bool g_ingles = false; // tabelas.idioma
        UObject* g_util = nullptr;

        // Pergunta ao jogo: ele conhece este item? qual o tamanho da pilha?
        struct Pergunta { UFunction *gerente, *dados; int32_t g_ctx, g_volta, d_id, d_volta, pilha; } q{};
        bool jogo_conhece(const std::string& id, int* pilha = nullptr)
        {
            UObject* ctx = jogadores::mundo();
            Chamar a(q.gerente);
            if (!ctx || !a.por(q.g_ctx, ctx).em(g_util)) return false;
            const RC::Unreal::FName n_id(para_utf16(id).c_str(), RC::Unreal::FNAME_Find); // só procura: id inventado não vira nome no jogo
            if (n_id == RC::Unreal::FName()) return false;
            Chamar b(q.dados);
            if (!b.por(q.d_id, n_id).em(a.volta<UObject*>(q.g_volta))) return false;
            UObject* d = b.volta<UObject*>(q.d_volta);
            if (!vivo(d)) return false;
            if (pilha) *pilha = ler<int32_t>(d, q.pilha, 0);
            return true;
        }

        bool tipo_item(Json& v, Resposta& r)
        {
            if (!v.is_string()) return false;
            std::string id = v;
            if (id.empty() || id.size() > 100 || !std::all_of(id.begin(), id.end(), [](unsigned char c) { return c > 32 && c < 127; }))
            {
                r = Resposta::falha(400, "item_invalido", "use o id do item, por exemplo PalSphere");
                return false;
            }
            const auto i = g_por_id.find(minusculas(id));
            if (i != g_por_id.end()) id = g_itens[i->second].id;
            if ((i == g_por_id.end() && g->config.ligado("itens.somente_da_tabela")) || !jogo_conhece(id))
            {
                r = Resposta::falha(404, "item_desconhecido", "não existe o item " + id + "; procure com item.buscar");
                return false;
            }
            v = id;
            return true;
        }

        Json item_json(const Item& i) { return {{"id", i.id}, {"nome", i.pt.empty() || g_ingles ? i.en : i.pt}, {"nome_en", i.en}}; }

        // --- Jogador ------------------------------------------------------------------------------------

        bool tipo_jogador(Json& v, Resposta& r)
        {
            if (!v.is_string()) return false;
            const std::string t = v;
            std::string uid = t;
            for (char& c : uid) if (c >= 'a' && c <= 'f') c = static_cast<char>(c - 'a' + 'A');
            if (uid.size() == 32 && uid.find_first_not_of("0123456789ABCDEF") == std::string::npos)
            {
                v = uid;
                if (jogadores::estado(uid)) return true;
                r = Resposta::falha(409, "jogador_offline", "o jogador não está no servidor");
                return false;
            }
            std::vector<std::string> achados;
            for (const auto& j : jogadores::todos())
                if (j.nome == t) achados.push_back(j.uid);
            if (achados.size() == 1)
            {
                v = achados[0];
                return true;
            }
            r = achados.empty() ? Resposta::falha(409, "jogador_offline", "ninguém online com esse nome") : Resposta::falha(409, "jogador_repetido", "há mais de um jogador com esse nome; use o uid");
            return false;
        }

        struct Tele { UFunction *ir, *indo; int32_t comp, param, lugar, giro, indo_volta; } t{};
        // O jogo só diz "teleportando" um pouco depois do pedido. Dois pedidos seguidos passariam, e o cliente ficaria preso
        // na tela de carregamento até sair do servidor. Por isso o core também conta o tempo.
        using Relogio = std::chrono::steady_clock;
        std::unordered_map<std::string, Relogio::time_point> g_em_viagem; // uid -> até quando recusar outro
        void em_viagem(const std::string& uid, int a_mais_ms = 0)
        {
            const auto agora = Relogio::now();
            std::erase_if(g_em_viagem, [&](const auto& v) { return v.second <= agora; });
            g_em_viagem[uid] = agora + std::chrono::milliseconds(g->config.ms("teleporte.intervalo") + a_mais_ms);
        }
        bool jogo_teleportando(const Jogador& j)
        {
            Chamar c(t.indo);
            return c.em(ler<UObject*>(j.estado, t.comp, nullptr)) && c.volta<bool>(t.indo_volta);
        }
        std::optional<Resposta> ja_viajando(const Jogador& j)
        {
            const auto i = g_em_viagem.find(j.uid);
            if ((i == g_em_viagem.end() || i->second <= Relogio::now()) && !jogo_teleportando(j)) return {};
            return Resposta::falha(409, "ja_teleportando", "o jogador já está sendo teleportado");
        }

        bool teleportar(const Jogador& j, double x, double y, double z, double giro)
        {
            UObject* c = ler<UObject*>(j.estado, t.comp, nullptr);
            if (!vivo(c) || jogo_teleportando(j)) return false;
            struct Lugar { double x, y, z; } l{x, y, z};
            struct Quat { double x, y, z, w; } r{0, 0, std::sin(giro * M_PI / 360), std::cos(giro * M_PI / 360)};
            if (!Chamar(t.ir).por(t.param + t.lugar, l).por(t.param + t.giro, r).em(c)) return false;
            em_viagem(j.uid);
            return true;
        }

        UFunction* g_descer = nullptr;
        bool descer(const Jogador& j) { return Chamar(g_descer).em(j.controle); }

        // Montado: desce, espera ficar a pé e só então vai. Teleportar em cima da montaria já derrubou servidor
        void ir_depois(const std::string& uid, double x, double y, double z, double giro, int falta_ms)
        {
            g->depois(250, [=] {
                Jogador j;
                const auto acabou = [&](const char* motivo) {
                    g_em_viagem.erase(uid);
                    g->emitir("jogador.teleporte_falhou", {{"uid", uid}, {"motivo", motivo}});
                };
                if (!jogadores::ler(jogadores::estado(uid), j) || !j.controle) return acabou("saiu");
                if (!j.corpo || j.montado)
                {
                    if (falta_ms <= 250) return acabou("nao_desceu");
                    return ir_depois(uid, x, y, z, giro, falta_ms - 250);
                }
                if (!teleportar(j, x, y, z, giro)) return acabou("recusado");
                g->emitir("jogador.teleportou", {{"uid", uid}, {"x", x}, {"y", y}, {"z", z}});
            });
        }

        struct Pal { UFunction *qual, *punho, *guardar; int32_t volta, p_volta; } o{};
        // O componente é do Blueprint do controle: a posição só existe na classe de verdade
        UObject* bolsa_de_pals(const Jogador& j)
        {
            UObject* c = ler<UObject*>(j.controle, posicao(j.controle, u"BP_OtomoPalHolderComponent"), nullptr);
            return vivo(c) ? c : nullptr;
        }
        bool pal_fora(UObject* bolsa)
        {
            Chamar c(o.qual);
            return c.em(bolsa) && vivo(c.volta<UObject*>(o.volta));
        }

        // --- Inventário ---------------------------------------------------------------------------------

        struct Inv
        {
            UFunction *pegar, *por, *contar, *gerente, *conteiner, *mudou_id, *mudou_qtd, *mudou_vaga;
            int32_t p_volta, a_id, a_qtd, a_passiva, a_espera, a_avisar, a_volta, c_id, c_volta, info, g_ctx, g_volta, t_id, t_saida, t_volta, vagas, v_item, v_qtd, m_vaga;
        } n{};

        UObject* inventario(const Jogador& j)
        {
            Chamar c(n.pegar);
            UObject* i = c.em(j.estado) ? c.volta<UObject*>(n.p_volta) : nullptr;
            return vivo(i) ? i : nullptr;
        }
        int contar(UObject* inv, const std::string& id)
        {
            Chamar c(n.contar);
            return c.por(n.c_id, nome(id)).em(inv) ? c.volta<int32_t>(n.c_volta) : -1;
        }

        Resposta dar(const Json& d, const Origem&)
        {
            Jogador j;
            if (auto r = pegar(d, j)) return *r;
            const std::string id = d["item"];
            const int qtd = d["quantidade"];
            if (g_bloqueados.count(minusculas(id))) return Resposta::falha(403, "item_bloqueado", id + " está bloqueado neste servidor");
            UObject* inv = inventario(j);
            if (!inv) return sem_efeito("não achei o inventário");
            const int antes = contar(inv, id);
            Chamar c(n.por);
            c.por(n.a_id, nome(id)).por(n.a_qtd, int32_t{qtd}).por(n.a_passiva, false).por(n.a_espera, 0.0f).por(n.a_avisar, d["avisar"].get<bool>());
            if (!c.em(inv)) return sem_efeito("não consegui chamar o jogo");
            const int codigo = c.volta<uint8_t>(n.a_volta), depois = contar(inv, id);
            // Quem manda é a contagem; se ela não mudou, vale o que o jogo respondeu (0 = certo)
            const bool contou = antes >= 0 && depois > antes;
            const int entregue = contou ? std::min(qtd, depois - antes) : codigo == 0 ? qtd : 0;
            Json r{{"jogador", j.uid}, {"item", id}, {"pedido", qtd}, {"entregue", entregue}, {"faltou", qtd - entregue}, {"conferido", contou}};
            if (!entregue)
            {
                Resposta f = sem_efeito("o jogo não aceitou o item; o inventário pode estar cheio");
                f.corpo["dados"] = r;
                f.corpo["dados"]["codigo_do_jogo"] = codigo;
                return f;
            }
            return Resposta::certo(r);
        }

        // Os compartimentos do inventário, na ordem de FPalPlayerDataInventoryInfo
        const std::pair<const char*, int> PARTES[] = {{"comum", 0}, {"essencial", 2}, {"armas", 3}, {"armadura", 4}, {"comida", 5}};

        Resposta ver_inventario(const Json& d, const Origem&)
        {
            Jogador j;
            if (auto r = pegar(d, j)) return *r;
            UObject* inv = inventario(j);
            Chamar ger(n.gerente);
            if (!inv || !ger.por(n.g_ctx, j.estado).em(g_util)) return sem_efeito("não achei o inventário");
            UObject* gerente = ger.volta<UObject*>(n.g_volta);
            Json partes = Json::object();
            std::map<std::string, int> soma;
            for (const auto& [parte, qual] : PARTES)
            {
                if (d["parte"] != "tudo" && d["parte"] != parte) continue;
                Json& saida = partes[parte] = Json::array();
                Chamar c(n.conteiner);
                if (!c.por(n.t_id, ler<Guid>(inv, n.info + qual * 16, Guid{})).em(gerente) || !c.volta<bool>(n.t_volta)) continue;
                UObject* cont = c.volta<UObject*>(n.t_saida);
                const Lista* l = vivo(cont) ? campo<Lista>(cont, n.vagas) : nullptr;
                if (!l || !l->dados || l->quantos <= 0 || l->quantos > 1024) continue;
                for (int32_t i = 0; i < l->quantos; ++i)
                {
                    UObject* v = reinterpret_cast<UObject**>(l->dados)[i];
                    const int tem = vivo(v) ? ler<int32_t>(v, n.v_qtd, 0) : 0;
                    if (tem <= 0) continue;
                    const std::string id = texto(std::u16string(RC::Unreal::FName(*campo<RC::Unreal::FName>(v, n.v_item)).ToString()));
                    const auto t = g_por_id.find(minusculas(id));
                    saida.push_back({{"vaga", i + 1}, {"item", id}, {"nome", t == g_por_id.end() ? Json() : item_json(g_itens[t->second])["nome"]}, {"quantidade", tem}});
                    soma[id] += tem;
                }
            }
            return Resposta::certo({{"jogador", j.uid}, {"nome", j.nome}, {"partes", std::move(partes)}, {"total", soma}});
        }

        // O id de alguém pelo nome, ou por um pedaço dele. Quem está fora só aparece se tem guilda: é de lá que vem o nome
        Resposta buscar_jogador(const Json& d, const Origem&)
        {
            const std::string b = minusculas(d["texto"]);
            const size_t quantos = d["quantos"];
            std::map<std::string, Json> achados;
            const auto serve = [&](const std::string& uid, const std::string& nome_) { return minusculas(nome_).find(b) != std::string::npos || minusculas(uid) == b; };
            for (const auto& j : jogadores::todos())
                if (serve(j.uid, j.nome)) achados[j.uid] = {{"uid", j.uid}, {"nome", j.nome}, {"online", true}, {"guilda", nullptr}};
            std::vector<jogadores::Guilda> gs;
            jogadores::guildas(gs);
            for (const auto& x : gs)
                for (const auto& p : x.membros)
                {
                    const auto i = achados.find(p.uid);
                    if (i != achados.end()) i->second["guilda"] = x.nome;
                    else if (serve(p.uid, p.nome)) achados[p.uid] = {{"uid", p.uid}, {"nome", p.nome}, {"online", false}, {"guilda", x.nome}};
                }
            Json r = Json::array();
            for (const bool online : {true, false})
                for (const auto& [uid, x] : achados)
                    if (x["online"] == online && r.size() < quantos) r.push_back(x);
            return Resposta::certo(r);
        }

        // Tira das pilhas do inventário (comum e essencial). Ou tira tudo o que foi pedido, ou nada
        Resposta cobrar(const Json& d, const Origem&)
        {
            Jogador j;
            if (auto r = pegar(d, j)) return *r;
            const std::string id = d["item"];
            int falta = d["quantidade"];
            UObject* inv = inventario(j);
            const int tinha = inv ? contar(inv, id) : -1;
            if (tinha < 0) return sem_efeito("não consegui contar o item");
            const auto pouco = [&] {
                Resposta r = Resposta::falha(409, "nao_tem", "o jogador não tem essa quantidade");
                r.corpo["dados"] = {{"tem", tinha}, {"pedido", d["quantidade"]}};
                return r;
            };
            if (tinha < falta) return pouco();
            Chamar ger(n.gerente);
            if (!ger.por(n.g_ctx, j.estado).em(g_util)) return sem_efeito("não achei os baús do jogo");
            UObject* gerente = ger.volta<UObject*>(n.g_volta);
            struct Pilha { UObject *cont, *vaga; int tem; };
            std::vector<Pilha> pilhas;
            const auto alvo = nome(id);
            int soma = 0;
            for (int qual : {0, 2}) // FPalPlayerDataInventoryInfo: 0 comum, 2 essencial
            {
                Chamar c(n.conteiner);
                if (!c.por(n.t_id, ler<Guid>(inv, n.info + qual * 16, Guid{})).em(gerente) || !c.volta<bool>(n.t_volta)) continue;
                UObject* cont = c.volta<UObject*>(n.t_saida);
                const Lista* l = vivo(cont) ? campo<Lista>(cont, n.vagas) : nullptr;
                if (!l || !l->dados || l->quantos <= 0 || l->quantos > 1024) continue;
                for (int32_t i = 0; i < l->quantos; ++i)
                {
                    UObject* v = reinterpret_cast<UObject**>(l->dados)[i];
                    if (!vivo(v) || !(*campo<RC::Unreal::FName>(v, n.v_item) == alvo)) continue;
                    if (const int tem = ler<int32_t>(v, n.v_qtd, 0); tem > 0) pilhas.push_back({cont, v, tem}), soma += tem;
                }
            }
            if (soma < falta) return pouco(); // está equipado ou em outro lugar
            for (const Pilha& p : pilhas)
            {
                if (!falta) break;
                const int sai = std::min(falta, p.tem);
                falta -= sai;
                *campo<int32_t>(p.vaga, n.v_qtd) = p.tem - sai;
                if (sai == p.tem)
                {
                    *campo<RC::Unreal::FName>(p.vaga, n.v_item) = RC::Unreal::FName();
                    Chamar(n.mudou_id).em(p.vaga);
                }
                Chamar(n.mudou_qtd).em(p.vaga);
                Chamar(n.mudou_vaga).por(n.m_vaga, p.vaga).em(p.cont);
            }
            const int ficou = contar(inv, id);
            const Json r{{"jogador", j.uid}, {"item", id}, {"pedido", d["quantidade"]}, {"tinha", tinha}, {"ficou", ficou}};
            if (ficou == tinha - d["quantidade"].get<int>()) return Resposta::certo(r);
            Resposta f = Resposta::falha(500, "cobranca_incompleta", "a contagem depois da cobrança não bate; confira antes de repetir");
            f.corpo["dados"] = r;
            return f;
        }

        // --- Mensagens ----------------------------------------------------------------------------------

        struct Msg
        {
            UFunction *avisar, *janela, *tela, *chat, *falar;
            int32_t j_texto, a_prio, a_cat, a_texto, t_texto, c_msg, m_tam, m_cat, m_quem, m_uid, m_texto, f_texto, f_canal;
        } m{};
        struct Espera { std::string uid; std::vector<std::string> partes; bool janela; int falta_s; };
        std::deque<Espera> g_espera;

        std::string limpo(const std::string& s) { return g->config.ligado("mensagem.sem_emoji") ? sem_emoji(s) : s; }

        // As duas levam o texto num FName: o cliente não acha essa chave na tabela de textos dele e mostra a própria chave
        void mandar(const Jogador& j, const std::vector<std::string>& partes, bool janela)
        {
            if (janela)
            {
                Chamar(m.janela).por(m.j_texto, nome(partes[0])).em(j.controle);
                return;
            }
            const auto prio = static_cast<uint8_t>(g->config.inteiro("mensagem.prioridade"));
            for (const auto& p : partes) Chamar(m.avisar).por(m.a_prio, prio).por(m.a_cat, uint8_t{1}).por(m.a_texto, nome(p)).em(j.controle);
        }

        // Quem ainda está carregando recebe quando terminar
        Resposta entregar(const std::string& uid, const std::vector<std::string>& partes, bool janela)
        {
            if (partes.empty()) return Resposta::falha(400, "parametro_invalido", "texto: ficou vazio");
            Jogador j;
            if (!jogadores::ler(jogadores::estado(uid), j)) return Resposta::falha(409, "jogador_offline", "o jogador não está no servidor");
            if (j.pronto && j.controle)
            {
                mandar(j, partes, janela);
                return Resposta::certo({{"enviado", true}});
            }
            const int s = g->config.segundos("mensagem.espera");
            if (!s || g_espera.size() >= 1000) return Resposta::falha(409, "jogador_carregando", "o jogador ainda está carregando o mundo");
            g_espera.push_back({j.uid, partes, janela, s});
            return Resposta::certo({{"enviado", false}, {"espera_carregar", true}}, 202);
        }

        Resposta pedir_aviso(const Json& d, const Origem&)
        {
            return entregar(d["jogador"], quebrar(limpo(d["texto"]), static_cast<size_t>(g->config.inteiro("mensagem.max_caracteres"))), false);
        }

        Resposta abrir_janela(const Json& d, const Origem&)
        {
            bool cortado = false;
            const std::string t = montar_janela(limpo(d["titulo"]), limpo(d["texto"]), cortado);
            Resposta r = entregar(d["jogador"], t.empty() ? std::vector<std::string>{} : std::vector{t}, true);
            if (r.ok()) r.corpo["dados"]["cortado"] = cortado;
            return r;
        }

        Resposta anunciar(const Json& d, const Origem&)
        {
            UObject* mundo = jogadores::mundo();
            const std::string texto = limpo(d["texto"]);
            if (!mundo || texto.empty()) return texto.empty() ? Resposta::falha(400, "parametro_invalido", "texto: ficou vazio") : sem_efeito("o mundo ainda não carregou");
            const FString s(para_utf16(texto).c_str());
            if (d["onde"] == "tela") return Chamar(m.tela).por_texto(m.t_texto, s).em(mundo) ? Resposta::certo() : sem_efeito("não consegui chamar o jogo");
            const FString quem(u"SYSTEM");
            // O cliente só mostra "SYSTEM" com este uid
            return Chamar(m.chat).por(m.c_msg + m.m_cat, uint8_t{1}).por_texto(m.c_msg + m.m_quem, quem).por(m.c_msg + m.m_uid, Guid{0, 1, 0, 0}).por_texto(m.c_msg + m.m_texto, s).em(mundo)
                       ? Resposta::certo()
                       : sem_efeito("não consegui chamar o jogo");
        }
    }

    void a_cada_segundo()
    {
        mundo_a_cada_segundo();
        for (size_t i = g_espera.size(); i-- > 0;)
        {
            Espera& e = g_espera[i];
            Jogador j;
            const bool online = jogadores::ler(jogadores::estado(e.uid), j);
            if (online && j.pronto && j.controle) mandar(j, e.partes, e.janela);
            else if (online && --e.falta_s > 0) continue;
            g_espera.erase(g_espera.begin() + static_cast<std::ptrdiff_t>(i));
        }
    }

    std::vector<std::string> iniciar(const Ambiente& ambiente, const std::string& pasta_mod)
    {
        g.emplace(ambiente);
        std::vector<std::string> avisos;
        Montador monta{*g, avisos};
        std::string& grupo = monta.grupo;
        bool& certo = monta.certo;
        const auto fn = [&](const char16_t* c) { return monta.fn(c); };
        const auto pos = [&](UObject* d, const char16_t* nome_) { return monta.pos(d, nome_); };
        const auto comecar = [&](const char* nome_) { monta.comecar(nome_); };
        const auto acao = [&](const char* nome_, const char* definicao, std::function<Resposta(const Json&, const Origem&)> f) { monta.acao(nome_, definicao, std::move(f)); };
        g_util = achar<UObject>(u"/Script/Pal.Default__PalUtility");
        g->acoes.tipo("jogador", tipo_jogador);
        g->acoes.tipo("item", tipo_item);

        // --- jogador ---
        comecar("jogador");
        acao("jogador.listar", R"({"descricao":"quem está online","leitura":true})", [](const Json&, const Origem&) {
            Json r = Json::array();
            for (const auto& j : jogadores::todos()) r.push_back(j.json());
            return Resposta::certo(r);
        });
        acao("jogador.ver", R"({"descricao":"um jogador online","leitura":true,"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true}}})", [](const Json& d, const Origem&) {
            Jogador j;
            return jogadores::ler(jogadores::estado(d["jogador"]), j) ? Resposta::certo(j.json()) : Resposta::falha(409, "jogador_offline", "o jogador não está no servidor");
        });

        acao("jogador.buscar", R"({"descricao":"acha o uid pelo nome ou por um pedaço dele; quem está fora aparece se tiver guilda","leitura":true,"parametros":{"texto":{"tipo":"texto","min":1,"max":64,"obrigatorio":true},
            "quantos":{"tipo":"inteiro","min":1,"max":200,"padrao":20}}})", buscar_jogador);

        // --- Pals ---
        g_ingles = g->config.texto("tabelas.idioma") == "en";
        const auto tabela_em = [&](const char* opcao) { // "" = desligada
            const std::string c = g->config.texto(opcao);
            return c.empty() || c[0] == '/' ? c : pasta_mod + "/" + c;
        };
        const auto faltou = pals::iniciar(tabela_em("tabelas.pals"), tabela_em("tabelas.passivas"), g_ingles);
        avisos.insert(avisos.end(), faltou.begin(), faltou.end());
        comecar("pal");
        acao("pal.buscar", R"({"descricao":"procura espécies de Pal pelo nome ou pelo id","leitura":true,"parametros":{"texto":{"tipo":"texto","min":2,"max":60,"obrigatorio":true},
            "quantos":{"tipo":"inteiro","min":1,"max":200,"padrao":20}}})", [](const Json& d, const Origem&) { return Resposta::certo(pals::buscar(d["texto"], d["quantos"])); });
        certo = pals::pronto();
        acao("jogador.time", R"({"descricao":"os Pals que o jogador leva com ele","leitura":true,"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true}}})", [](const Json& d, const Origem&) {
            Jogador j;
            if (auto r = pegar(d, j)) return *r;
            Json v;
            if (!pals::time(j.estado, v)) return sem_efeito("não consegui ler o time");
            Chamar c(o.punho);
            const std::string fora = c.em(bolsa_de_pals(j)) ? pals::id_do_punho(c.volta<UObject*>(o.p_volta)) : "";
            for (Json& pal : v) pal["fora"] = !fora.empty() && pal["id"] == fora;
            return Resposta::certo({{"jogador", j.uid}, {"nome", j.nome}, {"pals", v}});
        });
        acao("jogador.caixa", R"({"descricao":"os Pals guardados na caixa, uma página por vez","leitura":true,"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},
            "pagina":{"tipo":"inteiro","min":1,"max":1000,"padrao":1}}})", [](const Json& d, const Origem&) {
            Jogador j;
            if (auto r = pegar(d, j)) return *r;
            Json v;
            if (!pals::caixa(j.estado, d["pagina"], v)) return sem_efeito("não consegui ler a caixa");
            v["jogador"] = j.uid;
            return Resposta::certo(v);
        });

        comecar("jogador.desmontar");
        g_descer = fn(u"/Script/Pal.PalPlayerController:GetOffToServer");
        acao("jogador.desmontar", R"({"descricao":"tira o jogador da montaria","parametros":{"jogador":{"tipo":"jogador","obrigatorio":true}}})", [](const Json& d, const Origem&) {
            Jogador j;
            if (auto r = pegar(d, j)) return *r;
            return Resposta::certo({{"estava_montado", j.montado}, {"pedido", j.montado && descer(j)}});
        });

        comecar("jogador.teleportar");
        t.comp = pos(achar<UClass>(u"/Script/Pal.PalPlayerState"), u"SyncTeleportComp");
        t.ir = fn(u"/Script/Pal.PalSyncTeleportComponent:SyncTeleport");
        t.param = pos(t.ir, u"Parameter");
        auto* pt = achar<UStruct>(u"/Script/Pal.PalSyncTeleportRequestParameter");
        t.lugar = pos(pt, u"Location");
        t.giro = pos(pt, u"Rotation");
        t.indo = fn(u"/Script/Pal.PalSyncTeleportComponent:IsTeleporting");
        t.indo_volta = pos(t.indo, u"ReturnValue");
        certo = certo && g_descer;
        acao("jogador.teleportar", R"({"descricao":"leva o jogador a um ponto (x, y, z em centímetros) ou até outro jogador, com a tela de carregamento do jogo",
            "parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},"x":{"tipo":"numero","min":-2000000,"max":2000000},"y":{"tipo":"numero","min":-2000000,"max":2000000},
            "z":{"tipo":"numero","min":-200000,"max":500000},"giro":{"tipo":"numero","min":-360,"max":360},"ate":{"tipo":"jogador"}}})", [](const Json& d, const Origem&) {
            Jogador j, alvo;
            if (auto r = pegar(d, j)) return *r;
            const bool ponto = d.contains("x") && d.contains("y") && d.contains("z");
            if (d.contains("ate") == ponto) return Resposta::falha(400, "parametro_invalido", "mande x, y e z, ou então \"ate\"");
            double x = 0, y = 0, z = 0;
            if (ponto) x = d["x"], y = d["y"], z = d["z"];
            else
            {
                if (!jogadores::ler(jogadores::estado(d["ate"]), alvo) || !alvo.tem_posicao) return Resposta::falha(409, "jogador_sem_posicao", "o jogador de destino não está no mundo agora");
                x = alvo.x, y = alvo.y, z = alvo.z;
            }
            const double giro = d.value("giro", j.giro);
            if (!j.corpo) return Resposta::falha(409, "jogador_sem_corpo", "o jogador está morto ou em viagem");
            if (auto r = ja_viajando(j)) return *r;
            if (j.montado)
            {
                if (g->config.texto("teleporte.montado") == "recusar") return Resposta::falha(409, "jogador_montado", "o jogador precisa descer da montaria");
                const int espera = static_cast<int>(g->config.ms("teleporte.espera_desmontar"));
                em_viagem(j.uid, espera);
                descer(j);
                ir_depois(j.uid, x, y, z, giro, espera);
                return Resposta::certo({{"agendado", true}}, 202);
            }
            if (!teleportar(j, x, y, z, giro)) return sem_efeito("não consegui chamar o jogo");
            g->emitir("jogador.teleportou", {{"uid", j.uid}, {"x", x}, {"y", y}, {"z", z}});
            return Resposta::certo({{"x", x}, {"y", y}, {"z", z}});
        });

        comecar("jogador.recolher_pal");
        o.qual = fn(u"/Script/Pal.PalOtomoHolderComponentBase:TryGetSpawnedOtomo");
        o.volta = pos(o.qual, u"ReturnValue");
        o.punho = fn(u"/Script/Pal.PalOtomoHolderComponentBase:TryGetSpawnedOtomoHandle");
        o.p_volta = pos(o.punho, u"ReturnValue");
        o.guardar = fn(u"/Script/Pal.PalOtomoHolderComponentBase:InactivateCurrentOtomo");
        acao("jogador.recolher_pal", R"({"descricao":"guarda o Pal que está fora da esfera","parametros":{"jogador":{"tipo":"jogador","obrigatorio":true}}})", [](const Json& d, const Origem&) {
            Jogador j;
            if (auto r = pegar(d, j)) return *r;
            UObject* bolsa = bolsa_de_pals(j);
            if (!bolsa) return sem_efeito("não achei os Pals do jogador");
            if (!pal_fora(bolsa)) return Resposta::certo({{"recolhido", false}}); // não havia nenhum fora
            Chamar(o.guardar).em(bolsa);
            return pal_fora(bolsa) ? sem_efeito("o jogo não guardou o Pal") : Resposta::certo({{"recolhido", true}});
        });

        comecar("jogador.ponto_seguro");
        static UFunction* seguro;
        seguro = fn(u"/Script/Pal.PalPlayerController:TeleportToSafePoint_ToServer");
        acao("jogador.ponto_seguro", R"({"descricao":"tira de dentro de parede ou de buraco: leva ao ponto seguro que o jogo escolhe, às vezes longe, como o ponto inicial","parametros":{"jogador":{"tipo":"jogador","obrigatorio":true}}})", [](const Json& d, const Origem&) {
            Jogador j;
            if (auto r = pegar(d, j)) return *r;
            if (!j.corpo) return Resposta::falha(409, "jogador_sem_corpo", "o jogador está morto ou em viagem");
            if (auto r = ja_viajando(j)) return *r;
            return Chamar(seguro).em(j.controle) ? Resposta::certo() : sem_efeito("não consegui chamar o jogo");
        });

        comecar("jogador.renomear");
        static UFunction *nick, *guilda;
        static int32_t nk_id, nk_nome, gd_nome, individuo;
        nick = fn(u"/Script/Pal.PalPlayerController:UpdateCharacterNickName_ToServer");
        nk_id = pos(nick, u"InstanceId");
        nk_nome = pos(nick, u"NewNickName");
        individuo = pos(achar<UClass>(u"/Script/Pal.PalPlayerState"), u"IndividualHandleId");
        acao("jogador.renomear", R"({"descricao":"troca o nome do jogador; o jogo ainda passa o filtro de palavras","parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},
            "nome":{"tipo":"texto","min":1,"max":24,"obrigatorio":true}}})", [](const Json& d, const Origem&) {
            Jogador j;
            if (auto r = pegar(d, j)) return *r;
            struct Id { Guid jogador, instancia; };
            const FString s(para_utf16(d["nome"]).c_str());
            return Chamar(nick).por(nk_id, ler<Id>(j.estado, individuo, Id{})).por_texto(nk_nome, s).em(j.controle) ? Resposta::certo({{"antes", j.nome}, {"pedido", d["nome"]}})
                                                                                                                     : sem_efeito("não consegui chamar o jogo");
        });

        // --- guilda ---
        comecar("guilda");
        acao("guilda.listar", R"({"descricao":"as guildas e os membros","leitura":true})", [](const Json&, const Origem&) {
            std::vector<jogadores::Guilda> gs;
            if (!jogadores::guildas(gs)) return Resposta::falha(503, "indisponivel", "não deu para ler as guildas agora");
            Json r = Json::array();
            for (const auto& x : gs) r.push_back(x.json());
            return Resposta::certo(r);
        });
        comecar("guilda.renomear");
        guilda = fn(u"/Script/Pal.PalPlayerController:RequestChangeGuildName_ToServer");
        gd_nome = pos(guilda, u"NewGuildName");
        acao("guilda.renomear", R"({"descricao":"troca o nome da guilda; o líder precisa estar online","parametros":{"guilda":{"tipo":"texto","min":32,"max":32,"obrigatorio":true},
            "nome":{"tipo":"texto","min":1,"max":24,"obrigatorio":true}}})", [](const Json& d, const Origem&) {
            std::vector<jogadores::Guilda> gs;
            if (!jogadores::guildas(gs)) return Resposta::falha(503, "indisponivel", "não deu para ler as guildas agora");
            const auto i = std::find_if(gs.begin(), gs.end(), [&](const auto& x) { return minusculas(x.id) == minusculas(d["guilda"]); });
            if (i == gs.end()) return Resposta::falha(404, "guilda_desconhecida", "não existe essa guilda");
            Jogador j;
            if (!jogadores::ler(jogadores::estado(i->lider), j) || !j.controle || !j.pronto) return Resposta::falha(409, "lider_offline", "o líder da guilda precisa estar online");
            const FString s(para_utf16(d["nome"]).c_str());
            return Chamar(guilda).por_texto(gd_nome, s).em(j.controle) ? Resposta::certo({{"antes", i->nome}, {"pedido", d["nome"]}}) : sem_efeito("não consegui chamar o jogo");
        });

        // --- item ---
        Json tabela;
        std::string motivo;
        const std::string itens = tabela_em("tabelas.itens");
        if (itens.empty())
        {
            if (g->config.ligado("itens.somente_da_tabela")) avisos.push_back("config.json: itens.somente_da_tabela sem a tabela de itens (tabelas.itens): nenhum item vai ser aceito");
        }
        else if (ler_json(itens, tabela, motivo) && tabela.is_object())
        {
            for (const auto& [id, v] : tabela.items())
                if (v.is_array() && v.size() == 2 && v[0].is_string() && v[1].is_string())
                {
                    g_por_id[minusculas(id)] = g_itens.size();
                    g_itens.push_back({id, v[0], v[1]});
                }
        }
        else avisos.push_back(itens + ": " + motivo + ". Os itens funcionam pelo id, mas sem nome");
        for (const auto& b : g->config.lista("itens.bloqueados")) g_bloqueados.insert(minusculas(b));

        comecar("item");
        q.gerente = fn(u"/Script/Pal.PalUtility:GetItemIDManager");
        q.g_ctx = pos(q.gerente, u"WorldContextObject");
        q.g_volta = pos(q.gerente, u"ReturnValue");
        q.dados = fn(u"/Script/Pal.PalItemIDManager:GetStaticItemData");
        q.d_id = pos(q.dados, u"StaticItemId");
        q.d_volta = pos(q.dados, u"ReturnValue");
        q.pilha = pos(achar<UClass>(u"/Script/Pal.PalStaticItemDataBase"), u"MaxStackCount");
        const bool pergunta = certo;
        acao("item.buscar", R"({"descricao":"procura itens pelo nome ou pelo id","leitura":true,"parametros":{"texto":{"tipo":"texto","min":2,"max":60,"obrigatorio":true},
            "quantos":{"tipo":"inteiro","min":1,"max":200,"padrao":20}}})", [](const Json& d, const Origem&) {
            const std::string b = minusculas(d["texto"]);
            Json r = Json::array();
            for (const auto& i : g_itens)
                if (r.size() < d["quantos"].get<size_t>() && (minusculas(i.id).find(b) != std::string::npos || minusculas(i.pt).find(b) != std::string::npos || minusculas(i.en).find(b) != std::string::npos))
                    r.push_back(item_json(i));
            return Resposta::certo(r);
        });
        acao("item.ver", R"({"descricao":"um item: nome e tamanho da pilha","leitura":true,"parametros":{"item":{"tipo":"item","obrigatorio":true}}})", [](const Json& d, const Origem&) {
            const std::string id = d["item"];
            const auto i = g_por_id.find(minusculas(id));
            Json r = i == g_por_id.end() ? Json{{"id", id}, {"nome", nullptr}, {"nome_en", nullptr}} : item_json(g_itens[i->second]);
            int pilha = 0;
            jogo_conhece(id, &pilha);
            r["pilha"] = pilha;
            return Resposta::certo(r);
        });

        comecar("item.dar");
        certo = pergunta;
        UClass* inv = achar<UClass>(u"/Script/Pal.PalPlayerInventoryData");
        n.pegar = fn(u"/Script/Pal.PalPlayerState:GetInventoryData");
        n.p_volta = pos(n.pegar, u"ReturnValue");
        n.por = fn(u"/Script/Pal.PalPlayerInventoryData:AddItem_ServerInternal");
        n.a_id = pos(n.por, u"StaticItemId");
        n.a_qtd = pos(n.por, u"Count");
        n.a_passiva = pos(n.por, u"IsAssignPassive");
        n.a_espera = pos(n.por, u"LogDelay");
        n.a_avisar = pos(n.por, u"bNotifyLog");
        n.a_volta = pos(n.por, u"ReturnValue");
        n.contar = fn(u"/Script/Pal.PalPlayerInventoryData:CountItemNum");
        n.c_id = pos(n.contar, u"StaticItemId");
        n.c_volta = pos(n.contar, u"ReturnValue");
        acao("item.dar", R"({"descricao":"põe um item no inventário","parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},"item":{"tipo":"item","obrigatorio":true},
            "quantidade":{"tipo":"inteiro","min":1,"max":9999,"padrao":1},"avisar":{"tipo":"booleano","padrao":true}}})", dar);
        acao("item.contar", R"({"descricao":"quantos o jogador tem","leitura":true,"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},"item":{"tipo":"item","obrigatorio":true}}})", [](const Json& d, const Origem&) {
            Jogador j;
            if (auto r = pegar(d, j)) return *r;
            UObject* i = inventario(j);
            const int tem = i ? contar(i, d["item"]) : -1;
            return tem < 0 ? sem_efeito("não consegui contar") : Resposta::certo({{"jogador", j.uid}, {"item", d["item"]}, {"tem", tem}});
        });
        grupo = "item.cobrar";
        n.info = pos(inv, u"MyInventoryInfo");
        n.gerente = fn(u"/Script/Pal.PalUtility:GetItemContainerManager");
        n.g_ctx = pos(n.gerente, u"WorldContextObject");
        n.g_volta = pos(n.gerente, u"ReturnValue");
        n.conteiner = fn(u"/Script/Pal.PalItemContainerManager:TryGetContainer");
        n.t_id = pos(n.conteiner, u"ContainerId");
        n.t_saida = pos(n.conteiner, u"Container");
        n.t_volta = pos(n.conteiner, u"ReturnValue");
        n.vagas = pos(achar<UClass>(u"/Script/Pal.PalItemContainer"), u"ItemSlotArray");
        UClass* vaga = achar<UClass>(u"/Script/Pal.PalItemSlot");
        n.v_item = pos(vaga, u"ItemId"); // FPalItemId começa pelo StaticId
        n.v_qtd = pos(vaga, u"StackCount");
        n.mudou_id = fn(u"/Script/Pal.PalItemSlot:OnRep_ItemId");
        n.mudou_qtd = fn(u"/Script/Pal.PalItemSlot:OnRep_StackCount");
        n.mudou_vaga = fn(u"/Script/Pal.PalItemContainer:OnUpdateSlotContent");
        n.m_vaga = pos(n.mudou_vaga, u"Slot");
        acao("item.cobrar", R"({"descricao":"tira um item do inventário: ou tudo o que foi pedido, ou nada","parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},"item":{"tipo":"item","obrigatorio":true},
            "quantidade":{"tipo":"inteiro","min":1,"max":999999,"obrigatorio":true}}})", cobrar);

        const bool cobra = certo;
        comecar("jogador.inventario");
        certo = cobra; // usa as mesmas funções da cobrança
        acao("jogador.inventario", R"({"descricao":"o que o jogador carrega","leitura":true,"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},
            "parte":{"tipo":"texto","valores":["tudo","comum","essencial","armas","armadura","comida"],"padrao":"tudo"}}})", ver_inventario);

        // --- mensagem ---
        comecar("mensagem.avisar");
        m.avisar = fn(u"/Script/Pal.PalPlayerController:SendLog_ToClient");
        m.a_prio = pos(m.avisar, u"Priority");
        m.a_cat = pos(m.avisar, u"TextCategory");
        m.a_texto = pos(m.avisar, u"TextId");
        acao("mensagem.avisar", R"({"descricao":"aviso no canto da tela, só para um jogador","parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},"texto":{"tipo":"texto","min":1,"max":500,"obrigatorio":true}}})", pedir_aviso);

        comecar("mensagem.janela");
        m.janela = fn(u"/Script/Pal.PalPlayerController:SendAlertDialog_ToClient");
        m.j_texto = pos(m.janela, u"TextId");
        acao("mensagem.janela", R"({"descricao":"abre uma janela no meio da tela de um jogador, com rolagem e botão OK","parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},
            "titulo":{"tipo":"texto","max":100,"padrao":""},"texto":{"tipo":"texto","min":1,"max":1000,"obrigatorio":true}}})", abrir_janela);

        comecar("mensagem.anunciar");
        m.tela = fn(u"/Script/Pal.PalGameStateInGame:BroadcastServerNotice");
        m.t_texto = pos(m.tela, u"NoticeMessage");
        m.chat = fn(u"/Script/Pal.PalGameStateInGame:BroadcastChatMessage");
        m.c_msg = pos(m.chat, u"ChatMessage");
        auto* mt = achar<UStruct>(u"/Script/Pal.PalChatMessage");
        m.m_cat = pos(mt, u"Category");
        m.m_quem = pos(mt, u"Sender");
        m.m_uid = pos(mt, u"SenderPlayerUId");
        m.m_texto = pos(mt, u"Message");
        acao("mensagem.anunciar", R"({"descricao":"mensagem para todos, no meio da tela ou no chat","parametros":{"texto":{"tipo":"texto","min":1,"max":300,"obrigatorio":true},
            "onde":{"tipo":"texto","valores":["tela","chat"],"padrao":"tela"}}})", anunciar);

        comecar("mensagem.falar");
        m.falar = fn(u"/Script/Pal.PalPlayerController:EnterChat_Receive");
        m.f_texto = pos(m.falar, u"Message");
        m.f_canal = pos(m.falar, u"Category");
        acao("mensagem.falar", R"({"descricao":"escreve no chat como se o jogador tivesse digitado","parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},"texto":{"tipo":"texto","min":1,"max":200,"obrigatorio":true},
            "canal":{"tipo":"texto","valores":["global","guilda","perto"],"padrao":"global"}}})", [](const Json& d, const Origem&) {
            Jogador j;
            if (auto r = pegar(d, j)) return *r;
            const uint8_t canal = d["canal"] == "global" ? 1 : d["canal"] == "guilda" ? 2 : 3;
            const FString s(para_utf16(d["texto"]).c_str());
            return Chamar(m.falar).por_texto(m.f_texto, s).por(m.f_canal, canal).em(j.controle) ? Resposta::certo() : sem_efeito("não consegui chamar o jogo");
        });
        iniciar_mundo(*g, avisos);
        iniciar_progresso(*g, avisos);
        return avisos;
    }
}
