// O que não precisa do jogo: configuração, espera, limite, grupo, usos de graça, pausa, queda do servidor e o que cai na morte.
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

#include "../AladoVantagens/include/alado_vantagens.h"
#include "../AladoVantagens/src/estado.hpp"

using namespace vantagens;
using Json = nlohmann::json;
namespace fs = std::filesystem;
static int certas = 0, erradas = 0;
#define CONFERE(x) ((x) ? void(++certas) : void((++erradas, std::cout << "ERRO linha " << __LINE__ << ": " #x "\n")))
template <typename A, typename B>
static void igual(const A& a, const B& b, int linha)
{
    if (a == b) ++certas;
    else ++erradas, std::cout << "ERRO linha " << linha << ": veio [" << a << "], era [" << b << "]\n";
}
#define IGUAL(a, b) igual(a, b, __LINE__)

static std::string ler(const fs::path& p) { std::ostringstream o; o << std::ifstream(p, std::ios::binary).rdbuf(); return o.str(); }
static bool tem(const std::string& a, const std::string& b) { return a.find(b) != std::string::npos; }
static Json json(const std::string& t) { Json j; const std::string e = ler_json(t, j); if (!e.empty()) ++erradas, std::cout << e << "\n"; return j; }

static void formato(const fs::path& repo)
{
    for (const char* qual : {"vantagens", "config"})
        for (const auto& f : fs::directory_iterator(repo / "testes/formato" / qual))
        {
            const std::string t = ler(f.path()), quer = t.substr(3, t.find('\n') - 3);
            Vantagem v; Opcoes o;
            const auto e = std::string(qual) == "config" ? ler_opcoes(json(t), o) : ler_vantagem("x", t, v);
            CONFERE(!e.empty());
            if (tem(juntar(e, " | "), quer)) ++certas;
            else ++erradas, std::cout << "ERRO " << f.path().filename() << ": queria [" << quer << "], veio [" << juntar(e, " | ") << "]\n";
        }
}

static Vantagem uma(const fs::path& p)
{
    Vantagem v;
    for (const auto& e : ler_vantagem(p.stem(), ler(p), v)) ++erradas, std::cout << "ERRO " << p << ": " << e << "\n";
    return ++certas, v;
}

static void fabrica(const fs::path& repo)
{
    const fs::path m = repo / "AladoVantagens";
    Opcoes o;
    const std::string texto = ler(m / "config.json");
    CONFERE(Json::accept(texto, true)); // o core não aceita vírgula sobrando
    CONFERE(ler_opcoes(json(texto), o).empty());
    const Opcoes p;
    CONFERE(o.textos == p.textos && o.intervalo == p.intervalo && o.golpe_final == p.golpe_final && o.antes_de_acabar == p.antes_de_acabar && o.grupos == p.grupos && o.c_lista.nome == p.c_lista.nome && o.c_dar.ajuda == p.c_dar.ajuda);
    int n = 0;
    for (const auto& f : fs::directory_iterator(m / "vantagens"))
    {
        const Vantagem v = uma(f.path());
        CONFERE(!v.ativo && v.regras.custo.empty()); // tudo desligado e de graça de fábrica
        ++n;
    }
    IGUAL(n, 6);
    for (const char* d : {"exemplos/vantagens", "exemplos/dominio-alado"})
        for (const auto& f : fs::directory_iterator(repo / d)) CONFERE(uma(f.path()).ativo);
    Opcoes e;
    CONFERE(ler_opcoes(json(ler(repo / "exemplos/avisos/poucos.json")), e).empty() && e.textos["cobrado"].empty());
    const Vantagem s = uma(m / "vantagens/seguro.json"), i = uma(m / "vantagens/intacto.json");
    CONFERE(s.itens.solta == 1 && s.dura == 3600 && !s.mortes && i.itens.solta == 0 && i.dura == SEMPRE && i.mortes == 1);
    // O que a ação devolve pode ser escrito de volta num arquivo
    Json j = vantagem_json(i);
    j.erase("id");
    Vantagem de_novo;
    CONFERE(ler_vantagem("intacto", j.dump(), de_novo).empty() && vantagem_json(de_novo) == vantagem_json(i));
    // Só o efeito basta
    Vantagem v;
    CONFERE(ler_vantagem("calma", R"({"efeito":"sem_pvp","comando":{"ativo":true}})", v).empty() && v.ativo && v.comando.nome == "calma" && v.nome == "calma");
    CONFERE(static_cast<int>(ALADO_VANTAGENS_SEM_PRAZO) == static_cast<int>(SEMPRE));
}

static const std::string U = "B0000000000000000000000000000002", X = "C0000000000000000000000000000003";
static Vantagem nova(const std::string& id, Efeito e, int64_t dura = 3600, int mortes = 0, int solta = 1)
{
    Vantagem v;
    v.id = v.nome = id, v.efeito = e, v.dura = dura, v.mortes = mortes, v.itens.solta = solta;
    return v;
}

static void esperas()
{
    Todas t;
    t["a"] = nova("a", SEM_PVP), t["a"].regras.espera = 600;
    const Vantagem& a = t["a"];
    Estado e;
    CONFERE(e.pode(U, a, 1000, t).motivo.empty());
    e.ligar(U, a, 1000, a.dura, 0, true);
    IGUAL(e.pode(U, a, 1100, t).motivo, "ja_ligada"), IGUAL(e.pode(U, a, 1100, t).falta, 3500);
    CONFERE(e.vencer(4599).empty() && e.vencer(4600).size() == 1);
    IGUAL(e.pode(U, a, 4700, t).motivo, "espera"), IGUAL(e.pode(U, a, 4700, t).falta, 500); // conta do fim
    CONFERE(e.pode(U, a, 5200, t).motivo.empty());
    t["a"].regras.do_fim = false;
    CONFERE(e.pode(U, a, 4700, t).motivo.empty());  // conta do começo: já passou
    t["a"].regras.espera = UMA_VEZ;
    IGUAL(e.pode(U, a, 99999999, t).motivo, "uma_vez");
    e.limpar(99999999, t);
    IGUAL(e.pode(U, a, 99999999, t).motivo, "uma_vez"); // a faxina não esquece
    CONFERE(e.zerar(U, "") == 1 && e.pode(U, a, 99999999, t).motivo.empty());

    // Tirada antes da hora, a espera conta de quando saiu
    t["a"].regras.espera = 600, t["a"].regras.do_fim = true;
    e.ligar(U, a, 10000, 3600, 0, true), CONFERE(e.desligar(U, "a", 10100) && !e.desligar(U, "a", 10100));
    IGUAL(e.pode(U, a, 10200, t).falta, 500);
    // O relógio da máquina voltou: no máximo a espera
    IGUAL(e.pode(U, a, 5000, t).falta, 600);

    // Limite: 2 usos por dia
    Estado l;
    t["a"].regras.espera = 0, t["a"].regras.usos = 2, t["a"].regras.usos_em = 86400;
    l.ligar(U, a, 1000, 10, 0, true), l.vencer(1010), l.ligar(U, a, 5000, 10, 0, true), l.vencer(5010);
    IGUAL(l.pode(U, a, 6000, t).motivo, "limite"), IGUAL(l.pode(U, a, 6000, t).falta, 1000 + 86400 - 6000);
    l.limpar(6000, t), IGUAL(l.pode(U, a, 6000, t).motivo, "limite");
    CONFERE(l.pode(U, a, 1000 + 86400, t).motivo.empty());
    l.de(U).gratis["a"] = 1;
    CONFERE(l.pode(U, a, 6000, t).motivo.empty()); // um uso de graça passa por cima
    // O que foi dado não gasta o limite nem a espera de ninguém
    l.ligar(X, a, 1000, 10, 0, false), l.vencer(1010);
    CONFERE(l.ver(X)->usos.empty() && l.ver(X)->fim.empty() && l.pode(X, a, 1011, t).motivo.empty());

    // Grupo: uma por vez
    t["b"] = nova("b", GUARDAR_ITENS), t["b"].grupo = t["a"].grupo = "protecao", t["c"] = nova("c", GUARDAR_ITENS);
    Estado g;
    g.ligar(U, t["a"], 1000, 100, 0, true);
    IGUAL(g.pode(U, t["b"], 1010, t).motivo, "outra"), IGUAL(g.pode(U, t["b"], 1010, t).outra, "a");
    CONFERE(g.pode(U, t["c"], 1010, t).motivo.empty() && g.pode(U, t["b"], 1100, t).motivo.empty());

    // Só no modo dela: trocou, para de valer; voltou, vale
    t["a"].regras.modos = {"pve"};
    CONFERE(g.vale(U, t["a"], "pve", 1010) && !g.vale(U, t["a"], "pvp", 1010) && !g.vale(U, t["a"], "pve", 1100) && !g.vale(X, t["a"], "pve", 1010));
    t["a"].so_no_modo = false;
    CONFERE(g.vale(U, t["a"], "pvp", 1010));
}

static void pausa_e_queda()
{
    Todas t;
    t["p"] = nova("p", SEM_PVP), t["p"].conta_fora = false, t["q"] = nova("q", SEM_PVP), t["i"] = nova("i", GUARDAR_ITENS, SEMPRE, 2, 0);
    Estado e;
    e.que_param(t);
    e.ligar(U, t["p"], 1000, 3600, 0, true), e.ligar(U, t["q"], 1000, 3600, 0, true), e.ligar(U, t["i"], 1000, SEMPRE, 2, true);
    CONFERE(e.algo_que_para(t));
    e.saiu(U, 1600, t);
    CONFERE(!e.algo_que_para(t));
    IGUAL(e.ativa(U, "p", 9999)->parada, 3000); // parada, e ainda protege o corpo que ficou
    CONFERE(e.vencer(9999).size() == 1 && !e.ativa(U, "q", 9999) && e.ativa(U, "p", 9999) && e.ativa(U, "i", 9999));
    e.entrou(U, "Ana", 10000);
    IGUAL(e.ativa(U, "p", 10000)->ate, 13000);

    // O servidor caiu às 11000, gravado às 10500; volta às 20000: para quem não conta fora, perdeu-se só até a gravação
    const Json arquivo = Json::parse(e.escrever(10500).dump());
    Estado v;
    v.que_param(t), v.carregar(arquivo, 20000);
    IGUAL(Estado::falta(*v.ativa(U, "p", 20000), 20000), 2500);
    v.entrou(U, "Ana", 20100);
    IGUAL(v.ativa(U, "p", 20100)->ate, 22600), IGUAL(v.ativa(U, "i", 20100)->mortes, 2), IGUAL(v.ver(U)->nome, "Ana");
    IGUAL(v.ativa(U, "i", 20100)->chave, e.ativa(U, "i", 10500)->chave); // o mesmo nome no alado-modos: o recibo vale
    CONFERE(v.ver(U)->usos.at("q").size() == 1 && v.ver(U)->fim.count("q"));

    // Duas mortes, e acabou
    IGUAL(v.cobriu(U, "i", 20200), 1), IGUAL(v.cobriu(U, "i", 20300), 0), IGUAL(v.cobriu(U, "i", 20400), -1);
    CONFERE(!v.ativa(U, "i", 20300) && v.ver(U)->fim.at("i") == 20300);
    IGUAL(v.cobriu(U, "p", 20300), -1); // não conta mortes

    // Dar por cima soma, e troca a chave
    Estado s;
    const std::string chave = s.ligar(U, t["i"], 1000, 100, 1, false).chave;
    const Ativa& x = s.ligar(U, t["i"], 1050, 100, 2, false);
    CONFERE(x.ate == 1200 && x.mortes == 3 && x.pedidas == 3 && x.chave != chave);
    CONFERE(s.ligar(U, t["i"], 1050, SEMPRE, 0, false).ate == SEMPRE && s.ativa(U, "i", 9999)->mortes == 0);

    // A morte vai e volta do arquivo
    Morte m;
    m.tem_lugar = true, m.lugar = {1, 2, 3}, m.em = 5000, m.matador = X, m.nome_matador = "Bia";
    s.morreu(U, m), s.usou(U, nova("volta", VOLTAR_AO_CORPO), 5010, true);
    Estado r;
    r.carregar(s.escrever(5020), 5020);
    CONFERE(r.ver(U)->morte && r.ver(U)->morte->lugar.z == 3 && r.ver(U)->morte->matador == X && r.ver(U)->morte->usos.at("volta") == 1);
    bool erro = false;
    try { r.carregar(Json::parse(R"({"salvo_em":1,"pessoas":{"x":{"ativas":{"i":{"desde":"ontem"}}}}})"), 1); } catch (const std::exception&) { erro = true; }
    CONFERE(erro && r.ver(U)->morte); // arquivo ruim não mexe no que estava

    // A faxina: morte velha, e quem não tem mais nada
    Todas vazio;
    r.desligar(U, "i", 5020);
    r.limpar(5020 + 90 * 86400, vazio);
    CONFERE(r.todas().empty());
}

static void na_morte()
{
    Todas t;
    t["mochila"] = nova("mochila", GUARDAR_ITENS, 3600, 0, 1), t["nada"] = nova("nada", GUARDAR_ITENS, SEMPRE, 1, 0), t["nada-livre"] = nova("nada-livre", GUARDAR_ITENS, 3600, 0, 0), t["paz"] = nova("paz", SEM_PVP);
    Estado e;
    IGUAL(melhor(e, t, U, "", 3, 1000), "");
    e.ligar(U, t["paz"], 1000, 3600, 0, true), IGUAL(melhor(e, t, U, "", 3, 1000), "");
    e.ligar(U, t["mochila"], 1000, 3600, 0, true), IGUAL(melhor(e, t, U, "", 3, 1000), "mochila");
    IGUAL(melhor(e, t, U, "", 1, 1000), ""); // já ia cair só isso: não ajuda
    e.ligar(U, t["nada"], 1000, SEMPRE, 1, true), IGUAL(melhor(e, t, U, "", 2, 1000), "nada");
    IGUAL(melhor(e, t, U, "", 0, 1000), ""); // nada cairia: não gasta a compra
    e.ligar(U, t["nada-livre"], 1000, 3600, 0, true), IGUAL(melhor(e, t, U, "", 2, 1000), "nada-livre"); // no empate, a que não gasta
    IGUAL(melhor(e, t, U, "", 2, 5000), "nada");
    t["nada"].regras.modos = {"pvp"};
    IGUAL(melhor(e, t, U, "pve", 2, 5000), ""), IGUAL(melhor(e, t, U, "pvp", 2, 5000), "nada");
}

static void da_morte()
{
    Todas t;
    t["v"] = nova("v", VOLTAR_AO_CORPO), t["m"] = nova("m", ACHAR_MATADOR), t["m"].regras.espera = 600;
    Estado e;
    IGUAL(e.pode(U, t["v"], 1000, t).motivo, "sem_morte"), IGUAL(e.pode(U, t["m"], 1000, t).motivo, "sem_matador");
    Morte m;
    m.tem_lugar = true, m.em = 1000;
    e.morreu(U, m);
    CONFERE(e.pode(U, t["v"], 1299, t).motivo.empty() && e.pode(U, t["v"], 1300, t).motivo == "sem_morte" && e.pode(U, t["m"], 1010, t).motivo == "sem_matador");
    e.usou(U, t["v"], 1010, true);
    IGUAL(e.pode(U, t["v"], 1020, t).motivo, "ja_voltou");
    m.matador = X, m.em = 2000, e.morreu(U, m);
    CONFERE(e.pode(U, t["v"], 2010, t).motivo.empty() && e.pode(U, t["m"], 2010, t).motivo.empty());
    e.usou(U, t["m"], 2010, true);
    CONFERE(e.pode(U, t["m"], 2020, t).motivo.empty());                                    // a mesma morte: olhar de novo é livre
    m.em = 2100, e.morreu(U, m), IGUAL(e.pode(U, t["m"], 2110, t).motivo, "espera");       // outra morte: a espera vale
    CONFERE(direcao({0, 0, 0}, {10000, 0, 0}) == "norte" && direcao({0, 0, 0}, {0, 10000, 0}) == "leste" && direcao({0, 0, 0}, {-10000, -10000, 0}) == "sudoeste" && direcao({0, 0, 0}, {10000, -10000, 0}) == "noroeste" && direcao({0, 0, 0}, {0, -900, 0}) == "oeste" && direcao({0, 0, 0}, {100, 0, 0}).empty());
}

int main(int, char** v)
{
    const fs::path repo = v[1];
    formato(repo), fabrica(repo), esperas(), pausa_e_queda(), na_morte(), da_morte();
    std::cout << "puro: " << certas << " certas, " << erradas << " erradas\n";
    return erradas != 0;
}
