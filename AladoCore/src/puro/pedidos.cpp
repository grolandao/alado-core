#include "puro/pedidos.hpp"

#include <cstring>
#include <fstream>

#include <fcntl.h>
#include <unistd.h>

#include "puro/cripto.hpp"
#include "puro/opcoes.hpp"

namespace alado
{
    std::string Pedidos::abrir(const std::string& caminho, int dias, int64_t agora)
    {
        caminho_ = caminho;
        feitos_.clear();
        std::ifstream f(caminho);
        for (std::string l; std::getline(f, l);)
        {
            const Json j = Json::parse(l, nullptr, false);
            if (!j.is_object() || !j.contains("chave") || !j["chave"].is_string()) continue; // linha cortada por uma queda
            const std::string chave = j["chave"];
            const std::string fase = j.value("fase", "");
            if (fase == "comecou") feitos_[chave] = {j.value("marca", ""), j.value("quando", int64_t{0}), false, {}, 0};
            else if (fase == "falhou") feitos_.erase(chave);
            else if (fase == "terminou" && feitos_.count(chave))
            {
                Feito& x = feitos_[chave];
                x.terminou = true, x.codigo = j.value("codigo", 200), x.resposta = j.value("resposta", Json::object());
            }
        }
        f.close();
        std::string novo;
        for (auto i = feitos_.begin(); i != feitos_.end();)
        {
            if (agora - i->second.quando > int64_t{86400} * dias)
            {
                i = feitos_.erase(i);
                continue;
            }
            const Feito& x = i->second;
            novo += texto_json({{"chave", i->first}, {"fase", "comecou"}, {"marca", x.marca}, {"quando", x.quando}}) + "\n";
            if (x.terminou) novo += texto_json({{"chave", i->first}, {"fase", "terminou"}, {"codigo", x.codigo}, {"resposta", x.resposta}}) + "\n";
            ++i;
        }
        std::string motivo;
        return gravar(caminho, novo, 0600, motivo) ? "" : motivo;
    }

    bool Pedidos::anotar(const Json& linha)
    {
        const int fd = ::open(caminho_.c_str(), O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0600);
        if (fd < 0) return false;
        const std::string t = texto_json(linha) + "\n";
        const bool ok = ::write(fd, t.data(), t.size()) == static_cast<ssize_t>(t.size());
        ::close(fd);
        return ok;
    }

    bool Pedidos::comecar(const std::string& usuario, const std::string& id, const std::string& acao, const Json& dados, int64_t agora, Resposta& r)
    {
        const std::string chave = usuario + "/" + id, marca = hex(sha256(acao + "\n" + texto_json(dados)));
        if (const auto i = feitos_.find(chave); i != feitos_.end())
        {
            const Feito& x = i->second;
            if (x.marca != marca) r = Resposta::falha(409, "id_repetido", "este id já foi usado num pedido diferente");
            else if (!x.terminou) r = Resposta::falha(409, "resultado_desconhecido", "o servidor caiu no meio deste pedido; confira no jogo antes de repetir com outro id");
            else
            {
                r = {x.codigo, x.resposta};
                r.corpo["repetido"] = true;
            }
            return false;
        }
        if (!anotar({{"chave", chave}, {"fase", "comecou"}, {"marca", marca}, {"acao", acao}, {"quando", agora}}))
        {
            r = Resposta::falha(503, "sem_registro", "não consegui anotar o pedido em disco; nada foi feito");
            return false;
        }
        feitos_[chave] = {marca, agora, false, {}, 0};
        return true;
    }

    void Pedidos::terminar(const std::string& usuario, const std::string& id, const Resposta& r, int64_t)
    {
        const std::string chave = usuario + "/" + id;
        // Recusa (jogador offline, inventário cheio): nada foi feito, o id pode ser usado de novo.
        // 500 é erro no meio do caminho: pode ter feito uma parte. Fica guardado, e repetir devolve o mesmo erro
        if (!r.ok() && r.codigo != 500)
        {
            anotar({{"chave", chave}, {"fase", "falhou"}});
            feitos_.erase(chave);
            return;
        }
        anotar({{"chave", chave}, {"fase", "terminou"}, {"codigo", r.codigo}, {"resposta", r.corpo}});
        Feito& x = feitos_[chave];
        x.terminou = true, x.codigo = r.codigo, x.resposta = r.corpo;
    }
}
