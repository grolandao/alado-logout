# Changelog

Formato do [Keep a Changelog](https://keepachangelog.com/pt-BR/1.1.0/); versões no estilo
[SemVer](https://semver.org/lang/pt-BR/).

## [2.0.0] - 2027-01-01

**O `alado-pvp` 1.1.0 agora é obrigatório, com a parte `combate` ligada.** O módulo deixou de contar o combate por conta dele: há um combate só no servidor, e
ele se configura no `AladoPvp/config.json`. O passo a passo está em [Atualizar da 1.0.0](README.md#atualizar-da-100).

### Alterado

- Sem o `alado-pvp`, o módulo fica de fora, com o motivo no log. Com um mais velho que o 1.1.0, ou com a parte `combate` desligada, liga, avisa o que falta
  (no log e no `!logoutrecarregar`) e não deixa corpo de ninguém. Ligou a parte com `!pvprecarregar`, passa a valer na hora.
- Colegas de guilda não entram mais em combate entre si, nem quem bate num alvo de dono desconhecido.
- Quem volta antes de o combate acabar continua em combate.
- O aviso ao entrar em combate diz só o que é deste módulo, que o corpo fica: `avisos.corpo`, `textos.corpo` e `textos.corpo_sem_prazo`.

### Adicionado

- `comandos`, para trocar o nome do `!combate` e do `!logoutrecarregar`, ou não criar.
- `combate` no `logout.diagnostico`: de onde vem o combate agora.

### Removido

- Do `config.json`: `tempo_de_combate` e `selvagens`, que agora são `combate.tempo` e `combate.selvagens` no `alado-pvp`; `avisos.entrou`, `avisos.acabou`,
  `textos.entrou`, `textos.entrou_sem_corpo` e `textos.acabou`, que são `avisos.combate`, `textos.combate` e `textos.combate_acabou` de lá. Um arquivo antigo
  continua abrindo: as chaves são ignoradas, e o log mostra como escrever no `alado-pvp`.
- Os eventos `logout.entrou_em_combate` e `logout.acabou`: use `pvp.combate_comecou` e `pvp.combate_acabou`.

## [1.0.0] - 2026-12-30

Primeira versão, para o **Palworld 1.1.1** com o `alado-ue4ss` e o `alado-core` 1.0.0. O `alado-comandos` é opcional.

- Marca de combate para quem fere ou é ferido por outro jogador, com arma, Pal, montaria ou projétil. Contra bicho selvagem, opcional. Golpe barrado por outro
  módulo não conta.
- Quem sai em combate deixa o corpo por um tempo; quem sai fora de combate some na hora.
- A opção `bExistPlayerAfterLogout` do jogo é ligada só na memória e só enquanto há combate. Se o servidor já a usa ligada, o módulo não mexe nela nem nos corpos.
- Corpos que sobraram de antes são tirados na partida.
- Avisos ao entrar e sair do combate, e anúncio opcional de quem saiu em combate. Todos os textos são editáveis.
- `!combate` e `!logoutrecarregar`; eventos `logout.*` com texto pronto; ações para listar quem está em combate e os corpos.
