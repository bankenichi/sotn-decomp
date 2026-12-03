// SPDX-License-Identifier: AGPL-3.0-or-later
#include "rbo6.h"

/* RBO6's retail UnkPrimHelper reads its zero rotation vector from the shared
   constant at D_us_8019D0AC, which unk_30D68's rodata already emits. Taking
   that symbol as the initializer keeps prim_helpers' own .rodata at zero
   bytes. A literal {0, 0, 0} here would add 8 bytes to .rodata and shift
   every text symbol in the overlay by 8, which is exactly what the first
   attempt at this shim did. */
extern SVECTOR D_us_8019D0AC;
#define PRIM_HELPER_ROT_INIT D_us_8019D0AC

#include "../../st/prim_helpers.h"
