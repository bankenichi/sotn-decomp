// SPDX-License-Identifier: AGPL-3.0-or-later
#include "rnz1.h"

/* The retail data segment owns anim_dust for this overlay, so the shared
   header must not emit its own copy. */
#define SPIKES_ANIM_DUST_EXTERN
extern AnimateEntityFrame anim_dust[7];

/* The orientation lookup table also lives in the retail data segment at
   D_us_801810A0. A local copy would add 12 bytes to this object's rodata and
   shift every function in the overlay, so alias the retail symbol instead. */
#define SPIKES_PARTS_PARAMS_EXTERN
extern u8 D_us_801810A0[][3];
#define parts_params D_us_801810A0

#define PAL_SPIKES_DUST 353
#define HAS_ORIENTATIONS
#define SPIKES_PARTS_FRAME 14
#define SPIKES_TILE_WIDTH 16
/* NZ1 spikes are cut damage and carry the extra unresistable bit. */
#define SPIKES_ELEMENT ELEMENT_CUT | ELEMENT_UNK_10 | ELEMENT_UNK_1
#define DAMAGE_ENT_ON_SPAWN
#define STAGE_IS_NZ1

#include "../e_spikes.h"
