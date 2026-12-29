# reVC-ADV · VC3D

ESP32-S3 adaptation for the M5Stack Cardputer ADV (240×135, no PSRAM).
This directory contains port sources, conversion scripts, and tests. The
hardware version streams geometry, animations, voices and effects from microSD.
It is a reduced implementation, not a full PC runtime.

The SCM command definitions and parameter collector derive from
[Potato Edition at aefbb04](https://github.com/Velipetroll/GTA_VC_POTATO_EDITION_-reVC-/tree/aefbb049dc5ecac9f113322bd8034680a82822b3).
See [the port notes](reVC-ADV/README.md) for scope and dependencies. Keep
the adjacent `BinDeck/loader` headers with this snapshot.

**Source only.** Supply your own game data and prepare `reVC-ADV/SD/VC/`
locally. The PC installation can be selected with `VC_GAME` for converters
that support it; check paths in the older conversion scripts first. The
historic screenshots, PC game, packaged SD data, and private saves are not
part of this directory. Generated asset headers are deliberately local:
run `actors.py` before `fleet.py` for `cars.inc` and `fleet.inc`, `scene.py`
for `ground.inc` / `scenedata.inc`, and `interface.py` for `interface.inc`.
These scripts require local PC assets and their Python dependencies.

From `reVC-ADV`, use `python host.py`, `python ram/build.py --host`, then
`python ram/build.py` with the [local toolchain](reVC-ADV/ram/BUILD.md).
The current target is described in [VC3D.md](reVC-ADV/ram/VC3D.md).
For this variant use `python ram/vc3d_package.py` after generating the two
extra banks locally. Install the resulting image as `Firmware/VC3D.bin`
alongside the previous version. Never replace an existing save with a template.

[English launcher](https://github.com/sanekaleskandrov/BinDeck) ·
[RAM porting tutorial](https://github.com/sanekaleskandrov/BinDeck/blob/main/PORTING.md)
