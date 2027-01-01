#include "jogo_falso.hpp"

namespace vantagens::jogo
{
    static JogoFalso& g() { return *jogo_falso(); }
    static Boneco* um(void* o) // os objetos do core de mentira são o próprio uid
    {
        const auto i = o ? g().gente.find(static_cast<const char*>(o)) : g().gente.end();
        return i == g().gente.end() ? nullptr : &i->second;
    }

    Achado iniciar() { return g().tem; }
    Golpe em_inimigo(void*, void*) { return ++g().lidos, g().golpe; }
    Golpe em_pal(void*, void*) { return ++g().lidos, g().golpe; }
    Golpe em_mim(void*, void**) { return ++g().lidos, g().golpe; }
    std::string dono_de(void* o) { return o ? static_cast<const char*>(o) : ""; }
    std::optional<Lugar> lugar(void* o) { const Boneco* b = um(o); return b && b->corpo ? std::optional<Lugar>(b->l) : std::nullopt; }
    bool de_pe(void* o) { const Boneco* b = um(o); return b && b->corpo && b->de_pe; }
    bool viajando(void* o) { const Boneco* b = um(o); return b && b->viajando; }
    std::optional<std::string> matador(const void*) { return g().matador; }
    bool bolsas(void*, const std::string&, std::vector<Lugar>& l) { return l = g().bolsas, true; }
    bool marcar(void*, Marcar q, const std::string& id, const Lugar& l, int, const std::string&)
    {
        if (q == TIRAR) return g().marcas.erase(id), true;
        if (q == MUDAR) ++g().mudadas;
        if (g().aceita_marca) g().marcas[id] = l;
        return true;
    }
    bool marcadores(void*, std::vector<std::string>& ids, std::string& guilda)
    {
        ids.clear(), guilda = "1";
        for (const auto& [id, l] : g().marcas) ids.push_back(id);
        return true;
    }
    std::string ligar_mortes(Morte m) { if (g().sem_morte.empty()) g().morte = std::move(m); return g().sem_morte; }
    int perda_do_servidor() { return g().perda; }
    void procurar_perda() {}
    Perda conferir_perda() { return {4, g().perda, true}; }
}
