// AladoOlaUnreal: um módulo que também lê o jogo direto, pela API do Unreal que vem no alado-ue4ss.
// O CMakeLists.txt na pasta é o que diz ao compilar-modulo.sh para usar o UE4SS.
#include <alado/alado.hpp>

#include <Unreal/FProperty.hpp>
#include <Unreal/UClass.hpp>
#include <Unreal/UObject.hpp>
#include <Unreal/UObjectGlobals.hpp>

using namespace RC::Unreal;

struct OlaUnreal : alado::Modulo
{
    void iniciar() override
    {
        // A posição do campo é perguntada ao jogo pelo nome, uma vez, ao ligar: atualização do jogo não quebra
        auto* classe = UObjectGlobals::StaticFindObject<UClass*>(nullptr, nullptr, u"/Script/Engine.GameStateBase");
        auto* campo = classe ? classe->GetPropertyByNameInChain(u"PlayerArray") : nullptr;
        if (!campo) throw std::runtime_error("o jogo não tem GameStateBase.PlayerArray");
        const int posicao = campo->GetOffset_Internal();

        acao("ola_unreal.contar", R"({ "descricao": "quantos PlayerState existem agora", "leitura": true })", [posicao](const alado::Json&) {
            UObject* mundo = UObjectGlobals::FindFirstOf(STR("PalGameStateInGame"));
            if (!mundo) return alado::falha(503, "sem_mundo", "o mundo ainda não carregou");
            struct Lista { void* dados; int32_t quantos, cabem; };
            const auto* l = reinterpret_cast<Lista*>(reinterpret_cast<char*>(mundo) + posicao);
            return alado::certo({{"quantos", l->quantos}});
        });
    }
};

ALADO_MODULO(OlaUnreal, "ola_unreal", "1.0.0", "", "")
