#include "puro/usuarios.hpp"

#include <algorithm>
#include <sstream>
#include <fstream>
#include <cstring>
#include <cmath>
#include <sys/stat.h>

#include "puro/cripto.hpp"
#include "puro/opcoes.hpp"

namespace alado
{
    namespace
    {
        constexpr size_t SENHA_MIN = 10, SENHA_MAX = 256;
    }

    bool Usuario::pode(const std::string& o_que) const
    {
        return std::any_of(permissoes.begin(), permissoes.end(), [&](const std::string& p) { return casa(p, o_que); });
    }

    static const char* const RESUMO = "pbkdf2-sha256$";

    std::string proteger_senhas(const std::string& caminho)
    {
        std::string t;
        {
            std::ifstream f(caminho, std::ios::binary);
            if (!f) return {};
            std::stringstream s;
            s << f.rdbuf();
            t = s.str();
        }
        if (Json::parse(t, nullptr, false, true).is_discarded()) return {}; // arquivo quebrado: quem lê a config avisa
        std::string novo;
        size_t copiado = 0;
        bool tem = false, depois_da_chave = false; // depois_da_chave: passou por "senha" e falta o valor
        std::string chave;
        for (size_t i = 0; i < t.size();)
        {
            if (t.compare(i, 2, "//") == 0) { i = std::min(t.find('\n', i), t.size()); continue; }
            if (t.compare(i, 2, "/*") == 0) { i = std::min(t.find("*/", i), t.size() - 2) + 2; continue; }
            if (t[i] == ':') depois_da_chave = chave == "senha";
            if (t[i] != '"')
            {
                if (!std::strchr(" \t\r\n:", t[i])) chave.clear(), depois_da_chave = false;
                ++i;
                continue;
            }
            size_t fim = i + 1;
            while (fim < t.size() && t[fim] != '"') fim += t[fim] == '\\' ? 2 : 1;
            const Json valor = Json::parse(t.substr(i, fim + 1 - i), nullptr, false);
            chave = valor.is_string() ? valor.get<std::string>() : "";
            if (depois_da_chave)
            {
                tem = true;
                if (chave.rfind(RESUMO, 0) != 0 && chave.size() >= SENHA_MIN && chave.size() <= SENHA_MAX)
                {
                    novo += t.substr(copiado, i - copiado) + "\"" + guardar_senha(chave) + "\"";
                    copiado = fim + 1;
                }
                chave.clear(), depois_da_chave = false;
            }
            i = fim + 1;
        }
        if (copiado)
        {
            std::string motivo;
            return gravar(caminho, novo + t.substr(copiado), 0600, motivo) ? "" : motivo;
        }
        if (struct stat s{}; tem && ::stat(caminho.c_str(), &s) == 0 && (s.st_mode & 077)) ::chmod(caminho.c_str(), 0600);
        return {};
    }

    std::vector<std::string> Usuarios::carregar(const Json& lista, const Limites& l)
    {
        std::lock_guard trava(m_);
        l_ = l;
        lista_.clear();
        std::vector<std::string> avisos;
        for (const auto& u : lista)
        {
            Usuario novo;
            if (!u.is_object() || !u.contains("usuario") || !u["usuario"].is_string() || (novo.nome = u["usuario"]).empty())
            {
                avisos.push_back("api.usuarios: há um usuário sem nome");
                continue;
            }
            const auto recusar = [&](const std::string& m) { avisos.push_back("api.usuarios: " + novo.nome + ": " + m + ". Não vai entrar"); };
            if (u.contains("ativo") && !u["ativo"].is_boolean()) { recusar("\"ativo\" é true ou false"); continue; }
            novo.ativo = u.value("ativo", true);
            if (u.contains("permissoes"))
            {
                const Json& p = u["permissoes"];
                if (!p.is_array() || !std::all_of(p.begin(), p.end(), [](const Json& x) { return x.is_string(); })) { recusar("\"permissoes\" é uma lista de textos"); continue; }
                novo.permissoes = p.get<std::vector<std::string>>();
            }
            novo.senha = u.contains("senha") && u["senha"].is_string() ? u["senha"].get<std::string>() : "";
            if (novo.senha.empty()) { recusar("está sem senha"); continue; }
            if (novo.senha.rfind(RESUMO, 0) != 0) // não deu para trocar no arquivo (só leitura?): vale assim mesmo, na memória
            {
                if (novo.senha.size() < SENHA_MIN || novo.senha.size() > SENHA_MAX) { recusar("a senha precisa de 10 a 256 caracteres"); continue; }
                novo.senha = guardar_senha(novo.senha);
            }
            if (novo.permissoes.empty()) avisos.push_back("api.usuarios: " + novo.nome + " não tem nenhuma permissão");
            if (!lista_.emplace(novo.nome, novo).second) avisos.push_back("api.usuarios: " + novo.nome + " aparece duas vezes; vale o primeiro");
        }
        return avisos;
    }

    Resposta Usuarios::entrar(const std::string& nome, const std::string& senha, const std::string& ip, double agora)
    {
        const std::string quem = nome.substr(0, 64) + "|" + ip;
        std::string guardada;
        Usuario u;
        {
            std::lock_guard trava(m_);
            for (auto i = erros_.begin(); i != erros_.end();) i = agora - i->second.ultimo > 3600 && agora > i->second.ate ? erros_.erase(i) : std::next(i);
            if (const auto e = erros_.find(quem); e != erros_.end() && agora < e->second.ate)
            {
                Resposta r = Resposta::falha(429, "login_bloqueado", "senhas erradas demais; tente mais tarde");
                r.corpo["espere_s"] = static_cast<int>(std::ceil(e->second.ate - agora));
                return r;
            }
            if (const auto i = lista_.find(nome); i != lista_.end() && i->second.ativo) u = i->second;
        }
        // Usuário que não existe também gasta o tempo da conta: a demora não conta quem existe
        static const std::string falsa = guardar_senha("usuario que nao existe");
        const bool certa = senha.size() <= SENHA_MAX && conferir_senha(senha, u.nome.empty() ? falsa : u.senha) && !u.nome.empty();

        std::lock_guard trava(m_);
        if (!certa)
        {
            Erros& e = erros_[quem];
            e.ultimo = agora;
            if (++e.quantos >= l_.tentativas) e.quantos = 0, e.ate = agora + l_.bloqueio_s;
            return Resposta::falha(401, "login_invalido", "usuário ou senha errados");
        }
        erros_.erase(quem);
        for (auto i = sessoes_.begin(); i != sessoes_.end();) i = i->second.ate <= agora ? sessoes_.erase(i) : std::next(i);
        if (sessoes_.size() >= static_cast<size_t>(std::max(1, l_.sessoes))) // quem fica sem lugar é a sessão mais perto de vencer
            sessoes_.erase(std::min_element(sessoes_.begin(), sessoes_.end(), [](const auto& a, const auto& b) { return a.second.ate < b.second.ate; }));
        const std::string bytes = sorteio(32), token = hex(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size());
        sessoes_[hex(sha256(token))] = {u.nome, agora + l_.token_s};
        return Resposta::certo({{"token", token}, {"tipo", "Bearer"}, {"validade_s", l_.token_s}, {"permissoes", u.permissoes}});
    }

    std::optional<Usuario> Usuarios::do_token(const std::string& token, double agora)
    {
        if (token.size() != 64) return {};
        std::lock_guard trava(m_);
        const auto s = sessoes_.find(hex(sha256(token)));
        if (s == sessoes_.end()) return {};
        const auto u = lista_.find(s->second.usuario);
        if (agora >= s->second.ate || u == lista_.end() || !u->second.ativo)
        {
            sessoes_.erase(s);
            return {};
        }
        return u->second;
    }

    bool Usuarios::sair(const std::string& token)
    {
        std::lock_guard trava(m_);
        return sessoes_.erase(hex(sha256(token))) > 0;
    }

    bool Usuarios::dentro_do_limite(const std::string& nome, double agora)
    {
        std::lock_guard trava(m_);
        auto& p = pedidos_[nome];
        while (!p.empty() && agora - p.front() >= 60) p.pop_front();
        if (p.size() >= static_cast<size_t>(l_.por_minuto)) return false;
        p.push_back(agora);
        return true;
    }
}
