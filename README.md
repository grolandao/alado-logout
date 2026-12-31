# alado-logout

**Sair do jogo no meio da luta não salva mais ninguém.** No servidor dedicado de Palworld no **Linux**, quem sai em combate deixa o corpo no mundo por um
tempo: ele pode ser morto e solta o que o seu servidor manda soltar. Quem sai fora de combate some na hora, como sempre.

> **English:** Anti combat-logging for the **Palworld dedicated server (Linux)**, a module for [alado-core](https://github.com/grolandao/alado-core). Players
> who hurt, or are hurt by, another player are in combat for a configurable time; leaving during it keeps their body in the world until a deadline. It uses the
> game's own `bExistPlayerAfterLogout` option, switched on in memory only while someone is in combat, and never touches your settings file. Coding agents can
> start at [`AGENTS.md`](AGENTS.md).

**Conteúdo:** [O que ele faz](#o-que-ele-faz) · [Comandos](#comandos) · [Instalar](#instalar) · [Configurar](#configurar) ·
[Queda de conexão](#queda-de-conexão) · [Discord, site e bots](#discord-site-e-bots) · [Como funciona](#como-funciona) · [Compilar](#compilar) ·
[O que foi testado](#o-que-foi-testado) · [Licença](#licença)

## O que ele faz

- **Marca o combate** de quem fere ou é ferido por outro jogador: arma, Pal, montaria ou projétil. De fábrica dura 60 segundos, e cada golpe recomeça a
  contagem. Contra bicho selvagem também, se você ligar.
- **Deixa o corpo** de quem sai em combate, por 60 segundos de fábrica. Quem volta antes reassume o personagem no mesmo lugar.
- **Avisa** quem entra em combate e quem sai dele. Se você quiser, conta a todos que alguém fugiu. Todos os textos são seus.
- **Limpa o que sobra:** corpo que ficou de uma queda ou de um reinício não fica para sempre.
- **Convive com o alado-modos:** golpe que o modo barrou não põe ninguém em combate.

Ele não pune, não bane e não bloqueia teleporte.

## Comandos

| Comando | Quem | O que faz |
|---|---|---|
| `!combate` | todos | diz se você está em combate e quanto falta |
| `!logoutrecarregar` | admin | lê o `config.json` de novo, sem reiniciar |

## Instalar

Precisa do **Palworld 1.1.1** com [alado-ue4ss](https://github.com/grolandao/alado-ue4ss) e [alado-core](https://github.com/grolandao/alado-core) 1.0.0. O
[alado-comandos](https://github.com/grolandao/alado-comandos) é opcional: sem ele, não há comandos no chat, e o resto funciona.

1. Baixe o `AladoLogout-1.0.0.zip` da [página de Releases](https://github.com/grolandao/alado-logout/releases) e extraia.
2. Com o servidor **parado**, copie a pasta `AladoLogout` para `Pal/Binaries/Linux/ue4ss/Mods/`, ao lado da `AladoCore`.
3. Ponha o nome na lista do `AladoCore/modulos.json`, junto dos que você já tem:
   ```json
   { "pasta": "..", "modulos": ["AladoComandos", "AladoLogout"] }
   ```
4. Ligue o servidor. O `UE4SS.log` mostra `[alado] logout: combate de 1min; quem sai em combate deixa o corpo por 1min`.

Para atualizar, copie só o `modulo.so`: o `config.json` é seu.

## Configurar

O principal do `config.json`:

```json
{
  "tempo_de_combate": "60s",
  "selvagens": false,
  "corpo": { "ativo": true, "tempo": "60s" },
  "avisos": { "entrou": true, "acabou": true, "anuncio": "nao" }
}
```

Mudou, `!logoutrecarregar`. Se algo estiver errado, a janela diz a chave e como escrever. Todas as chaves, os textos e o que põe em combate estão em
**[docs/configuracao.md](docs/configuracao.md)**.

**Seu servidor já usa `bExistPlayerAfterLogout=True`?** Então todo mundo já deixa o corpo até voltar, e o módulo respeita: não muda a opção nem tira corpo.
[Detalhes](docs/configuracao.md#se-o-seu-servidor-já-deixa-o-corpo-de-todo-mundo).

## Queda de conexão

**Cair e sair de propósito são tratados igual.** O jogo avisa que a pessoa saiu, mas não diz por quê. E puxar o cabo ou fechar o jogo à força parece uma queda:
perdoar a queda seria dar a saída a quem foge.

Quando a conexão cai, o servidor demora a perceber. Até lá o personagem continua no mundo, parado, e pode ser ferido. O tempo de combate corre nessa espera: se
ele acabar antes de o servidor desistir da conexão, o corpo some junto com a saída. A pessoa já ficou parada no lugar por esse tempo.

## Discord, site e bots

Com o [alado-avisos](https://github.com/grolandao/alado-avisos), copie o arquivo de [`exemplos/avisos`](exemplos/avisos) e cole a url do seu webhook. Os
eventos e as ações para a API estão em **[docs/eventos-e-api.md](docs/eventos-e-api.md)**.

## Como funciona

- **O corpo é do próprio jogo.** O Palworld já sabe deixar o personagem de quem sai: é a opção `bExistPlayerAfterLogout`, que ele consulta no instante da saída.
  O módulo a liga na memória quando o primeiro golpe acerta e a desliga quando ninguém mais está em combate. O `PalWorldSettings.ini` não muda.
- **Quem sai fora de combate** enquanto outros lutam também deixaria o corpo: o módulo o tira em até uns 2 segundos.
- **No fim do prazo** o corpo sai. Se ele estiver caído, sem vida, o módulo espera ele morrer, no máximo 3 minutos; morto, espera 10 segundos para o jogo soltar
  o que ele solta.
- **Quem volta antes:** o próprio jogo leva o corpo velho e devolve o personagem com os mesmos dados. O módulo só esquece o prazo.
- **Quem sai já morto** não deixa corpo: o jogo não tem o que deixar.
- **Reinício:** o combate é esquecido. Os corpos que sobrarem são procurados uma vez, quando o servidor liga.
- Nomes e posições são perguntados ao jogo quando o servidor liga. Se uma atualização do Palworld mudar algo, o log diz o que faltou, e o módulo não faz nada.

## Compilar

Precisa de Docker e dos quatro repositórios lado a lado:

```bash
git clone https://github.com/grolandao/alado-ue4ss
git clone https://github.com/grolandao/alado-core
git clone https://github.com/grolandao/alado-comandos
git clone https://github.com/grolandao/alado-logout
cd alado-logout
scripts/compilar.sh                                                 # saida/AladoLogout/
scripts/testar.sh                                                   # os testes que não precisam do jogo
scripts/instalar.sh /caminho/do/PalServer saida/AladoLogout         # com o servidor parado
```

## O que foi testado

| | |
|---|---|
| O combate, a opção do jogo, o prazo, a morte e a volta do corpo, as sobras de um reinício, a leitura do `config.json` | testes automáticos (`scripts/testar.sh`), com um jogo simulado |
| O módulo com o alado-comandos, os dois compilados: comandos, avisos, eventos, golpe barrado por outro módulo, recarregar, reinício | testes automáticos |
| Ligar, achar no jogo todas as funções e campos que usa, ligar e devolver a opção, procurar corpos, recarregar, as ações | num servidor Palworld 1.1.1 real, sem jogador |
| Desligar o servidor com a opção ligada: o `PalWorldSettings.ini` fica igual | no mesmo servidor, pelo comando de desligar e por sinal |
| Junto do alado-modos, nas duas ordens da lista | no mesmo servidor, sem jogador |
| O jogo consulta a opção na hora da saída, marca o corpo e o leva quando a pessoa volta | conferido no código do jogo 1.1.1, **não visto acontecer** |
| Golpes de verdade, o corpo no mundo, matar o corpo, o que ele solta, voltar a tempo, queda de conexão | **ainda não testados** com jogadores |

## Licença

[MIT](LICENSE). Bibliotecas de terceiros em [CREDITOS.md](CREDITOS.md).

Projeto independente, sem relação com a Pocketpair, a Epic Games ou a Valve. Palworld é marca da Pocketpair, Inc.
