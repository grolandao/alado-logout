// O jogo de mentira: jogo_falso.cpp entra no lugar de jogo.cpp e pergunta tudo ao teste, por esta tabela.
#pragma once

#include <map>
#include <set>
#include <string>
#include <vector>

#include "../AladoLogout/src/jogo.hpp"

struct JogoFalso
{
    std::vector<std::string> falta;
    bool mundo = true;       // false = ainda não carregou
    bool opcao = false;      // bExistPlayerAfterLogout
    int trocas = 0;          // quantas vezes a opção foi escrita
    std::map<std::string, logout::Corpo> corpos;              // de quem saiu
    std::set<std::string> conhecidos, presos;                 // presos: corpo que o jogo não deixa tirar
    std::vector<std::string> removidos;
    int varreduras = 0;

    // Alguém sai: o jogo olha a opção nesse instante, como no de verdade
    void sai(const std::string& uid, logout::Corpo estado = logout::Corpo::VIVO)
    {
        if (opcao && estado != logout::Corpo::NENHUM) corpos[uid] = estado;
    }
    void entra(const std::string& uid) { corpos.erase(uid); } // o jogo leva o corpo velho
};
extern "C" JogoFalso* jogo_falso();
