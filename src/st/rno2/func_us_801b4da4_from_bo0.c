// SPDX-License-Identifier: AGPL-3.0-or-later
#include "rno2.h"

/* RNO2 entity E_UNK_1D, the house shader.

   This body is structurally the same as the NO2 and BO0 body in
   ../no2_unk_34DA4.h, but it is NOT the same source: the three translucent
   quads carry RNO2-specific texture coordinates and vertex offsets. It cannot
   be expressed as an override of that header without parameterising half the
   function, so it lives here as its own translation unit. The differences from
   the NO2 body are:

     1. The clip rectangle is not a local aggregate. Retail copies it from
        D_us_801B1C4C, the first eight bytes of the e_spikes rodata segment, so
        the RECT has to be an extern symbol here. Emitting a local copy would
        add eight bytes of rodata and shift every later RNO2 rodata symbol.
     2. The prim and env allocators are called as g_api.func_800EDB58 and
        g_api.func_800EDB08, exactly as in the NO2 body. The expected object
        names the splat aliases g_api_func_800EDB58 (0x8003C7E0) and
        g_api_func_800EDB08 (0x8003C7FC), which sit at +0x6C and +0x88 from
        g_api. The two spellings link to the same addresses, but only the
        struct-field form reproduces retail's instruction schedule: the alias
        form is four bytes short and shifts every later symbol.
     3. The object diff against expected/ is therefore relocation-only. That
        object is reassembled retail assembly, so it carries splat's alias
        names; it is not evidence that the original source used them. Judge
        this function by the linked RNO2.BIN checksum.
     4. Quads 5, 6 and 7 use different colour and texture constants.

   The extern RECT is owned by src/st/rno2/e_spikes.c through INCLUDE_RODATA,
   so no copy may be emitted from this TU. */

extern RECT D_us_801B1C4C;

void func_us_801B4DA4_from_bo0(Entity* self) {
    DRAWENV draw;
    DR_ENV* dr_env;
    Primitive* prim;
    s32 i;
    s32 primIndex;
    u8 flag;

    RECT rect = D_us_801B1C4C;

    switch (self->step) {
    case 0:
        InitializeEntity(g_EInitSpawner);
        primIndex = g_api.func_800EDB58(PRIM_GT4, 8);
        if (primIndex != -1) {
            self->flags |= FLAG_HAS_PRIMS;
            self->primIndex = primIndex;
            prim = &g_PrimBuf[primIndex];
            dr_env = g_api.func_800EDB08((POLY_GT4*)prim);
            if (dr_env == NULL) {
                DestroyEntity(self);
                return;
            }
            prim->type = PRIM_ENV;
            prim->priority = 0x13F;
            prim->drawMode = DRAW_HIDE;
            prim = prim->next;
            dr_env = g_api.func_800EDB08((POLY_GT4*)prim);
            if (dr_env == NULL) {
                DestroyEntity(self);
                return;
            }
            prim->type = PRIM_ENV;
            prim->priority = 0x141;
            prim->drawMode = DRAW_UNK_800;
            prim = prim->next;
            self->ext.prim = prim;
            while (prim != NULL) {
                prim->drawMode = DRAW_HIDE;
                prim = prim->next;
            }
        } else {
            DestroyEntity(self);
        }
        break;

    case 1:
        prim = &g_PrimBuf[self->primIndex];
        draw = g_CurrentBuffer->draw;
        if (draw.ofs[0] == 0) {
            flag = 0;
        } else {
            flag = 1;
        }
        draw.isbg = 1;
        draw.r0 = 0;
        draw.g0 = 0;
        draw.b0 = 0;
        draw.dtd = 1;
        draw.clip = rect;
        draw.ofs[0] = 0;
        draw.ofs[1] = 0x100;
        dr_env = *(DR_ENV**)&prim->r1;
        SetDrawEnv(dr_env, &draw);
        prim->drawMode = DRAW_DEFAULT;
        prim = prim->next;
        prim = self->ext.prim;

        for (i = 2; i >= 0; i--) {
            prim->type = PRIM_GT4;
            prim->tpage = 0x110;
            prim->u0 = prim->u2 = 0;
            prim->u1 = prim->u3 = prim->u0 + 0x28;
            prim->v0 = prim->v1 = 0;
            prim->v2 = prim->v3 = prim->v0 + 0x28;
            prim->x0 = prim->x2 = i * 0xA;
            prim->x1 = prim->x3 = prim->x0 + (0x50 - (i * 0x14));
            prim->y0 = prim->y1 = (i * 0xA) + 0x40;
            prim->y2 = prim->y3 = prim->y0 + (0x50 - (i * 0x14));
            prim->r0 = prim->g0 = prim->b0 = 0xFF;
            LOW(prim->r1) = LOW(prim->r0);
            LOW(prim->r2) = LOW(prim->r0);
            LOW(prim->r3) = LOW(prim->r0);
            prim->priority = 0x140;
            prim->drawMode = DRAW_TPAGE2 | DRAW_TPAGE | DRAW_TRANSP;
            if (i == 0) {
                prim->drawMode = DRAW_DEFAULT;
            }
            prim->drawMode |= DRAW_COLORS;
            prim = prim->next;
        }

        prim->type = PRIM_GT4;
        prim->tpage = 0x1A;
        prim->clut = PAL_FILL_WHITE;
        prim->u0 = prim->u2 = 0x10;
        prim->u1 = prim->u3 = 0x20;
        prim->v0 = prim->v1 = 0xD0;
        prim->v2 = prim->v3 = 0xE0;
        prim->x0 = prim->x2 = 0;
        prim->x1 = prim->x3 = 0x28;
        prim->y0 = prim->y1 = 0;
        prim->y2 = prim->y3 = 0x28;
        prim->r0 = 0x48;
        prim->g0 = 0x30;
        prim->b0 = 0x48;
        LOW(prim->r1) = LOW(prim->r0);
        LOW(prim->r2) = LOW(prim->r0);
        LOW(prim->r3) = LOW(prim->r0);
        prim->priority = 0x140;
        prim->drawMode = DRAW_UNK_40 | DRAW_TPAGE | DRAW_COLORS | DRAW_TRANSP;

        prim = prim->next;
        prim->type = PRIM_GT4;
        if (flag) {
            prim->tpage = 0x104;
        } else {
            prim->tpage = 0x100;
        }
        prim->u0 = prim->u2 = 0x49;
        prim->u1 = prim->u3 = 0x71;
        prim->v0 = prim->v1 = 0x97;
        prim->v2 = prim->v3 = 0xBF;
        prim->x0 = prim->x2 = 0;
        prim->x1 = prim->x3 = 0x28;
        prim->y0 = prim->y1 = 0;
        prim->y2 = prim->y3 = 0x28;
        prim->priority = 0x140;
        prim->drawMode = DRAW_DEFAULT;

        prim = prim->next;
        prim->type = PRIM_GT4;
        prim->tpage = 0x110;
        prim->u0 = prim->u2 = 4;
        prim->u1 = prim->u3 = 0x4C;
        prim->v0 = prim->v1 = 0x44;
        prim->v2 = prim->v3 = 0x8C;
        prim->x0 = prim->x2 = 0x39;
        prim->x1 = prim->x3 = 0x81;
        prim->y0 = prim->y1 = 0x87;
        prim->y2 = prim->y3 = 0xCF;
        prim->r0 = 0x10;
        prim->g0 = 8;
        prim->b0 = 0x10;
        LOW(prim->r1) = LOW(prim->r0);
        LOW(prim->r2) = LOW(prim->r0);
        LOW(prim->r3) = LOW(prim->r0);
        prim->priority = 0x142;
        prim->drawMode = DRAW_DITHERING | DRAW_TPAGE2 | DRAW_TPAGE |
                         DRAW_COLORS | DRAW_TRANSP;
        break;
    }
}
