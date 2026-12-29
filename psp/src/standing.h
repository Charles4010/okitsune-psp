/* standing.h - LL_StandingPictureMV-compatible dialogue portraits */
#ifndef OK_STANDING_H
#define OK_STANDING_H
#include "common.h"

void standing_reset(void);
void standing_parse_lines(const char *const *lines, int nlines);
void standing_update(void);
void standing_draw(void);
void standing_message_closed(void);

#endif
