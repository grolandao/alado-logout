# O config.json

Fica em `Mods/AladoLogout/config.json`. Mudou? Digite `!logoutrecarregar` no jogo, ou chame `logout.recarregar`. Não precisa reiniciar.

**Este módulo precisa do [alado-pvp](https://github.com/grolandao/alado-pvp) com a parte `combate` ligada.** É ele quem diz quem está em combate e por quanto
tempo. Em `AladoPvp/config.json`:

```json
{ "combate": { "ativo": true, "tempo": "60s", "selvagens": false } }
```

Com a parte desligada, ninguém deixa o corpo ao sair, e o log e o `!logoutrecarregar` dizem o que ligar. Depois do `!pvprecarregar` passa a valer sozinho.

Tudo é opcional: o que você apagar volta ao valor de fábrica. Chave ou valor errado também fica no valor de fábrica, e a janela do
`!logoutrecarregar` (e o log) diz qual é e como escrever.

## As chaves

| Chave | Valores | De fábrica | O que faz |
|---|---|---|---|
| `ativo` | `true`, `false` | `true` | desligado, o módulo não deixa corpo nem avisa |
| `corpo` | grupo | | o corpo de quem sai em combate |
| `corpo.ativo` | `true`, `false` | `true` | desligado, quem sai some na hora. O `!combate` e os eventos continuam |
| `corpo.tempo` | `"5s"` a `"1h"` | `"60s"` | por quanto tempo o corpo fica |
| `avisos` | grupo | | o que o jogo mostra. Os eventos saem sempre |
| `avisos.ativo` | `true`, `false` | `true` | desligado, nenhum aviso |
| `avisos.corpo` | `true`, `false` | `true` | para o jogador, quando entra em combate: se sair, o corpo fica. Não repete a cada golpe |
| `avisos.anuncio` | `"nao"`, `"chat"`, `"tela"` | `"nao"` | conta a todos que alguém saiu em combate e deixou o corpo |
| `comandos` | grupo | | os nomes dos comandos, sem o `!`. `""` = não cria. Só esta mudança espera o próximo reinício |
| `comandos.combate` | letras minúsculas e números | `"combate"` | quanto falta para o combate acabar |
| `comandos.recarregar` | letras minúsculas e números | `"logoutrecarregar"` | lê o `config.json` de novo |
| `textos` | grupo | | troca qualquer texto da lista abaixo |

**Tempo** é sempre o número colado na unidade: `s`, `min`, `h`. Certo: `"30s"`, `"5min"`, `"1min 30s"`. Errado: `"5 minutos"`.

O arquivo aceita comentários com `//`, mas **não** vírgula sobrando antes de fechar um grupo. O `!logoutrecarregar` recusa e não muda nada.

```json
{ "corpo": { "tempo": "2min" }, "avisos": { "anuncio": "chat" } }
```

## O que põe em combate

É o alado-pvp quem decide, e o tempo, os alvos e os Pals selvagens se configuram lá:
[a parte `combate`](https://github.com/grolandao/alado-pvp/blob/main/docs/configuracao.md#combate).

| | Entra em combate? |
|---|---|
| Ferir outro jogador, ou o Pal dele, com arma, Pal, montaria ou projétil | os dois |
| Ferir um colega de guilda, ou o Pal dele | não |
| Golpe em que não dá para saber de quem é um dos lados | ninguém |
| Golpe que outro módulo barrou, como o `alado-modos` entre modos diferentes | não |
| Ferir um bicho selvagem, ou ser ferido por ele | só com `combate.selvagens` ligado no alado-pvp |
| Luta em zona de PvP liberado, ou combinada no coliseu | sim, a não ser que `combate.tambem_em` diga outra coisa |
| Ferir uma construção | não |
| Queda, fogo, veneno, fome | não |

Quem cai em combate continua nele enquanto está no chão: sair nessa hora deixa o corpo caído. Sai do combate ao renascer ou ao ser levantado.

Quem volta antes de o combate acabar ainda está nele: se sair de novo, deixa o corpo de novo.

## Os avisos de combate

"Você está em combate" e "O seu combate acabou" são do alado-pvp (`avisos.combate`, `textos.combate` e `textos.combate_acabou` de lá). Este módulo só
acrescenta o que é dele: se sair, o corpo fica. Por isso o jogador vê dois avisos ao entrar em combate, e um não repete o outro. Para ver um só, desligue
`avisos.corpo` aqui, ou o `avisos.combate` de lá.

## Da 1.0.0 para a 2.0.0

O módulo deixou de contar o combate sozinho. Um `config.json` antigo continua abrindo; estas chaves são ignoradas, e o log diz como ficam no alado-pvp:

| Era aqui | Agora, em `AladoPvp/config.json` |
|---|---|
| `tempo_de_combate` | `combate.tempo` |
| `selvagens` | `combate.selvagens` |
| `avisos.entrou` e `avisos.acabou` | `avisos.combate`, um só para os dois |
| `textos.entrou` e `textos.entrou_sem_corpo` | `textos.combate` |
| `textos.acabou` | `textos.combate_acabou` |

Os eventos também mudaram: veja [Eventos, Discord e API](eventos-e-api.md#da-100-para-a-200).

## Se o seu servidor já deixa o corpo de todo mundo

O jogo tem uma opção no `PalWorldSettings.ini`, `bExistPlayerAfterLogout`. Desligada, quem sai some. Ligada, todo mundo que sai deixa o corpo até voltar.

- **Com ela desligada**, que é o normal, o módulo liga a opção na memória do servidor só enquanto alguém está em combate, e desliga em seguida. O
  `PalWorldSettings.ini` não é tocado, nem quando o servidor desliga.
- **Com ela ligada**, o módulo respeita: não mexe na opção e **não tira corpo nenhum**, nem o de quem saiu em combate. Ele só avisa e conta.
  Para usar o prazo do corpo, ponha `bExistPlayerAfterLogout=False` no `.ini`, com o servidor parado.

## Os textos

Escreva só os que quiser trocar. O que está entre `{ }` vira o valor. Um texto vazio (`""`) desliga aquele aviso.

| Texto | Quando | De fábrica |
|---|---|---|
| `corpo` | entrou em combate | Se sair do jogo em combate, o seu corpo fica no mundo por {tempo}. |
| `corpo_sem_prazo` | o mesmo, com a opção do servidor ligada | Se sair do jogo, o seu corpo fica no mundo até você voltar. |
| `anuncio` | para todos, se ligado | {nome} saiu do jogo em combate. O corpo fica por {tempo}. |
| `anuncio_sem_prazo` | o mesmo, com a opção do servidor ligada | {nome} saiu do jogo em combate. O corpo ficou no lugar. |
| `falta` | resposta do `!combate` | Faltam {tempo} para o seu combate acabar. Se sair antes, o corpo fica por {corpo}. |
| `falta_sem_prazo` | com a opção do servidor ligada | Faltam {tempo} para o seu combate acabar. Se sair antes, o corpo fica até você voltar. |
| `falta_sem_corpo` | com `corpo.ativo` desligado | Faltam {tempo} para o seu combate acabar. |
| `livre` | `!combate` fora de combate | Você não está em combate. |
| `desligado` | `!combate` com o módulo desligado, ou com a parte `combate` do alado-pvp desligada | A marca de combate está desligada neste servidor. |
