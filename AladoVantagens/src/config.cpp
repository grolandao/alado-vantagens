#include "config.hpp"

namespace vantagens
{
    using Json = nlohmann::json;

    const std::vector<std::string> EFEITOS = {"guardar_itens", "sem_pvp", "voltar_ao_corpo", "achar_matador"};
    const std::vector<std::string> SOLTA = {"None", "Item", "ItemAndEquipment", "All"};

    // Os mesmos do config.json: o teste confere
    const std::map<std::string, Texto> TEXTOS = {
        {"ligou", {"{vantagem}: ligada[ por {tempo}][, {mortes}].", {"vantagem", "tempo", "mortes", "jogador"}}},
        {"mortes_uma", {"vale na sua próxima morte", {}}},
        {"mortes_varias", {"vale nas suas próximas {quantas} mortes", {"quantas"}}},
        {"ganhou", {"Você ganhou {vantagem}[ por {tempo}][, {mortes}].", {"vantagem", "tempo", "mortes", "jogador"}}},
        {"ganhou_usos", {"Você ganhou {quantas}x {vantagem} de graça.[ Para usar: {comando}]", {"vantagem", "quantas", "comando", "jogador"}}},
        {"cobrado", {"Pagou {custo} por {vantagem}.", {"vantagem", "custo", "jogador"}}},
        {"acabando", {"{vantagem} acaba em {tempo}.", {"vantagem", "tempo", "jogador"}}},
        {"acabou", {"{vantagem} acabou.[ Dá para usar de novo em {tempo}.]", {"vantagem", "tempo", "jogador"}}},
        {"tirada", {"{vantagem} foi tirada de você.", {"vantagem", "jogador"}}},
        {"guardou", {"{vantagem}: {perda}.", {"vantagem", "perda", "jogador"}}},
        {"perda_none", {"você não perdeu nada", {}}},
        {"perda_item", {"caiu só a mochila, e o equipamento ficou", {}}},
        {"perda_itemandequipment", {"caíram a mochila e o equipamento, e os Pals ficaram", {}}},
        {"barrou_meu", {"Com {vantagem} ligada você não fere outros jogadores.", {"vantagem", "alvo", "jogador"}}},
        {"barrou_dele", {"{alvo} está com {vantagem}: vocês não se ferem.", {"vantagem", "alvo", "jogador"}}},

        {"quem", {"{vantagem} não é para você.", {"vantagem", "jogador"}}},
        {"nivel", {"Para usar {vantagem} precisa do nível {nivel}.", {"vantagem", "nivel", "jogador"}}},
        {"nivel_demais", {"{vantagem} é só até o nível {nivel}.", {"vantagem", "nivel", "jogador"}}},
        {"modo", {"Seu modo de jogo não pode usar {vantagem}.", {"vantagem", "jogador"}}},
        {"zona", {"Aqui não dá para usar {vantagem}.", {"vantagem", "jogador"}}},
        {"combate", {"Você está em combate. Espere {tempo}.", {"vantagem", "tempo", "jogador"}}},
        {"espera", {"{vantagem}: de novo em {tempo}.", {"vantagem", "tempo", "jogador"}}},
        {"uma_vez", {"{vantagem} só dá para usar uma vez, e você já usou.", {"vantagem", "jogador"}}},
        {"limite", {"{vantagem}: você já usou {usos} vezes. De novo em {tempo}.", {"vantagem", "usos", "tempo", "jogador"}}},
        {"custo", {"Falta {custo} para usar {vantagem}.", {"vantagem", "custo", "jogador"}}},
        {"cobranca", {"Não consegui cobrar. {vantagem} não foi ligada.", {"vantagem", "jogador"}}},
        {"ja_ligada", {"{vantagem} já está ligada.[ Acaba em {tempo}.]", {"vantagem", "tempo", "jogador"}}},
        {"outra", {"Você já está com {outra} ligada.", {"vantagem", "outra", "jogador"}}},
        {"cedo", {"Espere {tempo} para pedir de novo.", {"vantagem", "tempo", "jogador"}}},
        {"a_toa", {"Neste servidor já não cai mais do que {vantagem} deixa cair.", {"vantagem", "jogador"}}},
        {"indisponivel", {"{vantagem} não funciona agora neste servidor.", {"vantagem", "jogador"}}},
        {"desligada", {"{vantagem} está desligada.", {"vantagem", "jogador"}}},
        {"nao_conheco", {"Não conheço {escrito}.[ Seria {parecido}?]", {"escrito", "parecido"}}},

        {"sem_morte", {"Você não morreu há pouco tempo.", {"vantagem", "jogador"}}},
        {"ja_voltou", {"Você já voltou para essa morte.", {"vantagem", "jogador"}}},
        {"lugar_ruim", {"O lugar da sua morte não deixa voltar.", {"vantagem", "jogador"}}},
        {"sem_corpo", {"Espere renascer.", {"vantagem", "jogador"}}},
        {"ja_indo", {"Você já está voltando.", {"vantagem", "jogador"}}},
        {"teleporte_cedo", {"Você acabou de ser teleportado. Tente daqui a pouco.", {"vantagem", "jogador"}}},
        {"falhou", {"Não consegui levar você. Nada foi cobrado.", {"vantagem", "jogador"}}},
        {"indo", {"Voltando para perto {onde}.", {"vantagem", "onde", "jogador"}}},
        {"onde_bolsa", {"da sua bolsa", {}}},
        {"onde_corpo", {"de onde você morreu", {}}},
        {"voltou", {"", {"vantagem", "jogador"}}},

        {"sem_matador", {"Nenhum jogador matou você há pouco tempo.", {"vantagem", "jogador"}}},
        {"matador", {"{matador} está a {distancia}[, {direcao}].[ Faltam {tempo}.]", {"vantagem", "matador", "distancia", "direcao", "tempo", "jogador"}}},
        {"matador_saiu", {"{matador} não está no servidor agora.", {"vantagem", "matador", "jogador"}}},
        {"matador_fundo", {"{matador} está numa masmorra.", {"vantagem", "matador", "jogador"}}},
        {"matador_sumido", {"{matador} está morto ou viajando. Tente daqui a pouco.", {"vantagem", "matador", "jogador"}}},
        {"marcado", {"{matador} está marcado no mapa da sua guilda.", {"vantagem", "matador", "jogador"}}},
        {"marcador_recusado", {"O mapa da guilda não aceitou o marcador.[ Use {comando}.]", {"vantagem", "matador", "comando", "jogador"}}},
        {"vingou", {"Vingança cumprida: {matador}.", {"vantagem", "matador", "jogador"}}},
        {"norte", {"ao norte", {}}}, {"nordeste", {"a nordeste", {}}}, {"leste", {"a leste", {}}}, {"sudeste", {"a sudeste", {}}},
        {"sul", {"ao sul", {}}}, {"sudoeste", {"a sudoeste", {}}}, {"oeste", {"a oeste", {}}}, {"noroeste", {"a noroeste", {}}},

        {"lista", {"Vantagens", {}}},
        {"lista_ligada", {"ligada[, acaba em {tempo}][, {mortes}]", {"tempo", "mortes"}}},
        {"lista_pode", {"pode usar[, custa {custo}][, {quantas} de graça]", {"custo", "quantas"}}},
        {"lista_nenhuma", {"Não há vantagem para você agora.", {"jogador"}}},
    };

    namespace
    {
        // Lista de textos, ou um texto só
        bool palavras(const Json& v, std::vector<std::string>& l)
        {
            l.clear();
            if (v.is_string()) return l.push_back(aparar(v)), !l[0].empty();
            if (!v.is_array()) return false;
            for (const Json& x : v)
            {
                if (!x.is_string() || aparar(x).empty()) return false;
                l.push_back(aparar(x));
            }
            return true;
        }
        void zonas(Leitor& l, const char* k, std::vector<std::string>& onde)
        {
            if (const Json* v = l.pegar(k); v && !palavras(*v, onde)) onde.clear(), l.erro(k, "é uma lista de zonas do alado-zonas, pelo id ou pela etiqueta: [\"vila\"]");
        }
        // Um tempo, ou o valor especial, que vira -1
        void tempo_ou(Leitor& l, const char* k, const char* especial, int64_t& onde, int64_t menor)
        {
            const Json* v = l.pegar(k);
            if (!v) return;
            int64_t s = 0;
            if (v->is_string() && *v == especial) { onde = -1; return; }
            if (v->is_string() && ler_tempo(*v, s) && s >= menor && s <= 366 * 86400) { onde = s; return; }
            const std::string certo = v->is_string() && !ler_tempo(*v, s) ? tempo_certo(v->get<std::string>()) : "";
            l.erro(k, certo.empty() ? "é um tempo entre aspas, de \"" + tempo_certo(menor) + "\" a \"366d\" (\"30min\", \"1d 12h\"), ou \"" + especial + "\"" : "se escreve \"" + certo + "\"");
        }
        void ler_comando(Leitor& pai, const char* chave, Comando& c)
        {
            const Json* g = pai.pegar(chave);
            if (!g) return;
            Leitor l = pai.dentro(chave, *g);
            l.sim("ativo", c.ativo), l.sim("escondido", c.escondido);
            const auto nome = [&](const char* k, const Json& v, std::string& s) {
                std::string x = v.is_string() ? simples(aparar(v)) : "";
                if (!x.empty() && x[0] == '!') x.erase(0, 1);
                if (!comando_vale(x)) return l.erro(k, "é um nome sem espaço, só com letras, números, - e _, até 32, começando com letra: \"seguro\""), false;
                return s = x, true;
            };
            if (const Json* v = l.pegar("nome")) nome("nome", *v, c.nome);
            if (const Json* v = l.pegar("ajuda")) v->is_string() && letras(*v) <= 100 ? void(c.ajuda = *v) : l.erro("ajuda", "é um texto de até 100 letras, para o !ajuda");
            if (const Json* v = l.pegar("apelidos"))
            {
                c.apelidos.clear();
                if (!v->is_array()) l.erro("apelidos", "é uma lista de outros nomes: [\"seg\"]");
                else
                    for (const Json& x : *v)
                        if (std::string s; !nome("apelidos", x, s)) break;
                        else c.apelidos.push_back(s);
            }
            l.resto();
        }
        Json comando_json(const Comando& c) { return {{"ativo", c.ativo}, {"nome", c.nome}, {"apelidos", c.apelidos}, {"ajuda", c.ajuda}, {"escondido", c.escondido}}; }

        void ler_regras(Leitor& pai, Regras& r)
        {
            const Json* g = pai.pegar("regras");
            if (!g) return;
            Leitor l = pai.dentro("regras", *g);
            if (const Json* v = l.pegar("quem"))
            {
                if (!palavras(*v, r.quem) || r.quem.empty()) r.quem = {"admin"}, l.erro("quem", "é \"todos\", um grupo (\"vip\"), um uid ou uma lista ([\"vip\", \"admin\"])");
                for (std::string& q : r.quem) q = q.size() == 32 ? maiusculo(q) : simples(q);
            }
            if (const Json* v = l.pegar("modos"); v && !palavras(*v, r.modos)) r.modos.clear(), l.erro("modos", "é uma lista de modos do alado-modos: [\"pvp\"]; vazia = qualquer um");
            for (std::string& m : r.modos) m = simples(m);
            if (const Json* v = l.pegar("nivel"))
            {
                Leitor n = l.dentro("nivel", *v);
                n.inteiro("de", r.nivel_de, 0, 250), n.inteiro("ate", r.nivel_ate, 1, 250);
                if (r.nivel_de > r.nivel_ate) n.erro("de", "não pode ser maior que \"ate\"");
                n.resto();
            }
            if (const Json* v = l.pegar("custo"))
            {
                if (!v->is_object()) l.erro("custo", "é um grupo com o id do item e a quantidade: { \"Money\": 100 }; vazio = de graça");
                else
                    for (const auto& [id, n] : v->items())
                    {
                        if (n.is_number_integer() && n >= 1 && n <= 999999) r.custo.push_back({id, n.get<int>()});
                        else l.erro("custo." + id, "é um número inteiro, sem aspas, de 1 a 999999");
                    }
            }
            tempo_ou(l, "espera", "uma_vez", r.espera, 0);
            std::string x = "do_fim";
            l.escolha("espera_conta", x, {"do_fim", "do_comeco"}), r.do_fim = x == "do_fim";
            if (const Json* v = l.pegar("limite"))
            {
                Leitor n = l.dentro("limite", *v);
                n.inteiro("usos", r.usos, 0, 100), n.tempo("em", r.usos_em, 60, 366 * 86400), n.resto();
            }
            x = "barra", l.escolha("em_combate", x, {"barra", "deixa"}), r.combate_barra = x == "barra";
            zonas(l, "so_em", r.so_em), zonas(l, "nao_em", r.nao_em);
            l.resto();
        }
    }

    double distancia(const Lugar& a, const Lugar& b) { return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z); }
    double no_chao(const Lugar& a, const Lugar& b) { return std::hypot(a.x - b.x, a.y - b.y); }

    bool pode(const std::vector<std::string>& quem, const std::string& uid, const std::vector<std::string>& grupos)
    {
        const auto tem = [&](const std::string& g) { return std::count(grupos.begin(), grupos.end(), g) > 0; };
        return tem("admin") || std::any_of(quem.begin(), quem.end(), [&](const std::string& q) { return q == "todos" || q == uid || tem(q); });
    }
    size_t letras(const std::string& s) { return static_cast<size_t>(std::count_if(s.begin(), s.end(), [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; })); }
    bool id_vale(const std::string& s) { return !s.empty() && s.size() <= 32 && s[0] != '_' && s.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-_") == std::string::npos; }
    std::string id_de(const std::string& nome)
    {
        std::string r;
        for (const char c : simples(nome))
        {
            if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) r += c;
            else if (!r.empty() && r.back() != '-') r += '-';
        }
        r = r.substr(0, 32);
        while (!r.empty() && r.back() == '-') r.pop_back();
        return r;
    }
    bool comando_vale(const std::string& s) { return id_vale(s) && s[0] >= 'a' && s[0] <= 'z'; }
    bool uid_vale(const std::string& s) { return s.size() == 32 && s.find_first_not_of("0123456789ABCDEFabcdef") == std::string::npos; }
    std::string maiusculo(std::string s)
    {
        for (char& c : s)
            if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 32);
        return s;
    }

    std::vector<std::string> ler_vantagem(const std::string& id, const std::string& conteudo, Vantagem& v)
    {
        v = {}, v.id = id, v.nome = id, v.comando.ativo = true;
        std::vector<std::string> ruim;
        Json j;
        if (const std::string e = ler_json(conteudo, j); !e.empty()) return {e};
        Leitor l(j, "", ruim);
        l.sim("ativo", v.ativo), l.sim("na_lista", v.na_lista);
        if (const Json* x = l.pegar("nome"))
        {
            if (x->is_string() && !aparar(*x).empty() && letras(*x) <= 40) v.nome = aparar(*x);
            else l.erro("nome", "é um texto de 1 a 40 letras");
        }
        if (const Json* x = l.pegar("descricao")) x->is_string() && letras(*x) <= 200 ? void(v.descricao = *x) : l.erro("descricao", "é um texto de até 200 letras");
        std::string s;
        if (!j.contains("efeito")) l.pegar("efeito"), l.erro("efeito", "falta: é o que a vantagem faz, \"" + juntar(EFEITOS, "\" ou \"") + "\"");
        else
        {
            l.escolha("efeito", s, EFEITOS);
            if (!s.empty()) v.efeito = static_cast<Efeito>(std::find(EFEITOS.begin(), EFEITOS.end(), s) - EFEITOS.begin());
        }
        ler_comando(l, "comando", v.comando);
        if (v.comando.ativo && v.comando.nome.empty())
        {
            if (comando_vale(id)) v.comando.nome = id;
            else l.erro("comando.nome", "falta: é o nome do comando, sem a !");
        }
        ler_regras(l, v.regras);
        if (const Json* x = l.pegar("grupo"))
        {
            if (x->is_string() && (x->get<std::string>().empty() || id_vale(*x))) v.grupo = *x;
            else l.erro("grupo", "é uma palavra em minúsculas, igual nas vantagens que não se juntam; \"\" = junta com qualquer uma");
        }
        if (const Json* x = l.pegar("dura"))
        {
            Leitor d = l.dentro("dura", *x);
            tempo_ou(d, "tempo", "sempre", v.dura, 10);
            d.inteiro("mortes", v.mortes, 0, 100), d.sim("conta_fora", v.conta_fora), d.sim("so_no_modo", v.so_no_modo), d.resto();
        }
        if (const Json* x = l.pegar("guardar_itens"))
        {
            Leitor d = l.dentro("guardar_itens", *x);
            s = SOLTA[static_cast<size_t>(v.itens.solta)];
            d.escolha("solta", s, {SOLTA[0], SOLTA[1], SOLTA[2]}), d.resto();
            v.itens.solta = static_cast<int>(std::find(SOLTA.begin(), SOLTA.end(), s) - SOLTA.begin());
        }
        if (const Json* x = l.pegar("sem_pvp"))
        {
            Leitor d = l.dentro("sem_pvp", *x);
            d.sim("pals_de_base", v.sem_pvp.pals_de_base), d.sim("zona_de_pvp", v.sem_pvp.zona_livre), d.sim("luta_combinada", v.sem_pvp.combinado_livre), d.resto();
        }
        if (const Json* x = l.pegar("voltar_ao_corpo"))
        {
            Leitor d = l.dentro("voltar_ao_corpo", *x);
            d.tempo("janela", v.voltar.janela, 10, 86400);
            s = "bolsa", d.escolha("para", s, {"bolsa", "corpo"}), v.voltar.bolsa = s == "bolsa";
            d.numero("bolsa_ate", v.voltar.bolsa_ate_m, 1, 1000), d.numero("altura", v.voltar.altura_cm, 0, 1000), d.numero("z_minimo", v.voltar.z_minimo, -200000, 500000);
            d.inteiro("por_morte", v.voltar.por_morte, 1, 100), zonas(d, "nao_chega_em", v.voltar.nao_chega_em), d.sim("protecao_ao_chegar", v.voltar.protecao);
            if (const Json* p = d.pegar("ponto")) p->is_string() && (p->get<std::string>().empty() || id_vale(*p)) ? void(v.voltar.ponto = *p) : d.erro("ponto", "é o id de um ponto do alado-teleportes, que empresta as regras dele; \"\" = nenhum");
            d.resto();
        }
        if (const Json* x = l.pegar("achar_matador"))
        {
            Leitor d = l.dentro("achar_matador", *x);
            d.tempo("janela", v.matador.janela, 10, 86400), d.sim("direcao", v.matador.direcao), d.sim("sozinha", v.matador.sozinha), d.numero("z_minimo", v.matador.z_minimo, -200000, 500000);
            if (const Json* m = d.pegar("marcador"))
            {
                Leitor k = d.dentro("marcador", *m);
                k.sim("ativo", v.matador.marcador), k.tempo("a_cada", v.matador.a_cada, 5, 600), k.inteiro("icone", v.matador.icone, 0, 100), k.inteiro("tentativas", v.matador.tentativas, 1, 20), k.resto();
            }
            d.resto();
            if (v.efeito == ACHAR_MATADOR && v.matador.sozinha && !v.regras.custo.empty()) d.erro("sozinha", "não junta com \"custo\": ninguém paga pelo que não pediu");
        }
        if (j.contains("efeito"))
        {
            for (size_t i = 0; i < EFEITOS.size(); ++i)
                if (j.contains(EFEITOS[i]) && static_cast<Efeito>(i) != v.efeito) l.erro(EFEITOS[i], "só vale com \"efeito\": \"" + EFEITOS[i] + "\"; tire este grupo");
            if (!v.tem_tempo() && j.contains("dura")) l.erro("dura", "não vale com \"" + EFEITOS[v.efeito] + "\", que age na hora; tire este grupo");
            if (v.efeito == SEM_PVP && v.mortes) l.erro("dura.mortes", "só vale com \"efeito\": \"guardar_itens\"");
        }
        const auto todos = ler_textos(l, TEXTOS);
        for (const auto& [n, t] : todos)
            if (j.contains("textos") && j["textos"].is_object() && j["textos"].contains(n)) v.textos[n] = t;
        l.resto();
        return ruim;
    }

    Json vantagem_json(const Vantagem& v)
    {
        const Regras& r = v.regras;
        Json custo = Json::object();
        for (const auto& [id, n] : r.custo) custo[id] = n;
        Json j = {{"id", v.id}, {"nome", v.nome}, {"descricao", v.descricao}, {"ativo", v.ativo}, {"efeito", EFEITOS[v.efeito]}, {"grupo", v.grupo}, {"na_lista", v.na_lista}, {"comando", comando_json(v.comando)},
                  {"regras", {{"quem", r.quem}, {"modos", r.modos}, {"nivel", {{"de", r.nivel_de}, {"ate", r.nivel_ate}}}, {"custo", custo}, {"espera", r.espera == UMA_VEZ ? "uma_vez" : tempo_certo(r.espera)},
                              {"espera_conta", r.do_fim ? "do_fim" : "do_comeco"}, {"limite", {{"usos", r.usos}, {"em", tempo_certo(r.usos_em)}}}, {"em_combate", r.combate_barra ? "barra" : "deixa"}, {"so_em", r.so_em}, {"nao_em", r.nao_em}}}};
        if (v.tem_tempo()) j["dura"] = {{"tempo", v.dura == SEMPRE ? "sempre" : tempo_certo(v.dura)}, {"mortes", v.mortes}, {"conta_fora", v.conta_fora}, {"so_no_modo", v.so_no_modo}};
        if (v.efeito == GUARDAR_ITENS) j["guardar_itens"] = {{"solta", SOLTA[static_cast<size_t>(v.itens.solta)]}};
        if (v.efeito == SEM_PVP) j["sem_pvp"] = {{"pals_de_base", v.sem_pvp.pals_de_base}, {"zona_de_pvp", v.sem_pvp.zona_livre}, {"luta_combinada", v.sem_pvp.combinado_livre}};
        if (v.efeito == VOLTAR_AO_CORPO)
            j["voltar_ao_corpo"] = {{"janela", tempo_certo(v.voltar.janela)}, {"para", v.voltar.bolsa ? "bolsa" : "corpo"}, {"bolsa_ate", v.voltar.bolsa_ate_m}, {"altura", v.voltar.altura_cm}, {"z_minimo", v.voltar.z_minimo},
                                    {"por_morte", v.voltar.por_morte}, {"nao_chega_em", v.voltar.nao_chega_em}, {"ponto", v.voltar.ponto}, {"protecao_ao_chegar", v.voltar.protecao}};
        if (v.efeito == ACHAR_MATADOR)
            j["achar_matador"] = {{"janela", tempo_certo(v.matador.janela)}, {"direcao", v.matador.direcao}, {"sozinha", v.matador.sozinha}, {"z_minimo", v.matador.z_minimo},
                                  {"marcador", {{"ativo", v.matador.marcador}, {"a_cada", tempo_certo(v.matador.a_cada)}, {"icone", v.matador.icone}, {"tentativas", v.matador.tentativas}}}};
        return j;
    }

    Opcoes::Opcoes()
    {
        for (const auto& [n, t] : TEXTOS) textos[n] = t.padrao;
    }

    std::vector<std::string> ler_opcoes(const Json& c, Opcoes& o)
    {
        std::vector<std::string> ruim;
        const Json vazio = Json::object();
        o = {};
        Leitor l(c, "", ruim);
        const auto grupo = [&](Leitor& de, const char* k) { const Json* x = de.pegar(k); return de.dentro(k, x ? *x : vazio); };
        l.sim("ativo", o.ativo);
        {
            Leitor a = grupo(l, "admin");
            const auto lista = [&](const char* k, std::vector<std::string>& onde, bool uid) {
                const Json* v = a.pegar(k);
                if (!v) return;
                std::vector<std::string> n;
                bool certo = v->is_array();
                if (certo)
                    for (const Json& x : *v)
                    {
                        const std::string s = x.is_string() ? aparar(x) : "";
                        certo = certo && !s.empty() && (!uid || uid_vale(s));
                        n.push_back(uid ? maiusculo(s) : simples(s));
                    }
                certo ? void(onde = n) : a.erro(k, uid ? "é uma lista de uids, cada um com 32 letras e números" : "é uma lista de grupos do alado-comandos: [\"admin\"]");
            };
            lista("grupos", o.grupos, false), lista("uids", o.uids, true), a.resto();
        }
        {
            Leitor k = grupo(l, "comandos");
            ler_comando(k, "lista", o.c_lista), ler_comando(k, "dar", o.c_dar), ler_comando(k, "tirar", o.c_tirar), ler_comando(k, "recarregar", o.c_recarregar), k.resto();
        }
        l.tempo("intervalo", o.intervalo, 0, 3600), l.tempo("golpe_final", o.golpe_final, 0, 600);
        {
            Leitor b = grupo(l, "combate");
            b.sim("pvp", o.pvp), b.sim("modos", o.modos), b.resto();
        }
        {
            Leitor a = grupo(l, "avisos");
            a.sim("ativo", o.avisos), a.tempo("antes_de_acabar", o.antes_de_acabar, 0, 3600), a.sim("golpe_barrado", o.aviso_de_golpe), a.tempo("intervalo", o.aviso_intervalo, 1, 600), a.resto();
        }
        {
            Leitor e = grupo(l, "eventos");
            e.sim("enviar", o.enviar), e.sim("gravar", o.gravar), e.resto();
        }
        o.textos = ler_textos(l, TEXTOS);
        l.resto();
        for (std::string& t : ruim) t = "config.json: " + t;
        return ruim;
    }
}
