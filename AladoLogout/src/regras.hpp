// A opção do jogo que deixa o corpo de quem sai, e o prazo de cada corpo. Fala com o jogo só por jogo.hpp,
// e com o resto do módulo pela fila de fatos: por isso os testes trocam o jogo por um de mentira.
#pragma once

#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "jogo.hpp"

namespace logout
{
    struct Opcoes
    {
        bool ativo = true, corpo = true;
        int64_t corpo_s = 60;
    };

    // O que aconteceu, para o main avisar, emitir e registrar
    struct Fato
    {
        enum Tipo { SAIU, VOLTOU, MORREU, REMOVIDO } tipo;
        std::string uid, nome, motivo;
        int64_t tempo = 0;       // SAIU: o prazo do corpo, 0 = até a pessoa voltar; VOLTOU: há quanto tempo saiu
        bool com_corpo = false;  // SAIU: ficou corpo. VOLTOU e REMOVIDO: o corpo tinha morrido
    };

    class Regras
    {
      public:
        Opcoes o;
        std::deque<Fato> fatos;
        std::function<int64_t(const std::string&)> combate; // segundos que faltam, pelo alado-pvp; 0 = fora de combate. Responde também por quem acabou de sair

        void entrou(const std::string& uid, double agora);
        void saiu(const std::string& uid, const std::string& nome, double agora);
        void mudou_o_combate(double agora) { opcao(agora); } // dentro do próprio golpe: quem apanhou pode sair neste segundo
        void passo(double agora);   // uma vez por segundo
        void mudaram(double agora); // depois de trocar as opções

        int64_t falta(const std::string& uid) const { return o.ativo && combate ? combate(uid) : 0; }
        bool no_servidor(const std::string& uid) const { return online_.count(uid) > 0; }
        std::map<std::string, int64_t> lutando() const; // quem está no servidor e em combate, e quanto falta

        struct Resto { std::string nome; double desde = 0, ate = 0; bool sem_prazo = false, caiu = false, morreu = false; double sumiu = 0; };
        const std::map<std::string, Resto>& corpos() const { return corpos_; }
        bool e_do_servidor() const { return !ligada_ && servidor_ == 1; } // o dono do servidor já deixa o corpo de todo mundo
        int servidor() const { return servidor_; }
        bool ligada() const { return ligada_; }
        bool varreu() const { return varreu_; }
        uint64_t removidos = 0, varreduras = 0;

      private:
        void opcao(double agora);
        Corpo achar(const std::string& uid, double agora);
        bool tirar(const std::string& uid);
        void largar(const std::string& uid) { if (!online_.count(uid)) jogo::esquecer(uid); }

        std::set<std::string> online_;
        std::map<std::string, Resto> corpos_;
        bool ligada_ = false, varreu_ = false; // ligada_: fomos nós que ligamos a opção
        int servidor_ = -1;                    // como o servidor quer a opção: a última vez que a vimos sem mexer
        double desliguei_ = -1e9, reserva_ = -1e9;
    };
}
