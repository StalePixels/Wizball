/* The way into the bank of the rules. */
#include "rules.h"
#include "../game/game.h"

void *rules_entry(void *arg)
{
    uint8_t r = 0;

    switch ((uint8_t)(uint16_t)arg) {
    case RU_FIRST: rules_first(); break;
    case RU_NEW_GAME: rules_new_game(); break;
    case RU_LIVES_DOWN: rules_lives_down(); break;
    case RU_LEVEL: rules_level(); break;
    case RU_ENEMIES: r = rules_enemies(); break;
    case RU_STEP1: r = rules_step(1); break;
    case RU_STEP2: r = rules_step(2); break;
    case RU_FIRE: rules_fire(); break;
    case RU_LAB_IN: rules_lab_in(); break;
    case RU_LAB_TAKE: rules_lab_take(); break;
    case RU_LAB_OUT: r = rules_lab_out(); break;
    case RU_POUR: r = rules_pour(); break;
    case RU_PEARL: rules_pearl(icon_now); break;
    }
    return (void *)(uint16_t)r;
}
