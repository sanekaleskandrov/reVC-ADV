# reVC-ADV · Vice City on M5Stack Cardputer ADV

**ESP32-S3 · 240 × 135 · No PSRAM · FAT32 microSD**

VC3D is a handheld adaptation of Vice City that runs from RAM through
[BinDeck](https://github.com/sanekaleskandrov/BinDeck). A software renderer
draws the city, animated characters and vehicles in 3D. The game streams
geometry, animation and audio from the card while you play.

**[Standalone VC3D project](https://github.com/sanekaleskandrov/Vice-City-Cardputer-ADV)** ·
[Source release](https://github.com/sanekaleskandrov/reVC-ADV/releases/latest) ·
[Cardputer source](Cardputer/) ·
[Установка и управление на русском](Cardputer/reVC-ADV/ram/VC3D.md) ·
[Cheat codes](Cardputer/reVC-ADV/CODES.md)

| Driving through Washington Beach | On foot with the camera rotated |
|:---:|:---:|
| ![Driving an Admiral along the beachfront](Cardputer/screens/04-drive.png) | ![Side view of the player beside a parked car](Cardputer/screens/07-orbit.png) |
| **Police car and traffic** | **PCJ-600 motorcycle** |
| ![Police car approaching traffic at an intersection](Cardputer/screens/10-siren.png) | ![Rider on a PCJ-600 after entering BIKE1](Cardputer/screens/12-bike.png) |

These are framebuffer captures from a **real Cardputer ADV**, enlarged 3×.
The FPS counter shows the rate at the moment each frame was captured.
[All 15 device screenshots](https://github.com/sanekaleskandrov/Vice-City-Cardputer-ADV/blob/main/GALLERY.md)

## DeckDuo firmware · VC3D on Cardputer ADV

These are **desktop renders of the new DeckDuo firmware**, at 3× the native
240 × 135 resolution. Open **4 Store** to install the game and **1 Games**
to launch it in BinDeck.

| DeckDuo home screen | GTA Vice City in the store |
|:---:|:---:|
| ![New DeckDuo home with Wi-Fi, Store and Remote Play](Cardputer/screens/deckduo/deckduo.png) | ![VC3D game details, data size and gallery](Cardputer/screens/deckduo/vice.png) |
| **Installation complete** | **BinDeck library** |
| ![Installed on microSD](Cardputer/screens/deckduo/installed.png) | ![GTA Vice City in the RAM games list](Cardputer/screens/deckduo/deck-library.png) |

<details>
<summary>More firmware screenshots: setup, Wi-Fi, game downloads and Remote Play</summary>

| First run | Network clock |
|---|---|
| ![Language selection](Cardputer/screens/deckduo/language.png) | ![Time zone](Cardputer/screens/deckduo/clock.png) |
| **Wi-Fi** | **DeckData connection** |
| ![Saved network and offline mode](Cardputer/screens/deckduo/wifi.png) | ![Example pairing code](Cardputer/screens/deckduo/pair.png) |
| **Game Store** | **Downloading game data** |
| ![Game catalogue](Cardputer/screens/deckduo/store.png) | ![Example transfer for BRM](Cardputer/screens/deckduo/downloading.png) |
| **Remote Play tab** | **Connect to Windows** |
| ![Remote Play selected](Cardputer/screens/deckduo/remote-home.png) | ![Enter a PC session code](Cardputer/screens/deckduo/remote.png) |

</details>

<details>
<summary>Russian menus, game details and Geometry Dash Online</summary>

| Manual clock | Russian home screen |
|---|---|
| ![Set the time offline](Cardputer/screens/deckduo/manual.png) | ![DeckDuo in Russian](Cardputer/screens/deckduo/home-ru.png) |
| **Russian store** | **Remote Play in Russian** |
| ![Store navigation](Cardputer/screens/deckduo/store-ru.png) | ![Video mode and pairing](Cardputer/screens/deckduo/remote-ru.png) |
| **Signal Grid** | **Buckshot Roulette 3D** |
| ![Puzzle installation](Cardputer/screens/deckduo/install.png) | ![BRM details](Cardputer/screens/deckduo/roulette.png) |
| **GTA San Andreas** | **San Andreas in Russian** |
| ![SA-STATE details](Cardputer/screens/deckduo/san-andreas.png) | ![Russian installation screen](Cardputer/screens/deckduo/sa-ru.png) |
| **Full-screen store preview** | **Geometry Dash settings** |
| ![San Andreas preview](Cardputer/screens/deckduo/gallery.png) | ![Game settings](Cardputer/screens/deckduo/gd-gd-ru.png) |
| **Quick searches** | **Level name** |
| ![Geometry Dash filters](Cardputer/screens/deckduo/gd-search-ru.png) | ![Name search](Cardputer/screens/deckduo/gd-name.png) |
| **Search results** | **Saved level** |
| ![Level results](Cardputer/screens/deckduo/gd-results.png) | ![Level details](Cardputer/screens/deckduo/gd-added.png) |
| **Playing a downloaded level** | **News** |
| ![In-game view](Cardputer/screens/deckduo/gd-newplay.png) | ![News reader](Cardputer/screens/deckduo/gd-news.png) |

</details>

[All 28 firmware screenshots](https://sanekaleskandrov.github.io/screenshots/) ·
[Галерея на русском](https://sanekaleskandrov.github.io/ru/screenshots/) ·
[VC3D hardware tests](https://sanekaleskandrov.github.io/vice-city/)

## What runs on the handheld

- **Street life:** 132 pedestrian models, animated poses, crossing decisions,
  reactions to nearby cars and police pursuit.
- **Driving:** up to 11 vehicle slots, including motorcycles, taxis, trucks
  and buses. Steering, braking and grip respond to speed and road surface.
- **Audio:** separate mixer channels for the engine, siren, tyres or horn,
  and short effects such as footsteps.
- **Campaign:** [adapted missions and activities](Cardputer/reVC-ADV/CAMPAIGN.md).
  Geometry, collisions, routes and mission scripts are simplified for the ESP32-S3.

## Play on a prepared card

The [DeckDuo store](https://github.com/sanekaleskandrov/Cardputer-Ports/tree/main/store)
can install VC3D and its data together from your two local ZIPs. The RAM build
reads the launcher language at startup and keeps existing saves.

The GitHub release contains **source code and conversion tools**. For a first
installation, prepare the data from your own PC copy of Vice City using the
[port notes](Cardputer/README.md). The three files below are an **update**
for an existing `Games/VC` installation, not the complete game.

```text
Firmware/
  VC3D.bin            RAM application
Games/VC/
  ped3d.bin           Animated pedestrian models
  fx3d.bin            Sound effects
  …                   Existing game data and saves
```

1. Copy the update files to the paths above. Keep your saves and the older
   `Firmware/VC-RAM.bin` if you want to switch back.
2. Safely eject the card and exit USB mass storage.
3. Open **DeckDuo → 1 → BinDeck → VC3D.bin (RAM)**. Press **Enter** twice.
   The launcher loads the game into SRAM without flashing it.

## Controls

| Keys | Action |
|---|---|
| `W` / `S`, `A` / `D` | Move, accelerate, brake and steer |
| Double-tap and hold `W` | Run |
| `Space` | Run on foot, use the handbrake in a car, skip dialogue |
| `F` | Enter or leave a vehicle |
| `V`, `[` / `]` | Switch camera, look left or right |
| `H` | Sound the horn or toggle the police siren |
| `P` / `R` | Save / retry the stage |
| `\` | Open the cheat input line |

Try `\` → `BIKE1` → `Enter` for a PCJ-600, or `CAR11` for a police car.
You can also type named codes such as `ASPIRINE` directly during play.

## Performance and testing

| Cardputer ADV diagnostic build · ESP32-S3 at 240 MHz | Observed |
|---|---:|
| Time to first frame | 4.66 s |
| Driving | ~8–10 FPS |
| Scene changes and streaming dips | ~2.7–5 FPS |

The hardware test used USB `load-ram` with data on microSD. It covered
resuming a save, running, driving, collisions, police response and vehicle
codes. Separately, desktop tests covered 84 land vehicles, 65 cheats and
244 stage starts. [Detailed test notes](Cardputer/reVC-ADV/ram/VC3D.md)

## Build the RAM target

Work in [`Cardputer/reVC-ADV`](Cardputer/reVC-ADV/). Keep the sibling
[`BinDeck/loader`](Cardputer/BinDeck/loader/) headers in place. First set up
the [toolchain](Cardputer/reVC-ADV/ram/BUILD.md) and generate the
[local asset headers and SD banks](Cardputer/README.md). Then run:

```sh
python host.py
python ram/build.py --host
python ram/build.py
python ram/vc3d_package.py
```

The build produces `BinDeck/Firmware/VC-RAM.bin` locally. The packaging
step names it `VC3D.bin` inside `VC3D-BinDeck-Update.zip` so it can coexist
with the previous version.

## Credits and upstream

This fork builds on the work of the **re3 / reVC contributors** and
[Velipetroll's Potato Edition](https://github.com/Velipetroll/GTA_VC_POTATO_EDITION_-reVC-/tree/aefbb049dc5ecac9f113322bd8034680a82822b3).
The Cardputer port uses the SCM command definitions and parameter collector
from that snapshot. The [original PC README and licensing notes](https://github.com/sanekaleskandrov/reVC-ADV/blob/miami/README.md)
remain on `miami`. The handheld work lives on `cardputer-adv`.

[BinDeck porting guide](https://github.com/sanekaleskandrov/BinDeck/blob/main/PORTING.md)
· [More Cardputer ports](https://github.com/sanekaleskandrov/Cardputer-Ports)
