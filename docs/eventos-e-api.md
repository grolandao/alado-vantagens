# Ações, eventos e API

Para o site, a loja, o bot do Discord e outros módulos. A API é a do [alado-core](https://github.com/grolandao/alado-core/blob/main/docs/api.md).

## Ações

`vantagem` é o id (o nome do arquivo) ou o nome dela.

| Ação | Parâmetros | O que faz |
|---|---|---|
| `vantagens.dar` | `uid`, `vantagem`; `tempo`, `mortes` ou `usos`; `aviso` | dá, sem custo nem regra. **O jogador não precisa estar no servidor** |
| `vantagens.tirar` | `uid`, `vantagem`, `aviso` | tira, com os usos de graça dela |
| `vantagens.zerar` | `uid`; `vantagem` | apaga a espera e os usos contados |
| `vantagens.ver` 👁 | `uid` | `ativas`, `gratis`, `sem_pvp` e `ultima_morte` |
| `vantagens.usar` | `jogador`, `vantagem`, `aviso` | usa pelo jogador, com todas as regras e o custo |
| `vantagens.pode` 👁 | `jogador`, `vantagem` | `pode`, `motivo` e `mensagem`. Não liga nada |
| `vantagens.listar` 👁 | | todas, até as desligadas e os arquivos com erro |
| `vantagens.recarregar` | | lê tudo de novo; devolve `problemas` |
| `vantagens.diagnostico` 👁 | | o que foi achado no jogo, o que funciona e os contadores |

👁 só consulta. `aviso: false` não mostra nada ao jogador.

### Vender na loja

`vantagens.dar` tem três jeitos:

| Mande | Acontece |
|---|---|
| só `uid` e `vantagem` | liga agora, com o tempo e as mortes do arquivo. Nas que agem na hora (`voltar_ao_corpo`, `achar_matador`), entrega um uso de graça |
| `tempo` e/ou `mortes` | liga agora com estes. `"tempo": "sempre"` não acaba. Se já está ligada, soma |
| `usos` | entrega usos de graça: a pessoa digita o comando quando quiser, sem custo, espera nem limite |

```json
{ "id": "pedido-1234", "dados": { "uid": "00000000000000000000000000000000", "vantagem": "vivo", "tempo": "2d" } }
```

Mande o `id` do pedido: se a rede cair e você repetir, o alado-core não entrega duas vezes. O que foi dado não gasta a espera nem o limite do jogador. Para vender uma
vantagem que não tem comando, ponha `"comando": { "ativo": false }` no arquivo dela.

No `AladoCore/config.json`, dê à loja só o que ela usa: `"permissoes": ["vantagens.dar", "vantagens.ver", "vantagens.listar"]`.

### Respostas de erro

| Código | `erro` | |
|---|---|---|
| 400 | `parametro_invalido` | a `mensagem` diz qual |
| 403 | `quem` | em `vantagens.usar`: a vantagem não é para ele |
| 404 | `nao_conheco` | não existe |
| 409 | `desligada`, `outra`, `nao_tem`, `ambiguo` | e, em `vantagens.usar`, o motivo da recusa: `nivel`, `nivel_demais`, `modo`, `zona`, `combate`, `espera`, `uma_vez`, `limite`, `custo`, `cobranca`, `ja_ligada`, `a_toa`, `sem_morte`, `ja_voltou`, `lugar_ruim`, `sem_corpo`, `ja_indo`, `sem_matador`, `matador_saiu`... |
| 503 | `indisponivel` | o efeito não funciona neste servidor: nada foi dado nem cobrado. Não repita; veja o log |

## Eventos

Todos têm `uid`, `nome`, `vantagem`, `titulo`, `efeito` e `texto`, uma frase pronta.

| Evento | Quando | Mais campos |
|---|---|---|
| `vantagens.ligou` | o jogador ligou | `por`, `segundos` (`null` = sem prazo), `mortes`, `custo`, `gratis` |
| `vantagens.ganhou` | o admin, a loja ou um módulo deu | `por`, e `segundos` e `mortes`, ou `usos` |
| `vantagens.usada` | serviu: uma morte que soltou menos, uma volta que chegou, um matador achado | numa morte, `caiu` e `restam`; nas outras, `por`, `custo`, `gratis` e `posicao` ou `matador` |
| `vantagens.acabou` | | `motivo`: `tempo`, `mortes`, `tirada` ou `vingou` |
| `vantagens.recusou` | não pôde usar | `motivo`, como nos erros acima |
| `vantagens.falhou` | o `!resurgir` não chegou. Nada foi cobrado | `motivo` |

`por`: `comando`, `acao`, `modulo` ou `sozinha`. Tudo, menos as recusas, fica em `AladoCore/logs/registros/vantagens-<dia>.jsonl`. Os golpes barrados só são contados, em
`vantagens.diagnostico`.
