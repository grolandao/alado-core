// sem-par: precisa de um módulo que não ligou.
#include <alado/alado.hpp>
struct SemPar : alado::Modulo { void iniciar() override { erro("liguei sem o meu par"); } };
ALADO_MODULO(SemPar, "sem-par", "1.0.0", "lanca", "")
