# Wizball

Wizball, Ocean, 1987, on the ZX Spectrum Next. This is an enhancer: an engine that plays your own copy of the game, with 256-colour pictures, hardware sprites, and scenery that moves in each frame. The rules, the levels, the texts and the music are those of the original, with the music of the 128K version.

Its start-up is that of [SPO/OGE](https://github.com/StalePixels/SPOOGE).

<img src="docs/screenshots/title.png" width="256" height="192" alt="The menu, between two grinning green faces, under the name of the game"> <img src="docs/screenshots/wizard-land.png" width="256" height="192" alt="The green ball and the cat fly over a golden sun on a stand, at dusk"> <img src="docs/screenshots/pillar.png" width="256" height="192" alt="The ball shoots at a pearl, beside a blue pillar under a purple sky">

## Get the game

The game is on SPUN, the Next's package manager: [Wizball Enhancer](https://spun.nextbestnetwork.com/catalogue/ij8uoo). On a Next with SPUN:

```
.spun get ij8uoo
```

Or download the [zip](https://spun.nextbestnetwork.com/catalogue/ij8uoo/download) and copy its files to a folder on the SD card. The game's page is [www.stalepixels.com/dev/spooge/wizball](https://www.stalepixels.com/dev/spooge/wizball/).

You need the original game as `WIZBALL.TAP`. The program reads its levels, pictures, texts and music from that file, and has none of them itself.

## Play

Put `Wizball.nex` in a folder on the SD card and start it from the NextZXOS Browser. If `WIZBALL.TAP` is not in the same folder, the program downloads it once, over WiFi.

The colours are gone from the land. You bring them back, level by level.

- At first you only turn the ball. It moves across when it bounces.
- Shoot the dishes that stand still. Each one leaves a pearl. Fly into it, and the next icon lights.
- Move left and right quickly, four times, to take the icon that is lit.
- The first icon gives you control over the ball, and the third gives you the cat. Take both early.
- Shoot drops, and catch them with the cat. Hold fire to steer the cat. The ball stands still while you do.
- The fourth cauldron shows how near you are to the next colour. When it is full, you choose one icon that you keep for the rest of the game.
- Tunnels in the ground lead to other levels. Each level has drops of one colour: red, green or blue.

At the start, choose the controls:

| Key | Left | Right | Down | Up | Fire |
|---|---|---|---|---|---|
| 1 | 1 | 2 | 3 | 4 | 5 |
| 2 | 6 | 7 | 8 | 9 | 0 |
| 3 | joystick, as Kempston | | | | button |
| 4 | I | O | A | Q | P or SPACE |
| 5 | choose your own keys, then press 4 to play with them | | | | |

## Build

You need Docker, git, make and Python 3.9 or later. After a clone, get the framework:

```
git submodule update --init
```

```
make            build/debug/Wizball.nex
make release    build/release/Wizball.nex
```

The build does not need the original. The tools for the pictures and the tests do: put `WIZBALL.TAP` in `original/`.

- [AGENTS.md](AGENTS.md): how the program works.
- [docs/map.md](docs/map.md): where everything is in the original, and its rules.
- [test/README.md](test/README.md): the tests.

## Licence

The framework in the program, Git Init to Games Hit, is Copyright (c) 2026 Xalior/Stale Pixels, under the [MIT licence](https://github.com/StalePixels/gitinit2gameshit/blob/main/LICENSE).
