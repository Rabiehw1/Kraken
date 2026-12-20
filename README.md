<!-- Modified by Kraken contributors on 2026-12-20 for Arcadia. -->
<p align="center">
    <img height="192px" src="kraken/kraken.svg" />
</p>

<h1 align="center">Kraken - PlayStation 3 Emulator</h1>

Kraken is a PlayStation 3 emulator for Windows and the PlayStation 3 emulator of
[Arcadia](https://github.com/Rabiehw1/Arcadia). It started from a clean copy of
[RPCS3](https://github.com/RPCS3/rpcs3) at commit `291ceaf049` (20 December 2026), without
RPCS3's history, and is maintained independently from there. Almost all of its code is the
work of the RPCS3 team and contributors. Please report problems with Kraken
[here](https://github.com/Rabiehw1/Kraken/issues), not to the RPCS3 team.

The name follows the console's Cell processor: one main core reaching out with many arms (the
SPEs) at once.

## Download

Every push to `main` builds a release: [Latest](https://github.com/Rabiehw1/Kraken/releases/latest)
◦ [All](https://github.com/Rabiehw1/Kraken/releases). Unzip `kraken-<version>-windows-x86_64.zip`
anywhere and run `kraken.exe`. Arcadia installs and updates Kraken by itself.

Needs 64-bit Windows 10 or 11, a graphics card with Vulkan and a recent CPU (RPCS3's
[quickstart guide](https://rpcs3.net/quickstart) lists the requirements).

## Firmware, keys and games

Kraken contains no Sony firmware, system software or keys. It needs all three from the player:

- **Firmware:** download the PlayStation 3 system software from
  [Sony](https://www.playstation.com/en-us/support/hardware/ps3/system-software/) and install it
  with *File → Install Firmware*.
- **Keys:** installing the firmware, starting it, installing `.pkg` files and running encrypted
  games all need Sony's keys. Put your own in `keys.txt`, in Kraken's data folder or next to
  `kraken.exe`:

  ```
  # Comments start with '#' or ';'. Names are case-insensitive.
  pkg_aes_key = <32 hex digits>
  self = app 0x0 0x0 0x0004 0x11 <erk: 64 hex> <riv: 32 hex> <pub: 80 hex> <priv: 42 hex>
  ```

  Named keys: `pup_key`, `scepkg_erk`, `scepkg_riv`, `pkg_aes_key`, `pkg_aes_key2`,
  `pkg_aes_key_idu`, `np_klic_free`, `np_klic_key`, `np_omac_key_2`, `np_omac_key_3`,
  `np_rif_key`, `np_idps`, `rap_key`, `rap_pbox`, `rap_e1`, `rap_e2`, `sdat_key`, `edat_key_0`,
  `edat_hash_0`, `edat_key_1`, `edat_hash_1`, `edat_iv`, and the PSP/PS1/Vita and `sc_*` keys in
  [`kraken/Crypto/key_vault.h`](kraken/Crypto/key_vault.h). A `self` line is one SELF key set:
  type (`lv0`, `lv1`, `lv2`, `app`, `iso`, `ldr`, `unk7` or `npdrm`), first and last firmware
  version, revision, curve, then the four keys. When a key is missing, the log names it and the
  file Kraken read; key values are never written to the log.
- **Games:** dump your own discs and digital games ([how](https://rpcs3.net/quickstart)). Kraken
  runs disc folders (`PS3_GAME`, started from `PS3_DISC.SFB`), `.iso` disc images and installed
  digital games. Already-decrypted executables need no game keys.

## Running

- `kraken.exe <game>` starts a game (a disc folder, `PS3_DISC.SFB`, `.iso` or `EBOOT.BIN`);
  without one, the game list opens. `--no-gui` starts the game without the game list window, and
  `--fullscreen` in full screen.
- Settings, firmware, saves, caches, logs and `keys.txt` are kept next to the executable.
  `-config_path <folder>` keeps them elsewhere, and `-logs_path <folder>` puts the logs in their own
  folder; Arcadia passes both. The `KRAKEN_CONFIG_DIR` environment variable still works.
- The log is `kraken.log`; the previous run's log is kept as `kraken.prev.log`. `last-session.json`
  next to them says how the last run ended (running, exited or failed, with the reason).
- `--testconfig` checks an existing `config/config.yml` with the normal profile, logs and session
  reporting, then exits without starting a game. It prints `Fullscreen` or `Windowed` and the
  paths used for controller mappings and offline databases. Copies in the profile take
  priority over packaged data. Downloads stay in the profile.
- `--version` prints `Kraken <version>` and exits.
- `--list-settings` prints every setting of `config.yml` as JSON (the catalogue Arcadia reads) and
  exits.

## Windows game opening

Arcadia plays four seconds of Power On followed by the five-second Kraken opening
in the game window. A direct interactive command-line game launch plays only the
Kraken opening. Opening settings or starting without a game skips both videos.

Release the launch button, then press **Start**, **A** or **Escape** to skip.
The game can initialize during playback. It receives control after the sound
stops and the buttons are released. The emulator writes timing events to
`startup.log` in the logs folder.

The Windows package includes `data/arcadia-startup-v1` and `data/kraken.mp4`.
With the console clip missing, Arcadia's Power On plays on its own. If the
delegated movie is missing or decoding fails, startup continues without it.

## Game menu

Press **Guide** (the PS button) or **Escape** to pause the game and open the game menu, Arcadia's
card shared by every emulator in the family. B, Guide and Escape go back one level.

- **Resume game**, **Screenshot** and **Restart game** do what they say.
- **Save state** saves the game as it is now and continues from that point (RPCS3's save states
  reload the game from the state they write). **Load state** lists the game's states, newest
  first. Kraken keeps four by default, with a limit of 1 to 64. Suspend mode closes the game
  when saving and disables in-game loading.
- **Settings** and **Controllers** open RPCS3's in-game settings pages (Audio, Video, Input,
  Advanced, Overlays, Performance overlay, Debug), which hold the settings that can change while
  a game runs. Changes are written to `config.yml` as you leave them. Every other setting is in
  Arcadia's Settings, or Kraken's own settings window. LB and RB change tabs. Guide and Escape
  are reserved for the menu and cancel input capture. Changes go to the global profile unless a
  per-game profile is active. A read-only override keeps changes for the current session only.
- **Manage saves** lists the game's saved games and states. Press A twice to delete a selection.
  The menu checks the saved game's metadata and skips linked or nested directories.
- **Change disc** is greyed out: PlayStation 3 games never ask for another disc.
- **Return to library** closes Kraken (Arcadia waits for that); outside Arcadia it reads
  **Quit Kraken**.

## Online

Nothing connects to the internet unless you ask. RPCS3's updater is removed (Kraken updates come
from its releases, and Arcadia installs them). Discord Rich Presence is off by default. RPCN, the
compatibility list, game patches and translations download only when you choose to, from RPCS3's
servers, and are subject to their rules.

## Building

Visual Studio 2026 with the C++ workload, Qt 6.12 (MSVC 2022 build), the Vulkan SDK and RPCS3's
prebuilt LLVM. The release workflow ([`.github/workflows/release.yml`](.github/workflows/release.yml))
shows every step; in short:

```
git submodule update --init --depth=1
.ci/setup-windows.sh          (downloads Qt, LLVM, the Vulkan SDK and ccache)
msbuild kraken.sln /p:Configuration=Release /p:Platform=x64
```

The executable is `bin\kraken.exe`. [BUILDING.md](BUILDING.md) (RPCS3's build guide) covers the
same steps in more detail.

## Licence and credits

GPL-2.0-only, see [LICENSE](LICENSE). Kraken is RPCS3 with changes: RPCS3 was started in 2011 by
DH and Hykem, and is developed by the RPCS3 team and contributors, whose copyright notices are kept
in the source. Files Kraken changes say so with a dated notice. Third-party libraries in `3rdparty`
keep their own licences. The game menu uses Roboto Condensed (Apache 2.0) and icons drawn from Font
Awesome Free 6 (CC BY 4.0); their licences are in `bin/data/fonts`. If you would like to support the people who wrote this emulator, support
[RPCS3](https://rpcs3.net/patreon).
