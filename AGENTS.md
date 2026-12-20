# Kraken: notes for agents

Kraken is a PlayStation 3 emulator for Windows, maintained independently. The initial source came
from [RPCS3](https://github.com/RPCS3/rpcs3) at the import commit `291ceaf049`, without RPCS3's
history. Preserve RPCS3's copyright notices and the GPL-2.0-only licence, and mark the files Kraken
changes with a dated notice ("Modified by Kraken contributors, <date>"); third-party libraries in
`3rdparty` keep their own notices.

- **Names:** player-visible names are Kraken's. Code keeps RPCS3's structure under Kraken's names
  (`kraken/`, `krakenqt/`, `kraken.sln`). Names that are part of a data format or that outside
  files match keep RPCS3's spelling: `RPCS3SAV` (savestates), `RPCS3_BLIST` (saves),
  `RPCS3_HLE_LIBRARY` (patch files), the scheduler names and the two `RPCS3` keys in `config.yml`,
  `rpcs3_*.qm` (translations), the Vulkan application name, and RPCS3's host names.
- **Clean-room rules:** no vendor BIOS, firmware or system software in the repository; no
  disassembly of game code and no printing of bytes from a game's executable sections; no
  copy-protection bypass; no leaked or confidential material, Sony's SDK included (RPCS3's
  `bin/test` programs were built with it and were left out). Sony's secret keys stay out of the
  code as empty placeholders: players supply their own in `keys.txt`
  (`kraken/Crypto/player_keys.h`), and key values are never logged. Public keys (the VSH curve and
  public key) may stay. Behaviour is written from public documentation and from observing the
  emulator.
- **Universal fixes only:** fixes must be correct console behaviour for every title, never
  per-game workarounds.
- **Services off by default:** nothing connects to the internet until the player asks. RPCS3's
  updater is compiled out, Discord presence is off, and RPCN, patches, the compatibility list and
  translations download only on request.
- **Releases:** every push to `main` publishes a Windows release (`.github/workflows/release.yml`);
  fetch and rebase before pushing, never force-push.
- **Arcadia:** Kraken is the PlayStation 3 emulator in [Arcadia](https://github.com/Rabiehw1/Arcadia).
  It takes `-config_path` and `-logs_path`, writes `kraken.log`, `kraken.prev.log` and
  `last-session.json` (`kraken/arcadia_session.cpp`), and its game menu follows Arcadia's
  `docs/game-menu-and-settings.md`.
