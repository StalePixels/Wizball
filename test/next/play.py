#!/usr/bin/env python3
"""The rules on the Next beside the same rules on this computer, which
rules/compare.py compares with the original. Pinesy, without sound.

    PINESY_HARNESS=... PINESY_HARNESS_IMAGES=... test/next/play.py [PASSES] [debug|release]

A script gives the program its keys and random numbers, and writes its state
after each pass. This program plays them again and compares. It also says how
many frames began too late. The setups are the busy ones: every weapon, and
enemies that shoot from the start.
"""
import ctypes as C
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.join(ROOT, 'test', 'rules'))
import compare  # noqa: E402

for name in ('PINESY_HARNESS', 'PINESY_HARNESS_IMAGES'):
    if name not in os.environ:
        sys.exit('set ' + name)
PASSES = int(sys.argv[1]) if len(sys.argv) > 1 else 1500
BUILD = os.path.join(ROOT, 'build', sys.argv[2] if len(sys.argv) > 2 else 'debug')
OUT = os.path.join(ROOT, 'build', 'test', 'next')
NAMES = ('level lives ball_y ball_yf ball_vx ball_vy ball_roll scroll_f walls shield mode flags icon_now fire_held '
         'guard to_kill fire_rate fire_wait cauldron_all cat_x cat_y cells_shown enemies_shown').split()


def main():
    os.makedirs(OUT, exist_ok=True)
    log, scenario = os.path.join(OUT, 'play.log'), os.path.join(OUT, 'play.scn')
    with open(scenario, 'w') as f:
        f.write('put %s/Wizball.nex /wizball/Wizball.nex\nput %s/original/WIZBALL.TAP /wizball/WIZBALL.TAP\n'
                'autostart .cd "/wizball"\nautostart .nexload Wizball.nex\nno-network\nmame -nothrottle\n'
                'keytiming 0.4 0.3 0.3\nseconds %d\ntimeout 170\nkey 16 4\nkey 19 p\n' % (BUILD, ROOT, 30 + PASSES // 24))
    env = dict(os.environ, PINESY_HARNESS_RUNS=OUT, PINESY_HARNESS_PROBE=os.path.join(HERE, 'play.lua'),
               WIZBALL_MAP=os.path.join(BUILD, 'tmp', 'Wizball.map'), WIZBALL_LOG=log, WIZBALL_NAMES=' '.join(NAMES))
    if os.path.exists(log):
        os.unlink(log)
    r = subprocess.run([sys.executable, os.path.join(os.environ['PINESY_HARNESS'], 'run.py'), scenario], env=env,
                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    image = os.path.join(OUT, 'play', 'latest', 'sd.img')
    if os.path.islink(image) and os.path.exists(image):
        os.remove(os.path.realpath(image))
    if not os.path.exists(log):
        sys.exit('the script wrote nothing\n' + r.stdout[-600:])
    g, n, bad = compare.Game(), 0, 0
    late, last = 0, 0
    for line in open(log):
        kind, *v = line.split()
        v = [] if kind == 'set' else [int(x) for x in v]
        if kind == 'set':               # the same change in both: name, place in the list, value
            what, at, value = line.split()[1:]
            g.arr(what, int(at) + 1)[int(at)] = int(value)
        elif kind == 'call':            # what the flow asks of the rules, with keys and random number
            what, keys, rand = v
            g.set('keys', keys)
            g.set('test_rand', rand)
            r = g.r
            [r.rules_first, r.rules_new_game, r.rules_lives_down, r.rules_level, r.rules_enemies, lambda: r.rules_step(1),
             lambda: r.rules_step(2), r.rules_fire, r.rules_lab_in, r.rules_lab_take, r.rules_lab_out, r.rules_pour,
             lambda: r.rules_pearl(g.b('icon_now'))][what]()
            last = what
        elif kind == 'state':
            late = v.pop()
            scroll = v.pop()
            if last == 4 and g.b('hit') == 1 and g.b('lives'):      # the flow takes a ball
                g.set('lives', g.b('lives') - 1)
            ours = [g.b(x) for x in NAMES] + [C.c_uint16.in_dll(g.r, 'scroll').value]
            n += 1
            if ours != v + [scroll]:
                print('different after call %d (rule %d):' % (n, last),
                      {k: (a, b) for k, a, b in zip(NAMES + ['scroll'], v + [scroll], ours) if a != b})
                bad += 1
                if bad > 2:
                    break
    print('%d calls of the rules compared, %d different, %d frames too late' % (n, bad, late))
    return bool(bad) or n < PASSES


if __name__ == '__main__':
    sys.exit(main())
