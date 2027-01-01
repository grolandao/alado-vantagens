// O que o dono do servidor escreve: o config.json e cada arquivo de vantagens/. Sem o jogo.
#pragma once

#include "leitor.hpp"

namespace vantagens
{
    struct Lugar { double x = 0, y = 0, z = 0; };
    double distancia(const Lugar& a, const Lugar& b);
    double no_chao(const Lugar& a, const Lugar& b); // sem contar a altura

    // O que uma vantagem sabe fazer. Nomes em EFEITOS, na mesma ordem
    enum Efeito { GUARDAR_ITENS, SEM_PVP, VOLTAR_AO_CORPO, ACHAR_MATADOR };
    extern const std::vector<std::string> EFEITOS;
    // O que cai ao morrer, com os nomes do jogo e do menor para o maior
    extern const std::vector<std::string> SOLTA;

    // Um comando do chat que o dono pode renomear ou tirar
    struct Comando
    {
        bool ativo = false, escondido = false;
        std::string nome, ajuda;
        std::vector<std::string> apelidos;
    };

    constexpr int64_t SEMPRE = -1;  // duração sem fim
    constexpr int64_t UMA_VEZ = -1; // espera que nunca acaba
    using Custo = std::vector<std::pair<std::string, int>>;

    struct Regras
    {
        std::vector<std::string> quem = {"todos"}; // "todos", grupo do alado-comandos ou uid
        std::vector<std::string> modos;            // ids do alado-modos; vazio = qualquer um
        int nivel_de = 0, nivel_ate = 250;
        Custo custo;
        int64_t espera = 0;                        // segundos; 0 = sem espera, UMA_VEZ = nunca mais
        bool do_fim = true;                        // a espera conta do fim do efeito, e não do começo
        int usos = 0;                              // quantas vezes dentro de usos_em; 0 = sem limite
        int64_t usos_em = 86400;
        bool combate_barra = true;
        std::vector<std::string> so_em, nao_em;    // zonas do alado-zonas, pelo id ou pela etiqueta
    };

    struct Vantagem
    {
        std::string id, nome, descricao;
        bool ativo = true, na_lista = true;
        Efeito efeito = GUARDAR_ITENS;
        Comando comando;
        Regras regras;
        std::string grupo; // só uma ligada por vez entre as do mesmo grupo; vazio = junta com qualquer uma

        // guardar_itens e sem_pvp
        int64_t dura = 600; // segundos, ou SEMPRE
        int mortes = 0;     // guardar_itens: quantas mortes ela cobre; 0 = quantas houver no tempo
        bool conta_fora = true, so_no_modo = true;
        bool tem_tempo() const { return efeito == GUARDAR_ITENS || efeito == SEM_PVP; }

        struct { int solta = 1; } itens;                                                 // posição em SOLTA
        struct { bool pals_de_base = true, zona_livre = true, combinado_livre = true; } sem_pvp;
        struct
        {
            int64_t janela = 300;
            bool bolsa = true;                                // perto da bolsa da morte; false = sempre onde morreu
            double bolsa_ate_m = 100, altura_cm = 100, z_minimo = -20000;
            int por_morte = 1;
            std::vector<std::string> nao_chega_em;
            std::string ponto;                                // ponto do alado-teleportes que empresta as regras
            bool protecao = true;
        } voltar;
        struct
        {
            int64_t janela = 900;
            bool sozinha = false, direcao = true, marcador = false;
            int64_t a_cada = 30;
            int icone = 0, tentativas = 3;
            double z_minimo = -20000;
        } matador;

        int64_t janela() const { return efeito == VOLTAR_AO_CORPO ? voltar.janela : matador.janela; }
        std::map<std::string, std::string> textos; // só os que o arquivo trocou
    };
    // Vazio = certo. Com erro o arquivo fica de fora sozinho, e os outros continuam
    std::vector<std::string> ler_vantagem(const std::string& id, const std::string& conteudo, Vantagem& v);
    nlohmann::json vantagem_json(const Vantagem& v);

    extern const std::map<std::string, Texto> TEXTOS;

    struct Opcoes
    {
        bool ativo = true;
        std::vector<std::string> grupos = {"admin"}, uids;
        Comando c_lista{true, false, "vantagens", "as vantagens que você tem e as que pode usar", {}};
        Comando c_dar{true, false, "vantagemdar", "dá uma vantagem: !vantagemdar jogador vantagem 1h", {}};
        Comando c_tirar{true, false, "vantagemtirar", "tira uma vantagem de um jogador", {}};
        Comando c_recarregar{true, false, "vantagensrecarregar", "lê o config.json e a pasta vantagens de novo", {}};
        int64_t intervalo = 3;      // entre dois pedidos da mesma pessoa
        int64_t golpe_final = 30;   // queda ou veneno: o último a bater até este tempo conta como quem matou
        bool pvp = true, modos = true; // de onde vem "está em combate"
        bool avisos = true, aviso_de_golpe = true;
        int64_t antes_de_acabar = 60, aviso_intervalo = 10;
        bool enviar = true, gravar = true;
        std::map<std::string, std::string> textos;
        Opcoes();
    };
    std::vector<std::string> ler_opcoes(const nlohmann::json& c, Opcoes& o); // o que está errado fica no valor de fábrica

    // Alguém com estes grupos entra na lista? "admin" passa sempre
    bool pode(const std::vector<std::string>& quem, const std::string& uid, const std::vector<std::string>& grupos);
    size_t letras(const std::string& utf8);
    bool id_vale(const std::string& id);        // minúsculas, números, - e _, até 32, sem começar com _
    std::string id_de(const std::string& nome); // "Meu Seguro" -> "meu-seguro"
    bool comando_vale(const std::string& s);    // o que o alado-comandos aceita
    bool uid_vale(const std::string& s);        // 32 letras hexadecimais
    std::string maiusculo(std::string s);
}
