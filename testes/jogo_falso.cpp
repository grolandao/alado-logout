#include "jogo_falso.hpp"

#include <algorithm>

namespace logout::jogo
{
    std::vector<std::string> iniciar() { return jogo_falso()->falta; }
    Golpe em_inimigo(void*, void*) { return jogo_falso()->golpe; }
    Golpe em_pal(void*, void*) { return jogo_falso()->golpe; }
    Golpe em_mim(void*, void**) { return jogo_falso()->golpe; }
    int opcao() { return jogo_falso()->mundo ? jogo_falso()->opcao : -1; }
    bool por_opcao(bool l)
    {
        if (!jogo_falso()->mundo) return false;
        ++jogo_falso()->trocas;
        return jogo_falso()->opcao = l, true;
    }
    bool conhecer(const std::string& uid, void*) { return jogo_falso()->conhecidos.insert(uid), true; }
    void esquecer(const std::string& uid) { jogo_falso()->conhecidos.erase(uid); }
    Corpo personagem(void* uid)
    {
        const auto i = uid ? jogo_falso()->personagens.find(static_cast<const char*>(uid)) : jogo_falso()->personagens.end();
        return i == jogo_falso()->personagens.end() ? Corpo::NENHUM : i->second;
    }
    Corpo corpo(const std::string& uid)
    {
        if (!jogo_falso()->mundo || !jogo_falso()->conhecidos.count(uid)) return Corpo::DESCONHECIDO;
        const auto i = jogo_falso()->corpos.find(uid);
        return i == jogo_falso()->corpos.end() ? Corpo::NENHUM : i->second;
    }
    bool remover(const std::string& uid)
    {
        if (jogo_falso()->presos.count(uid)) return false;
        if (jogo_falso()->corpos.erase(uid)) jogo_falso()->removidos.push_back(uid);
        return true;
    }
    bool varrer(std::vector<std::string>& l)
    {
        if (!jogo_falso()->mundo) return false;
        ++jogo_falso()->varreduras;
        for (const auto& [uid, c] : jogo_falso()->corpos) l.push_back(uid), jogo_falso()->conhecidos.insert(uid);
        return true;
    }
}
