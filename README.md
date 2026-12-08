# CardsNX Lite

A fork of CardsNX with the same look that uses much less memory:

- No Discord, no YouTube Music and its background module, no companion app. The HOME menu never takes more
  than 192 MiB of memory (CardsNX can take up to 416 MiB).
- **Game mode:** when HOME opens over a game or port, it turns off what isn't needed: the frosted glass,
  the moving background, the music, the network and videos, and it keeps only 32 MiB for pictures.
  It also draws a plain background instead of the game's art, loads only the covers on screen, draws at 720p
  even when docked, skips the opening and launch animations and stops looking for new software.
  All of it comes back when HOME opens with nothing running behind it.
- No News, no Achievements and no screen reader (espeak-ng). The theme shop stays.

The changes are behind `CARDSNX_LITE` (set in `xmake.lua`).

---

# CardsNX

A new HOME menu for modded Switch consoles: your games as big box-art cards, with Discord, the Album, music,
News and a companion app on your phone one button away. It's free and open source (GPL-3.0).

Website: **[cardsnx.pages.dev](https://cardsnx.pages.dev)**

![CardsNX on a Switch OLED](screenshots/cardsnx.jpg)

> CardsNX grew out of **HomeNX**, which has been discontinued. HomeNX's last version and its Wii U-style look
> are in [ad3333m/HomeNX-Legacy](https://github.com/ad3333m/HomeNX-Legacy).

## Downloads

Everything is in the [latest release](https://github.com/ad3333m/CardsNX/releases/tag/latest).

| File | What it is |
|---|---|
| `HomeNX-full.zip` | Replaces the HOME menu with CardsNX. This is the one to install. Needs Atmosphère. (The name stays so older consoles keep updating.) |
| `CardsNX.nro` | CardsNX as a normal app, opened from Sphaira or hbmenu. It changes nothing. |
| `NXToggle.nro` | Turns CardsNX off and on, picks its style and layout, and installs updates. The zip installs it for you. |

## Installing

1. You need a Switch running Atmosphère.
2. Extract `HomeNX-full.zip` to the root of the SD card. It adds the `atmosphere/` and `switch/` folders.
3. Restart the console. CardsNX is now your HOME menu.
4. Open **NXToggle** from your homebrew menu to turn CardsNX off and on, pick its style and layout, or check for
   updates (it downloads and installs them on the console). If CardsNX isn't on the SD card, NXToggle installs it.

```
sdmc:/
├── atmosphere/contents/
│   └── 0100000000001000/   CardsNX as HOME
├── switch/
│   ├── SwitchU/            its files
│   ├── NXToggle/           on/off, look, updates
│   └── CardsNX/            CardsNX as an app
└── hbmenu.nro              the Loader (your old one is kept as hbmenu.nro.homenx-original)
```

**If the console stops at a black screen**, put the SD card in a computer and delete
`atmosphere/contents/0100000000001000`. The normal HOME menu comes back.

## What's in it

- Your games are big box-art cards, with play time. The pages are Games, Homebrew, Nintendo and Media, plus
  pages of your own. Either stick moves through them.
- **Styles and layouts** (Settings > Look, or NXToggle): Default (frosted glass), Material 3 (a rail, round
  shapes and the chosen game's colours), Soft (one dark surface, raised and pressed in) and Snow (black and white).
  The layout is a row, or **Halo** with the chosen game big in the middle.
- Cartridge badges are separate from the running-game indicator, including multi-game cards.
  See [game-card detection and validation](docs/cards-game-card.md).
- Art comes from SteamGridDB (add your own API key in Settings > Pictures) and GameTDB. Every game's pictures
  download on their own and stay on the SD card, so the cards don't wait on the internet.
- **+** on a card lets you:
  - pick its card picture, background picture or title picture (**Y** searches SteamGridDB)
  - rename it, move it to another page, put it on the panel button, or delete it
- **X** asks whether to close the software that's open. **R** opens Quick Settings: music, volumes,
  brightness, Airplane mode, Wi-Fi, Bluetooth and power.
- The **Album** shows your screenshots and plays your videos, on the SD card or in the console's memory.
- **Discord** is in HOME, and your status shows what you're playing. Sign in with a QR code or a token. Discord may
  flag accounts that use third-party clients, so using it is at your own risk.
- **Companion app** on your phone: what's playing, the battery, today's play time, start a game, and new
  screenshots come to it by themselves.
- **Achievements** with medals and points that build your level.
- **News**, your **profile** with friend codes, **Nextendo** players online, and **Reboot to Hekate** in the
  power menu.
- **Bug reports** from Settings send your logs straight to the developer.
- **The lock screen** shows when the console starts or wakes, with a picture and an optional password
  (4 to 8 D-pad presses; forgot it? delete `config/HomeNX/lock_password` from the SD card).
- **1080p when docked** is a setting. Every controller works, not only player 1.
- Settings:
  - **Home**: Ask who's playing, the panel button, pages, Look for new software
  - **Look**: style, layout, one background picture for everything, the launch animation, TV resolution
  - **Lock screen**, **Sound** (HOME music or YouTube Music), **Console**, **Pictures**

## YouTube Music and the music player

- **YouTube Music** is built in: **Settings > Sound > Browse YouTube Music** to browse or search. Select a song to
  play it while HOME is open, add it to the queue, or save it to Downloads. The player shows the queue beside the
  controls and spins the current cover on the record label.
- **Downloads** lists music downloaded through CardsNX or Switube. Start a downloaded track before launching a game
  to keep it playing in the background.
- **Play SD video** in the music browser plays an MP4, MKV or WebM from `/videos` (up to 1080p).
- During a game, open Tesla or Ultrahand and select **HomeNX Music**. If YouTube Music is not enabled, choose
  **Enable YouTube Music & reboot** in the music submenu. HomeNX saves the boot flag and requests a reboot; after
  restarting, the overlay and HOME player share the same queue and volume.
- In HOME, **Play** and **Add to queue** start the daemon's background media service on demand. Streaming
  continues after closing the browser and while a game is running.
- **Playlists**: in the music browser, **Save current queue as playlist**; open it from HOME or the overlay.
- The YouTube Music client and background audio engine adapt source from
  [Switube by dl3g0](https://github.com/dl3g0/Switube).

On the Homebrew page, **+** on an installed NRO > **Open in applet mode**.

## Building

You need [devkitPro](https://devkitpro.org/wiki/Getting_Started) devkitA64 (CI uses the `devkitpro/devkita64`
image), [xmake](https://xmake.io) and Python 3.

```bash
git clone --recursive https://github.com/ad3333m/CardsNX
cd CardsNX
```

The apps (CardsNX.nro, NXToggle.nro and the rest):

```bash
xmake f -p cross -m release -a aarch64 --toolchain=devkita64 --homebrew=y
xmake
```

The HOME menu replacement. The Loader is built into the menu, so build and embed it first:

```bash
xmake f -p cross -m release -a aarch64 --toolchain=devkita64
xmake build HomeNX-Loader
python3 tools/embed_loader.py build/cross/aarch64/release/HomeNX-Loader.nro projects/menu/src/generated/loader_nro.inc
xmake
```

The output goes to `build/cross/aarch64/release/`.
[`.github/workflows/switch.yml`](.github/workflows/switch.yml) does the rest: it bundles Sphaira, builds CardsNX's
GameTDB index and packs the SD card layout into the zip.

## Credits and legal
- Special credit to LemoNX creator for giving main inspiration of design [Corando98]
- [Cyan](https://github.com/cyanctl) for the lock screen, Discord token sign-in, the music player and the RAM fixes.
- The code CardsNX builds on (it started from [SwitchU](https://github.com/PoloNX/SwitchU) by PoloNX), the apps it
  includes and their licenses: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
- [Terms of use](TERMS.md) and [privacy](PRIVACY.md), also at
  [cardsnx.pages.dev/legal](https://cardsnx.pages.dev/legal/).

## License

GPL-3.0: see [LICENSE](LICENSE). CardsNX is not affiliated with Nintendo. No games are provided.
