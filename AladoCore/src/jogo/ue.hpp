// Leitura do Unreal. Regras (em C++ não há pcall: ponteiro errado derruba o servidor):
//   posição de campo só pelo nome, perguntada ao jogo na partida; vivo() em todo ponteiro lido de um campo;
//   nenhum objeto do jogo guardado entre chamadas sem conferir de novo.
#pragma once

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#include <Unreal/CoreUObject/UObject/Class.hpp>
#include <Unreal/FProperty.hpp>
#include <Unreal/FString.hpp>
#include <Unreal/NameTypes.hpp>
#include <Unreal/UClass.hpp>
#include <Unreal/UFunctionStructs.hpp>
#include <Unreal/UObject.hpp>
#include <Unreal/UObjectArray.hpp>
#include <Unreal/UObjectGlobals.hpp>

#include "puro/texto.hpp"

namespace alado::ue
{
    using RC::Unreal::UClass;
    using RC::Unreal::UFunction;
    using RC::Unreal::UObject;
    using RC::Unreal::UStruct;

    struct Guid { uint32_t a, b, c, d; };
    struct Lista { uint8_t* dados; int32_t quantos, cabem; }; // TArray e FString (quantos inclui o zero do fim)

    template <typename T>
    T* campo(void* base, int32_t pos) { return base && pos >= 0 ? reinterpret_cast<T*>(static_cast<uint8_t*>(base) + pos) : nullptr; }
    template <typename T>
    T ler(void* base, int32_t pos, T senao)
    {
        T* p = campo<T>(base, pos);
        return p ? *p : senao;
    }

    inline bool vivo(UObject* o)
    {
        using RC::Unreal::FUObjectArray;
        if (!o) return false;
        const int32_t i = o->GetInternalIndex();
        if (i < 0 || i >= FUObjectArray::GetNumElements()) return false;
        auto* item = FUObjectArray::IndexToObject(i);
        return item && item->GetUObject() == o && FUObjectArray::IsValid(item, false);
    }

    template <typename T>
    T* achar(const char16_t* caminho) { return RC::Unreal::UObjectGlobals::StaticFindObject<T*>(nullptr, nullptr, caminho); }

    inline int32_t posicao(UObject* dono, const char16_t* nome)
    {
        auto* p = dono ? dono->GetPropertyByNameInChain(nome) : nullptr;
        return p ? p->GetOffset_Internal() : -1;
    }

    inline std::string texto(const Guid* g)
    {
        if (!g || !(g->a | g->b | g->c | g->d)) return {};
        char t[33];
        std::snprintf(t, sizeof(t), "%08X%08X%08X%08X", g->a, g->b, g->c, g->d);
        return t;
    }
    inline std::string texto(const Lista* s, int32_t maximo = 4096)
    {
        if (!s || !s->dados || s->quantos <= 1 || s->quantos > maximo) return {};
        return de_utf16(reinterpret_cast<const char16_t*>(s->dados), static_cast<size_t>(s->quantos - 1));
    }
    inline std::string texto(const std::u16string& s) { return de_utf16(s.data(), s.size()); }
    inline RC::Unreal::FName nome(const std::string& s) { return RC::Unreal::FName(para_utf16(s).c_str(), RC::Unreal::FNAME_Add); }

    // Os parâmetros de uma UFunction, zerados. Só chama se tudo foi achado e coube.
    class Chamar
    {
      public:
        explicit Chamar(UFunction* f) : f_(f), ok_(f && f->GetStructureSize() >= 0 && f->GetStructureSize() <= static_cast<int32_t>(sizeof(b_))) {}
        template <typename T>
        Chamar& por(int32_t pos, const T& v)
        {
            if (pos < 0 || !ok_ || pos + static_cast<int32_t>(sizeof(T)) > f_->GetStructureSize()) ok_ = false;
            else std::memcpy(b_ + pos, &v, sizeof(T));
            return *this;
        }
        // FString: a cópia aponta para o texto desta FString, que tem de continuar viva até depois de em()
        Chamar& por_texto(int32_t pos, const RC::Unreal::FString& s)
        {
            Lista l;
            static_assert(sizeof(s) == sizeof(l));
            std::memcpy(&l, &s, sizeof(l));
            return por(pos, l);
        }
        bool em(UObject* o)
        {
            if (!ok_ || !vivo(o)) return false;
            // Um Blueprint pode ter a versão dele desta função, e ProcessEvent não procura: chamaria a de base, que costuma ser vazia
            UFunction* f = f_;
            if (f->HasAnyFunctionFlags(RC::Unreal::EFunctionFlags::FUNC_BlueprintEvent))
                if (UFunction* dele = o->GetFunctionByNameInChain(f->GetNamePrivate()); dele && dele->GetStructureSize() <= static_cast<int32_t>(sizeof(b_))) f = dele;
            o->ProcessEvent(f, b_);
            return true;
        }
        template <typename T>
        T volta(int32_t pos) const
        {
            T v{};
            if (pos >= 0 && pos + sizeof(T) <= sizeof(b_)) std::memcpy(&v, b_ + pos, sizeof(T));
            return v;
        }

      private:
        UFunction* f_;
        bool ok_;
        alignas(16) uint8_t b_[512] = {};
    };
}
