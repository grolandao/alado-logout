#!/usr/bin/env bash
# testar.sh: os testes que não precisam do jogo. Usa Docker, o alado-core, o alado-comandos e o alado-pvp clonados ao lado
# (ou ALADO_CORE=/caminho, ALADO_COMANDOS=/caminho e ALADO_PVP=/caminho).
#   puro    a opção do jogo, o prazo dos corpos, os tempos e os exemplos dos documentos
#   modulo  o AladoComandos compilado, o alado-pvp e este módulo, os dois com um jogo de mentira (testes/jogo_falso.cpp no lugar de src/jogo.cpp)
# O jogo.cpp de verdade só se prova num servidor.
set -euo pipefail
RAIZ="$(cd "$(dirname "$0")/.." && pwd)"
CORE="$(cd "${ALADO_CORE:-$RAIZ/../alado-core}" && pwd)"
CMD="$(cd "${ALADO_COMANDOS:-$RAIZ/../alado-comandos}" && pwd)"
PVP="$(cd "${ALADO_PVP:-$RAIZ/../alado-pvp}" && pwd)"
[[ -f "$CMD/saida/AladoComandos/modulo.so" ]] || "$CMD/scripts/compilar.sh"
docker run --rm --tmpfs /tmp/memoria:mode=1777 --user "$(id -u):$(id -g)" --volume "$RAIZ:/repo:ro" --volume "$CORE:/core:ro" --volume "$CMD:/comandos:ro" --volume "$PVP:/pvp:ro" gcc:14 bash -euc '
  export F="-std=c++20 -g -Wall -Wextra -I/core/AladoCore/include -I/core/AladoCore/terceiros -I/core/AladoCore/src"
  S=/repo/AladoLogout/src
  (g++ $F -O1 -fsanitize=address,undefined $S/{regras,texto}.cpp /repo/testes/{puro,jogo_falso}.cpp -o /tmp/puro && /tmp/puro /repo) & a=$!
  (g++ $F -fPIC -shared -fvisibility=hidden -fno-gnu-unique $S/{main,regras,texto}.cpp /repo/testes/jogo_falso.cpp -o /tmp/modulo.so) & c=$!
  # os dois jogos de mentira têm o mesmo nome: o do alado-pvp vira outro
  (g++ $F -fPIC -shared -fvisibility=hidden -fno-gnu-unique -Djogo_falso=jogo_do_pvp -DJogoFalso=JogoDoPvp /pvp/AladoPvp/src/{main,regras,config,texto}.cpp /pvp/testes/jogo_falso.cpp -o /tmp/pvp.so) & d=$!
  (g++ $F -rdynamic /repo/testes/modulo.cpp /core/AladoCore/src/puro/{acoes,base,modulos}.cpp -o /tmp/modulo) & b=$!
  r=0; wait $a || r=1; wait $c || r=1; wait $b || r=1; wait $d || r=1
  [ ! -x /tmp/modulo ] || [ ! -f /tmp/modulo.so ] || [ ! -f /tmp/pvp.so ] || /tmp/modulo || r=1
  exit $r'
