#include "texto.hpp"

#include <algorithm>
#include <set>
#include <vector>

namespace vantagens
{
    using Json = nlohmann::json;

    std::string simples(const std::string& s)
    {
        // U+00C0 a U+00FF, em ordem. '\0' = não é letra que se troque
        static const char* latim = "aaaaaaaceeeeiiiidnooooo\0ouuuuy\0saaaaaaaceeeeiiiidnooooo\0ouuuuy\0y";
        std::string r;
        for (size_t i = 0; i < s.size(); ++i)
        {
            const unsigned char c = static_cast<unsigned char>(s[i]);
            if (c >= 'A' && c <= 'Z') r += static_cast<char>(c + 32);
            else if (c == 0xC3 && i + 1 < s.size() && (static_cast<unsigned char>(s[i + 1]) & 0xC0) == 0x80)
            {
                const char letra = latim[static_cast<unsigned char>(s[i + 1]) - 0x80];
                if (letra) r += letra;
                else r += s[i], r += s[i + 1];
                ++i;
            }
            else r += s[i];
        }
        return r;
    }

    std::string aparar(const std::string& s)
    {
        const size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
        return a == std::string::npos ? "" : s.substr(a, b - a + 1);
    }

    std::string tempo(int64_t s)
    {
        if (s < 1) s = 1;
        const auto n = [](int64_t v, const char* u) { return std::to_string(v) + u; };
        if (s < 60) return n(s, " s");
        const int64_t m = (s + 59) / 60; // para cima: "1 min" nunca vira "0 min" com o tempo ainda correndo
        if (m < 60) return n(m, " min");
        if (m < 1440) // de 10 em 10 minutos: cada texto diferente fica na memória do jogo até reiniciar
        {
            const int64_t d = (m + 9) / 10 * 10;
            if (d < 1440) return n(d / 60, " h") + (d % 60 ? " " + n(d % 60, " min") : "");
        }
        const int64_t h = (m + 59) / 60;
        return n(h / 24, h / 24 == 1 ? " dia" : " dias") + (h % 24 ? " " + n(h % 24, " h") : "");
    }

    namespace
    {
        const std::vector<std::pair<std::string, int64_t>> UNIDADES = {{"d", 86400}, {"h", 3600}, {"min", 60}, {"s", 1}};
    }

    bool ler_tempo(const std::string& s, int64_t& total)
    {
        int64_t t = 0;
        size_t proxima = 0, i = 0;
        while (i <= s.size()) // da maior unidade para a menor, com um espaço só entre elas
        {
            const size_t f = std::min(s.find(' ', i), s.size());
            const std::string p = s.substr(i, f - i);
            const size_t n = std::min(p.find_first_not_of("0123456789"), p.size());
            const auto q = std::find_if(UNIDADES.begin() + static_cast<std::ptrdiff_t>(proxima), UNIDADES.end(), [&](const auto& x) { return x.first == p.substr(n); });
            if (n == 0 || n > 9 || (p[0] == '0' && s != "0s") || q == UNIDADES.end()) return false;
            proxima = static_cast<size_t>(q - UNIDADES.begin()) + 1;
            t += std::stoll(p.substr(0, n)) * q->second;
            i = f + 1;
        }
        return total = t, true;
    }

    std::string tempo_certo(int64_t s)
    {
        std::string r;
        for (const auto& [u, v] : UNIDADES)
            if (s >= v) r += (r.empty() ? "" : " ") + std::to_string(s / v) + u, s %= v;
        return r.empty() ? "0s" : r;
    }

    std::string tempo_certo(const std::string& escrito)
    {
        static const std::vector<std::pair<int64_t, std::set<std::string>>> NOMES = {
            {1, {"s", "seg", "segundo", "segundos"}}, {60, {"m", "min", "minuto", "minutos"}}, {3600, {"h", "hora", "horas"}},
            {86400, {"d", "dia", "dias"}}, {604800, {"semana", "semanas"}}, {2592000, {"mes", "meses"}}};
        const std::string s = simples(aparar(escrito));
        int64_t total = 0;
        for (size_t i = 0; i < s.size();)
        {
            if (s[i] == ' ') { ++i; continue; }
            if (total && s.compare(i, 2, "e ") == 0) { i += 2; continue; } // "1 dia e 12 horas"
            int64_t n = 0;
            const size_t a = i;
            for (; i < s.size() && s[i] >= '0' && s[i] <= '9' && i - a < 7; ++i) n = n * 10 + (s[i] - '0');
            if (i == a) return {};
            while (i < s.size() && s[i] == ' ') ++i;
            const size_t b = i;
            while (i < s.size() && s[i] >= 'a' && s[i] <= 'z') ++i;
            const auto q = std::find_if(NOMES.begin(), NOMES.end(), [&](const auto& x) { return x.second.count(s.substr(b, i - b)) > 0; });
            if (q == NOMES.end()) return {};
            total += n * q->first;
        }
        return total ? tempo_certo(total) : "";
    }

    std::string montar(const std::string& m, const std::map<std::string, std::string>& v)
    {
        std::string r;
        for (size_t i = 0; i < m.size(); ++i)
        {
            const size_t f = m[i] == '{' ? m.find('}', i) : m[i] == '[' ? m.find(']', i) : std::string::npos;
            const std::string dentro = f == std::string::npos ? "" : m.substr(i + 1, f - i - 1);
            const auto valor = [&](const std::string& c) { const auto x = v.find(c); return x == v.end() ? std::string() : x->second; };
            if (f != std::string::npos && m[i] == '{') r += valor(dentro), i = f;
            else if (const auto cs = campos(dentro); !cs.empty())
            {
                if (std::none_of(cs.begin(), cs.end(), [&](const auto& c) { return valor(c).empty(); })) r += montar(dentro, v);
                i = f;
            }
            else r += m[i];
        }
        return r;
    }

    std::vector<std::string> campos(const std::string& m)
    {
        std::vector<std::string> r;
        for (size_t a = 0; (a = m.find('{', a)) != std::string::npos;)
        {
            const size_t b = m.find('}', a);
            if (b == std::string::npos) break;
            r.push_back(m.substr(a + 1, b - a - 1));
            a = b;
        }
        return r;
    }

    std::string cortar(const std::string& s, size_t maximo)
    {
        if (s.size() <= maximo) return s;
        size_t n = maximo > 3 ? maximo - 3 : 0;
        while (n > 0 && (static_cast<unsigned char>(s[n]) & 0xC0) == 0x80) --n;
        return s.substr(0, n) + "...";
    }

    std::string juntar(const std::vector<std::string>& v, const std::string& meio)
    {
        std::string r;
        for (const auto& x : v) r += (r.empty() ? "" : meio) + x;
        return r;
    }

    std::string parecido(const std::string& escrito, const std::vector<std::string>& lista)
    {
        const std::string a = simples(escrito);
        std::string melhor;
        size_t menor = std::max<size_t>(1, a.size() / 3) + 1;
        for (const auto& x : lista)
        {
            const std::string b = simples(x);
            std::vector<size_t> l(b.size() + 1);
            for (size_t j = 0; j <= b.size(); ++j) l[j] = j;
            for (size_t i = 1; i <= a.size(); ++i)
            {
                size_t canto = l[0];
                l[0] = i;
                for (size_t j = 1; j <= b.size(); ++j)
                {
                    const size_t cima = l[j];
                    l[j] = std::min({l[j] + 1, l[j - 1] + 1, canto + (a[i - 1] != b[j - 1])});
                    canto = cima;
                }
            }
            if (l[b.size()] < menor) menor = l[b.size()], melhor = x;
        }
        return melhor;
    }

    namespace
    {
        // Tira a vírgula que sobra antes de } ou ]. Vira espaço, para as posições dos erros não mudarem
        std::string sem_virgula_sobrando(std::string s)
        {
            size_t virgula = std::string::npos;
            for (size_t i = 0; i < s.size(); ++i)
            {
                const char c = s[i];
                if (c == '"')
                {
                    for (++i; i < s.size() && s[i] != '"'; ++i)
                        if (s[i] == '\\') ++i;
                    virgula = std::string::npos;
                }
                else if (c == '/' && i + 1 < s.size() && s[i + 1] == '/') i = std::min(s.find('\n', i), s.size());
                else if (c == '/' && i + 1 < s.size() && s[i + 1] == '*')
                {
                    const size_t f = s.find("*/", i + 2);
                    i = f == std::string::npos ? s.size() : f + 1;
                }
                else if (c == ',') virgula = i;
                else if (c == '}' || c == ']')
                {
                    if (virgula != std::string::npos) s[virgula] = ' ';
                    virgula = std::string::npos;
                }
                else if (static_cast<unsigned char>(c) > 32) virgula = std::string::npos;
            }
            return s;
        }
    }

    std::string ler_json(const std::string& conteudo, Json& j)
    {
        const std::string s = sem_virgula_sobrando(conteudo);
        try
        {
            j = Json::parse(s, nullptr, true, true);
            return j.is_object() ? "" : "o arquivo tem de começar com { e terminar com }";
        }
        catch (const Json::parse_error& e)
        {
            if (aparar(s).empty()) return "o arquivo está vazio";
            if (std::string(e.what()).find("UTF-8") != std::string::npos) return "salve o arquivo em UTF-8 (no Bloco de Notas: Salvar como, Codificação)";
            const size_t ate = std::min(e.byte ? e.byte - 1 : 0, s.size());
            // Se o erro está no começo de uma linha, a vírgula que falta é da linha de cima
            const auto linha = std::count(s.begin(), s.begin() + static_cast<std::ptrdiff_t>(ate), '\n') + 1;
            return "erro perto da linha " + std::to_string(linha) + ": confira se falta uma vírgula no fim da linha anterior, uma aspa ou uma chave";
        }
    }
}
