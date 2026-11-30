// SPDX-License-Identifier: AGPL-3.0-or-later
#include "rno2.h"

/* The retail data segment owns anim_dust for this overlay, so the shared
   header must not emit its own copy. */
#define SPIKES_ANIM_DUST_EXTERN
extern AnimateEntityFrame anim_dust[7];

/* RNO2's parts entity initialises from a raw overlay data symbol rather than
   the named g_EInitEnvironment the shared header uses. */
#define g_EInitEnvironment D_us_801808BC

#define PAL_SPIKES_DUST 353
#define SPIKES_FLOOR_DROP
#define SPIKES_TILE_WIDTH 96
#define DAMAGE_ENT_ON_HIT
#define DAMAGE_ENT_START g_Entities[160]
#define DAMAGE_ENT_END g_Entities[192]

#include "../e_spikes.h"

INCLUDE_RODATA("st/rno2/nonmatchings/e_spikes", D_us_801B1C4C);
