#include "regras.hpp"

#include <algorithm>

namespace logout
{
    namespace
    {
        constexpr double CHAO_S = 180;  // corpo caído na hora do prazo: espera ele morrer de vez, no máximo isto
        constexpr double BOLSA_S = 10;  // corpo morto: tempo de o jogo soltar o que ele solta
        constexpr double SUMIU_S = 3;   // sem corpo: quem está entrando aparece antes disso
        constexpr double RESERVA_S = 60;
    }

    std::map<std::string, int64_t> Regras::lutando() const
    {
        std::map<std::string, int64_t> l;
        for (const auto& uid : online_)
            if (const int64_t f = falta(uid)) l[uid] = f;
        return l;
    }

    void Regras::opcao(double agora)
    {
        const int v = jogo::opcao();
        if (v < 0) return;
        const bool quer = o.ativo && o.corpo && !lutando().empty();
        if (!ligada_)
        {
            servidor_ = v;
            if (quer && v == 0) ligada_ = jogo::por_opcao(true);
        }
        else if (quer) { if (v == 0) jogo::por_opcao(true); }
        else if (desliguei_ = agora; jogo::por_opcao(false)) ligada_ = false;
    }

    void Regras::mudaram(double agora)
    {
        opcao(agora);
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
        if (!ligada_) opcao(agora); // voltou e ainda está em combate
        const auto i = corpos_.find(uid);
        if (i == corpos_.end()) return;
        fatos.push_back({Fato::VOLTOU, uid, i->second.nome, "", static_cast<int64_t>(agora - i->second.desde), i->second.morreu});
        corpos_.erase(i); // o jogo leva o corpo velho e devolve o personagem no mesmo lugar
    }

    void Regras::saiu(const std::string& uid, const std::string& nome, double agora)
    {
        const bool lutava = falta(uid) > 0, deixa = ligada_ || agora - desliguei_ < 5;
        online_.erase(uid);
        const bool dele = e_do_servidor();
        const Corpo c = lutava || deixa ? achar(uid, agora) : jogo::corpo(uid);
        const bool ha = c != Corpo::NENHUM && c != Corpo::DESCONHECIDO, nao_sei = c == Corpo::DESCONHECIDO && !dele && (lutava || deixa);
        if (lutava)
        {
            fatos.push_back({Fato::SAIU, uid, nome, "", ha && !dele ? o.corpo_s : 0, ha});
            if (ha || nao_sei) corpos_[uid] = {nome, agora, agora + static_cast<double>(o.corpo_s), dele, c == Corpo::CAIDO, false, 0};
        }
        else if (nao_sei || (ha && !dele && !tirar(uid))) corpos_[uid] = {nome, agora, agora, false, false, false, 0}; // tenta de novo no próximo segundo
        opcao(agora);
        if (!corpos_.count(uid)) largar(uid);
    }

    void Regras::passo(double agora)
    {
        opcao(agora);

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
