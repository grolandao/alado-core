// lanca: não consegue iniciar. O que ele criou antes de falhar tem de sumir.
#include <alado/alado.hpp>
struct Lanca : alado::Modulo
{
    void iniciar() override
    {
        acao("lanca.sobra", "{}", [](const alado::Json&) { return alado::certo(); });
        throw std::runtime_error("de propósito");
    }
};
ALADO_MODULO(Lanca, "lanca", "1.0.0", "", "")
