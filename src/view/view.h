/* What the files of the bank `view` share. */
#ifndef VIEW_H
#define VIEW_H
#include <stdint.h>

extern uint8_t font[96 * 8];    /* main memory: the letters of the ROM */

void panel_start(void);         /* tiles and colours */
void panel_all(void);           /* shows the panel, every part of it */
void panel_frame(void);         /* what changed */
void panel_hide(void);
#endif
