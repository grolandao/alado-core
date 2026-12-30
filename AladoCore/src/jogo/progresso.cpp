// jogador.*: XP, nível e atributos. O jogo só sabe somar XP: subir é dar XP; descer é escrever o nível e devolver os pontos.
#include <algorithm>
#include <cmath>

#include "jogo/montador.hpp"

namespace alado::acoes_jogo
{
    using namespace ue;
    using jogadores::Jogador;
    using RC::Unreal::FName;

    namespace
    {
        struct Id { Guid jogador, instancia; };
        struct Atributo { const char* nome; const char16_t* funcao; FName no_jogo; };
        Atributo g_atributos[] = {
            {"vida", u"/Script/Pal.PalDefine:StatusPointName_AddMaxHP", {}},     {"stamina", u"/Script/Pal.PalDefine:StatusPointName_AddMaxSP", {}},
            {"ataque", u"/Script/Pal.PalDefine:StatusPointName_AddPower", {}},   {"peso", u"/Script/Pal.PalDefine:StatusPointName_AddMaxInventoryWeight", {}},
            {"trabalho", u"/Script/Pal.PalDefine:StatusPointName_AddWorkSpeed", {}}, {"captura", u"/Script/Pal.PalDefine:StatusPointName_AddCaptureLevel", {}},
        };
        Gerente g_personagens, g_xp, g_regras;
        struct F
        {
            UFunction *parametro, *punho, *corpo, *ler, *ler_extra, *por, *total, *dar, *vida, *vida_max, *avisa_tec;
            int32_t individuo, p_id, p_volta, h_id, h_volta, c_volta, l_nome, l_volta, e_nome, e_volta, s_nome, s_ponto, t_nivel, t_jogador, t_volta, d_xp, d_quem, d_avisa, v_volta, m_volta;
            int32_t salvo, nivel, xp, livres, hp, parametros, tecnologia, tec, tec_antiga, por_nivel, tec_por_nivel;
        } f{};
        std::vector<int64_t> g_total; // XP total de cada nível; a posição 0 não é usada

        // Vale montado e a pé: vai pelo cadastro do personagem, não pelo corpo que ele controla agora
        struct Pessoa
        {
            Jogador j;
            UObject *parametro = nullptr, *corpo = nullptr;
            uint8_t* s = nullptr;
            int nivel() const { return ler<uint8_t>(s, f.nivel, 0); }
            int64_t xp() const { return ler<int64_t>(s, f.xp, 0); }
            int livres() const { return ler<uint16_t>(s, f.livres, 0); }
        };

        std::optional<Resposta> abrir(const Json& d, Pessoa& p)
        {
            if (auto r = pegar(d, p.j)) return r;
            UObject* todos = g_personagens.pegar();
            const Id id = ler<Id>(p.j.estado, f.individuo, Id{});
            Chamar a(f.parametro), b(f.punho);
            if (a.por(f.p_id, id).em(todos)) p.parametro = a.volta<UObject*>(f.p_volta);
            if (!vivo(p.parametro)) return sem_efeito("não achei o personagem");
            p.s = campo<uint8_t>(p.parametro, f.salvo);
            if (b.por(f.h_id, id).em(todos))
                if (Chamar c(f.corpo); c.em(b.volta<UObject*>(f.h_volta))) p.corpo = c.volta<UObject*>(f.c_volta);
            if (!vivo(p.corpo)) p.corpo = nullptr; // morto
            return {};
        }

        int pontos(const Pessoa& p, const Atributo& a, bool extra = false)
        {
            Chamar c(extra ? f.ler_extra : f.ler);
            return c.por(extra ? f.e_nome : f.l_nome, a.no_jogo).em(p.parametro) ? c.volta<int32_t>(extra ? f.e_volta : f.l_volta) : 0;
        }
        void por_pontos(const Pessoa& p, const Atributo& a, int v) { Chamar(f.por).por(f.s_nome, a.no_jogo).por(f.s_ponto, int32_t{v}).em(p.parametro); }
        void por_livres(const Pessoa& p, int v) { *campo<uint16_t>(p.s, f.livres) = static_cast<uint16_t>(std::clamp(v, 0, 65535)); }

        UObject* tecnologia(const Pessoa& p)
        {
            UObject* t = ler<UObject*>(p.j.estado, f.tecnologia, nullptr);
            return vivo(t) ? t : nullptr;
        }
        void por_tecnologia(const Pessoa& p, int32_t pos, int v)
        {
            UObject* t = tecnologia(p);
            if (!t) return;
            *campo<int32_t>(t, pos) = std::max(0, v);
            Chamar(f.avisa_tec).em(t);
        }

        // Menos pontos de vida: a vida de agora não pode ficar acima do novo máximo
        void aparar_vida(const Pessoa& p)
        {
            UObject* comp = p.corpo ? ler<UObject*>(p.corpo, f.parametros, nullptr) : nullptr;
            Chamar a(f.vida), b(f.vida_max);
            if (!a.em(comp) || !b.em(comp)) return;
            const int64_t v = a.volta<int64_t>(f.v_volta), m = b.volta<int64_t>(f.m_volta);
            if (m > 0 && v > m) *campo<int64_t>(p.s, f.hp) = m;
        }

        bool tabela()
        {
            if (g_total.size() > 2) return true;
            UObject* x = g_xp.pegar();
            if (!x) return false;
            std::vector<int64_t> t{0};
            for (int32_t n = 1; n <= 250; ++n)
            {
                Chamar c(f.total);
                if (!c.por(f.t_nivel, n).por(f.t_jogador, true).em(x)) return false;
                const int64_t v = c.volta<int64_t>(f.t_volta);
                if (n > 1 && v <= t.back()) break; // passou do último nível
                t.push_back(v);
            }
            if (t.size() <= 2) return false;
            g_total = std::move(t);
            return true;
        }
        int nivel_maximo() { return static_cast<int>(g_total.size()) - 1; }

        Json atributos(const Pessoa& p)
        {
            const int n = p.nivel();
            Json a = Json::object(), extras = Json::object();
            for (const Atributo& x : g_atributos) a[x.nome] = pontos(p, x), extras[x.nome] = pontos(p, x, true);
            UObject* t = tecnologia(p);
            return {{"jogador", p.j.uid}, {"nome", p.j.nome}, {"nivel", n}, {"xp", p.xp()},
                    {"falta_para_subir", tabela() && n < nivel_maximo() ? Json(std::max<int64_t>(0, g_total[static_cast<size_t>(n) + 1] - p.xp())) : Json()},
                    {"pontos_livres", p.livres()}, {"atributos", a}, {"extras", extras}, {"tecnologia", ler<int32_t>(t, f.tec, 0)}, {"tecnologia_antiga", ler<int32_t>(t, f.tec_antiga, 0)}};
        }

        // O jogo multiplica pela taxa de XP do servidor. Aqui a quantidade é a que chega: pede menos e confere, até fechar
        int64_t dar_xp(const Pessoa& p, int64_t quanto)
        {
            UObject* x = g_xp.pegar();
            const int64_t comeco = p.xp(), meta = comeco + quanto;
            double taxa = taxa_agora("xp");
            for (int vez = 0; x && vez < 6 && p.xp() < meta; ++vez)
            {
                const int64_t antes = p.xp(), pedir = std::max<int64_t>(1, static_cast<int64_t>(static_cast<double>(meta - antes) / taxa));
                UObject* quem[] = {p.corpo};
                Lista lista{reinterpret_cast<uint8_t*>(quem), 1, 1}; // o jogo copia a lista
                if (!Chamar(f.dar).por(f.d_xp, pedir).por(f.d_quem, lista).por(f.d_avisa, true).em(x)) break;
                const int64_t veio = p.xp() - antes;
                if (veio <= 0) break; // no último nível o jogo não aceita mais
                taxa = static_cast<double>(veio) / static_cast<double>(pedir);
                if (static_cast<double>(meta - p.xp()) < taxa) break; // o próximo passaria da meta
            }
            return p.xp() - comeco;
        }

        void descer(const Pessoa& p, int alvo)
        {
            const int antes = p.nivel();
            UObject* r = g_regras.pegar();
            for (const Atributo& a : g_atributos)
                if (std::string(a.nome) != "captura") por_pontos(p, a, 0); // captura vem das estátuas, não do nível
            *campo<uint8_t>(p.s, f.nivel) = static_cast<uint8_t>(alvo);
            *campo<int64_t>(p.s, f.xp) = g_total[static_cast<size_t>(alvo)];
            por_livres(p, (alvo - 1) * ler<int32_t>(r, f.por_nivel, 1));
            por_tecnologia(p, f.tec, ler<int32_t>(tecnologia(p), f.tec, 0) - ler<int32_t>(r, f.tec_por_nivel, 0) * (antes - alvo));
            aparar_vida(p);
        }
    }

    void iniciar_progresso(const Ambiente& ambiente, std::vector<std::string>& avisos)
    {
        static const Ambiente& g = ambiente;
        Montador m{ambiente, avisos};

        m.comecar("jogador.atributos");
        const char16_t* const ESTADO = u"/Script/Pal.PalPlayerState";
        const char16_t* const PARAMETRO = u"/Script/Pal.PalIndividualCharacterParameter";
        g_personagens.achar(m, u"/Script/Pal.PalUtility:GetCharacterManager");
        f.individuo = m.pos_classe(ESTADO, u"IndividualHandleId");
        f.parametro = m.fn(u"/Script/Pal.PalCharacterManager:GetIndividualCharacterParameter");
        f.p_id = m.pos(f.parametro, u"IndividualId"), f.p_volta = m.pos(f.parametro, u"ReturnValue");
        f.punho = m.fn(u"/Script/Pal.PalCharacterManager:GetIndividualHandle");
        f.h_id = m.pos(f.punho, u"ID"), f.h_volta = m.pos(f.punho, u"ReturnValue");
        f.corpo = m.fn(u"/Script/Pal.PalIndividualCharacterHandle:TryGetIndividualActor");
        f.c_volta = m.pos(f.corpo, u"ReturnValue");
        f.salvo = m.pos_classe(PARAMETRO, u"SaveParameter");
        auto* s = achar<UStruct>(u"/Script/Pal.PalIndividualCharacterSaveParameter");
        f.nivel = m.pos(s, u"Level"), f.xp = m.pos(s, u"Exp"), f.livres = m.pos(s, u"UnusedStatusPoint"), f.hp = m.pos(s, u"Hp");
        f.ler = m.fn(u"/Script/Pal.PalIndividualCharacterParameter:GetStatusPoint");
        f.l_nome = m.pos(f.ler, u"StatusName"), f.l_volta = m.pos(f.ler, u"ReturnValue");
        f.ler_extra = m.fn(u"/Script/Pal.PalIndividualCharacterParameter:GetExStatusPoint");
        f.e_nome = m.pos(f.ler_extra, u"StatusName"), f.e_volta = m.pos(f.ler_extra, u"ReturnValue");
        UObject* definicoes = achar<UObject>(u"/Script/Pal.Default__PalDefine");
        for (Atributo& a : g_atributos)
        {
            UFunction* n = m.fn(a.funcao);
            const int32_t volta = m.pos(n, u"ReturnValue");
            if (Chamar c(n); c.em(definicoes)) a.no_jogo = c.volta<FName>(volta);
            if (a.no_jogo == FName()) m.faltou(std::string("não achei o nome do atributo ") + a.nome);
        }
        f.tecnologia = m.pos_classe(ESTADO, u"TechnologyData");
        f.tec = m.pos_classe(u"/Script/Pal.PalTechnologyData", u"TechnologyPoint");
        f.tec_antiga = m.pos_classe(u"/Script/Pal.PalTechnologyData", u"bossTechnologyPoint");
        g_xp.achar(m, u"/Script/Pal.PalUtility:GetExpDatabase");
        f.total = m.fn(u"/Script/Pal.PalExpDatabase:GetTotalExp");
        f.t_nivel = m.pos(f.total, u"Level"), f.t_jogador = m.pos(f.total, u"IsPlayer"), f.t_volta = m.pos(f.total, u"ReturnValue");
        m.acao("jogador.atributos", R"({"descricao":"nível, XP, pontos livres, pontos em cada atributo e pontos de tecnologia","leitura":true,"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true}}})", [](const Json& d, const Origem&) {
            Pessoa p;
            if (auto r = abrir(d, p)) return *r;
            return Resposta::certo(atributos(p));
        });
        const bool le = m.certo;

        m.comecar("jogador.mudar_atributos");
        m.certo = le;
        f.por = m.fn(u"/Script/Pal.PalIndividualCharacterParameter:SetStatusPoint");
        f.s_nome = m.pos(f.por, u"StatusName"), f.s_ponto = m.pos(f.por, u"Point");
        f.avisa_tec = m.fn(u"/Script/Pal.PalTechnologyData:OnRep_TechnologyPoint");
        f.parametros = m.pos_classe(u"/Script/Pal.PalCharacter", u"CharacterParameterComponent");
        f.vida = m.fn(u"/Script/Pal.PalCharacterParameterComponent:GetHP"), f.v_volta = m.pos(f.vida, u"ReturnValue");
        f.vida_max = m.fn(u"/Script/Pal.PalCharacterParameterComponent:GetMaxHP"), f.m_volta = m.pos(f.vida_max, u"ReturnValue");
        m.acao("jogador.mudar_atributos", R"({"descricao":"muda os pontos de atributo, os livres ou os de tecnologia; só o que for mandado","parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},
            "modo":{"tipo":"texto","valores":["definir","somar"],"padrao":"definir"},
            "vida":{"tipo":"inteiro","min":-9999,"max":9999},"stamina":{"tipo":"inteiro","min":-9999,"max":9999},"ataque":{"tipo":"inteiro","min":-9999,"max":9999},
            "peso":{"tipo":"inteiro","min":-9999,"max":9999},"trabalho":{"tipo":"inteiro","min":-9999,"max":9999},"captura":{"tipo":"inteiro","min":-9999,"max":9999},
            "livres":{"tipo":"inteiro","min":-9999,"max":9999},"tecnologia":{"tipo":"inteiro","min":-9999,"max":9999},"tecnologia_antiga":{"tipo":"inteiro","min":-9999,"max":9999}}})", [](const Json& d, const Origem&) {
            Pessoa p;
            if (auto r = abrir(d, p)) return *r;
            const Json antes = atributos(p);
            const bool soma = d["modo"] == "somar";
            bool algum = false;
            const auto novo = [&](const char* nome, int agora) -> std::optional<int> {
                if (!d.contains(nome)) return {};
                algum = true;
                return std::max(0, d[nome].get<int>() + (soma ? agora : 0));
            };
            for (const Atributo& a : g_atributos)
                if (const auto v = novo(a.nome, pontos(p, a))) por_pontos(p, a, *v);
            if (const auto v = novo("livres", p.livres())) por_livres(p, *v);
            if (const auto v = novo("tecnologia", antes["tecnologia"])) por_tecnologia(p, f.tec, *v);
            if (const auto v = novo("tecnologia_antiga", antes["tecnologia_antiga"])) por_tecnologia(p, f.tec_antiga, *v);
            if (!algum) return Resposta::falha(400, "parametro_invalido", "diga o que mudar: vida, stamina, ataque, peso, trabalho, captura, livres, tecnologia ou tecnologia_antiga");
            aparar_vida(p);
            const Json agora = atributos(p);
            g.emitir("jogador.atributos", {{"uid", p.j.uid}, {"antes", antes}, {"agora", agora}});
            return Resposta::certo({{"antes", antes}, {"agora", agora}});
        });
        m.acao("jogador.redistribuir", R"({"descricao":"devolve os pontos dos atributos para o jogador distribuir de novo; captura não entra, vem das estátuas","parametros":{"jogador":{"tipo":"jogador","obrigatorio":true}}})", [](const Json& d, const Origem&) {
            Pessoa p;
            if (auto r = abrir(d, p)) return *r;
            const Json antes = atributos(p);
            int voltam = 0;
            for (const Atributo& a : g_atributos)
                if (const int v = pontos(p, a); v > 0 && std::string(a.nome) != "captura") por_pontos(p, a, 0), voltam += v - pontos(p, a);
            por_livres(p, p.livres() + voltam);
            aparar_vida(p);
            const Json agora = atributos(p);
            g.emitir("jogador.atributos", {{"uid", p.j.uid}, {"antes", antes}, {"agora", agora}});
            return Resposta::certo({{"devolvidos", voltam}, {"agora", agora}});
        });
        const bool muda = m.certo;

        m.comecar("jogador.dar_xp");
        m.certo = le;
        f.dar = m.fn(u"/Script/Pal.PalExpDatabase:AddExpValue_forPlayerParty_Server");
        f.d_xp = m.pos(f.dar, u"ExpValue"), f.d_quem = m.pos(f.dar, u"GiftPlayerList"), f.d_avisa = m.pos(f.dar, u"isCallDelegate");
        m.acao("jogador.dar_xp", R"({"descricao":"dá XP ao jogador e aos Pals do time; a quantidade é a que chega, já descontada a taxa do servidor","parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},
            "quantidade":{"tipo":"inteiro","min":1,"max":1000000000,"obrigatorio":true}}})", [](const Json& d, const Origem&) {
            Pessoa p;
            if (auto r = abrir(d, p)) return *r;
            if (!p.corpo) return Resposta::falha(409, "jogador_sem_corpo", "o jogador está morto ou em viagem");
            const int nivel = p.nivel();
            const int64_t veio = dar_xp(p, d["quantidade"]);
            if (veio <= 0) return sem_efeito("o jogo não aceitou o XP; o jogador pode estar no nível máximo");
            return Resposta::certo({{"jogador", p.j.uid}, {"pedido", d["quantidade"]}, {"ganhou", veio}, {"xp", p.xp()}, {"nivel_antes", nivel}, {"nivel", p.nivel()}});
        });

        const bool sobe = m.certo;
        m.comecar("jogador.mudar_nivel");
        m.certo = sobe && muda;
        g_regras.achar(m, u"/Script/Pal.PalUtility:GetGameSetting");
        f.por_nivel = m.pos_classe(u"/Script/Pal.PalGameSetting", u"StatusPointPerLevel");
        f.tec_por_nivel = m.pos_classe(u"/Script/Pal.PalGameSetting", u"technologyPointPerLevel");
        m.acao("jogador.mudar_nivel", R"({"descricao":"leva o jogador a um nível. Subir dá o XP que falta; descer zera os atributos, devolve os pontos do nível novo e mantém as tecnologias liberadas","parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},
            "nivel":{"tipo":"inteiro","min":1,"max":250,"obrigatorio":true}}})", [](const Json& d, const Origem&) {
            Pessoa p;
            if (auto r = abrir(d, p)) return *r;
            if (!tabela()) return Resposta::falha(503, "indisponivel", "o mundo ainda não carregou");
            const int alvo = d["nivel"], antes = p.nivel();
            if (alvo > nivel_maximo()) return Resposta::falha(400, "parametro_invalido", "nivel: o máximo do jogo é " + std::to_string(nivel_maximo()));
            if (alvo > antes)
            {
                if (!p.corpo) return Resposta::falha(409, "jogador_sem_corpo", "o jogador está morto ou em viagem");
                dar_xp(p, g_total[static_cast<size_t>(alvo)] - p.xp());
                if (p.nivel() < alvo && p.xp() < g_total[static_cast<size_t>(alvo)]) dar_xp(p, g_total[static_cast<size_t>(alvo)] - p.xp()); // sobra do arredondamento
            }
            else if (alvo < antes) descer(p, alvo);
            const Json agora = atributos(p);
            g.emitir("jogador.nivel", {{"uid", p.j.uid}, {"antes", antes}, {"agora", p.nivel()}});
            if (p.nivel() != alvo)
            {
                Resposta r = sem_efeito("o jogador parou no nível " + std::to_string(p.nivel()));
                r.corpo["dados"] = agora;
                return r;
            }
            return Resposta::certo({{"antes", antes}, {"agora", agora}});
        });
    }
}
