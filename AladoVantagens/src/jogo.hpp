// O que precisa ler o jogo direto: de quem é cada golpe, quem morreu e por quem, onde alguém está, a bolsa da morte, o marcador da guilda
// e, sem o alado-modos, a troca do que cai durante a morte. Nenhum ponteiro do jogo fica guardado aqui nem sai daqui.
#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "config.hpp"

namespace vantagens::jogo
{
    struct Achado
    {
        bool golpes = false, base = false, corpo = false, morto = false, bolsas = false, marcador = false; // o que dá para fazer nesta versão do jogo
        std::vector<std::string> falta;
    };
    Achado iniciar();

    // --- Golpes: os dois lados, com os donos ---
    enum Alvo { JOGADOR, PAL_EM_CAMPO, PAL_DE_BASE };
    struct Golpe
    {
        bool conta = false;           // dos dois lados há um jogador, o Pal dele ou um Pal com grupo
        Alvo alvo = JOGADOR;
        bool de_base = false;         // quem bateu é um Pal com grupo e sem dono: de uma base, ou solto
        std::string atacante, vitima; // uid; do Pal de base, o id do grupo dele. Vazio = não deu para saber
    };
    Golpe em_inimigo(void* controle, void* defensor); // o jogador feriu outro, ou a montaria dele
    Golpe em_pal(void* controle, void* defensor);     // o jogador feriu um Pal
    Golpe em_mim(void* controle, void** otomo);       // um Pal feriu o jogador, ou o Pal dele

    // --- Pessoas ---
    std::string dono_de(void* objeto);          // de quem é um corpo, um controle ou um componente
    std::optional<Lugar> lugar(void* corpo);
    bool de_pe(void* corpo);                    // tem corpo e não está morto nem caído
    bool viajando(void* playerstate);           // na tela de carregamento de um teleporte
    constexpr size_t MORTO = 0x50;              // FPalDeadInfo
    std::optional<std::string> matador(const void* dead_info); // "" = foi um bicho; nada = ninguém (queda, veneno)

    // As bolsas de morte de alguém. Percorre as construções do mapa: só quando a pessoa pede. false = não deu para ler
    bool bolsas(void* playerstate, const std::string& uid, std::vector<Lugar>& l);

    // --- O marcador no mapa da guilda, pelo mesmo pedido que o jogo do jogador faria ---
    enum Marcar { POR, MUDAR, TIRAR };
    bool marcar(void* controle, Marcar o_que, const std::string& id, const Lugar& l = {}, int icone = 0, const std::string& dono = {});
    // Os ids dos marcadores da guilda. guilda: serve só para saber se é a mesma. false = sem guilda, ou não deu para ler
    bool marcadores(void* playerstate, std::vector<std::string>& ids, std::string& guilda);

    // --- O que cai ao morrer. Só sem o alado-modos: com ele ligado, quem troca é ele ---
    struct Morte
    {
        std::function<void(const std::string&)> caiu;     // a vida zerou: pode ainda ser levantado
        std::function<int(const std::string&)> solta;     // o valor desta morte; -1 = o do servidor
        std::function<void(const std::string&)> completou; // morreu mesmo. Pode vir mais de uma vez para a mesma morte
    };
    std::string ligar_mortes(Morte m); // vazio = ligado; senão o motivo
    int perda_do_servidor();           // o DeathPenalty do PalWorldSettings.ini, como em SOLTA; -1 = não sei
    void procurar_perda();             // custa perto de 0,2 s: só com o mundo recém-carregado
    struct Perda { int copias = 0, valor = -1; bool troca = false; }; // troca = pôr outro valor e devolver funcionou em todas
    Perda conferir_perda();
}
