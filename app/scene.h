/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include <stdint.h>
#define SW 240
#define SH 24
#define NSTRIP 10
void scene_init(void);
void scene_step(uint32_t ms);                    /* a new picture begins */
void scene_strip(int k, uint16_t *out);          /* rows k * SH .. of it, ready for the screen (bytes swapped) */
void scene_jolt(void);                           /* somewhere else: the picture swims for a moment */
void scene_title(int on);                        /* the start: the wolf's face */
