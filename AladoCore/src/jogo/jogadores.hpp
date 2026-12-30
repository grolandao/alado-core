// Quem está online e as guildas, só leitura. Thread do jogo.
#pragma once

#include <string>
#include <vector>

#include "jogo/ue.hpp"
#include "puro/base.hpp"

namespace alado::jogadores
{
    using ue::UObject;

    struct Jogador
    {
        UObject *estado = nullptr, *controle = nullptr, *corpo = nullptr; // corpo = o que ele controla: o personagem ou a montaria
        std::string uid, nome;
        bool pronto = false;  // o cliente dele já carregou o mundo
        bool montado = false;
        int nivel = 0;        // só a pé (0 = não deu para ler)
        bool tem_posicao = false;
        double x = 0, y = 0, z = 0, giro = 0;
        std::string guilda;   // id
        Json json() const;
    };

    std::vector<std::string> iniciar(); // o que não achou no jogo
    UObject* mundo();                   // GameState
    UObject* estado(const std::string& uid);
    bool ler(UObject* estado, Jogador& j);
    std::vector<Jogador> todos();
    std::string uid_de(UObject* objeto); // PlayerState, controle ou corpo

    struct Membro { std::string uid, nome; bool online = false; int cargo = 0; };
    struct Guilda
    {
        UObject* objeto = nullptr;
        std::string id, nome, lider;
        std::vector<Membro> membros;
        Json json() const;
    };
    bool guildas(std::vector<Guilda>& saida); // false = não deu para ler
}
