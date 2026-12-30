// O que todas as partes usam. Nada aqui conhece o Unreal: dá para compilar e testar fora do jogo (testes/).
#pragma once

#include <cstdint>
#include <functional>
#include <string>

#include <nlohmann/json.hpp>

namespace alado
{
    using Json = nlohmann::json;

    enum class Nivel { erro = 0, aviso = 1, info = 2, detalhe = 3 };
    using Log = std::function<void(Nivel, const std::string&)>;

    // Resposta de uma ação. codigo segue o HTTP: a API devolve o mesmo número.
    struct Resposta
    {
        int codigo = 200;
        Json corpo = Json::object();

        bool ok() const { return codigo >= 200 && codigo < 300; }
        Json json() const
        {
            Json r = corpo.is_object() ? corpo : Json{{"dados", corpo}};
            r["ok"] = ok();
            return r;
        }
        static Resposta certo(Json dados = Json::object(), int codigo = 200) { return {codigo, {{"dados", std::move(dados)}}}; }
        static Resposta falha(int codigo, const std::string& erro, const std::string& mensagem)
        {
            return {codigo, {{"erro", erro}, {"mensagem", mensagem}}};
        }
    };

    // Texto JSON para mandar para fora. Texto do jogo pode ter bytes inválidos: troca em vez de lançar erro.
    inline std::string texto_json(const Json& j) { return j.dump(-1, ' ', false, Json::error_handler_t::replace); }

    // "item.*" vale para "item.dar"; "*" vale para tudo.
    bool casa(const std::string& padrao, const std::string& nome);
    std::string minusculas(std::string s); // só ASCII
}
