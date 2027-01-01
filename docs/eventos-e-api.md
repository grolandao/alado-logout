# Eventos, Discord e API

## Os eventos

Saem pelo alado-core em tempo real. O [alado-avisos](https://github.com/grolandao/alado-avisos) leva ao Discord e ao seu site; um bot pode escutar pela
[API de eventos](https://github.com/grolandao/alado-core/blob/main/docs/api.md#eventos). Todos trazem `uid`, `nome` e `texto`, já pronto para mostrar.

| Evento | Quando | Outros campos |
|---|---|---|
| `logout.saiu_em_combate` | saiu do servidor em combate | `corpo` (ficou corpo?), `tempo_s` (0 = sem prazo) |
| `logout.corpo_morreu` | o corpo que ficou morreu | `fora_s` |
| `logout.corpo_removido` | o módulo tirou o corpo | `motivo`: `tempo`, ou `sobra` para o que ficou de antes; `morreu` |
| `logout.voltou` | a pessoa voltou com o corpo ainda no mundo | `fora_s`, `morreu` |

Todos também vão para `AladoCore/logs/registros/logout-<dia>.jsonl`.

Quem entra em combate e quem sai dele são eventos do alado-pvp: `pvp.combate_comecou` e `pvp.combate_acabou`.

### Da 1.0.0 para a 2.0.0

| Saiu | Use |
|---|---|
| `logout.entrou_em_combate` | `pvp.combate_comecou`. `tempo_s` é o mesmo |
| `logout.acabou` | `pvp.combate_acabou`. `motivo` também pode ser `admin`, e sai também para quem já saiu do servidor |

## No Discord

Copie [`exemplos/avisos/logout.json`](../exemplos/avisos/logout.json) para `AladoAvisos/destinos/`, cole a url do seu webhook e digite `!avisorecarregar`.

## As ações

Pela [API do alado-core](https://github.com/grolandao/alado-core/blob/main/docs/api.md), pelo Lua ou por outro módulo:

| Ação | O que devolve |
|---|---|
| `logout.combate` | quem está no servidor e em combate, pelo alado-pvp: lista com `uid`, `nome`, `falta_s` |
| `logout.corpos` | os corpos de quem saiu em combate: lista com `uid`, `nome`, `estado` (`vivo`, `caido`, `morto`), `saiu_ha_s`, `falta_s` (`null` = sem prazo) |
| `logout.recarregar` | lê o `config.json` de novo. `problemas` lista o que está errado |
| `logout.diagnostico` | o que o módulo achou no jogo, `combate` (`do alado-pvp`, `desligado no alado-pvp` ou `alado-pvp antigo`), a opção do servidor e os contadores |

```json
{ "uid": "0123456789ABCDEF0123456789ABCDEF", "nome": "Ana", "falta_s": 42 }
```

O `!combate` usa a `logout.falta`, que não sai pela API.
