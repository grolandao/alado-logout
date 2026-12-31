// Quem está em combate, a opção do jogo que deixa o corpo de quem sai, e o prazo de cada corpo. Fala com o jogo só por jogo.hpp,
// e com o resto do módulo pela fila de fatos: por isso os testes trocam o jogo por um de mentira.
#pragma once

#include <cstdint>
#include <deque>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "jogo.hpp"

namespace logout
{
    struct Opcoes
    {
        bool ativo = true, selvagens = false, corpo = true;
        int64_t combate_s = 60, corpo_s = 60;
    };

    // O que aconteceu, para o main avisar, emitir e registrar
    struct Fato
    {
        enum Tipo { ENTROU, ACABOU, SAIU, VOLTOU, MORREU, REMOVIDO } tipo;
        std::string uid, nome, motivo;
        int64_t tempo = 0;       // ENTROU: o combate; SAIU: o prazo do corpo, 0 = até a pessoa voltar; VOLTOU: há quanto tempo saiu
        bool com_corpo = false;  // SAIU: ficou corpo. VOLTOU e REMOVIDO: o corpo tinha morrido
    };

    class Regras
    {
      public:
        Opcoes o;
        std::deque<Fato> fatos;

        void entrou(const std::string& uid, double agora);
        void saiu(const std::string& uid, const std::string& nome, double agora);
        void morreu(const std::string& uid) { if (combate_.count(uid)) caidos_.insert(uid); }
        void golpe(const jogo::Golpe& g, double agora);
        void passo(double agora, const std::map<std::string, Corpo>& personagens); // uma vez por segundo; personagens: os de quem morreu
        void mudaram(double agora);                                                // depois de trocar as opções

        int64_t falta(const std::string& uid, double agora) const; // 0 = fora de combate
        bool no_servidor(const std::string& uid) const { return online_.count(uid) > 0; }
        const std::map<std::string, double>& combate() const { return combate_; }
        const std::set<std::string>& caidos() const { return caidos_; }

        struct Resto { std::string nome; double desde = 0, ate = 0; bool sem_prazo = false, caiu = false, morreu = false; double sumiu = 0; };
        const std::map<std::string, Resto>& corpos() const { return corpos_; }
        bool e_do_servidor() const { return !ligada_ && servidor_ == 1; } // o dono do servidor já deixa o corpo de todo mundo
        int servidor() const { return servidor_; }
        bool ligada() const { return ligada_; }
        bool varreu() const { return varreu_; }
        uint64_t golpes = 0, sem_dono = 0, removidos = 0, varreduras = 0;

      private:
        void opcao();
        Corpo achar(const std::string& uid, double agora);
        bool tirar(const std::string& uid);
        void largar(const std::string& uid) { if (!online_.count(uid)) jogo::esquecer(uid); }

        std::map<std::string, double> combate_; // uid -> quando acaba
        std::set<std::string> online_, caidos_;
        std::map<std::string, Resto> corpos_;
        bool ligada_ = false, varreu_ = false; // ligada_: fomos nós que ligamos a opção
        int servidor_ = -1;                    // como o servidor quer a opção: a última vez que a vimos sem mexer
        double desliguei_ = -1e9, reserva_ = -1e9;
    };
}
