/* The rules, built for the computer that runs the test. */
#include "../../src/rules/rules.h"
uint8_t orig_mem[65536];
uint8_t test_rand;
uint8_t rules_rand(void) { return test_rand; }
