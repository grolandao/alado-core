#include "puro/eventos.hpp"

#include <algorithm>
#include <chrono>

namespace alado
{
    void Eventos::configurar(size_t guardar, std::vector<std::string> desligados, const std::string& partida)
    {
        std::lock_guard t(m_);
        guardar_ = guardar, desligados_ = std::move(desligados), partida_ = partida;
    }

    void Eventos::ouvir(const std::string& dono, const std::string& padrao, Ouvinte f) { ouvintes_.push_back({dono, padrao, std::move(f)}); }

    void Eventos::remover_do_dono(const std::string& dono)
    {
        ouvintes_.erase(std::remove_if(ouvintes_.begin(), ouvintes_.end(), [&](const Escuta& e) { return e.dono == dono; }), ouvintes_.end());
    }

    bool Eventos::ligado(const std::string& nome) const
    {
        return std::none_of(desligados_.begin(), desligados_.end(), [&](const std::string& p) { return casa(p, nome); });
    }

    bool Eventos::emitir(const std::string& nome, Json dados, int64_t quando)
    {
        if (!ligado(nome)) return false;
        if (fundo_ >= 8) return false; // evento que gera evento que gera evento...
        {
            std::lock_guard t(m_);
            Json j{{"n", ++n_}, {"quando", quando}, {"nome", nome}, {"dados", dados}};
            itens_.push_back({n_, nome, std::move(j)});
            while (itens_.size() > guardar_) itens_.pop_front();
        }
        novo_.notify_all();
        ++fundo_;
        for (size_t i = 0; i < ouvintes_.size(); ++i) // por índice: um ouvinte pode criar outro
        {
            if (!casa(ouvintes_[i].padrao, nome)) continue;
            const Ouvinte f = ouvintes_[i].f;
            f(nome, dados);
        }
        --fundo_;
        return true;
    }

    uint64_t Eventos::ultimo() const
    {
        std::lock_guard t(m_);
        return n_;
    }

    void Eventos::encerrar()
    {
        std::lock_guard t(m_);
        fim_ = true;
        novo_.notify_all();
    }

    Json Eventos::ler(uint64_t desde, size_t maximo, const std::vector<std::string>& permissoes, int espera_ms)
    {
        const auto ate = std::chrono::steady_clock::now() + std::chrono::milliseconds(espera_ms);
        std::unique_lock t(m_);
        for (;;)
        {
            Json lista = Json::array();
            uint64_t visto = std::min(desde, n_); // número maior que o último = servidor reiniciou: quem lê confere a partida
            for (const auto& i : itens_)
            {
                if (i.n <= desde) continue;
                if (lista.size() >= maximo) break;
                visto = i.n;
                if (std::any_of(permissoes.begin(), permissoes.end(), [&](const std::string& p) { return casa(p, "evento." + i.nome); })) lista.push_back(i.json);
            }
            if (!lista.empty() || espera_ms <= 0 || fim_ || novo_.wait_until(t, ate) == std::cv_status::timeout)
            {
                const bool perdeu = !itens_.empty() && desde + 1 < itens_.front().n && desde > 0;
                return {{"partida", partida_}, {"ate", visto}, {"perdeu", perdeu}, {"eventos", std::move(lista)}};
            }
        }
    }
}
