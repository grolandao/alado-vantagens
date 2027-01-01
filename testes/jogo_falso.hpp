// O jogo de mentira: jogo_falso.cpp entra no lugar de jogo.cpp e pergunta tudo ao teste, por esta tabela.
#pragma once

#include <map>
#include <string>
#include <vector>

#include "../AladoVantagens/src/jogo.hpp"

struct Boneco
{
    vantagens::Lugar l;
    bool corpo = true, de_pe = true, viajando = false;
    int nivel = 50;
    std::map<std::string, int> bolsa;
};
struct JogoFalso
{
    vantagens::jogo::Achado tem{true, true, true, true, true, true, {}};
    std::map<std::string, Boneco> gente;
    vantagens::jogo::Golpe golpe;
    std::optional<std::string> matador;
    std::vector<vantagens::Lugar> bolsas;
    std::map<std::string, vantagens::Lugar> marcas; // as da guilda
    bool aceita_marca = true;
    vantagens::jogo::Morte morte;
    int perda = 2, lidos = 0, mudadas = 0;
    std::string sem_morte; // o motivo de não dar para trocar o que cai
};
extern "C" JogoFalso* jogo_falso();
