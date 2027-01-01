// Carrega o AladoComandos, o AladoPvp e o AladoLogout compilados num core de mentira, digita no chat, dá golpes e tira gente do servidor. O registro de
// ações é o de verdade, do alado-core: os parâmetros são conferidos como no servidor. O relógio é falso: um segundo passa quando o teste manda.
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <sstream>

#include <dlfcn.h>
#include <time.h>

#include "../AladoLogout/include/alado_pvp.h"
#include "alado/alado.h"
#include "jogo_falso.hpp"
#include "puro/acoes.hpp"
#include "puro/modulos.hpp"
#define jogo_falso jogo_do_pvp // o jogo de mentira do alado-pvp, com outro nome
#define JogoFalso JogoDoPvp
#include "/pvp/testes/jogo_falso.hpp"
#undef jogo_falso
#undef JogoFalso

using alado::Json;
using logout::Corpo;
static int certas = 0, erradas = 0;
#define CONFERE(x) ((x) ? void(++certas) : void((++erradas, std::cout << "ERRO linha " << __LINE__ << ": " #x "\n")))
template <typename A, typename B>
void igual(const A& a, const B& b, int linha)
{
    if (a == b) ++certas;
    else ++erradas, std::cout << "ERRO linha " << linha << ": veio [" << a << "], era [" << b << "]\n";
}
#define IGUAL(a, b) igual(std::string(a), std::string(b), __LINE__)

struct AladoModulo { std::string nome, config, pasta; };

static const std::string ADM = "A0000000000000000000000000000001", ANA = "B0000000000000000000000000000002", BIA = "C0000000000000000000000000000003", ALADOS = "E0000000000000000000000000000005", SELVAGENS = "00000000000000000000000000000099";

struct Gancho { std::string funcao; int fase, ordem; AladoGanchoFn f; void* meu; };
struct Mundo
{
    AladoModulo m, pvp, logout;
    alado::Acoes acoes;
    std::vector<std::string> log;
    std::vector<std::pair<std::string, Json>> registros, eventos;
    std::vector<std::pair<std::string, std::string>> avisos, janelas; // uid, texto
    std::vector<std::string> anuncios;
    std::vector<std::pair<AladoTempoFn, void*>> tarefas, relogios;
    std::vector<std::tuple<std::string, AladoEventoFn, void*>> ouvintes;
    std::vector<Gancho> ganchos;
    AladoGanchoFn chat = nullptr;
    void* chat_meu = nullptr;
    std::map<std::string, std::string> online;
    std::map<std::string, std::string> guilda;
    std::map<std::string, std::pair<uint32_t, const void*>> servicos;
    bool pvp_antigo = false; // o alado-pvp 1.0.0: a tabela acaba antes
};
static Mundo* w = nullptr;
static JogoFalso g;
static JogoDoPvp gp;
extern "C" JogoDoPvp* jogo_do_pvp() { return &gp; }
extern "C" JogoFalso* jogo_falso() { return &g; }

// O relógio do módulo é este: a função daqui vale também dentro do modulo.so
static int64_t g_relogio = 1000;
extern "C" int clock_gettime(clockid_t, struct timespec* t)
{
    t->tv_sec = g_relogio, t->tv_nsec = 0;
    return 0;
}

static int32_t chamar(const std::string& nome, const Json& d, Json* corpo = nullptr)
{
    const alado::Resposta r = w->acoes.executar(nome, d, {alado::Origem::modulo, "comandos", {}}, 0);
    if (corpo) *corpo = r.corpo;
    return r.codigo;
}

struct Digitou { std::string uid, texto; };

static const AladoApi API = {
    ALADO_CONTRATO, sizeof(AladoApi),
    [](AladoModulo* m, int32_t, const char* t) { w->log.push_back(m->nome + ": " + t); },
    [](AladoModulo*, const char* tipo, const char* d) -> int32_t { w->registros.push_back({tipo, Json::parse(d)}); return 1; },
    [](AladoModulo* m) -> const char* { return m->config.c_str(); },
    [](AladoModulo* m) -> const char* { return m->pasta.c_str(); },
    [](AladoModulo* m, const char* nome, const char* def, AladoAcaoFn f, void* meu) -> int32_t {
        const std::string e = w->acoes.criar(nome, m->nome, def, true, [f, meu](const Json& d, const alado::Origem&) {
            alado::Resposta r;
            f(d.dump().c_str(), "", [](void* p, int32_t c, const char* j) { static_cast<alado::Resposta*>(p)->codigo = c, static_cast<alado::Resposta*>(p)->corpo = Json::parse(j); }, &r, meu);
            return r;
        });
        if (!e.empty()) ++erradas, std::cout << "ação recusada: " << e << "\n";
        return e.empty();
    },
    [](AladoModulo*, const char* nome, const char* d, AladoDevolver receber, void* para) -> int32_t {
        Json c;
        const int32_t r = chamar(nome, Json::parse(d), &c);
        if (receber) receber(para, r, c.dump().c_str());
        return r;
    },
    [](AladoModulo*, const char* n, AladoEventoFn f, void* meu) -> int32_t { w->ouvintes.push_back({n, f, meu}); return 1; },
    [](AladoModulo*, const char* n, const char* d) -> int32_t { w->eventos.push_back({n, Json::parse(d)}); return 1; },
    [](AladoModulo*, const char* n, uint32_t v, const void* t) -> int32_t { w->servicos[n] = {v, t}; return 1; },
    [](AladoModulo*, const char* n, uint32_t v) -> const void* {
        const auto i = w->servicos.find(n);
        if (i == w->servicos.end() || i->second.first != v) return nullptr;
        static AladoPvp antigo;
        if (!w->pvp_antigo || std::string(n) != "pvp") return i->second.second;
        antigo = *static_cast<const AladoPvp*>(i->second.second), antigo.tamanho = offsetof(AladoPvp, parte_ligada), antigo.parte_ligada = nullptr, antigo.ouvir_combate = nullptr;
        return &antigo;
    },
    [](AladoModulo*, uint32_t, AladoTempoFn f, void* meu) -> int32_t { w->relogios.push_back({f, meu}); return 1; },
    [](AladoModulo*, uint32_t, AladoTempoFn f, void* meu) -> int32_t { w->tarefas.push_back({f, meu}); return 1; },
    [](AladoModulo*, int32_t) {},
    [](AladoModulo*, const char* f, int32_t fase, int32_t ordem, AladoGanchoFn fn, void* meu) -> int32_t {
        if (std::string(f) == "/Script/Pal.PalPlayerController:EnterChat_Receive") w->chat = fn, w->chat_meu = meu;
        else w->ganchos.push_back({f, fase, ordem, fn, meu});
        return 1;
    },
    [](const AladoChamada*, const char*, int32_t*) -> void* { return nullptr; },
    [](const AladoChamada* c, const char* nome, char* destino, int32_t cabe) -> int32_t {
        if (std::string(nome) != "Message") return -1;
        const std::string& t = static_cast<Digitou*>(c->parametros)->texto;
        if (destino && cabe > 0) std::snprintf(destino, static_cast<size_t>(cabe), "%s", t.c_str());
        return static_cast<int32_t>(t.size());
    },
    [](void* o, char d[33]) -> int32_t { std::snprintf(d, 33, "%s", static_cast<Digitou*>(o)->uid.c_str()); return d[0] != 0; },
    [](const char* uid, int32_t) -> void* { const auto i = w->online.find(uid); return i == w->online.end() ? nullptr : const_cast<char*>(i->first.c_str()); },
};

static void acoes_do_core()
{
    using alado::Origem;
    using alado::Resposta;
    auto& a = w->acoes;
    a.tipo("jogador", [](Json& v, Resposta& r) {
        if (v.is_string() && w->online.count(v)) return true;
        r = Resposta::falha(409, "jogador_offline", "o jogador não está no servidor");
        return false;
    });
    const auto criar = [&](const char* n, const char* def, std::function<Resposta(const Json&)> f) {
        const std::string e = a.criar(n, "core", def, true, [f](const Json& d, const Origem&) { return f(d); });
        if (!e.empty()) ++erradas, std::cout << "ERRO: " << e << "\n";
    };
    criar("jogador.listar", R"({"leitura":true})", [](const Json&) {
        Json l = Json::array();
        for (const auto& [u, n] : w->online) l.push_back({{"uid", u}, {"nome", n}, {"pronto", true}, {"montado", false}, {"nivel", 50}, {"guilda", w->guilda.count(u) ? Json(w->guilda[u]) : Json()}});
        return Resposta::certo(l);
    });
    criar("jogador.ver", R"({"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true}}})", [](const Json& d) { return Resposta::certo({{"uid", d["jogador"]}, {"nome", w->online[d["jogador"]]}}); });
    criar("guilda.listar", R"({"leitura":true})", [](const Json&) { return Resposta::certo(Json::array({{{"id", ALADOS}, {"nome", "Os Alados"}}})); });
    criar("jogador.atributos", R"({"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true}}})", [](const Json&) { return Resposta::certo({{"nivel", 50}}); });
    criar("mensagem.anunciar", R"({"parametros":{"texto":{"tipo":"texto","min":1,"obrigatorio":true},"onde":{"tipo":"texto","valores":["tela","chat"],"padrao":"tela"}}})", [](const Json& d) { w->anuncios.push_back(d["onde"].get<std::string>() + ": " + d["texto"].get<std::string>()); return Resposta::certo(); });
    criar("mensagem.avisar", R"({"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},"texto":{"tipo":"texto","min":1,"obrigatorio":true}}})", [](const Json& d) { w->avisos.push_back({d["jogador"], d["texto"]}); return Resposta::certo(); });
    criar("mensagem.janela", R"({"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},"texto":{"tipo":"texto","obrigatorio":true},"titulo":{"tipo":"texto","padrao":""}}})", [](const Json& d) {
        w->janelas.push_back({d["jogador"], d["titulo"].get<std::string>() + "|" + d["texto"].get<std::string>()});
        return Resposta::certo();
    });
}

static const std::string COMANDOS = "/tmp/m/AladoComandos", LOGOUT = "/tmp/m/AladoLogout", PVP = "/tmp/m/AladoPvp", CONFIG = LOGOUT + "/config.json", CONFIG_PVP = PVP + "/config.json", PC = "/Script/Pal.PalPlayerController:DamageReactionComponent_ProcessDamage_ToServer_";

static void limpar() { w->avisos.clear(), w->janelas.clear(), w->anuncios.clear(), w->registros.clear(), w->eventos.clear(); }
static void evento(const std::string& n, const Json& d)
{
    for (const auto& [nome, f, meu] : w->ouvintes)
        if (nome == n) f(n.c_str(), d.dump().c_str(), meu);
}
static std::string digita(const std::string& uid, const std::string& texto)
{
    limpar();
    Digitou d{uid, texto};
    AladoChamada c{&d, &d, nullptr, 0};
    w->chat(&c, w->chat_meu);
    if (!c.cancelada) return "(chat)";
    auto t = std::move(w->tarefas);
    w->tarefas.clear();
    for (const auto& [f, meu] : t) f(meu);
    std::string r;
    for (const auto& [u, x] : w->janelas) r += "[" + x + "]";
    for (const auto& [u, x] : w->avisos) r += u == uid ? x : "(outro) " + x;
    return r;
}
static bool tem(const std::string& onde, const std::string& t) { return onde.find(t) != std::string::npos; }
static bool no_log(const std::string& t) { return std::any_of(w->log.begin(), w->log.end(), [&](const auto& x) { return tem(x, t); }); }
static std::string ler(const std::string& p)
{
    std::ostringstream o;
    o << std::ifstream(p, std::ios::binary).rdbuf();
    return o.str();
}
static Json json_de(const std::string& p) { return Json::parse(ler(p), nullptr, true, true); }
static void escrever(const std::string& p, const std::string& t) { std::ofstream(p, std::ios::binary) << t; }
static bool ligar_um(AladoModulo& m, const std::string& pasta, const Json& config)
{
    static int n = 0;
    m = {m.nome, config.dump(), pasta};
    const std::string copia = "/tmp/modulo-" + std::to_string(++n) + ".so"; // o módulo é um por processo: cada partida carrega uma cópia
    std::filesystem::copy_file(pasta + "/modulo.so", copia, std::filesystem::copy_options::overwrite_existing);
    void* l = dlopen(copia.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!l) return std::cout << dlerror() << "\n", false;
    return reinterpret_cast<AladoIniciarFn>(dlsym(l, "alado_modulo_iniciar"))(&API, &m) == 1;
}
static void entra(const std::string& uid, const std::string& nome)
{
    w->online[uid] = nome, g.entra(uid), gp.mortos.erase(uid);
    evento("jogador.entrou", {{"uid", uid}, {"nome", nome}}), evento("jogador.pronto", {{"uid", uid}, {"nome", nome}});
}
static void sai(const std::string& uid)
{
    const std::string nome = w->online[uid];
    g.sai(uid), w->online.erase(uid);
    evento("jogador.saiu", {{"uid", uid}, {"nome", nome}});
}
static alado::Ficha ficha(const std::string& pasta)
{
    const auto* f = reinterpret_cast<AladoFichaFn>(dlsym(dlopen((pasta + "/modulo.so").c_str(), RTLD_NOW | RTLD_LOCAL), "alado_modulo_ficha"))();
    return {f->nome, alado::separar(f->precisa), alado::separar(f->usa)};
}
// Uma partida: um core de mentira novo, os três módulos e três pessoas no servidor. combate = nulo: a parte do alado-pvp desligada
static Json FABRICA, DO_PVP;
static Json pvp_com(const Json& combate)
{
    Json c = DO_PVP;
    if (combate.is_null()) c["combate"]["ativo"] = false;
    else c["combate"].update(combate), c["combate"]["ativo"] = true;
    return c;
}
static void ligar(const Json& config, const Json& combate = Json::object(), bool comandos = true, bool antigo = false)
{
    delete w;
    w = new Mundo;
    w->pvp_antigo = antigo;
    acoes_do_core();
    w->m.nome = "comandos", w->pvp.nome = "pvp", w->logout.nome = "logout";
    escrever(CONFIG, config.dump()), escrever(CONFIG_PVP, pvp_com(combate).dump());
    if (comandos)
    {
        Json c = json_de(COMANDOS + "/config.json");
        c["grupos"] = {{"admin", {ADM}}}, c["intervalo_ms"] = 0;
        CONFERE(ligar_um(w->m, COMANDOS, c));
    }
    CONFERE(ligar_um(w->pvp, PVP, pvp_com(combate))), CONFERE(ligar_um(w->logout, LOGOUT, config));
    evento("core.pronto", {{"versao", "1.0.0"}});
    entra(ADM, "Chefe [ADM]"), entra(ANA, "Ana"), entra(BIA, "Bia Lima");
}
static void passar(int segundos)
{
    for (; segundos > 0; --segundos)
    {
        ++g_relogio;
        for (const auto& [f, meu] : w->relogios) f(meu);
    }
}
// Um golpe, com as fases na ordem do core. barrado: outro módulo cancelou na PERMISSAO (3 = no fim do VALOR). Só o alado-pvp olha
static void golpe(const std::string& a, const std::string& v, const char* qual = "ToEnemyPlayer", int barrado = 0, bool selvagem = false)
{
    gp.golpe = selvagem ? pvp::jogo::Golpe{true, false, pvp::PAL_DE_BASE, a, SELVAGENS} : pvp::jogo::Golpe{true, false, pvp::JOGADOR, a, v};
    AladoChamada c{nullptr, nullptr, nullptr, 0};
    auto l = w->ganchos;
    std::stable_sort(l.begin(), l.end(), [](const auto& x, const auto& y) { return x.fase != y.fase ? x.fase < y.fase : x.ordem < y.ordem; });
    for (const auto& x : l)
        if (x.funcao == PC + qual && !c.cancelada && (!barrado || x.fase <= barrado)) x.f(&c, x.meu);
}
static std::string eventos(Json* ultimo = nullptr)
{
    std::string r;
    for (const auto& [n, d] : w->eventos)
        if (n.rfind("logout.", 0) == 0) { r += (r.empty() ? "" : " ") + n.substr(7); if (ultimo) *ultimo = d; }
    limpar();
    return r;
}
static std::string avisos()
{
    std::string r;
    for (const auto& [u, x] : w->avisos) r += w->online[u] + ": " + x + ";";
    for (const auto& x : w->anuncios) r += "<" + x + ">";
    return r;
}
static Json dados(const std::string& acao) { Json c; IGUAL(std::to_string(chamar(acao, Json::object(), &c)), "200"); return c["dados"]; }

static int problemas() // avisos e erros no log: a conta
{
    return static_cast<int>(std::count_if(w->log.begin(), w->log.end(), [](const auto& x) { return tem(x, "logout: ") && (tem(x, "config.json") || tem(x, "o jogo")); }));
}

int main()
{
    std::cout << std::unitbuf;
    std::filesystem::create_directories("/tmp/m");
    std::filesystem::copy("/comandos/saida/AladoComandos", COMANDOS, std::filesystem::copy_options::recursive);
    std::filesystem::copy("/repo/AladoLogout", LOGOUT, std::filesystem::copy_options::recursive);
    std::filesystem::copy("/pvp/AladoPvp", PVP, std::filesystem::copy_options::recursive);
    std::filesystem::copy_file("/tmp/modulo.so", LOGOUT + "/modulo.so"), std::filesystem::copy_file("/tmp/pvp.so", PVP + "/modulo.so");
    FABRICA = json_de(CONFIG), DO_PVP = json_de(CONFIG_PVP);
    Json d;

    // o core: sem o alado-pvp, fica de fora com o motivo; com ele, liga depois, em qualquer ordem da lista
    alado::Ordem o = alado::ordenar({ficha(COMANDOS), ficha(LOGOUT)});
    IGUAL(o.fora["logout"], "precisa de pvp, que não está em modulos.json"), CONFERE(o.ligar.size() == 1);
    o = alado::ordenar({ficha(LOGOUT), ficha(PVP), ficha(COMANDOS)}), CONFERE(o.fora.empty() && o.ligar.size() == 3 && o.ligar.back() == "logout");

    // tudo de fábrica: a parte do alado-pvp vem desligada. Diz uma vez o que ligar, e não deixa corpo de ninguém
    ligar(FABRICA, nullptr);
    CONFERE(no_log("parado até o combate do alado-pvp ser ligado") && no_log("a parte \"combate\" do alado-pvp está desligada. Em AladoPvp/config.json") && no_log("!pvprecarregar")), IGUAL(std::to_string(problemas()), "1");
    golpe(ANA, BIA), passar(30), CONFERE(!g.opcao && !g.trocas), IGUAL(digita(ANA, "!combate"), "A marca de combate está desligada neste servidor."), sai(ANA), IGUAL(eventos(), ""), CONFERE(g.corpos.empty()), IGUAL(std::to_string(problemas()), "1");
    CONFERE(tem(digita(ADM, "!logoutrecarregar"), "AladoLogout|Confira:\n\n- a parte \"combate\" do alado-pvp está desligada")), CONFERE(dados("logout.diagnostico")["combate"] == "desligado no alado-pvp");
    // ligou lá, com o servidor no ar: passa a valer sozinho. Desligou com gente lutando: a opção volta, e avisa
    entra(ANA, "Ana"), escrever(CONFIG_PVP, pvp_com(Json::object()).dump()), digita(ADM, "!pvprecarregar"), passar(1), CONFERE(no_log("o combate do alado-pvp foi ligado: quem sai em combate deixa o corpo por 1min"));
    golpe(ANA, BIA), CONFERE(g.opcao), escrever(CONFIG_PVP, pvp_com(nullptr).dump()), digita(ADM, "!pvprecarregar"), CONFERE(!g.opcao), passar(1), CONFERE(dados("logout.combate").empty());

    // o resto: com a parte ligada
    g = {}, ligar(FABRICA);
    CONFERE(no_log("logout: quem sai em combate deixa o corpo por 1min")), IGUAL(std::to_string(problemas()), "0"), CONFERE(!no_log("sem o comando"));
    CONFERE(std::none_of(w->ganchos.begin(), w->ganchos.end(), [](const auto& x) { return x.fase == ALADO_VALOR && x.ordem == 1000000 && tem(x.funcao, "ProcessDamage"); })); // não lê mais golpe nenhum
    IGUAL(digita(ANA, "!combate"), "Você não está em combate.");
    CONFERE(tem(digita(ANA, "!logoutrecarregar"), "não pode usar")), IGUAL(digita(ADM, "!logoutrecarregar"), "Recarregado: quem sai em combate deixa o corpo por 1min.");

    // golpe barrado por outro módulo não conta, em nenhuma fase; entre colegas de guilda, também não; o que passou entre inimigos, sim
    limpar(), golpe(ANA, BIA, "ToEnemyPlayer", ALADO_PERMISSAO), golpe(ANA, BIA, "ToEnemyPlayer", ALADO_VALOR);
    w->guilda = {{ANA, ALADOS}, {BIA, ALADOS}}, passar(11), golpe(ANA, BIA), IGUAL(avisos() + eventos(), ""), CONFERE(!g.opcao && dados("logout.combate").empty());
    sai(ANA), IGUAL(eventos(), ""), CONFERE(g.corpos.empty()), entra(ANA, "Ana"), w->guilda.clear(), passar(11), limpar();
    golpe(ANA, BIA);
    // um aviso do alado-pvp e um daqui para cada um: nenhum repete o outro
    IGUAL(avisos(), "Ana: Você está em combate.;Ana: Se sair do jogo em combate, o seu corpo fica no mundo por 1min.;Bia Lima: Você está em combate.;Bia Lima: Se sair do jogo em combate, o seu corpo fica no mundo por 1min.;");
    IGUAL(eventos(), ""), CONFERE(g.opcao), golpe(BIA, ANA), IGUAL(avisos(), "");
    passar(45), IGUAL(eventos(), "");
    IGUAL(digita(ANA, "!combate"), "Faltam 15s para o seu combate acabar. Se sair antes, o corpo fica por 1min.");
    IGUAL(dados("logout.combate").dump(), R"([{"falta_s":15,"nome":"Ana","uid":")" + ANA + R"("},{"falta_s":15,"nome":"Bia Lima","uid":")" + BIA + R"("}])");

    // o nome muda no meio: vale o novo. O corpo aparece na lista e sai no prazo
    w->online[ANA] = "Ana [PVP]", limpar();
    sai(ANA);
    IGUAL(avisos(), ""), IGUAL(w->registros.back().second["evento"].get<std::string>(), "saiu_em_combate");
    IGUAL(eventos(&d), "saiu_em_combate"), IGUAL(d["texto"].get<std::string>(), "Ana [PVP] saiu do jogo em combate. O corpo fica por 1min"), CONFERE(d["corpo"] == true && d["tempo_s"] == 60);
    passar(12);
    d = dados("logout.corpos");
    CONFERE(d.size() == 1 && d[0]["nome"] == "Ana [PVP]" && d[0]["estado"] == "vivo" && d[0]["falta_s"] == 48 && d[0]["saiu_ha_s"] == 12);
    passar(3), IGUAL(avisos(), "Bia Lima: O seu combate acabou.;"), IGUAL(eventos(), ""), CONFERE(!g.opcao && g.corpos.count(ANA)); // só o do alado-pvp
    passar(45), IGUAL(eventos(&d), "corpo_removido"), CONFERE(d["motivo"] == "tempo" && d["morreu"] == false), CONFERE(g.corpos.empty() && dados("logout.corpos").empty());

    // volta antes do tempo; Pal, montaria e projétil chegam pelos outros ganchos
    entra(ANA, "Ana"), golpe(ANA, BIA, "ToNPC"), limpar(), sai(ANA), passar(10), limpar(), entra(ANA, "Ana");
    IGUAL(eventos(&d), "voltou"), CONFERE(d["fora_s"] == 10 && d["morreu"] == false && d["nome"] == "Ana"), CONFERE(tem(digita(ANA, "!combate"), "Faltam 50s")); // voltou, e continua em combate
    passar(70), CONFERE(g.removidos.size() == 1), limpar();
    golpe(BIA, ANA, "ToSelfPlayer"), sai(BIA), limpar();
    g.corpos[BIA] = Corpo::MORTO, passar(1), IGUAL(eventos(&d), "corpo_morreu"), IGUAL(d["texto"].get<std::string>(), "O corpo de Bia Lima, que saiu do jogo em combate, morreu");
    CONFERE(dados("logout.corpos")[0]["estado"] == "morto"), entra(BIA, "Bia Lima"), IGUAL(eventos(&d), "voltou"), CONFERE(d["morreu"] == true);

    // caiu em combate: no chão ainda está nele, e sair deixa o corpo. Renasceu, acabou
    passar(70), golpe(ANA, BIA), limpar(), gp.mortos.insert(BIA), evento("jogador.morreu", {{"uid", BIA}, {"nome", "Bia Lima"}}), passar(2), CONFERE(g.opcao && dados("logout.combate").size() == 2);
    gp.mortos.erase(BIA), passar(1), CONFERE(dados("logout.combate").size() == 1), sai(BIA), IGUAL(eventos(), ""), CONFERE(!g.corpos.count(BIA)), entra(BIA, "Bia Lima");
    golpe(ANA, BIA), limpar(), gp.mortos.insert(BIA), evento("jogador.morreu", {{"uid", BIA}, {"nome", "Bia Lima"}}), passar(2), g.sai(BIA, Corpo::CAIDO), w->online.erase(BIA), evento("jogador.saiu", {{"uid", BIA}, {"nome", "Bia Lima"}});
    IGUAL(eventos(&d), "saiu_em_combate"), CONFERE(d["corpo"] == true && dados("logout.corpos")[0]["estado"] == "caido"), g.corpos[BIA] = Corpo::MORTO, passar(80), CONFERE(g.corpos.empty()), entra(BIA, "Bia Lima"), limpar();

    // o tempo e os bichos são os do alado-pvp
    golpe(ANA, "", "ToNPC", 0, true), CONFERE(!g.opcao);
    Json c = FABRICA;
    c["avisos"]["anuncio"] = "chat", c["corpo"]["tempo"] = "2min", c["textos"]["corpo"] = "", ligar(c, {{"tempo", "90s"}, {"selvagens", true}}), limpar();
    golpe(ANA, "", "ToNPC", 0, true), CONFERE(g.opcao), IGUAL(avisos(), "Ana: Você está em combate.;"), CONFERE(tem(digita(ANA, "!combate"), "Faltam 1min 30s")), limpar(), sai(ANA), IGUAL(avisos(), "<chat: Ana saiu do jogo em combate. O corpo fica por 2min.>");

    // recarregar desligando: a opção volta na hora e o corpo que estava lá sai no prazo dele
    entra(ANA, "Ana"), golpe(ANA, BIA), sai(ANA), limpar(), CONFERE(g.opcao);
    c["ativo"] = false, escrever(CONFIG, c.dump()), IGUAL(digita(ADM, "!logoutrecarregar"), "Recarregado: desligado no config.json.");
    CONFERE(!g.opcao && g.corpos.count(ANA)), limpar(), golpe(BIA, ADM), IGUAL(eventos(), ""), CONFERE(!g.opcao && !tem(avisos(), "corpo"));
    IGUAL(digita(BIA, "!combate"), "A marca de combate está desligada neste servidor."), limpar();
    passar(120), CONFERE(g.corpos.empty()), IGUAL(eventos(), "corpo_removido"), entra(ANA, "Ana");

    // avisos: o daqui se desliga sem mexer no do alado-pvp, e o geral desliga todos os daqui. Sem corpo, nada é prometido
    for (const char* k : {"corpo", "ativo"}) c = FABRICA, c["avisos"][k] = false, c["avisos"]["anuncio"] = "tela", g = {}, ligar(c), limpar(), golpe(ANA, BIA), IGUAL(avisos(), "Ana: Você está em combate.;Bia Lima: Você está em combate.;"), limpar(), sai(ANA), CONFERE(tem(avisos(), "<tela") == (std::string(k) == "corpo")), entra(ANA, "Ana");
    c = FABRICA, c["corpo"]["ativo"] = false, g = {}, ligar(c), limpar(), golpe(ANA, BIA), IGUAL(avisos(), "Ana: Você está em combate.;Bia Lima: Você está em combate.;"), CONFERE(!g.opcao), IGUAL(digita(ANA, "!combate"), "Faltam 1min para o seu combate acabar."), limpar(), sai(ANA), IGUAL(eventos(&d), "saiu_em_combate"), CONFERE(d["corpo"] == false);

    // outros nomes de comando, ou nenhum
    c = FABRICA, c["comandos"] = {{"combate", "luta"}, {"recarregar", ""}}, ligar(c), IGUAL(digita(ANA, "!luta"), "Você não está em combate."), CONFERE(!tem(digita(ADM, "!logoutrecarregar"), "Recarregado"));

    // o config.json da 1.0.0: diz uma vez o que passou para o alado-pvp, com os valores da pessoa, e o resto continua valendo
    c = Json::parse(R"({"ativo":true,"tempo_de_combate":"90s","selvagens":true,"corpo":{"ativo":true,"tempo":"2min"},"avisos":{"ativo":true,"entrou":true,"acabou":false,"anuncio":"chat"},"textos":{"entrou":"Luta!","entrou_sem_corpo":"x","acabou":"y","livre":"Em paz."}})");
    ligar(c), CONFERE(no_log(R"("tempo_de_combate" e "selvagens" agora são do alado-pvp. Em AladoPvp/config.json escreva "combate": { "ativo": true, "tempo": "90s", "selvagens": true } e digite !pvprecarregar)"));
    CONFERE(no_log(R"(Pode apagar daqui "avisos.entrou", "avisos.acabou", "textos.entrou", "textos.entrou_sem_corpo", "textos.acabou")")), IGUAL(std::to_string(problemas()), "2"), CONFERE(no_log("deixa o corpo por 2min")), IGUAL(digita(ANA, "!combate"), "Em paz."), limpar();
    golpe(ANA, BIA), CONFERE(!tem(avisos(), "Luta!") && g.opcao), CONFERE(tem(digita(ADM, "!logoutrecarregar"), "Recarregado: quem sai em combate deixa o corpo por 2min."));
    ligar({{"tempo_de_combate", "1 minuto"}}), CONFERE(no_log(R"("tempo_de_combate" agora é do alado-pvp. Em AladoPvp/config.json escreva "combate": { "ativo": true, "tempo": "60s", "selvagens": false })"));

    // JSON errado: nada muda; valor errado: aquele fica de fábrica e o admin vê a lista
    ligar(FABRICA);
    for (const char* ruim : {"{ \"ativo\": false,", "", "[]", "{ \"ativo\": false, }", "{ \"ativo\": nao }"})
        escrever(CONFIG, ruim), CONFERE(tem(digita(ADM, "!logoutrecarregar"), "Nada mudou")), limpar(), golpe(ANA, BIA), CONFERE(dados("logout.combate").size() == 2), passar(61);
    escrever(CONFIG, R"({"corpo":{"tempo":"3s","tenpo":"1min"},"avisos":{"anuncio":"voz","corpo":1},"comandos":{"combate":"!Luta"},"textos":{"corpo":1},"atvo":true})");
    const std::string j = digita(ADM, "!logoutrecarregar");
    for (const char* t : {"\"corpo.tempo\" vai de \"5s\" a \"1h\"", "não conheço \"corpo.tenpo\"; seria \"tempo\"?", "\"avisos.corpo\" é true ou false", "\"avisos.anuncio\" aceita \"nao\", \"chat\", \"tela\"", "\"comandos.combate\" é o nome do comando", "\"textos.corpo\" é um texto", "seria \"ativo\"?", "quem sai em combate deixa o corpo por 1min"})
        if (tem(j, t)) ++certas; else ++erradas, std::cout << "não disse: " << t << "\n" << j << "\n";

    // reinício no meio: o combate é esquecido, a opção vem do servidor, e o corpo que sobrou sai
    ligar(FABRICA), golpe(ANA, BIA), sai(ANA), CONFERE(g.corpos.count(ANA));
    g.opcao = false, g.conhecidos.clear(), g.trocas = 0, ligar(FABRICA);
    g.corpos[ANA] = Corpo::VIVO, w->online.erase(ANA), evento("jogador.saiu", {{"uid", ANA}, {"nome", "Ana"}});
    passar(6), CONFERE(g.corpos.empty() && dados("logout.combate").empty()), IGUAL(std::to_string(g.trocas), "0");

    // o servidor já usa a opção ligada: nada é mudado, nem na opção nem nos corpos
    g = {}, g.opcao = true, ligar(FABRICA), passar(2), limpar(), golpe(ANA, BIA);
    CONFERE(tem(avisos(), "Ana: Se sair do jogo, o seu corpo fica no mundo até você voltar.;"));
    IGUAL(digita(ANA, "!combate"), "Faltam 1min para o seu combate acabar. Se sair antes, o corpo fica até você voltar.");
    sai(ANA), CONFERE(!w->anuncios.size()), CONFERE(dados("logout.corpos")[0]["falta_s"].is_null()), sai(ADM), passar(300);
    CONFERE(g.opcao && !g.trocas && g.removidos.empty() && g.corpos.size() == 2);
    d = dados("logout.diagnostico"), CONFERE(d["opcao"]["do_servidor"] == true && d["opcao"]["ligada_pelo_modulo"] == false && d["opcao"]["troca_e_devolve"] == true && g.opcao);

    // com o alado-pvp 1.0.0: liga, diz o que fazer uma vez, não deixa corpo e não derruba nada
    g = {}, ligar(FABRICA, Json::object(), true, true), CONFERE(no_log("o alado-pvp instalado é mais velho que o 1.1.0: atualize-o")), limpar(), golpe(ANA, BIA), passar(5), IGUAL(avisos(), "Ana: Você está em combate.;Bia Lima: Você está em combate.;");
    CONFERE(!g.opcao && dados("logout.diagnostico")["combate"] == "alado-pvp antigo" && dados("logout.combate").empty()), limpar(), sai(ANA), IGUAL(eventos(), ""), IGUAL(digita(BIA, "!combate"), "A marca de combate está desligada neste servidor."), CONFERE(tem(digita(ADM, "!logoutrecarregar"), "atualize-o"));

    // sem o alado-comandos, e com o jogo mudado
    g = {}, ligar(FABRICA, Json::object(), false), CONFERE(!no_log("sem o comando")), golpe(ANA, BIA), CONFERE(dados("logout.combate").size() == 2);
    CONFERE(dados("logout.diagnostico")["opcao"]["troca_e_devolve"] == true && g.opcao);
    g = {}, g.falta = {"bIsLogoutPlayer"}, ligar(FABRICA), CONFERE(no_log("o jogo não tem bIsLogoutPlayer") && no_log("o jogo mudou"));
    golpe(ANA, BIA), passar(3), sai(ANA), IGUAL(digita(BIA, "!combate"), "A marca de combate está desligada neste servidor."), CONFERE(dados("logout.diagnostico")["jogo_reconhecido"] == false && !g.trocas && g.corpos.empty());

    std::cout << "modulo: " << certas << " certas, " << erradas << " erradas\n";
    return erradas != 0;
}
