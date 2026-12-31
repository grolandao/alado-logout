# Changelog

Formato do [Keep a Changelog](https://keepachangelog.com/pt-BR/1.1.0/); versões no estilo
[SemVer](https://semver.org/lang/pt-BR/).

## [1.0.0] - 2026-12-30

Primeira versão, para o **Palworld 1.1.1** com o `alado-ue4ss` e o `alado-core` 1.0.0. O `alado-comandos` é opcional.

- Marca de combate para quem fere ou é ferido por outro jogador, com arma, Pal, montaria ou projétil. Contra bicho selvagem, opcional. Golpe barrado por outro
  módulo não conta.
- Quem sai em combate deixa o corpo por um tempo; quem sai fora de combate some na hora.
- A opção `bExistPlayerAfterLogout` do jogo é ligada só na memória e só enquanto há combate. Se o servidor já a usa ligada, o módulo não mexe nela nem nos corpos.
- Corpos que sobraram de antes são tirados na partida.
- Avisos ao entrar e sair do combate, e anúncio opcional de quem saiu em combate. Todos os textos são editáveis.
- `!combate` e `!logoutrecarregar`; eventos `logout.*` com texto pronto; ações para listar quem está em combate e os corpos.
