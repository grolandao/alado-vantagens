# AGENTS.md — alado-vantagens

Machine-oriented context for coding agents. Human docs are in Portuguese. When this file and a source file disagree, the source file
wins: report the mismatch.

## 0. FACTS

```yaml
what: alado-core module (C++ .so) for timed or one-shot player perks, one JSON file per perk
runs_on: {palworld: 1.1.1, alado_ue4ss: 1.0.0, alado_core: 1.0.0, contract: 1}
module_name: vantagens
uses: [comandos, modos, pvp, zonas, teleportes]   # all optional; item-keeping perks need modos 1.2.0 when modos is loaded
installed_at: Pal/Binaries/Linux/ue4ss/Mods/AladoVantagens/   # listed in AladoCore/modulos.json, not in mods.txt
reads: [config.json, vantagens/*.json, dados/vantagens.json]   # at start; the first two again on !vantagensrecarregar; _*.json ignored
writes: [dados/vantagens.json]           # what players paid for. Never delete it
effects: [guardar_itens, sem_pvp, voltar_ao_corpo, achar_matador]   # closed list, one per perk
uses_unreal_api: true                    # only in src/jogo.cpp
actions: [vantagens.usar, vantagens.pode, vantagens.dar, vantagens.tirar, vantagens.zerar, vantagens.ver, vantagens.listar, vantagens.recarregar, vantagens.diagnostico, vantagens.comando (api: false)]
events: [vantagens.ligou, vantagens.ganhou, vantagens.usada, vantagens.acabou, vantagens.recusou, vantagens.falhou]
service: {name: vantagens, version: 1, header: AladoVantagens/include/alado_vantagens.h}
core_actions_used: [jogador.ver, jogador.atributos, jogador.teleportar, guilda.listar, item.ver, item.contar, item.cobrar, item.dar, mensagem.avisar, mensagem.janela]
other_actions_used: [comandos.criar, comandos.grupos, teleportes.ir, teleportes.listar, pvp.limpar]
```

## 1. HARD RULES

1. Charge once, and only for something that worked. Timed perks: turn on, get the alado-modos request accepted, then charge; any failure restores the
   previous record (`comecar`). `voltar_ao_corpo`: charge in `chegar()`, after the body was seen at the destination. A refusal costs nothing.
2. Save right after every change (`gravar`), with write to `.tmp` and rename. A damaged file is renamed to `.estragado`, never overwritten.
3. Who decides what drops on death is alado-modos when it is loaded. Ask through `pedir_queda`, and never swap `DeathPenalty` or detour the death functions while
   it is there. An older alado-modos means the effect is unavailable, not that we do it ourselves. Check `ALADO_MODOS_TEM` before use.
4. A request key (`Ativa::chave`) is unique per activation and survives a restart unchanged, so the receipt in alado-modos still matches. Release the receipt
   (`largar_queda`) only after our file was saved.
5. `sem_pvp` only cancels hits, in `ALADO_PERMISSAO`. Never use the game's invincibility: it also removes boss, tower and raid damage. Never change damage values.
6. A death counts when the player respawns (`RequestRespawn`), not when health reaches zero: friends may still revive them.
7. A perk with an unknown cost item stays off. It must never become free.
8. Turning a perk off stops new uses; people who already have it keep it until it ends.
9. Hooks only in `iniciar()`, and only for effects in use. Nothing enabled = no hook at all (tested).
10. One bad file never affects another. An error names the file, the key and the accepted value.
11. No game pointer leaves `jogo.cpp` or is kept between calls. No exception crosses the `.so` boundary.
12. Guild markers created here start with `414C4144`. Never touch a marker without that prefix. They live in the save, so clean up on login.
13. Ship with every perk `"ativo": false` and no cost. Values of a real server only in `exemplos/`.
14. JSON values follow the project standard: Portuguese keys, closed lists, durations as `15s`/`10min`/`1d 12h`, game values in English as in the game (`ItemAndEquipment`).
15. Do not test on a live server. No IPs, passwords, tokens or player uids in the repository. No AI attribution anywhere. Commit/push only when asked.
    Say what was not tested with a connected player.

## 2. MAP

| Path | Contents |
|---|---|
| `AladoVantagens/src/config.*` | `config.json`, perk files, default texts |
| `AladoVantagens/src/estado.*` | the record of each player: active perks, cooldown, limit, group, pause while offline, crash recovery, free uses, last death. No game, no clock of its own |
| `AladoVantagens/src/jogo.*` | everything that touches the Unreal API: who hit whom, who died and by whom, position, death bags, guild markers, and the `DeathPenalty` swap used without alado-modos |
| `AladoVantagens/src/main.cpp` | checks, charging, trips, killer search, markers, hits, requests to alado-modos, commands, actions, service |
| `AladoVantagens/src/leitor.hpp`, `texto.*` | shared JSON reader and text helpers |
| `AladoVantagens/include/` | the service header, and copies of the headers of `modos`, `pvp` and `zonas` |
| `testes/puro.cpp` | config and state; the shipped files, the model and the examples are checked too |
| `testes/modulo.cpp` | the built AladoComandos and this module in a fake core; `jogo_falso.cpp` replaces `jogo.cpp`, and a fake alado-modos 1.2.0 keeps receipts |
| `testes/formato/` | invalid files; the first line of each one is part of the expected error |

## 3. TASKS

| Task | Do |
|---|---|
| Build | `scripts/compilar.sh` (needs `../alado-core`, `../alado-ue4ss` and Docker) |
| Test | `scripts/testar.sh` (also needs `../alado-comandos`) |
| New perk | no code: a file in `vantagens/` |
| New perk key | `Vantagem`, `ler_vantagem`, `vantagem_json`, `_modelo.json`, `docs/configuracao.md` |
| New config key | `Opcoes`, `ler_opcoes`, `config.json` with the default (the test compares), docs |
| New text | `TEXTOS` with its fields, and the table in `docs/configuracao.md` |
| New effect | `Efeito` and `EFEITOS` in the same order, its group, `funciona`, `usar`, `ligar_no_jogo` |
| Game update | start a server with every perk on and read the log: missing names are listed. Then call `vantagens.diagnostico` and expect empty `falta` and `sem_gancho`, every effect with `funciona`, and, without alado-modos, `troca_e_devolve` true |

## 4. PITFALLS

- `jogador.teleportar` emits `jogador.teleportou` before it returns, or later if the player was mounted (202). The trip must already be in `viagens` when it is called.
- Without alado-modos, one death runs four detoured functions, and the last one (the bag) comes from a Blueprint. The decision is taken once (`soltas`) and must stay the same for
  all of them; `completou` may be called more than once and consumes once.
- `OnDeadPlayer_Server` may run while the body already lost its PlayerState; `jogo.cpp` remembers the owner seen at the start of the death.
- A mounted player's body has no PlayerState: the owner comes from the mount.
- Wild Pals also have a group id. `de_outra_guilda` checks it against the guild list, read at most every 30 s and only when a protected player is involved.
- `sem_pvp` in the service is negative for "no end": compare with `!= 0`.
- Time is wall clock in seconds. If the machine clock goes back, a cooldown is capped at its own length.
- alado-comandos cannot remove or change a command. A perk turned off still answers until the restart.
- A refusal from a chat command is returned as success with `mensagem`: a failure would be shown with a prefix.
- `config.json` is parsed by the core first, which refuses trailing commas. Perk files accept them.
