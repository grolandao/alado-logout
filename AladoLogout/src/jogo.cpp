// Regras (em C++ não há pcall: ponteiro errado derruba o servidor): posição de campo só pelo nome, perguntada ao jogo na partida;
// vivo() em todo ponteiro lido de um campo; nenhum objeto do jogo usado depois sem conferir de novo.
#include "jogo.hpp"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>

#include <Unreal/CoreUObject/UObject/Class.hpp>
#include <Unreal/FProperty.hpp>
#include <Unreal/NameTypes.hpp>
#include <Unreal/Property/FBoolProperty.hpp>
#include <Unreal/UClass.hpp>
#include <Unreal/UFunctionStructs.hpp>
#include <Unreal/UObject.hpp>
#include <Unreal/UObjectArray.hpp>
#include <Unreal/UObjectGlobals.hpp>

namespace logout::jogo
{
    using namespace RC::Unreal;

    namespace
    {
        struct Guid { uint32_t a, b, c, d; };
        struct Numero { Guid jogador, individuo; };       // o começo de FPalInstanceID; depois vem um texto, que fica vazio
        struct Vindo { Numero n; uint8_t texto[16]; };    // FPalInstanceID inteiro

        bool e_este(UObject* o, int32_t i) // sem tocar no objeto: ele pode já não existir
        {
            if (!o || i < 0 || i >= FUObjectArray::GetNumElements()) return false;
            auto* item = FUObjectArray::IndexToObject(i);
            return item && item->GetUObject() == o && FUObjectArray::IsValid(item, false);
        }
        bool vivo(UObject* o) { return o && e_este(o, o->GetInternalIndex()); }
        template <typename T>
        T ler(void* base, int32_t pos, T senao)
        {
            return base && pos >= 0 ? *reinterpret_cast<T*>(static_cast<uint8_t*>(base) + pos) : senao;
        }
        UObject* apontado(void* base, int32_t pos) // o objeto que um campo guarda, só se ainda existe
        {
            UObject* o = ler<UObject*>(base, pos, nullptr);
            return vivo(o) ? o : nullptr;
        }

        struct P
        {
            UClass *estado, *controle, *peao, *personagem, *pal, *montador, *ausente; // ausente: quem controla o corpo de quem saiu
            int32_t uid, numero, controle_estado, controle_peao, peao_estado, peao_controle, dono, instigador, parametros, treinador, ausente_uid;
            UFunction *componente, *montado, *montaria, *em_mim;
            int32_t c_classe, c_volta, m_volta, r_volta, info, otomo, info_atacante;
            FBoolProperty *e_corpo, *opcao;
            UObject* util;
            UFunction *opcoes, *gerente, *ficha, *ator, *numero_do_ator, *destruir, *morto, *caido;
            int32_t o_mundo, o_volta, g_mundo, g_volta, f_numero, f_volta, a_volta, n_ator, n_volta, opcoes_mundo, morto_volta, caido_volta;
        } p{};

        bool e(UObject* o, UClass* c) { return o && c && o->IsA(c); }

        // Chama uma função do jogo com no máximo um parâmetro e devolve o valor dela
        template <typename V, typename E = void*>
        V chamar(UObject* o, UFunction* f, int32_t volta, int32_t entrada = -1, E valor = E{})
        {
            alignas(16) uint8_t b[160] = {};
            if (!vivo(o) || !f || volta < 0 || f->GetStructureSize() > static_cast<int32_t>(sizeof(b)) || volta + sizeof(V) > sizeof(b) || entrada + static_cast<int32_t>(sizeof(E)) > static_cast<int32_t>(sizeof(b))) return V{};
            if (entrada >= 0) std::memcpy(b + entrada, &valor, sizeof(valor));
            o->ProcessEvent(f, b);
            V v{};
            std::memcpy(&v, b + volta, sizeof(V));
            return v;
        }

        // --- De quem é ---------------------------------------------------------------------------------------------------

        UObject* estado_do_controle(UObject* c)
        {
            UObject* r = e(c, p.controle) ? apontado(c, p.controle_estado) : nullptr;
            return e(r, p.estado) ? r : nullptr;
        }
        UObject* estado_do_peao(UObject* o) // o corpo a pé, ou a montaria que o jogador controla
        {
            if (!e(o, p.peao)) return nullptr;
            UObject* r = apontado(o, p.peao_estado);
            return r ? (e(r, p.estado) ? r : nullptr) : estado_do_controle(apontado(o, p.dono));
        }
        UObject* treinador(UObject* pal) // o corpo do dono de um Pal que está fora da esfera ou é montaria. Pal de base não tem
        {
            if (!e(pal, p.pal) || e(pal, p.personagem)) return nullptr;
            UObject* c = apontado(pal, p.parametros);
            return c ? apontado(c, p.treinador) : nullptr;
        }
        // Montado, o corpo do jogador fica sem PlayerState: quem sabe é a montaria
        UObject* estado_do_montado(UObject* corpo)
        {
            if (!e(corpo, p.personagem) || !p.montador || p.c_classe < 0) return nullptr;
            UObject* c = chamar<UObject*>(corpo, p.componente, p.c_volta, p.c_classe, p.montador);
            if (!vivo(c) || !chamar<bool>(c, p.montado, p.m_volta)) return nullptr;
            UObject* m = chamar<UObject*>(c, p.montaria, p.r_volta);
            if (!vivo(m)) return nullptr;
            if (UObject* r = estado_do_peao(m)) return r;
            return estado_do_peao(treinador(m));
        }
        UObject* estado_do_corpo(UObject* corpo)
        {
            UObject* r = estado_do_peao(corpo);
            return r ? r : estado_do_montado(corpo);
        }

        // Quem responde por um golpe: o jogador, o dono do Pal, ou o dono do projétil (Instigator, depois Owner)
        struct Autor { UObject* estado = nullptr; bool jogador = false, com_dono = false, bicho = false; };
        Autor responsavel(UObject* quem)
        {
            for (int i = 0; vivo(quem) && i < 3; ++i)
            {
                if (e(quem, p.personagem)) return {estado_do_corpo(quem), true, true, false};
                if (e(quem, p.pal))
                {
                    if (UObject* r = estado_do_peao(quem)) return {r, false, true, false};
                    UObject* t = treinador(quem);
                    return {estado_do_corpo(t), false, t != nullptr, t == nullptr};
                }
                UObject* acima = apontado(quem, p.instigador);
                quem = acima ? acima : apontado(quem, p.dono);
            }
            return {};
        }

        std::string texto(const Guid& g)
        {
            if (!(g.a | g.b | g.c | g.d)) return {};
            char t[33];
            std::snprintf(t, sizeof(t), "%08X%08X%08X%08X", g.a, g.b, g.c, g.d);
            return t;
        }
        std::string uid_de(UObject* estado) { return texto(ler<Guid>(estado, p.uid, Guid{})); }

        // --- O mundo e os corpos -------------------------------------------------------------------------------------------

        // O GameState dura a partida inteira. Procurar custa caro: guarda, confere antes de usar e não insiste
        UObject* mundo()
        {
            static UObject* g = nullptr;
            static int32_t onde = -1;
            static std::chrono::steady_clock::time_point proxima{};
            if (e_este(g, onde)) return g;
            g = nullptr;
            const auto agora = std::chrono::steady_clock::now();
            if (agora < proxima) return nullptr;
            proxima = agora + std::chrono::seconds(5);
            UObject* achado = UObjectGlobals::FindFirstOf(STR("PalGameStateInGame"));
            if (!vivo(achado)) return nullptr;
            onde = achado->GetInternalIndex();
            return g = achado;
        }
        void* opcoes_do_mundo() // o que o jogo consulta na hora em que alguém sai
        {
            UObject* m = mundo();
            UObject* s = m ? chamar<UObject*>(p.util, p.opcoes, p.o_volta, p.o_mundo, m) : nullptr;
            return vivo(s) ? reinterpret_cast<uint8_t*>(s) + p.opcoes_mundo : nullptr;
        }

        std::map<std::string, Numero> g_numeros;

        // O corpo só é de quem saiu se o jogo o marcou assim e se quem o controla é o PalLogoutPlayerController daquele uid
        UObject* controle_do_corpo(UObject* c)
        {
            if (!e(c, p.personagem) || !p.e_corpo->GetPropertyValueInContainer(c)) return nullptr;
            UObject* k = apontado(c, p.peao_controle);
            return e(k, p.ausente) ? k : nullptr;
        }
        UObject* corpo_de(const std::string& uid, bool& sei)
        {
            sei = false;
            const auto n = g_numeros.find(uid);
            UObject* m = n == g_numeros.end() ? nullptr : mundo();
            if (!m) return nullptr;
            UObject* gerente = chamar<UObject*>(p.util, p.gerente, p.g_volta, p.g_mundo, m);
            UObject* ficha = chamar<UObject*, Numero>(gerente, p.ficha, p.f_volta, p.f_numero, n->second);
            if (!vivo(ficha)) return nullptr;
            sei = true;
            UObject* c = chamar<UObject*>(ficha, p.ator, p.a_volta);
            UObject* k = vivo(c) ? controle_do_corpo(c) : nullptr;
            return k && texto(ler<Guid>(k, p.ausente_uid, Guid{})) == uid ? c : nullptr;
        }
        Corpo estado_de(UObject* c)
        {
            UObject* x = apontado(c, p.parametros);
            if (!x) return Corpo::VIVO;
            if (chamar<bool>(x, p.caido, p.caido_volta)) return Corpo::CAIDO;
            return chamar<bool>(x, p.morto, p.morto_volta) ? Corpo::MORTO : Corpo::VIVO;
        }
    }

    std::vector<std::string> iniciar()
    {
        std::vector<std::string> falta;
        const auto nome = [](const char16_t* c) { std::string r; for (; *c; ++c) r += static_cast<char>(*c); return r; };
        const auto achar = [&]<typename T>(T*& onde, const char16_t* caminho) {
            onde = UObjectGlobals::StaticFindObject<T*>(nullptr, nullptr, caminho);
            if (!onde) falta.push_back(nome(caminho));
        };
        const auto pos = [&](int32_t& onde, UStruct* dono, const char16_t* campo) {
            auto* q = dono ? dono->GetPropertyByNameInChain(campo) : nullptr;
            onde = q ? q->GetOffset_Internal() : -1;
            if (!q) falta.push_back(nome(campo));
        };
        const auto sim_nao = [&](FBoolProperty*& onde, UStruct* dono, const char16_t* campo) {
            onde = dono ? CastField<FBoolProperty>(dono->GetPropertyByNameInChain(campo)) : nullptr;
            if (!onde) falta.push_back(nome(campo));
        };
        achar(p.estado, u"/Script/Pal.PalPlayerState");
        achar(p.controle, u"/Script/Engine.Controller");
        achar(p.peao, u"/Script/Engine.Pawn");
        achar(p.personagem, u"/Script/Pal.PalPlayerCharacter");
        achar(p.pal, u"/Script/Pal.PalCharacter");
        achar(p.montador, u"/Script/Pal.PalRiderComponent");
        achar(p.ausente, u"/Script/Pal.PalLogoutPlayerController");
        pos(p.uid, p.estado, u"PlayerUId");
        pos(p.numero, p.estado, u"IndividualHandleId");
        pos(p.controle_estado, p.controle, u"PlayerState");
        pos(p.controle_peao, p.controle, u"Pawn");
        pos(p.peao_estado, p.peao, u"PlayerState");
        pos(p.peao_controle, p.peao, u"Controller");
        pos(p.dono, p.peao, u"Owner");
        pos(p.instigador, p.peao, u"Instigator");
        pos(p.parametros, p.pal, u"CharacterParameterComponent");
        pos(p.ausente_uid, p.ausente, u"PlayerUId");
        sim_nao(p.e_corpo, p.personagem, u"bIsLogoutPlayer");
        UClass* c = nullptr;
        achar(c, u"/Script/Pal.PalCharacterParameterComponent");
        pos(p.treinador, c, u"Trainer");

        achar(p.componente, u"/Script/Engine.Actor:GetComponentByClass");
        pos(p.c_classe, p.componente, u"ComponentClass");
        pos(p.c_volta, p.componente, u"ReturnValue");
        achar(p.montado, u"/Script/Pal.PalRiderComponent:IsRiding");
        pos(p.m_volta, p.montado, u"ReturnValue");
        achar(p.montaria, u"/Script/Pal.PalRiderComponent:GetRindingActor"); // escrito assim no jogo
        pos(p.r_volta, p.montaria, u"ReturnValue");
        achar(p.em_mim, u"/Script/Pal.PalPlayerController:DamageReactionComponent_ProcessDamage_ToServer_ToSelfPlayer");
        pos(p.info, p.em_mim, u"Info");
        pos(p.otomo, p.em_mim, u"DefenderOtomo");
        UStruct* s = nullptr;
        achar(s, u"/Script/Pal.PalDamageInfo");
        pos(p.info_atacante, s, u"Attacker");

        achar(p.util, u"/Script/Pal.Default__PalUtility");
        achar(p.opcoes, u"/Script/Pal.PalUtility:GetOptionSubsystem");
        pos(p.o_mundo, p.opcoes, u"WorldContextObject");
        pos(p.o_volta, p.opcoes, u"ReturnValue");
        achar(c, u"/Script/Pal.PalOptionSubsystem");
        pos(p.opcoes_mundo, c, u"OptionWorldSettings");
        achar(s, u"/Script/Pal.PalOptionWorldSettings");
        sim_nao(p.opcao, s, u"bExistPlayerAfterLogout");
        achar(p.gerente, u"/Script/Pal.PalUtility:GetCharacterManager");
        pos(p.g_mundo, p.gerente, u"WorldContextObject");
        pos(p.g_volta, p.gerente, u"ReturnValue");
        achar(p.ficha, u"/Script/Pal.PalCharacterManager:GetIndividualHandle");
        pos(p.f_numero, p.ficha, u"ID");
        pos(p.f_volta, p.ficha, u"ReturnValue");
        achar(p.ator, u"/Script/Pal.PalIndividualCharacterHandle:TryGetIndividualActor");
        pos(p.a_volta, p.ator, u"ReturnValue");
        achar(p.numero_do_ator, u"/Script/Pal.PalUtility:GetIndividualIDByActor");
        pos(p.n_ator, p.numero_do_ator, u"Actor");
        pos(p.n_volta, p.numero_do_ator, u"ReturnValue");
        achar(s, u"/Script/Pal.PalInstanceID");
        if (s && s->GetStructureSize() != static_cast<int32_t>(sizeof(Vindo))) falta.push_back("PalInstanceID do tamanho de antes");
        achar(p.destruir, u"/Script/Engine.Actor:K2_DestroyActor");
        achar(p.morto, u"/Script/Pal.PalCharacterParameterComponent:IsDead");
        pos(p.morto_volta, p.morto, u"ReturnValue");
        achar(p.caido, u"/Script/Pal.PalCharacterParameterComponent:IsDying");
        pos(p.caido_volta, p.caido, u"ReturnValue");
        return falta;
    }

    Golpe em_inimigo(void* controle, void* defensor)
    {
        UObject* v = static_cast<UObject*>(defensor);
        if (!vivo(v)) return {};
        const Autor d = responsavel(v);
        return {d.com_dono, d.bicho, uid_de(estado_do_controle(static_cast<UObject*>(controle))), uid_de(d.estado)};
    }

    Golpe em_pal(void* controle, void* defensor) { return em_inimigo(controle, defensor); }

    Golpe em_mim(void* controle, void** otomo)
    {
        if (!otomo || p.otomo < 0 || p.info < 0 || p.info_atacante < 0) return {};
        uint8_t* parametros = reinterpret_cast<uint8_t*>(otomo) - p.otomo;
        const Autor a = responsavel(apontado(parametros + p.info, p.info_atacante));
        if (a.jogador) return {}; // ele mesmo, ou outro jogador: esse golpe também vem pelo ToEnemyPlayer
        return {a.com_dono, a.bicho, uid_de(a.estado), uid_de(estado_do_controle(static_cast<UObject*>(controle)))};
    }

    int opcao()
    {
        void* o = opcoes_do_mundo();
        return o ? p.opcao->GetPropertyValueInContainer(o) : -1;
    }

    bool por_opcao(bool ligada)
    {
        void* o = opcoes_do_mundo();
        if (!o) return false;
        p.opcao->SetPropertyValueInContainer(o, ligada);
        return p.opcao->GetPropertyValueInContainer(o) == ligada;
    }

    bool conhecer(const std::string& uid, void* playerstate)
    {
        UObject* s = static_cast<UObject*>(playerstate);
        if (!vivo(s) || !e(s, p.estado)) return false;
        const Numero n = ler<Numero>(s, p.numero, Numero{});
        if (texto(n.individuo).empty()) return false; // o personagem ainda não nasceu
        g_numeros[uid] = n;
        return true;
    }
    void esquecer(const std::string& uid) { g_numeros.erase(uid); }

    Corpo personagem(void* corpo)
    {
        UObject* c = static_cast<UObject*>(corpo);
        if (!vivo(c)) return Corpo::NENHUM;
        return e(c, p.personagem) ? estado_de(c) : Corpo::VIVO; // montado: quem o jogador controla é o Pal
    }

    Corpo corpo(const std::string& uid)
    {
        bool sei = false;
        UObject* c = corpo_de(uid, sei);
        return c ? estado_de(c) : sei ? Corpo::NENHUM : Corpo::DESCONHECIDO;
    }

    bool remover(const std::string& uid)
    {
        bool sei = false;
        UObject* c = corpo_de(uid, sei);
        if (!c) return sei;
        UObject* k = controle_do_corpo(c);
        const int32_t onde = k ? k->GetInternalIndex() : -1;
        alignas(16) uint8_t nada[32] = {};
        c->ProcessEvent(p.destruir, nada);
        if (e_este(k, onde)) k->ProcessEvent(p.destruir, nada); // o jogo pode já ter levado os dois
        return corpo_de(uid, sei) == nullptr;
    }

    bool varrer(std::vector<std::string>& uids)
    {
        if (!mundo()) return false;
        std::vector<UObject*> l;
        UObjectGlobals::FindAllOf(STR("PalLogoutPlayerController"), l);
        for (UObject* k : l)
        {
            if (!vivo(k) || !e(k, p.ausente)) continue;
            const std::string uid = texto(ler<Guid>(k, p.ausente_uid, Guid{}));
            UObject* c = apontado(k, p.controle_peao);
            if (uid.empty() || !c || controle_do_corpo(c) != k) continue;
            const Vindo v = chamar<Vindo>(p.util, p.numero_do_ator, p.n_volta, p.n_ator, c);
            if (texto(v.n.individuo).empty()) continue;
            g_numeros[uid] = v.n;
            uids.push_back(uid);
        }
        return true;
    }
}
