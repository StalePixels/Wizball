#!/usr/bin/env python3
"""Starts the program from NextZXOS in Pinesy, without sound, and saves pictures
to look at. Reads the state from memory.

    PINESY_HARNESS=... PINESY_HARNESS_IMAGES=... test/next/look.py CASE [debug|release]

start    the start-up, the menu, the first ball
levels   levels 2 to 6, each with other colours
time     the time of each part of a frame, with every weapon
keys     the player's own keys, and a win
space    the player's own keys, with SPACE to fire
sinclair1, sinclair2, kempston    the state has each direction in `keys`
shots    play in colour
things   every weapon, the lab, a tunnel, the end of a game
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
for name, what in (('PINESY_HARNESS', 'the folder of pinesy-harness'),
                   ('PINESY_HARNESS_IMAGES', 'a folder for the copies of the SD card')):
    if name not in os.environ:
        sys.exit('set %s: %s' % (name, what))
CASE = sys.argv[1]
BUILD = os.path.join(ROOT, 'build', sys.argv[2] if len(sys.argv) > 2 else 'debug')
OUT = os.path.join(ROOT, 'build', 'test', 'next')
os.makedirs(OUT, exist_ok=True)
scenario = os.path.join(OUT, CASE + '.scn')
sys.path.insert(0, os.path.join(ROOT, 'tools', 'map'))
import memory  # noqa: E402
COLOURS = [v & 0x7F for v in memory.load()[0xBCDA:0xBCDA + 18]]        # of the original
KEYS, SNAPS, POKES, SECONDS = 'key 26 4\nkey 30 p\n', '', [], 50


def poke(t, **values):
    for name, v in values.items():
        for i, x in enumerate(v if isinstance(v, (list, tuple)) else [v]):
            POKES.append('%s:%s+%d=%d' % (t, name, i, x))


SCRIPT = 'state.lua'
if CASE == 'time':
    SCRIPT, SNAPS, SECONDS = 'time.lua', '45', 46
    KEYS += ''.join('key %d op\n' % t for t in range(35, 45))
elif CASE == 'start':
    KEYS += 'key 38 oooqqqpp\n'
    SNAPS = '9.8 14 29 34 38 40 42 45 49'
elif CASE == 'levels':
    colours = [v | 0x80 for v in COLOURS]
    for n in range(6):              # near, then ground, then all, as the game gives them
        k = 1 + n % 3
        for table in ((6,), (6, 12), (6, 12, 0))[k - 1]:
            colours[table + n] &= 0x7F
    for i, n in enumerate((0, 1, 2, 3, 4, 5)):
        t = 34 + 6 * i
        poke(t, colours=colours, level_open=5, level=n, lives=5)
        poke(t + 0.1, hit=255)
        KEYS += 'key %s oooooo\n' % (t + 4)
        SNAPS += ' %s %s' % (t + 4.2, t + 5.9)
    SECONDS = 71
elif CASE == 'keys':            # keys of the player's own, then a win in the lab
    KEYS = 'key 16 5\nkey 18 zxcvb\nkey 23 y\nkey 25 4\nkey 28 b\nkey 36 xxxzz\n'
    SNAPS = '17.5 22.5 24.6 27 37 39'
    poke(42, colours=[0x43 | 0x80] + [0x44] * 17, col_far=0x47, col_need=3, need=[7, 7, 7], cauldron=[9, 9, 9])
    poke(42.2, cauldron_all=21)
    SNAPS += ' 44 50 58.5 60'
    SECONDS = 61
elif CASE == 'space':           # O, P, Q, A and SPACE of the player's own
    KEYS = 'key 16 5\nkey 18 opqa{SPACE}\nkey 24 y\nkey 26 4\nkey 29 {SPACE}\nkey 38 pppoo{SPACE}{SPACE}qa\n'
    SNAPS, SECONDS = '17.5 23 26 29 33 36 39 41 44 47', 48
elif CASE in ('sinclair1', 'sinclair2', 'kempston'):     # left, right, down, up, fire: 1 2 4 8 16
    n, held = {'sinclair1': ('1', '12345'), 'sinclair2': ('2', '67890'), 'kempston': ('3', '')}[CASE]
    KEYS = 'keytiming 1.6 0.4 0.3\nkey 14 %s\nkey 18 %s\nkey 26 %s\n' % (n, held[-1:] or ' ', held or ' ')
    SNAPS, SECONDS = '37', 38
elif CASE == 'shots':           # play in colour, for the screenshots
    poke(33, colours=COLOURS, level_open=5)
    for i, n in enumerate((2, 1, 5, 3, 4, 0)):
        t = 34 + 9 * i
        poke(t, level=n, lives=5, hit=255, shield=0)
        poke(t + 3.6, icon=[3, 3, 9, 1, 16, 0, 255], mode=4, flags=0x5D, shield=255, cat_x=60, cat_y=60, fire_rate=25,
             fire_wait=20)
        KEYS += 'key %s opopopop\n' % (t + 3.8)
        SNAPS += ''.join(' %.1f' % (t + 4.4 + 0.5 * k) for k in range(9))
    SECONDS = 89
elif CASE == 'things':
    poke(34, icon=[3, 3, 9, 1, 16, 0, 255], mode=4, flags=0x5D, shield=255, cat_x=60, cat_y=60)
    KEYS += 'key 35 oppppppqppp\n'
    SNAPS = '36 37.5 38.5 39.5 41 42'
    poke(43, cauldron=[21, 5, 9], cauldron_all=20)
    poke(44, cauldron_all=21)       # the lab
    KEYS += 'key 47 aap\n'
    SNAPS += ' 45 46 46.5 47 47.6 48.2 50 53 56 60'
    poke(61, scroll=[0x24, 1], ball_vx=0, ball_roll=0, mode=1, flags=0, shield=0)
    SNAPS += ' 62.5 63.5 64.5 65.2 65.6 66 66.4 66.9 67.3'
    poke(70, lives=0)
    poke(70.1, hit=255)
    SNAPS += ' 74'
    SECONDS = 75
with open(scenario, 'w') as f:
    f.write('''put %s/Wizball.nex /wizball/Wizball.nex
put %s/original/WIZBALL.TAP /wizball/WIZBALL.TAP
autostart .cd "/wizball"
autostart .nexload Wizball.nex
no-network
mame -nothrottle
seconds %d
timeout 100
keytiming %s
%ssnap %s
''' % (BUILD, ROOT, SECONDS, '0.25 0.25 0.3' if CASE == 'shots' else '0.4 0.3 0.3', KEYS, SNAPS))
env = dict(os.environ, PINESY_HARNESS_RUNS=OUT, PINESY_HARNESS_PROBE=os.path.join(HERE, SCRIPT),
           WIZBALL_POKES=' '.join(POKES),
           WIZBALL_STICK='1' if CASE == 'kempston' else '',
           WIZBALL_MAP=os.path.join(BUILD, 'tmp', 'Wizball.map'))
r = subprocess.run([sys.executable, os.path.join(os.environ['PINESY_HARNESS'], 'run.py'), scenario], env=env)
folder = os.path.realpath(os.path.join(OUT, CASE, 'latest'))
with open(os.path.join(folder, 'mame.log'), errors='replace') as f:
    for line in f:
        if 'state:' in line or 'time:' in line:
            print(line.rstrip())
image = os.path.join(folder, 'sd.img')
if os.path.islink(image) and os.path.exists(image):     # the harness keeps it after a fault
    os.remove(os.path.realpath(image))
print(folder)
sys.exit(r.returncode)
