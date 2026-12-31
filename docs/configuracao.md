# O config.json

Fica em `Mods/AladoLogout/config.json`. Mudou? Digite `!logoutrecarregar` no jogo, ou chame `logout.recarregar`. Não precisa reiniciar.

Tudo é opcional: o que você apagar volta ao valor de fábrica. Chave ou valor errado também fica no valor de fábrica, e a janela do
`!logoutrecarregar` (e o log) diz qual é e como escrever.

## As chaves

| Chave | Valores | De fábrica | O que faz |
|---|---|---|---|
| `ativo` | `true`, `false` | `true` | desligado, o módulo não marca combate nem deixa corpo |
| `tempo_de_combate` | `"5s"` a `"1h"` | `"60s"` | por quanto tempo quem feriu ou foi ferido fica em combate. Cada golpe recomeça a contagem |
| `selvagens` | `true`, `false` | `false` | golpe em bicho sem dono, ou dele, também põe em combate |
| `corpo` | grupo | | o corpo de quem sai em combate |
| `corpo.ativo` | `true`, `false` | `true` | desligado, o módulo só marca o combate e avisa: quem sai some na hora |
| `corpo.tempo` | `"5s"` a `"1h"` | `"60s"` | por quanto tempo o corpo fica |
| `avisos` | grupo | | o que o jogo mostra. Os eventos saem sempre |
| `avisos.ativo` | `true`, `false` | `true` | desligado, nenhum aviso |
| `avisos.entrou` | `true`, `false` | `true` | para o jogador, quando entra em combate. Não repete a cada golpe |
| `avisos.acabou` | `true`, `false` | `true` | para o jogador, quando o combate acaba |
| `avisos.anuncio` | `"nao"`, `"chat"`, `"tela"` | `"nao"` | conta a todos que alguém saiu em combate e deixou o corpo |
| `textos` | grupo | | troca qualquer texto da lista abaixo |

**Tempo** é sempre o número colado na unidade: `s`, `min`, `h`. Certo: `"30s"`, `"5min"`, `"1min 30s"`. Errado: `"5 minutos"`.

O arquivo aceita comentários com `//`, mas **não** vírgula sobrando antes de fechar um grupo. O `!logoutrecarregar` recusa e não muda nada.

```json
{ "tempo_de_combate": "90s", "corpo": { "tempo": "2min" }, "avisos": { "anuncio": "chat" } }
```

## O que põe em combate

| | Entra em combate? |
|---|---|
| Ferir outro jogador, ou o Pal dele, com arma, Pal, montaria ou projétil | os dois |
| Bater no corpo de quem saiu | só quem bateu |
| Golpe que outro módulo barrou, como o `alado-modos` entre modos diferentes | não |
| Ferir um bicho selvagem ou um Pal de base, ou ser ferido por ele | só com `selvagens` ligado |
| Ferir uma construção | não |
| Queda, fogo, veneno, fome | não |

Quem morre em combate sai dele ao renascer ou ao ser levantado.

O coliseu do jogo conta como qualquer luta: os lutadores ficam em combate por mais um tempo depois dela.

## Se o seu servidor já deixa o corpo de todo mundo

O jogo tem uma opção no `PalWorldSettings.ini`, `bExistPlayerAfterLogout`. Desligada, quem sai some. Ligada, todo mundo que sai deixa o corpo até voltar.

- **Com ela desligada**, que é o normal, o módulo liga a opção na memória do servidor só enquanto alguém está em combate, e desliga em seguida. O
  `PalWorldSettings.ini` não é tocado, nem quando o servidor desliga.
- **Com ela ligada**, o módulo respeita: não mexe na opção e **não tira corpo nenhum**, nem o de quem saiu em combate. Ele só marca o combate, avisa e conta.
  Para usar o prazo do corpo, ponha `bExistPlayerAfterLogout=False` no `.ini`, com o servidor parado.

## Os textos

Escreva só os que quiser trocar. O que está entre `{ }` vira o valor. Um texto vazio (`""`) desliga aquele aviso.

| Texto | Quando | De fábrica |
|---|---|---|
| `entrou` | entrou em combate | Você está em combate. Se sair agora, o seu corpo fica no jogo. |
| `entrou_sem_corpo` | o mesmo, com `corpo.ativo` desligado | Você está em combate. |
| `acabou` | o combate acabou | O seu combate acabou. |
| `anuncio` | para todos, se ligado | {nome} saiu do jogo em combate. O corpo fica por {tempo}. |
| `anuncio_sem_prazo` | o mesmo, com a opção do servidor ligada | {nome} saiu do jogo em combate. O corpo ficou no lugar. |
| `falta` | resposta do `!combate` | Faltam {tempo} para o seu combate acabar. Se sair antes, o corpo fica por {corpo}. |
| `falta_sem_prazo` | com a opção do servidor ligada | Faltam {tempo} para o seu combate acabar. Se sair antes, o corpo fica até você voltar. |
| `falta_sem_corpo` | com `corpo.ativo` desligado | Faltam {tempo} para o seu combate acabar. |
| `livre` | `!combate` fora de combate | Você não está em combate. |
| `desligado` | `!combate` com o módulo desligado | A marca de combate está desligada neste servidor. |
