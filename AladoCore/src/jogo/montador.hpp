// O que os arquivos de ações usam para achar as funções do jogo e criar as ações. Faltou uma função: só aquela ação não é
// criada, com aviso no log.
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "jogo/acoes_jogo.hpp"
#include "jogo/jogadores.hpp"

namespace alado::acoes_jogo
{
    struct Montador
    {
        const Ambiente& g;
        std::vector<std::string>& avisos;
        std::string grupo = {};
        bool certo = true;

        void comecar(const char* nome) { grupo = nome, certo = true; }
        void faltou(const std::string& o_que) { certo = false, avisos.push_back(grupo + ": " + o_que); }
        ue::UFunction* fn(const char16_t* c)
        {
            auto* f = ue::achar<ue::UFunction>(c);
            if (!f) faltou("o jogo não tem " + ue::texto(std::u16string(c)));
            return f;
        }
        int32_t pos(ue::UObject* dono, const char16_t* nome)
        {
            const int32_t r = ue::posicao(dono, nome);
            if (r < 0) faltou("não achei " + ue::texto(std::u16string(nome)));
            return r;
        }
        int32_t pos_classe(const char16_t* classe, const char16_t* nome) { return pos(ue::achar<ue::UClass>(classe), nome); }
        void acao(const char* nome, const char* definicao, std::function<Resposta(const Json&, const Origem&)> f)
        {
            if (!certo) return;
            if (const std::string x = g.acoes.criar(nome, "core", definicao, true, std::move(f)); !x.empty()) avisos.push_back(std::string(nome) + ": " + x);
        }
    };

    // Uma função de PalUtility que devolve um gerente do jogo a partir do mundo
    struct Gerente
    {
        ue::UFunction* f = nullptr;
        int32_t ctx = -1, volta = -1;
        void achar(Montador& m, const char16_t* caminho) { f = m.fn(caminho), ctx = m.pos(f, u"WorldContextObject"), volta = m.pos(f, u"ReturnValue"); }
        ue::UObject* pegar() const
        {
            static ue::UObject* util = ue::achar<ue::UObject>(u"/Script/Pal.Default__PalUtility");
            ue::UObject* mundo = jogadores::mundo();
            ue::Chamar c(f);
            if (!mundo || !c.por(ctx, mundo).em(util)) return nullptr;
            auto* r = c.volta<ue::UObject*>(volta);
            return ue::vivo(r) ? r : nullptr;
        }
    };

    // O jogador do parâmetro, pronto para receber uma ação
    inline std::optional<Resposta> pegar(const Json& d, jogadores::Jogador& j)
    {
        if (!jogadores::ler(jogadores::estado(d["jogador"]), j) || !j.controle) return Resposta::falha(409, "jogador_offline", "o jogador não está no servidor");
        if (!j.pronto) return Resposta::falha(409, "jogador_carregando", "o jogador ainda está carregando o mundo");
        return {};
    }
    inline Resposta sem_efeito(const std::string& m) { return Resposta::falha(422, "recusado_pelo_jogo", m); }

    void iniciar_mundo(const Ambiente& g, std::vector<std::string>& avisos);     // mundo.*
    void mundo_a_cada_segundo();
    double taxa_agora(const std::string& taxa); // o valor que está no jogo, ou 1
    void iniciar_progresso(const Ambiente& g, std::vector<std::string>& avisos); // XP, nível e atributos
}
