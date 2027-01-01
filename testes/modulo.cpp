// Carrega o AladoComandos e o AladoVantagens compilados num core de mentira, digita no chat, bate, mata e anda com gente pelo mapa. O registro de ações
// é o de verdade, do alado-core: os parâmetros são conferidos como no servidor. O relógio é falso: o tempo passa quando o teste manda.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <sstream>

#include <dlfcn.h>
#include <time.h>

#include "../AladoVantagens/include/alado_modos.h"
#include "../AladoVantagens/include/alado_pvp.h"
#include "../AladoVantagens/include/alado_vantagens.h"
#include "../AladoVantagens/include/alado_zonas.h"
#include "alado/alado.h"
#include "jogo_falso.hpp"
#include "puro/acoes.hpp"

using alado::Json;
using vantagens::Lugar;
static int certas = 0, erradas = 0;
#define CONFERE(x) ((x) ? void(++certas) : void((++erradas, std::cout << "ERRO linha " << __LINE__ << ": " #x "\n")))
template <typename A, typename B>
void igual(const A& a, const B& b, int linha)
{
    if (a == b) ++certas;
    else ++erradas, std::cout << "ERRO linha " << linha << ": veio [" << a << "], era [" << b << "]\n";
}
#define IGUAL(a, b) igual(std::string(a), std::string(b), __LINE__)

struct AladoModulo { std::string nome, config, pasta; };

static const std::string ADM = "A0000000000000000000000000000001", ANA = "B0000000000000000000000000000002", BIA = "C0000000000000000000000000000003", G1 = "D0000000000000000000000000000004";

struct Gancho { std::string funcao; int fase, ordem; AladoGanchoFn f; void* meu; };
struct Mundo
{
    AladoModulo m, vant;
    alado::Acoes acoes;
    std::vector<std::string> log;
    std::vector<std::pair<std::string, Json>> registros, eventos;
    std::vector<std::pair<std::string, std::string>> avisos, janelas; // uid, texto
    std::vector<std::pair<AladoTempoFn, void*>> tarefas;
    struct Relogio { AladoTempoFn f; void* meu; int64_t cada, proxima; };
    std::vector<Relogio> relogios, uma_vez;
    const AladoVantagens* servico = nullptr;
    std::map<std::string, const void*> servicos; // os dos outros módulos
    std::map<std::string, int64_t> foi;          // quando o core teleportou cada um
    std::vector<std::string> viagens, cobrancas;
    std::vector<std::tuple<std::string, AladoEventoFn, void*>> ouvintes;
    std::vector<Gancho> ganchos;
    AladoGanchoFn chat = nullptr;
    void* chat_meu = nullptr;
    std::map<std::string, std::string> online;
    std::map<std::string, std::string> guilda; // uid -> id
};
static Mundo* w = nullptr;
static JogoFalso g;
extern "C" JogoFalso* jogo_falso() { return &g; }

// O relógio do módulo é este: a função daqui vale também dentro do modulo.so. Começa numa sexta, 2026-01-02, às 12:00 em Brasília
static int64_t g_relogio = 1767366000000; // ms
extern "C" int clock_gettime(clockid_t, struct timespec* t)
{
    t->tv_sec = g_relogio / 1000, t->tv_nsec = g_relogio % 1000 * 1000000;
    return 0;
}

static int32_t chamar(const std::string& nome, const Json& d, Json* corpo = nullptr)
{
    const alado::Resposta r = w->acoes.executar(nome, d, {alado::Origem::modulo, "comandos", {}}, 0);
    if (corpo) *corpo = r.corpo;
    return r.codigo;
}

struct Digitou { std::string uid, texto; };

static const AladoApi API = {
    ALADO_CONTRATO, sizeof(AladoApi),
    [](AladoModulo* m, int32_t, const char* t) { w->log.push_back(m->nome + ": " + t); },
    [](AladoModulo*, const char* tipo, const char* d) -> int32_t { w->registros.push_back({tipo, Json::parse(d)}); return 1; },
    [](AladoModulo* m) -> const char* { return m->config.c_str(); },
    [](AladoModulo* m) -> const char* { return m->pasta.c_str(); },
    [](AladoModulo* m, const char* nome, const char* def, AladoAcaoFn f, void* meu) -> int32_t {
        const std::string e = w->acoes.criar(nome, m->nome, def, true, [f, meu](const Json& d, const alado::Origem&) {
            alado::Resposta r;
            f(d.dump().c_str(), "", [](void* p, int32_t c, const char* j) { static_cast<alado::Resposta*>(p)->codigo = c, static_cast<alado::Resposta*>(p)->corpo = Json::parse(j); }, &r, meu);
            return r;
        });
        if (!e.empty()) ++erradas, std::cout << "ação recusada: " << e << "\n";
        return e.empty();
    },
    [](AladoModulo*, const char* nome, const char* d, AladoDevolver receber, void* para) -> int32_t {
        Json c;
        const int32_t r = chamar(nome, Json::parse(d), &c);
        if (receber) receber(para, r, c.dump().c_str());
        return r;
    },
    [](AladoModulo*, const char* n, AladoEventoFn f, void* meu) -> int32_t { w->ouvintes.push_back({n, f, meu}); return 1; },
    [](AladoModulo*, const char* n, const char* d) -> int32_t { w->eventos.push_back({n, Json::parse(d)}); return 1; },
    [](AladoModulo* m, const char*, uint32_t, const void* t) -> int32_t { if (m->nome == "vantagens") w->servico = static_cast<const AladoVantagens*>(t); return 1; },
    [](AladoModulo*, const char* n, uint32_t) -> const void* { const auto i = w->servicos.find(n); return i == w->servicos.end() ? nullptr : i->second; },
    [](AladoModulo*, uint32_t ms, AladoTempoFn f, void* meu) -> int32_t { w->relogios.push_back({f, meu, ms, g_relogio + ms}); return 1; },
    [](AladoModulo* m, uint32_t ms, AladoTempoFn f, void* meu) -> int32_t { m->nome == "vantagens" ? w->uma_vez.push_back({f, meu, 0, g_relogio + ms}) : w->tarefas.push_back({f, meu}); return 1; },
    [](AladoModulo*, int32_t) {},
    [](AladoModulo*, const char* f, int32_t fase, int32_t ordem, AladoGanchoFn fn, void* meu) -> int32_t {
        if (std::string(f) == "/Script/Pal.PalPlayerController:EnterChat_Receive") w->chat = fn, w->chat_meu = meu;
        else w->ganchos.push_back({f, fase, ordem, fn, meu});
        return 1;
    },
    [](const AladoChamada*, const char* nome, int32_t* t) -> void* { static uint8_t morto[0x50]; return std::string(nome) == "DeadInfo" ? *t = 0x50, static_cast<void*>(morto) : nullptr; },
    [](const AladoChamada* c, const char* nome, char* destino, int32_t cabe) -> int32_t {
        if (std::string(nome) != "Message") return -1;
        const std::string& t = static_cast<Digitou*>(c->parametros)->texto;
        if (destino && cabe > 0) std::snprintf(destino, static_cast<size_t>(cabe), "%s", t.c_str());
        return static_cast<int32_t>(t.size());
    },
    [](void* o, char d[33]) -> int32_t { std::snprintf(d, 33, "%s", static_cast<Digitou*>(o)->uid.c_str()); return d[0] != 0; },
    [](const char* uid, int32_t) -> void* { const auto i = w->online.find(uid); return i == w->online.end() ? nullptr : const_cast<char*>(i->first.c_str()); },
};

static void evento(const std::string& n, const Json& d);
// O que o teleporte do core faz em cada teste. LENTO: a pessoa fica na tela de carregamento e só depois muda de lugar
enum { NA_HORA, LENTO, PRESO, RECUSA } modo_do_core = NA_HORA;
static std::map<std::string, Lugar> indo;
static std::string emperrado; // um item que o jogo não deixa cobrar
static void acoes_do_core()
{
    using alado::Origem;
    using alado::Resposta;
    auto& a = w->acoes;
    a.tipo("jogador", [](Json& v, Resposta& r) {
        if (v.is_string() && w->online.count(v)) return true;
        r = Resposta::falha(409, "jogador_offline", "o jogador não está no servidor");
        return false;
    });
    a.tipo("item", [](Json& v, Resposta& r) {
        if (v == "Money" || v == "Wood") return true;
        r = Resposta::falha(404, "item_desconhecido", "o jogo não tem esse item");
        return false;
    });
    const auto criar = [&](const char* n, const char* def, std::function<Resposta(const Json&)> f) {
        const std::string e = a.criar(n, "core", def, true, [f](const Json& d, const Origem&) { return f(d); });
        if (!e.empty()) ++erradas, std::cout << "ERRO: " << e << "\n";
    };
    criar("jogador.listar", R"({"leitura":true})", [](const Json&) {
        Json l = Json::array();
        for (const auto& [u, n] : w->online) l.push_back({{"uid", u}, {"nome", n}});
        return Resposta::certo(l);
    });
    criar("jogador.ver", R"({"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true}}})", [](const Json& d) {
        const std::string u = d["jogador"];
        return Resposta::certo({{"uid", u}, {"nome", w->online[u]}, {"nivel", g.gente[u].nivel}, {"guilda", w->guilda.count(u) ? Json(w->guilda[u]) : Json()}});
    });
    criar("jogador.atributos", R"({"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true}}})", [](const Json& d) { return Resposta::certo({{"nivel", g.gente[d["jogador"]].nivel}}); });
    criar("jogador.teleportar", R"({"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},"x":{"tipo":"numero"},"y":{"tipo":"numero"},"z":{"tipo":"numero"},"giro":{"tipo":"numero"}}})", [](const Json& d) {
        const std::string u = d["jogador"];
        Boneco& b = g.gente[u];
        if (!b.corpo) return Resposta::falha(409, "jogador_sem_corpo", "sem corpo");
        if (w->foi.count(u) && g_relogio - w->foi[u] < 10000) return Resposta::falha(409, "ja_teleportando", "cedo demais");
        if (modo_do_core == RECUSA) return Resposta::falha(422, "recusado_pelo_jogo", "o jogo não quis");
        w->foi[u] = g_relogio;
        w->viagens.push_back(w->online[u] + " -> " + std::to_string(static_cast<int>(d["x"].get<double>())) + (d.contains("giro") ? " giro " + std::to_string(static_cast<int>(d["giro"].get<double>())) : ""));
        const Lugar l{d["x"], d["y"], d["z"]};
        const Json e = {{"uid", u}, {"x", l.x}, {"y", l.y}, {"z", l.z}};
        if (modo_do_core == NA_HORA) b.l = l;
        else b.viajando = true, indo[u] = l;
        evento("jogador.teleportou", e);
        return Resposta::certo();
    });
    criar("item.ver", R"({"parametros":{"item":{"tipo":"item","obrigatorio":true}}})", [](const Json& d) { return Resposta::certo({{"id", d["item"]}, {"nome", d["item"] == "Money" ? Json("Moedas de Ouro") : Json()}}); });
    criar("item.contar", R"({"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},"item":{"tipo":"item","obrigatorio":true}}})", [](const Json& d) { return Resposta::certo({{"tem", g.gente[d["jogador"]].bolsa[d["item"]]}}); });
    criar("item.cobrar", R"({"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},"item":{"tipo":"item","obrigatorio":true},"quantidade":{"tipo":"inteiro","min":1,"obrigatorio":true}}})", [](const Json& d) {
        int& t = g.gente[d["jogador"]].bolsa[d["item"]];
        const int n = d["quantidade"];
        if (emperrado == d["item"].get<std::string>()) return Resposta::falha(500, "erro_interno", "o jogo não quis");
        if (t < n) { Resposta r = Resposta::falha(409, "nao_tem", "não tem"); r.corpo["dados"] = {{"tem", t}}; return r; }
        t -= n, w->cobrancas.push_back(w->online[d["jogador"]] + " " + std::to_string(n) + " " + d["item"].get<std::string>());
        return Resposta::certo();
    });
    criar("item.dar", R"({"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},"item":{"tipo":"item","obrigatorio":true},"quantidade":{"tipo":"inteiro","min":1,"obrigatorio":true}}})", [](const Json& d) {
        g.gente[d["jogador"]].bolsa[d["item"]] += d["quantidade"].get<int>();
        return Resposta::certo({{"entregue", d["quantidade"]}, {"faltou", 0}});
    });
    criar("guilda.listar", R"({"leitura":true})", [](const Json&) { return Resposta::certo({{{"id", G1}, {"nome", "Garra"}, {"membros", {{{"uid", BIA}, {"nome", "Bia"}}}}}}); });
    criar("mensagem.anunciar", R"({"parametros":{"texto":{"tipo":"texto","min":1,"obrigatorio":true},"onde":{"tipo":"texto","valores":["tela","chat"],"padrao":"tela"}}})", [](const Json&) { return Resposta::certo(); });
    criar("mensagem.avisar", R"({"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},"texto":{"tipo":"texto","min":1,"obrigatorio":true}}})", [](const Json& d) { w->avisos.push_back({d["jogador"], d["texto"]}); return Resposta::certo(); });
    criar("mensagem.janela", R"({"parametros":{"jogador":{"tipo":"jogador","obrigatorio":true},"texto":{"tipo":"texto","obrigatorio":true,"max":1000},"titulo":{"tipo":"texto","padrao":""}}})", [](const Json& d) {
        w->janelas.push_back({d["jogador"], d["titulo"].get<std::string>() + "|" + d["texto"].get<std::string>()});
        return Resposta::certo();
    });
}
// A tela de carregamento acabou: a pessoa aparece no destino, ou em outro lugar
static void carregou(const std::string& u, const Lugar* onde = nullptr) { g.gente[u].l = onde ? *onde : indo[u], g.gente[u].viajando = false; }

static const std::string COMANDOS = "/tmp/m/AladoComandos", VANT = "/tmp/m/AladoVantagens", CONFIG = VANT + "/config.json", ESTADO = VANT + "/dados/vantagens.json", PC = "/Script/Pal.PalPlayerController:DamageReactionComponent_ProcessDamage_ToServer_";

static void limpar() { w->avisos.clear(), w->janelas.clear(), w->registros.clear(), w->eventos.clear(); }
static void evento(const std::string& n, const Json& d)
{
    for (const auto& [nome, f, meu] : w->ouvintes)
        if (nome == n) f(n.c_str(), d.dump().c_str(), meu);
}
static std::string digita(const std::string& uid, const std::string& texto)
{
    limpar();
    Digitou d{uid, texto};
    AladoChamada c{&d, &d, nullptr, 0};
    w->chat(&c, w->chat_meu);
    if (!c.cancelada) return "(chat)";
    auto t = std::move(w->tarefas);
    w->tarefas.clear();
    for (const auto& [f, meu] : t) f(meu);
    std::string r;
    for (const auto& [u, x] : w->janelas) r += "[" + x + "]";
    for (const auto& [u, x] : w->avisos) r += u == uid ? x : "(outro) " + x;
    return r;
}
static bool tem(const std::string& onde, const std::string& t) { return onde.find(t) != std::string::npos; }
static bool no_log(const std::string& t) { return std::any_of(w->log.begin(), w->log.end(), [&](const auto& x) { return tem(x, t); }); }
static std::string ler(const std::string& p)
{
    std::ostringstream o;
    o << std::ifstream(p, std::ios::binary).rdbuf();
    return o.str();
}
static Json json_de(const std::string& p) { return Json::parse(ler(p), nullptr, true, true); }
static void escrever(const std::string& p, const std::string& t) { std::ofstream(p, std::ios::binary) << t; }
static bool ligar_um(AladoModulo& m, const std::string& pasta, const Json& config)
{
    static int n = 0;
    m = {m.nome, config.dump(), pasta};
    const std::string copia = "/tmp/modulo-" + std::to_string(++n) + ".so"; // o módulo é um por processo: cada partida carrega uma cópia
    std::filesystem::copy_file(pasta + "/modulo.so", copia, std::filesystem::copy_options::overwrite_existing);
    void* l = dlopen(copia.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!l) return std::cout << dlerror() << "\n", false;
    return reinterpret_cast<AladoIniciarFn>(dlsym(l, "alado_modulo_iniciar"))(&API, &m) == 1;
}
static void passar(int64_t ms)
{
    for (const int64_t fim = g_relogio + ms; g_relogio < fim;)
    {
        g_relogio += 50;
        for (auto& r : w->relogios)
            if (g_relogio >= r.proxima) r.proxima += r.cada, r.f(r.meu);
        for (size_t i = 0; i < w->uma_vez.size();)
            if (const auto r = w->uma_vez[i]; g_relogio >= r.proxima) w->uma_vez.erase(w->uma_vez.begin() + static_cast<long>(i)), r.f(r.meu);
            else ++i;
    }
}
static void entra(const std::string& uid, const std::string& nome, Lugar l = {500000, 500000, 0})
{
    w->online[uid] = nome, g.gente[uid] = {}, g.gente[uid].l = l;
    evento("jogador.entrou", {{"uid", uid}, {"nome", nome}}), evento("jogador.pronto", {{"uid", uid}, {"nome", nome}});
}
static void sai(const std::string& uid)
{
    const std::string nome = w->online[uid];
    w->online.erase(uid), evento("jogador.saiu", {{"uid", uid}, {"nome", nome}}), g.gente.erase(uid);
}

// Um golpe passa pelas fases, como no core. true = machucou
static bool bate(const std::string& de, const std::string& em, vantagens::jogo::Alvo alvo = vantagens::jogo::JOGADOR, const char* por = "ToEnemyPlayer", bool de_base = false)
{
    g.golpe = {true, alvo, de_base, de, em};
    AladoChamada c{const_cast<char*>(de.c_str()), nullptr, nullptr, 0};
    for (const int fase : {ALADO_PERMISSAO, ALADO_VALOR, ALADO_DEPOIS})
        for (const auto& x : std::vector<Gancho>(w->ganchos))
            if (x.funcao == PC + por && x.fase == fase && !c.cancelada) x.f(&c, x.meu);
    return !c.cancelada;
}
static void chama(const std::string& funcao, const std::string& uid)
{
    AladoChamada c{const_cast<char*>(uid.c_str()), nullptr, nullptr, 0};
    Digitou quem{uid, ""};
    c.objeto = const_cast<char*>(uid.c_str());
    for (const int fase : {ALADO_PERMISSAO, ALADO_VALOR, ALADO_DEPOIS})
        for (const auto& x : std::vector<Gancho>(w->ganchos))
            if (x.funcao == funcao && x.fase == fase) x.f(&c, x.meu);
    CONFERE(!c.cancelada);
}
static const char *ZEROU = "/Script/Pal.PalPlayerCharacter:OnDeadPlayer_Server", *RENASCE = "/Script/Pal.PalPlayerState:RequestRespawn";
// A vida zera; por = quem deu o golpe final ("" = bicho, nada = ninguém)
static void cai(const std::string& uid, std::optional<std::string> por = std::nullopt) { g.matador = por, g.gente[uid].de_pe = false, chama(ZEROU, uid); }
static void renasce(const std::string& uid, Lugar l = {900000, 900000, 0}) { chama(RENASCE, uid), g.gente[uid].l = l, g.gente[uid].de_pe = true; }
static void morre(const std::string& uid, std::optional<std::string> por = std::nullopt) { cai(uid, por), passar(1000), renasce(uid), passar(1000); }
// A morte sem o alado-modos, do jeito que o jogo chama: a vida, o fim no chão, a batalha e a bolsa. Devolve o que caiu
static int perde(const std::string& uid)
{
    const auto valor = [&] { const int v = g.morte.solta(uid); return v < 0 ? g.perda : v; };
    g.morte.caiu(uid);
    const int a = valor();
    passar(2000);
    CONFERE(valor() == a), g.morte.completou(uid);
    CONFERE(valor() == a), g.morte.completou(uid);
    return a;
}

static void vantagem(const std::string& id, const Json& j) { escrever(VANT + "/vantagens/" + id + ".json", j.dump(1)); }
static const std::vector<std::string> FABRICA = {"seguro", "vivo", "intacto", "resurgir", "vinganca"};
static std::map<std::string, std::string> de_fabrica_;
static void sem_arquivos(bool dados = true)
{
    for (const auto& f : std::filesystem::directory_iterator(VANT + "/vantagens"))
        if (f.path().filename() != "_modelo.json") std::filesystem::remove(f.path());
    if (dados) std::filesystem::remove_all(VANT + "/dados");
    for (const auto& n : FABRICA) escrever(VANT + "/vantagens/" + n + ".json", de_fabrica_[n]);
}
// Liga uma das de fábrica, com o que o teste quer mudar
static void usar(const std::string& id, const Json& muda = Json::object())
{
    Json j = Json::parse(de_fabrica_[id]);
    j["ativo"] = true, j.merge_patch(muda), vantagem(id, j);
}
static Json g_config;
static std::map<std::string, const void*> g_servicos;
static std::function<void()> g_antes = [] {}; // muda o jogo de mentira antes de o módulo ligar
static void ligar(bool gente = true)
{
    delete w;
    w = new Mundo;
    g = {}, g_antes(), indo.clear(), modo_do_core = NA_HORA, emperrado.clear(), w->servicos = g_servicos;
    acoes_do_core();
    w->m.nome = "comandos", w->vant.nome = "vantagens";
    Json c = json_de(COMANDOS + "/config.json");
    c["grupos"] = {{"admin", {ADM}}, {"vip", {BIA}}}, c["intervalo_ms"] = 0;
    CONFERE(ligar_um(w->m, COMANDOS, c));
    CONFERE(ligar_um(w->vant, VANT, g_config));
    evento("core.pronto", {{"versao", "1.0.0"}});
    if (gente) entra(ADM, "Chefe [ADM]"), entra(ANA, "Ana"), entra(BIA, "Bia Lima"), g.gente[ANA].bolsa["Money"] = g.gente[BIA].bolsa["Money"] = 1000, passar(12000);
    limpar();
}
static std::string eventos()
{
    std::string r;
    for (const auto& [n, d] : w->eventos)
        if (n.rfind("vantagens.", 0) == 0) r += (r.empty() ? "" : "; ") + n.substr(10) + ": " + d["texto"].get<std::string>() + (d.contains("motivo") ? " [" + d["motivo"].get<std::string>() + "]" : "");
    w->eventos.clear();
    return r;
}
static std::string avisos()
{
    std::string r;
    for (const auto& [u, x] : w->avisos) r += w->online[u] + ": " + x + ";";
    w->avisos.clear();
    return r;
}
static std::string junta(std::vector<std::string>& l)
{
    std::string r;
    for (const auto& x : l) r += (r.empty() ? "" : "; ") + x;
    l.clear();
    return r;
}
static std::string cobrancas() { return junta(w->cobrancas); }
static Json dados(const std::string& a, const Json& d = Json::object(), int codigo = 200)
{
    Json c;
    const int r = chamar(a, d, &c);
    if (r != codigo) ++erradas, std::cout << "ERRO: " << a << " deu " << r << ": " << c.dump() << "\n";
    else ++certas;
    return c.contains("dados") ? c["dados"] : c;
}
static const Json PAGA = {{"regras", {{"custo", {{"Money", 100}}}}}};

static void de_fabrica()
{
    sem_arquivos(), ligar();
    CONFERE(no_log("nenhuma vantagem ligada") && !no_log("erro"));
    CONFERE(w->ganchos.empty()); // nada ligado, nenhum gancho
    for (const auto& n : FABRICA) CONFERE(!tem(digita(ANA, "!" + n), "ligada"));
    CONFERE(tem(digita(ADM, "!vantagensrecarregar"), "Recarregado: nenhuma vantagem ligada."));
    IGUAL(std::to_string(dados("vantagens.listar").size()), "5");
    CONFERE(!w->servico->sem_pvp(ANA.c_str()) && !w->servico->dar(ANA.c_str(), "vivo", 0) && !w->servico->tem(ANA.c_str(), "vivo"));
    CONFERE(!std::filesystem::exists(ESTADO)); // e nada é gravado

    Json c = g_config;
    c["ativo"] = false, std::swap(c, g_config), usar("vivo"), ligar();
    CONFERE(no_log("desligado no config.json") && w->ganchos.empty() && !dados("vantagens.pode", {{"jogador", ANA}, {"vantagem", "vivo"}})["pode"].get<bool>());
    std::swap(c, g_config);
}

static void seguro()
{
    sem_arquivos(), usar("seguro", PAGA), usar("intacto", PAGA), ligar();
    IGUAL(std::to_string(perde(ANA)), "2"); // sem vantagem, como no servidor
    passar(20000);
    IGUAL(digita(ANA, "!seguro"), "Pagou 100 Moedas de Ouro por Seguro.Seguro: ligada por 1 h."), IGUAL(cobrancas(), "Ana 100 Money");
    IGUAL(digita(ANA, "!seguro"), "Espere 3 s para pedir de novo."), passar(3000);
    CONFERE(tem(digita(ANA, "!seguro"), "Seguro já está ligada. Acaba em 1 h") && cobrancas().empty());
    limpar(), IGUAL(std::to_string(perde(ANA)), "1"), IGUAL(avisos(), "Ana: Seguro: caiu só a mochila, e o equipamento ficou.;");
    passar(20000), IGUAL(std::to_string(perde(ANA)), "1"); // vale para todas as mortes do tempo
    passar(20000), IGUAL(std::to_string(perde(BIA)), "2"); // e só para quem ligou
    // Com a próxima morte também coberta, vale a que solta menos, e ela se gasta uma vez só
    limpar(), passar(3000);
    CONFERE(tem(digita(ANA, "!intacto"), "Intacto: ligada, vale na sua próxima morte."));
    passar(20000), limpar();
    IGUAL(std::to_string(perde(ANA)), "0");
    IGUAL(eventos(), "usada: Ana usou Intacto; acabou: Ana terminou Intacto [mortes]");
    passar(20000), IGUAL(std::to_string(perde(ANA)), "1");
    // Foi levantado: nada se gasta
    passar(3600000), limpar(), CONFERE(tem(digita(ANA, "!intacto"), "ligada"));
    g.morte.caiu(ANA), CONFERE(g.morte.solta(ANA) == 0), passar(700000);
    CONFERE(dados("vantagens.ver", {{"uid", ANA}})["ativas"].size() == 1);
    // O servidor já não tira nada: pagar seria à toa
    g.perda = 0, limpar(), cobrancas();
    IGUAL(digita(BIA, "!intacto"), "Neste servidor já não cai mais do que Intacto deixa cair."), IGUAL(cobrancas(), "");
    passar(20000), IGUAL(std::to_string(perde(ANA)), "0"), CONFERE(dados("vantagens.ver", {{"uid", ANA}})["ativas"].size() == 1); // e a compra não se gasta
    // Acaba, avisa antes, e a espera conta do fim
    sem_arquivos(), usar("seguro"), ligar();
    digita(ANA, "!seguro"), limpar(), passar(3541000);
    CONFERE(tem(avisos(), "Seguro acaba em "));
    passar(61000);
    IGUAL(avisos(), "Ana: Seguro acabou. Dá para usar de novo em 1 h.;"), IGUAL(eventos(), "acabou: Ana ficou sem Seguro [tempo]");
    CONFERE(tem(digita(ANA, "!seguro"), "Seguro: de novo em 1 h"));
}

static void cobranca()
{
    sem_arquivos(), usar("seguro", {{"regras", {{"custo", {{"Money", 100}, {"Wood", 5}}}}}}), ligar();
    IGUAL(digita(ANA, "!seguro"), "Falta 5 Wood para usar Seguro."), IGUAL(cobrancas(), "");
    // Um dos itens não sai: o outro volta, e a vantagem não liga
    g.gente[ANA].bolsa["Wood"] = 10, emperrado = "Wood", passar(3000);
    IGUAL(digita(ANA, "!seguro"), "Não consegui cobrar. Seguro não foi ligada."), IGUAL(std::to_string(g.gente[ANA].bolsa["Money"]), "1000");
    CONFERE(dados("vantagens.ver", {{"uid", ANA}})["ativas"].empty());
    emperrado.clear(), passar(3000);
    CONFERE(tem(digita(ANA, "!seguro"), "Seguro: ligada por 1 h.")); // e a recusa não gastou a espera
    IGUAL(std::to_string(g.gente[ANA].bolsa["Money"]) + " " + std::to_string(g.gente[ANA].bolsa["Wood"]), "900 5");
    // O servidor cai logo depois: está pago, e continua ligada
    ligar(), CONFERE(tem(digita(ANA, "!seguro"), "já está ligada")), IGUAL(std::to_string(perde(ANA)), "1"), IGUAL(cobrancas(), "");
    // Item que não existe: fica desligada, e nunca de graça
    sem_arquivos(), usar("seguro", {{"regras", {{"custo", {{"Moeda", 1}}}}}}), ligar();
    CONFERE(no_log("o jogo não tem o item Moeda")), IGUAL(digita(ANA, "!seguro"), "Seguro está desligada.");
    // Não deu para gravar: o log diz, e a memória continua valendo
    sem_arquivos(), usar("seguro"), ligar();
    std::filesystem::remove_all(VANT + "/dados"), escrever(VANT + "/dados", "x");
    CONFERE(tem(digita(ANA, "!seguro"), "ligada") && no_log("não consegui gravar") && perde(ANA) == 1);
    std::filesystem::remove(VANT + "/dados"), std::filesystem::create_directories(VANT + "/dados"), passar(2000);
    CONFERE(tem(ler(ESTADO), "seguro"));
    // Arquivo estragado: guarda e começa do zero
    escrever(ESTADO, "{ cortado"), ligar();
    CONFERE(no_log("está estragado") && std::filesystem::exists(ESTADO + ".estragado") && tem(digita(ANA, "!seguro"), "ligada"));
}

static void regras()
{
    sem_arquivos();
    usar("seguro", {{"regras", {{"quem", "vip"}}}}), usar("vivo", {{"regras", {{"nivel", {{"de", 20}, {"ate", 40}}}, {"espera", "uma_vez"}}}, {"dura", {{"tempo", "10s"}}}});
    usar("intacto", {{"regras", {{"espera", "0s"}, {"limite", {{"usos", 2}}}}}, {"grupo", "g"}});
    vantagem("outra", {{"efeito", "guardar_itens"}, {"nome", "Outra"}, {"grupo", "g"}, {"regras", {{"espera", "0s"}}}, {"dura", {{"tempo", "1min"}}}, {"textos", {{"ligou", "Vale {tempo}!"}}}});
    ligar();
    IGUAL(digita(ANA, "!seguro"), "Seguro não é para você."), CONFERE(tem(digita(BIA, "!seguro"), "ligada"));
    passar(3000), IGUAL(digita(ANA, "!vivo"), "Vivo é só até o nível 40.");
    g.gente[ANA].nivel = 5, passar(3000), IGUAL(digita(ANA, "!vivo"), "Para usar Vivo precisa do nível 20.");
    g.gente[ANA].nivel = 30, passar(3000), CONFERE(tem(digita(ANA, "!vivo"), "ligada por 10 s")), passar(12000), IGUAL(digita(ANA, "!vivo"), "Vivo só dá para usar uma vez, e você já usou.");
    dados("vantagens.zerar", {{"uid", ANA}, {"vantagem", "vivo"}}), passar(3000), CONFERE(tem(digita(ANA, "!vivo"), "ligada"));
    // Uma do grupo por vez, e no máximo duas por dia
    passar(3000), IGUAL(digita(ANA, "!outra"), "Vale 1 min!"), passar(3000), IGUAL(digita(ANA, "!intacto"), "Você já está com Outra ligada.");
    passar(60000), CONFERE(tem(digita(ANA, "!intacto"), "ligada")), perde(ANA), passar(20000), CONFERE(tem(digita(ANA, "!intacto"), "ligada")), perde(ANA), passar(20000);
    CONFERE(tem(digita(ANA, "!intacto"), "Intacto: você já usou 2 vezes. De novo em "));
    // Um uso de graça passa por cima do limite
    limpar(), passar(3000), dados("vantagens.dar", {{"uid", ANA}, {"vantagem", "Intacto"}, {"usos", 1}});
    IGUAL(avisos(), "Ana: Você ganhou 1x Intacto de graça. Para usar: !intacto;");
    CONFERE(tem(digita(ANA, "!vantagens"), "Intacto (!intacto): pode usar, 1 de graça")), CONFERE(tem(digita(ANA, "!intacto"), "ligada"));
    CONFERE(tem(digita(ANA, "!vantagens"), "Intacto (!intacto): ligada, vale na sua próxima morte") && !tem(digita(ANA, "!vantagens"), "Seguro") && tem(digita(BIA, "!vantagens"), "Seguro"));
    CONFERE(tem(digita(ANA, "!vantagemdar Bia vivo 1h"), "") && dados("vantagens.ver", {{"uid", BIA}})["ativas"].size() == 1); // só o admin dá
}

static int combate = 0, so_teleporte = 0, liberado = 0;
static std::map<std::string, std::string> modo_de, zona_de;
static const AladoPvp PVP = [] { AladoPvp p{}; p.tamanho = sizeof(p), p.em_combate = [](const char*) -> int32_t { return combate; }, p.impede = [](const char*, int32_t) -> int32_t { return so_teleporte; }; return p; }();
static const AladoZonas ZONAS = [] {
    AladoZonas z{};
    z.tamanho = sizeof(z);
    z.zona_do_jogador = [](const char* u, AladoZona* d) -> int32_t { if (!zona_de.count(u)) return 0; *d = {}; std::snprintf(d->id, sizeof(d->id), "%s", zona_de[u].c_str()); return 1; };
    z.zona_em = [](double x, double, double, AladoZona* d) -> int32_t { if (x < 2000000) return 0; *d = {}; std::snprintf(d->id, sizeof(d->id), "longe"); return 1; };
    z.pvp_entre = [](const char*, const char*) -> int32_t { return liberado ? ALADO_ZONAS_LIBERADO : ALADO_ZONAS_NORMAL; };
    z.tem_etiqueta = [](const char* id, const char* e) -> int32_t { return std::string(id) == "praca" && std::string(e) == "segura"; };
    z.pode_entrar = [](const char*, double x, double, double, AladoZonaRecusa*) -> int32_t { return x != 1500000; };
    return z;
}();

// Um alado-modos 1.2.0 de mentira, com o contrato do cabeçalho: recibo, mesma chave, quem vence
struct Pedido { std::string uid, chave; int cai, mortes, segundos, usadas; };
static std::vector<Pedido> pedidos;
static std::map<std::string, int> recibos; // chave -> usadas. Sobrevive ao "reinício"
static int aceita = ALADO_MODOS_ACEITO;
static AladoModos modos_novo()
{
    AladoModos m{};
    m.tamanho = sizeof(m);
    m.modo_do_jogador = [](const char* u, char d[33]) -> int32_t { std::snprintf(d, 33, "%s", modo_de.count(u) ? modo_de[u].c_str() : "pvp"); return 1; };
    m.em_combate = [](const char*) -> int32_t { return 0; };
    m.pedir_queda = [](const AladoModosQueda* q) -> int32_t {
        if (aceita != ALADO_MODOS_ACEITO) return aceita;
        if (q->tamanho != sizeof(AladoModosQueda) || std::string(q->quem) != "vantagens" || q->como != ALADO_MODOS_NO_MAXIMO) return ALADO_MODOS_PEDIDO_RUIM;
        if (q->mortes && recibos[q->chave] >= q->mortes) return ALADO_MODOS_JA_USADO;
        std::erase_if(pedidos, [&](const Pedido& p) { return p.chave == q->chave; });
        pedidos.push_back({q->uid, q->chave, q->cai, q->mortes, q->segundos, recibos[q->chave]});
        return ALADO_MODOS_ACEITO;
    };
    m.ver_queda = [](const char*, const char*, const char* c, AladoModosQuedaSituacao* d) -> int32_t { if (!recibos.count(c)) return 0; d->usadas = recibos[c], d->valendo = 1; return 1; };
    m.largar_queda = [](const char*, const char*, const char* c) -> int32_t { recibos.erase(c); return static_cast<int32_t>(std::erase_if(pedidos, [&](const Pedido& p) { return p.chave == c; })); };
    return m;
}
static AladoModos MODOS = modos_novo();
// A morte pelo alado-modos. avisa = false: o servidor cai antes do evento
static int perde_modos(const std::string& uid, bool avisa = true)
{
    Pedido* v = nullptr;
    for (auto& p : pedidos)
        if (p.uid == uid && p.cai < 2 && (!v || p.cai < v->cai)) v = &p;
    if (!v) return 2;
    const Pedido x = *v;
    if (x.mortes) v->usadas = ++recibos[x.chave];
    if (x.mortes && v->usadas >= x.mortes) std::erase_if(pedidos, [&](const Pedido& p) { return p.chave == x.chave; });
    const char* N[] = {"None", "Item", "ItemAndEquipment", "All"};
    if (avisa) evento("modos.queda_usada", {{"quem", "vantagens"}, {"uid", uid}, {"chave", x.chave}, {"caiu", N[x.cai]}, {"cairia", N[2]}, {"usadas", recibos[x.chave]}, {"restam", x.mortes ? Json(x.mortes - recibos[x.chave]) : Json()}});
    return x.cai;
}

static void com_modos()
{
    g_servicos = {{"modos", &MODOS}}, pedidos.clear(), recibos.clear();
    sem_arquivos(), usar("seguro", PAGA), usar("intacto", {{"dura", {{"mortes", 2}}}}), ligar();
    CONFERE(!g.morte.solta); // quem troca é o alado-modos: aqui não se desvia nada
    CONFERE(tem(digita(ANA, "!seguro"), "ligada por 1 h"));
    CONFERE(pedidos.size() == 1 && pedidos[0].uid == ANA && pedidos[0].cai == 1 && !pedidos[0].mortes && pedidos[0].segundos == 3600);
    passar(3000), digita(ANA, "!intacto"), limpar();
    CONFERE(pedidos.size() == 2 && pedidos[1].mortes == 2 && !pedidos[1].segundos);
    IGUAL(std::to_string(perde_modos(ANA)), "0"), IGUAL(avisos(), "Ana: Intacto: você não perdeu nada.;");
    CONFERE(dados("vantagens.ver", {{"uid", ANA}})["ativas"][0]["mortes"] == 1);
    // Reinício: os mesmos pedidos, com a mesma chave
    const std::string chave = pedidos[1].chave;
    passar(60000), pedidos.clear(), ligar(false);
    CONFERE(pedidos.size() == 2 && (pedidos[0].chave == chave || pedidos[1].chave == chave) && std::max(pedidos[0].segundos, pedidos[1].segundos) < 3540);
    // A segunda morte: o servidor cai antes de nos avisar. O recibo diz que foi usada, e ela não vale de novo
    entra(ANA, "Ana"), IGUAL(std::to_string(perde_modos(ANA, false)), "0");
    pedidos.clear(), ligar();
    CONFERE(pedidos.size() == 1 && pedidos[0].cai == 1 && !recibos.count(chave));
    CONFERE(tem(digita(ANA, "!intacto"), "de novo em")); // gasta, e a espera corre
    // Duas mortes, caiu depois da primeira sem avisar: sobra uma
    usar("intacto", {{"dura", {{"mortes", 2}}}, {"regras", {{"espera", "0s"}}}}), pedidos.clear(), recibos.clear(), ligar();
    digita(ANA, "!intacto"), perde_modos(ANA, false), pedidos.clear(), ligar();
    CONFERE(dados("vantagens.ver", {{"uid", ANA}})["ativas"][0]["mortes"] == 1);
    IGUAL(std::to_string(perde_modos(ANA)), "0"), passar(1000), IGUAL(std::to_string(perde_modos(ANA)), "1"); // e depois só o seguro
    CONFERE(recibos.empty() || recibos.size() == 1);
    // O tempo acabou: o pedido sai
    passar(3600000), std::erase_if(pedidos, [](const Pedido& p) { return p.segundos > 0; }), passar(700000);
    CONFERE(pedidos.empty() && dados("vantagens.diagnostico")["pedidos_no_modos"] == 0);
    // Não aceitou: nada é cobrado, e nada fica
    aceita = ALADO_MODOS_SEM_COMO, cobrancas(), passar(4000000), limpar();
    IGUAL(digita(ANA, "!seguro"), "Seguro não funciona agora neste servidor."), IGUAL(cobrancas(), ""), CONFERE(dados("vantagens.ver", {{"uid", ANA}})["ativas"].empty());
    aceita = ALADO_MODOS_ACEITO;

    // O modo: trocou, para de valer; voltou, vale, com as mortes que sobravam
    sem_arquivos(), usar("intacto", {{"regras", {{"modos", {"mrc"}}}}, {"dura", {{"mortes", 3}}}}), pedidos.clear(), recibos.clear(), modo_de = {{ANA, "mrc"}}, ligar();
    IGUAL(digita(BIA, "!intacto"), "Seu modo de jogo não pode usar Intacto."), CONFERE(tem(digita(ANA, "!intacto"), "ligada"));
    perde_modos(ANA), passar(1000), modo_de[ANA] = "pve", passar(1100), CONFERE(pedidos.empty());
    modo_de[ANA] = "mrc", passar(1100), CONFERE(pedidos.size() == 1 && pedidos[0].mortes == 2);
    perde_modos(ANA), perde_modos(ANA), passar(1000), CONFERE(pedidos.empty() && recibos.empty() && dados("vantagens.ver", {{"uid", ANA}})["ativas"].empty());

    // Um alado-modos velho: o log diz, e ninguém paga por nada. As outras vantagens funcionam
    AladoModos velho = MODOS;
    velho.tamanho = static_cast<uint32_t>(offsetof(AladoModos, pedir_queda));
    g_servicos = {{"modos", &velho}}, modo_de.clear();
    sem_arquivos(), usar("seguro", PAGA), usar("vivo"), ligar();
    CONFERE(no_log("anterior ao 1.2.0")), IGUAL(digita(ANA, "!seguro"), "Seguro não funciona agora neste servidor."), IGUAL(cobrancas(), ""), CONFERE(tem(digita(BIA, "!vivo"), "ligada") && !g.morte.solta);
    g_servicos.clear();
}

static void vivo()
{
    using namespace vantagens::jogo;
    g_servicos = {{"pvp", &PVP}, {"zonas", &ZONAS}, {"modos", &MODOS}};
    sem_arquivos(), usar("vivo", {{"regras", {{"modos", {"pve"}}}}}), modo_de = {{ANA, "pve"}}, ligar();
    for (const auto& x : w->ganchos) CONFERE(x.fase == ALADO_PERMISSAO); // só barra: não mexe no valor
    CONFERE(bate(BIA, ANA) && g.lidos == 0); // ninguém ligou: nem olha o golpe
    combate = 40, IGUAL(digita(ANA, "!vivo"), "Você está em combate. Espere 40 s."), combate = 0, passar(3000);
    CONFERE(tem(digita(ANA, "!vivo"), "ligada por 1 h")), limpar();
    CONFERE(!bate(BIA, ANA)), IGUAL(avisos(), "Bia Lima: Ana está com Vivo: vocês não se ferem.;");
    CONFERE(!bate(ANA, BIA)), IGUAL(avisos(), "Ana: Com Vivo ligada você não fere outros jogadores.;");
    CONFERE(!bate(ANA, BIA) && !bate(BIA, ANA) && avisos().empty()); // não repete o aviso
    CONFERE(!bate(ANA, BIA, PAL_EM_CAMPO, "ToNPC") && !bate(BIA, ANA, PAL_EM_CAMPO, "ToNPC") && !bate(BIA, ANA, JOGADOR, "ToSelfPlayer"));
    CONFERE(bate(BIA, ADM) && bate(ANA, ANA));           // os outros seguem como no servidor
    CONFERE(!bate("", ANA) && !bate(ANA, ""));           // não deu para saber quem é o outro jogador: a dúvida protege
    CONFERE(!bate(ANA, G1, PAL_DE_BASE, "ToNPC") && !bate(G1, ANA, JOGADOR, "ToSelfPlayer", true)); // Pal de base de outra guilda
    CONFERE(bate(ANA, "F0000000000000000000000000000009", PAL_DE_BASE, "ToNPC"));                   // bicho solto também tem grupo
    g.golpe = {}; // chefe, torre, raid: golpe sem jogador do outro lado
    { AladoChamada c{const_cast<char*>(ANA.c_str()), nullptr, nullptr, 0}; for (const auto& x : w->ganchos) if (x.funcao == PC + "ToSelfPlayer") x.f(&c, x.meu); CONFERE(!c.cancelada); }
    liberado = 1, CONFERE(bate(BIA, ANA) && bate(ANA, BIA)), liberado = 0; // zona de PvP
    evento("modos.excecao", {{"evento", "excecao_comecou"}, {"jogadores", {ANA, BIA}}, {"falta_s", 60}});
    CONFERE(bate(BIA, ANA) && !bate(ADM, ANA)), passar(61000), CONFERE(!bate(BIA, ANA));
    // O serviço, para o alado-raid
    CONFERE(w->servico->sem_pvp(ANA.c_str()) > 3000 && w->servico->tem(ANA.c_str(), "vivo") > 3000 && !w->servico->sem_pvp(BIA.c_str()) && !w->servico->tem(ANA.c_str(), "nada") && !w->servico->sem_pvp(nullptr));
    CONFERE(dados("vantagens.ver", {{"uid", ANA}})["sem_pvp"] == true);
    modo_de[ANA] = "pvp", CONFERE(bate(BIA, ANA) && !w->servico->sem_pvp(ANA.c_str())), modo_de[ANA] = "pve", CONFERE(!bate(BIA, ANA)); // só no modo dela
    sai(ANA), passar(5000), CONFERE(!bate(BIA, ANA) && w->servico->sem_pvp(ANA.c_str()) > 0); // o corpo de quem saiu continua protegido
    ligar(), CONFERE(!bate(BIA, ANA)); // e depois de reiniciar também
    CONFERE(tem(digita(ADM, "!vantagemtirar Ana vivo"), "Tirado: Vivo.") && bate(BIA, ANA) && !w->servico->tirar(ANA.c_str(), "vivo"));
    CONFERE(w->servico->dar(ANA.c_str(), "vivo", ALADO_VANTAGENS_SEM_PRAZO) && w->servico->sem_pvp(ANA.c_str()) == ALADO_VANTAGENS_SEM_PRAZO);

    // A vantagem foi desligada no arquivo: quem já tem continua até acabar, e ninguém mais liga
    dados("vantagens.tirar", {{"uid", ANA}, {"vantagem", "vivo"}}), CONFERE(w->servico->dar(ANA.c_str(), "vivo", 600));
    usar("vivo", {{"ativo", false}}), digita(ADM, "!vantagensrecarregar");
    CONFERE(!bate(BIA, ANA) && !w->servico->dar(BIA.c_str(), "vivo", 0)), ligar(), CONFERE(!bate(BIA, ANA)), passar(600000), CONFERE(bate(BIA, ANA));
    // Zonas
    dados("vantagens.zerar", {{"uid", ANA}}), usar("vivo", {{"regras", {{"so_em", {"segura"}}, {"nao_em", {"rinha"}}}}}), modo_de[ANA] = "pve", ligar();
    IGUAL(digita(ANA, "!vivo"), "Aqui não dá para usar Vivo."), zona_de[ANA] = "rinha", passar(3000), IGUAL(digita(ANA, "!vivo"), "Aqui não dá para usar Vivo.");
    zona_de[ANA] = "praca", passar(3000), CONFERE(tem(digita(ANA, "!vivo"), "ligada"));
    zona_de.clear(), modo_de.clear(), g_servicos.clear();
}

static void resurgir()
{
    g_servicos = {{"pvp", &PVP}, {"zonas", &ZONAS}};
    sem_arquivos(), usar("resurgir", {{"regras", {{"custo", {{"Money", 200}}}}}}), ligar();
    IGUAL(digita(ANA, "!resurgir"), "Você não morreu há pouco tempo."), passar(3000);
    g.gente[ANA].l = {1000, 2000, 300}, cai(ANA), passar(4000);
    IGUAL(digita(ANA, "!resurgir"), "Você não morreu há pouco tempo."), passar(3000); // ainda no chão
    g.gente[ANA].de_pe = true, passar(2000), renasce(ANA), passar(3000);
    IGUAL(digita(ANA, "!resurgir"), "Você não morreu há pouco tempo."), passar(3000); // foi levantado: não morreu
    g.gente[ANA].l = {1000, 2000, 300}, g.bolsas = {{90000, 2000, 300}, {1500, 2500, 310}}, morre(ANA);
    so_teleporte = 7, IGUAL(digita(ANA, "!resurgir"), "Você está em combate. Espere 7 s."), so_teleporte = 0, passar(10000);
    modo_do_core = LENTO;
    IGUAL(digita(ANA, "!resurgir"), "Voltando para perto da sua bolsa."), IGUAL(junta(w->viagens), "Ana -> 1500"), passar(3000);
    IGUAL(cobrancas(), ""), IGUAL(digita(ANA, "!resurgir"), "Você já está voltando."); // na tela de carregamento ainda não pagou
    limpar(), carregou(ANA), passar(1000), IGUAL(cobrancas(), "Ana 200 Money"), IGUAL(avisos(), "Ana: Pagou 200 Moedas de Ouro por Ressurgir.;");
    passar(3000), IGUAL(digita(ANA, "!resurgir"), "Você já voltou para essa morte.");
    CONFERE(!dados("vantagens.ver", {{"uid", ANA}})["ultima_morte"].is_null());
    // Não chegou: nada é cobrado, e dá para tentar de novo
    modo_do_core = NA_HORA, g.bolsas.clear(), g.gente[ANA].l = {5000, 5000, 0}, morre(ANA), passar(10000), modo_do_core = LENTO, limpar();
    IGUAL(digita(ANA, "!resurgir"), "Voltando para perto de onde você morreu."), passar(2000);
    const Lugar outro{-700000, 0, 0};
    limpar(), carregou(ANA, &outro), passar(95000), IGUAL(cobrancas(), ""), IGUAL(avisos(), "Ana: Não consegui levar você. Nada foi cobrado.;");
    // O servidor cai no meio da viagem: nada foi cobrado, e a morte continua lá
    CONFERE(tem(digita(ANA, "!resurgir"), "Voltando")), ligar(), IGUAL(cobrancas(), ""), CONFERE(tem(digita(ANA, "!resurgir"), "Voltando")), passar(1000), IGUAL(cobrancas(), "Ana 200 Money");
    // Gastou o dinheiro no caminho: paga o que tem
    g.gente[ANA].l = {5000, 5000, 0}, morre(ANA), passar(10000), modo_do_core = LENTO, digita(ANA, "!resurgir"), g.gente[ANA].bolsa["Money"] = 30, carregou(ANA), passar(1000), IGUAL(cobrancas(), "Ana 30 Money");
    // Sai do servidor no meio
    modo_do_core = NA_HORA, g.gente[BIA].l = {5000, 5000, 0}, morre(BIA), passar(10000), modo_do_core = LENTO, digita(BIA, "!resurgir"), sai(BIA), passar(1000), CONFERE(tem(eventos(), "[saiu]")), IGUAL(cobrancas(), "");
    // Lugar que não deixa voltar: masmorra, zona onde não entra, zona da lista
    modo_do_core = NA_HORA, g.gente[ANA].bolsa["Money"] = 5000;
    g.gente[ANA].l = {0, 0, -30000}, morre(ANA), passar(3000), IGUAL(digita(ANA, "!resurgir"), "O lugar da sua morte não deixa voltar.");
    g.gente[ANA].l = {1500000, 0, 0}, morre(ANA), passar(3000), IGUAL(digita(ANA, "!resurgir"), "O lugar da sua morte não deixa voltar.");
    usar("resurgir", {{"voltar_ao_corpo", {{"nao_chega_em", {"longe"}}}}}), digita(ADM, "!vantagensrecarregar");
    g.gente[ANA].l = {3000000, 0, 0}, morre(ANA), passar(3000), IGUAL(digita(ANA, "!resurgir"), "O lugar da sua morte não deixa voltar.");
    // Passou da janela
    g.gente[ANA].l = {5000, 0, 0}, morre(ANA), passar(300000), IGUAL(digita(ANA, "!resurgir"), "Você não morreu há pouco tempo.");
    // Por um ponto do alado-teleportes: sem ele, vai direto; com ele, valem as regras dele
    usar("resurgir", {{"voltar_ao_corpo", {{"ponto", "volta"}, {"protecao_ao_chegar", false}}}}), ligar();
    CONFERE(no_log("o alado-teleportes não está ligado ou não tem esse ponto"));
    static std::string pedido, limpou;
    w->acoes.criar("teleportes.ir", "teleportes", R"({"parametros":{"jogador":{"tipo":"jogador"},"ponto":{"tipo":"texto"},"x":{"tipo":"numero"},"y":{"tipo":"numero"},"z":{"tipo":"numero"},"sem":{"tipo":"lista"}}})", true, [](const Json& d, const alado::Origem&) { pedido = d["ponto"].get<std::string>() + d["sem"].dump(); return alado::Resposta::certo({{"estado", "contando"}}); });
    w->acoes.criar("pvp.limpar", "pvp", R"({"parametros":{"jogador":{"tipo":"jogador"},"o_que":{"tipo":"texto"}}})", true, [](const Json& d, const alado::Origem&) { limpou = d["o_que"]; return alado::Resposta::certo(); });
    g.gente[ANA].l = {5000, 5000, 0}, morre(ANA), passar(3000), CONFERE(tem(digita(ANA, "!resurgir"), "Voltando")), IGUAL(pedido, "volta[\"custo\",\"espera\"]"), passar(60000);
    evento("teleportes.cancelou", {{"uid", ANA}, {"motivo", "andou"}}), limpar(), CONFERE(tem(digita(ANA, "!resurgir"), "Voltando"));
    evento("jogador.teleportou", {{"uid", ANA}, {"x", 5000}, {"y", 5000}, {"z", 100}}), g.gente[ANA].l = {5000, 5000, 100}, passar(1000), IGUAL(limpou, "protecao"), CONFERE(tem(eventos(), "usada: Ana usou Ressurgir"));
    g_servicos.clear();
}

static void vinganca()
{
    sem_arquivos(), usar("vinganca", {{"regras", {{"custo", {{"Money", 50}}}, {"espera", "10min"}}}, {"achar_matador", {{"marcador", {{"ativo", true}}}}}}), ligar();
    for (const auto& x : w->ganchos) CONFERE(x.fase != ALADO_PERMISSAO); // não barra golpe de ninguém
    IGUAL(digita(ANA, "!vinganca"), "Nenhum jogador matou você há pouco tempo."), passar(3000);
    morre(ANA, ""), IGUAL(digita(ANA, "!vinganca"), "Nenhum jogador matou você há pouco tempo."), passar(3000); // foi um bicho
    bate(BIA, ANA), morre(ANA, ""), IGUAL(digita(ANA, "!vinganca"), "Nenhum jogador matou você há pouco tempo."), passar(3000); // apanhou, mas o bicho matou
    bate(BIA, ANA), passar(5000), morre(ANA); // e morreu da queda logo depois: foi a Bia
    g.gente[BIA].l = {900000 + 123400, 900000, 0};
    IGUAL(digita(ANA, "!vinganca"), "Pagou 50 Moedas de Ouro por Vingança.Bia Lima está a 1,2 km, ao norte. Faltam 15 min."), IGUAL(cobrancas(), "Ana 50 Money");
    passar(3000), CONFERE(tem(avisos(), "Bia Lima está marcado no mapa da sua guilda.") && g.marcas.size() == 1);
    g.gente[BIA].l = {900000, 850000, 0}, CONFERE(tem(digita(ANA, "!vinganca"), "a 500 m, a oeste") && cobrancas().empty()); // de novo, a mesma morte: livre
    g.mudadas = 0, passar(61000), CONFERE(g.mudadas == 2 && g.marcas.begin()->second.y == 850000); // o marcador segue
    // Some: fora do servidor, na masmorra, morto. Nada cobrado por isso
    g.gente[BIA].l.z = -30000, IGUAL(digita(ANA, "!vinganca"), "Bia Lima está numa masmorra."), passar(3000), g.gente[BIA].l.z = 0;
    // Cumprida
    limpar(), morre(BIA, ANA), CONFERE(tem(avisos(), "Ana: Vingança cumprida: Bia Lima.;") && g.marcas.empty() && tem(eventos(), "[vingou]"));
    passar(3000), IGUAL(digita(ANA, "!vinganca"), "Nenhum jogador matou você há pouco tempo."), passar(3000);
    morre(ANA, BIA), CONFERE(tem(digita(ANA, "!vinganca"), "Vingança: de novo em")), passar(3000); // outra morte, e a espera vale
    sai(BIA), dados("vantagens.zerar", {{"uid", ANA}}), IGUAL(digita(ANA, "!vinganca"), "Bia Lima não está no servidor agora."), IGUAL(cobrancas(), "");
    // Marcador velho, de antes de uma queda: some quando alguém da guilda entra. Os dos jogadores ficam
    g.marcas = {{"414C4144AAAAAAAAAAAAAAAAAAAAAAAA", {}}, {"00000001AAAAAAAAAAAAAAAAAAAAAAAA", {}}}, entra(BIA, "Bia Lima");
    CONFERE(g.marcas.size() == 1 && g.marcas.begin()->first[0] == '0');
    // A guilda está com o mapa cheio
    g.aceita_marca = false, morre(ANA, BIA), passar(3000), digita(ANA, "!vinganca"), limpar(), passar(10000), CONFERE(tem(avisos(), "O mapa da guilda não aceitou o marcador. Use !vinganca.") && dados("vantagens.diagnostico")["marcadores"] == 0);
    // Sozinha: aparece ao renascer
    sem_arquivos(), usar("vinganca", {{"achar_matador", {{"sozinha", true}}}}), ligar();
    cai(ANA, BIA), passar(2000), IGUAL(avisos(), ""), renasce(ANA), passar(1000), CONFERE(tem(avisos(), "Ana: Bia Lima está a"));
}

static void dar()
{
    sem_arquivos(), usar("intacto"), usar("resurgir"), usar("vivo", {{"dura", {{"conta_fora", false}}}}), ligar();
    const std::string FORA = "E0000000000000000000000000000005";
    CONFERE(tem(digita(ADM, "!vantagemdar Ana vivo 2h"), "Dado: Vivo, por 2 h.")), passar(1000);
    CONFERE(tem(digita(ADM, "!vantagemdar Ana vivo 1h"), "Dado: Vivo, por 3 h")); // soma
    CONFERE(tem(digita(ADM, "!vantagemdar Ana vivo duas horas"), "o tempo se escreve assim"));
    IGUAL(dados("vantagens.dar", {{"uid", ANA}, {"vantagem", "resurgir"}, {"tempo", "1h"}}, 400)["erro"].get<std::string>(), "parametro_invalido");
    IGUAL(dados("vantagens.dar", {{"uid", ANA}, {"vantagem", "intato"}}, 404)["mensagem"].get<std::string>(), "Não conheço intato. Seria intacto?");
    dados("vantagens.dar", {{"uid", "xyz"}, {"vantagem", "vivo"}}, 400);
    // Fora do servidor: fica guardada, e o tempo só começa quando a pessoa entra
    dados("vantagens.dar", {{"uid", FORA}, {"vantagem", "vivo"}, {"tempo", "1h"}}), passar(7200000);
    CONFERE(dados("vantagens.ver", {{"uid", FORA}})["ativas"][0]["falta_s"] == 3600 && w->servico->sem_pvp(FORA.c_str()) == 3600);
    ligar(), entra(FORA, "Duda"), passar(600000);
    IGUAL(std::to_string(dados("vantagens.ver", {{"uid", FORA}})["ativas"][0]["falta_s"].get<int>() / 60), "50");
    // Saiu: para. O servidor caiu com ela dentro: perde no máximo um minuto
    sai(FORA), passar(3600000), entra(FORA, "Duda"), passar(1000), IGUAL(std::to_string(dados("vantagens.ver", {{"uid", FORA}})["ativas"][0]["falta_s"].get<int>() / 60), "49");
    passar(600000), g_relogio += 7200000, ligar();
    const int s = dados("vantagens.ver", {{"uid", FORA}})["ativas"][0]["falta_s"];
    CONFERE(s >= 2390 && s <= 2465);
    // Dada não gasta a espera de quem ganhou
    dados("vantagens.dar", {{"uid", ANA}, {"vantagem", "vivo"}}), dados("vantagens.tirar", {{"uid", ANA}, {"vantagem", "vivo"}}), limpar(), CONFERE(tem(digita(ANA, "!vivo"), "ligada por 1 h"));
    dados("vantagens.tirar", {{"uid", BIA}, {"vantagem", "vivo"}}, 409);
    // A ação que o site usa com as regras todas
    dados("vantagens.usar", {{"jogador", BIA}, {"vantagem", "vivo"}}), CONFERE(tem(avisos(), "Bia Lima: Vivo: ligada"));
    IGUAL(dados("vantagens.usar", {{"jogador", BIA}, {"vantagem", "vivo"}}, 409)["erro"].get<std::string>(), "ja_ligada");
    CONFERE(dados("vantagens.pode", {{"jogador", BIA}, {"vantagem", "vivo"}})["motivo"] == "ja_ligada");
}

static void recarregar()
{
    sem_arquivos(), usar("seguro"), ligar();
    digita(ANA, "!seguro");
    escrever(VANT + "/vantagens/seguro.json", "{ \"efeito\": ");
    vantagem("Nome Ruim", {{"efeito", "sem_pvp"}}), vantagem("copia", {{"efeito", "guardar_itens"}, {"comando", {{"nome", "seguro"}}}});
    const std::string r = digita(ADM, "!vantagensrecarregar");
    CONFERE(tem(r, "vantagens/seguro.json") && tem(r, "continua valendo como estava antes") && tem(r, "seria nome-ruim.json") && tem(r, "o !seguro já é de"));
    CONFERE(perde(ANA) == 1 && tem(digita(BIA, "!seguro"), "ligada"));
    // Ligar agora um efeito que estava desligado quando o servidor subiu
    sem_arquivos(false), usar("seguro"), usar("vivo"), std::filesystem::remove(VANT + "/vantagens/Nome Ruim.json");
    CONFERE(tem(digita(ADM, "!vantagensrecarregar"), "o efeito \"sem_pvp\" não funciona ainda")), passar(3000), IGUAL(digita(ANA, "!vivo"), "Vivo não funciona agora neste servidor.");
    CONFERE(w->servico->sem_pvp(ANA.c_str()) == 0);
    // O config.json com erro: ficam as opções de antes
    const std::string certo = ler(CONFIG);
    escrever(CONFIG, "{ \"ativo\": true, }"), CONFERE(tem(digita(ADM, "!vantagensrecarregar"), "vírgula sobrando")), escrever(CONFIG, certo);
    // O arquivo sumiu: quem tem continua, ninguém mais liga
    std::filesystem::remove(VANT + "/vantagens/seguro.json"), CONFERE(tem(digita(ADM, "!vantagensrecarregar"), "sumiu"));
    passar(20000), CONFERE(perde(ANA) == 1);
    // O jogo mudou: a vantagem diz que não funciona, e ninguém paga
    sem_arquivos(), usar("seguro", PAGA), usar("vivo", PAGA), usar("resurgir", PAGA), usar("vinganca");
    g_antes = [] { g.tem.golpes = g.tem.corpo = false, g.sem_morte = "uma das funções da morte mudou no jogo"; }, ligar();
    CONFERE(no_log("uma das funções da morte mudou") && no_log("não vejo todos os golpes") && no_log("não vejo quando um jogador morre"));
    for (const char* x : {"!seguro", "!vivo", "!resurgir", "!vinganca"}) CONFERE(tem(digita(ANA, x), "não funciona agora neste servidor.")), passar(3000);
    CONFERE(cobrancas().empty() && !w->servico->dar(ANA.c_str(), "vivo", 0)), g_antes = [] {};
}

int main()
{
    std::filesystem::remove_all("/tmp/m");
    std::filesystem::create_directories("/tmp/m");
    std::filesystem::copy("/comandos/saida/AladoComandos", COMANDOS, std::filesystem::copy_options::recursive);
    std::filesystem::copy("/repo/AladoVantagens", VANT, std::filesystem::copy_options::recursive);
    std::filesystem::copy_file("/tmp/modulo.so", VANT + "/modulo.so");
    for (const auto& n : FABRICA) de_fabrica_[n] = ler(VANT + "/vantagens/" + n + ".json");
    std::cout << std::unitbuf;
    g_config = json_de(CONFIG);
    de_fabrica(), seguro(), cobranca(), regras(), com_modos(), vivo(), resurgir(), vinganca(), dar(), recarregar();
    std::cout << "modulo: " << certas << " certas, " << erradas << " erradas\n";
    return erradas != 0;
}
