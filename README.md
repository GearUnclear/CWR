# Uslu dur! — Guerrilla Mode

Engine and gameplay source lives in [`arma_CWR`](arma_CWR). To develop or play
on another machine, clone this repository and supply the game data: the official
**Arma: Cold War Assault Remaster** (Classic 1.99 still works but is being
retired). The **LoBo** mod folder is optional and adds its islands and factions.

Follow [the fresh-install guide](arma_CWR/guerrilla-mode/FRESH-INSTALL.md) to
build the engine, install its runtime resources and launch. From `arma_CWR`,
after building `PoseidonGame`:

```powershell
pwsh -File ./setup-guerrilla.ps1 -GameDir 'C:/Games/CWA Remastered'
pwsh -File ./play-guerrilla.ps1 -GameDir 'C:/Games/CWA Remastered' -GameExe './dist/x64-win-rwdi/PoseidonGame.exe'
```

To play with LoBo, build `PoseidonTools` too and add
`-LoBoDir 'C:/Games/@LoBo' -Tools './dist/x64-win-rwdi/PoseidonTools.exe'` to
setup and `-LoBoDir 'C:/Games/@LoBo'` to play.

Use your actual paths. Setup installs the previously local-only compatibility
and menu files, the licensed UI/font resources, missions and factions, and
repairs LoBo when you pass it. Game PBOs remain external; the repo supplies the
reproducible setup.

See the [engine README](arma_CWR/README.md), [licenses and notices](arma_CWR/THIRD_PARTY_NOTICES.md),
[Guerrilla documentation](arma_CWR/guerrilla-mode/README.md), and
[internal roadmap](roadmap/README.md).
