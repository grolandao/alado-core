#include "jogo/jogadores.hpp"

#include <chrono>
#include <cmath>

#include <Unreal/Core/Containers/Map.hpp>
#include <Unreal/Property/FBoolProperty.hpp>

namespace alado::jogadores
{
    using namespace ue;

    namespace
    {
        struct P
        {
            UClass *estado, *controle, *personagem, *peao, *guilda;
            int32_t lista, uid, nome, guilda_do_estado, dono, corpo, peao_estado, raiz, pai, lugar, giro, parametros, individuo, salvo, nivel;
            RC::Unreal::FBoolProperty* carregou;
            UObject* util;
            UFunction* grupos;
            int32_t grupos_ctx, grupos_volta, mapa, g_id, g_nome, g_lider, g_membros, itens, item_tam, item_uid, item_info, info_estado, info_nome, info_cargo;
        } p{};

        bool posicao_de(UObject* ator, Jogador& j)
        {
            UObject* c = ue::ler<UObject*>(ator, p.raiz, nullptr);
            for (int i = 0; c && i < 8 && vivo(c); ++i) // montado: sobe até quem não tem pai
            {
                UObject* pai = ue::ler<UObject*>(c, p.pai, nullptr);
                if (pai) { c = pai; continue; }
                const double* l = campo<double>(c, p.lugar);
                const double* g = campo<double>(c, p.giro); // Pitch, Yaw, Roll
                if (!l || !std::isfinite(l[0]) || !std::isfinite(l[1]) || !std::isfinite(l[2])) return false;
                j.x = l[0], j.y = l[1], j.z = l[2], j.giro = g && std::isfinite(g[1]) ? g[1] : 0;
                return true;
            }
            return false;
        }

        template <typename F>
        void cada_estado(F f)
        {
            UObject* gs = mundo();
            const Lista* l = gs ? campo<Lista>(gs, p.lista) : nullptr;
            if (!l || !l->dados || l->quantos <= 0 || l->quantos > 512) return;
            const std::vector<UObject*> copia(reinterpret_cast<UObject**>(l->dados), reinterpret_cast<UObject**>(l->dados) + l->quantos);
            for (UObject* e : copia)
                if (vivo(e) && e->IsA(p.estado) && !f(e)) return;
        }
    }

    std::vector<std::string> iniciar()
    {
        std::vector<std::string> falta;
        const auto classe = [&](const char16_t* c) {
            auto* r = achar<UClass>(c);
            if (!r) falta.push_back(texto(std::u16string(c)));
            return r;
        };
        const auto pos = [&](UObject* d, const char16_t* n) {
            const int32_t r = posicao(d, n);
            if (r < 0) falta.push_back(texto(std::u16string(n)));
            return r;
        };
        const auto estrutura = [&](const char16_t* c) {
            auto* r = achar<UStruct>(c);
            if (!r) falta.push_back(texto(std::u16string(c)));
            return r;
        };
        p.estado = classe(u"/Script/Pal.PalPlayerState");
        p.controle = classe(u"/Script/Engine.Controller");
        p.peao = classe(u"/Script/Engine.Pawn");
        p.personagem = classe(u"/Script/Pal.PalPlayerCharacter");
        p.lista = pos(classe(u"/Script/Engine.GameStateBase"), u"PlayerArray");
        p.uid = pos(p.estado, u"PlayerUId");
        p.nome = pos(p.estado, u"PlayerNamePrivate");
        p.guilda_do_estado = pos(p.estado, u"GuildBelongTo");
        UClass* ator = classe(u"/Script/Engine.Actor");
        p.dono = pos(ator, u"Owner");
        p.raiz = pos(ator, u"RootComponent");
        p.corpo = pos(p.controle, u"Pawn");
        p.peao_estado = pos(p.peao, u"PlayerState");
        UClass* cena = classe(u"/Script/Engine.SceneComponent");
        p.pai = pos(cena, u"AttachParent");
        p.lugar = pos(cena, u"RelativeLocation");
        p.giro = pos(cena, u"RelativeRotation");
        p.parametros = pos(classe(u"/Script/Pal.PalCharacter"), u"CharacterParameterComponent");
        p.individuo = pos(classe(u"/Script/Pal.PalCharacterParameterComponent"), u"IndividualParameter");
        p.salvo = pos(classe(u"/Script/Pal.PalIndividualCharacterParameter"), u"SaveParameter");
        p.nivel = pos(estrutura(u"/Script/Pal.PalIndividualCharacterSaveParameter"), u"Level");
        p.carregou = p.estado ? RC::Unreal::CastField<RC::Unreal::FBoolProperty>(p.estado->GetPropertyByNameInChain(u"bIsCompleteLoadInitWorldPartition_InServer")) : nullptr;
        if (!p.carregou) falta.push_back("bIsCompleteLoadInitWorldPartition_InServer");

        p.util = achar<UObject>(u"/Script/Pal.Default__PalUtility");
        p.grupos = achar<UFunction>(u"/Script/Pal.PalUtility:GetGroupManager");
        p.grupos_ctx = pos(p.grupos, u"WorldContextObject");
        p.grupos_volta = pos(p.grupos, u"ReturnValue");
        p.mapa = pos(classe(u"/Script/Pal.PalGroupManager"), u"GuildMap");
        p.guilda = classe(u"/Script/Pal.PalGroupGuild");
        p.g_id = pos(p.guilda, u"ID");
        p.g_nome = pos(p.guilda, u"GuildName");
        p.g_lider = pos(p.guilda, u"AdminPlayerUId");
        p.g_membros = pos(p.guilda, u"PlayerInfoRepInfoArray");
        p.itens = pos(estrutura(u"/Script/Pal.PalFastGuildPlayerInfoRepInfoArray"), u"Items");
        UStruct* item = estrutura(u"/Script/Pal.PalGuildPlayerInfoRepInfo");
        p.item_tam = item ? item->GetStructureSize() : 0;
        p.item_uid = pos(item, u"PlayerUId");
        p.item_info = pos(item, u"PlayerInfo");
        UStruct* info = estrutura(u"/Script/Pal.PalGuildPlayerInfo");
        p.info_estado = pos(info, u"Status");
        p.info_nome = pos(info, u"PlayerName");
        p.info_cargo = pos(info, u"Role");
        return falta;
    }

    UObject* mundo()
    {
        // O GameState dura a partida inteira. Procurar custa caro: guarda, confere antes de usar e não insiste
        static UObject* g = nullptr;
        static std::chrono::steady_clock::time_point proxima{};
        if (vivo(g)) return g;
        g = nullptr;
        const auto agora = std::chrono::steady_clock::now();
        if (agora < proxima) return nullptr;
        proxima = agora + std::chrono::seconds(5);
        g = RC::Unreal::UObjectGlobals::FindFirstOf(STR("PalGameStateInGame"));
        return vivo(g) ? g : (g = nullptr);
    }

    UObject* estado(const std::string& uid)
    {
        UObject* achado = nullptr;
        if (!uid.empty())
            cada_estado([&](UObject* e) {
                if (texto(campo<Guid>(e, p.uid)) != uid) return true;
                achado = e;
                return false;
            });
        return achado;
    }

    bool ler(UObject* e, Jogador& j)
    {
        if (!vivo(e) || !p.estado || !e->IsA(p.estado)) return false;
        j = {};
        j.estado = e;
        j.uid = texto(campo<Guid>(e, p.uid));
        if (j.uid.empty()) return false; // ainda conectando
        j.nome = texto(campo<Lista>(e, p.nome), 256);
        j.pronto = p.carregou && p.carregou->GetPropertyValueInContainer(e);
        if (UObject* g = ue::ler<UObject*>(e, p.guilda_do_estado, nullptr); vivo(g)) j.guilda = texto(campo<Guid>(g, p.g_id));
        UObject* c = ue::ler<UObject*>(e, p.dono, nullptr);
        if (!vivo(c) || !p.controle || !c->IsA(p.controle)) return true;
        j.controle = c;
        UObject* corpo = ue::ler<UObject*>(c, p.corpo, nullptr);
        if (!vivo(corpo)) return true; // morto, ou em viagem rápida
        j.corpo = corpo;
        j.montado = p.personagem && !corpo->IsA(p.personagem);
        j.tem_posicao = posicao_de(corpo, j);
        if (!j.montado)
        {
            UObject* comp = ue::ler<UObject*>(corpo, p.parametros, nullptr);
            UObject* ind = vivo(comp) ? ue::ler<UObject*>(comp, p.individuo, nullptr) : nullptr;
            if (uint8_t* s = vivo(ind) ? campo<uint8_t>(ind, p.salvo) : nullptr) j.nivel = ue::ler<uint8_t>(s, p.nivel, 0);
        }
        return true;
    }

    std::vector<Jogador> todos()
    {
        std::vector<Jogador> r;
        cada_estado([&](UObject* e) {
            if (Jogador j; ler(e, j)) r.push_back(std::move(j));
            return true;
        });
        return r;
    }

    std::string uid_de(UObject* o)
    {
        if (!vivo(o) || !p.estado) return {};
        if (o->IsA(p.estado)) return texto(campo<Guid>(o, p.uid));
        UObject* e = nullptr;
        if (p.controle && o->IsA(p.controle))
        {
            static const int32_t c = posicao(p.controle, u"PlayerState");
            e = ue::ler<UObject*>(o, c, nullptr);
        }
        else if (p.peao && o->IsA(p.peao))
            e = ue::ler<UObject*>(o, p.peao_estado, nullptr);
        if (vivo(e) && e->IsA(p.estado)) return texto(campo<Guid>(e, p.uid));
        for (const auto& j : todos()) // corpo de quem está montado não aponta para o PlayerState
            if (j.corpo == o) return j.uid;
        return {};
    }

    Json Jogador::json() const
    {
        Json r{{"uid", uid}, {"nome", nome}, {"pronto", pronto}, {"montado", montado}, {"nivel", nivel ? Json(nivel) : Json()}, {"guilda", guilda.empty() ? Json() : Json(guilda)}};
        r["posicao"] = tem_posicao ? Json{{"x", std::round(x)}, {"y", std::round(y)}, {"z", std::round(z)}, {"giro", std::round(giro)}} : Json();
        return r;
    }

    Json Guilda::json() const
    {
        Json m = Json::array();
        for (const auto& x : membros) m.push_back({{"uid", x.uid}, {"nome", x.nome}, {"online", x.online}, {"cargo", x.cargo}});
        return {{"id", id}, {"nome", nome}, {"lider", lider}, {"membros", std::move(m)}};
    }

    bool guildas(std::vector<Guilda>& saida)
    {
        using RC::Unreal::FScriptMap;
        saida.clear();
        UObject* ctx = mundo();
        if (!ctx || !p.guilda || p.mapa < 0 || p.g_id < 0 || p.g_nome < 0 || p.g_membros < 0 || p.itens < 0 || p.item_tam <= 0 || p.item_uid < 0 || p.item_info < 0 ||
            p.info_nome < 0)
            return false;
        Chamar c(p.grupos);
        if (!c.por(p.grupos_ctx, ctx).em(p.util)) return false;
        UObject* g = c.volta<UObject*>(p.grupos_volta);
        auto* mapa = vivo(g) ? campo<FScriptMap>(g, p.mapa) : nullptr;
        if (!mapa) return false;
        const auto desenho = FScriptMap::GetScriptLayout(16, 4, 8, 8); // TMap<FGuid, UPalGroup*>
        const int32_t n = mapa->GetMaxIndex();
        if (n < 0 || n > 100000) return false;
        for (int32_t i = 0; i < n; ++i)
        {
            if (!mapa->IsValidIndex(i)) continue;
            auto* par = static_cast<uint8_t*>(mapa->GetData(i, desenho));
            UObject* o = par ? *reinterpret_cast<UObject**>(par + desenho.ValueOffset) : nullptr;
            if (!vivo(o) || !o->IsA(p.guilda)) continue;
            Guilda x;
            x.objeto = o;
            x.id = texto(campo<Guid>(o, p.g_id));
            x.nome = texto(campo<Lista>(o, p.g_nome), 256);
            x.lider = texto(campo<Guid>(o, p.g_lider));
            const Lista* l = campo<Lista>(o, p.g_membros + p.itens);
            if (l && l->dados && l->quantos > 0 && l->quantos <= 1000)
                for (int32_t k = 0; k < l->quantos; ++k)
                {
                    uint8_t* it = l->dados + static_cast<size_t>(k) * static_cast<size_t>(p.item_tam);
                    Membro m;
                    m.uid = texto(campo<Guid>(it, p.item_uid));
                    m.nome = texto(campo<Lista>(it + p.item_info, p.info_nome), 256);
                    m.cargo = ue::ler<uint8_t>(it + p.item_info, p.info_cargo, 0);
                    m.online = ue::ler<uint8_t>(it + p.item_info, p.info_estado, 0) == 1;
                    if (!m.uid.empty()) x.membros.push_back(std::move(m));
                }
            if (!x.id.empty()) saida.push_back(std::move(x));
        }
        return true;
    }
}
