# Configuração

Dois lugares: o `config.json`, com o que vale para o módulo inteiro, e um arquivo por vantagem na pasta `vantagens/`. Mudou? `!vantagensrecarregar`.

**Conteúdo:** [Uma vantagem](#uma-vantagem) · [As regras](#as-regras) · [Quanto dura](#quanto-dura) · [Cada efeito](#cada-efeito) · [O config.json](#o-configjson) ·
[Textos](#textos) · [Erros comuns](#erros-comuns)

- Tempo se escreve entre aspas, com o número colado na unidade: `"30s"`, `"5min"`, `"1h"`, `"2d"`, `"1d 12h"`.
- Os arquivos aceitam comentários com `//`. O `config.json` não aceita vírgula sobrando antes de uma chave que fecha.
- Chave que não existe é erro, e a mensagem diz a mais parecida.
- **Um arquivo com erro não derruba os outros.** No `!vantagensrecarregar`, a vantagem dele continua como estava antes; na partida do servidor, fica de fora.

## Uma vantagem

O nome do arquivo é o id: minúsculas, números, `-` e `_`, até 32 letras. Arquivo que começa com `_` não é lido. Só o `efeito` é obrigatório.

| Chave | De fábrica | |
|---|---|---|
| `ativo` | `true` | **os arquivos que vêm no zip têm `false`**. Desligar não tira de quem já tem |
| `nome` | o id | como aparece nos textos |
| `descricao` | `""` | aparece no `!vantagens`; até 200 letras |
| `efeito` | obrigatório | `guardar_itens`, `sem_pvp`, `voltar_ao_corpo` ou `achar_matador` |
| `comando` | ligado, com o id | `ativo`, `nome`, `apelidos`, `ajuda` e `escondido`. Com `"ativo": false`, só o admin e a loja dão |
| `regras` | | [abaixo](#as-regras) |
| `dura` | | [abaixo](#quanto-dura). Só em `guardar_itens` e `sem_pvp` |
| `grupo` | `""` | só uma ligada por vez entre as do mesmo grupo. Vazio junta com qualquer uma |
| o nome do efeito | | o grupo de chaves [dele](#cada-efeito). O de outro efeito é erro |
| `na_lista` | `true` | aparece no `!vantagens` |
| `textos` | `{}` | os [textos](#textos) que mudam só nesta |

Duas de `guardar_itens` ligadas ao mesmo tempo: vale a que solta menos. No empate, a que não conta mortes, para a outra não se gastar.

## As regras

| Chave em `regras` | De fábrica | |
|---|---|---|
| `quem` | `"todos"` | um grupo do alado-comandos, um uid ou uma lista. Admin passa sempre |
| `modos` | `[]` | ids do alado-modos. Vazio = qualquer um. Sem o alado-modos, uma vantagem com `modos` fica fechada, e o log avisa |
| `nivel.de`, `nivel.ate` | `0`, `250` | os dois contam |
| `custo` | `{}` | id do item e quantidade. Vários: cobra todos ou nenhum. Um id que o jogo não tem deixa a vantagem desligada, e não de graça |
| `espera` | `"0s"` | para usar de novo; `"uma_vez"` = nunca mais. Os arquivos que vêm no zip trazem a deles |
| `espera_conta` | `"do_fim"` | de quando o efeito acabou; `"do_comeco"`: de quando foi ligada |
| `limite.usos`, `limite.em` | `0`, `"1d"` | no máximo tantos usos nas últimas 24 horas (ou o tempo que você puser). `0` = sem limite |
| `em_combate` | `"barra"` | ou `"deixa"`. Quem diz é o alado-pvp e o alado-modos. Para `voltar_ao_corpo`, vale o `impede: teleporte` do alado-pvp |
| `so_em`, `nao_em` | `[]` | zonas do alado-zonas, pelo id ou pela etiqueta. Sem ele, `so_em` fecha a vantagem e `nao_em` não vale |

Uma recusa não gasta nada: nem item, nem espera, nem limite.

## Quanto dura

Só para `guardar_itens` e `sem_pvp`. Os outros dois agem na hora.

| Chave em `dura` | De fábrica | |
|---|---|---|
| `tempo` | `"10min"` | ou `"sempre"` |
| `mortes` | `0` | só `guardar_itens`: acaba depois de tantas mortes. Com tempo e mortes, acaba no que vier primeiro. `0` = todas as do tempo |
| `conta_fora` | `true` | `false`: o tempo para quando a pessoa sai. O corpo que ela deixou continua protegido. Se o servidor cair, ela perde no máximo um minuto |
| `so_no_modo` | `true` | com `modos`: trocou para um modo fora da lista, para de valer até voltar; o tempo continua correndo |

## Cada efeito

### `guardar_itens`

| Chave | De fábrica | |
|---|---|---|
| `solta` | `"Item"` | `"None"`: nada. `"Item"`: a mochila. `"ItemAndEquipment"`: a mochila e o equipamento, e os Pals ficam |

Nunca cai mais do que já ia cair. Uma morte em que a vantagem não mudou nada não gasta `mortes`. Vale o que a pessoa tinha quando a vida zerou: ligar já no chão não adianta.

### `sem_pvp`

| Chave | De fábrica | |
|---|---|---|
| `pals_de_base` | `true` | também entre a pessoa e os Pals das bases das outras guildas |
| `zona_de_pvp` | `true` | dois jogadores numa zona com `"pvp": "liberado"` do alado-zonas se ferem, mesmo com a vantagem. `false`: ela protege ali também |
| `luta_combinada` | `true` | o mesmo numa luta combinada do alado-modos (coliseu, duelo) |

Barra o golpe entre a pessoa e qualquer outro jogador, a pé, montado ou com o Pal em campo, dos dois lados, também os da mesma guilda. Não mexe em chefe, torre, raid, bicho,
NPC, queda, veneno nem nas torres e armadilhas de uma base.

### `voltar_ao_corpo`

| Chave | De fábrica | |
|---|---|---|
| `janela` | `"5min"` | até quando depois da morte |
| `para` | `"bolsa"` | perto da bolsa da morte; sem bolsa, onde morreu. `"corpo"`: sempre onde morreu |
| `bolsa_ate` | `100` | metros entre a bolsa e o lugar da morte |
| `por_morte` | `1` | quantas voltas por morte |
| `altura` | `100` | centímetros acima do lugar |
| `z_minimo` | `-20000` | mais fundo que isto, em centímetros, é masmorra: não volta |
| `nao_chega_em` | `[]` | zonas em que não se volta, pelo id ou pela etiqueta. Onde a pessoa não pode entrar, com o alado-zonas 1.1.0, já não volta |
| `ponto` | `""` | id de um ponto **ligado** do alado-teleportes: valem a contagem e as regras dele, menos o custo e a espera, que são daqui |
| `protecao_ao_chegar` | `true` | `false`: tira a proteção de teleporte do alado-pvp |

### `achar_matador`

| Chave | De fábrica | |
|---|---|---|
| `janela` | `"15min"` | até quando depois da morte |
| `direcao` | `true` | diz também "ao norte" |
| `sozinha` | `false` | aparece ao renascer, sem comando. Conta como uso. Não junta com `custo` |
| `z_minimo` | `-20000` | quem está mais fundo que isto está numa masmorra |
| `marcador.ativo` | `false` | um marcador no mapa da guilda, que segue quem matou |
| `marcador.a_cada` | `"30s"` | de quanto em quanto ele anda |
| `marcador.icone` | `0` | o número do ícone no jogo |
| `marcador.tentativas` | `3` | quantas vezes tentar, com o mapa cheio |

O custo e a espera contam uma vez por morte. Acaba com a `janela`, com outra morte ou quando a pessoa mata quem a matou. Um marcador que sobrou de uma queda do servidor some
quando alguém da guilda entra.

## O config.json

| Chave | De fábrica | |
|---|---|---|
| `ativo` | `true` | `false`: nada funciona, nem o que já foi ligado |
| `admin.grupos`, `admin.uids` | `["admin"]`, `[]` | quem passa por `quem` |
| `comandos.lista`, `dar`, `tirar`, `recarregar` | ligados | cada um com `ativo`, `nome`, `apelidos`, `ajuda` e `escondido` |
| `intervalo` | `"3s"` | entre dois pedidos da mesma pessoa no chat |
| `golpe_final` | `"30s"` | quem morre de queda ou veneno: conta como quem matou o último jogador que bateu até este tempo antes. `"0s"` = ninguém |
| `combate.pvp`, `combate.modos` | `true` | de onde vem "está em combate" |
| `avisos.ativo` | `true` | `false`: o módulo só responde aos comandos |
| `avisos.antes_de_acabar` | `"1min"` | `"0s"` = não avisa |
| `avisos.golpe_barrado` | `true` | diz a quem bateu por que não feriu |
| `avisos.intervalo` | `"10s"` | entre dois avisos desses |
| `eventos.enviar`, `eventos.gravar` | `true` | veja [eventos-e-api.md](eventos-e-api.md) |
| `textos` | `{}` | os que você quer trocar |

Nome de comando que mudou vale depois de reiniciar: o alado-comandos não tira comando com o servidor no ar.

## Textos

Ponha em `textos`, no `config.json` ou no arquivo da vantagem, só os que quer trocar. `""` não mostra. O que está entre colchetes some quando o campo dele está vazio.

| Texto | Quando | De fábrica | Campos |
|---|---|---|---|
| `ligou` | ligou pelo comando | {vantagem}: ligada[ por {tempo}][, {mortes}]. | `{vantagem}`, `{tempo}`, `{mortes}`, `{jogador}` |
| `mortes_uma` | o `{mortes}` das outras frases, com uma morte | vale na sua próxima morte | — |
| `mortes_varias` | o mesmo, com mais de uma | vale nas suas próximas {quantas} mortes | `{quantas}` |
| `ganhou` | o admin ou a loja deu | Você ganhou {vantagem}[ por {tempo}][, {mortes}]. | `{vantagem}`, `{tempo}`, `{mortes}`, `{jogador}` |
| `ganhou_usos` | o admin ou a loja deu usos de graça | Você ganhou {quantas}x {vantagem} de graça.[ Para usar: {comando}] | `{vantagem}`, `{quantas}`, `{comando}`, `{jogador}` |
| `cobrado` | depois de pagar | Pagou {custo} por {vantagem}. | `{vantagem}`, `{custo}`, `{jogador}` |
| `acabando` | falta o tempo de `avisos.antes_de_acabar` | {vantagem} acaba em {tempo}. | `{vantagem}`, `{tempo}`, `{jogador}` |
| `acabou` | o tempo acabou | {vantagem} acabou.[ Dá para usar de novo em {tempo}.] | `{vantagem}`, `{tempo}`, `{jogador}` |
| `tirada` | o admin tirou | {vantagem} foi tirada de você. | `{vantagem}`, `{jogador}` |
| `guardou` | morreu, e a vantagem valeu | {vantagem}: {perda}. | `{vantagem}`, `{perda}`, `{jogador}` |
| `perda_none` | o `{perda}` com `None` | você não perdeu nada | — |
| `perda_item` | com `Item` | caiu só a mochila, e o equipamento ficou | — |
| `perda_itemandequipment` | com `ItemAndEquipment` | caíram a mochila e o equipamento, e os Pals ficaram | — |
| `barrou_meu` | bateu em alguém com a própria `sem_pvp` ligada | Com {vantagem} ligada você não fere outros jogadores. | `{vantagem}`, `{alvo}`, `{jogador}` |
| `barrou_dele` | bateu em quem tem `sem_pvp` | {alvo} está com {vantagem}: vocês não se ferem. | `{vantagem}`, `{alvo}`, `{jogador}` |
| `quem` | não está em `quem` | {vantagem} não é para você. | `{vantagem}`, `{jogador}` |
| `nivel` | abaixo do nível | Para usar {vantagem} precisa do nível {nivel}. | `{vantagem}`, `{nivel}`, `{jogador}` |
| `nivel_demais` | acima do nível | {vantagem} é só até o nível {nivel}. | `{vantagem}`, `{nivel}`, `{jogador}` |
| `modo` | outro modo | Seu modo de jogo não pode usar {vantagem}. | `{vantagem}`, `{jogador}` |
| `zona` | `so_em` ou `nao_em` | Aqui não dá para usar {vantagem}. | `{vantagem}`, `{jogador}` |
| `combate` | em combate | Você está em combate. Espere {tempo}. | `{vantagem}`, `{tempo}`, `{jogador}` |
| `espera` | ainda na espera | {vantagem}: de novo em {tempo}. | `{vantagem}`, `{tempo}`, `{jogador}` |
| `uma_vez` | `"espera": "uma_vez"`, e já usou | {vantagem} só dá para usar uma vez, e você já usou. | `{vantagem}`, `{jogador}` |
| `limite` | passou do `limite` | {vantagem}: você já usou {usos} vezes. De novo em {tempo}. | `{vantagem}`, `{usos}`, `{tempo}`, `{jogador}` |
| `custo` | não tem os itens | Falta {custo} para usar {vantagem}. | `{vantagem}`, `{custo}`, `{jogador}` |
| `cobranca` | o jogo não deixou tirar os itens | Não consegui cobrar. {vantagem} não foi ligada. | `{vantagem}`, `{jogador}` |
| `ja_ligada` | já tem esta | {vantagem} já está ligada.[ Acaba em {tempo}.] | `{vantagem}`, `{tempo}`, `{jogador}` |
| `outra` | tem outra do mesmo `grupo` | Você já está com {outra} ligada. | `{vantagem}`, `{outra}`, `{jogador}` |
| `cedo` | repetiu o comando antes do `intervalo` | Espere {tempo} para pedir de novo. | `{vantagem}`, `{tempo}`, `{jogador}` |
| `a_toa` | já ia cair aquilo ou menos | Neste servidor já não cai mais do que {vantagem} deixa cair. | `{vantagem}`, `{jogador}` |
| `indisponivel` | o efeito não funciona neste servidor; o motivo está no log | {vantagem} não funciona agora neste servidor. | `{vantagem}`, `{jogador}` |
| `desligada` | foi desligada depois que o servidor ligou | {vantagem} está desligada. | `{vantagem}`, `{jogador}` |
| `nao_conheco` | não existe vantagem com esse nome | Não conheço {escrito}.[ Seria {parecido}?] | `{escrito}`, `{parecido}` |
| `sem_morte` | não morreu dentro da `janela` | Você não morreu há pouco tempo. | `{vantagem}`, `{jogador}` |
| `ja_voltou` | passou do `por_morte` | Você já voltou para essa morte. | `{vantagem}`, `{jogador}` |
| `lugar_ruim` | masmorra, zona onde não entra ou `nao_chega_em` | O lugar da sua morte não deixa voltar. | `{vantagem}`, `{jogador}` |
| `sem_corpo` | ainda não renasceu | Espere renascer. | `{vantagem}`, `{jogador}` |
| `ja_indo` | já pediu, e está a caminho | Você já está voltando. | `{vantagem}`, `{jogador}` |
| `teleporte_cedo` | outro teleporte há menos de 10 s | Você acabou de ser teleportado. Tente daqui a pouco. | `{vantagem}`, `{jogador}` |
| `falhou` | não chegou | Não consegui levar você. Nada foi cobrado. | `{vantagem}`, `{jogador}` |
| `indo` | o teleporte começou | Voltando para perto {onde}. | `{vantagem}`, `{onde}`, `{jogador}` |
| `onde_bolsa` | o `{onde}` com a bolsa | da sua bolsa | — |
| `onde_corpo` | o `{onde}` sem ela | de onde você morreu | — |
| `voltou` | chegou | (vazio) | `{vantagem}`, `{jogador}` |
| `sem_matador` | ninguém o matou dentro da `janela` | Nenhum jogador matou você há pouco tempo. | `{vantagem}`, `{jogador}` |
| `matador` | a resposta | {matador} está a {distancia}[, {direcao}].[ Faltam {tempo}.] | `{vantagem}`, `{matador}`, `{distancia}`, `{direcao}`, `{tempo}`, `{jogador}` |
| `matador_saiu` | ele saiu do servidor | {matador} não está no servidor agora. | `{vantagem}`, `{matador}`, `{jogador}` |
| `matador_fundo` | mais fundo que `z_minimo` | {matador} está numa masmorra. | `{vantagem}`, `{matador}`, `{jogador}` |
| `matador_sumido` | ele não tem corpo agora | {matador} está morto ou viajando. Tente daqui a pouco. | `{vantagem}`, `{matador}`, `{jogador}` |
| `marcado` | o marcador apareceu | {matador} está marcado no mapa da sua guilda. | `{vantagem}`, `{matador}`, `{jogador}` |
| `marcador_recusado` | não coube, ou a pessoa não tem guilda | O mapa da guilda não aceitou o marcador.[ Use {comando}.] | `{vantagem}`, `{matador}`, `{comando}`, `{jogador}` |
| `vingou` | matou quem o tinha matado | Vingança cumprida: {matador}. | `{vantagem}`, `{matador}`, `{jogador}` |
| `lista` | o título do `!vantagens` | Vantagens | — |
| `lista_ligada` | uma que a pessoa tem | ligada[, acaba em {tempo}][, {mortes}] | `{tempo}`, `{mortes}` |
| `lista_pode` | uma que pode usar | pode usar[, custa {custo}][, {quantas} de graça] | `{custo}`, `{quantas}` |
| `lista_nenhuma` | não há nenhuma | Não há vantagem para você agora. | `{jogador}` |

As direções também são textos: `norte`, `nordeste`, `leste`, `sudeste`, `sul`, `sudoeste`, `oeste`, `noroeste`.

## Erros comuns

| O log ou o comando diz | O que fazer |
|---|---|
| `o alado-modos ligado é anterior ao 1.2.0` | atualize o alado-modos: é ele quem decide o que cai ao morrer |
| `o efeito "..." não funciona ainda` | reinicie: ele não estava em uso quando o servidor ligou |
| `o jogo não tem o item ...` | confira o id em `item.buscar`; maiúsculas contam |
| `o !... já é de ...` | duas vantagens com o mesmo comando: troque o `comando.nome` de uma |
| `vantagens.json está estragado` | o arquivo foi guardado como `vantagens.json.estragado`; volte o do seu backup com o servidor parado |
| `não consegui gravar dados/vantagens.json` | disco cheio ou pasta sem permissão. O que foi pago vale até o servidor reiniciar; ele tenta de novo sozinho |
