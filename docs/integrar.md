# Outro módulo em C++

Copie [`alado_vantagens.h`](../AladoVantagens/include/alado_vantagens.h) para o seu módulo e ponha `"vantagens"` em "usa" no seu `ALADO_MODULO`, para este ligar antes.

```cpp
#include "alado_vantagens.h"

const auto* v = servico<AladoVantagens>("vantagens", ALADO_VANTAGENS_VERSAO); // nulo: não está ligado
```

| Função | O que devolve |
|---|---|
| `sem_pvp(uid)` | **"está protegido?"** Os segundos que faltam da vantagem `sem_pvp` que vale agora para ele. `ALADO_VANTAGENS_SEM_PRAZO` (-1) = sem prazo. `0` = não está |
| `tem(uid, vantagem)` | o mesmo, de uma vantagem pelo id. Só as que duram |
| `dar(uid, vantagem, segundos)` | `1` = deu. `segundos`: `0` = o do arquivo, `-1` = sem prazo. A que age na hora vira um uso de graça |
| `tirar(uid, vantagem)` | `1` = tinha |

Teste `sem_pvp(uid) != 0`, e não `> 0`: sem prazo é negativo. As duas primeiras não passam por JSON e cabem em todo golpe. Servem para quem está fora do servidor.

## Raid: quem está protegido não ataca

Quem liga o `!vivo` não pode ser ferido pelos donos da base. Se ainda assim puder atacá-la, a vantagem vira arma. Este módulo não mexe no dano em construção, que é do módulo
de raid: é lá que o golpe se barra.

```cpp
gancho("/Script/Pal....", ALADO_PERMISSAO, [this](alado::Chamada& c) {
    const std::string atacante = quem_bateu(c);
    const auto* v = servico<AladoVantagens>("vantagens", ALADO_VANTAGENS_VERSAO);
    if (v && v->sem_pvp(atacante.c_str())) c.cancelar();
});
```

Sem C++, a ação `vantagens.ver` traz `sem_pvp: true`.

## Quem faz o quê

| Assunto | Dono |
|---|---|
| O que cai ao morrer | o alado-modos. Este módulo pede pelo serviço dele, com `quem: "vantagens"`. Sem o alado-modos, troca sozinho |
| Golpe entre jogadores | cada módulo barra o que é dele na fase `ALADO_PERMISSAO`. Este nunca muda o valor do dano |
| Teleporte | o alado-core, ou o alado-teleportes quando a vantagem tem `ponto` |
| Combate | o alado-pvp e o alado-modos |

Não dê invencibilidade do jogo a quem tem `sem_pvp`: ela zeraria também o dano de chefe, torre e raid.
