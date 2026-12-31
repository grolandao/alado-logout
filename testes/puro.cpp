// O combate, a opção do jogo e os corpos, sem o jogo: o relógio é um número que o teste anda.
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

#include "../AladoLogout/src/regras.hpp"
#include "../AladoLogout/src/texto.hpp"
#include "jogo_falso.hpp"

using namespace logout;
static int certas = 0, erradas = 0;
#define CONFERE(x) ((x) ? void(++certas) : void((++erradas, std::cout << "ERRO linha " << __LINE__ << ": " #x "\n")))
template <typename A, typename B>
void igual(const A& a, const B& b, int linha)
{
    if (a == b) ++certas;
    else ++erradas, std::cout << "ERRO linha " << linha << ": veio [" << a << "], era [" << b << "]\n";
}
#define IGUAL(a, b) igual(a, b, __LINE__)

static JogoFalso g;
extern "C" JogoFalso* jogo_falso() { return &g; }

struct Servidor // liga tudo como o main.cpp: quem entra é conhecido, e o mundo anda de segundo em segundo
{
    Regras r;
    double t = 1000;
    explicit Servidor(bool opcao = false, const std::map<std::string, Corpo>& sobras = {})
    {
        g = {};
        g.opcao = opcao, g.corpos = sobras;
        passa(1);
    }
    void passa(int s) { for (; s > 0; --s) ++t, r.passo(t, g.personagens); }
    void entra(const std::string& u) { g.entra(u), r.entrou(u, t), jogo::conhecer(u, nullptr); }
    void sai(const std::string& u, Corpo c = Corpo::VIVO) { g.sai(u, c), r.saiu(u, u, t); }
    void luta(const std::string& a, const std::string& v) { r.golpe({true, false, a, v}, t); }
    std::string ouve() // "ENTROU ana 60"
    {
        static const char* nomes[] = {"ENTROU", "ACABOU", "SAIU", "VOLTOU", "MORREU", "REMOVIDO"};
        std::string s;
        for (const auto& f : r.fatos)
            s += (s.empty() ? "" : "; ") + std::string(nomes[f.tipo]) + " " + f.uid + (f.motivo.empty() ? "" : " " + f.motivo) + (f.tempo ? " " + std::to_string(f.tempo) : "") + (f.com_corpo ? " corpo" : "");
        r.fatos.clear();
        return s;
    }
};
static std::string S(const char* s) { return s; }

static void combate()
{
    Servidor s;
    for (const char* u : {"ana", "bia", "leo"}) s.entra(u);
    IGUAL(s.ouve(), S(""));
    s.luta("ana", "bia");
    IGUAL(s.ouve(), S("ENTROU ana 60; ENTROU bia 60")), CONFERE(g.opcao); // ligada no próprio golpe
    IGUAL(s.r.falta("ana", s.t), 60), IGUAL(s.r.falta("leo", s.t), 0);
    s.passa(40), s.luta("ana", "leo");
    IGUAL(s.ouve(), S("ENTROU leo 60")), IGUAL(s.r.falta("ana", s.t), 60), IGUAL(s.r.falta("bia", s.t), 20);
    s.passa(20);
    IGUAL(s.ouve(), S("ACABOU bia tempo")), CONFERE(g.opcao);
    s.passa(40);
    IGUAL(s.ouve(), S("ACABOU ana tempo; ACABOU leo tempo")), CONFERE(!g.opcao), IGUAL(g.trocas, 2);

    s.luta("ana", "ana"); // o próprio Pal
    s.r.golpe({false, true, "ana", ""}, s.t); // bicho, desligado
    s.r.golpe({}, s.t);
    s.luta("fulano", "sicrano"); // ninguém daqui
    IGUAL(s.ouve(), S("")), CONFERE(!g.opcao);
    s.luta("ana", ""); // o dono do outro lado é desconhecido, ou bateu num corpo
    IGUAL(s.ouve(), S("ENTROU ana 60"));
    s.passa(60), s.ouve();
    s.r.o.selvagens = true, s.r.golpe({false, true, "", "leo"}, s.t);
    IGUAL(s.ouve(), S("ENTROU leo 60"));

    s.luta("ana", "bia"), s.ouve();
    s.r.morreu("bia"), g.personagens["bia"] = Corpo::CAIDO, s.passa(5); // no chão ainda está em combate
    IGUAL(s.ouve(), S("")), CONFERE(s.r.falta("bia", s.t) > 0);
    g.personagens["bia"] = Corpo::MORTO, s.passa(3), g.personagens.erase("bia"), s.passa(3);
    IGUAL(s.ouve(), S(""));
    g.personagens["bia"] = Corpo::VIVO, s.passa(1); // renasceu
    IGUAL(s.ouve(), S("ACABOU bia morreu"));
}

static void corpos()
{
    Servidor s;
    for (const char* u : {"ana", "bia", "leo"}) s.entra(u);
    s.sai("leo"); // sem combate, some na hora: a opção estava desligada
    IGUAL(s.ouve(), S("")), CONFERE(g.corpos.empty()), IGUAL(g.trocas, 0), CONFERE(!g.conhecidos.count("leo"));
    s.entra("leo");
    s.r.o.corpo_s = 30;
    s.luta("ana", "bia"), s.ouve();
    s.sai("leo"); // sem combate, com a opção ligada pelos outros: o corpo dele sai na hora
    IGUAL(s.ouve(), S("")), CONFERE(g.corpos.empty()), IGUAL(g.removidos.size(), size_t{1});
    s.passa(10), s.sai("ana");
    IGUAL(s.ouve(), S("SAIU ana 30 corpo")), CONFERE(g.corpos.count("ana")), IGUAL(s.r.falta("ana", s.t), 0);
    s.passa(29);
    IGUAL(s.ouve(), S("")), CONFERE(g.corpos.count("ana"));
    s.passa(1);
    IGUAL(s.ouve(), S("REMOVIDO ana tempo 30")), CONFERE(g.corpos.empty() && s.r.corpos().empty() && !g.conhecidos.count("ana"));
    s.passa(30), s.ouve(), CONFERE(!g.opcao);

    // quem volta reassume: o prazo é esquecido, e nada é tirado dele depois
    s.entra("ana"), s.luta("ana", "bia"), s.sai("ana"), s.ouve();
    s.passa(20), s.entra("ana");
    IGUAL(s.ouve(), S("VOLTOU ana 20"));
    const size_t antes = g.removidos.size();
    s.passa(60), IGUAL(g.removidos.size(), antes), CONFERE(g.personagens.count("ana"));

    // o jogo levou o corpo velho e o evento da entrada só chega depois
    s.luta("ana", "bia"), s.sai("ana"), s.passa(5), s.ouve();
    g.entra("ana"), s.passa(2), s.r.entrou("ana", s.t);
    IGUAL(s.ouve(), S("VOLTOU ana 7"));
    s.passa(70), s.ouve();

    // o combate acaba no mesmo segundo em que a pessoa sai: a opção já desligou, e o corpo não fica esquecido
    s.luta("ana", "bia"), g.sai("ana"), s.passa(60);
    s.ouve(), CONFERE(!g.opcao);
    s.r.saiu("ana", "ana", s.t);
    IGUAL(s.ouve(), S("")), CONFERE(g.corpos.empty());

    // os dois saem: o servidor fica vazio, a opção volta e os corpos somem
    s.entra("ana"), s.luta("ana", "bia"), s.ouve(), s.sai("ana"), s.sai("bia");
    IGUAL(s.ouve(), S("SAIU ana 30 corpo; SAIU bia 30 corpo")), CONFERE(!g.opcao);
    s.passa(30);
    IGUAL(s.ouve(), S("REMOVIDO ana tempo 30; REMOVIDO bia tempo 30")), CONFERE(g.corpos.empty());
    IGUAL(g.varreduras, 1); // só a da partida
}

static void mortes()
{
    Servidor s;
    s.r.o.corpo_s = 30;
    for (const char* u : {"ana", "bia"}) s.entra(u);
    s.luta("ana", "bia"), s.sai("ana"), s.ouve();
    s.passa(10), g.corpos["ana"] = Corpo::MORTO, s.passa(2);
    IGUAL(s.ouve(), S("MORREU ana 11 corpo"));
    s.passa(17), CONFERE(g.corpos.count("ana"));
    s.passa(1), IGUAL(s.ouve(), S("REMOVIDO ana tempo 30 corpo"));

    // no chão na hora do prazo: espera morrer, e dá tempo de o jogo soltar as coisas
    s.entra("ana"), s.luta("ana", "bia"), s.sai("ana"), s.ouve();
    s.passa(25), g.corpos["ana"] = Corpo::CAIDO, s.passa(30);
    IGUAL(s.ouve(), S("")), CONFERE(g.corpos.count("ana"));
    g.corpos["ana"] = Corpo::MORTO, s.passa(9);
    IGUAL(s.ouve(), S("MORREU ana 56 corpo; ACABOU bia tempo")), CONFERE(g.corpos.count("ana"));
    s.passa(2), CONFERE(!g.corpos.count("ana")), s.ouve();

    // no chão para sempre: tem limite
    s.entra("ana"), s.luta("ana", "bia"), s.sai("ana"), g.corpos["ana"] = Corpo::CAIDO;
    s.passa(209), CONFERE(g.corpos.count("ana")), s.passa(1), CONFERE(!g.corpos.count("ana")), s.ouve();

    // o jogo levou o corpo caído antes de alguém ver a morte
    s.entra("ana"), s.luta("ana", "bia"), s.sai("ana"), g.corpos["ana"] = Corpo::CAIDO, s.passa(1), s.ouve();
    g.corpos.erase("ana"), s.passa(4);
    IGUAL(s.ouve(), S("MORREU ana 5 corpo")), CONFERE(s.r.corpos().empty());

    // quem sai já morto não deixa corpo; o corpo que some vivo não é dado como morto
    s.entra("ana"), s.luta("ana", "bia"), s.sai("ana", Corpo::NENHUM);
    IGUAL(s.ouve(), S("ENTROU ana 60; SAIU ana")), CONFERE(s.r.corpos().empty());
    s.entra("ana"), s.luta("ana", "bia"), s.sai("ana"), s.ouve(), g.corpos.erase("ana"), s.passa(5);
    IGUAL(s.ouve(), S("")), CONFERE(s.r.corpos().empty());
}

static void do_servidor() // o dono do servidor já usa a opção ligada
{
    Servidor s(true, {{"velho", Corpo::VIVO}});
    for (const char* u : {"ana", "bia", "leo"}) s.entra(u);
    s.luta("ana", "bia"), CONFERE(s.r.e_do_servidor()), IGUAL(g.trocas, 0);
    s.sai("leo"), s.ouve(), CONFERE(g.corpos.count("leo"));
    s.sai("ana");
    IGUAL(s.ouve(), S("SAIU ana corpo"));
    s.passa(4000);
    CONFERE(g.opcao && g.trocas == 0 && g.removidos.empty() && g.corpos.size() == 3);
    s.r.o.ativo = false, s.r.mudaram(s.t), CONFERE(g.opcao && g.trocas == 0);
    s.ouve(), s.entra("ana"), IGUAL(s.ouve(), S("VOLTOU ana 4000"));
}

static void reinicio_e_opcoes()
{
    { // sobras de antes: saem na partida, menos a de quem já voltou
        Servidor s(false, {{"velho", Corpo::VIVO}, {"outro", Corpo::MORTO}});
        s.passa(20);
        CONFERE(g.corpos.empty()), IGUAL(g.varreduras, 1), IGUAL(g.trocas, 0);
    }
    { // o mundo demora a carregar
        Servidor s;
        s.r = {}, g = {}, g.mundo = false, g.corpos["velho"] = Corpo::VIVO;
        s.passa(20), CONFERE(!s.r.varreu()), IGUAL(g.varreduras, 0);
        g.mundo = true, s.passa(3), CONFERE(s.r.varreu() && g.corpos.empty());
    }
    { // desligar no meio: a opção volta na hora, e o corpo que já estava lá sai no prazo
        Servidor s;
        s.entra("ana"), s.entra("bia"), s.luta("ana", "bia"), s.sai("ana"), s.ouve(), CONFERE(g.opcao);
        s.r.o.ativo = false, s.r.mudaram(s.t);
        CONFERE(!g.opcao && s.r.combate().empty() && g.corpos.count("ana"));
        s.luta("bia", "bia2"), CONFERE(!g.opcao), IGUAL(s.r.falta("bia", s.t), 0);
        s.passa(60), CONFERE(g.corpos.empty()), IGUAL(s.ouve(), S("REMOVIDO ana tempo 60"));
    }
    { // só marcar o combate
        Servidor s;
        s.r.o.corpo = false;
        s.entra("ana"), s.entra("bia"), s.luta("ana", "bia"), CONFERE(!g.opcao), s.ouve();
        s.sai("ana"), IGUAL(s.ouve(), S("SAIU ana")), CONFERE(g.corpos.empty()), IGUAL(g.trocas, 0);
    }
    { // alguém desligou a opção no meio do combate: volta a ligar
        Servidor s;
        s.entra("ana"), s.luta("ana", ""), g.opcao = false, s.passa(1), CONFERE(g.opcao);
        s.passa(60), CONFERE(!g.opcao);
    }
    { // personagem que não chegou a ser conhecido: a reserva acha o corpo, no máximo uma varredura por minuto
        Servidor s;
        s.entra("ana"), s.entra("bia"), g.conhecidos.clear(), s.luta("ana", "bia"), s.ouve();
        s.sai("ana"), IGUAL(s.ouve(), S("SAIU ana 60 corpo")), IGUAL(g.varreduras, 2);
        g.conhecidos.clear(), s.sai("bia"), IGUAL(g.varreduras, 2), IGUAL(s.ouve(), S("SAIU bia"));
        s.passa(70), CONFERE(g.corpos.empty()), CONFERE(g.varreduras <= 4);
    }
    { // o jogo não tirou da primeira vez: tenta todo segundo
        Servidor s;
        s.entra("ana"), s.entra("bia"), s.entra("leo"), s.luta("ana", "bia"), g.presos = {"ana", "leo"};
        s.sai("leo"), s.sai("ana"), s.passa(70), CONFERE(g.corpos.size() == 2), s.ouve();
        g.presos.clear(), s.passa(1), CONFERE(g.corpos.empty() && s.r.corpos().empty());
    }
}

static std::string ler(const std::filesystem::path& p)
{
    std::ostringstream o;
    o << std::ifstream(p, std::ios::binary).rdbuf();
    return o.str();
}
static void textos_e_documentos(const std::string& repo)
{
    int64_t n = 0;
    CONFERE(ler_tempo("60s", n) && n == 60), CONFERE(ler_tempo("1min 30s", n) && n == 90), CONFERE(ler_tempo("1h", n) && n == 3600);
    for (const char* e : {"60", "60 s", "1m", "1h30min", "", " 60s", "30s 1min", "-5s"}) CONFERE(!ler_tempo(e, n));
    IGUAL(tempo_certo(S("90 segundos")), S("1min 30s")), IGUAL(tempo_certo(S("1 minuto")), S("1min")), IGUAL(tempo_certo(S("logo")), S("")), IGUAL(tempo_certo(75), S("1min 15s"));
    IGUAL(trocar("{a} e {b}", {{"a", "{b}"}}), S("{b} e {b}")), IGUAL(parecido("tempo_combate", {"ativo", "tempo_de_combate"}), S("tempo_de_combate"));

    // todo bloco json dos documentos e todo exemplo abre; todo texto e toda opção do config.json estão no guia
    int blocos = 0;
    nlohmann::json j;
    for (const char* a : {"/README.md", "/docs/configuracao.md", "/docs/eventos-e-api.md"})
    {
        const std::string t = ler(repo + a);
        CONFERE(!t.empty());
        for (size_t i = 0; (i = t.find("```json\n", i)) != std::string::npos; ++blocos)
        {
            i += 8;
            const std::string b = t.substr(i, t.find("```", i) - i), e = ler_json(b, j);
            if (!e.empty()) ++erradas, std::cout << a << ": " << e << "\n" << b;
        }
    }
    CONFERE(blocos >= 2);
    const std::string eventos = ler(repo + "/docs/eventos-e-api.md"), guia = ler(repo + "/docs/configuracao.md");
    for (const auto& a : std::filesystem::directory_iterator(repo + "/exemplos/avisos"))
    {
        IGUAL(ler_json(ler(a.path()), j), S(""));
        for (const auto& e : j["eventos"]) if (eventos.find("`" + e.get<std::string>() + "`") == std::string::npos) ++erradas, std::cout << a << ": não existe o evento " << e << "\n";
    }
    IGUAL(ler_json(ler(repo + "/AladoLogout/config.json"), j), S(""));
    for (const auto& [k, v] : j.items())
    {
        if (guia.find("`" + k + "`") == std::string::npos) ++erradas, std::cout << "configuracao.md não fala de " << k << "\n";
        if (v.is_object())
            for (const auto& x : v.items()) if (guia.find("`" + (k == "textos" ? "" : k + ".") + x.key() + "`") == std::string::npos) ++erradas, std::cout << "configuracao.md não fala de " << k << "." << x.key() << "\n";
    }
}

int main(int, char** v)
{
    combate(), corpos(), mortes(), do_servidor(), reinicio_e_opcoes(), textos_e_documentos(v[1]);
    std::cout << "puro: " << certas << " certas, " << erradas << " erradas\n";
    return erradas != 0;
}
