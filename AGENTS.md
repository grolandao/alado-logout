# AGENTS.md — alado-logout

Machine-oriented context for coding agents. Human docs are in Portuguese. When this file and a source file disagree, the source file
wins: report the mismatch.

## 0. FACTS

```yaml
what: alado-core module (C++ .so) that keeps the body of players who leave during combat
runs_on: {palworld: 1.1.1, alado_ue4ss: 1.0.0, alado_core: 1.0.0, contract: 1}
module_name: logout
requires: pvp                  # alado-pvp >= 1.1.0. Missing: the core leaves this module out. Older: it starts, warns once and does nothing
uses: comandos (optional)
c_service_used: {name: pvp, version: 1, header: AladoLogout/include/alado_pvp.h, needs: [em_combate, parte_ligada, ouvir_combate]}   # copy of the file in alado-pvp
installed_at: Pal/Binaries/Linux/ue4ss/Mods/AladoLogout/   # listed in AladoCore/modulos.json, not in mods.txt
reads: [config.json]           # at start and on !logoutrecarregar
writes: []                     # nothing on disk besides the core's logs and records
uses_unreal_api: true          # only in src/jogo.cpp
game_option: PalOptionSubsystem.OptionWorldSettings.bExistPlayerAfterLogout   # written in memory, only while someone is in combat
actions: [logout.combate, logout.corpos, logout.recarregar, logout.diagnostico, logout.falta (api: false)]
events: [logout.saiu_em_combate, logout.corpo_morreu, logout.corpo_removido, logout.voltou]
core_actions_used: [jogador.ver, mensagem.avisar, mensagem.anunciar, mensagem.janela]
other_actions_used: [comandos.criar]
```

## 1. HARD RULES

1. The option is only turned off if this module turned it on (`ligada_`). If the server owner has it on, never write it and never remove a body.
2. No game pointer leaves `jogo.cpp` or survives between calls. A character is remembered by its instance id; the GameState is kept with its
   object index and checked before use.
3. A body is only a body if the character has `bIsLogoutPlayer` and is controlled by a `PalLogoutPlayerController` with the same uid. Check
   this again right before destroying.
4. Destroy the character first, then its controller. A dead body needs its controller to drop the bag: wait `BOLSA_S`; a downed one, up to `CHAO_S`.
5. `varrer()` (FindAllOf) runs once at start and as a fallback at most once a minute. Never in a loop.
6. Combat is never counted here: no hit hooks, no timers. Ask alado-pvp (`Regras::combate`), which also answers for who has just left. "Entered" and "left"
   combat notices, texts and events belong to alado-pvp; here only what this module adds (the body stays). Anything new about combat goes there.
7. Never keep a player name for long: it changes during the game (`nome_de`).
8. JSON values follow the project standard: Portuguese keys, closed lists, durations as `30s`/`5min`/`1min 30s` only. A wrong value keeps the
   default and the message says how to write it.
9. No punishment, ban or teleport block here.
10. Do not test on a live server. No IPs, passwords, tokens or player uids in the repository. No AI attribution anywhere. Commit/push only
    when asked. Say what was not tested with a connected player.

## 2. MAP

| Path | Contents |
|---|---|
| `AladoLogout/src/jogo.*` | everything that touches the Unreal API: the option, the bodies |
| `AladoLogout/src/regras.*` | the option, body deadlines. Talks to the game only through `jogo.hpp`; facts out by queue |
| `AladoLogout/src/texto.*` | durations, suggestions, lenient JSON |
| `AladoLogout/src/main.cpp` | config (and where the 1.0.0 keys went), the alado-pvp service, actions, commands, events and notices |
| `testes/puro.cpp` | `regras.cpp` with a fake game and clock; every JSON block in the docs; every config key is documented |
| `testes/modulo.cpp` | the built AladoComandos, the alado-pvp sources and this module in a fake core; each `jogo_falso.cpp` replaces its `jogo.cpp` |

## 3. TASKS

| Task | Do |
|---|---|
| Build | `scripts/compilar.sh` (needs `../alado-core`, `../alado-ue4ss` and Docker) |
| Test | `scripts/testar.sh` (also needs `../alado-comandos` and `../alado-pvp`) |
| New config key | `ler_opcoes` in `main.cpp`, `config.json` with the default, `docs/configuracao.md` (the test checks it) |
| New text | `TEXTOS` in `main.cpp`, `config.json`, the table in `docs/configuracao.md` |
| Game update | start a server and read the log: missing names are listed. Then call `logout.diagnostico` and expect `troca_e_devolve: true` |

## 4. PITFALLS

- The game reads the option inside `PawnLeavingGame`, at the very moment of the exit. The core reports the exit up to a second later, when the
  option may already be off again: always look for a body on exit.
- The body is the player's own character. On login the game destroys it by itself and spawns the player from the same data: just forget the deadline.
- A login makes the body vanish before `jogador.entrou` arrives: a missing body is only forgotten after `SUMIU_S`.
- Changing `OptionWorldSettings` in memory does not reach `PalWorldSettings.ini`, not even on shutdown (checked on 1.1.1).
- `IsDead` is already true for a downed character. Ask `IsDying` first.
- alado-pvp keeps the combat of who left until its deadline, so who comes back is still in combat. Only who is online matters for the option.
- `ouvir_combate` calls back inside the hit: switch the option right there, the victim may leave in the same second.
- The `combate` part can be switched on and off live with `!pvprecarregar`: `contam()` is asked every time, never cached.
- The game gives no reason for an exit: a dropped connection and a quit look the same.
- `config.json` is parsed by the core first, which refuses trailing commas.
