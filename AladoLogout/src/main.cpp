// AladoLogout: quem sai do jogo em combate deixa o corpo no mundo por um tempo. As contas estão em regras.cpp, sem o jogo.
// O que lê e muda o jogo está em jogo.cpp. Quem conta o combate é o alado-pvp: aqui só se pergunta.
#include <algorithm>
#include <chrono>
#include <fstream>
#include <functional>
#include <sstream>

#include <alado/alado.hpp>

#include "../include/alado_pvp.h"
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

    // Os mesmos do config.json
    const std::map<std::string, std::string> TEXTOS = {
        {"corpo", "Se sair do jogo em combate, o seu corpo fica no mundo por {tempo}."},
        {"corpo_sem_prazo", "Se sair do jogo, o seu corpo fica no mundo até você voltar."},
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

struct Avisos { bool ativo = true, corpo = true; std::string anuncio = "nao"; };

struct Logout : alado::Modulo
{
    Regras r;
    Avisos av;
    std::map<std::string, std::string> textos = TEXTOS;
    bool parado = false; // o jogo mudou: nenhum corpo é deixado
    const AladoPvp* pvp = nullptr; // nulo = o que está instalado não serve
    bool contavam = false;         // na última olhada, a parte "combate" do alado-pvp estava ligada
    std::string comando = "combate", comando_recarregar = "logoutrecarregar";
    struct Conhecido { std::string nome; double visto = 0; };
    std::map<std::string, Conhecido> nomes; // o nome muda durante o jogo: vale por pouco tempo
    int volta = 0;

    void iniciar() override
    {
        ler_opcoes(config);
        achar_pvp();
        acoes_e_comandos();
        ligar_no_jogo();
        contavam = contam();
        if (r.o.ativo && !contavam) aviso(falta_ligar());
        const auto uid = [](const Json& d) { return d.value("uid", ""); };
        ouvir("jogador.entrou", [this, uid](const std::string&, const Json& d) { nomear(uid(d), d.value("nome", "")), r.entrou(uid(d), relogio()), conhecer(uid(d)), contar(); });
        ouvir("jogador.pronto", [this, uid](const std::string&, const Json& d) { conhecer(uid(d)); });
        ouvir("jogador.saiu", [this, uid](const std::string&, const Json& d) {
            if (parado) return;
            nomear(uid(d), d.value("nome", ""));
            r.saiu(uid(d), nomes[uid(d)].nome, relogio()), contar();
            nomes.erase(uid(d));
        });
        a_cada(1000, [this] { passo(); });
        info(resumo());
    }

    std::string resumo() const
    {
        if (!r.o.ativo) return "desligado no config.json";
        const std::string t = r.o.corpo ? "quem sai em combate deixa o corpo por " + tempo_certo(r.o.corpo_s) : "quem sai em combate não deixa corpo";
        return contam() ? t : "parado até o combate do alado-pvp ser ligado. Depois, " + t;
    }

    // --- O alado-pvp: quem diz quem está em combate -----------------------------------------------------------------------------

    void achar_pvp()
    {
        pvp = servico<AladoPvp>("pvp", ALADO_PVP_VERSAO);
        if (!ALADO_PVP_TEM(pvp, ouvir_combate)) return void(pvp = nullptr);
        r.combate = [this](const std::string& uid) -> int64_t { return contam() ? pvp->em_combate(uid.c_str()) : 0; };
        pvp->ouvir_combate([](const char* uid, int32_t segundos, void* meu) {
            try { static_cast<Logout*>(meu)->mudou_o_combate(uid, segundos); } catch (...) {}
        }, this);
    }
    bool contam() const { return pvp && pvp->parte_ligada(ALADO_PVP_PARTE_COMBATE) == 1; }
    std::string falta_ligar() const
    {
        return (pvp ? "a parte \"combate\" do alado-pvp está desligada. Em AladoPvp/config.json ponha \"ativo\": true e \"combate\": { \"ativo\": true }, e digite !pvprecarregar"
                    : std::string("o alado-pvp instalado é mais velho que o 1.1.0: atualize-o")) + ". Até lá, ninguém deixa o corpo ao sair";
    }
    void mudou_o_combate(const std::string& uid, int32_t segundos) // no próprio golpe
    {
        if (parado || !r.o.ativo) return;
        r.mudou_o_combate(relogio());
        if (segundos <= 0 || !r.no_servidor(uid)) return;
        conhecer(uid); // se ele sair neste segundo, já sei qual é o corpo
        if (r.e_do_servidor()) avisar(uid, av.corpo, dizer("corpo_sem_prazo"));
        else if (r.o.corpo) avisar(uid, av.corpo, dizer("corpo", {{"tempo", tempo_certo(r.o.corpo_s)}}));
    }
    // O que era daqui na 1.0.0 e foi para o alado-pvp: diz como se escreve lá, com os valores desta pessoa
    static std::vector<std::string> do_pvp(const Json& c)
    {
        std::vector<std::string> l, velhas;
        const auto tem = [](const Json& j, const char* k) { return j.is_object() && j.contains(k); };
        if (tem(c, "tempo_de_combate")) velhas.push_back("\"tempo_de_combate\"");
        if (tem(c, "selvagens")) velhas.push_back("\"selvagens\"");
        if (!velhas.empty())
        {
            int64_t s = 0;
            std::string t = "60s";
            if (const Json v = c.value("tempo_de_combate", Json()); v.is_string() && ler_tempo(v, s)) t = v;
            l.push_back("config.json: " + juntar(velhas, " e ") + (velhas.size() > 1 ? " agora são" : " agora é") + " do alado-pvp. Em AladoPvp/config.json escreva \"combate\": { \"ativo\": true, \"tempo\": \"" + t + "\", \"selvagens\": " +
                        (c.value("selvagens", Json()) == Json(true) ? "true" : "false") + " } e digite !pvprecarregar. Pode apagar daqui");
        }
        velhas.clear();
        for (const auto& [g, k] : {std::pair{"avisos", "entrou"}, {"avisos", "acabou"}, {"textos", "entrou"}, {"textos", "entrou_sem_corpo"}, {"textos", "acabou"}})
            if (tem(c, g) && tem(c[g], k)) velhas.push_back("\"" + std::string(g) + "." + k + "\"");
        if (!velhas.empty())
            l.push_back("config.json: o aviso de entrar e sair de combate agora é do alado-pvp: lá são \"avisos.combate\", \"textos.combate\" e \"textos.combate_acabou\". Pode apagar daqui " + juntar(velhas, ", "));
        return l;
    }

    // --- O config.json -------------------------------------------------------------------------------------------------------

    std::vector<std::string> ler_opcoes(const Json& c) // devolve o que há de errado, para mostrar a quem recarregou
    {
        Opcoes o;
        av = {}, textos = TEXTOS;
        std::vector<std::string> ruim = do_pvp(c);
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
        const Um foi = [](const std::string&, const Json&) {}; // do_pvp já disse
        std::map<std::string, Um> dos_textos = {{"entrou", foi}, {"entrou_sem_corpo", foi}, {"acabou", foi}};
        for (const auto& t : TEXTOS) dos_textos[t.first] = [&, n = t.first](const std::string& k, const Json& v) { v.is_string() ? void(textos[n] = v) : errado(k, "é um texto entre aspas"); };
        const std::map<std::string, Um> do_corpo = {
            {"ativo", liga(o.corpo)},
            {"tempo", [&](const std::string& k, const Json& v) { duracao(k, v, o.corpo_s, 5, 3600); }},
        };
        const std::map<std::string, Um> dos_avisos = {
            {"ativo", liga(av.ativo)}, {"corpo", liga(av.corpo)}, {"entrou", foi}, {"acabou", foi},
            {"anuncio", [&](const std::string& k, const Json& v) { um_de(k, v, av.anuncio, {"nao", "chat", "tela"}); }},
        };
        const auto nome_de_comando = [&](std::string& onde) -> Um {
            return [&, onde = &onde](const std::string& k, const Json& v) {
                if (v.is_string() && v.get<std::string>().find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") == std::string::npos) *onde = v;
                else errado(k, "é o nome do comando sem o !, só com letras minúsculas e números; \"\" = não criar");
            };
        };
        comando = "combate", comando_recarregar = "logoutrecarregar";
        const std::map<std::string, Um> dos_comandos = {{"combate", nome_de_comando(comando)}, {"recarregar", nome_de_comando(comando_recarregar)}};
        grupo("", c, {
            {"ativo", liga(o.ativo)},
            {"tempo_de_combate", foi},
            {"selvagens", foi},
            {"corpo", [&](const std::string& k, const Json& v) { grupo(k, v, do_corpo); }},
            {"avisos", [&](const std::string& k, const Json& v) { grupo(k, v, dos_avisos); }},
            {"comandos", [&](const std::string& k, const Json& v) { grupo(k, v, dos_comandos); }},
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
        std::vector<std::string> ruim = ler_opcoes(c);
        if (!parado) r.mudaram(relogio());
        contavam = contam();
        if (r.o.ativo && !contavam) ruim.insert(ruim.begin(), falta_ligar()), aviso(falta_ligar());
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
        acao("logout.combate", R"({"descricao":"quem está no servidor e em combate agora, pelo alado-pvp, e quanto falta","leitura":true})", [this](const Json&) {
            Json l = Json::array();
            for (const auto& [uid, f] : r.lutando()) l.push_back({{"uid", uid}, {"nome", nome_de(uid)}, {"falta_s", f}});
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

        if (!comando.empty()) criar({{"nome", comando}, {"ajuda", "quanto falta para o seu combate acabar"}, {"quem", "todos"}, {"acao", "logout.falta"}});
        if (!comando_recarregar.empty()) criar({{"nome", comando_recarregar}, {"ajuda", "lê o config.json do AladoLogout de novo"}, {"quem", "admin"}, {"acao", "logout.recarregar"}});
    }

    Resposta falta(const std::string& uid) const
    {
        const int64_t f = r.falta(uid);
        const bool prazo = !r.e_do_servidor();
        const char* qual = parado || !r.o.ativo || !contam() ? "desligado" : !f ? "livre" : !prazo ? "falta_sem_prazo" : r.o.corpo ? "falta" : "falta_sem_corpo";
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
                             {"procurei_corpos", r.varreu()}, {"varreduras", r.varreduras}, {"em_combate", r.lutando().size()}, {"corpos", r.corpos().size()},
                             {"combate", !pvp ? "alado-pvp antigo" : contam() ? "do alado-pvp" : "desligado no alado-pvp"}, {"corpos_removidos", r.removidos}});
    }

    // --- O jogo --------------------------------------------------------------------------------------------------------------------

    void ligar_no_jogo()
    {
        const auto falta = jogo::iniciar();
        for (const auto& f : falta) aviso("o jogo não tem " + f);
        if (falta.empty()) return;
        parado = true;
        erro("o jogo mudou: não deixo corpo de ninguém até sair uma versão nova");
    }

    void conhecer(const std::string& uid) const { if (!parado) jogo::conhecer(uid, objeto(uid, ALADO_PLAYERSTATE)); }

    void passo()
    {
        if (parado) return;
        if (const bool sim = contam(); sim != contavam)
        {
            contavam = sim;
            if (r.o.ativo) sim ? info("o combate do alado-pvp foi ligado: " + resumo()) : aviso(falta_ligar());
        }
        if (++volta % 5 == 0)
            for (const auto& x : r.lutando()) conhecer(x.first);
        r.passo(relogio());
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

ALADO_MODULO(Logout, "logout", "2.0.0", "pvp", "comandos")
