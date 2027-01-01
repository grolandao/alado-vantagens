# Changelog

Formato do [Keep a Changelog](https://keepachangelog.com/pt-BR/1.1.0/); versões no estilo
[SemVer](https://semver.org/lang/pt-BR/).

## [1.0.0] - 2027-01-01

Primeira versão, para o **Palworld 1.1.1** com o `alado-ue4ss` e o `alado-core` 1.0.0. O `alado-comandos`, o `alado-modos` (1.2.0), o `alado-pvp`, o
`alado-zonas` e o `alado-teleportes` são opcionais.

- Cinco vantagens, todas desligadas de fábrica: `!seguro`, `!vivo`, `!intacto`, `!resurgir` e `!vinganca`.
- Um arquivo por vantagem, com quem pode, modos, nível, custo, espera, limite, combate, zonas, duração e textos. Dá para criar outras a partir dos mesmos quatro
  efeitos: `guardar_itens`, `sem_pvp`, `voltar_ao_corpo` e `achar_matador`.
- O que cada um tem fica em `dados/vantagens.json` e sobrevive a reinício e queda. O tempo pode parar com a pessoa fora do servidor.
- `!vantagens`, `!vantagemdar`, `!vantagemtirar` e `!vantagensrecarregar`; as ações `vantagens.*`, para a loja e a API; os eventos; e o serviço
  `alado_vantagens.h`, com a pergunta "está protegido?".
