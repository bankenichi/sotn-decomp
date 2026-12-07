// SPDX-License-Identifier: AGPL-3.0-or-later
#include "rno2.h"

/*
 * RNO2 keeps the prisoner's animation tables and its debug format string in
 * the overlay's generic data and rodata blobs. PRISONER_DATA_EXTERN aliases
 * those retail symbols instead of letting the shared header emit its own
 * copies, which would shift every later symbol in the overlay.
 */
#define PRISONER_DATA_EXTERN

/*
 * Declarations this translation unit needs but rno2.h does not carry.
 * D_us_801808BC is RNO2's shared environment initialiser (e_spikes.c aliases
 * it to g_EInitEnvironment), the primitive helpers live in the overlay's own
 * prim_helpers translation unit, and g_CurrentEntity is only declared locally
 * by the other RNO2 files that use it.
 */
extern EInit D_us_801808BC;
extern Entity* g_CurrentEntity;
extern Primitive* FindFirstUnkPrim(Primitive* prim);
extern Primitive* FindFirstUnkPrim2(Primitive* prim, u8 index);
void UnkPolyFunc2(Primitive* prim);
void UnkPolyFunc0(Primitive* prim);
void UnkPrimHelper(Primitive* prim);

/*
 * create_entity.c owns both spawn helpers for this overlay, so they are
 * declared here and never defined: including create_entity.h would emit a
 * second copy of every function in it and shift the whole overlay.
 */
void CreateEntityFromCurrentEntity(u16 entityId, Entity* entity);

/*
 * The secret-wall particle updater. The wall and the floor entity both walk
 * their primitive list and call this for every prim whose p3 bit 8 is set.
 *
 * The body is NO2's func_us_801B59C4 from e_secrets.c, and four edits separate
 * the two overlays:
 *
 * 1. Case 0 subtracts the fixed-point table entry from u0 instead of assigning
 *    it, so the horizontal speed the spawner left behind is preserved.
 * 2. Cases 1 and 4 also treat a particle that has fallen to screen row 0x101
 *    or lower as having hit the floor. RNO2's wall is mirrored, so its debris
 *    leaves through the bottom of the room rather than the top.
 * 3. Case 2 throws its particles to the right, so its first Random term is
 *    added rather than negated.
 * 4. Case 3 starts at -0xE000 rather than +0xE000 and the direction test that
 *    picks the mirrored tile is correspondingly inverted: u0 >= 0 selects
 *    index 17, u0 < 0 selects index 16.
 *
 * The velocity table and the s16 tpage adjustments are retail data in the
 * overlay's generic blob, so they stay extern. The table's two columns are
 * published under two labels four bytes apart: D_us_80180D58 is column 0 of
 * row 0 and D_us_80180D5C is column 1 of row 0. Declaring the pair as the
 * single two-dimensional table the source used makes the compiler emit the
 * second column as base plus four, which the linker resolves to the same
 * address without this translation unit emitting a second copy of the data.
 */
extern s32 D_us_80180D58[][2];
extern s16 D_us_80180DD8[];

void func_us_801AB9EC_from_bo0(Primitive* prim) {
    Collider collider;
    Entity* tempEntity;
    Primitive* prim2;
    s32 i;
    s16 posX;
    s16 posY;

    switch (prim->next->u2) {
    case 0:
        prim->tpage = 0xF;
        prim->clut = 0x33;
        if (prim->next->r3 % 2) {
            prim->u0 = prim->u2 = 0xB8;
            prim->u1 = prim->u3 = 0xA8;
        } else {
            prim->u0 = prim->u2 = 0xA8;
            prim->u1 = prim->u3 = 0xB8;
        }
        if ((prim->next->r3 % 4) < 2) {
            prim->v0 = prim->v1 = 0xC8;
            prim->v2 = prim->v3 = 0xD8;
        } else {
            prim->v0 = prim->v1 = 0xD8;
            prim->v2 = prim->v3 = 0xC8;
        }
        prim->priority = 0x68;
        prim->drawMode = DRAW_UNK02;
        LOW(prim->next->u0) -= D_us_80180D58[prim->next->r3][0];
        LOW(prim->next->r1) = D_us_80180D58[prim->next->r3][1];
        LOH(prim->next->r2) = LOH(prim->next->b2) = 0x10;
        prim->next->u2 = 1;
        if (prim->next->r3 > 7 && prim->next->r3 < 12) {
            LOH(prim->next->r2) = LOH(prim->next->b2) = 8;
            prim->next->u2 = 4;
        }
        break;

    case 1:
        LOW(prim->next->r1) += 0x800;
        if (prim->next->r3 > 11) {
            LOW(prim->next->r1) += 0x1000;
        }
        LOH(prim->next->tpage) += D_us_80180DD8[prim->next->r3];

        posX = prim->next->x1;
        posY = prim->next->y0;
        posY += 4;
        g_api.CheckCollision(posX, posY, &collider, 0);
        if ((collider.effects & EFFECT_SOLID) || posY > 0x100) {
            posY += collider.unk18;
            for (i = 0; i < 3; i++) {
                prim2 = g_CurrentEntity->ext.breakableNo2.unk7C;
                prim2 = FindFirstUnkPrim2(prim2, 2);
                if (prim2 != NULL) {
                    UnkPolyFunc2(prim2);
                    prim2->next->u2 = 2;
                    prim2->next->y0 = posY - 8;
                    if (prim->next->r3 < 12) {
                        prim2->next->x1 = posX + i * 4;
                    } else {
                        prim2->next->x1 = posX;
                        prim2->next->u2 = 3;
                    }
                }
            }
            UnkPolyFunc0(prim);
            return;
        }
        break;

    case 2:
        prim->tpage = 0xF;
        prim->clut = 0x33;
        prim->u0 = prim->u2 = 0xB8;
        prim->u1 = prim->u3 = 0xC8;
        prim->v0 = prim->v1 = 0xC8;
        prim->v2 = prim->v3 = 0xD8;
        prim->priority = 0x6A;
        prim->drawMode = DRAW_UNK02;
        LOW(prim->next->u0) = (Random() & 7) * 0x2800;
        LOW(prim->next->r1) = -0x18000 - ((Random() & 7) << 0xD);
        LOH(prim->next->r2) = LOH(prim->next->b2) = ((Random() & 3) * 2) + 8;
        prim->next->u2 = 4;
        break;

    case 3:
        prim->tpage = 0xF;
        prim->clut = 0x33;
        prim->u0 = prim->u2 = 0xB8;
        prim->u1 = prim->u3 = 0xC8;
        prim->v0 = prim->v1 = 0xC8;
        prim->v2 = prim->v3 = 0xD8;
        prim->priority = 0x6A;
        prim->drawMode = DRAW_UNK02;
        LOW(prim->next->u0) = -0xE000 - ((Random() & 7) << 0xE);
        LOW(prim->next->r1) = -0x18000 - ((Random() & 7) << 0xD);
        LOH(prim->next->r2) = LOH(prim->next->b2) = ((Random() & 3) * 2) + 8;
        if (LOW(prim->next->u0) < 0) {
            prim->next->r3 = 16;
        } else {
            prim->next->r3 = 17;
        }
        prim->next->u2 = 4;
        break;

    case 4:
        LOW(prim->next->r1) += 0x2000;
        if (prim->next->r3) {
            LOH(prim->next->tpage) += D_us_80180DD8[prim->next->r3];
        } else {
            LOH(prim->next->tpage) -= 0x40;
        }
        posX = prim->next->x1;
        posY = prim->next->y0;
        posY += LOH(prim->next->r2) / 2;
        g_api.CheckCollision(posX, posY, &collider, 0);
        if ((collider.effects & EFFECT_SOLID) || posY > 0x100) {
            prim->next->y0 += collider.unk18;
            LOW(prim->next->r1) = -LOW(prim->next->r1) / 2;
            if (LOW(prim->next->r1) > -0x4000) {
                tempEntity = AllocEntity(&g_Entities[224], &g_Entities[256]);
                if (tempEntity != NULL) {
                    CreateEntityFromCurrentEntity(
                        E_INTENSE_EXPLOSION, tempEntity);
                    tempEntity->posX.i.hi = posX;
                    tempEntity->posY.i.hi = posY;
                    tempEntity->params = 0x10;
                }
                UnkPolyFunc0(prim);
            }
        }
        break;
    }
    UnkPrimHelper(prim);
}

/*
 * RNO2's breakable secret wall. The body is NO2's func_us_801B5FB8 with four
 * overlay substitutions: the shared environment initialiser is a raw address,
 * the wall flag is RNO2_SECRET_WALL_OPEN (0x28), the retile tables are the D58
 * retail labels, and the quad pair is mirrored horizontally because RNO2 is
 * the inverted castle's NO2.
 *
 * Operand-level diff against the retail stub found exactly one real code
 * difference, the sign of the two x offsets, and the mirror is the whole of
 * it: NO2 starts the pair at posX - 0x11 and runs it right, RNO2 starts at
 * posX + 0x11 and runs it left. The debris loop below needs no change because
 * its offsets -8 and +8 are already symmetric.
 *
 * D_us_80180DFC (tile indices) and D_us_80180E10 (tiles) are retail data in
 * the generic blob, so they stay extern and are never emitted here.
 */
extern u16 D_us_80180DFC[];
extern u16 D_us_80180E10[];

void func_us_801B5FB8_from_no2(Entity* self) {
    Entity* tempEntity;
    Primitive* prim;
    s32 primIndex;
    s32 i;
    s32 tileIdx;

    FntPrint("timer %x\n", self->ext.breakableNo2.unk80);
    switch (self->step) {
    case 0:
        InitializeEntity(D_us_801808BC);
        self->animCurFrame = 0;
        if (g_CastleFlags[RNO2_SECRET_WALL_OPEN]) {
            for (i = 0; i < 10; i++) {
                tileIdx = D_us_80180DFC[i];
                g_Tilemap.fg[tileIdx] = D_us_80180E10[i];
            }
            DestroyEntity(self);
            return;
        }
        self->zPriority = 0xA8;
        self->hitboxState = 2;
        self->hitPoints = 0x7FFF;
        self->hitboxWidth = 0x10;
        self->hitboxHeight = 0x28;
        break;

    case 1:
        if (self->hitFlags) {
            PlaySfxPositional(SFX_WALL_DEBRIS_B);
            self->ext.breakableNo2.unk80 = 0x10;
            self->ext.breakableNo2.unk88++;
            self->step++;
        }
        if (self->ext.breakableNo2.unk88 == 3) {
            self->hitboxState = 0;
            self->step = 3;
        }
        break;

    case 2:
        if (self->ext.breakableNo2.unk88 == 1) {
            self->animCurFrame = 12;
        }
        if (self->ext.breakableNo2.unk88 == 2) {
            self->animCurFrame = 13;
        }
        if (!--self->ext.breakableNo2.unk80) {
            self->step--;
        }
        break;

    case 3:
        primIndex = g_api.AllocPrimitives(PRIM_GT4, 0x20);
        if (primIndex != -1) {
            self->flags |= FLAG_HAS_PRIMS;
            self->primIndex = primIndex;
            prim = &g_PrimBuf[primIndex];
            self->ext.breakableNo2.unk7C = prim;
            while (prim != NULL) {
                prim->drawMode = DRAW_HIDE;
                prim = prim->next;
            }
        } else {
            g_CastleFlags[RNO2_SECRET_WALL_OPEN] |= 1;
            g_api.RevealSecretPassageAtPlayerPositionOnMap(
                RNO2_SECRET_WALL_OPEN);
            for (i = 0; i < 10; i++) {
                tileIdx = D_us_80180DFC[i];
                g_Tilemap.fg[tileIdx] = D_us_80180E10[i];
            }
            DestroyEntity(self);
            return;
        }
        prim = self->ext.breakableNo2.unk7C;
        for (i = 0; i < 2; i++) {
            prim->tpage = 0xF;
            prim->clut = 0x21;
            prim->u0 = prim->u2 = 0x80;
            prim->u1 = prim->u3 = 0x97;
            prim->v0 = prim->v1 = 0xF0;
            prim->v2 = prim->v3 = 0xFF;
            prim->x0 = prim->x2 = self->posX.i.hi + 0x11;
            prim->x1 = prim->x3 = prim->x0 - 0x18;
            if (i != 0) {
                prim->y0 = prim->y1 = self->posY.i.hi + 0x10008;
            } else {
                prim->y0 = prim->y1 = self->posY.i.hi + 0xFFE8;
            }
            prim->y2 = prim->y3 = prim->y0 + 0x10;
            prim->priority = 0xA8;
            prim->drawMode = DRAW_UNK02;
            prim = prim->next;
        }
        self->ext.breakableNo2.unk80 = 0x20;
        self->step++;
        break;

    case 4:
        if (!--self->ext.breakableNo2.unk80) {
            self->step++;
        }
        break;

    case 5:
        self->animCurFrame = 0;
        g_CastleFlags[RNO2_SECRET_WALL_OPEN] |= 1;
        g_api.RevealSecretPassageAtPlayerPositionOnMap(RNO2_SECRET_WALL_OPEN);
        for (i = 0; i < 10; i++) {
            tileIdx = D_us_80180DFC[i];
            g_Tilemap.fg[tileIdx] = D_us_80180E10[i];
        }
        prim = self->ext.breakableNo2.unk7C;
        for (i = 0; i < 8; i++) {
            UnkPolyFunc2(prim);
            prim->next->x1 = self->posX.i.hi - 8 + ((i % 2) * 0x10);
            prim->next->y0 = self->posY.i.hi - 24 + ((i / 2) * 0x10);
            prim->next->r3 = i;
            prim = prim->next;
            prim = prim->next;
        }
        tempEntity = AllocEntity(&g_Entities[224], &g_Entities[256]);
        if (tempEntity != NULL) {
            CreateEntityFromEntity(E_EXPLOSION, self, tempEntity);
            tempEntity->posY.i.hi += 0x20;
            tempEntity->params = 0x13;
            tempEntity->params += 0xAA00;
        }
        for (i = 0; i < 8; i++) {
            tempEntity = AllocEntity(&g_Entities[224], &g_Entities[256]);
            if (tempEntity != NULL) {
                CreateEntityFromEntity(E_INTENSE_EXPLOSION, self, tempEntity);
                tempEntity->posX.i.hi += 0xF - (Random() & 0x1F);
                tempEntity->posY.i.hi += 0xF - (Random() & 0x1F);
                tempEntity->params = 0x10;
                tempEntity->params += 0xAA00;
            }
        }
        g_api.PlaySfx(SFX_WALL_DEBRIS_B);
        self->ext.breakableNo2.unk80 = 0x180;
        self->step++;
        break;

    case 6:
        prim = self->ext.breakableNo2.unk7C;
        while (prim != NULL) {
            if (prim->p3 & 8) {
                func_us_801AB9EC_from_bo0(prim);
            }
            prim = prim->next;
        }
        if (!--self->ext.breakableNo2.unk80) {
            g_CastleFlags[RNO2_SECRET_WALL_OPEN] |= 2;
            DestroyEntity(self);
        }
        break;
    }
}

/*
 * RNO2's secret wall. The body is BO0's func_us_801AC54C with two overlay
 * substitutions: the shared environment initialiser is a raw address here, and
 * the wall flag moved from NO2's 0x20 to RNO2's 0x28.
 */
void func_us_801AC54C_from_bo0(Entity* self) {
    Primitive* prim;
    s32 primIndex;
    s32 i;

    switch (self->step) {
    case 0:
        InitializeEntity(D_us_801808BC);
        self->hitboxState = 0;
        self->animCurFrame = 0;
        break;

    case 1:
        if (g_CastleFlags[RNO2_SECRET_WALL_OPEN] & 2) {
            DestroyEntity(self);
            return;
        }
        if (g_CastleFlags[RNO2_SECRET_WALL_OPEN]) {
            g_CastleFlags[RNO2_SECRET_WALL_OPEN] |= 2;
        }
        primIndex = g_api.AllocPrimitives(PRIM_GT4, 8);
        if (primIndex != -1) {
            self->flags |= FLAG_HAS_PRIMS;
            self->primIndex = primIndex;
            prim = &g_PrimBuf[primIndex];
            self->ext.breakableNo2.unk7C = prim;
            while (prim != NULL) {
                prim->drawMode = DRAW_HIDE;
                prim = prim->next;
            }
        } else {
            DestroyEntity(self);
            return;
        }
        prim = self->ext.breakableNo2.unk7C;
        for (i = 0; i < 4; i++) {
            UnkPolyFunc2(prim);
            prim->next->x1 = self->posX.i.hi;
            prim->next->y0 = self->posY.i.hi;
            prim->next->r3 = i + 8;
            prim = prim->next;
            prim = prim->next;
        }
        self->step++;
        break;

    case 2:
        i = 1;
        prim = self->ext.breakableNo2.unk7C;
        while (prim != NULL) {
            if (prim->p3 & 8) {
                i = 0;
                func_us_801AB9EC_from_bo0(prim);
            }
            prim = prim->next;
        }
        if (i != 0) {
            DestroyEntity(self);
            return;
        }
        break;
    }
}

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



/*
 * RNO2's secret floor. The body is NO2's func_us_801B68EC with five overlay
 * substitutions: the shared environment initialiser is a raw address here, the
 * flag moved from NO2's 0x21 to RNO2's 0x29, the retile tables are the D58
 * retail labels rather than NO2's local statics, the destructible block has
 * 0x10 hit points instead of 0x80, and the two primitive helpers resolve to
 * this translation unit's own functions.
 *
 * RNO2 rotates the table order relative to NO2: 0x80180E24 holds the tile
 * indices, 0x80180E34 the tiles while the floor is intact, and 0x80180E44 the
 * tiles once it is open. They are retail data, so emitting copies here would
 * append bytes to .data and shift every later symbol in the overlay.
 *
 * e_prisoner.h, included below, reuses the 0x80180E44 name as a macro for a
 * prisoner animation offset. Keep these declarations and every use above that
 * include so the two meanings never meet.
 */
extern u16 D_us_80180E24[];
extern u16 D_us_80180E34[];
extern u16 D_us_80180E44[];

void func_us_801B68EC_from_no2(Entity* self) {
    Entity* tempEntity;
    Primitive* prim;
    s32 primIndex;
    s32 i;
    s32 tileIdx;

    switch (self->step) {
    case 0:
        InitializeEntity(D_us_801808BC);
        self->animCurFrame = 0;
        self->drawFlags |= ENTITY_ROTATE;
        self->rotate = 0xC00;
        if (g_CastleFlags[RNO2_SECRET_FLOOR_OPEN]) {
            for (i = 0; i < 8; i++) {
                tileIdx = D_us_80180E24[i];
                g_Tilemap.fg[tileIdx] = D_us_80180E44[i];
            }
            DestroyEntity(self);
            return;
        }
        for (i = 0; i < 8; i++) {
            tileIdx = D_us_80180E24[i];
            g_Tilemap.fg[tileIdx] = D_us_80180E34[i];
        }
        self->hitboxState = 2;
        self->hitPoints = 0x10;
        self->hitboxWidth = 0x10;
        self->hitboxHeight = 0x28;
        primIndex = g_api.func_800EDB58(PRIM_TILE_ALT, 0x1E);
        if (primIndex != -1) {
            self->flags |= FLAG_HAS_PRIMS;
            self->primIndex = primIndex;
            prim = &g_PrimBuf[primIndex];
            self->ext.breakableNo2.unk7C = prim;
            while (prim != NULL) {
                prim->drawMode = DRAW_HIDE;
                prim->priority = 0x68;
                self->ext.breakableNo2.unk84 = prim;
                prim = prim->next;
            }
        } else {
            DestroyEntity(self);
        }
        break;

    case 1:
        if (self->hitFlags) {
            for (i = 0; i < 0x10; i++) {
                prim = self->ext.breakableNo2.unk7C;
                prim = FindFirstUnkPrim(prim);
                if (prim != NULL) {
                    prim->p3 = 1;
                }
            }
        }
        prim = self->ext.breakableNo2.unk7C;
        while (prim != NULL) {
            if (prim->p3) {
                func_us_801AC73C_from_bo0(prim);
            }
            prim = prim->next;
        }
        prim = self->ext.breakableNo2.unk84;
        prim->x0 = prim->y0 = 0;
        prim->u0 = 0;
        prim->drawMode = DRAW_UNK02;
        if (self->flags & FLAG_DEAD) {
            self->animCurFrame = 0;
            self->step++;
        }
        break;

    case 2:
        primIndex = self->primIndex;
        g_api.FreePrimitives(primIndex);
        self->flags &= ~FLAG_HAS_PRIMS;
        g_CastleFlags[RNO2_SECRET_FLOOR_OPEN] = 1;
        g_api.RevealSecretPassageAtPlayerPositionOnMap(RNO2_SECRET_FLOOR_OPEN);
        for (i = 0; i < 8; i++) {
            tileIdx = D_us_80180E24[i];
            g_Tilemap.fg[tileIdx] = D_us_80180E44[i];
        }
        primIndex = g_api.AllocPrimitives(PRIM_GT4, 0x18);
        if (primIndex != -1) {
            self->flags |= FLAG_HAS_PRIMS;
            self->primIndex = primIndex;
            prim = &g_PrimBuf[primIndex];
            self->ext.breakableNo2.unk7C = prim;
            while (prim != NULL) {
                prim->drawMode = DRAW_HIDE;
                prim = prim->next;
            }
        } else {
            DestroyEntity(self);
            return;
        }
        prim = self->ext.breakableNo2.unk7C;
        for (i = 0; i < 4; i++) {
            UnkPolyFunc2(prim);
            prim->next->x1 = self->posX.i.hi - 8 + ((i % 2) * 0x10);
            prim->next->y0 = self->posY.i.hi + ((i / 2) * 0x10);
            prim->next->r3 = i + 0xC;
            prim = prim->next;
            prim = prim->next;
        }
        tempEntity = AllocEntity(&g_Entities[224], &g_Entities[256]);
        if (tempEntity != NULL) {
            CreateEntityFromEntity(E_EXPLOSION, self, tempEntity);
            tempEntity->posY.i.hi += 0x20;
            tempEntity->params = 0x13;
            tempEntity->params += 0xAA00;
        }
        for (i = 0; i < 8; i++) {
            tempEntity = AllocEntity(&g_Entities[224], &g_Entities[256]);
            if (tempEntity != NULL) {
                CreateEntityFromEntity(E_INTENSE_EXPLOSION, self, tempEntity);
                tempEntity->posX.i.hi += 0xF - (Random() & 0x1F);
                tempEntity->posY.i.hi += (Random() & 0x1F);
                tempEntity->params = 0x10;
                tempEntity->params += 0xAA00;
            }
        }
        g_api.PlaySfx(SFX_WALL_DEBRIS_B);
        self->step++;
        break;

    case 3:
        i = 1;
        prim = self->ext.breakableNo2.unk7C;
        while (prim != NULL) {
            if (prim->p3 & 8) {
                i = 0;
                func_us_801AB9EC_from_bo0(prim);
            }
            prim = prim->next;
        }
        if (i != 0) {
            DestroyEntity(self);
            return;
        }
        break;
    }
}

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
