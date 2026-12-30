/* SPDX-License-Identifier: MPL-2.0 */
/* Mystic Wolf on the FM-1: what the platform (fm1-base) needs to know about this app. After fm1-base's template */
#pragma once
#include <stdint.h>
#include "plat.h"
#define APP_NAME "MYSTIC WOLF"
#define APP_SPLASH                       /* the first screen is ours */
#define APP_BLOCK 256u
#define APP_CANVAS_PX (240u * 16u)       /* the platform's own canvas is not used: app.c draws in strips of its own */
#define APP_LOOP                         /* saving goes on between frames */
#define APP_OVERLOAD                     /* too much to play at once: the quietest voice goes */
#define FM1B_ERASE_SLICED 1              /* the sound plays on while the flash is erased */
/* The store: what is playing now and the 16 journeys share 66 sectors, so saving wears them evenly */
enum { OBJ_PANEL, OBJ_NOW, OBJ_SLOT, OBJ_NOBJ = OBJ_SLOT + 16 };
#define APP_STORE_MAP {0xDC000u}
#define APP_STORE_POOL
#define APP_STORE_POOL_BASE 0x97000u
#define APP_STORE_POOL_N 66u
#define APP_STORE_POOL_OLD 66u
#define APP_STORE_POOL_OBJ0 OBJ_NOW
#define APP_STORE_POOL_OBJN 17
void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_loop(void);
void app_overload(void);
void app_splash(void);
void app_say(const char *a, const char *b);
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
