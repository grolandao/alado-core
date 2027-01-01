#include "puro/registro.hpp"

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>

namespace alado
{
    namespace fs = std::filesystem;

    static bool nome_certo(const std::string& s)
    {
        return !s.empty() && s.size() <= 48 && s.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") == std::string::npos;
    }
    static bool dia_certo(const std::string& d)
    {
        if (d.size() != 10) return false;
        for (size_t i = 0; i < 10; ++i)
            if ((i == 4 || i == 7) ? d[i] != '-' : (d[i] < '0' || d[i] > '9')) return false;
        return true;
    }
    static std::tm local(int64_t ms)
    {
        const std::time_t t = static_cast<std::time_t>(ms / 1000);
        std::tm r{};
        ::localtime_r(&t, &r);
        return r;
    }

    std::string Registro::dia_de(int64_t ms)
    {
        const std::tm t = local(ms);
        char b[16];
        std::strftime(b, sizeof(b), "%Y-%m-%d", &t);
        return b;
    }
    std::string Registro::hora_de(int64_t ms)
    {
        const std::tm t = local(ms);
        char b[16], r[24];
        std::strftime(b, sizeof(b), "%H:%M:%S", &t);
        std::snprintf(r, sizeof(r), "%s.%03d", b, static_cast<int>(ms % 1000));
        return r;
    }
    const char* Registro::nome_do(Nivel n)
    {
        static const char* nomes[] = {"erro", "aviso", "info", "detalhe"};
        return nomes[static_cast<int>(n)];
    }
    bool Registro::nivel_de(const std::string& nome, Nivel& n)
    {
        for (int i = 0; i < 4; ++i)
            if (nome == nome_do(static_cast<Nivel>(i))) return n = static_cast<Nivel>(i), true;
        return false;
    }

    Registro::~Registro() { encerrar(); }

    std::vector<std::string> Registro::configurar(Opcoes o, Tela tela)
    {
        encerrar();
        std::vector<std::string> avisos;
        o_ = std::move(o), tela_ = std::move(tela), fim_ = false;
        niveis_.clear();
        for (const auto& [m, v] : o_.niveis.items())
        {
            Nivel n = Nivel::info;
            if (v.is_string() && nivel_de(v, n)) niveis_[m] = n;
            else avisos.push_back("config.json: log.modulos." + m + ": use erro, aviso, info ou detalhe");
        }
        for (auto& e : o_.esconder) e = minusculas(e);
        if (o_.pasta.empty()) return avisos;
        std::error_code e;
        fs::create_directories(o_.pasta + "/registros", e);
        if (e)
        {
            avisos.push_back("não consigo gravar em " + o_.pasta + ": " + e.message() + ". O log fica só no UE4SS.log");
            o_.pasta.clear();
            return avisos;
        }
        fs::permissions(o_.pasta, fs::perms::owner_all | fs::perms::group_read | fs::perms::group_exec, e); // tem IP e conversa
        t_ = std::thread([this] { gravar(); });
        return avisos;
    }

    Json Registro::esconder(Json j) const
    {
        if (j.is_array())
            for (auto& x : j) x = esconder(std::move(x));
        else if (j.is_object())
            for (auto& [k, v] : j.items())
                v = std::find(o_.esconder.begin(), o_.esconder.end(), minusculas(k)) != o_.esconder.end() ? Json("***") : esconder(std::move(v));
        return j;
    }

    void Registro::linha(Nivel n, const std::string& modulo, const std::string& texto, int64_t agora)
    {
        std::lock_guard t(m_);
        const auto proprio = niveis_.find(modulo);
        if (n > (proprio == niveis_.end() ? o_.nivel : proprio->second)) return;
        std::string limpo = texto.substr(0, 4000); // uma linha é uma linha: quem escreve não inventa outra
        std::replace(limpo.begin(), limpo.end(), '\n', ' ');
        std::replace(limpo.begin(), limpo.end(), '\r', ' ');
        if (o_.repetidas_s > 0)
        {
            const std::string chave = modulo + '\n' + limpo;
            auto i = repetidas_.find(chave);
            if (i != repetidas_.end() && agora - i->second.desde < o_.repetidas_s * 1000LL)
            {
                ++i->second.vezes;
                return;
            }
            if (i != repetidas_.end())
            {
                if (i->second.vezes) por(n, modulo, limpo + " (mais " + std::to_string(i->second.vezes) + " vezes)", agora);
                i->second.desde = agora, i->second.vezes = 0;
            }
            else if (repetidas_.size() < 1000) repetidas_[chave] = {modulo, limpo, n, agora, 0};
        }
        por(n, modulo, limpo, agora);
    }

    void Registro::tique(int64_t agora)
    {
        std::lock_guard t(m_);
        for (auto i = repetidas_.begin(); i != repetidas_.end();)
        {
            const Repetida& r = i->second;
            if (agora - r.desde < o_.repetidas_s * 1000LL) { ++i; continue; }
            if (r.vezes) por(r.nivel, r.modulo, r.texto + " (mais " + std::to_string(r.vezes) + (r.vezes > 1 ? " vezes)" : " vez)"), agora);
            i = repetidas_.erase(i);
        }
    }

    void Registro::por(Nivel n, const std::string& modulo, const std::string& texto, int64_t agora)
    {
        if (tela_) tela_(n, modulo == "core" ? texto : modulo + ": " + texto);
        Json j{{"quando", agora}, {"nivel", nome_do(n)}, {"modulo", modulo}, {"texto", texto}};
        if (!o_.pasta.empty())
        {
            std::string l = o_.json ? texto_json(j) : hora_de(agora) + " " + (n == Nivel::erro ? "ERRO    " : n == Nivel::aviso ? "AVISO   " : n == Nivel::info ? "info    " : "detalhe ") + texto;
            enfileirar(o_.pasta + "/" + modulo + "-" + dia_de(agora) + (o_.json ? ".jsonl" : ".log"), std::move(l));
        }
        memoria_.push_back(std::move(j));
        while (memoria_.size() > static_cast<size_t>(o_.memoria)) memoria_.pop_front();
    }

    bool Registro::registrar(const std::string& tipo, const std::string& modulo, Json dados, int64_t agora)
    {
        if (!nome_certo(tipo)) return false;
        std::lock_guard t(m_);
        if (o_.pasta.empty() || !o_.registros) return true;
        const std::string dia = dia_de(agora);
        const Json j{{"quando", agora}, {"hora", dia + " " + hora_de(agora).substr(0, 8)}, {"modulo", modulo}, {"dados", esconder(std::move(dados))}};
        enfileirar(o_.pasta + "/registros/" + tipo + "-" + dia + ".jsonl", texto_json(j));
        return true;
    }

    void Registro::enfileirar(std::string arquivo, std::string texto)
    {
        if (fila_.size() >= 20000) { ++perdidas_; return; } // disco parado: perde log, não a memória do servidor
        fila_.push_back({std::move(arquivo), std::move(texto)});
        tem_.notify_one();
    }

    void Registro::gravar()
    {
        limpar();
        std::string dia = dia_de(std::time(nullptr) * 1000LL);
        for (;;)
        {
            std::deque<Escrita> lote;
            {
                std::unique_lock t(m_);
                gravando_ = false;
                vazia_.notify_all();
                tem_.wait(t, [&] { return fim_ || !fila_.empty(); });
                if (fila_.empty()) return;
                lote.swap(fila_);
                gravando_ = true;
                if (perdidas_)
                {
                    lote.push_back({lote.back().arquivo, "(" + std::to_string(perdidas_) + " linhas perdidas: o disco não acompanhou)"});
                    perdidas_ = 0;
                }
            }
            std::map<std::string, std::string> por_arquivo; // junta: um arquivo, uma gravação
            for (auto& e : lote) por_arquivo[e.arquivo] += e.texto + "\n";
            const uintmax_t teto = static_cast<uintmax_t>(o_.max_mb) * 1024 * 1024;
            for (const auto& [arquivo, texto] : por_arquivo)
            {
                std::error_code e;
                const auto tem = fs::file_size(arquivo, e);
                if (!e && tem >= teto) continue;
                std::ofstream f(arquivo, std::ios::app | std::ios::binary);
                f << texto;
                if (!e && tem + texto.size() >= teto) f << "(limite de log.max_mb: o resto de hoje não foi gravado)\n";
            }
            if (const std::string hoje = dia_de(std::time(nullptr) * 1000LL); hoje != dia) dia = hoje, limpar();
        }
    }

    // Só apaga arquivo com o nome que nós damos: <nome>-AAAA-MM-DD.log ou .jsonl
    void Registro::limpar() const
    {
        const std::string limite = dia_de((std::time(nullptr) - o_.dias * 86400LL) * 1000);
        for (const char* p : {"", "/registros"})
        {
            std::error_code e;
            for (const auto& a : fs::directory_iterator(o_.pasta + p, e))
            {
                const std::string ext = a.path().extension().string(), nome = a.path().stem().string();
                if ((ext != ".log" && ext != ".jsonl") || nome.size() < 12 || nome[nome.size() - 11] != '-') continue;
                const std::string dia = nome.substr(nome.size() - 10);
                std::error_code x;
                if (dia_certo(dia) && dia < limite && a.is_regular_file(x) && !a.is_symlink(x)) fs::remove(a.path(), x);
            }
        }
    }

    Json Registro::ultimas(const std::string& modulo, Nivel ate, size_t quantas) const
    {
        std::lock_guard t(m_);
        std::vector<const Json*> achadas;
        for (auto i = memoria_.rbegin(); i != memoria_.rend() && achadas.size() < quantas; ++i)
        {
            Nivel n = Nivel::info;
            nivel_de((*i)["nivel"], n);
            if (n <= ate && (modulo.empty() || (*i)["modulo"] == modulo)) achadas.push_back(&*i);
        }
        Json r = Json::array();
        for (auto i = achadas.rbegin(); i != achadas.rend(); ++i) r.push_back(**i);
        return r;
    }

    Json Registro::ler(const std::string& tipo, const std::string& dia, size_t quantos, int64_t agora) const
    {
        Json r = Json::array();
        if (!nome_certo(tipo) || (!dia.empty() && !dia_certo(dia)) || o_.pasta.empty()) return r;
        std::ifstream f(o_.pasta + "/registros/" + tipo + "-" + (dia.empty() ? dia_de(agora) : dia) + ".jsonl", std::ios::binary | std::ios::ate);
        if (!f) return r;
        const std::streamoff fim_max = std::streamoff{o_.ler_max_kb} * 1024;
        const std::streamoff tem = f.tellg(), de = std::max<std::streamoff>(0, tem - fim_max);
        f.seekg(de);
        std::string l;
        if (de) std::getline(f, l); // começou no meio de uma linha
        std::deque<std::string> ultimas;
        while (std::getline(f, l))
        {
            ultimas.push_back(l);
            if (ultimas.size() > quantos) ultimas.pop_front();
        }
        for (const auto& x : ultimas)
            if (Json j = Json::parse(x, nullptr, false); j.is_object()) r.push_back(std::move(j));
        return r;
    }

    void Registro::esvaziar()
    {
        std::unique_lock t(m_);
        if (t_.joinable()) vazia_.wait(t, [&] { return fila_.empty() && !gravando_; });
    }

    void Registro::encerrar()
    {
        {
            std::lock_guard t(m_);
            fim_ = true;
            tem_.notify_all();
        }
        if (t_.joinable()) t_.join();
    }
}
