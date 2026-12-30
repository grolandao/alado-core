// Regras de texto do jogo: sem emoji (o cliente não mostra) e aviso privado em pedaços curtos (o jogo corta o longo).
#pragma once

#include <string>
#include <vector>

namespace alado
{
    std::string sem_emoji(const std::string& utf8);
    std::vector<std::string> quebrar(const std::string& utf8, size_t max); // max em caracteres
    // Texto da janela: título, linha em branco e corpo. Vai dentro de um FName, que aceita até 1023 unidades UTF-16 e
    // derruba o servidor se passar: o que não cabe é cortado, de preferência no fim de uma linha
    constexpr size_t JANELA_MAX = 1000;
    std::string montar_janela(const std::string& titulo, const std::string& corpo, bool& cortado);
    std::u16string para_utf16(const std::string& utf8);
    std::string de_utf16(const char16_t* dados, size_t tamanho);
}
