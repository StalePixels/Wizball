/* The state of the game, in main memory: the rules change it, the view reads it. */
#include "rules.h"

uint8_t level, level_open, won, lives, score[6], hiscore[6];
uint8_t keys, keys_used, fire_held, guard, sound;
uint16_t scroll;
uint8_t scroll_f, ball_y, ball_yf, ball_roll, ball_vx, ball_vy, ball_frame;
uint8_t facing, cat_facing, bounced, walls;
uint8_t cat_x, cat_y, cat_anim, cat_frame;
uint8_t icon[7], icon_now, icon_count, perm[7], perm_mode, perm_flags, shield, mode, flags;
uint8_t pearls, hit, cauldron[3], need[3], cauldron_all, drop, drop_attr;
uint8_t col_far, col_near, col_ground, col_need, colours[18];
uint8_t to_kill, fire_rate, fire_wait, spawn[256];
uint8_t piece_count, cells_shown, enemies_shown;
piece_t piece[PIECES];
enemy_t enemy[ENEMIES];
eshot_t eshot[ESHOTS];
shot_t shot[SHOTS];
spray_t spray;
uint8_t cell[32 * 32];
