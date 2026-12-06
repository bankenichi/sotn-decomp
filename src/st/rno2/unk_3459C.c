// SPDX-License-Identifier: AGPL-3.0-or-later
#include "rno2.h"

/*
 * RNO2 keeps the prisoner's animation tables and its debug format string in
 * the overlay's generic data and rodata blobs. PRISONER_DATA_EXTERN aliases
 * those retail symbols instead of letting the shared header emit its own
 * copies, which would shift every later symbol in the overlay.
 */
#define PRISONER_DATA_EXTERN

INCLUDE_ASM("st/rno2/nonmatchings/unk_3459C", func_us_801AB9EC_from_bo0);

INCLUDE_ASM("st/rno2/nonmatchings/unk_3459C", func_us_801B5FB8_from_no2);

INCLUDE_ASM("st/rno2/nonmatchings/unk_3459C", func_us_801AC54C_from_bo0);

/* Declarations injected by the worker: used by the candidate
   below and absent from this file. Copied verbatim from the
   tree, same overlay or a shared header, never another
   overlay's. */
extern Entity* g_CurrentEntity;

static void func_us_801AC73C_from_bo0(Primitive* prim) {
    s32 x, y;

    if (!prim->g3) {
        prim->u0 = 1;
        prim->v0 = 1;
        prim->r0 = 0x80;
        prim->g0 = 0x80;
        prim->b0 = 0xC0;
        prim->drawMode = DRAW_UNK02;
        prim->x0 = g_CurrentEntity->posX.i.hi;
        prim->y0 = g_CurrentEntity->posY.i.hi + 8;
        prim->x1 = 0;
        prim->y1 = 0;
        LOW(prim->x2) = 0x7000 - ((Random() & 7) << 0xD);
        LOW(prim->x3) = 0x7000 - ((Random() & 7) << 0xD);
        prim->g3 = 1;
        prim->r3 = 0x20;
    }
#ifdef VERSION_US
    x = (prim->x0 << 0x10) + (u16)prim->x1;
#else
    x = (prim->x0 << 0x10) + prim->x1;
#endif
    x += LOW(prim->x2);
    prim->x0 = HIHU(x);
    prim->x1 = LOHU(x);
#ifdef VERSION_US
    y = (prim->y0 << 0x10) + (u16)prim->y1;
#else
    y = (prim->y0 << 0x10) + prim->y1;
#endif
    y += LOW(prim->x3);
    prim->y0 = HIH(y);
    prim->y1 = LOH(y);
    LOW(prim->x3) += 0x2000;
    prim->r3 -= 1;
    if (!prim->r3) {
        prim->g3 = 0;
        prim->drawMode = DRAW_HIDE;
        prim->p3 = 0;
    }
}



INCLUDE_ASM("st/rno2/nonmatchings/unk_3459C", func_us_801B68EC_from_no2);

/* The debug format string and its alignment padding are retail rodata, not
   compiler output: emitting the literal here would put it at the front of the
   object's .rodata and move the preceding functions' tables. */
INCLUDE_RODATA("st/rno2/nonmatchings/unk_3459C", D_us_801B1C90);

#include "../e_prisoner.h"

/*
 * RNO2's sealed door is the NO2 variant: three primitives, PlaySfxVolPan, and
 * no jewel message box. Its UV and tile tables are the tail of the generic
 * data blob at 0x80180EB8, so SEALED_DOOR_DATA_EXTERN aliases the D58 labels
 * instead of emitting copies. The alternate-door CLUT is 0x200 here where NO2
 * uses 0x21B.
 *
 * The helper and the body must stay in this order: retail places them at
 * 0x801B5EE4 and 0x801B5F5C, back to back after EntityPrisoner.
 */
#define SEALED_DOOR_DATA_EXTERN
#define SEALED_DOOR_ALT_CLUT 0x200
#include "../e_sealed_door_no2.h"
