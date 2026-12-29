# The map of the original

What is in `WIZBALL.TAP`, where it is, and how the game uses it. `tools/map/map.json` has each item with its place. `tools/map/check.py` decodes them all and lists what is in no item. Addresses are those of the running game.

## The tape

A BASIC loader, a screen of 6912 bytes at offset 107, and a block of 27211 bytes at offset 7044. The block loads at 0x6100 and starts there. It has a loader of 66 bytes, then 27145 bytes of packed data.

The loader moves the packed data to 0x6100 and unpacks it from its end, downwards from 0xFDE3 to 0x6100. `tools/map/memory.py` does the same:

- A byte that is not 0x9A goes to the output.
- 0x9A and then 0 is one byte 0x9A.
- 0x9A and then a code byte c and a byte l is a copy of `(c >> 3) + 3` bytes from `((c & 7) << 8 | l) + 1` above the output.

The game starts at 0x8F5C. It moves 0xF000 to 0x5B00 (the maps of the levels) and puts the title at 0xE000 and its colours at 0xF800 on the screen.

One program is for both machines. On a 128K, bank 0 keeps the sound player at 0xC000, and the shifted copies of the sprites go to bank 1. On a 48K they overwrite the player, and the game has beeper sounds only. The new game is the one of the 128K.

## Time

A pass of the main loop takes 2 frames, so there are 25 passes a second. The ball and the cat move twice in a pass. Everything else moves once. The sound player runs in each frame.

The order of a pass:

1. The list of the scenery that is on the screen.
2. The enemies, one after the other: start, hit, animation, move, bounce, touch, shoot.
3. The enemies' shots, then what hits the ball.
4. The ball, then the cat. Then the test for a tunnel.
5. The ball, then the cat. Then the test for full cauldrons.
6. The walls around the ball, for the next pass.
7. The pearls, the trigger, the shots, the spray.
8. The test for an icon that the player takes.

## Controls

Five keys: left, right, down, up, fire. The menu has two Sinclair joysticks (12345 and 67890), Kempston, a set of keys (I, O, A, Q, and P or SPACE), and keys that the player chooses. The bits, from 0: left, right, down, up, fire. The menu is there once, after the load. After the end of a game, fire starts the next one.

## The screen

| Part | Place |
|---|---|
| score line | row 0 |
| play area | columns 1 to 25, rows 1 to 17 |
| ground | columns 1 to 25, rows 18 and 19. Four copies of a pattern of 2 bytes, by the scroll place |
| icons | 7 of 24x24 at x 224, y 8 and then each 24 |
| lives | row 22, column 2 |
| level number | 24x24 at x 40, y 168, the number in its middle |
| cauldrons | 24x24 at x 80, 104 and 128 (red, green, blue), and at x 160 the one with the colour that is needed. y is 168 |

The original moves the scenery by 2 pixels. X on the screen is the X in the world less the scroll place, for enemies and shots. For scenery it is 8 more. The ball is always at x 104.

Five stars stand still, at the places in the table at 0xBAE4, where no scenery is.

## The levels

There are 6. The table at 0xB343 has their maps. A map is a list of pieces of 8 bytes, and ends when byte 1 is 0:

| Byte | What it is |
|---|---|
| 0, 1 | the picture |
| 2 | bits 0 to 2 width in cells, bits 3 to 6 height in cells. Bit 7: the same picture as the piece before, so its copies are used again |
| 3, 4 | X in the world, 12 bits. Bit 7 of byte 4: the piece has the second colour |
| 5 | y in pixels |
| 6, 7 | used while the game runs |

An earlier piece covers a later one, a whole cell at a time. The scroll place goes from 0 to 0x6FF.

**Tunnels.** The table at 0xBCEC has 4 for each level: the scroll place (2 bytes), a byte for the picture's y, and the change of level (1 or -1). When the ball goes up from the ground after a bounce, and it is at y 40 or lower, it falls into a tunnel if the low byte of the scroll place is from n to n + 23 and the high byte is the same. The low byte less 24 is worked out in 8 bits.

**A new level.** After a tunnel or the lab, a pipe of 40x33 pixels at 0x7900 comes down at x 152, one line a frame. The ball comes out of it to the left, from x 160 to 104, 2 pixels in 2 frames. Then the pipe goes up again.

**Which level.** The player cannot go more than 2 levels above the first one that is not complete, and not above level 6. A new game starts at level 1. On level 6 the scroll place is at most 0x3FF at the start.

**Colours.** Three tables of 6 bytes, one for each level: 0xBCDA (the scenery), 0xBCE0 (its second colour), 0xBCE6 (the ground). Bit 7 says that the colour is not there yet, and the thing is then white. A level gets its colours in the order second colour, ground, scenery. A level is complete with all three. With all 18 the player has won.

## The ball

Speeds are signed numbers of 1/16 of a pixel for each step of 1/50 s.

| | Before thrust | Thrust | Antigravity |
|---|---|---|---|
| left, right | -6, +6 | -6, +6 | -6, +6, and then 1 towards 0 |
| up | nothing | nothing | -12 |
| down | +2 always | +2 always | +12. Without a key, 6 towards 0 in each step |
| most, across | 32 | 32 | 32 |
| most, up and down | 112 | 112 | 64 |

Before thrust, the keys change the turn only. The ball moves across at the speed that its turn had at its last bounce.

y goes from 8 to 126. At an edge or a wall, the ball gets its last place back and its speed turns round. The scroll place turns at 0 and at 0x6FF.

**Walls.** The game reads the scenery's pixels around the ball: 8 places, as bits of one byte. For the four sides, 4 bits each:

| Bits | Scenery |
|---|---|
| 0x44, 0x14 | at lines 2 to 5, at the left and at the right |
| 0x48, 0x18 | at lines 0 to 5, in the first and the second column |
| 0x80, 0x20 | at lines 6 to 13, at the left and at the right |
| 0x42, 0x12 | at lines 14 to 19, in the first and the second column |
| 0x41, 0x11 | at lines 14 to 17, at the left and at the right |

Up and left are stopped when the 4 bits are 4, or when `bits & 10` is 8. Down and right are stopped when they are 1, or when `bits & 10` is 2. The low 4 bits are for up and down, the high 4 for left and right.

The picture turns by 4 times the speed: one of 16 pictures for each 256.

A ball starts at y 20, with a speed of 24 down.

## The cat

It follows the ball: its y is that of the ball 8 steps before. Its x is 16 to the left of the ball, or 22 to the right when the ball goes left. It moves by 2 in a step.

When fire is down for 5 passes or more, the ball stands still and the keys move the cat by 2, x from 8 to 190 and y from 8 to 126. After that it comes back to the ball's height, 1 or 2 at a time, for 64 steps at most.

It has 9 lives, and is gone after the last. Its colour changes at the last life. Only the cat can catch a drop.

## Enemies

There are 6 places. The number that the game uses falls with the cells of scenery on the screen: all 6 below 32 cells, then one fewer for each 8, and 1 from 72.

The table at 0x8701 has the type at each 8 pixels of the world. When a place is free and the ball has a speed, the game looks at the cell that comes in: at the scroll place when going left, and 208 more when going right. An enemy that leaves the area from -24 to 231 goes back to the table, if it is whole.

| Type | Start values | Picture | Behaviour |
|---|---|---|---|
| 1 | 0xB11C | dish, 6 frames | stands still at y 8 to 70, at random. A hit makes a pearl |
| 2 | 0xB0F2 | drop | a drop when hit |
| 3 | 0xB107 | drop, moves | a drop when hit |
| 4 | 0xB131 | dish | falls |
| 5 | 0xB08B | molecule | falls |
| 6, 7, 8 | 0xB0A0, 0xB0B5, 0xB0CA | hoop, ring, tile | no gravity |

An enemy's record has 21 bytes: speed across, speed down, the fraction of X, X (2), the fraction of y, y, two old places, frame, x on the screen, places in the animation, flags, colour, the animation (2), type, place in the table. The speed across is turned for one that comes in at the right.

Flags: 0x01 stands still. 0x02 no gravity. 0x04 flies in a circle, by the table at 0xAFE1. 0x08 two cells high. 0x10 a hit counts. 0x20 whole. The top two bits: 0x40 a pearl, 0x80 an enemy that bursts, 0xC0 a drop.

Gravity is 8 for each pass, to 127. y goes from 8 to 126, or 118 for one with three cells. At these edges the speed turns round, and the second animation starts. An enemy also turns where one of its corners is beside a cell with the colour of the scenery.

**A hit** gives 120 points. Type 1 becomes a pearl. Of the others, each eighth becomes a pearl, and the rest burst. A drop falls at speed 16.

**Waves.** A level starts with 8 of type 1, 16 cells apart from place 0x23, at the start of a game and after a lost ball. After 8 hits the next wave comes: 7 groups of 8, 2 cells apart, with 6 cells between groups. Then each 56 hits. The types come from the table at 0xB2BF, 7 in a row from a random place of 8. From level 3 on, place 0 is not used. Level 4 and higher start with a wave, and so does a level that is not complete.

**Shots.** Enemies of type 4 and higher shoot. Types 2 and 3 do so from level 4 on. A counter runs down once for each such enemy in each pass. It starts at 250, and each wave makes the start 25 less, to 25. There are 4 shots at most. A shot goes 2 pixels in a pass, across when the enemy is below x 80 or above x 135, and towards the ball in y. It lasts 125 passes, and stops at the scenery.

A ball that an enemy or a shot touches (less than 14 pixels in both directions) is lost, without a shield.

**Random numbers** come from the register R: bits 1 to 5 for the y of type 1, bits 1 to 3 for a wave.

## Shots of the ball

Fire shoots in the first pass, then in each pass from the fifth on. A shot moves one cell in a pass, and is 2 lines high at 8 below the ball's top. There is one at a time, or two with blazers. The cat has its own shots, at its y. A shot stops at scenery with its colour, and at both sides of the play area.

A shot hits an enemy in the same or the next column. It must be less than 24 lines (types 1 and 4) or 16 lines below the top of the enemy.

The spray is 3 cells wide and grows. It moves 16 lines in a pass, up and down in turn.

The beam is above and below the ball for 4 passes after a shot. It hits what is less than 10 pixels away across, and less than 28 in y.

## Icons

A pearl lights the next icon. After the last one, the first follows. To take it: left and right in turn, 4 times. 5 passes without a change start the count again.

| Icon | First time | Second time |
|---|---|---|
| 1 | thrust | antigravity |
| 2 | beam | double: shots go left and right in turn |
| 3 | the cat, with 9 lives | |
| 4 | blazers | |
| 5 | spray of the ball | spray of the cat, then in turn |
| 6 | every enemy on the screen is hit | |
| 7 | shield, 255. It falls by 1 each second pass, and by 10 at each touch. A touch at less than 10 takes the ball | |

A lost ball loses the icons, except those that the player got in the lab.

## Cauldrons

A drop that the cat catches adds 1 to the cauldron of its colour, to 21. The colour is that of the level: red on levels 1 and 4, green on 2 and 5, blue on 3 and 6. A cauldron keeps what it has from level to level.

The next colour of the level needs an amount from each. The table at 0xA250 has 3 bytes for each colour, and they add up to 21. When all are there, the player goes to the lab. There the player takes one icon for the rest of the game (down goes to the next, fire takes it, 5 of them). The amounts are poured out, one unit each 32 frames. Then the colour is there, and the player gets one more ball.

## Score, lives, end

Three balls. One more at each 10000 points. The high score is 100000, and the game does not change it.

A lost ball: 100 frames, then the level starts again. The end of a game, and a win, show a text for 400 frames, then wait for fire. After a win the score and the balls stay.

## Sound

A sound is a number in 0xBA96:

| Number | What it is |
|---|---|
| 3 | stops the tune |
| 5 to 12 | the 8 tunes. 6 end of a game, 7 menu, 8 before the start, 10 lab. No code asks for the others |
| 13 | shot |
| 14 | the ball is lost |
| 15 | a pearl |
| 16 | a hit |
| 17 | an enemy shoots |
| 18 | a wave |
| 19 | a tunnel |
| 20, 21 | the cat is hit, the cat is gone |

The game also asks for 0x16 with an extra ball. That is not a sound, and nothing plays.

**A tune** has 3 pointers, in the table at 0xC987, one for each channel. Below 0x80 a byte is a note, with a byte for its length. Notes are numbers in the table at 0xC043. 0x68 is a rest, and a higher number is a rest that cuts the sound. The commands:

| Byte | What it does |
|---|---|
| 0x80 | end |
| 0x82 | return |
| 0x84, address | call |
| 0x86, address | jump |
| 0x88, address | a new bend, 15 bytes |
| 0x8A, address | a new shape, 9 bytes |
| 0x8C, address | both. The shape is 17 bytes after the bend |
| 0x8E, address | the table of lengths, 32 bytes |
| 0x92, count | the start of a loop |
| 0x94 | its end |

A bend moves the pitch in 4 parts, from the last to the first: 4 numbers of steps, 4 changes, a delay, a speed, and a byte for the end. That byte is 0 for a stop, 1 to 127 to go on, and higher to start again at the note.

A shape has fall, release, length of the release, level, start, peak, rise, length and speed. Volumes are in eighths.

**An effect** has its number in 0xC042: the channel in bits 0 and 1, the record in the others. The table at 0xD814 has the records: frames that it keeps the channel, mixer, bend, pitch, shape, noise.

## Faults that a player can see or hear

The new game has them too.

- An effect for channel C plays on channel A.
- An effect starts one frame later when channel C starts a note.
- An enemy turns at anything with the colour of the scenery, also at the ball or the cat.

**One that it does not have:** the game does not clear the first place of the table of enemies, 0x8701. At a scroll place from 0 to 7, when going left, the byte that is there gives a type that does not exist, and the original jumps to a wrong address.

## What no code uses

A seventh level: its map is at 0xF0C2, 18 pieces, and its pictures of pipes are from 0x6838 on. The table of the levels does not have it. Scenery at 0x7106, 0x7197 and 0x79A5. A second record of a burst at 0xB0DF. 0x8C38 to 0x8CAF, 0x8E68 to 0x8E97 and 0x8EE0 to 0x8F5B are left from the making of the game: the last is under the stack. 0xFC00 to 0xFDE3 has code that nothing calls.
