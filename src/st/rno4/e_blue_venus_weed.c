// SPDX-License-Identifier: AGPL-3.0-or-later
#include "rno4.h"

/* RNO4 runs the blue Venus Weed, the same behaviour RNO3 and CHI use, but its
   palette block and animation-set indices differ. Its four EInit records are
   also named after the blue variant rather than the generic names the shared
   header expects, so they are mapped here instead of renaming the records. */
#define BLUE
#define SPIKE_SPRITES D_us_801BE9C4
#define TENDRIL_COUNT 8
/* The shared Dart body increments clutIndex before adding this base, so the
   constant is one below the 0x235 immediate retail RNO4 emits. */
#define DART_CLUT_START 0x234
#define DEATH_CLUT 0x23A
#define PLANT_CLUT 0x244
#define SPIKE_CLUT_START 0x24E
#define SPIKE_CLUT_END 0x25C
#define GROWTH_SPEED 2

#define g_EInitVenusWeedRoot g_EInitBlueVenusWeed1
#define g_EInitVenusWeedFlower g_EInitBlueVenusWeed2
#define g_EInitVenusWeedTendril D_us_80180B9C
#define g_EInitVenusWeedDart D_us_80180BA8

/* RNO4's Venus Weed data is still part of the overlay's asm data blob, so the
   header must alias the retail tables instead of emitting its own copies. */
#define VENUS_WEED_DATA_EXTERN

#include "../e_venus_weed.h"
