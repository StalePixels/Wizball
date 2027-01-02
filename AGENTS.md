# Wizball

A NEX program for the ZX Spectrum Next, written in C for z88dk with zsdcc. It uses
the framework at `lib/gitinit2gameshit` (the `sp_` functions).

## Where to read

- The framework's `README.md`, then `docs/tools.md` and `docs/getting-started.md`.
- One doc per library folder in the framework's `docs/`. Read a folder's doc
  before you call its functions: it gives each function's arguments, the MMU
  slots and registers it changes, the library functions it calls, and where it
  may be linked.

## How this project is built

- `Makefile` is the hand-written build. It includes `banks.mk`.
- `banks.mk` belongs to `sp.py`. Do not edit it; run `sp.py` to change it.
- `src/main.lst` lists the files compiled into main memory. Each bank has
  `src/<bank>/<bank>.lst`. Paths in a `.lst` are relative to the `.lst`.
  A line `@path.lst` takes in another list; `sp.py lib add` writes one for a
  library function with a list of its own (the framework's docs/tools.md).
- `make` builds `build/debug/Wizball.nex`. `make release` builds `build/release/Wizball.nex`,
  with zsdcc's slower, deeper register allocator search. Each type builds only
  what changed in its own folder: change type without `make clean`.

## Use sp.py, not hand edits

`sp.py` is `lib/gitinit2gameshit/tools/sp.py`. Run it from this directory.

- `sp.py bank add NAME NUMBER` makes a 16K bank and adds it to `banks.mk`.
  `sp.py bank add NAME PAGE --page` makes an 8K page instead.
- `sp.py bank list` shows main memory and the banks, with their files.
- `sp.py lib add FUNCTION BANK` adds a library function, and every library
  function it calls, to a list. `BANK` is a bank name, a bank number, a page
  name, or `main`. Read its warnings: they quote the doc rules about where the
  function may be linked.
- `sp.py core set VERSION` states the core version the project requires, for
  example 3.03.03. A framework folder that needs a newer core stops the build.
- `sp.py check` compiles every framework file.
- `sp.py size` lists the bytes that each bank and page uses and has free, after
  a build. With a bank or page name, or `main`, it lists what is in it.
- `sp.py trk compile SONG.spm --out FILE` compiles a song for the music player,
  the framework's `tracker` folder (`docs/tracker.md`).

Your own `.c` files go in the `.lst` of the bank, or of main memory, where they
belong. Code in a bank runs at 0xC000; call it from main memory with `sp_far16`
or `sp_far16_ptr`. Code in a page runs at 0xC000 too; call it with `sp_far8` or
`sp_far8_ptr` (see the framework's `docs/mem.md`).

## The original game

The program reads its graphics and data from the original files on the SD card.

**Nothing of the original goes into git, the NEX or a release zip**: no code, no
data, no picture made from it. `.gitignore` covers the original files and the
finished PNGs. Masks and palettes are tracked.

- `game.cfg` has the original files, their size and CRC32, the server, the
  start-up screen's text and colours, and the place of the loading screen.
  `tools/config.py` checks it and writes `src/config.h`.
- A `.z80` file is unpacked to RAM at start-up, from its `page` in `game.cfg` on.
  A place in it is a place in the unpacked memory, in every table, tool and call.
  `tools/originals.py` gives the tools those bytes.
- `src/spooge.h` has the memory plan, the results and the start-up.
- `src/disk/disk.h` is the interface for the game: load a group of pictures and
  its data, load a palette, find a picture, read any bytes of an original file.
- `gfx/pictures.json` has the tables of the pictures and the data.
  `tools/pack.py` writes `src/disk/pics.h` and `src/disk/regions.h` from it.
  `gfx/README.md` describes the tables, the masks and `tools/masks.py`.
- `gfx/own/` has data of our own, for `own_load`. `make` writes the numbers of its files in
  `src/disk/own.h`.
- `spooge.py lib add` of SPO/OGE adds library functions: the original's memory, `own_load`,
  file calls without the ROM, the original's time, a menu before the game and a text reader. SPO/OGE's `docs/library.md` describes
  them, and the tools `dis.py`, `z80.h` and `leaks.py`.
- `spooge.mk` has the build rules for all of these. The `Makefile` includes it.

Do not edit `src/config.h`, `src/disk/pics.h`, `src/disk/regions.h` or `src/disk/own.h`:
`make` writes them. A change to the tables can change the numbers in them.

The pages `boot` (40) and `disk` (41) run at 0xC000. Main memory calls them with
`sp_far8` and `sp_far8_ptr`, and a request or a file name for them is in main
memory. The start-up runs with interrupts off. `src/boot/net.lst` has the
network functions, and `make` leaves it out when no file has an `nbn_path`.

RAM from page 48 up is the game's. `gfx/pictures.json` gives out the pages that
the original's data and pictures use, and `game.cfg` those of a `.z80`.
`src/spooge.h` has the ones below.

## How this game works

It is an engine for the player's file, and not the original's code in C. Read `docs/map.md` first: it has the rules of the original.

| Path | Where | What |
|---|---|---|
| `src/main.c` | main memory | the start: the tape, our masks over its pictures |
| `src/game/` | main memory | `orig.c` reads and unpacks the tape, `machine.c` has the time, the keys and the ways into the banks. `pages.h` has all pages |
| `src/rules/` | bank 16. `state.c` in main memory | the rules. They change the state and never draw |
| `src/view/` | bank 17 | `view.c` Layer 2 and sprites, `panel.c` the tilemap. They read the state and never change it |
| `src/flow/` | bank 18 | menu, balls, tunnels, the lab, the end |
| `src/sound/tune.c` | main memory | the player for the original's tunes and effects, called by the interrupt |
| `data/` | in the NEX, after the program | `art.msk` and `art.nxp`, written by `tools/art/paint.py` |
| `tools/map/` | | the map of the tape, and its check |

### Memory during play

MMU0 to MMU3 are fixed windows on the original's memory, so a read costs no paging (`src/game/orig.h`). There is no ROM then, and no file call is possible. The view uses MMU2 and MMU3 for other pages, and ends with `orig_windows()`. The interrupt uses MMU1.

### Time

Everything counts fiftieths of a second (`ticks`). At 60 Hz each sixth frame does nothing. A pass of the rules is two ticks: the enemies move in the first, and the view shows them half way there. The ball and the cat move in both.

### The picture

- Layer 2 is a ring of 256 columns. Column x of the world is at `x & 255`, the scroll register moves it, and each frame draws only the columns that come in.
- Every sprite pattern is in pattern memory from the start. They have 8 bits a pixel, and the colours of Layer 2.
- The panel is on the tilemap, with 4 bits a pixel. Value 7 is clear. A cauldron has tiles of its own, drawn again when its level changes.
- A level has three ramps of colours: far, near and ground. Each one is grey until the player brings its colour back. The sky gets its colour with the last one.

### The pictures

The pictures are packed on the tape, so `gfx/pictures.json` cannot describe them. `tools/art/paint.py` paints them all from the tape, and writes the difference from the original's bits to `data/art.msk`. The program unpacks the tape and puts the masks over the bits. The loading screen is not packed, and has a normal mask in `gfx/masks/`.

After a change of `paint.py`: run it, then `tools/masks.py make loading`, then `make`.

### Rules for a change

- A change of `src/rules/` or `src/sound/` needs `test/rules/all.sh` or `test/sound/compare.py`.
- An array in a bank makes z80asm warn "integer range". The sites with `WORKAROUND(z88dk #3217)` say what to do.
- zsdcc `-SO3` can store to a wrong variable in `if (x != a[3]) a[3] = x;`. `src/view/panel.c` has the site and the form that works. Look at the assembly when a value does not stay.
