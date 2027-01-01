// Lê um arquivo de configuração: chave fixa, lista fechada, e erro que diz o que fazer.
#pragma once

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

#include "texto.hpp"

namespace vantagens
{
    // Um texto que o dono do servidor pode trocar, e os campos que podem aparecer nele entre { }
    struct Texto
    {
        std::string padrao;
        std::vector<std::string> campos;
    };

    // Lê um grupo { } e anota o que está errado. O que ninguém pediu não existe, e é erro também: chave escrita errada não passa calada
    class Leitor
    {
      public:
        Leitor(const nlohmann::json& j, std::string onde, std::vector<std::string>& ruim) : j_(j), onde_(std::move(onde)), ruim_(ruim)
        {
            if (!j_.is_object()) ruim_.push_back((onde_.empty() ? "o arquivo" : "\"" + onde_ + "\"") + " tem de ser um grupo { }");
        }
        Leitor dentro(const std::string& k, const nlohmann::json& j) const { return Leitor(j, (onde_.empty() ? "" : onde_ + ".") + k, ruim_); } // j tem de durar
        const nlohmann::json* pegar(const std::string& k)
        {
            conhece_.push_back(k);
            return j_.is_object() && j_.contains(k) ? &j_.at(k) : nullptr;
        }
        void sim(const std::string& k, bool& v)
        {
            if (const nlohmann::json* x = pegar(k)) x->is_boolean() ? void(v = *x) : erro(k, "é true ou false, sem aspas");
        }
        template <typename T>
        void inteiro(const std::string& k, T& v, int64_t menor, int64_t maior)
        {
            if (const nlohmann::json* x = pegar(k))
                x->is_number_integer() && x->get<int64_t>() >= menor && x->get<int64_t>() <= maior ? void(v = static_cast<T>(x->get<int64_t>())) : erro(k, "é um número inteiro, sem aspas, de " + std::to_string(menor) + " a " + std::to_string(maior));
        }
        void numero(const std::string& k, double& v, double menor, double maior)
        {
            const nlohmann::json* x = pegar(k);
            if (!x) return;
            if (x->is_number() && x->get<double>() >= menor && x->get<double>() <= maior) v = *x;
            else erro(k, "é um número, sem aspas, de " + escrito(menor) + " a " + escrito(maior) + (x->is_string() && x->get<std::string>().find('%') != std::string::npos ? ": escreva sem o %" : ""));
        }
        void tempo(const std::string& k, int64_t& v, int64_t menor, int64_t maior)
        {
            const nlohmann::json* x = pegar(k);
            if (!x) return;
            int64_t s = 0;
            if (x->is_string() && ler_tempo(*x, s) && s >= menor && s <= maior) { v = s; return; }
            const std::string certo = x->is_string() && !ler_tempo(*x, s) ? tempo_certo(x->get<std::string>()) : "";
            erro(k, "é um tempo de \"" + tempo_certo(menor) + "\" a \"" + tempo_certo(maior) + "\", com o número colado na unidade (s, min, h, d)" + (certo.empty() ? std::string() : ": escreva \"" + certo + "\""));
        }
        void escolha(const std::string& k, std::string& v, const std::vector<std::string>& valores)
        {
            const nlohmann::json* x = pegar(k);
            if (!x) return;
            if (x->is_string() && std::count(valores.begin(), valores.end(), x->get<std::string>())) { v = *x; return; }
            std::vector<std::string> l;
            for (const auto& o : valores) l.push_back("\"" + o + "\"");
            erro(k, "só pode ser " + juntar(l, " ou "));
        }
        void erro(const std::string& k, const std::string& t) { ruim_.push_back("\"" + (onde_.empty() ? "" : onde_ + ".") + k + "\" " + t); }
        void resto()
        {
            if (!j_.is_object()) return;
            for (const auto& [k, v] : j_.items())
            {
                if (std::count(conhece_.begin(), conhece_.end(), k)) continue;
                const std::string p = parecido(k, conhece_);
                erro(k, "não existe" + (p.empty() ? "; as chaves daqui são " + juntar(conhece_) : "; você quis dizer \"" + p + "\"?"));
            }
        }
        static std::string escrito(double v) // 50 -> "50", 0.5 -> "0.5"
        {
            char b[32];
            std::snprintf(b, sizeof(b), "%g", v);
            return b;
        }

      private:
        const nlohmann::json& j_;
        std::string onde_;
        std::vector<std::string>& ruim_;
        std::vector<std::string> conhece_;
    };

    // O grupo "textos": o que está errado fica no texto de fábrica
    inline std::map<std::string, std::string> ler_textos(Leitor& l, const std::map<std::string, Texto>& fabrica)
    {
        std::map<std::string, std::string> r;
        std::vector<std::string> nomes;
        for (const auto& [n, t] : fabrica) r[n] = t.padrao, nomes.push_back(n);
        const nlohmann::json* j = l.pegar("textos");
        if (!j) return r;
        if (!j->is_object()) return l.erro("textos", "tem de ser um grupo { }"), r;
        for (const auto& [n, v] : j->items())
        {
            const std::string k = "textos." + n;
            const auto i = fabrica.find(n);
            if (i == fabrica.end())
            {
                const std::string p = parecido(n, nomes);
                l.erro(k, "não existe" + (p.empty() ? "; os que existem são " + juntar(nomes) : "; você quis dizer \"" + p + "\"?"));
                continue;
            }
            if (!v.is_string()) { l.erro(k, "é um texto entre aspas"); continue; }
            const auto& pode = i->second.campos;
            std::string errado;
            for (const auto& c : campos(v))
                if (!std::count(pode.begin(), pode.end(), c)) errado = c;
            if (errado.empty()) r[n] = v;
            else if (pode.empty()) l.erro(k, "não tem campos: tire o {" + errado + "}");
            else l.erro(k, "não conhece {" + errado + "}; os campos dele são {" + juntar(pode, "}, {") + "}");
        }
        return r;
    }
}
