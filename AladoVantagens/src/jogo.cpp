// Regras (em C++ não há pcall: ponteiro errado derruba o servidor): posição de campo só pelo nome, perguntada ao jogo na partida;
// vivo() em todo ponteiro lido de um campo; nenhum objeto do jogo guardado de uma chamada para a outra.
#include "jogo.hpp"

#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>

#include <Unreal/CoreUObject/UObject/Class.hpp>
#include <Unreal/FProperty.hpp>
#include <Unreal/NameTypes.hpp>
#include <Unreal/UClass.hpp>
#include <Unreal/UFunctionStructs.hpp>
#include <Unreal/UObject.hpp>
#include <Unreal/UObjectArray.hpp>
#include <Unreal/UObjectGlobals.hpp>

namespace vantagens::jogo
{
    using namespace RC::Unreal;

    namespace
    {
        struct Guid { uint32_t a, b, c, d; };
        struct Lista { uint8_t* dados; int32_t quantos, cabem; }; // TArray
        struct Marca { Guid id; double lugar[3]; int32_t icone; Guid dono; uint8_t fim[4]; }; // FPalGuildMarkerData
        static_assert(sizeof(Marca) == 0x40 && offsetof(Marca, lugar) == 0x10 && offsetof(Marca, icone) == 0x28 && offsetof(Marca, dono) == 0x2C);

        bool vivo(UObject* o)
        {
            if (!o) return false;
            const int32_t i = o->GetInternalIndex();
            if (i < 0 || i >= FUObjectArray::GetNumElements()) return false;
            auto* item = FUObjectArray::IndexToObject(i);
            return item && item->GetUObject() == o && FUObjectArray::IsValid(item, false);
        }
        template <typename T>
        T ler(const void* base, int32_t pos, T senao)
        {
            return base && pos >= 0 ? *reinterpret_cast<const T*>(static_cast<const uint8_t*>(base) + pos) : senao;
        }
        UObject* apontado(const void* base, int32_t pos) // o objeto que um campo guarda, só se ainda existe
        {
            UObject* o = ler<UObject*>(base, pos, nullptr);
            return vivo(o) ? o : nullptr;
        }

        struct P
        {
            UClass *ator, *componente_de_ator, *estado, *controle, *peao, *personagem, *pal, *montador, *ausente; // ausente: quem controla o corpo de quem saiu
            int32_t uid, dono, instigador, raiz, controle_estado, peao_estado, peao_controle, parametros, treinador, ausente_uid, pai, lugar;
            UFunction *componente, *montado, *montaria, *em_mim, *morto, *caido;
            int32_t c_classe, c_volta, m_volta, r_volta, info, otomo, info_atacante, morto_volta, caido_volta;
            int32_t individuo, g_volta;
            UFunction* grupo;
            int32_t morto_atacante, morto_tam, viagem, indo_volta;
            UFunction* indo;
            UObject* util;
            UFunction *gerente, *por, *mudar, *tirar;
            int32_t g_mundo, g_saida, mapa, concreto, transformada, bolsa_dono, guilda, marcas;
            UClass *bolsa, *classe_guilda;
            int32_t por_id, por_dado, mudar_id, mudar_dado, tirar_id;
        } p{};

        bool e(UObject* o, UClass* c) { return o && c && o->IsA(c); }

        // Chama uma função do jogo com no máximo um objeto de entrada e devolve o valor dela
        template <typename V>
        V chamar(UObject* o, UFunction* f, int32_t volta, int32_t entrada = -1, void* valor = nullptr)
        {
            alignas(16) uint8_t b[128] = {};
            if (!vivo(o) || !f || volta < 0 || f->GetStructureSize() > static_cast<int32_t>(sizeof(b)) || volta + sizeof(V) > sizeof(b)) return V{};
            if (entrada >= 0) std::memcpy(b + entrada, &valor, sizeof(valor));
            o->ProcessEvent(f, b);
            V v{};
            std::memcpy(&v, b + volta, sizeof(V));
            return v;
        }

        std::string texto(const Guid& g)
        {
            if (!(g.a | g.b | g.c | g.d)) return {};
            char t[33];
            std::snprintf(t, sizeof(t), "%08X%08X%08X%08X", g.a, g.b, g.c, g.d);
            return t;
        }
        std::string uid_de(UObject* estado) { return texto(ler<Guid>(estado, p.uid, Guid{})); }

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
            if (!e(corpo, p.personagem)) return nullptr;
            UObject* c = chamar<UObject*>(corpo, p.componente, p.c_volta, p.c_classe, p.montador);
            if (!vivo(c) || !chamar<bool>(c, p.montado, p.m_volta)) return nullptr;
            UObject* m = chamar<UObject*>(c, p.montaria, p.r_volta);
            if (!vivo(m)) return nullptr;
            UObject* r = estado_do_peao(m);
            return r ? r : estado_do_peao(treinador(m));
        }
        std::string dono_do_corpo(UObject* corpo)
        {
            if (!corpo) return {};
            UObject* r = estado_do_peao(corpo);
            if (!r) r = estado_do_montado(corpo);
            if (r) return uid_de(r);
            UObject* k = e(corpo, p.peao) ? apontado(corpo, p.peao_controle) : nullptr; // quem saiu do jogo e deixou o corpo
            return e(k, p.ausente) ? texto(ler<Guid>(k, p.ausente_uid, Guid{})) : std::string();
        }

        // Quem responde por um golpe: o jogador, o dono do Pal, ou o dono do projétil (Instigator, depois Owner)
        struct Autor { std::string uid; bool jogador = false, com_dono = false; UObject* pal = nullptr; };
        Autor responsavel(UObject* quem)
        {
            for (int i = 0; vivo(quem) && i < 3; ++i)
            {
                if (e(quem, p.personagem)) return {dono_do_corpo(quem), true, true, nullptr};
                if (e(quem, p.pal))
                {
                    if (UObject* r = estado_do_peao(quem)) return {uid_de(r), false, true, quem};
                    UObject* t = treinador(quem);
                    return {dono_do_corpo(t), false, t != nullptr, quem};
                }
                UObject* acima = e(quem, p.ator) ? apontado(quem, p.instigador) : nullptr;
                quem = acima ? acima : e(quem, p.ator) ? apontado(quem, p.dono) : nullptr;
            }
            return {};
        }
        std::string grupo_do_pal(UObject* pal)
        {
            UObject* c = e(pal, p.pal) ? apontado(pal, p.parametros) : nullptr;
            UObject* i = c ? apontado(c, p.individuo) : nullptr;
            return i ? texto(chamar<Guid>(i, p.grupo, p.g_volta)) : std::string();
        }
    }

    Achado iniciar()
    {
        Achado r;
        bool certo = true, lugar = false, vida = false, viagem = false;
        const auto faltou = [&](std::string n) { r.falta.push_back(std::move(n)), certo = false; };
        const auto nome = [](const char16_t* c) { std::string s; for (; *c; ++c) s += static_cast<char>(*c); return s; };
        const auto achar = [&]<typename T>(T*& onde, const char16_t* caminho) {
            onde = UObjectGlobals::StaticFindObject<T*>(nullptr, nullptr, caminho);
            if (!onde) faltou(nome(caminho));
        };
        const auto pos = [&](int32_t& onde, UStruct* dono, const char16_t* qual) {
            auto* q = dono ? dono->GetPropertyByNameInChain(qual) : nullptr;
            onde = q ? q->GetOffset_Internal() : -1;
            if (!q) faltou(nome(qual));
        };
        const auto grupo = [&](bool& onde) { onde = certo, certo = true; };
        UClass* c = nullptr;
        UStruct* s = nullptr;

        achar(p.ator, u"/Script/Engine.Actor");
        achar(p.componente_de_ator, u"/Script/Engine.ActorComponent");
        achar(p.estado, u"/Script/Pal.PalPlayerState");
        achar(p.controle, u"/Script/Engine.Controller");
        achar(p.peao, u"/Script/Engine.Pawn");
        achar(p.personagem, u"/Script/Pal.PalPlayerCharacter");
        achar(p.pal, u"/Script/Pal.PalCharacter");
        achar(p.montador, u"/Script/Pal.PalRiderComponent");
        achar(p.ausente, u"/Script/Pal.PalLogoutPlayerController");
        pos(p.uid, p.estado, u"PlayerUId");
        pos(p.dono, p.ator, u"Owner");
        pos(p.instigador, p.ator, u"Instigator");
        pos(p.controle_estado, p.controle, u"PlayerState");
        pos(p.peao_estado, p.peao, u"PlayerState");
        pos(p.peao_controle, p.peao, u"Controller");
        pos(p.parametros, p.pal, u"CharacterParameterComponent");
        pos(p.ausente_uid, p.ausente, u"PlayerUId");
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
        achar(s, u"/Script/Pal.PalDamageInfo");
        pos(p.info_atacante, s, u"Attacker");
        grupo(r.golpes);

        pos(p.individuo, c, u"IndividualParameter");
        achar(p.grupo, u"/Script/Pal.PalIndividualCharacterParameter:GetGroupId");
        pos(p.g_volta, p.grupo, u"ReturnValue");
        grupo(r.base);

        pos(p.raiz, p.ator, u"RootComponent");
        achar(c, u"/Script/Engine.SceneComponent");
        pos(p.pai, c, u"AttachParent");
        pos(p.lugar, c, u"RelativeLocation");
        grupo(lugar);

        achar(p.morto, u"/Script/Pal.PalCharacterParameterComponent:IsDead");
        pos(p.morto_volta, p.morto, u"ReturnValue");
        achar(p.caido, u"/Script/Pal.PalCharacterParameterComponent:IsDying");
        pos(p.caido_volta, p.caido, u"ReturnValue");
        grupo(vida);

        pos(p.viagem, p.estado, u"SyncTeleportComp");
        achar(p.indo, u"/Script/Pal.PalSyncTeleportComponent:IsTeleporting");
        pos(p.indo_volta, p.indo, u"ReturnValue");
        grupo(viagem);
        r.corpo = lugar && vida && viagem;

        achar(s, u"/Script/Pal.PalDeadInfo");
        pos(p.morto_atacante, s, u"LastAttacker");
        p.morto_tam = s ? s->GetStructureSize() : 0;
        if (p.morto_tam != static_cast<int32_t>(MORTO)) faltou("PalDeadInfo do tamanho de antes");
        grupo(r.morto);

        achar(p.util, u"/Script/Pal.Default__PalUtility");
        achar(p.gerente, u"/Script/Pal.PalUtility:GetMapObjectManager");
        pos(p.g_mundo, p.gerente, u"WorldContextObject");
        pos(p.g_saida, p.gerente, u"ReturnValue");
        achar(c, u"/Script/Pal.PalMapObjectManager");
        pos(p.mapa, c, u"MapObjectModelMapForServer");
        achar(c, u"/Script/Pal.PalMapObjectModel");
        pos(p.concreto, c, u"ConcreteModel");
        pos(p.transformada, c, u"InitialTransformCache");
        achar(p.bolsa, u"/Script/Pal.PalMapObjectDeathPenaltyStorageModel");
        pos(p.bolsa_dono, p.bolsa, u"OwnerPlayerUId");
        achar(s, u"/Script/CoreUObject.Transform");
        int32_t onde = -1;
        pos(onde, s, u"Translation");
        if (onde != 0x20) faltou("Transform como antes");
        grupo(r.bolsas);

        achar(p.por, u"/Script/Pal.PalPlayerController:RequestAddGuildMarker_ToServer");
        pos(p.por_id, p.por, u"MarkerID");
        pos(p.por_dado, p.por, u"NewMarker");
        achar(p.mudar, u"/Script/Pal.PalPlayerController:RequestChangeGuildMarker_ToServer");
        pos(p.mudar_id, p.mudar, u"MarkerID");
        pos(p.mudar_dado, p.mudar, u"NewMarker");
        achar(p.tirar, u"/Script/Pal.PalPlayerController:RequestRemoveGuildMarker_ToServer");
        pos(p.tirar_id, p.tirar, u"MarkerID");
        achar(s, u"/Script/Pal.PalGuildMarkerData");
        const std::pair<const char16_t*, int32_t> campos[] = {{u"MarkerID", 0}, {u"IconLocation", 0x10}, {u"IconType", 0x28}, {u"OwnerPlayerUId", 0x2C}};
        for (const auto& [n, quer] : campos)
        {
            pos(onde, s, n);
            if (onde != quer) faltou("PalGuildMarkerData como antes");
        }
        if (s && s->GetStructureSize() != static_cast<int32_t>(sizeof(Marca))) faltou("PalGuildMarkerData do tamanho de antes");
        pos(p.guilda, p.estado, u"GuildBelongTo");
        achar(p.classe_guilda, u"/Script/Pal.PalGroupGuildBase");
        pos(p.marcas, p.classe_guilda, u"GuildMarkers");
        grupo(r.marcador);
        return r;
    }

    Golpe em_inimigo(void* controle, void* defensor)
    {
        UObject* v = static_cast<UObject*>(defensor);
        if (!vivo(v)) return {};
        const Autor d = responsavel(v);
        const std::string a = uid_de(estado_do_controle(static_cast<UObject*>(controle)));
        if (d.com_dono) return {true, d.jogador ? JOGADOR : PAL_EM_CAMPO, false, a, d.uid};
        if (!d.pal) return {};
        const std::string g = p.grupo ? grupo_do_pal(d.pal) : ""; // os bichos soltos também têm grupo: quem chama confere se é uma guilda
        return {!g.empty(), PAL_DE_BASE, false, a, g};
    }
    Golpe em_pal(void* controle, void* defensor) { return em_inimigo(controle, defensor); }

    Golpe em_mim(void* controle, void** otomo)
    {
        if (!otomo || p.otomo < 0 || p.info < 0 || p.info_atacante < 0) return {};
        const uint8_t* parametros = reinterpret_cast<const uint8_t*>(otomo) - p.otomo;
        const Autor a = responsavel(apontado(parametros + p.info, p.info_atacante));
        if (a.jogador) return {}; // ele mesmo, ou outro jogador: esse golpe também vem pelo ToEnemyPlayer
        const std::string v = uid_de(estado_do_controle(static_cast<UObject*>(controle)));
        const Alvo alvo = *otomo ? PAL_EM_CAMPO : JOGADOR;
        if (a.com_dono || !a.pal) return {a.com_dono, alvo, false, a.uid, v};
        const std::string g = p.grupo ? grupo_do_pal(a.pal) : "";
        return {!g.empty(), alvo, true, g, v};
    }

    std::string dono_de(void* objeto)
    {
        UObject* o = static_cast<UObject*>(objeto);
        for (int i = 0; vivo(o) && i < 5; ++i)
        {
            if (e(o, p.estado)) return uid_de(o);
            if (e(o, p.controle)) return uid_de(estado_do_controle(o));
            if (e(o, p.peao)) return dono_do_corpo(o);
            o = e(o, p.componente_de_ator) ? o->GetOuterPrivate() : e(o, p.ator) ? apontado(o, p.dono) : nullptr;
        }
        return {};
    }

    std::optional<Lugar> lugar(void* corpo)
    {
        UObject* c = static_cast<UObject*>(corpo);
        UObject* r = vivo(c) && e(c, p.ator) ? apontado(c, p.raiz) : nullptr;
        for (int i = 0; r && i < 8; ++i) // preso a outro, o lugar é relativo: vale o de quem o carrega
        {
            UObject* acima = apontado(r, p.pai);
            if (!acima) break;
            r = acima;
        }
        if (!r || p.lugar < 0) return {};
        const double* d = reinterpret_cast<const double*>(reinterpret_cast<const uint8_t*>(r) + p.lugar);
        return Lugar{d[0], d[1], d[2]};
    }

    bool de_pe(void* corpo)
    {
        UObject* c = static_cast<UObject*>(corpo);
        UObject* x = vivo(c) && e(c, p.pal) ? apontado(c, p.parametros) : nullptr;
        return x && !chamar<bool>(x, p.caido, p.caido_volta) && !chamar<bool>(x, p.morto, p.morto_volta);
    }

    bool viajando(void* playerstate)
    {
        UObject* s = static_cast<UObject*>(playerstate);
        return vivo(s) && e(s, p.estado) && chamar<bool>(apontado(s, p.viagem), p.indo, p.indo_volta);
    }

    std::optional<std::string> matador(const void* morto)
    {
        UObject* quem = apontado(morto, p.morto_atacante);
        return quem ? std::optional<std::string>(responsavel(quem).uid) : std::nullopt;
    }

    bool bolsas(void* playerstate, const std::string& uid, std::vector<Lugar>& l)
    {
        l.clear();
        UObject* g = chamar<UObject*>(p.util, p.gerente, p.g_saida, p.g_mundo, playerstate);
        if (!vivo(g) || p.mapa < 0) return false;
        auto* mapa = reinterpret_cast<FScriptMap*>(reinterpret_cast<uint8_t*>(g) + p.mapa);
        static const auto desenho = FScriptMap::GetScriptLayout(16, 4, 8, 8); // TMap<FGuid, UPalMapObjectModel*>
        const int32_t n = mapa->GetMaxIndex();
        if (n < 0 || n > 1000000) return false;
        for (int32_t i = 0; i < n; ++i)
        {
            if (!mapa->IsValidIndex(i)) continue;
            auto* par = static_cast<uint8_t*>(mapa->GetData(i, desenho));
            UObject* m = par ? *reinterpret_cast<UObject**>(par + desenho.ValueOffset) : nullptr;
            UObject* c = vivo(m) ? apontado(m, p.concreto) : nullptr;
            if (!c || !e(c, p.bolsa) || texto(ler<Guid>(c, p.bolsa_dono, Guid{})) != uid) continue;
            const double* d = reinterpret_cast<const double*>(reinterpret_cast<const uint8_t*>(m) + p.transformada + 0x20);
            l.push_back({d[0], d[1], d[2]});
        }
        return true;
    }

    // --- O marcador da guilda ------------------------------------------------------------------------------------------------

    namespace
    {
        bool guid(const std::string& t, Guid& g) { return t.size() == 32 && std::sscanf(t.c_str(), "%8X%8X%8X%8X", &g.a, &g.b, &g.c, &g.d) == 4; }
    }

    bool marcar(void* controle, Marcar q, const std::string& id, const Lugar& l, int icone, const std::string& dono)
    {
        UObject* c = static_cast<UObject*>(controle);
        Marca m{};
        if (!vivo(c) || !e(c, p.controle) || !guid(id, m.id) || (!dono.empty() && !guid(dono, m.dono))) return false;
        UFunction* f = q == POR ? p.por : q == MUDAR ? p.mudar : p.tirar;
        const int32_t i = q == POR ? p.por_id : q == MUDAR ? p.mudar_id : p.tirar_id, d = q == POR ? p.por_dado : p.mudar_dado;
        alignas(16) uint8_t b[128] = {};
        if (!f || i < 0 || f->GetStructureSize() > static_cast<int32_t>(sizeof(b)) || i + sizeof(Guid) > sizeof(b) || (q != TIRAR && (d < 0 || d + sizeof(Marca) > sizeof(b)))) return false;
        m.lugar[0] = l.x, m.lugar[1] = l.y, m.lugar[2] = l.z, m.icone = icone;
        std::memcpy(b + i, &m.id, sizeof(Guid));
        if (q != TIRAR) std::memcpy(b + d, &m, sizeof(m));
        c->ProcessEvent(f, b);
        return true;
    }

    bool marcadores(void* playerstate, std::vector<std::string>& ids, std::string& guilda)
    {
        ids.clear(), guilda.clear();
        UObject* s = static_cast<UObject*>(playerstate);
        UObject* g = vivo(s) && e(s, p.estado) ? apontado(s, p.guilda) : nullptr;
        if (!g || !e(g, p.classe_guilda) || p.marcas < 0) return false;
        const auto* l = reinterpret_cast<const Lista*>(reinterpret_cast<const uint8_t*>(g) + p.marcas);
        if (l->quantos < 0 || l->quantos > 1000 || l->quantos > l->cabem || (l->quantos && !l->dados)) return false;
        for (int32_t i = 0; i < l->quantos; ++i) ids.push_back(texto(reinterpret_cast<const Marca*>(l->dados)[i].id));
        guilda = std::to_string(g->GetInternalIndex());
        return true;
    }

    // --- O que cai ao morrer -------------------------------------------------------------------------------------------------

    namespace
    {
        struct Copia { UObject* objeto; int32_t pos; };
        std::vector<Copia> g_copias;
        int g_trocadas = 0, g_servidor = -1; // quantas trocas estão valendo agora, e o último valor visto sem nenhuma

        int ler_servidor()
        {
            if (!g_trocadas)
            {
                g_servidor = -1;
                for (const auto& c : g_copias)
                    if (vivo(c.objeto)) { g_servidor = ler<uint8_t>(c.objeto, c.pos, 255); break; }
            }
            return g_servidor >= 0 && g_servidor < 4 ? g_servidor : -1;
        }

        // Põe o valor em todas as cópias e devolve ao sair. Uma morte dentro da outra devolve na ordem certa
        class Trocada
        {
          public:
            explicit Trocada(int valor)
            {
                if (valor < 0) return;
                ler_servidor();
                ++g_trocadas, contou_ = true;
                for (const auto& c : g_copias)
                    if (vivo(c.objeto))
                    {
                        uint8_t* v = reinterpret_cast<uint8_t*>(c.objeto) + c.pos;
                        antes_.push_back({c, *v});
                        *v = static_cast<uint8_t>(valor);
                    }
            }
            ~Trocada()
            {
                if (contou_) --g_trocadas;
                for (auto i = antes_.rbegin(); i != antes_.rend(); ++i)
                    if (vivo(i->first.objeto)) *(reinterpret_cast<uint8_t*>(i->first.objeto) + i->first.pos) = i->second;
            }
            Trocada(const Trocada&) = delete;
            Trocada& operator=(const Trocada&) = delete;

          private:
            std::vector<std::pair<Copia, uint8_t>> antes_;
            bool contou_ = false;
        };

        Morte g_morte;
        struct Visto { std::string uid; std::chrono::steady_clock::time_point em; };
        std::map<UObject*, Visto> g_vistos; // na hora da bolsa o corpo já pode estar sem PlayerState: vale o visto no começo da morte

        std::string uid_do_morto(UObject* corpo)
        {
            if (!vivo(corpo)) return {};
            const auto t = std::chrono::steady_clock::now();
            const auto velho = [&](const Visto& v) { return t - v.em > std::chrono::minutes(10); };
            std::string uid = dono_do_corpo(corpo);
            if (!uid.empty())
            {
                std::erase_if(g_vistos, [&](const auto& x) { return velho(x.second); });
                g_vistos[corpo] = {uid, t};
            }
            else if (const auto i = g_vistos.find(corpo); i != g_vistos.end() && !velho(i->second)) uid = i->second.uid;
            return uid;
        }

        // As quatro funções da mesma morte, na ordem em que o jogo chama. A última monta a bolsa e vem de um Blueprint:
        // por isso o desvio é daqui, e não um gancho do core, que só vê o que vem da rede ou do motor
        enum { HP_ZERO, FIM_DO_CAIDO, BATALHA, BOLSA, QUANTAS };
        struct Desvio { const char16_t* nome; UFunction* funcao; FNativeFuncPtr original; int32_t corpo; };
        std::array<Desvio, QUANTAS> g_desvios = {{
            {u"/Script/Pal.PalPlayerCharacter:OnDeadPlayer_Server", nullptr, nullptr, -1},
            {u"/Script/Pal.PalPlayerCharacter:OnDyingDeadEnd_Server", nullptr, nullptr, -1},
            {u"/Script/Pal.PalBattleManager:EventOnPlayerDeadCompletely", nullptr, nullptr, -1},
            {u"/Script/Pal.PalDeathPenaltyManager:DropDeathPenaltyChest", nullptr, nullptr, -1},
        }};

        // O primeiro parâmetro da chamada. Vinda de um Blueprint ele ainda está por ler: lê e volta, para a original ler de novo
        template <size_t N>
        bool primeiro(FFrame& pilha, int32_t pos, uint8_t (&onde)[N], int32_t tamanho)
        {
            if (pos != 0 || tamanho <= 0 || tamanho > static_cast<int32_t>(N)) return false;
            std::memset(onde, 0, N);
            uint8_t* const codigo = pilha.Code();
            if (!codigo) return pilha.Locals() ? (std::memcpy(onde, pilha.Locals(), static_cast<size_t>(tamanho)), true) : false;
            pilha.Step(pilha.Object(), onde);
            const bool andou = pilha.Code() != codigo;
            pilha.Code() = codigo;
            return andou;
        }

        template <int QUAL>
        void desvio(UObject* objeto, FFrame& pilha, void* RESULT_DECL)
        {
            int valor = -1;
            std::string uid;
            try
            {
                alignas(16) uint8_t dado[128];
                UObject* corpo = objeto;
                if constexpr (QUAL != HP_ZERO) corpo = primeiro(pilha, g_desvios[QUAL].corpo, dado, sizeof(void*)) ? *reinterpret_cast<UObject**>(dado) : QUAL == FIM_DO_CAIDO ? objeto : nullptr;
                uid = uid_do_morto(corpo);
                if (!uid.empty())
                {
                    if constexpr (QUAL == HP_ZERO) g_morte.caiu(uid);
                    valor = g_morte.solta(uid);
                }
            }
            catch (...) { valor = -1; }
            {
                const Trocada t(valor);
                g_desvios[QUAL].original(objeto, pilha, RESULT_DECL);
            }
            if constexpr (QUAL != HP_ZERO)
                if (!uid.empty())
                    try { g_morte.completou(uid); }
                    catch (...) {}
        }
    }

    std::string ligar_mortes(Morte m)
    {
        for (auto& d : g_desvios)
        {
            d.funcao = UObjectGlobals::StaticFindObject<UFunction*>(nullptr, nullptr, d.nome);
            if (!d.funcao || !d.funcao->HasAnyFunctionFlags(EFunctionFlags::FUNC_Native)) return "o jogo não tem mais uma das funções da morte";
        }
        const auto pos = [](UFunction* f, const char16_t* n) { auto* q = f->GetPropertyByNameInChain(n); return q ? q->GetOffset_Internal() : -1; };
        g_desvios[HP_ZERO].corpo = pos(g_desvios[HP_ZERO].funcao, u"DeadInfo");
        g_desvios[FIM_DO_CAIDO].corpo = pos(g_desvios[FIM_DO_CAIDO].funcao, u"PlayerCharacter");
        g_desvios[BATALHA].corpo = pos(g_desvios[BATALHA].funcao, u"Player");
        g_desvios[BOLSA].corpo = pos(g_desvios[BOLSA].funcao, u"Player");
        for (const auto& d : g_desvios)
            if (d.corpo != 0) return "uma das funções da morte mudou no jogo";
        g_morte = std::move(m);
        const FNativeFuncPtr nossas[] = {&desvio<HP_ZERO>, &desvio<FIM_DO_CAIDO>, &desvio<BATALHA>, &desvio<BOLSA>};
        for (int i = 0; i < QUANTAS; ++i)
        {
            g_desvios[i].original = g_desvios[i].funcao->GetFuncPtr();
            g_desvios[i].funcao->SetFuncPtr(nossas[i]);
        }
        return {};
    }

    int perda_do_servidor() { return ler_servidor(); }

    void procurar_perda()
    {
        const auto pos = [](UStruct* d, const char16_t* n) { auto* q = d ? d->GetPropertyByNameInChain(n) : nullptr; return q ? q->GetOffset_Internal() : -1; };
        const int32_t valor = pos(UObjectGlobals::StaticFindObject<UStruct*>(nullptr, nullptr, u"/Script/Pal.PalOptionWorldSettings"), u"DeathPenalty");
        std::vector<Copia> novas;
        const auto por = [&](UObject* o, const char16_t* classe, const char16_t* campo) {
            const int32_t s = pos(UObjectGlobals::StaticFindObject<UClass*>(nullptr, nullptr, classe), campo);
            if (valor < 0 || s < 0 || !vivo(o)) return;
            for (const auto& c : novas)
                if (c.objeto == o && c.pos == s + valor) return;
            novas.push_back({o, s + valor});
        };
        struct Onde { const char16_t* classe; const RC::CharType* curto; const char16_t* campo; };
        const Onde onde[] = {{u"/Script/Pal.PalOptionSubsystem", STR("PalOptionSubsystem"), u"OptionWorldSettings"},
                             {u"/Script/Pal.PalOptionSubsystem", STR("PalOptionSubsystem"), u"OptionWorldSettingsCache"},
                             {u"/Script/Pal.PalOptionReplicator", STR("PalOptionReplicator"), u"OptionWorldSettings"},
                             {u"/Script/Pal.PalGameWorldSettings", STR("PalGameWorldSettings"), u"OptionSettings"}};
        for (const auto& x : onde)
        {
            std::vector<UObject*> l;
            UObjectGlobals::FindAllOf(x.curto, l);
            for (UObject* o : l) por(o, x.classe, x.campo);
        }
        por(UObjectGlobals::StaticFindObject<UObject*>(nullptr, nullptr, u"/Script/Pal.Default__PalGameWorldSettings"), u"/Script/Pal.PalGameWorldSettings", u"OptionSettings");
        g_copias = std::move(novas);
    }

    Perda conferir_perda()
    {
        const auto valores = [] {
            std::vector<int> r;
            for (const auto& c : g_copias)
                if (vivo(c.objeto)) r.push_back(ler<uint8_t>(c.objeto, c.pos, 255));
            return r;
        };
        const std::vector<int> antes = valores();
        Perda r{static_cast<int>(antes.size()), antes.empty() ? -1 : antes[0], !antes.empty()};
        for (int v = 0; v < 4; ++v)
        {
            {
                const Trocada t(v);
                for (const int x : valores()) r.troca = r.troca && x == v;
            }
            r.troca = r.troca && valores() == antes;
        }
        return r;
    }
}
