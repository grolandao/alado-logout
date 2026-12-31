# Eventos, Discord e API

## Os eventos

Saem pelo alado-core em tempo real. O [alado-avisos](https://github.com/grolandao/alado-avisos) leva ao Discord e ao seu site; um bot pode escutar pela
[API de eventos](https://github.com/grolandao/alado-core/blob/main/docs/api.md#eventos). Todos trazem `uid`, `nome` e `texto`, já pronto para mostrar.

| Evento | Quando | Outros campos |
|---|---|---|
| `logout.entrou_em_combate` | um jogador entrou em combate. Não repete a cada golpe | `tempo_s` |
| `logout.acabou` | o combate acabou com o jogador no servidor | `motivo`: `tempo` ou `morreu` |
| `logout.saiu_em_combate` | saiu do servidor em combate | `corpo` (ficou corpo?), `tempo_s` (0 = sem prazo) |
| `logout.corpo_morreu` | o corpo que ficou morreu | `fora_s` |
| `logout.corpo_removido` | o módulo tirou o corpo | `motivo`: `tempo`, ou `sobra` para o que ficou de antes; `morreu` |
| `logout.voltou` | a pessoa voltou com o corpo ainda no mundo | `fora_s`, `morreu` |

Os quatro últimos também vão para `AladoCore/logs/registros/logout-<dia>.jsonl`.

## No Discord

Copie [`exemplos/avisos/logout.json`](../exemplos/avisos/logout.json) para `AladoAvisos/destinos/`, cole a url do seu webhook e digite `!avisorecarregar`.

## As ações

Pela [API do alado-core](https://github.com/grolandao/alado-core/blob/main/docs/api.md), pelo Lua ou por outro módulo:

| Ação | O que devolve |
|---|---|
| `logout.combate` | quem está em combate: lista com `uid`, `nome`, `falta_s` |
| `logout.corpos` | os corpos de quem saiu em combate: lista com `uid`, `nome`, `estado` (`vivo`, `caido`, `morto`), `saiu_ha_s`, `falta_s` (`null` = sem prazo) |
| `logout.recarregar` | lê o `config.json` de novo. `problemas` lista o que está errado |
| `logout.diagnostico` | o que o módulo achou no jogo, a opção do servidor e os contadores |

```json
{ "uid": "0123456789ABCDEF0123456789ABCDEF", "nome": "Ana", "falta_s": 42 }
```

O `!combate` usa a `logout.falta`, que não sai pela API.
