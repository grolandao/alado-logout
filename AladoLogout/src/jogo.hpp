// O que o módulo lê e muda no jogo. Nenhum ponteiro sai daqui: quem está fora só conhece uid e estado.
#pragma once

#include <string>
#include <vector>

namespace logout
{
    enum class Corpo { DESCONHECIDO, NENHUM, VIVO, CAIDO, MORTO }; // CAIDO: sem vida, ainda no chão esperando
}

namespace logout::jogo
{
    std::vector<std::string> iniciar(); // o que falta nesta versão do jogo; vazio = tudo achado

    // Quem está nos dois lados de um golpe. Vazio = não dá para saber, ou não é de ninguém
    struct Golpe
    {
        bool jogadores = false; // dos dois lados há um jogador ou o Pal de um
        bool selvagem = false;  // de um dos lados, um bicho sem dono
        std::string atacante, vitima;
    };
    Golpe em_inimigo(void* controle, void* defensor); // o jogador feriu outro
    Golpe em_pal(void* controle, void* defensor);     // o jogador feriu um Pal
    Golpe em_mim(void* controle, void** otomo);       // um Pal feriu o jogador, ou o Pal dele

    // bExistPlayerAfterLogout: 1 ligada, 0 desligada, -1 o mundo ainda não carregou
    int opcao();
    bool por_opcao(bool ligada);

    // O personagem de quem está no servidor é lembrado pelo número dele no save, e não por ponteiro
    bool conhecer(const std::string& uid, void* playerstate);
    void esquecer(const std::string& uid);

    Corpo personagem(void* corpo);       // o estado de quem está no servidor
    Corpo corpo(const std::string& uid); // o corpo que ficou de quem saiu. DESCONHECIDO = não sei qual é o personagem
    bool remover(const std::string& uid); // false = o corpo continua lá
    // Todos os corpos do mundo, com o dono de cada um. Olha todos os objetos do jogo: só na partida e como reserva
    bool varrer(std::vector<std::string>& uids);
}
