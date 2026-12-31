// AladoLogout: quem sai do jogo em combate deixa o corpo no mundo por um tempo. As contas estão em regras.cpp, sem o jogo.
// O que lê e muda o jogo está em jogo.cpp.
#include <algorithm>
#include <chrono>
#include <fstream>
#include <functional>
#include <sstream>
#include <utility>

#include <alado/alado.hpp>

#include "jogo.hpp"
#include "regras.hpp"
#include "texto.hpp"

using alado::Json;
using alado::Resposta;
using namespace logout;

namespace
{
    constexpr size_t PAGINA = 900;
    constexpr double NOME_S = 30;
    const char* const GOLPE = "/Script/Pal.PalPlayerController:DamageReactionComponent_ProcessDamage_ToServer_";

    // Os mesmos do config.json
    const std::map<std::string, std::string> TEXTOS = {
        {"entrou", "Você está em combate. Se sair agora, o seu corpo fica no jogo."},
        {"entrou_sem_corpo", "Você está em combate."},
        {"acabou", "O seu combate acabou."},
        {"anuncio", "{nome} saiu do jogo em combate. O corpo fica por {tempo}."},
        {"anuncio_sem_prazo", "{nome} saiu do jogo em combate. O corpo ficou no lugar."},
        {"falta", "Faltam {tempo} para o seu combate acabar. Se sair antes, o corpo fica por {corpo}."},
        {"falta_sem_prazo", "Faltam {tempo} para o seu combate acabar. Se sair antes, o corpo fica até você voltar."},
        {"falta_sem_corpo", "Faltam {tempo} para o seu combate acabar."},
        {"livre", "Você não está em combate."},
        {"desligado", "A marca de combate está desligada neste servidor."},
    };

    double relogio() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
    bool ler_arquivo(const std::string& p, std::string& s)
    {
        std::ifstream f(p, std::ios::binary);
        std::ostringstream o;
        o << f.rdbuf();
        s = o.str();
        return static_cast<bool>(f);
    }
    std::string cortar(std::string s, size_t n)
    {
        if (s.size() <= n) return s;
        while (n && (static_cast<unsigned char>(s[n]) & 0xC0) == 0x80) --n;
        return s.substr(0, n) + "...";
    }
    const char* estado(const Regras::Resto& r) { return r.morreu ? "morto" : r.caiu ? "caido" : "vivo"; }
}

struct Avisos { bool ativo = true, entrou = true, acabou = true; std::string anuncio = "nao"; };

struct Logout : alado::Modulo
{
    Regras r;
    Avisos av;
    std::map<std::string, std::string> textos = TEXTOS;
    bool parado = false; // o jogo mudou: nada é marcado
    jogo::Golpe golpe;
    bool ha_golpe = false;
    struct Conhecido { std::string nome; double visto = 0; };
    std::map<std::string, Conhecido> nomes; // o nome muda durante o jogo: vale por pouco tempo
    int volta = 0;

    void iniciar() override
    {
        ler_opcoes(config);
        acoes_e_comandos();
        ligar_no_jogo();
        const auto uid = [](const Json& d) { return d.value("uid", ""); };
        ouvir("jogador.entrou", [this, uid](const std::string&, const Json& d) { nomear(uid(d), d.value("nome", "")), r.entrou(uid(d), relogio()), conhecer(uid(d)), contar(); });
        ouvir("jogador.pronto", [this, uid](const std::string&, const Json& d) { conhecer(uid(d)); });
        ouvir("jogador.saiu", [this, uid](const std::string&, const Json& d) {
            if (parado) return;
            nomear(uid(d), d.value("nome", ""));
            r.saiu(uid(d), nomes[uid(d)].nome, relogio()), contar();
            nomes.erase(uid(d));
        });
        ouvir("jogador.morreu", [this, uid](const std::string&, const Json& d) { r.morreu(uid(d)); });
        a_cada(1000, [this] { passo(); });
        info(resumo());
    }

    std::string resumo() const
    {
        if (!r.o.ativo) return "desligado no config.json";
        return "combate de " + tempo_certo(r.o.combate_s) + (r.o.selvagens ? ", também contra bichos" : "") + (r.o.corpo ? "; quem sai em combate deixa o corpo por " + tempo_certo(r.o.corpo_s) : "; sem corpo");
    }

    // --- O config.json -------------------------------------------------------------------------------------------------------

    std::vector<std::string> ler_opcoes(const Json& c) // devolve o que há de errado, para mostrar a quem recarregou
    {
        Opcoes o;
        av = {}, textos = TEXTOS;
        std::vector<std::string> ruim;
        const auto errado = [&](const std::string& k, const std::string& t) { ruim.push_back("config.json: \"" + k + "\" " + t + "; fiquei com o de fábrica"); };
        const auto sim_nao = [&](const std::string& k, const Json& v, bool& onde) { v.is_boolean() ? void(onde = v) : errado(k, "é true ou false, sem aspas"); };
        const auto um_de = [&](const std::string& k, const Json& v, std::string& onde, const std::vector<std::string>& opcoes) {
            if (v.is_string() && std::find(opcoes.begin(), opcoes.end(), v.get<std::string>()) != opcoes.end()) return void(onde = v);
            errado(k, "aceita \"" + juntar(opcoes, "\", \"") + "\"");
        };
        const auto duracao = [&](const std::string& k, const Json& v, int64_t& onde, int64_t de, int64_t ate) {
            int64_t s = 0;
            if (v.is_string() && ler_tempo(v, s))
                return s < de || s > ate ? errado(k, "vai de \"" + tempo_certo(de) + "\" a \"" + tempo_certo(ate) + "\"") : void(onde = s);
            const std::string certo = v.is_string() ? tempo_certo(v.get<std::string>()) : "";
            errado(k, certo.empty() ? "é um tempo entre aspas, com o número colado na unidade: \"60s\", \"5min\"" : "se escreve \"" + certo + "\"");
        };
        using Um = std::function<void(const std::string&, const Json&)>;
        const auto grupo = [&](const std::string& antes, const Json& v, const std::map<std::string, Um>& chaves) {
            if (!v.is_object()) return errado(antes, "fica entre { e }");
            std::vector<std::string> nomes_certos;
            for (const auto& [n, f] : chaves) nomes_certos.push_back(n);
            for (const auto& [n, x] : v.items())
            {
                const std::string k = antes.empty() ? n : antes + "." + n;
                if (const auto i = chaves.find(n); i != chaves.end()) { i->second(k, x); continue; }
                const std::string quase = parecido(n, nomes_certos);
                ruim.push_back("config.json: não conheço \"" + k + "\"" + (quase.empty() ? "" : "; seria \"" + quase + "\"?") + " Ignorei");
            }
        };
        const auto liga = [&](bool& onde) -> Um { return [&, onde = &onde](const std::string& k, const Json& v) { sim_nao(k, v, *onde); }; };
        std::map<std::string, Um> dos_textos;
        for (const auto& t : TEXTOS) dos_textos[t.first] = [&, n = t.first](const std::string& k, const Json& v) { v.is_string() ? void(textos[n] = v) : errado(k, "é um texto entre aspas"); };
        const std::map<std::string, Um> do_corpo = {
            {"ativo", liga(o.corpo)},
            {"tempo", [&](const std::string& k, const Json& v) { duracao(k, v, o.corpo_s, 5, 3600); }},
        };
        const std::map<std::string, Um> dos_avisos = {
            {"ativo", liga(av.ativo)}, {"entrou", liga(av.entrou)}, {"acabou", liga(av.acabou)},
            {"anuncio", [&](const std::string& k, const Json& v) { um_de(k, v, av.anuncio, {"nao", "chat", "tela"}); }},
        };
        grupo("", c, {
            {"ativo", liga(o.ativo)},
            {"tempo_de_combate", [&](const std::string& k, const Json& v) { duracao(k, v, o.combate_s, 5, 3600); }},
            {"selvagens", liga(o.selvagens)},
            {"corpo", [&](const std::string& k, const Json& v) { grupo(k, v, do_corpo); }},
            {"avisos", [&](const std::string& k, const Json& v) { grupo(k, v, dos_avisos); }},
            {"textos", [&](const std::string& k, const Json& v) { grupo(k, v, dos_textos); }},
        });
        r.o = o;
        for (const auto& t : ruim) aviso(t);
        return ruim;
    }

    Resposta recarregar(const std::string& uid)
    {
        std::string conteudo;
        Json c;
        std::string e = ler_arquivo(pasta() + "/config.json", conteudo) ? ler_json(conteudo, c) : "não consegui ler";
        if (e.empty() && !Json::accept(conteudo, true)) e = "há uma vírgula sobrando antes de uma chave que fecha"; // o core não aceita: no próximo reinício o módulo não ligaria
        if (!e.empty())
        {
            aviso("config.json: " + e);
            return alado::falha(422, "config_invalido", "config.json: " + e + ". Nada mudou");
        }
        const std::vector<std::string> ruim = ler_opcoes(c);
        if (!parado) r.mudaram(relogio());
        if (!ruim.empty() && !uid.empty())
            chamar("mensagem.janela", {{"jogador", uid}, {"titulo", "AladoLogout"}, {"texto", cortar("Confira:\n\n- " + juntar(ruim, "\n- "), PAGINA)}});
        info("recarregado: " + resumo());
        return alado::certo({{"problemas", ruim}, {"mensagem", "Recarregado: " + resumo() + "."}});
    }

    // --- Ações e comandos ------------------------------------------------------------------------------------------------------

    void criar(const Json& c) const
    {
        const Resposta x = chamar("comandos.criar", c);
        if (!x.ok() && x.codigo != 404) aviso("sem o comando " + c["nome"].get<std::string>() + ": " + x.corpo.value("mensagem", x.erro()));
    }

    void acoes_e_comandos()
    {
        acao("logout.falta", R"({"descricao":"diz ao jogador quanto falta para o combate dele acabar","api":false,"leitura":true,"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true}}})",
             [this](const Json& d) { return falta(d["jogador"]); });
        acao("logout.combate", R"({"descricao":"quem está em combate agora e quanto falta","leitura":true})", [this](const Json&) {
            Json l = Json::array();
            for (const auto& [uid, ate] : r.combate())
                if (const int64_t f = r.falta(uid, relogio())) l.push_back({{"uid", uid}, {"nome", nome_de(uid)}, {"falta_s", f}});
            return alado::certo(l);
        });
        acao("logout.corpos", R"({"descricao":"os corpos de quem saiu em combate","leitura":true})", [this](const Json&) {
            Json l = Json::array();
            for (const auto& [uid, x] : r.corpos())
                l.push_back({{"uid", uid}, {"nome", x.nome}, {"estado", estado(x)}, {"saiu_ha_s", static_cast<int64_t>(relogio() - x.desde)}, {"falta_s", x.sem_prazo ? Json() : Json(std::max<int64_t>(0, static_cast<int64_t>(x.ate - relogio())))}});
            return alado::certo(l);
        });
        acao("logout.recarregar", R"({"descricao":"lê o config.json de novo, sem reiniciar","parametros":{"jogador":{"tipo":"jogador"}}})", [this](const Json& d) { return recarregar(d.value("jogador", "")); });
        acao("logout.diagnostico", R"({"descricao":"o que o módulo achou no jogo e quanto já trabalhou","leitura":true})", [this](const Json&) { return diagnostico(); });

        criar({{"nome", "combate"}, {"ajuda", "quanto falta para o seu combate acabar"}, {"quem", "todos"}, {"acao", "logout.falta"}});
        criar({{"nome", "logoutrecarregar"}, {"ajuda", "lê o config.json do AladoLogout de novo"}, {"quem", "admin"}, {"acao", "logout.recarregar"}});
    }

    Resposta falta(const std::string& uid) const
    {
        const int64_t f = r.falta(uid, relogio());
        const bool prazo = !r.e_do_servidor();
        const char* qual = parado || !r.o.ativo ? "desligado" : !f ? "livre" : !prazo ? "falta_sem_prazo" : r.o.corpo ? "falta" : "falta_sem_corpo";
        return alado::certo({{"em_combate", f > 0}, {"falta_s", f}, {"mensagem", dizer(qual, {{"tempo", tempo_certo(f)}, {"corpo", tempo_certo(r.o.corpo_s)}})}});
    }

    Resposta diagnostico()
    {
        const int v = parado ? -1 : jogo::opcao();
        bool troca = false;
        if (v >= 0) // escreve o contrário e devolve, sem ninguém no meio
        {
            troca = jogo::por_opcao(!v) && jogo::opcao() == !v;
            troca = jogo::por_opcao(v) && jogo::opcao() == v && troca;
        }
        return alado::certo({{"jogo_reconhecido", !parado}, {"opcao", {{"valor", v < 0 ? Json() : Json(v == 1)}, {"do_servidor", r.servidor() < 0 ? Json() : Json(r.servidor() == 1)}, {"ligada_pelo_modulo", r.ligada()}, {"troca_e_devolve", troca}}},
                             {"procurei_corpos", r.varreu()}, {"varreduras", r.varreduras}, {"em_combate", r.combate().size()}, {"corpos", r.corpos().size()},
                             {"golpes", r.golpes}, {"golpes_sem_dono", r.sem_dono}, {"corpos_removidos", r.removidos}});
    }

    // --- O jogo --------------------------------------------------------------------------------------------------------------------

    void ligar_no_jogo()
    {
        const auto falta = jogo::iniciar();
        for (const auto& f : falta) aviso("o jogo não tem " + f);
        const auto ponteiro = [](alado::Chamada& c, const char* n) { void** p = c.parametro<void*>(n); return p ? *p : nullptr; };
        // A última ordem de VALOR lê quem bateu em quem, com os dois ainda de pé. DEPOIS só roda se nenhum módulo barrou o golpe
        const auto golpes = [this](const char* qual, std::function<jogo::Golpe(alado::Chamada&)> ler) {
            const std::string f = std::string(GOLPE) + qual;
            const bool a = gancho(f, ALADO_VALOR, [this, ler](alado::Chamada& c) { ha_golpe = false; if (r.o.ativo && !parado) golpe = ler(c), ha_golpe = true; }, 1000000);
            const bool b = gancho(f, ALADO_DEPOIS, [this](alado::Chamada&) { if (std::exchange(ha_golpe, false)) r.golpe(golpe, relogio()), contar(); });
            return a && b;
        };
        bool certo = falta.empty();
        if (certo)
        {
            certo = golpes("ToEnemyPlayer", [ponteiro](alado::Chamada& c) { return jogo::em_inimigo(c.objeto(), ponteiro(c, "Defender")); }) && certo;
            certo = golpes("ToNPC", [ponteiro](alado::Chamada& c) { return jogo::em_pal(c.objeto(), ponteiro(c, "Defender")); }) && certo;
            certo = golpes("ToSelfPlayer", [](alado::Chamada& c) { return jogo::em_mim(c.objeto(), c.parametro<void*>("DefenderOtomo")); }) && certo;
        }
        if (certo) return;
        parado = true;
        erro("o jogo mudou: não marco combate nem deixo corpo até sair uma versão nova");
    }

    void conhecer(const std::string& uid) const { if (!parado) jogo::conhecer(uid, objeto(uid, ALADO_PLAYERSTATE)); }

    void passo()
    {
        if (parado) return;
        if (++volta % 5 == 0)
            for (const auto& x : r.combate()) conhecer(x.first);
        std::map<std::string, Corpo> caidos;
        for (const auto& uid : r.caidos()) caidos[uid] = jogo::personagem(objeto(uid, ALADO_CORPO));
        r.passo(relogio(), caidos);
        contar();
    }

    // --- O que os outros ficam sabendo ------------------------------------------------------------------------------------------

    void nomear(const std::string& uid, const std::string& nome) { if (!nome.empty()) nomes[uid] = {nome, relogio()}; }
    std::string nome_de(const std::string& uid)
    {
        Conhecido& c = nomes[uid];
        if (!c.nome.empty() && relogio() - c.visto < NOME_S) return c.nome;
        const Json d = chamar("jogador.ver", {{"jogador", uid}}).dados();
        if (const std::string n = d.is_object() ? d.value("nome", "") : ""; !n.empty()) c.nome = n;
        c.visto = relogio();
        return c.nome;
    }
    std::string dizer(const std::string& qual, const std::map<std::string, std::string>& v = {}) const { return trocar(textos.at(qual), v); }
    void avisar(const std::string& uid, bool quer, const std::string& texto) const
    {
        if (av.ativo && quer && !texto.empty()) chamar("mensagem.avisar", {{"jogador", uid}, {"texto", texto}});
    }

    void contar()
    {
        while (!r.fatos.empty())
        {
            const Fato f = r.fatos.front();
            r.fatos.pop_front();
            const std::string nome = f.nome.empty() && r.no_servidor(f.uid) ? nome_de(f.uid) : f.nome, quem = nome.empty() ? f.uid : nome;
            Json d = {{"uid", f.uid}, {"nome", nome}};
            const auto emite = [&](const char* evento, const std::string& texto) { d["texto"] = texto; emitir(std::string("logout.") + evento, d); };
            const auto anota = [&](const char* evento) { d["evento"] = evento, d.erase("texto"), registrar("logout", d), info(evento + (": " + quem)); };
            switch (f.tipo)
            {
            case Fato::ENTROU:
                d["tempo_s"] = f.tempo;
                emite("entrou_em_combate", quem + " entrou em combate");
                avisar(f.uid, av.entrou, dizer(r.o.corpo || r.e_do_servidor() ? "entrou" : "entrou_sem_corpo"));
                break;
            case Fato::ACABOU:
                d["motivo"] = f.motivo;
                emite("acabou", "O combate de " + quem + " acabou");
                avisar(f.uid, av.acabou, dizer("acabou"));
                break;
            case Fato::SAIU:
            {
                d["corpo"] = f.com_corpo, d["tempo_s"] = f.tempo;
                emite("saiu_em_combate", quem + " saiu do jogo em combate" + (!f.com_corpo ? "" : f.tempo ? ". O corpo fica por " + tempo_certo(f.tempo) : ". O corpo ficou no lugar"));
                anota("saiu_em_combate");
                const std::string t = f.com_corpo ? dizer(f.tempo ? "anuncio" : "anuncio_sem_prazo", {{"nome", quem}, {"tempo", tempo_certo(f.tempo)}}) : "";
                if (av.ativo && av.anuncio != "nao" && !t.empty()) chamar("mensagem.anunciar", {{"texto", t}, {"onde", av.anuncio}});
                break;
            }
            case Fato::VOLTOU:
                d["fora_s"] = f.tempo, d["morreu"] = f.com_corpo;
                emite("voltou", quem + (f.com_corpo ? " voltou: o corpo tinha morrido" : " voltou para o corpo"));
                anota("voltou");
                break;
            case Fato::MORREU:
                d["fora_s"] = f.tempo;
                emite("corpo_morreu", "O corpo de " + quem + ", que saiu do jogo em combate, morreu");
                anota("corpo_morreu");
                break;
            case Fato::REMOVIDO:
                d["motivo"] = f.motivo, d["morreu"] = f.com_corpo;
                emite("corpo_removido", "O corpo de " + quem + " saiu do mundo");
                anota("corpo_removido");
                break;
            }
        }
    }
};

ALADO_MODULO(Logout, "logout", "1.0.0", "", "comandos")
