#include "regras.hpp"

#include <algorithm>
#include <cmath>

namespace logout
{
    namespace
    {
        constexpr double CHAO_S = 180;  // corpo caído na hora do prazo: espera ele morrer de vez, no máximo isto
        constexpr double BOLSA_S = 10;  // corpo morto: tempo de o jogo soltar o que ele solta
        constexpr double SUMIU_S = 3;   // sem corpo: quem está entrando aparece antes disso
        constexpr double RESERVA_S = 60;
    }

    int64_t Regras::falta(const std::string& uid, double agora) const
    {
        const auto i = combate_.find(uid);
        return i == combate_.end() || i->second <= agora ? 0 : static_cast<int64_t>(std::ceil(i->second - agora));
    }

    void Regras::opcao()
    {
        const int v = jogo::opcao();
        if (v < 0) return;
        const bool quer = o.ativo && o.corpo && !combate_.empty();
        if (!ligada_)
        {
            servidor_ = v;
            if (quer && v == 0) ligada_ = jogo::por_opcao(true);
        }
        else if (quer) { if (v == 0) jogo::por_opcao(true); }
        else if (jogo::por_opcao(false)) ligada_ = false;
    }

    void Regras::mudaram(double agora)
    {
        if (!o.ativo) combate_.clear(), caidos_.clear();
        if (ligada_) desliguei_ = agora;
        opcao();
    }

    void Regras::golpe(const jogo::Golpe& g, double agora)
    {
        if (!o.ativo || (!g.jogadores && !(g.selvagem && o.selvagens)) || g.atacante == g.vitima) return;
        ++golpes;
        if (g.jogadores && (g.atacante.empty() || g.vitima.empty())) ++sem_dono;
        for (const std::string* uid : {&g.atacante, &g.vitima})
        {
            if (!online_.count(*uid)) continue;
            const bool novo = !falta(*uid, agora);
            combate_[*uid] = agora + static_cast<double>(o.combate_s);
            if (novo) fatos.push_back({Fato::ENTROU, *uid, "", "", o.combate_s, false});
        }
        if (!ligada_) opcao(); // já: quem apanhou pode sair neste segundo
    }

    // O corpo de quem saiu. Se o número do personagem não é conhecido, olha o mundo inteiro, no máximo uma vez por minuto
    Corpo Regras::achar(const std::string& uid, double agora)
    {
        const Corpo c = jogo::corpo(uid);
        if (c != Corpo::DESCONHECIDO || agora - reserva_ < RESERVA_S) return c;
        std::vector<std::string> l;
        if (!jogo::varrer(l)) return c;
        reserva_ = agora, ++varreduras;
        return std::find(l.begin(), l.end(), uid) == l.end() ? Corpo::NENHUM : jogo::corpo(uid);
    }

    bool Regras::tirar(const std::string& uid)
    {
        if (!jogo::remover(uid)) return false;
        ++removidos;
        return true;
    }

    void Regras::entrou(const std::string& uid, double agora)
    {
        online_.insert(uid);
        const auto i = corpos_.find(uid);
        if (i == corpos_.end()) return;
        fatos.push_back({Fato::VOLTOU, uid, i->second.nome, "", static_cast<int64_t>(agora - i->second.desde), i->second.morreu});
        corpos_.erase(i); // o jogo leva o corpo velho e devolve o personagem no mesmo lugar
    }

    void Regras::saiu(const std::string& uid, const std::string& nome, double agora)
    {
        const bool lutava = falta(uid, agora) > 0, deixa = ligada_ || agora - desliguei_ < 5;
        combate_.erase(uid), caidos_.erase(uid), online_.erase(uid);
        const bool dele = e_do_servidor();
        const Corpo c = lutava || deixa ? achar(uid, agora) : jogo::corpo(uid);
        const bool ha = c != Corpo::NENHUM && c != Corpo::DESCONHECIDO, nao_sei = c == Corpo::DESCONHECIDO && !dele && (lutava || deixa);
        if (lutava)
        {
            fatos.push_back({Fato::SAIU, uid, nome, "", ha && !dele ? o.corpo_s : 0, ha});
            if (ha || nao_sei) corpos_[uid] = {nome, agora, agora + static_cast<double>(o.corpo_s), dele, c == Corpo::CAIDO, false, 0};
        }
        else if (nao_sei || (ha && !dele && !tirar(uid))) corpos_[uid] = {nome, agora, agora, false, false, false, 0}; // tenta de novo no próximo segundo
        if (ligada_ && combate_.empty()) desliguei_ = agora;
        opcao();
        if (!corpos_.count(uid)) largar(uid);
    }

    void Regras::passo(double agora, const std::map<std::string, Corpo>& personagens)
    {
        for (auto i = combate_.begin(); i != combate_.end();)
        {
            const auto p = personagens.find(i->first);
            const bool levantou = caidos_.count(i->first) && p != personagens.end() && p->second == Corpo::VIVO;
            if (i->second > agora && !levantou) { ++i; continue; }
            fatos.push_back({Fato::ACABOU, i->first, "", levantou ? "morreu" : "tempo", 0, false});
            caidos_.erase(i->first);
            i = combate_.erase(i);
        }
        if (ligada_ && combate_.empty()) desliguei_ = agora;
        opcao();

        // Uma vez, na partida: corpo que ninguém aqui conhece ficou de antes
        std::vector<std::string> l;
        if (!varreu_ && servidor_ >= 0 && jogo::varrer(l))
        {
            varreu_ = true, ++varreduras;
            for (const auto& uid : l)
                if (!online_.count(uid) && !corpos_.count(uid) && !e_do_servidor()) corpos_[uid] = {"", agora, agora, false, false, false, 0};
        }

        for (auto i = corpos_.begin(); i != corpos_.end();)
        {
            const std::string uid = i->first;
            Resto& r = i->second;
            const auto morto = [&] {
                if (r.morreu) return;
                r.morreu = true, r.ate = std::max(r.ate, agora + BOLSA_S);
                fatos.push_back({Fato::MORREU, uid, r.nome, "", static_cast<int64_t>(agora - r.desde), true});
            };
            const bool venceu = !r.sem_prazo && agora >= r.ate;
            const Corpo c = venceu ? achar(uid, agora) : jogo::corpo(uid);
            bool fim = false;
            if (c == Corpo::NENHUM)
            {
                if (!r.sumiu) r.sumiu = agora;
                else if (agora - r.sumiu >= SUMIU_S)
                {
                    if (r.caiu) morto();
                    fim = true;
                }
            }
            else
            {
                r.sumiu = 0;
                if (c == Corpo::CAIDO) r.caiu = true;
                if (c == Corpo::MORTO) r.caiu = true, morto();
                if (venceu && c != Corpo::DESCONHECIDO && !(c == Corpo::CAIDO && agora < r.ate + CHAO_S) && agora >= r.ate && tirar(uid))
                {
                    fatos.push_back({Fato::REMOVIDO, uid, r.nome, r.ate > r.desde ? "tempo" : "sobra", static_cast<int64_t>(agora - r.desde), r.morreu});
                    fim = true;
                }
            }
            i = fim ? corpos_.erase(i) : std::next(i);
            if (fim) largar(uid);
        }
    }
}
