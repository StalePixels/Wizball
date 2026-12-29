#!/bin/sh
# Every level and weapon, 4 at a time. Needs WIZBALL_ROM. About 20 seconds.
cd "$(dirname "$0")" || exit 1
xargs -P 4 -L 1 python3 compare.py <<'RUNS'
2 4000
3 4000 level=1
4 4000 level=2
5 4000 level=3 mode=2
6 4000 level=4 mode=2
7 4000 level=5 mode=4
8 4000 level=2 mode=4 flags=0x49 cat=9
9 4000 level=3 mode=4 flags=0x5D cat=9
10 4000 level=4 mode=4 flags=0x6D cat=9 shield=255
11 4000 level=5 mode=2 flags=0x15 open=14
12 4000 level=0 mode=4 flags=0x4D cat=9 open=8
13 4000 level=1 mode=2 flags=0x6C cat=5 fire_rate=25 open=16
RUNS
