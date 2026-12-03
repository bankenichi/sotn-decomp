// SPDX-License-Identifier: AGPL-3.0-or-later
#include "rnz1.h"

/*
 * RNZ1's retail data for this entity is not a .data subsegment of its own.
 * The spawner table, the animation and the spawn parameters live inside the
 * generic 1E68 data blob, so emitting the header's static tables here would
 * insert 0x78 bytes and shift every later data, rodata and text symbol in the
 * overlay. Alias the retail symbols instead.
 */
#define MEDUSA_HEAD_DATA_EXTERN
#define MEDUSA_HEAD_POSY_RANDOM
#define MEDUSA_HEAD_RANDOM_SIDE
#define medusaHeadSpawnerParams D_us_80181F34
#define anim_medusa_head D_us_80181F94
#define medusaHeadInitParams D_us_80181F9C

#include "../e_medusa_head.h"
