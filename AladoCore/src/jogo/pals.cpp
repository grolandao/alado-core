#include "jogo/pals.hpp"

#include <algorithm>
#include <map>

#include "jogo/jogadores.hpp"
#include "puro/opcoes.hpp"

namespace alado::pals
{
    using namespace ue;
    using RC::Unreal::FName;

    namespace
    {
        struct P
        {
            UObject* util;
            UFunction *gerente, *conteiner, *parametro;
            int32_t g_ctx, g_volta, c_id, c_volta, p_volta, otomo, otomo_id, caixa, alvo, por_pagina, vagas, punho, punho_id, salvo;
            int32_t especie, nivel, estrelas, sexo, apelido, raro, golpes, vida, vida_max, t_vida, t_ataque, t_defesa, passivas, fome, fome_max, sanidade, amizade;
            RC::Unreal::UEnum* golpe;
        } p{};
        bool g_pronto = false, g_ingles = false;
        std::map<std::string, std::pair<std::string, std::string>> g_nomes; // minúsculas -> pt, en
        std::map<std::string, std::string> g_ids;                          // minúsculas -> id da tabela
        std::map<std::string, std::string> g_passivas;

        std::string de_nome(const FName& n) { return texto(std::u16string(FName(n).ToString())); }

        Json lista_de_vagas(const Lista* l, size_t de, size_t quantas)
        {
            Json r = Json::array();
            for (size_t i = de; l && l->dados && l->quantos > 0 && l->quantos <= 20000 && i < static_cast<size_t>(l->quantos) && i < de + quantas; ++i)
            {
                UObject* vaga = reinterpret_cast<UObject**>(l->dados)[i];
                UObject* punho = vivo(vaga) ? ler<UObject*>(vaga, p.punho, nullptr) : nullptr;
                if (!vivo(punho)) continue; // vazia
                Chamar c(p.parametro);
                Json pal = c.em(punho) ? individuo(c.volta<UObject*>(p.p_volta)) : Json();
                if (pal.is_null()) continue;
                pal["vaga"] = i - de + 1;
                pal["id"] = id_do_punho(punho);
                r.push_back(std::move(pal));
            }
            return r;
        }
    }

    bool pronto() { return g_pronto; }
    std::string id_do_punho(UObject* punho) { return vivo(punho) ? texto(campo<Guid>(punho, p.punho_id)) : std::string(); }

    std::vector<std::string> iniciar(const std::string& nomes, const std::string& passivas, bool ingles)
    {
        std::vector<std::string> falta;
        Json j;
        std::string motivo;
        g_ingles = ingles;
        if (nomes.empty()) {} // desligada em config.json
        else if (ler_json(nomes, j, motivo) && j.is_object())
        {
            for (const auto& [id, v] : j.items())
                if (v.is_array() && v.size() == 2 && v[0].is_string() && v[1].is_string()) g_nomes[minusculas(id)] = {v[0], v[1]}, g_ids[minusculas(id)] = id;
        }
        else falta.push_back(nomes + ": " + motivo + ". Os Pals aparecem só com o id");
        if (passivas.empty()) {}
        else if (ler_json(passivas, j, motivo) && j.is_object())
        {
            for (const auto& [id, v] : j.items())
                if (v.is_string()) g_passivas[id] = v;
        }
        else falta.push_back(passivas + ": " + motivo);

        const size_t antes = falta.size();
        const auto fn = [&](const char16_t* c) {
            auto* f = achar<UFunction>(c);
            if (!f) falta.push_back("pals: o jogo não tem " + texto(std::u16string(c)));
            return f;
        };
        const auto pos = [&](UObject* d, const char16_t* n) {
            const int32_t r = posicao(d, n);
            if (r < 0) falta.push_back("pals: não achei " + texto(std::u16string(n)));
            return r;
        };
        p.util = achar<UObject>(u"/Script/Pal.Default__PalUtility");
        p.gerente = fn(u"/Script/Pal.PalUtility:GetCharacterContainerManager");
        p.g_ctx = pos(p.gerente, u"WorldContextObject");
        p.g_volta = pos(p.gerente, u"ReturnValue");
        p.conteiner = fn(u"/Script/Pal.PalCharacterContainerManager:GetContainer");
        p.c_id = pos(p.conteiner, u"ContainerId");
        p.c_volta = pos(p.conteiner, u"ReturnValue");
        p.parametro = fn(u"/Script/Pal.PalIndividualCharacterHandle:TryGetIndividualParameter");
        p.p_volta = pos(p.parametro, u"ReturnValue");
        auto* estado = achar<UClass>(u"/Script/Pal.PalPlayerState");
        p.otomo = pos(estado, u"OtomoData");
        p.otomo_id = pos(achar<UClass>(u"/Script/Pal.PalPlayerOtomoData"), u"OtomoCharacterContainerId");
        p.caixa = pos(estado, u"PalStorage");
        auto* guarda = achar<UClass>(u"/Script/Pal.PalPlayerDataPalStorage");
        p.alvo = pos(guarda, u"TargetContainer");
        p.por_pagina = pos(guarda, u"SlotNumInPage");
        p.vagas = pos(achar<UClass>(u"/Script/Pal.PalIndividualCharacterContainer"), u"SlotArray");
        p.punho = pos(achar<UClass>(u"/Script/Pal.PalIndividualCharacterSlot"), u"Handle");
        p.punho_id = pos(achar<UClass>(u"/Script/Pal.PalIndividualCharacterHandle"), u"ID");
        const int32_t instancia = pos(achar<UStruct>(u"/Script/Pal.PalInstanceID"), u"InstanceId");
        if (p.punho_id >= 0) p.punho_id += instancia;
        p.salvo = pos(achar<UClass>(u"/Script/Pal.PalIndividualCharacterParameter"), u"SaveParameter");
        auto* s = achar<UStruct>(u"/Script/Pal.PalIndividualCharacterSaveParameter");
        p.especie = pos(s, u"CharacterID");
        p.nivel = pos(s, u"Level");
        p.estrelas = pos(s, u"Rank");
        p.sexo = pos(s, u"Gender");
        p.apelido = pos(s, u"NickName");
        p.raro = pos(s, u"IsRarePal");
        p.golpes = pos(s, u"EquipWaza");
        p.vida = pos(s, u"Hp");
        p.vida_max = pos(s, u"MaxHP");
        p.t_vida = pos(s, u"Talent_HP");
        p.t_ataque = pos(s, u"Talent_Shot");
        p.t_defesa = pos(s, u"Talent_Defense");
        p.passivas = pos(s, u"PassiveSkillList");
        p.fome = pos(s, u"FullStomach");
        p.fome_max = pos(s, u"MaxFullStomach");
        p.sanidade = pos(s, u"SanityValue");
        p.amizade = pos(s, u"FriendshipPoint");
        p.golpe = achar<RC::Unreal::UEnum>(u"/Script/Pal.EPalWazaID");
        g_pronto = p.util && falta.size() == antes;
        return falta;
    }

    Json individuo(UObject* parametro)
    {
        uint8_t* s = vivo(parametro) ? campo<uint8_t>(parametro, p.salvo) : nullptr;
        const FName* id = s ? campo<FName>(s, p.especie) : nullptr;
        if (!id || *id == FName()) return {};
        std::string especie = de_nome(*id);
        const auto n = g_nomes.find(minusculas(especie));
        Json r{{"especie", especie}, {"nome", nullptr}, {"nome_en", nullptr}};
        if (n != g_nomes.end()) r["nome"] = n->second.first.empty() || g_ingles ? n->second.second : n->second.first, r["nome_en"] = n->second.second;
        const std::string apelido = texto(campo<Lista>(s, p.apelido), 256);
        r["apelido"] = apelido.empty() ? Json() : Json(apelido);
        r["nivel"] = ler<uint8_t>(s, p.nivel, 0);
        const int sexo = ler<uint8_t>(s, p.sexo, 0);
        r["sexo"] = sexo == 1 ? Json("macho") : sexo == 2 ? Json("femea") : Json();
        r["alfa"] = minusculas(especie).rfind("boss_", 0) == 0;
        r["raro"] = ler<uint8_t>(s, p.raro, 0) != 0;
        r["estrelas"] = std::max(0, ler<uint8_t>(s, p.estrelas, 1) - 1); // o jogo guarda de 1 a 5
        r["talentos"] = {{"vida", ler<uint8_t>(s, p.t_vida, 0)}, {"ataque", ler<uint8_t>(s, p.t_ataque, 0)}, {"defesa", ler<uint8_t>(s, p.t_defesa, 0)}};
        r["vida"] = ler<int64_t>(s, p.vida, 0) / 1000; // número do jogo com 3 casas
        r["vida_max"] = ler<int64_t>(s, p.vida_max, 0) / 1000;
        r["fome"] = static_cast<int>(ler<float>(s, p.fome, 0));
        r["fome_max"] = static_cast<int>(ler<float>(s, p.fome_max, 0));
        r["sanidade"] = static_cast<int>(ler<float>(s, p.sanidade, 0));
        r["amizade"] = ler<int32_t>(s, p.amizade, 0);
        r["passivas"] = Json::array();
        if (const Lista* l = campo<Lista>(s, p.passivas); l && l->dados && l->quantos > 0 && l->quantos <= 64)
            for (int32_t i = 0; i < l->quantos; ++i)
            {
                const std::string x = de_nome(reinterpret_cast<const FName*>(l->dados)[i]);
                const auto a = g_passivas.find(x);
                r["passivas"].push_back({{"id", x}, {"nome", a == g_passivas.end() ? Json() : Json(a->second)}});
            }
        r["golpes"] = Json::array();
        if (const Lista* l = campo<Lista>(s, p.golpes); l && l->dados && l->quantos > 0 && l->quantos <= 64)
            for (int32_t i = 0; i < l->quantos; ++i)
            {
                const uint16_t v = reinterpret_cast<const uint16_t*>(l->dados)[i];
                std::string x = p.golpe ? de_nome(p.golpe->GetNameByValue(v)) : std::to_string(v);
                r["golpes"].push_back(x.substr(x.rfind(':') + 1));
            }
        return r;
    }

    bool time(UObject* estado, Json& vagas)
    {
        UObject* d = g_pronto && vivo(estado) ? ler<UObject*>(estado, p.otomo, nullptr) : nullptr;
        UObject* mundo = jogadores::mundo();
        if (!vivo(d) || !mundo) return false;
        Chamar g(p.gerente);
        if (!g.por(p.g_ctx, mundo).em(p.util)) return false;
        Chamar c(p.conteiner);
        if (!c.por(p.c_id, ler<Guid>(d, p.otomo_id, Guid{})).em(g.volta<UObject*>(p.g_volta))) return false;
        UObject* cont = c.volta<UObject*>(p.c_volta);
        if (!vivo(cont)) return false;
        vagas = lista_de_vagas(campo<Lista>(cont, p.vagas), 0, 20);
        return true;
    }

    bool caixa(UObject* estado, int pagina, Json& saida)
    {
        UObject* d = g_pronto && vivo(estado) ? ler<UObject*>(estado, p.caixa, nullptr) : nullptr;
        UObject* cont = vivo(d) ? ler<UObject*>(d, p.alvo, nullptr) : nullptr;
        const int por = vivo(d) ? ler<int32_t>(d, p.por_pagina, 0) : 0;
        const Lista* l = vivo(cont) ? campo<Lista>(cont, p.vagas) : nullptr;
        if (!l || por <= 0 || por > 1000) return false;
        int ocupadas = 0;
        for (int32_t i = 0; l->dados && i < l->quantos && l->quantos <= 20000; ++i)
        {
            UObject* v = reinterpret_cast<UObject**>(l->dados)[i];
            ocupadas += vivo(v) && ler<UObject*>(v, p.punho, nullptr);
        }
        saida = {{"pagina", pagina}, {"paginas", (l->quantos + por - 1) / por}, {"vagas_por_pagina", por}, {"pals_na_caixa", ocupadas},
                 {"pals", lista_de_vagas(l, static_cast<size_t>(pagina - 1) * static_cast<size_t>(por), static_cast<size_t>(por))}};
        return true;
    }

    Json buscar(const std::string& t, size_t quantos)
    {
        const std::string b = minusculas(t);
        Json r = Json::array();
        for (const auto& [chave, n] : g_nomes)
            if (r.size() < quantos && (chave.find(b) != std::string::npos || minusculas(n.first).find(b) != std::string::npos || minusculas(n.second).find(b) != std::string::npos))
                r.push_back({{"especie", g_ids[chave]}, {"nome", n.first.empty() || g_ingles ? n.second : n.first}, {"nome_en", n.second}});
        return r;
    }
}
