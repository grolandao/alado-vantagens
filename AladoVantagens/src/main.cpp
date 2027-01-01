// AladoVantagens: o que a pessoa liga por um comando, ou ganha do admin e da loja. O formato está em config.cpp, as contas (espera, limite, tempo,
// queda do servidor) em estado.cpp e o que lê o jogo em jogo.cpp. Aqui ficam os pedidos, a cobrança e a conversa com os outros módulos.
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <set>
#include <sstream>

#include <alado/alado.hpp>

#include "../include/alado_modos.h"
#include "../include/alado_pvp.h"
#include "../include/alado_vantagens.h"
#include "../include/alado_zonas.h"
#include "config.hpp"
#include "estado.hpp"
#include "jogo.hpp"

using alado::Json;
using alado::Resposta;
using namespace vantagens;
namespace fs = std::filesystem;

namespace
{
    constexpr size_t PAGINA = 900, MAXIMO = 200;
    constexpr int64_t OLHAR_MS = 250;                            // quem está voltando para o corpo
    constexpr int64_t PARTIR_MS = 20000, PONTO_MS = 600000;      // montado, o core faz descer antes; pelo alado-teleportes há a contagem dele
    constexpr int64_t CHEGAR_MS = 90000;                         // cliente lento carregando
    constexpr double PERTO = 3000, PERTO_Z = 10000;              // cm do destino em que se considera que chegou
    constexpr int64_t GUILDAS_MS = 30000, GRAVAR_MS = 60000, FAXINA_MS = 3600000;
    constexpr int64_t MESMA_QUEDA = 3, DO_CHAO_A_BOLSA = 600, DEPOIS_DA_BOLSA = 15; // segundos
    const char* const GOLPE = "/Script/Pal.PalPlayerController:DamageReactionComponent_ProcessDamage_ToServer_";
    const std::string NOSSA = "414C4144"; // "ALAD": como começam os ids dos marcadores daqui

    int64_t relogio() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
    int64_t hora() { return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count(); }
    bool ler_arquivo(const std::string& p, std::string& s)
    {
        std::ifstream f(p, std::ios::binary);
        std::ostringstream o;
        o << f.rdbuf();
        s = o.str();
        return static_cast<bool>(f);
    }
    bool gravar_arquivo(const std::string& p, const std::string& s) // inteiro ou nada
    {
        {
            std::ofstream f(p + ".tmp", std::ios::binary | std::ios::trunc);
            if (!(f << s) || !f.flush()) return false;
        }
        std::error_code e;
        fs::rename(p + ".tmp", p, e);
        return !e;
    }
    Json lugar_json(const Lugar& l) { return {{"x", std::round(l.x)}, {"y", std::round(l.y)}, {"z", std::round(l.z)}}; }
    std::string metros(double cm)
    {
        if (cm < 100000) return std::to_string(std::llround(cm / 100)) + " m";
        char t[32];
        std::snprintf(t, sizeof(t), "%.1f km", cm / 100000);
        for (char& c : t)
            if (c == '.') c = ',';
        return t;
    }
    using Campos = std::map<std::string, std::string>;
}

struct Pessoa
{
    std::string nome, bateu; // bateu: o último jogador que feriu esta pessoa
    int64_t bateu_em = 0, pedido_em = -1000000;
    bool pronta = false, mostrar = false; // mostrar: falta dizer quem a matou, quando renascer
    std::map<std::string, int64_t> dito;
};

struct Viagem
{
    std::string id, por;
    Lugar de, para;
    bool partiu = false, viu_indo = false, gratis = false;
    int64_t desde = 0;
};

struct Queda { Morte m; }; // a vida zerou, e ainda pode ser levantado

struct Solta // sem o alado-modos: o que foi decidido para a morte que está acontecendo
{
    std::string id; // vazio = como no servidor
    int valor = -1;
    int64_t em = 0, completa = 0;
};

struct Marca { std::string id, vantagem, matador; int64_t proxima = 0; int tentativas = 0; bool posta = false; };

struct Nao { std::string motivo; Campos v; }; // motivo vazio = pode

struct Vantagens : alado::Modulo
{
    Opcoes o;
    Estado estado;
    Todas todas;                                          // a última versão boa de cada arquivo, também as desligadas
    std::map<std::string, std::vector<std::string>> ruins; // arquivo -> o que está errado nele
    std::set<std::string> sem_item;                       // o custo pede um item que o jogo não tem
    std::map<std::string, std::string> nome_do_item;
    std::set<std::string> comandos;
    std::map<std::string, Pessoa> pessoas; // quem está no servidor
    std::map<std::string, Viagem> viagens;
    std::map<std::string, Queda> quedas;
    std::map<std::string, Solta> soltas;
    std::map<std::string, Marca> marcas;
    std::map<std::pair<std::string, std::string>, std::pair<std::string, int64_t>> no_modos; // (uid, vantagem) -> (chave, até quando) do pedido que está lá
    std::set<std::string> protegidos;                     // quem tem uma sem_pvp ligada
    std::vector<std::pair<std::set<std::string>, int64_t>> combinadas;
    std::map<std::string, std::set<std::string>> guildas; // id -> membros
    int64_t li_guildas = -GUILDAS_MS, gravei = 0, limpei = 0, falhou_gravar = 0;
    jogo::Achado tem;
    jogo::Golpe golpe;
    bool tem_golpes = false, tem_golpe_final = false, tem_morte = false, tem_renascer = false, troca_propria = false, modos_velho = false, mundo = false, procurei_com_gente = false;
    std::vector<std::string> sem_gancho;
    uint32_t serie = 0;
    struct { uint64_t ligadas = 0, dadas = 0, recusadas = 0, barrados = 0, mortes = 0, guardadas = 0, voltas = 0, falhas = 0, achadas = 0, sem_pagar = 0; } conta;

    static Vantagens*& eu() { static Vantagens* v = nullptr; return v; }

    void iniciar() override
    {
        eu() = this;
        for (const auto& t : ler_opcoes(config, o)) aviso(t);
        ler_vantagens();
        ler_estado();
        ligar_no_jogo();
        for (const auto& [uid, f] : estado.todas()) acertar(uid); // os pedidos ao alado-modos ficam na memória dele: depois de reiniciar, todos de novo
        gravar();
        acoes();
        criar_comandos();
        servico_dos_outros();
        ouvir_os_outros();
        a_cada(OLHAR_MS, [this] { olhar_viagens(); });
        a_cada(1000, [this] { passo(); });
        info(resumo());
    }

    std::string resumo() const
    {
        if (!o.ativo) return "desligado no config.json";
        std::vector<std::string> l;
        for (const auto& [id, v] : todas)
            if (ligada(id)) l.push_back(id);
        return (l.empty() ? "nenhuma vantagem ligada" : std::to_string(l.size()) + (l.size() == 1 ? " vantagem ligada: " : " vantagens ligadas: ") + juntar(l)) +
               (ruins.empty() ? "" : "; " + std::to_string(ruins.size()) + (ruins.size() == 1 ? " arquivo com erro" : " arquivos com erro"));
    }

    // --- Os arquivos -----------------------------------------------------------------------------------------------------------------

    std::vector<std::string> ler_vantagens()
    {
        std::vector<std::string> ruim;
        std::set<std::string> nomes;
        std::error_code e;
        ruins.clear();
        for (const auto& f : fs::directory_iterator(pasta() + "/vantagens", e))
            if (f.is_regular_file(e) && f.path().extension() == ".json" && f.path().filename().string()[0] != '_') nomes.insert(f.path().stem().string());
        size_t n = 0;
        for (const std::string& id : nomes)
        {
            if (++n > MAXIMO) { ruim.push_back("vantagens/: passou de " + std::to_string(MAXIMO) + " arquivos; os demais ficaram de fora"); break; }
            std::vector<std::string> erros;
            std::string t;
            Vantagem v;
            if (!id_vale(id)) erros = {"o nome do arquivo usa minúsculas, números, - e _, até 32 letras; seria " + id_de(id) + ".json"};
            else if (!ler_arquivo(pasta() + "/vantagens/" + id + ".json", t)) erros = {"não consegui ler"};
            else erros = ler_vantagem(id, t, v);
            if (erros.empty()) todas[id] = v;
            else
            {
                ruins[id] = erros;
                for (const auto& x : erros) ruim.push_back("vantagens/" + id + ".json: " + x);
                if (todas.count(id)) ruim.push_back("vantagens/" + id + ".json: continua valendo como estava antes");
            }
        }
        for (auto& [id, v] : todas)
            if (v.ativo && !nomes.count(id)) v.ativo = false, ruim.push_back("vantagens/" + id + ".json sumiu: ninguém mais liga. Quem já tem fica com ela até reiniciar; para tirar uma vantagem, use \"ativo\": false e deixe o arquivo");
        std::map<std::string, std::string> donos;
        for (const Comando* c : {&o.c_lista, &o.c_dar, &o.c_tirar, &o.c_recarregar})
            if (c->ativo) donos.emplace(c->nome, "config.json");
        for (auto& [id, v] : todas)
        {
            if (!v.ativo || !v.comando.ativo) continue;
            std::vector<std::string> l = v.comando.apelidos;
            l.insert(l.begin(), v.comando.nome);
            for (const auto& c : l)
                if (const auto [i, novo] = donos.emplace(c, "vantagens/" + id + ".json"); !novo && i->second != "vantagens/" + id + ".json")
                {
                    v.comando.ativo = false, ruim.push_back("vantagens/" + id + ".json: o !" + c + " já é de " + i->second + "; esta ficou sem comando");
                    break;
                }
        }
        estado.que_param(todas);
        if (mundo) conferir_itens(ruim);
        for (const auto& t : ruim) aviso(t);
        return ruim;
    }

    // Só com o mundo carregado dá para saber que item existe. Com custo errado a vantagem fica de fora: de graça é que não pode sair
    void conferir_itens(std::vector<std::string>& ruim)
    {
        sem_item.clear();
        for (const auto& [id, v] : todas)
            for (const auto& [item, n] : v.regras.custo)
            {
                if (nome_do_item.count(item)) continue;
                const Resposta x = chamar("item.ver", {{"item", item}});
                const Json d = x.dados();
                if (x.ok()) nome_do_item[item] = d.is_object() && d.contains("nome") && d["nome"].is_string() ? d["nome"].get<std::string>() : item;
                else if (v.ativo) sem_item.insert(id), ruim.push_back("vantagens/" + id + ".json: \"regras.custo\": o jogo não tem o item " + item + ". Ela fica desligada até você corrigir");
            }
    }

    bool ligada(const std::string& id) const
    {
        const auto i = todas.find(id);
        return o.ativo && i != todas.end() && i->second.ativo && !sem_item.count(id);
    }
    const Vantagem* a(const std::string& id) const { const auto i = todas.find(id); return i == todas.end() ? nullptr : &i->second; }
    bool usa(Efeito e) const // há vantagem ligada com este efeito, ou alguém ainda com uma
    {
        if (!o.ativo) return false;
        for (const auto& [id, v] : todas)
            if (v.efeito == e && v.ativo) return true;
        for (const auto& [uid, f] : estado.todas())
            for (const auto& [id, x] : f.ativas)
                if (const Vantagem* v = a(id); v && v->efeito == e) return true;
        return false;
    }

    // Pelo id, ou pelo nome sem ligar para maiúscula e acento
    Resposta achar(const std::string& escrito, std::string& id) const
    {
        const std::string s = simples(aparar(escrito));
        std::vector<std::string> ids, pelo_nome;
        for (const auto& [i, v] : todas)
        {
            if (i == s || (v.comando.ativo && v.comando.nome == s)) return id = i, alado::certo();
            ids.push_back(i);
            if (simples(v.nome) == s) pelo_nome.push_back(i);
        }
        if (pelo_nome.size() == 1) return id = pelo_nome[0], alado::certo();
        if (pelo_nome.size() > 1) return alado::falha(409, "ambiguo", "há mais de uma com esse nome: use o id (" + juntar(pelo_nome) + ")");
        return alado::falha(404, "nao_conheco", escrever(nullptr, "nao_conheco", {{"escrito", cortar(aparar(escrito), 40)}, {"parecido", parecido(s, ids)}}));
    }

    std::string do_estado() const { return pasta() + "/dados/vantagens.json"; }
    void ler_estado()
    {
        std::error_code e;
        fs::create_directories(pasta() + "/dados", e);
        if (!fs::exists(do_estado(), e)) return;
        std::string t, motivo;
        if (!ler_arquivo(do_estado(), t)) motivo = "não consegui ler";
        else
            try { estado.carregar(Json::parse(t), hora()); }
            catch (const std::exception& x) { motivo = x.what(); }
        if (motivo.empty()) return;
        fs::rename(do_estado(), do_estado() + ".estragado", e);
        erro("dados/vantagens.json está estragado (" + motivo + "). Guardei como vantagens.json.estragado e comecei do zero: ninguém tem vantagem ligada");
    }
    void gravar()
    {
        if (!estado.mudou) return;
        if (gravar_arquivo(do_estado(), estado.escrever(hora()).dump(1, ' ', false, Json::error_handler_t::replace))) { estado.mudou = false, gravei = relogio(), falhou_gravar = 0; return; }
        if (!falhou_gravar || relogio() - falhou_gravar > 60000) falhou_gravar = relogio(), erro("não consegui gravar dados/vantagens.json: o que foi pago agora se perde se o servidor reiniciar. Confira o espaço em disco e a permissão da pasta");
    }

    Resposta recarregar(const std::string& uid)
    {
        std::string t;
        Json c;
        std::string e = ler_arquivo(pasta() + "/config.json", t) ? ler_json(t, c) : "não consegui ler";
        if (e.empty() && !Json::accept(t, true)) e = "há uma vírgula sobrando antes de uma chave que fecha"; // o core não aceita: no próximo reinício o módulo não ligaria
        std::vector<std::string> ruim;
        if (e.empty()) ruim = ler_opcoes(c, o);
        else ruim.push_back("config.json: " + e + ". Fiquei com as opções de antes");
        for (const auto& x : ruim) aviso(x);
        const auto juntar_em = [&](const std::vector<std::string>& l) { ruim.insert(ruim.end(), l.begin(), l.end()); };
        juntar_em(ler_vantagens());
        for (size_t i = 0; i < EFEITOS.size(); ++i)
            if (usa(static_cast<Efeito>(i)) && !funciona(static_cast<Efeito>(i))) ruim.push_back("o efeito \"" + EFEITOS[i] + "\" não funciona ainda: se ele estava desligado quando o servidor ligou, reinicie; senão o motivo está no log");
        juntar_em(criar_comandos());
        if (mundo)
            for (const auto& x : o_que_falta()) aviso(x), ruim.push_back(x);
        for (const auto& [u, f] : estado.todas()) acertar(u);
        gravar();
        if (!ruim.empty() && !uid.empty()) janela(uid, "AladoVantagens", "Confira:\n\n- " + juntar(ruim, "\n- "));
        info("recarregado: " + resumo());
        return alado::certo({{"problemas", ruim}, {"mensagem", "Recarregado: " + resumo() + "."}});
    }

    // Uma regra que depende de um módulo que não está ligado. Cada uma com o efeito
    std::vector<std::string> o_que_falta() const
    {
        std::vector<std::string> l;
        const bool m = servico<AladoModos>("modos", ALADO_MODOS_VERSAO), z = servico<AladoZonas>("zonas", ALADO_ZONAS_VERSAO);
        const bool grupos = chamar("comandos.grupos", {{"jogador", std::string(32, '0')}}).codigo != 404;
        for (const auto& [id, v] : todas)
        {
            if (!ligada(id)) continue;
            const std::string f = "vantagens/" + id + ".json: ";
            if (!m && !v.regras.modos.empty()) l.push_back(f + "tem \"modos\", mas o alado-modos não está ligado: ninguém pode usar");
            if (!z && !v.regras.so_em.empty()) l.push_back(f + "tem \"so_em\", mas o alado-zonas não está ligado: ninguém pode usar");
            if (!z && !(v.regras.nao_em.empty() && v.voltar.nao_chega_em.empty())) l.push_back(f + "proíbe zonas, mas o alado-zonas não está ligado: a regra não vale");
            if (!grupos && v.regras.quem != std::vector<std::string>{"todos"}) l.push_back(f + "é só para alguns, mas o alado-comandos não está ligado: só passam os uids, e os admins do config.json");
            if (v.efeito != VOLTAR_AO_CORPO || v.voltar.ponto.empty()) continue;
            const Json pontos = chamar("teleportes.listar").dados();
            if (!pontos.is_array() || std::none_of(pontos.begin(), pontos.end(), [&](const Json& p) { return p.is_object() && p.value("id", "") == v.voltar.ponto; }))
                l.push_back(f + "tem \"ponto\", mas o alado-teleportes não está ligado ou não tem esse ponto: a pessoa vai direto, sem as regras dele");
        }
        return l;
    }

    // --- Textos e avisos -----------------------------------------------------------------------------------------------------------------

    std::string escrever(const Vantagem* v, const std::string& qual, const Campos& c = {}) const
    {
        if (v)
            if (const auto i = v->textos.find(qual); i != v->textos.end()) return cortar(montar(i->second, c), 450);
        const auto g = o.textos.find(qual);
        return cortar(montar(g != o.textos.end() ? g->second : qual, c), 450);
    }
    std::string nome_de(const std::string& uid) const
    {
        if (const auto i = pessoas.find(uid); i != pessoas.end() && !i->second.nome.empty()) return i->second.nome;
        const Ficha* f = estado.ver(uid);
        return f ? f->nome : "";
    }
    std::string nome_na_tela(const std::string& uid) const { const std::string n = nome_de(uid); return n.empty() ? "O jogador" : n; } // o jogador nunca lê um uid
    Campos campos(const std::string& uid, const Vantagem& v, Campos c = {}) const { return c["vantagem"] = v.nome, c["jogador"] = nome_de(uid), c; }
    std::string frase(const std::string& uid, const Vantagem& v, const std::string& qual, Campos c = {}) const { return escrever(&v, qual, campos(uid, v, std::move(c))); }
    void mandar(const std::string& uid, const std::string& t) const
    {
        if (o.avisos && !t.empty() && pessoas.count(uid)) chamar("mensagem.avisar", {{"jogador", uid}, {"texto", t}});
    }
    void dizer(const std::string& uid, const Vantagem& v, const std::string& qual, Campos c = {}) const { mandar(uid, frase(uid, v, qual, std::move(c))); }
    void janela(const std::string& uid, const std::string& titulo, const std::string& texto) const { chamar("mensagem.janela", {{"jogador", uid}, {"titulo", cortar(titulo, 60)}, {"texto", cortar(texto, PAGINA)}}); }

    void contar(const char* evento, const std::string& uid, const Vantagem& v, const std::string& texto, const Json& mais = Json::object(), bool grava = true) const
    {
        Json d = {{"uid", uid}, {"nome", nome_de(uid)}, {"vantagem", v.id}, {"titulo", v.nome}, {"efeito", EFEITOS[v.efeito]}, {"texto", nome_de(uid) + " " + texto + " " + v.nome}};
        d.update(mais);
        if (o.enviar) emitir(std::string("vantagens.") + evento, d);
        if (o.gravar && grava) d.erase("texto"), d["evento"] = evento, registrar("vantagens", d);
    }

    std::string custo_escrito(const Custo& c) const
    {
        std::vector<std::string> l;
        for (const auto& [id, n] : c)
        {
            const auto i = nome_do_item.find(id);
            l.push_back(std::to_string(n) + " " + (i == nome_do_item.end() ? id : i->second));
        }
        return juntar(l);
    }
    std::string mortes_escritas(int n) const { return !n ? "" : escrever(nullptr, n == 1 ? "mortes_uma" : "mortes_varias", {{"quantas", std::to_string(n)}}); }

    // --- Os outros módulos -----------------------------------------------------------------------------------------------------------------

    const AladoModos* os_modos() const { return servico<AladoModos>("modos", ALADO_MODOS_VERSAO); }
    std::string modo(const std::string& uid) const
    {
        char m[33] = {};
        if (const auto* s = os_modos()) s->modo_do_jogador(uid.c_str(), m);
        return m;
    }
    std::vector<std::string> grupos_de(const std::string& uid) const
    {
        std::vector<std::string> l;
        const Json d = chamar("comandos.grupos", {{"jogador", uid}}).dados(); // sem o alado-comandos, só "todos", os uids e os admins do config.json
        if (d.is_object() && d.contains("grupos") && d["grupos"].is_array())
            for (const Json& g : d["grupos"])
                if (g.is_string()) l.push_back(g);
        const bool admin = std::count(o.uids.begin(), o.uids.end(), uid) || std::any_of(l.begin(), l.end(), [&](const auto& g) { return std::count(o.grupos.begin(), o.grupos.end(), g) > 0; });
        l.erase(std::remove(l.begin(), l.end(), "admin"), l.end()); // quem é admin aqui, o config.json diz
        if (admin) l.push_back("admin");
        return l;
    }
    int nivel_de(const std::string& uid) const // -1 = não sei
    {
        for (const char* a : {"jogador.ver", "jogador.atributos"}) // montado, o primeiro não sabe
            if (const Json d = chamar(a, {{"jogador", uid}}).dados(); d.is_object() && d.contains("nivel") && d["nivel"].is_number()) return d["nivel"];
        return -1;
    }
    int64_t em_combate(const std::string& uid, bool teleporte) const
    {
        int64_t s = 0;
        if (o.pvp)
            if (const auto* p = servico<AladoPvp>("pvp", ALADO_PVP_VERSAO)) s = std::max<int64_t>(s, teleporte ? p->impede(uid.c_str(), ALADO_PVP_TELEPORTE) : p->em_combate(uid.c_str()));
        if (o.modos)
            if (const auto* m = os_modos()) s = std::max<int64_t>(s, m->em_combate(uid.c_str()));
        return s;
    }
    static bool esta_em(const AladoZonas* s, const AladoZona& z, const std::vector<std::string>& l)
    {
        return std::any_of(l.begin(), l.end(), [&](const std::string& n) { return n == z.id || s->tem_etiqueta(z.id, n.c_str()); });
    }
    std::optional<Lugar> onde(const std::string& uid) const { return tem.corpo && pessoas.count(uid) ? jogo::lugar(objeto(uid, ALADO_CORPO)) : std::nullopt; }

    // --- Pode usar? --------------------------------------------------------------------------------------------------------------------------

    bool funciona(Efeito e) const
    {
        if (!o.ativo) return false;
        if (e == GUARDAR_ITENS) return troca_propria || ALADO_MODOS_TEM(os_modos(), largar_queda);
        if (e == SEM_PVP) return tem_golpes;
        return tem_morte && tem.corpo;
    }

    Custo falta_pagar(const std::string& uid, const Custo& c) const
    {
        Custo falta;
        for (const auto& [id, n] : c)
        {
            const Json d = chamar("item.contar", {{"jogador", uid}, {"item", id}}).dados();
            const int t = d.is_object() && d.contains("tem") && d["tem"].is_number() ? d["tem"].get<int>() : 0;
            if (t < n) falta.push_back({id, n - t});
        }
        return falta;
    }
    bool de_graca(const std::string& uid, const Vantagem& v) const
    {
        const Ficha* f = estado.ver(uid);
        return estado.gratis(uid, v.id) > 0 || (v.efeito == ACHAR_MATADOR && f && f->morte && f->morte->usos.count(v.id)); // já pagou por esta morte
    }

    Nao conferir(const std::string& uid, const Vantagem& v) const
    {
        const Regras& r = v.regras;
        if (!ligada(v.id)) return {"desligada", {}};
        if (!funciona(v.efeito)) return {"indisponivel", {}};
        if (!pode(r.quem, uid, grupos_de(uid))) return {"quem", {}};
        if (r.nivel_de > 0 || r.nivel_ate < 250)
        {
            const int n = nivel_de(uid);
            if (n < r.nivel_de) return {"nivel", {{"nivel", std::to_string(r.nivel_de)}}};
            if (n > r.nivel_ate) return {"nivel_demais", {{"nivel", std::to_string(r.nivel_ate)}}};
        }
        if (!r.modos.empty() && !std::count(r.modos.begin(), r.modos.end(), modo(uid))) return {"modo", {}}; // sem o alado-modos ninguém tem modo: fica fechada, e o log diz por quê
        if (!r.so_em.empty() || !r.nao_em.empty())
        {
            const auto* s = servico<AladoZonas>("zonas", ALADO_ZONAS_VERSAO);
            AladoZona z{};
            const bool em = s && s->zona_do_jogador(uid.c_str(), &z);
            if ((!r.so_em.empty() && !(em && esta_em(s, z, r.so_em))) || (em && esta_em(s, z, r.nao_em))) return {"zona", {}};
        }
        if (r.combate_barra)
            if (const int64_t s = em_combate(uid, v.efeito == VOLTAR_AO_CORPO); s > 0) return {"combate", {{"tempo", tempo(s)}}};
        if (const Recusa x = estado.pode(uid, v, hora(), todas); !x.motivo.empty())
        {
            Campos c;
            if (x.falta > 0) c["tempo"] = tempo(x.falta);
            if (const Vantagem* q = a(x.outra)) c["outra"] = q->nome;
            c["usos"] = std::to_string(r.usos);
            return {x.motivo, c};
        }
        if (v.efeito == GUARDAR_ITENS && troca_propria)
            if (const int n = jogo::perda_do_servidor(); n >= 0 && n <= v.itens.solta) return {"a_toa", {}};
        if (!de_graca(uid, v))
            if (const Custo f = falta_pagar(uid, r.custo); !f.empty()) return {"custo", {{"custo", custo_escrito(f)}}};
        return {};
    }

    Resposta recusar(const std::string& uid, const Vantagem& v, const Nao& x)
    {
        ++conta.recusadas;
        contar("recusou", uid, v, "não pôde usar", {{"motivo", x.motivo}}, false);
        return alado::falha(x.motivo == "quem" ? 403 : x.motivo == "indisponivel" ? 503 : 409, x.motivo, frase(uid, v, x.motivo, x.v));
    }

    // Tudo ou nada: se um dos itens não sai, os que já saíram voltam
    bool cobrar(const std::string& uid, const Vantagem& v)
    {
        if (v.regras.custo.empty()) return true;
        if (!falta_pagar(uid, v.regras.custo).empty()) return false;
        Custo pago;
        for (const auto& [id, n] : v.regras.custo)
        {
            const Resposta r = chamar("item.cobrar", {{"jogador", uid}, {"item", id}, {"quantidade", n}});
            if (r.ok()) { pago.push_back({id, n}); continue; }
            for (const auto& [i, q] : pago)
                if (const Resposta d = chamar("item.dar", {{"jogador", uid}, {"item", i}, {"quantidade", q}}); !d.ok() || d.dados().value("faltou", 0) > 0)
                    erro("cobrei " + std::to_string(q) + " " + i + " de " + uid + " por " + v.id + ", a cobrança do resto falhou e não consegui devolver tudo: " + d.corpo.dump());
            return false;
        }
        return true;
    }
    static Json custo_json(const Custo& c)
    {
        Json j = Json::object();
        for (const auto& [id, n] : c) j[id] = n;
        return j;
    }
    bool gastar_gratis(const std::string& uid, const std::string& id)
    {
        if (estado.gratis(uid, id) <= 0) return false;
        Ficha& f = estado.de(uid);
        if (--f.gratis[id] <= 0) f.gratis.erase(id);
        return true;
    }

    // --- Usar --------------------------------------------------------------------------------------------------------------------------------

    Resposta usar(const std::string& uid, const Vantagem& v, const std::string& por)
    {
        if (viagens.count(uid) && v.efeito == VOLTAR_AO_CORPO) return recusar(uid, v, {"ja_indo", {}});
        if (const Nao x = conferir(uid, v); !x.motivo.empty()) return recusar(uid, v, x);
        return v.tem_tempo() ? comecar(uid, v, por) : v.efeito == VOLTAR_AO_CORPO ? voltar(uid, v, por) : achar_matador(uid, v, por);
    }

    void devolver_ficha(const std::string& uid, const std::optional<Ficha>& antes) { estado.de(uid) = antes.value_or(Ficha{}); }
    std::optional<Ficha> copia(const std::string& uid) const { const Ficha* f = estado.ver(uid); return f ? std::optional<Ficha>(*f) : std::nullopt; }

    // Primeiro a vantagem vale, e só então é cobrada. Sem pagar, tudo volta a como estava
    Resposta comecar(const std::string& uid, const Vantagem& v, const std::string& por)
    {
        const auto antes = copia(uid);
        const bool gratis = gastar_gratis(uid, v.id);
        estado.ligar(uid, v, hora(), v.dura, v.mortes, !gratis);
        std::string motivo = acertar(uid, v.id) ? "" : "indisponivel";
        if (motivo.empty() && !gratis && !cobrar(uid, v)) motivo = "cobranca";
        if (!motivo.empty()) return devolver_ficha(uid, antes), acertar(uid), gravar(), recusar(uid, v, {motivo, {}});
        estado.de(uid).nome = nome_de(uid);
        gravar(), ++conta.ligadas;
        const Custo custo = gratis ? Custo{} : v.regras.custo;
        contar("ligou", uid, v, "ligou", {{"por", por}, {"segundos", v.dura == SEMPRE ? Json() : Json(v.dura)}, {"mortes", v.mortes}, {"custo", custo_json(custo)}, {"gratis", gratis}});
        if (!custo.empty()) dizer(uid, v, "cobrado", {{"custo", custo_escrito(custo)}});
        return alado::certo({{"estado", "ligada"}, {"mensagem", frase(uid, v, "ligou", {{"tempo", v.dura == SEMPRE ? "" : tempo(v.dura)}, {"mortes", mortes_escritas(v.mortes)}})}});
    }

    // --- Voltar para o corpo -----------------------------------------------------------------------------------------------------------------

    Resposta voltar(const std::string& uid, const Vantagem& v, const std::string& por)
    {
        const Morte m = *estado.ver(uid)->morte;
        const auto de = onde(uid);
        if (!de || !jogo::de_pe(objeto(uid, ALADO_CORPO))) return recusar(uid, v, {"sem_corpo", {}});
        Lugar para = m.lugar;
        bool bolsa = false;
        if (std::vector<Lugar> l; v.voltar.bolsa && tem.bolsas && jogo::bolsas(objeto(uid, ALADO_PLAYERSTATE), uid, l))
        {
            double perto = v.voltar.bolsa_ate_m * 100;
            for (const Lugar& b : l)
                if (const double d = distancia(b, m.lugar); d <= perto) perto = d, para = b, bolsa = true;
        }
        const auto* s = servico<AladoZonas>("zonas", ALADO_ZONAS_VERSAO);
        AladoZona z{};
        if (para.z < v.voltar.z_minimo || (s && !v.voltar.nao_chega_em.empty() && s->zona_em(para.x, para.y, para.z, &z) && esta_em(s, z, v.voltar.nao_chega_em)) ||
            (s && ALADO_ZONAS_TEM(s, pode_entrar) && !s->pode_entrar(uid.c_str(), para.x, para.y, para.z, nullptr)))
            return recusar(uid, v, {"lugar_ruim", {}});
        para.z += v.voltar.altura_cm;
        Viagem& n = viagens[uid] = {v.id, por, *de, para, false, false, estado.gratis(uid, v.id) > 0, relogio()};
        Json d = {{"jogador", uid}, {"x", para.x}, {"y", para.y}, {"z", para.z}};
        Resposta r = alado::falha(404, "", "");
        if (!v.voltar.ponto.empty())
        {
            Json q = d;
            q["ponto"] = v.voltar.ponto, q["sem"] = {"custo", "espera"}; // o custo e a espera são daqui
            r = chamar("teleportes.ir", q);
            if (r.ok()) n.desde += PONTO_MS - PARTIR_MS;
        }
        if (r.codigo == 404) r = chamar("jogador.teleportar", d); // o evento jogador.teleportou chega aqui dentro, ou depois, se a pessoa estava montada
        if (!r.ok())
        {
            viagens.erase(uid);
            const std::string e = r.erro();
            if (!v.voltar.ponto.empty() && !r.corpo.value("mensagem", "").empty() && e != "ja_teleportando") return ++conta.recusadas, r;
            return recusar(uid, v, {e == "ja_teleportando" ? "teleporte_cedo" : e == "jogador_sem_corpo" || e == "jogador_carregando" ? "sem_corpo" : "falhou", {}});
        }
        return alado::certo({{"estado", "indo"}, {"mensagem", frase(uid, v, "indo", {{"onde", escrever(nullptr, bolsa ? "onde_bolsa" : "onde_corpo")}})}});
    }

    void olhar_viagens()
    {
        std::vector<std::string> l;
        for (const auto& [uid, v] : viagens) l.push_back(uid);
        for (const auto& uid : l)
        {
            Viagem& v = viagens.at(uid);
            const int64_t passou = relogio() - v.desde;
            if (!v.partiu)
            {
                if (passou > PARTIR_MS) falhar(uid, "nao_partiu");
                continue;
            }
            const auto e = onde(uid);
            const bool indo = jogo::viajando(objeto(uid, ALADO_PLAYERSTATE));
            v.viu_indo = v.viu_indo || indo;
            const bool perto = e && no_chao(*e, v.para) <= PERTO && std::abs(e->z - v.para.z) <= PERTO_Z, mudou = no_chao(v.de, v.para) > PERTO * 2 || std::abs(v.de.z - v.para.z) > PERTO_Z * 2;
            if (perto && (mudou || (!indo && (v.viu_indo || passou > 3000)))) chegar(uid);
            else if (passou > CHEGAR_MS || (!indo && e && v.viu_indo && passou > 10000)) falhar(uid, "nao_chegou");
        }
    }
    void falhar(const std::string& uid, const std::string& motivo)
    {
        const auto i = viagens.find(uid);
        if (i == viagens.end()) return;
        const Vantagem v = *a(i->second.id);
        viagens.erase(i), ++conta.falhas;
        contar("falhou", uid, v, "não conseguiu usar", {{"motivo", motivo}});
        if (motivo != "teleportes") dizer(uid, v, "falhou"); // o alado-teleportes já disse por quê
    }
    void chegar(const std::string& uid) // só agora é cobrado
    {
        const Viagem g = viagens.at(uid);
        const Vantagem v = *a(g.id);
        viagens.erase(uid), ++conta.voltas;
        const bool gratis = g.gratis && gastar_gratis(uid, v.id);
        estado.usou(uid, v, hora(), !gratis);
        gravar();
        Custo pago;
        if (!gratis)
            for (const auto& [id, n] : v.regras.custo)
            {
                int q = n;
                Resposta r = chamar("item.cobrar", {{"jogador", uid}, {"item", id}, {"quantidade", q}});
                if (!r.ok()) // jogou o item fora durante a tela de carregamento: paga o que ainda tem
                {
                    const Custo f = falta_pagar(uid, {{id, n}});
                    q = f.empty() ? n : n - f[0].second;
                    if (q > 0) r = chamar("item.cobrar", {{"jogador", uid}, {"item", id}, {"quantidade", q}});
                    ++conta.sem_pagar, aviso(nome_de(uid) + " (" + uid + ") usou " + v.id + " sem pagar tudo: " + id);
                }
                if (r.ok() && q > 0) pago.push_back({id, q});
            }
        if (!v.voltar.protecao) chamar("pvp.limpar", {{"jogador", uid}, {"o_que", "protecao"}});
        contar("usada", uid, v, "usou", {{"por", g.por}, {"custo", custo_json(pago)}, {"gratis", gratis}, {"posicao", lugar_json(g.para)}});
        if (!pago.empty()) dizer(uid, v, "cobrado", {{"custo", custo_escrito(pago)}});
        dizer(uid, v, "voltou");
    }

    // --- Achar quem matou ----------------------------------------------------------------------------------------------------------------------

    Resposta achar_matador(const std::string& uid, const Vantagem& v, const std::string& por)
    {
        const Morte m = *estado.ver(uid)->morte;
        const std::string nome = nome_de(m.matador).empty() ? m.nome_matador.empty() ? "O jogador" : m.nome_matador : nome_de(m.matador);
        const auto eu_ = onde(uid), ele = onde(m.matador);
        // Sem notícia dele, nada é cobrado
        if (!pessoas.count(m.matador)) return recusar(uid, v, {"matador_saiu", {{"matador", nome}}});
        if (!ele || !jogo::de_pe(objeto(m.matador, ALADO_CORPO))) return recusar(uid, v, {"matador_sumido", {{"matador", nome}}});
        if (ele->z < v.matador.z_minimo) return recusar(uid, v, {"matador_fundo", {{"matador", nome}}});
        if (!eu_) return recusar(uid, v, {"sem_corpo", {}});
        if (!m.usos.count(v.id))
        {
            const auto antes = copia(uid);
            const bool gratis = gastar_gratis(uid, v.id);
            estado.usou(uid, v, hora(), !gratis);
            if (!gratis && !cobrar(uid, v)) return devolver_ficha(uid, antes), recusar(uid, v, {"cobranca", {}});
            gravar(), ++conta.achadas;
            const Custo custo = gratis ? Custo{} : v.regras.custo;
            contar("usada", uid, v, "usou", {{"por", por}, {"custo", custo_json(custo)}, {"gratis", gratis}, {"matador", m.matador}});
            if (!custo.empty()) dizer(uid, v, "cobrado", {{"custo", custo_escrito(custo)}});
        }
        const std::string d = v.matador.direcao ? direcao(*eu_, *ele) : "";
        if (v.matador.marcador && tem.marcador && !marcas.count(uid))
        {
            char t[25];
            std::snprintf(t, sizeof(t), "%08X%08X%08X", static_cast<unsigned>(std::hash<std::string>{}(uid)), static_cast<unsigned>(hora()), ++serie);
            marcas[uid] = {NOSSA + t, v.id, m.matador, relogio() + 1000, 0, false};
            jogo::marcar(objeto(uid, ALADO_CONTROLE), jogo::POR, NOSSA + t, *ele, v.matador.icone, uid);
        }
        return alado::certo({{"matador", m.matador}, {"distancia_m", std::round(no_chao(*eu_, *ele) / 100)}, {"direcao", d},
                             {"mensagem", frase(uid, v, "matador", {{"matador", nome}, {"distancia", metros(no_chao(*eu_, *ele))}, {"direcao", d.empty() ? "" : escrever(&v, d)}, {"tempo", tempo(std::max<int64_t>(1, v.matador.janela - (hora() - m.em)))}})}});
    }

    void tirar_marca(const std::string& uid)
    {
        const auto i = marcas.find(uid);
        if (i == marcas.end()) return;
        if (pessoas.count(uid)) jogo::marcar(objeto(uid, ALADO_CONTROLE), jogo::TIRAR, i->second.id);
        marcas.erase(i);
    }
    void olhar_marcas()
    {
        std::vector<std::string> l, fim;
        for (const auto& [uid, m] : marcas)
            if (relogio() >= m.proxima) l.push_back(uid);
        for (const auto& uid : l)
        {
            Marca& m = marcas.at(uid);
            const Vantagem* v = a(m.vantagem);
            const Ficha* f = estado.ver(uid);
            if (!ligada(m.vantagem) || !v->matador.marcador || !f || !f->morte || f->morte->matador != m.matador || hora() - f->morte->em >= v->matador.janela) { fim.push_back(uid); continue; }
            std::vector<std::string> ids;
            std::string guilda;
            const bool esta = jogo::marcadores(objeto(uid, ALADO_PLAYERSTATE), ids, guilda) && std::count(ids.begin(), ids.end(), m.id);
            const auto ele = onde(m.matador);
            const std::string nome = nome_de(m.matador);
            m.proxima = relogio() + 1000;
            if (!m.posta)
            {
                if (esta) m.posta = true, m.proxima = relogio() + v->matador.a_cada * 1000, dizer(uid, *v, "marcado", {{"matador", nome}});
                else if (++m.tentativas >= v->matador.tentativas) dizer(uid, *v, "marcador_recusado", {{"matador", nome}, {"comando", v->comando.ativo ? "!" + v->comando.nome : ""}}), fim.push_back(uid);
                else if (ele) jogo::marcar(objeto(uid, ALADO_CONTROLE), jogo::POR, m.id, *ele, v->matador.icone, uid);
                continue;
            }
            if (!esta) { fim.push_back(uid); continue; } // alguém da guilda apagou
            m.proxima = relogio() + v->matador.a_cada * 1000;
            if (ele && ele->z >= v->matador.z_minimo) jogo::marcar(objeto(uid, ALADO_CONTROLE), jogo::MUDAR, m.id, *ele, v->matador.icone, uid);
        }
        for (const auto& uid : fim) tirar_marca(uid);
    }
    void limpar_marcas(const std::string& uid) // marcador daqui que ficou no save: o servidor caiu, ou o dono saiu antes do fim
    {
        std::vector<std::string> ids;
        std::string guilda;
        if (!o.ativo || !tem.marcador || !jogo::marcadores(objeto(uid, ALADO_PLAYERSTATE), ids, guilda)) return;
        for (const auto& id : ids)
            if (id.rfind(NOSSA, 0) == 0 && std::none_of(marcas.begin(), marcas.end(), [&](const auto& m) { return m.second.id == id; })) jogo::marcar(objeto(uid, ALADO_CONTROLE), jogo::TIRAR, id);
    }

    // --- Golpes -------------------------------------------------------------------------------------------------------------------------------

    const Vantagem* protegida(const std::string& uid) const
    {
        if (!protegidos.count(uid)) return nullptr;
        const int64_t t = hora();
        for (const auto& [id, x] : estado.ver(uid)->ativas)
            if (const Vantagem* v = a(id); v && v->efeito == SEM_PVP && estado.vale(uid, *v, modo(uid), t)) return v;
        return nullptr;
    }
    bool de_outra_guilda(const std::string& grupo, const std::string& uid) // os bichos soltos também têm grupo, que não está nesta lista
    {
        if (relogio() - li_guildas >= GUILDAS_MS)
        {
            li_guildas = relogio(), guildas.clear();
            const Json l = chamar("guilda.listar").dados();
            if (l.is_array())
                for (const Json& g : l)
                {
                    if (!g.is_object() || !g.contains("id")) continue;
                    auto& m = guildas[g["id"]];
                    const Json q = g.value("membros", Json::array());
                    for (const Json& x : q) m.insert(x.is_string() ? x.get<std::string>() : x.is_object() ? x.value("uid", "") : "");
                }
        }
        const auto i = guildas.find(grupo);
        return i != guildas.end() && !i->second.count(uid);
    }
    bool combinada(const std::string& x, const std::string& y) const
    {
        return std::any_of(combinadas.begin(), combinadas.end(), [&](const auto& c) { return c.second > relogio() && c.first.count(x) && c.first.count(y); });
    }

    // Um dos lados tem sem_pvp, e nada ali libera a luta?
    bool barrar(const jogo::Golpe& g)
    {
        if (!g.conta || g.atacante == g.vitima) return false;
        const bool base = g.alvo == jogo::PAL_DE_BASE || g.de_base;
        const Vantagem* dele = g.de_base ? nullptr : protegida(g.atacante);
        const Vantagem* do_outro = g.alvo == jogo::PAL_DE_BASE ? nullptr : protegida(g.vitima);
        const auto vale = [&](const Vantagem* v) {
            if (!v) return false;
            if (base) return v->sem_pvp.pals_de_base && de_outra_guilda(g.de_base ? g.atacante : g.vitima, g.de_base ? g.vitima : g.atacante);
            if (v->sem_pvp.combinado_livre && combinada(g.atacante, g.vitima)) return false;
            if (const auto* z = v->sem_pvp.zona_livre ? servico<AladoZonas>("zonas", ALADO_ZONAS_VERSAO) : nullptr; z && z->pvp_entre(g.atacante.c_str(), g.vitima.c_str()) == ALADO_ZONAS_LIBERADO) return false;
            return true;
        };
        const bool meu = vale(dele), outro = vale(do_outro);
        if (!meu && !outro) return false;
        ++conta.barrados;
        const auto p = pessoas.find(g.atacante);
        if (!o.aviso_de_golpe || g.de_base || p == pessoas.end()) return true;
        int64_t& dito = p->second.dito.try_emplace(meu ? "meu" : "dele", -1000000000).first->second;
        if (relogio() - dito < o.aviso_intervalo * 1000) return true;
        dito = relogio();
        const Campos c = {{"alvo", nome_na_tela(g.vitima)}};
        meu ? dizer(g.atacante, *dele, "barrou_meu", c) : dizer(g.atacante, *do_outro, "barrou_dele", c);
        return true;
    }

    void ligar_no_jogo()
    {
        const AladoModos* m = os_modos();
        modos_velho = m && !ALADO_MODOS_TEM(m, largar_queda);
        const bool itens = usa(GUARDAR_ITENS), pvp = usa(SEM_PVP), morte = usa(VOLTAR_AO_CORPO) || usa(ACHAR_MATADOR);
        if (!itens && !pvp && !morte) return; // nada ligado: nenhum gancho
        tem = jogo::iniciar();
        for (const auto& f : tem.falta) aviso("o jogo não tem " + f);
        const auto liga = [this](const std::string& f, int fase, std::function<void(alado::Chamada&)> g, int ordem = 0) {
            const bool certo = gancho(f, fase, std::move(g), ordem);
            if (!certo) sem_gancho.push_back(f.substr(f.find(':') + 1));
            return certo;
        };
        const bool final_ = usa(ACHAR_MATADOR) && o.golpe_final > 0;
        if ((pvp || final_) && tem.golpes)
        {
            const auto ponteiro = [](alado::Chamada& c, const char* n) { void** p = c.parametro<void*>(n); return p ? *p : nullptr; };
            const auto golpes = [&](const char* qual, std::function<jogo::Golpe(alado::Chamada&)> ler, bool em_gente) {
                const std::string f = std::string(GOLPE) + qual;
                bool certo = true;
                if (pvp) certo = liga(f, ALADO_PERMISSAO, [this, ler](alado::Chamada& c) { if (!protegidos.empty() && barrar(ler(c))) c.cancelar(); });
                if (final_ && em_gente) // a última ordem de VALOR lê com os dois ainda de pé; DEPOIS só roda se nenhum módulo barrou
                    tem_golpe_final = liga(f, ALADO_VALOR, [this, ler](alado::Chamada& c) { golpe = ler(c); }, 1000000) && liga(f, ALADO_DEPOIS, [this](alado::Chamada&) {
                        const jogo::Golpe g = std::exchange(golpe, {});
                        if (!g.conta || g.de_base || g.alvo != jogo::JOGADOR || g.atacante.empty() || g.atacante == g.vitima) return;
                        if (const auto i = pessoas.find(g.vitima); i != pessoas.end()) i->second.bateu = g.atacante, i->second.bateu_em = hora();
                    });
                return certo;
            };
            const bool x = golpes("ToEnemyPlayer", [ponteiro](alado::Chamada& c) { return jogo::em_inimigo(c.objeto(), ponteiro(c, "Defender")); }, true);
            const bool y = golpes("ToNPC", [ponteiro](alado::Chamada& c) { return jogo::em_pal(c.objeto(), ponteiro(c, "Defender")); }, false);
            const bool z = golpes("ToSelfPlayer", [](alado::Chamada& c) { return jogo::em_mim(c.objeto(), c.parametro<void*>("DefenderOtomo")); }, true);
            tem_golpes = pvp && x && y && z;
        }
        if (pvp && !tem_golpes) erro("o jogo mudou: não vejo todos os golpes. As vantagens com \"efeito\": \"sem_pvp\" ficam indisponíveis até sair uma versão nova");
        if (pvp && !tem.base) aviso("não vejo de que guilda é um Pal de base: \"pals_de_base\" não funciona");
        if (morte && tem.corpo)
        {
            tem_renascer = liga("/Script/Pal.PalPlayerState:RequestRespawn", ALADO_DEPOIS, [this](alado::Chamada& c) { confirmar(jogo::dono_de(c.objeto())); });
            tem_morte = liga("/Script/Pal.PalPlayerCharacter:OnDeadPlayer_Server", ALADO_VALOR, [this](alado::Chamada& c) { caiu(c); }, 1000000);
            if (!tem_renascer) aviso("não vejo quem renasce: quem é levantado pelos amigos também conta como morto");
            if (!tem.morto) aviso("não vejo quem deu o golpe que matou: vale o último jogador que bateu, até o \"golpe_final\"");
        }
        if (morte && !tem_morte) erro("o jogo mudou: não vejo quando um jogador morre. As vantagens com \"efeito\": \"voltar_ao_corpo\" e \"achar_matador\" ficam indisponíveis até sair uma versão nova");
        if (itens && modos_velho) erro("o alado-modos ligado é anterior ao 1.2.0, e é ele quem decide o que cai ao morrer: as vantagens com \"efeito\": \"guardar_itens\" ficam indisponíveis. Atualize o alado-modos");
        if (itens && !m)
        {
            const std::string t = jogo::ligar_mortes({[this](const std::string& uid) { soltas.erase(uid); }, [this](const std::string& uid) { return o_que_solta(uid); }, [this](const std::string& uid) { completou(uid); }});
            troca_propria = t.empty();
            if (!t.empty()) erro(t + ": as vantagens com \"efeito\": \"guardar_itens\" ficam indisponíveis até sair uma versão nova");
        }
        if (!sem_gancho.empty()) aviso("sem gancho em " + juntar(sem_gancho));
    }

    // --- A morte ------------------------------------------------------------------------------------------------------------------------------

    void caiu(alado::Chamada& c)
    {
        const std::string uid = jogo::dono_de(c.objeto());
        if (uid.empty()) return;
        Morte m;
        m.em = hora();
        if (const auto q = quedas.find(uid); q != quedas.end() && m.em - q->second.m.em < MESMA_QUEDA) return;
        if (const auto l = jogo::lugar(c.objeto())) m.tem_lugar = true, m.lugar = *l;
        const auto* info = tem.morto ? c.parametro<std::array<uint8_t, jogo::MORTO>>("DeadInfo") : nullptr;
        const std::optional<std::string> quem = info ? jogo::matador(info) : std::nullopt;
        if (quem) m.matador = *quem; // "" = foi um bicho
        else if (const auto p = pessoas.find(uid); p != pessoas.end() && !p->second.bateu.empty() && m.em - p->second.bateu_em <= o.golpe_final) m.matador = p->second.bateu;
        if (m.matador == uid) m.matador.clear();
        if (!m.matador.empty()) m.nome_matador = nome_de(m.matador);
        quedas[uid] = {m};
        if (!tem_renascer) confirmar(uid);
    }

    void confirmar(const std::string& uid) // não foi levantado: morreu
    {
        const auto q = quedas.find(uid);
        if (q == quedas.end()) return;
        const Morte m = q->second.m;
        quedas.erase(q), ++conta.mortes;
        tirar_marca(uid);
        // Quem morreu agora era o matador de quem o matou? Então está vingado
        if (const Ficha* f = m.matador.empty() ? nullptr : estado.ver(m.matador); f && f->morte && f->morte->matador == uid)
        {
            const std::string vingador = m.matador;
            for (const auto& [id, n] : f->morte->usos)
                if (const Vantagem* v = a(id); v && v->efeito == ACHAR_MATADOR && m.em - f->morte->em < v->matador.janela)
                {
                    dizer(vingador, *v, "vingou", {{"matador", nome_na_tela(uid)}}), contar("acabou", vingador, *v, "cumpriu", {{"motivo", "vingou"}, {"matador", uid}});
                    break;
                }
            estado.de(vingador).morte->matador.clear();
            tirar_marca(vingador);
        }
        estado.morreu(uid, m), estado.de(uid).nome = nome_de(uid);
        if (const auto p = pessoas.find(uid); p != pessoas.end()) p->second.mostrar = !m.matador.empty(), p->second.bateu.clear();
        gravar();
    }

    // --- O que cai, com o alado-modos: ele troca, e avisa quando usou ---

    // Faz o alado-modos e a lista de protegidos baterem com o que a pessoa tem. false = o pedido de "qual" não foi aceito
    bool acertar(const std::string& uid, const std::string& qual = {})
    {
        bool certo = true;
        const AladoModos* m = os_modos();
        const bool novo = ALADO_MODOS_TEM(m, largar_queda);
        const int64_t t = hora();
        const std::string modo_dele = m ? modo(uid) : "";
        const Ficha* f = estado.ver(uid);
        bool sem = false;
        std::vector<std::string> ids, usadas;
        if (f && o.ativo)
            for (const auto& [id, x] : f->ativas)
            {
                const Vantagem* v = a(id);
                if (!v) continue;
                if (v->efeito == SEM_PVP) sem = sem || estado.ativa(uid, id, t);
                else if (v->efeito == GUARDAR_ITENS && novo && estado.vale(uid, *v, modo_dele, t)) ids.push_back(id);
            }
        sem ? void(protegidos.insert(uid)) : void(protegidos.erase(uid));
        if (!novo) return certo;
        for (auto i = no_modos.lower_bound({uid, ""}); i != no_modos.end() && i->first.first == uid;)
        {
            const std::string id = i->first.second, chave = i->second.first;
            const Ativa* x = f && f->ativas.count(id) ? &f->ativas.at(id) : nullptr;
            if (std::count(ids.begin(), ids.end(), id) && x->chave == chave) { ++i; continue; }
            m->largar_queda("vantagens", uid.c_str(), chave.c_str());
            if (x && x->chave == chave) estado.trocar_chave(uid, id, t); // mudou de modo: volta com outro nome e as mortes que sobram
            i = no_modos.erase(i);
        }
        for (const auto& id : ids)
        {
            const Ativa x = f->ativas.at(id);
            const int64_t ate = x.parada >= 0 ? SEMPRE : x.ate; // parado, o tempo não corre: aqui é que se sabe quando acaba
            const auto i = no_modos.find({uid, id});
            if (i != no_modos.end() && i->second.second == ate) continue;
            AladoModosQueda q{};
            q.tamanho = sizeof(q), q.quem = "vantagens", q.uid = uid.c_str(), q.chave = x.chave.c_str();
            q.cai = a(id)->itens.solta, q.como = ALADO_MODOS_NO_MAXIMO, q.mortes = x.pedidas, q.segundos = ate == SEMPRE ? 0 : static_cast<int32_t>(std::max<int64_t>(1, ate - t));
            const int r = m->pedir_queda(&q);
            if (r == ALADO_MODOS_JA_USADO) { usadas.push_back(id); continue; } // o servidor caiu entre a morte e a nossa gravação
            if (r != ALADO_MODOS_ACEITO)
            {
                if (id == qual) certo = false;
                else if (i == no_modos.end()) detalhe("o alado-modos não aceitou o pedido de " + id + " para " + uid + " (" + std::to_string(r) + ")");
                continue;
            }
            no_modos[{uid, id}] = {x.chave, ate};
            AladoModosQuedaSituacao s{};
            if (x.pedidas && m->ver_queda("vantagens", uid.c_str(), x.chave.c_str(), &s) && x.pedidas - s.usadas != x.mortes && x.pedidas > s.usadas) estado.acertar_mortes(uid, id, x.pedidas - s.usadas);
        }
        for (const auto& id : usadas)
        {
            const std::string chave = estado.ver(uid)->ativas.at(id).chave;
            estado.acertar_mortes(uid, id, 1), estado.cobriu(uid, id, t), gravar();
            m->largar_queda("vantagens", uid.c_str(), chave.c_str());
            if (id == qual) certo = false;
            contar("acabou", uid, *a(id), "já tinha usado", {{"motivo", "mortes"}});
        }
        return certo;
    }

    void queda_usada(const Json& d)
    {
        if (d.value("quem", "") != "vantagens") return;
        const std::string uid = d.value("uid", ""), chave = d.value("chave", ""), caiu_ = d.value("caiu", "");
        std::string id;
        if (const Ficha* f = estado.ver(uid))
            for (const auto& [i, x] : f->ativas)
                if (x.chave == chave) id = i;
        const std::string do_nome = chave.substr(0, chave.rfind('-', chave.rfind('-') - 1)); // acabou enquanto a pessoa estava no chão
        const Vantagem* v = a(id.empty() ? do_nome : id);
        int restam = -1;
        if (!id.empty() && d.contains("restam") && d["restam"].is_number())
        {
            restam = d["restam"];
            estado.acertar_mortes(uid, id, std::max(1, restam + 1)), estado.cobriu(uid, id, hora());
            gravar();
        }
        if (d.contains("restam") && d["restam"] == 0) // gravado do lado de cá: o recibo pode sair
        {
            if (const auto* m = os_modos(); ALADO_MODOS_TEM(m, largar_queda)) m->largar_queda("vantagens", uid.c_str(), chave.c_str());
            no_modos.erase({uid, id});
        }
        if (v) guardou(uid, *v, caiu_, restam);
    }
    void guardou(const std::string& uid, const Vantagem& v, const std::string& caiu_, int restam)
    {
        ++conta.guardadas;
        dizer(uid, v, "guardou", {{"perda", escrever(&v, "perda_" + simples(caiu_))}});
        contar("usada", uid, v, "usou", {{"caiu", caiu_}, {"restam", restam < 0 ? Json() : Json(restam)}});
        if (restam == 0) contar("acabou", uid, v, "terminou", {{"motivo", "mortes"}});
    }

    // --- O que cai, sem o alado-modos: a troca é daqui ---

    int o_que_solta(const std::string& uid)
    {
        const int64_t t = hora();
        if (const auto i = soltas.find(uid); i != soltas.end() && (i->second.completa ? t - i->second.completa <= DEPOIS_DA_BOLSA : t - i->second.em <= DO_CHAO_A_BOLSA)) return i->second.valor;
        Solta s;
        s.em = t;
        const int normal = jogo::perda_do_servidor();
        s.id = o.ativo ? melhor(estado, todas, uid, "", normal < 0 ? 3 : normal, t) : "";
        if (!s.id.empty()) s.valor = a(s.id)->itens.solta;
        soltas[uid] = s;
        return s.valor;
    }
    void completou(const std::string& uid)
    {
        const auto i = soltas.find(uid);
        if (i == soltas.end() || i->second.completa) return;
        i->second.completa = hora();
        const std::string id = i->second.id;
        if (id.empty()) return;
        const int restam = estado.cobriu(uid, id, hora());
        gravar();
        guardou(uid, *a(id), SOLTA[static_cast<size_t>(i->second.valor)], restam);
    }

    // --- Dar e tirar --------------------------------------------------------------------------------------------------------------------------

    // segundos: -2 = o do arquivo. mortes: -1 = as do arquivo
    Resposta dar(const std::string& uid, const std::string& id, int64_t segundos, int mortes, int usos, bool avisa, const std::string& por)
    {
        const Vantagem v = *a(id);
        if (!ligada(id)) return alado::falha(409, "desligada", frase(uid, v, "desligada"));
        const bool na_hora = !v.tem_tempo();
        if (na_hora && (segundos != -2 || mortes >= 0)) return alado::falha(400, "parametro_invalido", id + " age na hora, e não tem tempo nem mortes: mande \"usos\", quantas vezes a pessoa pode usar de graça");
        if (na_hora && !usos) usos = 1;
        const Campos nome = {{"comando", v.comando.ativo ? "!" + v.comando.nome : ""}, {"quantas", std::to_string(usos)}};
        if (usos)
        {
            estado.de(uid).gratis[id] += usos;
            if (const std::string n = nome_de(uid); !n.empty()) estado.de(uid).nome = n;
            gravar(), ++conta.dadas;
            contar("ganhou", uid, v, "ganhou", {{"por", por}, {"usos", usos}});
            if (avisa) dizer(uid, v, "ganhou_usos", nome);
            return alado::certo({{"usos", estado.gratis(uid, id)}, {"mensagem", "Dado: " + std::to_string(usos) + "x " + v.nome + "."}});
        }
        if (!funciona(v.efeito)) return alado::falha(503, "indisponivel", frase(uid, v, "indisponivel"));
        if (const Recusa x = estado.pode(uid, v, hora(), todas); x.motivo == "outra") return alado::falha(409, "outra", "a pessoa já tem " + a(x.outra)->nome + ", do mesmo \"grupo\": tire antes, ou espere acabar");
        const auto antes = copia(uid);
        const int64_t dura = segundos == -2 ? v.dura : segundos;
        const Ativa x = estado.ligar(uid, v, hora(), dura, mortes < 0 ? v.mortes : mortes, false);
        if (!v.conta_fora && !pessoas.count(uid)) estado.saiu(uid, hora(), todas); // ganhou fora do servidor: começa a contar quando entrar
        if (!acertar(uid, id)) return devolver_ficha(uid, antes), acertar(uid), gravar(), alado::falha(503, "indisponivel", frase(uid, v, "indisponivel"));
        if (const std::string n = nome_de(uid); !n.empty()) estado.de(uid).nome = n;
        gravar(), ++conta.dadas;
        contar("ganhou", uid, v, "ganhou", {{"por", por}, {"segundos", dura == SEMPRE ? Json() : Json(dura)}, {"mortes", x.mortes}});
        const int64_t falta = Estado::falta(x, hora());
        if (avisa) dizer(uid, v, "ganhou", {{"tempo", falta == SEMPRE ? "" : tempo(falta)}, {"mortes", mortes_escritas(x.mortes)}});
        return alado::certo({{"falta_s", falta == SEMPRE ? Json() : Json(falta)}, {"mortes", x.mortes}, {"mensagem", "Dado: " + v.nome + (falta == SEMPRE ? "" : ", por " + tempo(falta)) + "."}});
    }

    bool tirar(const std::string& uid, const std::string& id, bool avisa, const std::string& por)
    {
        bool tinha = estado.desligar(uid, id, hora());
        if (estado.gratis(uid, id)) estado.de(uid).gratis.erase(id), tinha = true;
        if (!tinha) return false;
        acertar(uid), gravar();
        contar("acabou", uid, *a(id), "não tem mais", {{"motivo", "tirada"}, {"por", por}});
        if (avisa) dizer(uid, *a(id), "tirada");
        return true;
    }

    // --- O relógio ------------------------------------------------------------------------------------------------------------------------------

    void passo()
    {
        const int64_t t = hora();
        for (const auto& x : estado.vencer(t))
        {
            const Vantagem* v = a(x.id);
            if (!v) continue;
            const Recusa r = estado.pode(x.uid, *v, t, todas);
            dizer(x.uid, *v, "acabou", {{"tempo", ligada(x.id) && r.motivo == "espera" ? tempo(r.falta) : ""}});
            contar("acabou", x.uid, *v, "ficou sem", {{"motivo", "tempo"}});
            // No alado-modos ela venceu sozinha. Quem caiu antes disso ainda está coberto, e por isso o recibo só sai depois
            if (const auto i = no_modos.find({x.uid, x.id}); i != no_modos.end())
            {
                depois(static_cast<uint32_t>(DO_CHAO_A_BOLSA * 1000), [this, uid = x.uid, chave = i->second.first] { if (const auto* m = os_modos(); ALADO_MODOS_TEM(m, largar_queda)) m->largar_queda("vantagens", uid.c_str(), chave.c_str()); });
                no_modos.erase(i);
            }
        }
        std::vector<std::pair<std::string, std::string>> avisar;
        std::vector<std::string> com_ativa;
        for (const auto& [uid, f] : estado.todas())
        {
            if (!f.ativas.empty()) com_ativa.push_back(uid);
            if (o.antes_de_acabar && pessoas.count(uid))
                for (const auto& [id, x] : f.ativas)
                    if (const int64_t s = Estado::falta(x, t); !x.avisada && s > 0 && s <= o.antes_de_acabar && x.ate - x.desde > o.antes_de_acabar) avisar.push_back({uid, id});
        }
        for (const auto& [uid, id] : avisar)
        {
            Ativa& x = estado.de(uid).ativas.at(id);
            x.avisada = true;
            if (const Vantagem* v = a(id)) dizer(uid, *v, "acabando", {{"tempo", tempo(Estado::falta(x, t))}});
        }
        for (const auto& uid : com_ativa) acertar(uid); // alguém mudou de modo
        for (auto i = protegidos.begin(); i != protegidos.end();) i = protegida(*i) || (estado.ver(*i) && !estado.ver(*i)->ativas.empty()) ? std::next(i) : protegidos.erase(i);

        // Quem foi levantado não morreu
        std::vector<std::string> de_pe;
        for (const auto& [uid, q] : quedas)
            if (t - q.m.em > MESMA_QUEDA && pessoas.count(uid) && jogo::de_pe(objeto(uid, ALADO_CORPO))) de_pe.push_back(uid);
        for (const auto& uid : de_pe) quedas.erase(uid);
        std::erase_if(combinadas, [](const auto& c) { return c.second <= relogio(); });
        mostrar_matador();
        olhar_marcas();

        if (estado.algo_que_para(todas) && relogio() - gravei >= GRAVAR_MS) estado.mudou = true;
        if (relogio() - limpei >= FAXINA_MS) limpei = relogio(), estado.limpar(t, todas);
        gravar();
    }

    void mostrar_matador() // "sozinha": assim que a pessoa renasce
    {
        for (auto& [uid, p] : pessoas)
        {
            if (!p.mostrar || !jogo::de_pe(objeto(uid, ALADO_CORPO))) continue;
            p.mostrar = false;
            for (const auto& [id, v] : todas)
                if (v.efeito == ACHAR_MATADOR && v.matador.sozinha && ligada(id) && conferir(uid, v).motivo.empty())
                    if (const Resposta r = achar_matador(uid, v, "sozinha"); r.ok()) mandar(uid, r.dados().value("mensagem", ""));
        }
    }

    void ouvir_os_outros()
    {
        const auto uid = [](const Json& d) { return d.value("uid", ""); };
        ouvir("core.pronto", [this](const std::string&, const Json&) {
            mundo = true;
            std::vector<std::string> ruim;
            conferir_itens(ruim);
            for (const auto& t : ruim) erro(t);
            for (const auto& t : o_que_falta()) aviso(t);
            procurar_perda();
        });
        ouvir("jogador.entrou", [this, uid](const std::string&, const Json& d) { pessoas[uid(d)] = {}, pessoas[uid(d)].nome = d.value("nome", ""); });
        ouvir("jogador.pronto", [this, uid](const std::string&, const Json& d) {
            const std::string u = uid(d);
            Pessoa& p = pessoas[u];
            p.nome = d.value("nome", p.nome), p.pronta = true;
            if (!procurei_com_gente) procurar_perda(), procurei_com_gente = true; // há cópias que só nascem com alguém dentro
            estado.entrou(u, p.nome, hora());
            confirmar(u); // saiu caído, e voltou
            acertar(u), limpar_marcas(u), gravar();
        });
        ouvir("jogador.saiu", [this, uid](const std::string&, const Json& d) {
            const std::string u = uid(d);
            if (viagens.count(u)) falhar(u, "saiu");
            tirar_marca(u);
            pessoas.erase(u);
            estado.saiu(u, hora(), todas), acertar(u), gravar();
        });
        ouvir("jogador.teleportou", [this, uid](const std::string&, const Json& d) {
            const auto i = viagens.find(uid(d));
            if (i == viagens.end()) return;
            const bool meu = std::hypot(d.value("x", 0.0) - i->second.para.x, d.value("y", 0.0) - i->second.para.y) < 100;
            if (meu && !i->second.partiu) i->second.partiu = true, i->second.desde = relogio();
            else if (!meu) falhar(uid(d), "outro_teleporte");
        });
        ouvir("jogador.teleporte_falhou", [this, uid](const std::string&, const Json& d) { if (const auto i = viagens.find(uid(d)); i != viagens.end() && !i->second.partiu) falhar(uid(d), d.value("motivo", "recusado")); });
        for (const char* e : {"teleportes.cancelou", "teleportes.falhou"})
            ouvir(e, [this, uid](const std::string&, const Json& d) {
                const auto i = viagens.find(uid(d));
                if (i != viagens.end() && !a(i->second.id)->voltar.ponto.empty()) falhar(uid(d), "teleportes");
            });
        ouvir("modos.queda_usada", [this](const std::string&, const Json& d) { queda_usada(d); });
        ouvir("modos.excecao", [this](const std::string&, const Json& d) {
            const Json l = d.value("jogadores", Json::array());
            std::set<std::string> quem;
            for (const auto& u : l) if (u.is_string()) quem.insert(u);
            std::erase_if(combinadas, [&](const auto& c) { return c.first == quem; });
            if (d.value("evento", "") == "excecao_comecou") combinadas.push_back({quem, relogio() + static_cast<int64_t>(d.value("falta_s", 0.0) * 1000)});
        });
    }
    void procurar_perda()
    {
        if (!troca_propria) return;
        jogo::procurar_perda();
        const jogo::Perda p = jogo::conferir_perda();
        if (!p.copias || !p.troca) aviso("não achei o DeathPenalty do servidor: o que cai ao morrer fica como no PalWorldSettings.ini");
        else detalhe("DeathPenalty: " + std::to_string(p.copias) + " cópias");
    }

    // --- Comandos ---------------------------------------------------------------------------------------------------------------------------------

    std::string criar(const Comando& c, const char* quem, const char* acao_, const Json& dados, const Json& parametros)
    {
        Json j = {{"nome", c.nome}, {"ajuda", c.ajuda}, {"quem", quem}, {"acao", acao_}};
        if (!dados.empty()) j["dados"] = dados;
        if (!parametros.empty()) j["parametros"] = parametros;
        if (!c.apelidos.empty()) j["apelidos"] = c.apelidos;
        if (c.escondido) j["escondido"] = true;
        const Resposta x = chamar("comandos.criar", j);
        if (x.ok()) comandos.insert(c.nome);
        if (x.ok() || x.codigo == 404) return {};
        const std::string t = comandos.count(c.nome) ? "o !" + c.nome + " mudou, e a mudança vale depois de reiniciar o servidor" : "sem o comando !" + c.nome + ": " + x.corpo.value("mensagem", x.erro());
        return aviso(t), t;
    }
    // Só existe o comando do que está ligado. O alado-comandos não tira comando: o que foi desligado agora some ao reiniciar, e até lá responde que está desligado
    std::vector<std::string> criar_comandos()
    {
        std::vector<std::string> ruim;
        if (!o.ativo) return ruim;
        const auto por = [&](const Comando& c, const char* quem, const char* acao_, const Json& dados, const Json& parametros = Json::array()) {
            if (!c.ativo) return;
            if (std::string e = criar(c, quem, acao_, dados, parametros); !e.empty()) ruim.push_back(std::move(e));
        };
        por(o.c_recarregar, "admin", "vantagens.recarregar", Json::object());
        bool alguma = false, na_lista = false;
        for (const auto& [id, v] : todas)
        {
            if (!v.ativo) continue;
            alguma = true, na_lista = na_lista || v.na_lista;
            Comando c = v.comando;
            if (c.ajuda.empty()) c.ajuda = cortar(v.descricao.empty() ? v.nome : v.descricao, 100);
            por(c, "todos", "vantagens.comando", {{"vantagem", id}}); // quem pode é da vantagem: a recusa sai com o motivo
        }
        if (na_lista) por(o.c_lista, "todos", "vantagens.comando", {{"lista", true}});
        if (alguma)
        {
            por(o.c_dar, "admin", "vantagens.dar", {{"uid", "{jogador}"}, {"vantagem", "{vantagem}"}, {"tempo", "{tempo}"}}, Json::array({"jogador:jogador", "vantagem", "tempo...="}));
            por(o.c_tirar, "admin", "vantagens.tirar", {{"uid", "{jogador}"}, {"vantagem", "{vantagem}"}}, Json::array({"jogador:jogador", "vantagem"}));
        }
        return ruim;
    }

    Resposta lista(const std::string& uid) const
    {
        std::vector<std::string> l;
        const auto gs = grupos_de(uid);
        const int64_t t = hora();
        for (const auto& [id, v] : todas)
        {
            const Ativa* x = estado.ativa(uid, id, t);
            const int gratis = estado.gratis(uid, id);
            if (!x && !(ligada(id) && ((v.na_lista && pode(v.regras.quem, uid, gs)) || gratis))) continue;
            std::string e;
            if (x) e = escrever(&v, "lista_ligada", {{"tempo", Estado::falta(*x, t) == SEMPRE ? "" : tempo(Estado::falta(*x, t))}, {"mortes", mortes_escritas(x->mortes)}});
            else if (const Nao n = conferir(uid, v); !n.motivo.empty()) e = frase(uid, v, n.motivo, n.v);
            else e = escrever(&v, "lista_pode", {{"custo", gratis ? "" : custo_escrito(v.regras.custo)}, {"quantas", gratis ? std::to_string(gratis) : ""}});
            l.push_back("- " + v.nome + (v.comando.ativo ? " (!" + v.comando.nome + ")" : "") + ": " + e + (v.descricao.empty() ? "" : "\n   " + v.descricao));
        }
        if (l.empty()) return alado::certo({{"mensagem", escrever(nullptr, "lista_nenhuma", {{"jogador", nome_de(uid)}})}});
        janela(uid, escrever(nullptr, "lista"), juntar(l, "\n"));
        return alado::certo({{"mensagem", ""}});
    }

    // --- As ações -----------------------------------------------------------------------------------------------------------------------------------

    Json situacao(const std::string& uid) const
    {
        const int64_t t = hora();
        Json ativas = Json::array(), gratis = Json::object(), morte = nullptr;
        if (const Ficha* f = estado.ver(uid))
        {
            const std::string m = modo(uid);
            for (const auto& [id, x] : f->ativas)
            {
                const Vantagem* v = a(id);
                const int64_t s = Estado::falta(x, t);
                ativas.push_back({{"vantagem", id}, {"nome", v ? Json(v->nome) : Json()}, {"efeito", v ? Json(EFEITOS[v->efeito]) : Json()}, {"desde", x.desde}, {"falta_s", s == SEMPRE ? Json() : Json(s)}, {"parada", x.parada >= 0}, {"mortes", x.mortes},
                                  {"vale_agora", v && o.ativo && estado.vale(uid, *v, m, t)}, {"dada", !x.conta}});
            }
            gratis = f->gratis;
            if (f->morte) morte = {{"em", f->morte->em}, {"lugar", f->morte->tem_lugar ? lugar_json(f->morte->lugar) : Json()}, {"matador", f->morte->matador.empty() ? Json() : Json(f->morte->matador)}, {"nome_matador", f->morte->nome_matador}};
        }
        return {{"uid", uid}, {"nome", nome_de(uid)}, {"ativas", ativas}, {"gratis", gratis}, {"sem_pvp", quanto_protegido(uid) != 0}, {"ultima_morte", morte}};
    }

    void acoes()
    {
        const std::string J = R"("jogador":{"tipo":"jogador","obrigatorio":true})", V = R"("vantagem":{"tipo":"texto","min":1,"max":60,"obrigatorio":true,"descricao":"o id, que é o nome do arquivo, ou o nome"})",
                          U = R"("uid":{"tipo":"texto","min":32,"max":32,"obrigatorio":true,"descricao":"o jogador não precisa estar no servidor"})", A = R"("aviso":{"tipo":"booleano","padrao":true,"descricao":"false = o jogador não vê a mensagem"})";
        const auto uid_de = [](const Json& d, std::string& uid) {
            uid = maiusculo(d["uid"]);
            return uid_vale(uid) ? alado::certo() : alado::falha(400, "parametro_invalido", "\"uid\" tem 32 letras e números");
        };
        acao("vantagens.usar", R"({"descricao":"usa uma vantagem pelo jogador, com todas as regras e o custo dela","parametros":{)" + J + "," + V + "," + A + "}}", [this](const Json& d) {
            std::string id;
            if (auto r = achar(d["vantagem"], id); !r.ok()) return r;
            const Resposta r = usar(d["jogador"], *a(id), "acao");
            if (r.ok() && d["aviso"]) mandar(d["jogador"], r.dados().value("mensagem", ""));
            return r;
        });
        acao("vantagens.pode", R"({"descricao":"o jogador pode usar esta vantagem agora? Não liga nada","leitura":true,"parametros":{)" + J + "," + V + "}}", [this](const Json& d) {
            std::string id;
            if (auto r = achar(d["vantagem"], id); !r.ok()) return r;
            const Nao x = conferir(d["jogador"], *a(id));
            return alado::certo({{"pode", x.motivo.empty()}, {"motivo", x.motivo.empty() ? Json() : Json(x.motivo)}, {"mensagem", x.motivo.empty() ? "Pode usar." : frase(d["jogador"], *a(id), x.motivo, x.v)}});
        });
        acao("vantagens.dar", R"({"descricao":"dá uma vantagem, sem custo nem regra. Se já está ligada, soma. Para a loja e para o admin","parametros":{)" + U + "," + V + R"(,
            "tempo":{"tipo":"texto","max":40,"descricao":"\"1h\", \"1d 12h\" ou \"sempre\"; sem isto, o do arquivo"},"mortes":{"tipo":"inteiro","min":0,"max":100,"descricao":"quantas mortes cobre; 0 = todas as do tempo; sem isto, as do arquivo"},
            "usos":{"tipo":"inteiro","min":1,"max":1000,"descricao":"em vez de ligar agora, tantos usos de graça, para a pessoa usar quando quiser"},)" + A + "}}", [this, uid_de](const Json& d) {
            std::string uid, id;
            if (auto r = uid_de(d, uid); !r.ok()) return r;
            if (auto r = achar(d["vantagem"], id); !r.ok()) return r;
            int64_t s = -2;
            if (const std::string t = aparar(d.value("tempo", "")); t == "sempre") s = SEMPRE;
            else if (!t.empty() && (!ler_tempo(t, s) || s < 10 || s > 366 * 86400)) return alado::falha(400, "parametro_invalido", "o tempo se escreve assim: 30min, 1h, 1d 12h ou sempre");
            if (d.contains("usos") && (s != -2 || d.contains("mortes"))) return alado::falha(400, "parametro_invalido", "\"usos\" não junta com \"tempo\" nem com \"mortes\"");
            return dar(uid, id, s, d.value("mortes", -1), d.value("usos", 0), d["aviso"], "acao");
        });
        acao("vantagens.tirar", R"({"descricao":"tira uma vantagem ligada, e os usos de graça dela","parametros":{)" + U + "," + V + "," + A + "}}", [this, uid_de](const Json& d) {
            std::string uid, id;
            if (auto r = uid_de(d, uid); !r.ok()) return r;
            if (auto r = achar(d["vantagem"], id); !r.ok()) return r;
            return tirar(uid, id, d["aviso"], "acao") ? alado::certo({{"mensagem", "Tirado: " + a(id)->nome + "."}}) : alado::falha(409, "nao_tem", "a pessoa não tem " + a(id)->nome);
        });
        acao("vantagens.zerar", R"({"descricao":"apaga a espera e os usos contados de um jogador","parametros":{)" + U + R"(,"vantagem":{"tipo":"texto","min":1,"max":60,"descricao":"sem isto, de todas"}}})", [this, uid_de](const Json& d) {
            std::string uid, id;
            if (auto r = uid_de(d, uid); !r.ok()) return r;
            if (d.contains("vantagem"))
                if (auto r = achar(d["vantagem"], id); !r.ok()) return r;
            const int n = estado.zerar(uid, id);
            return gravar(), alado::certo({{"apagadas", n}});
        });
        acao("vantagens.ver", R"({"descricao":"o que um jogador tem: ligadas, usos de graça, se está protegido de PvP e a última morte","leitura":true,"parametros":{)" + U + "}}", [this, uid_de](const Json& d) {
            std::string uid;
            if (auto r = uid_de(d, uid); !r.ok()) return r;
            return alado::certo(situacao(uid));
        });
        acao("vantagens.listar", R"({"descricao":"todas as vantagens, até as desligadas e os arquivos com erro","leitura":true})", [this](const Json&) {
            Json l = Json::array();
            for (const auto& [id, v] : todas)
            {
                Json j = vantagem_json(v);
                j["ligada"] = ligada(id), j["funciona"] = funciona(v.efeito), j["erros"] = ruins.count(id) ? Json(ruins.at(id)) : Json::array(), l.push_back(std::move(j));
            }
            for (const auto& [id, e] : ruins)
                if (!todas.count(id)) l.push_back({{"id", id}, {"ligada", false}, {"erros", e}});
            return alado::certo(l);
        });
        acao("vantagens.recarregar", R"({"descricao":"lê o config.json e a pasta vantagens de novo, sem reiniciar","parametros":{"jogador":{"tipo":"jogador"}}})", [this](const Json& d) { return recarregar(d.value("jogador", "")); });
        acao("vantagens.diagnostico", R"({"descricao":"o que o módulo achou no jogo, e quanto já trabalhou","leitura":true})", [this](const Json&) { return diagnostico(); });
        // O que os comandos do chat chamam: a resposta é a mensagem para quem digitou
        acao("vantagens.comando", R"({"descricao":"o que os comandos do chat chamam","api":false,"parametros":{)" + J + R"(,"vantagem":{"tipo":"texto"},"lista":{"tipo":"booleano","padrao":false}}})", [this](const Json& d) {
            const std::string uid = d["jogador"];
            if (d["lista"]) return lista(uid);
            const Vantagem* q = a(d.value("vantagem", ""));
            if (!q) return alado::falha(404, "nao_conheco", escrever(nullptr, "nao_conheco", {{"escrito", d.value("vantagem", "")}}));
            const Vantagem v = *q;
            Pessoa& p = pessoas[uid];
            Resposta r;
            if (const int64_t s = (p.pedido_em + o.intervalo * 1000 - relogio() + 999) / 1000; s > 0) r = alado::falha(409, "cedo", frase(uid, v, "cedo", {{"tempo", tempo(s)}}));
            else p.pedido_em = relogio(), r = usar(uid, v, "comando");
            if (r.ok()) return r;
            return alado::certo({{"estado", "recusado"}, {"motivo", r.erro()}, {"mensagem", r.corpo.value("mensagem", r.erro())}}); // uma recusa é uma resposta, e não um erro do comando
        });
    }

    // --- O serviço e o diagnóstico --------------------------------------------------------------------------------------------------------------------

    int32_t quanto(const std::string& uid, const Vantagem& v) const
    {
        const Ativa* x = o.ativo && estado.vale(uid, v, modo(uid), hora()) ? estado.ativa(uid, v.id, hora()) : nullptr;
        if (!x) return 0;
        const int64_t s = Estado::falta(*x, hora());
        return s == SEMPRE ? ALADO_VANTAGENS_SEM_PRAZO : static_cast<int32_t>(s);
    }
    int32_t quanto_protegido(const std::string& uid) const
    {
        const Vantagem* v = tem_golpes ? protegida(uid) : nullptr; // sem ver os golpes ninguém está protegido, e dizer que sim o impediria de raidar por nada
        return v ? quanto(uid, *v) : 0;
    }
    void servico_dos_outros()
    {
        static const AladoVantagens TABELA = { // uma exceção não pode atravessar para o outro módulo
            sizeof(AladoVantagens),
            [](const char* uid) -> int32_t { try { return uid ? eu()->quanto_protegido(uid) : 0; } catch (...) { return 0; } },
            [](const char* uid, const char* id) -> int32_t { try { const Vantagem* v = uid && id ? eu()->a(id) : nullptr; return v && v->tem_tempo() ? eu()->quanto(uid, *v) : 0; } catch (...) { return 0; } },
            [](const char* uid, const char* id, int32_t s) -> int32_t {
                try
                {
                    const Vantagem* v = uid && id && uid_vale(uid) ? eu()->a(id) : nullptr;
                    return v && s >= -1 && eu()->dar(maiusculo(uid), id, s == 0 || !v->tem_tempo() ? -2 : s, -1, 0, true, "modulo").ok();
                }
                catch (...) { return 0; }
            },
            [](const char* uid, const char* id) -> int32_t { try { return uid && id && eu()->a(id) && eu()->tirar(maiusculo(uid), id, true, "modulo"); } catch (...) { return 0; } },
        };
        publicar("vantagens", ALADO_VANTAGENS_VERSAO, &TABELA);
    }

    Resposta diagnostico() const
    {
        size_t ativas = 0;
        for (const auto& [uid, f] : estado.todas()) ativas += f.ativas.size();
        Json efeitos = Json::object(), perda = nullptr, bolsas = nullptr;
        for (size_t i = 0; i < EFEITOS.size(); ++i) efeitos[EFEITOS[i]] = {{"usado", usa(static_cast<Efeito>(i))}, {"funciona", funciona(static_cast<Efeito>(i))}};
        if (troca_propria)
        {
            const jogo::Perda p = jogo::conferir_perda();
            perda = {{"copias", p.copias}, {"valor", p.valor >= 0 && p.valor < 4 ? Json(SOLTA[static_cast<size_t>(p.valor)]) : Json()}, {"troca_e_devolve", p.troca}};
        }
        const AladoModos* m = os_modos();
        return alado::certo({{"efeitos", efeitos}, {"o_que_cai", !o.ativo ? "desligado" : troca_propria ? "este modulo" : !m ? "como no servidor" : modos_velho ? "alado-modos velho: sem as vantagens de guardar_itens" : "alado-modos"}, {"death_penalty", perda},
                             {"jogo", {{"golpes", tem.golpes}, {"golpes_ligados", tem_golpes}, {"golpe_final", tem_golpe_final}, {"pal_de_base", tem.base}, {"corpo", tem.corpo}, {"quem_matou", tem.morto}, {"morte", tem_morte}, {"renascer", tem_renascer}, {"bolsas", tem.bolsas}, {"marcador", tem.marcador}, {"falta", tem.falta}, {"sem_gancho", sem_gancho}}},
                             {"outros", {{"modos", m != nullptr}, {"pvp", servico<AladoPvp>("pvp", ALADO_PVP_VERSAO) != nullptr}, {"zonas", servico<AladoZonas>("zonas", ALADO_ZONAS_VERSAO) != nullptr}}},
                             {"fichas", estado.todas().size()}, {"ativas", ativas}, {"protegidos", protegidos.size()}, {"pedidos_no_modos", no_modos.size()}, {"marcadores", marcas.size()}, {"viagens", viagens.size()},
                             {"contas", {{"ligadas", conta.ligadas}, {"dadas", conta.dadas}, {"recusadas", conta.recusadas}, {"golpes_barrados", conta.barrados}, {"mortes", conta.mortes}, {"mortes_guardadas", conta.guardadas}, {"voltas", conta.voltas}, {"voltas_falhas", conta.falhas}, {"matadores_achados", conta.achadas}, {"sem_pagar", conta.sem_pagar}}}});
    }
};

ALADO_MODULO(Vantagens, "vantagens", "1.0.0", "", "comandos,modos,pvp,zonas,teleportes")
