// O que cada pessoa tem: vantagens ligadas, esperas, usos, usos de graça e a última morte. Sem o jogo.
// Vai inteiro para dados/vantagens.json a cada mudança: sobrevive a reinício e a queda.
#pragma once

#include <functional>
#include <optional>

#include "config.hpp"

namespace vantagens
{
    using Todas = std::map<std::string, Vantagem>;

    struct Ativa
    {
        int64_t desde = 0;
        int64_t ate = SEMPRE;  // segundos desde 1970
        int64_t parada = -1;   // com o dono fora e conta_fora desligado: os segundos que sobram. -1 = contando
        int mortes = 0;        // quantas ainda cobre; 0 = sem limite
        bool conta = true;     // false = foi dada: não gasta espera nem limite de quem ganhou
        bool avisada = false;
        std::string chave;     // o nome dela no alado-modos: um por ativação, nunca repetido
        int pedidas = 0;       // mortes pedidas com essa chave
    };

    struct Morte
    {
        bool tem_lugar = false;
        Lugar lugar;
        int64_t em = 0;
        std::string matador, nome_matador; // uid; vazio = ninguém
        std::map<std::string, int> usos;   // vantagem -> quantas vezes já serviu para esta morte
    };

    struct Ficha
    {
        std::string nome;
        std::map<std::string, Ativa> ativas;
        std::map<std::string, std::vector<int64_t>> usos; // quando usou, por conta própria
        std::map<std::string, int64_t> fim;               // quando o efeito acabou pela última vez
        std::map<std::string, int> gratis;                // usos dados pelo admin ou pela loja
        std::optional<Morte> morte;
    };

    struct Recusa
    {
        std::string motivo; // vazio = pode
        int64_t falta = 0;  // segundos, quando faz sentido
        std::string outra;  // o id da vantagem do mesmo grupo
    };

    class Estado
    {
      public:
        bool mudou = false;
        void carregar(const nlohmann::json& j, int64_t agora); // erra com exceção: quem chama guarda o arquivo ruim
        nlohmann::json escrever(int64_t agora) const;

        const Ficha* ver(const std::string& uid) const;
        Ficha& de(const std::string& uid) { return mudou = true, fichas_[uid]; }
        const std::map<std::string, Ficha>& todas() const { return fichas_; }

        const Ativa* ativa(const std::string& uid, const std::string& id, int64_t agora) const; // ligada e com tempo
        static int64_t falta(const Ativa& a, int64_t agora); // segundos, ou SEMPRE
        // Está valendo para quem está neste modo? Só as que duram
        bool vale(const std::string& uid, const Vantagem& v, const std::string& modo, int64_t agora) const;

        // Espera, limite, grupo, morte recente: o que não depende do jogo. Com uso de graça não há espera nem limite
        Recusa pode(const std::string& uid, const Vantagem& v, int64_t agora, const Todas& todas) const;
        int gratis(const std::string& uid, const std::string& id) const;

        // Liga, ou soma o tempo e as mortes se já está ligada. conta = foi a própria pessoa, pelas regras
        const Ativa& ligar(const std::string& uid, const Vantagem& v, int64_t agora, int64_t dura, int mortes, bool conta);
        void usou(const std::string& uid, const Vantagem& v, int64_t agora, bool conta); // as que valem na hora: voltar e achar
        bool desligar(const std::string& uid, const std::string& id, int64_t agora);     // o fim, qualquer que seja
        // Cobriu uma morte. Devolve quantas restam; 0 = acabou agora; -1 = não conta mortes
        int cobriu(const std::string& uid, const std::string& id, int64_t agora);

        struct Fim { std::string uid, id; };
        std::vector<Fim> vencer(int64_t agora); // tira as que acabaram pelo tempo
        void entrou(const std::string& uid, const std::string& nome, int64_t agora);
        void saiu(const std::string& uid, int64_t agora, const Todas& todas);
        bool algo_que_para(const Todas& todas) const; // há tempo correndo que pararia se a pessoa saísse: gravar de vez em quando

        void morreu(const std::string& uid, const Morte& m) { de(uid).morte = m; }
        // Apaga o que não muda mais nada, para o arquivo não crescer sem fim
        void limpar(int64_t agora, const Todas& todas);
        int zerar(const std::string& uid, const std::string& id); // esperas e usos; id vazio = de todas

      private:
        std::map<std::string, Ficha> fichas_;
        int64_t serie_ = 0;
        std::set<std::string> para_fora_; // as que param com a pessoa fora: o arquivo precisa dizer, para depois de uma queda
        std::string nova_chave(const std::string& id, int64_t agora);

      public:
        void que_param(const Todas& todas)
        {
            para_fora_.clear();
            for (const auto& [id, v] : todas)
                if (!v.conta_fora) para_fora_.insert(id);
        }
        // Outro nome para o mesmo pedido, com as mortes que sobram: depois de cancelar no alado-modos
        void trocar_chave(const std::string& uid, const std::string& id, int64_t agora);
        void acertar_mortes(const std::string& uid, const std::string& id, int restam); // o recibo do alado-modos manda
    };

    // De quem é o que cai: entre as que valem, a que solta menos; no empate, a que não gasta. Vazio = nenhuma ajuda
    std::string melhor(const Estado& e, const Todas& todas, const std::string& uid, const std::string& modo, int normal, int64_t agora);

    // De (a) para (b), uma das oito direções: "norte", "nordeste"... No mapa do jogo o norte é X+ e o leste é Y+
    std::string direcao(const Lugar& a, const Lugar& b);
}
