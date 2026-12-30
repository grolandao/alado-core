// alado.hpp: escreva um módulo em C++ sem mexer no contrato em C.
//
//   #include <alado/alado.hpp>
//   struct Ola : alado::Modulo {
//       void iniciar() override {
//           acao("ola.dizer", R"({"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true}}})",
//                [this](const alado::Json& d) { return chamar("mensagem.avisar", {{"jogador", d["jogador"]}, {"texto", "Olá!"}}); });
//       }
//   };
//   ALADO_MODULO(Ola, "ola", "1.0.0", "", "")
//
// Toda função sua roda dentro de um try/catch aqui, do lado do módulo: um erro vira linha no log e resposta 500, e não
// derruba o servidor. Ponteiro errado continua derrubando: disso ninguém protege.
#pragma once

#include <deque>
#include <functional>
#include <string>
#include <utility>

#include <nlohmann/json.hpp>

#include "alado.h"

namespace alado
{
    using Json = nlohmann::json;

    struct Resposta
    {
        int codigo = 200;
        Json corpo = Json::object();
        bool ok() const { return codigo >= 200 && codigo < 300; }
        Json dados() const { return corpo.contains("dados") ? corpo["dados"] : Json(); }
        std::string erro() const { return corpo.value("erro", ""); }
    };
    inline Resposta certo(Json dados = Json::object()) { return {200, {{"dados", std::move(dados)}}}; }
    inline Resposta falha(int codigo, const std::string& erro, const std::string& mensagem) { return {codigo, {{"erro", erro}, {"mensagem", mensagem}}}; }

    // Uma chamada de função do jogo, dentro de um gancho
    class Chamada
    {
      public:
        Chamada(const AladoApi* a, AladoChamada* c) : a_(a), c_(c) {}
        void cancelar() { c_->cancelada = 1; }
        void* objeto() const { return c_->objeto; }
        std::string uid() const // de quem é o objeto da chamada ("" = de ninguém)
        {
            char u[33] = {};
            return a_->uid_de(c_->objeto, u) ? u : "";
        }
        // Ponteiro para o parâmetro; nulo se não existe ou se o tamanho não é o de T
        template <typename T>
        T* parametro(const char* nome) const
        {
            int32_t t = 0;
            void* p = a_->parametro(c_, nome, &t);
            return p && t == static_cast<int32_t>(sizeof(T)) ? static_cast<T*>(p) : nullptr;
        }
        std::string texto(const char* nome) const
        {
            const int32_t n = a_->parametro_texto(c_, nome, nullptr, 0);
            if (n <= 0) return {};
            std::string s(static_cast<size_t>(n) + 1, '\0');
            a_->parametro_texto(c_, nome, &s[0], n + 1);
            s.resize(static_cast<size_t>(n));
            return s;
        }

      private:
        const AladoApi* a_;
        AladoChamada* c_;
    };

    class Modulo
    {
      public:
        virtual ~Modulo() = default;
        virtual void iniciar() = 0;

        int32_t ligar(const AladoApi* a, AladoModulo* eu) // chamado por ALADO_MODULO
        {
            a_ = a, eu_ = eu;
            try
            {
                config = Json::parse(a->config(eu), nullptr, true, true);
                iniciar();
                return 1;
            }
            catch (const std::exception& e) { erro(std::string("não iniciou: ") + e.what()); }
            catch (...) { erro("não iniciou: erro desconhecido"); }
            return 0;
        }

      protected:
        Json config; // o config.json do módulo

        // Log do módulo: logs/<nome>-<dia>.log. detalhe só aparece se config.json pedir ("log.modulos": {"xp": "detalhe"})
        void detalhe(const std::string& t) const { a_->log(eu_, ALADO_DETALHE, t.c_str()); }
        void info(const std::string& t) const { a_->log(eu_, ALADO_INFO, t.c_str()); }
        void aviso(const std::string& t) const { a_->log(eu_, ALADO_AVISO, t.c_str()); }
        void erro(const std::string& t) const { a_->log(eu_, ALADO_ERRO, t.c_str()); }
        // Dado para programa ler depois: registrar("compra", {{"uid", uid}, {"valor", 10}}) -> logs/registros/compra-<dia>.jsonl
        bool registrar(const std::string& tipo, const Json& dados) const { return a_->registrar(eu_, tipo.c_str(), texto(dados).c_str()) == 1; }
        std::string pasta() const { return a_->pasta(eu_); }
        const AladoApi* api() const { return a_; }

        // Cria uma ação. false = o core recusou; o motivo está no log
        bool acao(const std::string& nome, const std::string& definicao, std::function<Resposta(const Json&)> f)
        {
            return a_->acao_criar(eu_, nome.c_str(), definicao.c_str(), &na_acao, guardar(acoes_, std::move(f))) == 1;
        }
        Resposta chamar(const std::string& nome, const Json& dados = Json::object()) const
        {
            Resposta r;
            r.codigo = a_->acao_chamar(eu_, nome.c_str(), texto(dados).c_str(), &receber, &r);
            return r;
        }
        void ouvir(const std::string& evento, std::function<void(const std::string&, const Json&)> f)
        {
            a_->evento_ouvir(eu_, evento.c_str(), &no_evento, guardar(eventos_, std::move(f)));
        }
        void emitir(const std::string& evento, const Json& dados = Json::object()) const { a_->evento_emitir(eu_, evento.c_str(), texto(dados).c_str()); }
        int a_cada(uint32_t ms, std::function<void()> f) { return a_->a_cada(eu_, ms, &no_tempo, guardar(tempos_, std::move(f))); }
        int depois(uint32_t ms, std::function<void()> f) // roda uma vez e se apaga
        {
            auto* v = new Vez{this, std::move(f)};
            const int id = a_->depois(eu_, ms, &uma_vez, v);
            if (!id) delete v;
            return id;
        }
        void parar(int id) const { a_->parar(eu_, id); }
        bool gancho(const std::string& funcao, int fase, std::function<void(Chamada&)> f, int ordem = 0)
        {
            return a_->gancho(eu_, funcao.c_str(), fase, ordem, &no_gancho, guardar(ganchos_, std::move(f))) == 1;
        }
        bool publicar(const std::string& servico, uint32_t versao, const void* tabela) const { return a_->servico_publicar(eu_, servico.c_str(), versao, tabela) == 1; }
        template <typename T>
        const T* servico(const std::string& nome, uint32_t versao) const { return static_cast<const T*>(a_->servico_achar(eu_, nome.c_str(), versao)); }
        void* objeto(const std::string& uid, int qual) const { return a_->objeto_do_jogador(uid.c_str(), qual); }

      private:
        template <typename F>
        struct Guardada { Modulo* m; F f; };
        using Vez = Guardada<std::function<void()>>;

        static std::string texto(const Json& j) { return j.dump(-1, ' ', false, Json::error_handler_t::replace); }
        template <typename F>
        void* guardar(std::deque<Guardada<F>>& onde, F f) // deque: o endereço não muda quando cresce
        {
            onde.push_back({this, std::move(f)});
            return &onde.back();
        }
        template <typename F>
        void seguro(const char* onde, F f) const noexcept
        {
            try { f(); }
            catch (const std::exception& e) { a_->log(eu_, ALADO_ERRO, (std::string(onde) + ": " + e.what()).c_str()); }
            catch (...) { a_->log(eu_, ALADO_ERRO, onde); }
        }
        static void receber(void* para, int32_t, const char* json) noexcept
        {
            Json j = Json::parse(json, nullptr, false);
            static_cast<Resposta*>(para)->corpo = j.is_object() ? std::move(j) : Json::object();
        }
        static void na_acao(const char* dados, const char*, AladoDevolver devolver, void* para, void* meu) noexcept
        {
            auto* g = static_cast<Guardada<std::function<Resposta(const Json&)>>*>(meu);
            Resposta r = {500, {}};
            std::string t = R"({"erro":"erro_interno","mensagem":"o módulo falhou; veja o log do servidor"})";
            g->m->seguro("ação", [&] { Resposta x = g->f(Json::parse(dados)); t = texto(x.corpo); r.codigo = x.codigo; });
            devolver(para, r.codigo, t.c_str());
        }
        static void no_evento(const char* nome, const char* dados, void* meu) noexcept
        {
            auto* g = static_cast<Guardada<std::function<void(const std::string&, const Json&)>>*>(meu);
            g->m->seguro("evento", [&] { g->f(nome, Json::parse(dados)); });
        }
        static void no_tempo(void* meu) noexcept
        {
            auto* g = static_cast<Vez*>(meu);
            g->m->seguro("relógio", [&] { g->f(); });
        }
        static void uma_vez(void* meu) noexcept
        {
            no_tempo(meu);
            delete static_cast<Vez*>(meu);
        }
        static void no_gancho(AladoChamada* c, void* meu) noexcept
        {
            auto* g = static_cast<Guardada<std::function<void(Chamada&)>>*>(meu);
            g->m->seguro("gancho", [&] { Chamada x(g->m->a_, c); g->f(x); });
        }

        const AladoApi* a_ = nullptr;
        AladoModulo* eu_ = nullptr;
        std::deque<Guardada<std::function<Resposta(const Json&)>>> acoes_;
        std::deque<Guardada<std::function<void(const std::string&, const Json&)>>> eventos_;
        std::deque<Vez> tempos_;
        std::deque<Guardada<std::function<void(Chamada&)>>> ganchos_;
    };
}

// No fim do .cpp do módulo: classe, nome, versão, de quem precisa, de quem usa se tiver
#define ALADO_MODULO(Classe, nome_, versao_, precisa_, usa_)                                                     \
    extern "C" ALADO_EXPORTAR const AladoFicha* alado_modulo_ficha(void)                                         \
    {                                                                                                            \
        static const AladoFicha f = {ALADO_CONTRATO, nome_, versao_, precisa_, usa_};                            \
        return &f;                                                                                               \
    }                                                                                                            \
    extern "C" ALADO_EXPORTAR int32_t alado_modulo_iniciar(const AladoApi* api, AladoModulo* eu)                 \
    {                                                                                                            \
        static Classe* m = new Classe();                                                                         \
        return m->ligar(api, eu);                                                                                \
    }
