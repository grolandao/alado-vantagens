#!/usr/bin/env bash
# testar.sh: os testes que não precisam do jogo. Usa Docker, o alado-core e o alado-comandos clonados ao lado
# (ou ALADO_CORE=/caminho e ALADO_COMANDOS=/caminho).
#   puro    os arquivos de configuração (com os de testes/formato), as esperas, os limites, as pausas e a queda do servidor
#   modulo  o AladoComandos compilado e este módulo com um jogo de mentira (testes/jogo_falso.cpp no lugar de src/jogo.cpp)
# O jogo.cpp de verdade só se prova num servidor.
set -euo pipefail
RAIZ="$(cd "$(dirname "$0")/.." && pwd)"
CORE="$(cd "${ALADO_CORE:-$RAIZ/../alado-core}" && pwd)"
CMD="$(cd "${ALADO_COMANDOS:-$RAIZ/../alado-comandos}" && pwd)"
[[ -f "$CMD/saida/AladoComandos/modulo.so" ]] || "$CMD/scripts/compilar.sh"
docker run --rm ${VER:+-e VER=1} ${NOME_DO_CONTAINER:+--name "$NOME_DO_CONTAINER"} --tmpfs /tmp/memoria:mode=1777 --user "$(id -u):$(id -g)" --volume "$RAIZ:/repo:ro" --volume "$CORE:/core:ro" --volume "$CMD:/comandos:ro" gcc:14 bash -euc '
  export F="-std=c++20 -g -Wall -Wextra -I/core/AladoCore/include -I/core/AladoCore/terceiros -I/core/AladoCore/src"
  S=/repo/AladoVantagens/src
  (g++ $F -O1 -fsanitize=address,undefined $S/{texto,config,estado}.cpp /repo/testes/puro.cpp -o /tmp/puro && /tmp/puro /repo) & a=$!
  (g++ $F -fPIC -shared -fvisibility=hidden -fno-gnu-unique $S/{main,texto,config,estado}.cpp /repo/testes/jogo_falso.cpp -o /tmp/modulo.so) & c=$!
  (g++ $F -rdynamic /repo/testes/modulo.cpp /core/AladoCore/src/puro/{acoes,base}.cpp -o /tmp/modulo) & b=$!
  r=0; wait $a || r=1; wait $c || r=1; wait $b || r=1
  [ ! -x /tmp/modulo ] || [ ! -f /tmp/modulo.so ] || /tmp/modulo || r=1
  exit $r'
