// Texto: comparar sem ligar para maiúscula e acento, ler e escrever tempos, montar {campos} e ler JSON escrito por gente.
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace vantagens
{
    // "Horário" -> "horario". Só as letras latinas com acento; o resto fica como está
    std::string simples(const std::string& utf8);
    std::string aparar(const std::string& s);

    std::string tempo(int64_t segundos); // para o jogador ler: 45 s, 3 min, 2 h 10 min, 1 dia
    // Nos arquivos o tempo é o número colado na unidade: "30s", "5min", "24h", "7d", "1d 12h". false = outra grafia
    bool ler_tempo(const std::string& escrito, int64_t& segundos);
    std::string tempo_certo(int64_t segundos);              // 90 -> "1min 30s"
    std::string tempo_certo(const std::string& escrito);    // "7 dias" -> "7d", para mostrar a quem errou. Vazio = não dá para saber
    // "{vitima}[ a {distancia} m]": troca os campos; o que está entre [ ] some inteiro se um campo de dentro estiver vazio.
    // [ ] sem campo fica como está, e o valor de um campo nunca é lido como modelo
    std::string montar(const std::string& modelo, const std::map<std::string, std::string>& v);
    std::vector<std::string> campos(const std::string& modelo); // os nomes que o modelo usa
    std::string cortar(const std::string& s, size_t maximo);    // em bytes, sem partir uma letra ao meio
    std::string juntar(const std::vector<std::string>& v, const std::string& meio = ", ");
    // O mais parecido da lista, para sugerir a quem errou uma letra. Vazio = nenhum chega perto
    std::string parecido(const std::string& escrito, const std::vector<std::string>& lista);

    // JSON como gente escreve: aceita comentário, vírgula sobrando e BOM. Devolve o erro, com a linha, ou vazio
    std::string ler_json(const std::string& conteudo, nlohmann::json& j);
}
