# alado-vantagens

**Vantagens que o jogador liga por comando, de graça ou por itens.** Morrer sem perder o equipamento, ficar fora do PvP por um tempo, voltar para a bolsa, achar quem
o matou. No servidor dedicado de Palworld no **Linux**, um arquivo por vantagem, sem reiniciar.

> **English:** Player perks for the **Palworld dedicated server (Linux)**, a module for [alado-core](https://github.com/grolandao/alado-core). Players turn a perk on with
> a chat command, free or paid with items: keep gear on death, no damage to or from other players for a while, return to the death bag, locate the killer. Each perk is one
> JSON file (who, level, mode, cost, cooldown, usage limit, duration, zones, combat), and owners can add their own from the same four effects. Charged only once, and only
> if it worked; state survives restarts and crashes. Admins and a web store can grant perks through actions. Nothing is enabled out of the box. Coding agents can start at
> [`AGENTS.md`](AGENTS.md).

**Conteúdo:** [As vantagens](#as-vantagens) · [Instalar](#instalar) · [Ligar e mudar](#ligar-e-mudar) · [Criar a sua](#criar-a-sua) · [Comandos](#comandos) ·
[Configuração](#configuração) · [A cobrança](#a-cobrança) · [Com os outros módulos](#com-os-outros-módulos) · [Compilar](#compilar) ·
[O que foi testado](#o-que-foi-testado) · [Licença](#licença)

## As vantagens

| Comando | O que faz | De fábrica |
|---|---|---|
| `!seguro` | por um tempo, na morte cai só a mochila: o equipamento fica | 1 h, e 1 h de espera |
| `!intacto` | na próxima morte não perde nada | sem prazo, até morrer uma vez; 1 h de espera |
| `!vivo` | por um tempo, ele e os outros jogadores não se ferem, nem os Pals de um e de outro. Chefe, torre, raid e bicho ferem normal | 1 h, e 1 dia de espera |
| `!resurgir` | volta para perto da bolsa da última morte, ou do lugar onde morreu | até 5 min depois, uma vez por morte |
| `!vinganca` | mostra a distância e a direção de quem o matou e, se você ligar, um marcador no mapa da guilda | até 15 min depois |

**Todas vêm desligadas e de graça.** Você liga só as que quer e põe o preço, se quiser.

## Instalar

Precisa do **Palworld 1.1.1** com [alado-ue4ss](https://github.com/grolandao/alado-ue4ss) e [alado-core](https://github.com/grolandao/alado-core) 1.0.0. Os comandos do chat
precisam do [alado-comandos](https://github.com/grolandao/alado-comandos). Se você usa o [alado-modos](https://github.com/grolandao/alado-modos), ele tem de ser o
**1.2.0** ou mais novo.

1. Baixe o `AladoVantagens-1.0.0.zip` da [página de Releases](https://github.com/grolandao/alado-vantagens/releases) e extraia.
2. Com o servidor **parado**, copie a pasta `AladoVantagens` para `Pal/Binaries/Linux/ue4ss/Mods/`, ao lado da `AladoCore`.
3. Ponha o nome na lista do `AladoCore/modulos.json`, junto dos que você já tem:
   ```json
   { "pasta": "..", "modulos": ["AladoComandos", "AladoVantagens"] }
   ```
4. Ligue o servidor. O `UE4SS.log` mostra `[alado] vantagens: nenhuma vantagem ligada`.

Para atualizar, troque só o `modulo.so` e o `vantagens/_modelo.json`. O `config.json` e as pastas `vantagens` e `dados` são seus. **Em `dados` está o que cada jogador
pagou: não apague.**

## Ligar e mudar

Abra `vantagens/seguro.json`, ponha `"ativo": true` e o preço, e reinicie o servidor:

```json
{
  "ativo": true,
  "nome": "Seguro",
  "efeito": "guardar_itens",
  "regras": {
    "nivel": { "de": 10, "ate": 250 },
    "custo": { "Money": 5000 },
    "espera": "1h"
  },
  "dura": { "tempo": "1h" },
  "guardar_itens": { "solta": "Item" }
}
```

O que você não escreve fica no valor de fábrica. Daí em diante, mudou um arquivo? `!vantagensrecarregar`. Só é preciso reiniciar para estrear um efeito que nenhuma vantagem
usava quando o servidor ligou: o comando avisa.

Para **tirar** uma vantagem, ponha `"ativo": false` e deixe o arquivo na pasta: ninguém mais liga, e quem já tem fica com ela até acabar.

## Criar a sua

Copie `vantagens/_modelo.json` com outro nome, como `viajante.json`. O nome do arquivo é o id dela. O `efeito` é um destes quatro:

| `efeito` | Faz | O grupo dele |
|---|---|---|
| `guardar_itens` | na morte cai menos. Nunca mais do que já ia cair | `solta`: `None` (nada), `Item` (a mochila) ou `ItemAndEquipment` (os Pals ficam) |
| `sem_pvp` | sem dano entre a pessoa e os outros jogadores, nos dois sentidos | Pals de base, zonas de PvP e lutas combinadas |
| `voltar_ao_corpo` | leva de volta ao lugar da última morte | até quando, perto da bolsa ou do corpo, e onde não pode |
| `achar_matador` | diz onde está quem matou | até quando, direção, marcador no mapa e se aparece sozinha |

Em [`exemplos/vantagens`](exemplos/vantagens) há um viajante (até o nível 19, não perde nada por 10 minutos, de graça, uma vez por dia), um modo pacífico, um seguro que só a
loja dá e uma bússola que aparece sozinha.

## Comandos

| Comando | Quem | O que faz |
|---|---|---|
| `!vantagens` | todos | as que a pessoa tem e as que pode usar, com o motivo quando não pode |
| `!seguro`, `!vivo`... | quem a vantagem deixar | usa. O nome, os apelidos e a ajuda ficam no arquivo de cada uma |
| `!vantagemdar jogador vantagem tempo` | admin | dá, sem custo nem regra. Já ligada, soma. Sem o tempo, vale o do arquivo |
| `!vantagemtirar jogador vantagem` | admin | tira |
| `!vantagensrecarregar` | admin | lê o `config.json` e a pasta `vantagens` de novo |

Um nome com espaço vai entre aspas. Os nomes se trocam no `config.json`.

## Configuração

As chaves de cada vantagem que mais se mudam. Todas, com os textos, estão em [docs/configuracao.md](docs/configuracao.md).

| Chave | De fábrica | |
|---|---|---|
| `ativo` | `false` nos arquivos que vêm | liga a vantagem |
| `comando.nome` | o nome do arquivo | o comando, sem a `!`. Com `"ativo": false`, só o admin e a loja dão |
| `regras.quem` | `"todos"` | um grupo do alado-comandos (`"vip"`), um uid ou uma lista |
| `regras.modos` | `[]` | só estes modos do alado-modos |
| `regras.nivel` | `{ "de": 0, "ate": 250 }` | os dois contam |
| `regras.custo` | `{}` | id do item e quantidade: `{ "Money": 5000, "DogCoin": 2 }` |
| `regras.espera` | `"1h"` | para usar de novo. Conta do fim do efeito (`espera_conta`). `"uma_vez"` = nunca mais |
| `regras.limite` | `{ "usos": 0, "em": "1d" }` | no máximo tantos usos em tanto tempo; `0` = sem limite |
| `regras.em_combate` | `"barra"` | ou `"deixa"` |
| `regras.so_em`, `nao_em` | `[]` | zonas do alado-zonas, pelo id ou pela etiqueta |
| `dura.tempo` | `"1h"` | ou `"sempre"` |
| `dura.mortes` | `0` | acaba depois de tantas mortes; `0` = todas as do tempo |
| `dura.conta_fora` | `true` | `false`: o tempo para quando a pessoa sai do servidor |
| `grupo` | `""` | uma palavra igual em várias: só uma delas por vez |

O `config.json` tem os comandos do módulo, quem é admin, de onde vem o combate, os avisos e os textos. Chave errada não passa calada: o log e o
`!vantagensrecarregar` dizem o arquivo, a chave e o que é aceito.

## A cobrança

- **Só se valeu, e uma vez só.** No `!seguro`, no `!vivo` e no `!intacto`, a vantagem liga e então é cobrada; faltou item, não liga. No `!resurgir`, o custo só sai quando o
  personagem aparece no destino. No `!vinganca`, na primeira resposta de cada morte: perguntar de novo é livre, e quem matou ter saído do servidor não custa nada.
- **Fica gravado.** Reiniciar ou cair não tira nada de ninguém. O que dura conta pelo relógio, ou para com a pessoa fora, como você escolher em `conta_fora`.
- **Uma vantagem que não ajudou não se gasta.** Se já não ia cair nada, o `!intacto` continua para a próxima. Quem foi levantado pelos amigos não morreu.
- **Da loja:** a ação `vantagens.dar` liga na hora, soma, ou entrega usos de graça para a pessoa usar quando quiser, mesmo com ela fora do servidor.

## Com os outros módulos

Todos são opcionais, menos o alado-core.

| Módulo | Com ele |
|---|---|
| [alado-modos](https://github.com/grolandao/alado-modos) **1.2.0** | é ele quem decide o que cai ao morrer, e este módulo pede a ele. Vantagem só para um modo. Luta combinada |
| [alado-pvp](https://github.com/grolandao/alado-pvp) | sabe quem está em combate |
| [alado-zonas](https://github.com/grolandao/alado-zonas) | vantagem só numa zona, ou menos nela. Numa zona de PvP liberado o `!vivo` não protege, a não ser que você queira |
| [alado-teleportes](https://github.com/grolandao/alado-teleportes) | o `!resurgir` pode seguir a contagem e as regras de um ponto |
| alado-raid | quem está de `!vivo` não deveria raidar. Ele pode perguntar a este módulo: [docs/integrar.md](docs/integrar.md) |

**Com o alado-modos 1.0.0 ou 1.1.0**, as vantagens de `guardar_itens` (`!seguro` e `!intacto`) ficam indisponíveis: o log avisa, e ninguém paga. As outras funcionam. Sem o
alado-modos, este módulo troca sozinho o que cai.

Ações, eventos e a API estão em [docs/eventos-e-api.md](docs/eventos-e-api.md).

## Limites

- O `!vivo` **não é invencibilidade**: queda, veneno, fogo, bicho, chefe e NPC ferem. Torres e armadilhas de uma base também.
- Ele não protege as construções. Quem cuida disso é o módulo de raid.
- O dono do servidor escolhe a morte que vale: com `"DeathPenalty": None` no `PalWorldSettings.ini` já não cai nada, e o `!seguro` diz isso em vez de cobrar.
- O marcador no mapa é visto pela guilda inteira e gasta um lugar do limite de marcadores do jogo.

## Compilar

Com Docker, e o `alado-core`, o `alado-ue4ss` e o `alado-comandos` clonados ao lado deste:

```bash
scripts/testar.sh     # os testes que não precisam do jogo
scripts/compilar.sh   # saida/AladoVantagens/
scripts/instalar.sh /caminho/do/PalServer saida/AladoVantagens
```

## O que foi testado

- Sem o jogo: 163 conferências das regras e dos arquivos, e 369 do módulo com o AladoComandos de verdade, num jogo de mentira. Entram a cobrança que falha no meio, o
  servidor que cai antes e depois de cada passo, a morte que acaba com a vantagem, os limites por período e o alado-modos novo, velho e ausente.
- Num servidor do Palworld 1.1.1, **sem jogador**: o módulo sozinho e junto com os outros `alado-*`, com tudo desligado e com tudo ligado. Todas as funções e campos do jogo
  que ele usa foram achados, e a troca do que cai ao morrer foi posta e devolvida.

**Não foi testado com jogadores:** uma morte de verdade com cada vantagem, um golpe barrado pelo `!vivo`, a volta do `!resurgir` até a bolsa e o marcador no mapa da guilda.
Achou algo errado? Abra uma [issue](https://github.com/grolandao/alado-vantagens/issues).

## Licença

[MIT](LICENSE). Créditos em [CREDITOS.md](CREDITOS.md). Projeto independente, sem relação com a Pocketpair.
