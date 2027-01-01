#include "estado.hpp"

namespace vantagens
{
    using Json = nlohmann::json;

    namespace
    {
        constexpr int64_t GUARDA = 30 * 86400; // o que é de uma vantagem que não existe mais
        template <typename M>
        const typename M::mapped_type* achar(const M& m, const std::string& k)
        {
            const auto i = m.find(k);
            return i == m.end() ? nullptr : &i->second;
        }
        bool vazia(const Ficha& f) { return f.ativas.empty() && f.usos.empty() && f.fim.empty() && f.gratis.empty() && !f.morte; }
    }

    // --- O arquivo ----------------------------------------------------------------------------------------------------------

    void Estado::carregar(const Json& j, int64_t agora)
    {
        std::map<std::string, Ficha> novas;
        const int64_t salvo = j.at("salvo_em");
        const Json pessoas = j.at("pessoas");
        for (const auto& [uid, x] : pessoas.items())
        {
            Ficha f;
            f.nome = x.value("nome", "");
            const Json ativas = x.value("ativas", Json::object()), usos = x.value("usos", Json::object()), fim = x.value("fim", Json::object()), gratis = x.value("gratis", Json::object());
            for (const auto& [id, a] : ativas.items())
            {
                Ativa n;
                n.desde = a.at("desde"), n.ate = a.at("ate"), n.parada = a.value("parada", int64_t{-1}), n.mortes = a.value("mortes", 0), n.conta = a.value("conta", true);
                n.chave = a.value("chave", ""), n.pedidas = a.value("pedidas", n.mortes);
                // O servidor caiu com a pessoa jogando: para quem não conta fora, o tempo parou na última gravação
                if (a.value("para_fora", false) && n.parada < 0 && n.ate != SEMPRE) n.parada = std::max<int64_t>(0, n.ate - std::min(salvo, agora));
                f.ativas[id] = n;
            }
            for (const auto& [id, l] : usos.items()) f.usos[id] = l.get<std::vector<int64_t>>();
            for (const auto& [id, t] : fim.items()) f.fim[id] = t;
            for (const auto& [id, n] : gratis.items()) f.gratis[id] = n;
            if (x.contains("morte"))
            {
                const Json& m = x["morte"];
                Morte n;
                n.em = m.at("em"), n.matador = m.value("matador", ""), n.nome_matador = m.value("nome_matador", "");
                if (m.contains("lugar")) n.tem_lugar = true, n.lugar = {m["lugar"].at(0), m["lugar"].at(1), m["lugar"].at(2)};
                const Json u = m.value("usos", Json::object());
                for (const auto& [id, q] : u.items()) n.usos[id] = q;
                f.morte = n;
            }
            novas[uid] = std::move(f);
        }
        serie_ = j.value("serie", int64_t{0});
        fichas_ = std::move(novas), mudou = false;
    }

    Json Estado::escrever(int64_t agora) const
    {
        Json p = Json::object();
        for (const auto& [uid, f] : fichas_)
        {
            if (vazia(f)) continue;
            Json x = {{"nome", f.nome}};
            for (const auto& [id, a] : f.ativas)
            {
                Json n = {{"desde", a.desde}, {"ate", a.ate}, {"conta", a.conta}, {"chave", a.chave}};
                if (a.parada >= 0) n["parada"] = a.parada;
                if (a.mortes) n["mortes"] = a.mortes, n["pedidas"] = a.pedidas;
                if (para_fora_.count(id)) n["para_fora"] = true;
                x["ativas"][id] = n;
            }
            if (!f.usos.empty()) x["usos"] = f.usos;
            if (!f.fim.empty()) x["fim"] = f.fim;
            if (!f.gratis.empty()) x["gratis"] = f.gratis;
            if (f.morte)
            {
                const Morte& m = *f.morte;
                Json n = {{"em", m.em}};
                if (m.tem_lugar) n["lugar"] = {m.lugar.x, m.lugar.y, m.lugar.z};
                if (!m.matador.empty()) n["matador"] = m.matador, n["nome_matador"] = m.nome_matador;
                if (!m.usos.empty()) n["usos"] = m.usos;
                x["morte"] = n;
            }
            p[uid] = x;
        }
        return {{"salvo_em", agora}, {"serie", serie_}, {"pessoas", p}};
    }

    // --- Consultas ------------------------------------------------------------------------------------------------------------

    const Ficha* Estado::ver(const std::string& uid) const { return achar(fichas_, uid); }

    int64_t Estado::falta(const Ativa& a, int64_t agora) { return a.ate == SEMPRE ? SEMPRE : a.parada >= 0 ? a.parada : std::max<int64_t>(0, a.ate - agora); }

    const Ativa* Estado::ativa(const std::string& uid, const std::string& id, int64_t agora) const
    {
        const Ficha* f = ver(uid);
        const Ativa* a = f ? achar(f->ativas, id) : nullptr;
        return a && falta(*a, agora) != 0 ? a : nullptr;
    }

    bool Estado::vale(const std::string& uid, const Vantagem& v, const std::string& modo, int64_t agora) const
    {
        if (!v.tem_tempo() || !ativa(uid, v.id, agora)) return false;
        return !v.so_no_modo || v.regras.modos.empty() || std::count(v.regras.modos.begin(), v.regras.modos.end(), modo) > 0;
    }

    int Estado::gratis(const std::string& uid, const std::string& id) const
    {
        const Ficha* f = ver(uid);
        const int* n = f ? achar(f->gratis, id) : nullptr;
        return n ? *n : 0;
    }

    Recusa Estado::pode(const std::string& uid, const Vantagem& v, int64_t agora, const Todas& todas) const
    {
        const Ficha* f = ver(uid);
        if (v.tem_tempo())
        {
            if (const Ativa* a = ativa(uid, v.id, agora)) return {"ja_ligada", std::max<int64_t>(0, falta(*a, agora)), ""};
            if (f && !v.grupo.empty())
                for (const auto& [id, a] : f->ativas)
                    if (const Vantagem* o = achar(todas, id); o && o->grupo == v.grupo && falta(a, agora) != 0) return {"outra", std::max<int64_t>(0, falta(a, agora)), id};
        }
        else
        {
            const Morte* m = f && f->morte && agora - f->morte->em < v.janela() ? &*f->morte : nullptr;
            if (v.efeito == VOLTAR_AO_CORPO)
            {
                if (!m || !m->tem_lugar) return {"sem_morte", 0, ""};
                const int* n = achar(m->usos, v.id);
                if (n && *n >= v.voltar.por_morte) return {"ja_voltou", 0, ""};
            }
            else
            {
                if (!m || m->matador.empty()) return {"sem_matador", 0, ""};
                if (achar(m->usos, v.id)) return {}; // para esta morte já foi pago: olhar de novo não gasta nada
            }
        }
        if (!f || gratis(uid, v.id) > 0) return {};
        const auto* usos = achar(f->usos, v.id);
        const Regras& r = v.regras;
        if (r.espera == UMA_VEZ && usos && !usos->empty()) return {"uma_vez", 0, ""};
        if (r.espera > 0 && usos && !usos->empty())
        {
            int64_t de = usos->back();
            if (const int64_t* q = achar(f->fim, v.id); r.do_fim && v.tem_tempo() && q) de = std::max(de, *q);
            if (const int64_t s = std::clamp<int64_t>(de + r.espera - agora, 0, r.espera)) return {"espera", s, ""}; // o relógio da máquina voltou: não prende além da espera
        }
        if (r.usos > 0 && usos)
        {
            std::vector<int64_t> dentro;
            for (const int64_t t : *usos)
                if (agora - t < r.usos_em) dentro.push_back(t);
            if (static_cast<int>(dentro.size()) >= r.usos) return {"limite", std::clamp<int64_t>(dentro[dentro.size() - static_cast<size_t>(r.usos)] + r.usos_em - agora, 1, r.usos_em), ""};
        }
        return {};
    }

    std::string melhor(const Estado& e, const Todas& todas, const std::string& uid, const std::string& modo, int normal, int64_t agora)
    {
        const Ficha* f = e.ver(uid);
        if (!f) return {};
        std::string r;
        int solta = normal;
        bool gasta = true;
        for (const auto& [id, a] : f->ativas)
        {
            const Vantagem* v = achar(todas, id);
            if (!v || v->efeito != GUARDAR_ITENS || !e.vale(uid, *v, modo, agora)) continue;
            if (v->itens.solta < solta || (!r.empty() && v->itens.solta == solta && gasta && !a.mortes)) r = id, solta = v->itens.solta, gasta = a.mortes > 0;
        }
        return r;
    }

    // --- Mudanças ----------------------------------------------------------------------------------------------------------------

    std::string Estado::nova_chave(const std::string& id, int64_t agora) { return id + "-" + std::to_string(agora) + "-" + std::to_string(++serie_); }

    const Ativa& Estado::ligar(const std::string& uid, const Vantagem& v, int64_t agora, int64_t dura, int mortes, bool conta)
    {
        Ficha& f = de(uid);
        if (ativa(uid, v.id, agora))
        {
            Ativa& a = f.ativas[v.id];
            if (dura == SEMPRE || a.ate == SEMPRE) a.ate = SEMPRE, a.parada = -1;
            else if (a.parada >= 0) a.parada += dura;
            else a.ate += dura;
            a.mortes = a.mortes && mortes ? a.mortes + mortes : 0; // com tempo sem limite de mortes, a soma também não tem
            a.avisada = false, a.pedidas = a.mortes, a.chave = nova_chave(v.id, agora);
            return a;
        }
        Ativa a;
        a.desde = agora, a.ate = dura == SEMPRE ? SEMPRE : agora + dura, a.mortes = a.pedidas = mortes, a.conta = conta, a.chave = nova_chave(v.id, agora);
        if (conta) f.usos[v.id].push_back(agora);
        return f.ativas[v.id] = a;
    }

    void Estado::usou(const std::string& uid, const Vantagem& v, int64_t agora, bool conta)
    {
        Ficha& f = de(uid);
        if (conta) f.usos[v.id].push_back(agora);
        if (f.morte) ++f.morte->usos[v.id];
    }

    bool Estado::desligar(const std::string& uid, const std::string& id, int64_t agora)
    {
        const auto i = fichas_.find(uid);
        if (i == fichas_.end()) return false;
        const auto a = i->second.ativas.find(id);
        if (a == i->second.ativas.end()) return false;
        if (a->second.conta) i->second.fim[id] = a->second.ate != SEMPRE && a->second.parada < 0 ? std::min(a->second.ate, agora) : agora;
        i->second.ativas.erase(a);
        return mudou = true;
    }

    int Estado::cobriu(const std::string& uid, const std::string& id, int64_t agora)
    {
        const auto i = fichas_.find(uid);
        if (i == fichas_.end()) return -1;
        const auto a = i->second.ativas.find(id);
        if (a == i->second.ativas.end() || !a->second.mortes) return -1;
        mudou = true;
        if (--a->second.mortes > 0) return a->second.mortes;
        desligar(uid, id, agora);
        return 0;
    }

    std::vector<Estado::Fim> Estado::vencer(int64_t agora)
    {
        std::vector<Fim> r;
        for (const auto& [uid, f] : fichas_)
            for (const auto& [id, a] : f.ativas)
                if (falta(a, agora) == 0) r.push_back({uid, id});
        for (const Fim& x : r) desligar(x.uid, x.id, agora);
        return r;
    }

    void Estado::entrou(const std::string& uid, const std::string& nome, int64_t agora)
    {
        const auto i = fichas_.find(uid);
        if (i == fichas_.end()) return;
        if (!nome.empty() && i->second.nome != nome) i->second.nome = nome, mudou = true;
        for (auto& [id, a] : i->second.ativas)
            if (a.parada >= 0) a.ate = agora + a.parada, a.parada = -1, mudou = true;
    }

    void Estado::saiu(const std::string& uid, int64_t agora, const Todas& todas)
    {
        const auto i = fichas_.find(uid);
        if (i == fichas_.end()) return;
        for (auto& [id, a] : i->second.ativas)
            if (const Vantagem* v = achar(todas, id); v && !v->conta_fora && a.parada < 0 && a.ate != SEMPRE) a.parada = std::max<int64_t>(0, a.ate - agora), mudou = true;
    }

    bool Estado::algo_que_para(const Todas& todas) const
    {
        for (const auto& [uid, f] : fichas_)
            for (const auto& [id, a] : f.ativas)
                if (const Vantagem* v = achar(todas, id); v && !v->conta_fora && a.parada < 0 && a.ate != SEMPRE) return true;
        return false;
    }

    void Estado::limpar(int64_t agora, const Todas& todas)
    {
        for (auto i = fichas_.begin(); i != fichas_.end();)
        {
            Ficha& f = i->second;
            for (auto u = f.usos.begin(); u != f.usos.end();)
            {
                const Vantagem* v = achar(todas, u->first);
                const int64_t* fim = achar(f.fim, u->first);
                int64_t ate = GUARDA;
                if (v) ate = v->regras.espera == UMA_VEZ ? INT64_MAX : std::max(v->regras.espera, v->regras.usos > 0 ? v->regras.usos_em : 0);
                const int64_t ultimo = std::max(u->second.empty() ? 0 : u->second.back(), fim ? *fim : 0);
                const bool acabou = !f.ativas.count(u->first) && ate != INT64_MAX && agora - ultimo >= ate;
                if (acabou) f.fim.erase(u->first), u = f.usos.erase(u), mudou = true;
                else
                {
                    // Dos usos antigos só interessa o último, e os que ainda contam no limite
                    auto& l = u->second;
                    const int64_t conta = v && v->regras.usos > 0 ? v->regras.usos_em : 0;
                    if (v && l.size() > 1)
                    {
                        const auto fica = std::find_if(l.begin(), l.end() - 1, [&](int64_t t) { return agora - t < conta; });
                        if (fica != l.begin()) l.erase(l.begin(), fica), mudou = true;
                    }
                    ++u;
                }
            }
            for (auto a = f.ativas.begin(); a != f.ativas.end();) // o arquivo dela sumiu há muito tempo
                a = !todas.count(a->first) && agora - a->second.desde > GUARDA * 3 ? (mudou = true, f.ativas.erase(a)) : std::next(a);
            if (f.morte && agora - f.morte->em > 86400) f.morte.reset(), mudou = true;
            i = vazia(f) ? fichas_.erase(i) : std::next(i);
        }
    }

    int Estado::zerar(const std::string& uid, const std::string& id)
    {
        const auto i = fichas_.find(uid);
        if (i == fichas_.end()) return 0;
        Ficha& f = i->second;
        int n = 0;
        if (id.empty()) n = static_cast<int>(f.usos.size()), f.usos.clear(), f.fim.clear();
        else n = static_cast<int>(f.usos.erase(id)), f.fim.erase(id);
        if (n) mudou = true;
        return n;
    }

    void Estado::trocar_chave(const std::string& uid, const std::string& id, int64_t agora)
    {
        Ativa& a = de(uid).ativas.at(id);
        a.chave = nova_chave(id, agora), a.pedidas = a.mortes;
    }
    void Estado::acertar_mortes(const std::string& uid, const std::string& id, int restam) { de(uid).ativas.at(id).mortes = restam; }

    std::string direcao(const Lugar& a, const Lugar& b)
    {
        static const char* NOMES[8] = {"leste", "nordeste", "norte", "noroeste", "oeste", "sudoeste", "sul", "sudeste"};
        const double norte = b.x - a.x, leste = b.y - a.y;
        if (std::hypot(norte, leste) < 500) return {}; // a menos de 5 m: está ali
        double g = std::atan2(norte, leste) * 180 / M_PI;
        if (g < 0) g += 360;
        return NOMES[static_cast<int>(std::floor((g + 22.5) / 45)) % 8];
    }
}
