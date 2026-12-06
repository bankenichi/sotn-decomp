// SPDX-License-Identifier: AGPL-3.0-or-later

#ifdef VERSION_PSP
extern s32 E_ID(PRISONER);
#endif

#if defined(PRISONER_DATA_EXTERN)
/*
 * RNO2's prisoner tables live in the overlay's generic data blob instead of a
 * .data subsegment owned by this translation unit. Emitting the header's
 * statics here would append their bytes to .data and shift every later data,
 * rodata and text symbol in the overlay.
 *
 * The whole table set is contiguous in retail, and RNO2 places it 0x10 bytes
 * after NO2's addresses. Alias the first retail label and spell the body's
 * names as fixed offsets so no alias expands into another alias.
 */
extern u8 D_us_80180E54[];
#define D_us_80180E44 (D_us_80180E54 + 0x00)
#define D_us_80180E58 (D_us_80180E54 + 0x14)
#define D_us_80180E60 (D_us_80180E54 + 0x1C)
#define D_us_80180E68 (D_us_80180E54 + 0x24)
#define D_us_80180E7C (D_us_80180E54 + 0x38)
#define D_us_80180E84 (D_us_80180E54 + 0x40)
#define D_us_80180E8C (D_us_80180E54 + 0x48)
#define D_us_80180E94 (D_us_80180E54 + 0x50)

extern EInit D_us_801808C8;
#define g_EInitPrisoner D_us_801808C8

extern char D_us_801B1C90[];
#else
static u8 D_us_80180E44[] = {
    16, 2, 16, 3, 16, 4, 16, 5, 16, 6, 16, 7, 16, 8, 16, 9, 0, 0};
static u8 D_us_80180E58[] = {8, 10, 8, 11, 0, 0};
static u8 D_us_80180E60[] = {8, 12, 8, 13, 0, 0};
static u8 D_us_80180E68[] = {64, 1,  14, 14, 14, 15, 14, 16, 14, 17,
                             14, 18, 14, 19, 14, 20, 64, 21, -1, 0};
static u8 D_us_80180E7C[] = {4, 21, 8, 18, 48, 16, -1, 0};
static u8 D_us_80180E84[] = {14, 18, 4, 21, -1, 0};
static u8 D_us_80180E8C[] = {3, 15, 3, 14, -1, 0};
static u8 D_us_80180E94[] = {
    14, 22, 14, 23, 14, 24, 14, 25, 14, 26, 14, 27, 14, 28, 14, 29, 0, 0};

extern EInit g_EInitPrisoner;
#endif

/*
 * RNO2 dispatches through an explicit four-byte-aligned table instead of a
 * compiler-generated switch table; see the layout note in EntityPrisoner.
 */
#if defined(PRISONER_DATA_EXTERN)
#define PRISONER_CASE(n) case_##n
#define PRISONER_BREAK goto case_end
#else
#define PRISONER_CASE(n) case n
#define PRISONER_BREAK break
#endif

void EntityPrisoner(Entity* self) {
    Entity* tempEntity;
    u8 rand;
#if defined(PRISONER_DATA_EXTERN)
    u16 step;
    /*
     * CODEGEN: RNO2's rodata section begins at 0x801B1C54, which is four mod
     * eight, and retail's dispatch table sits four-byte aligned at
     * 0x801B1CA0. A compiler-generated switch table is always eight-byte
     * aligned, so it would land four bytes late, push the sealed door's table
     * eight bytes late, and shift every following symbol in the overlay. The
     * explicit four-byte-aligned table keeps the retail section layout.
     */
    static void* const jtbl[] ALIGNED4 = {
        &&case_0,  &&case_1,  &&case_2,  &&case_3,  &&case_4,
        &&case_5,  &&case_6,  &&case_end, &&case_8, &&case_end,
        &&case_end, &&case_end, &&case_end, &&case_end, &&case_end,
        &&case_end, &&case_16,
    };
#endif

    tempEntity = self + 1;
#if defined(PRISONER_DATA_EXTERN)
    step = self->step;
    if (step >= 0x11) {
        goto case_end;
    }
    goto *jtbl[step];
#else
    switch (self->step) {
#endif
    PRISONER_CASE(0):
        InitializeEntity(g_EInitPrisoner);
        self->animCurFrame = 0;
        self->zPriority = 0x1E;
        if (self->params & 1) {
            self->palette++;
        }
        if ((self->params & 0x10) == 0) {
            tempEntity = self + 1;
            CreateEntityFromEntity(E_ID(PRISONER), self, tempEntity);
            tempEntity->params = self->params + 0x10;
            self->step = 1;
            return;
        }
        self->blendMode = BLEND_TRANSP | BLEND_SUB;
        self->drawFlags |= ENTITY_OPACITY;
        self->opacity = 0x80;
        self->zPriority += 1;
        self->step = 8;
        PRISONER_BREAK;

    PRISONER_CASE(1):
        if (GetDistanceToPlayerX() < 0x40) {
            if (self->ext.prisoner.unk80) {
                rand = Random() & 0xF;
            } else {
                rand = Random() & 1;
            }
            if (!rand) {
                self->ext.prisoner.unk80 |= 1;
                self->ext.prisoner.unk84 = (Random() & 3) * 7;
                if (Random() & 1) {
                    self->ext.prisoner.unk84 = -self->ext.prisoner.unk84;
                }
                self->posX.i.hi += self->ext.prisoner.unk84;
                self->step++;
            } else {
                self->step = 6;
            }
        }
        self->animCurFrame = 0;
        tempEntity->animCurFrame = 0;
        PRISONER_BREAK;

    PRISONER_CASE(2):
        AnimateEntity(D_us_80180E44, self);
        tempEntity->animCurFrame = self->animCurFrame;
        tempEntity->opacity -= 1;
        if (!tempEntity->opacity) {
            SetStep(3);
        }
        PRISONER_BREAK;

    PRISONER_CASE(3):
#ifndef BOSS_IS_BO0
        if (!AnimateEntity(D_us_80180E58, self)) {
            PlaySfxPositional(SFX_DUNGEON_PRISONER_RATTLE);
        }
#else // BOSS_IS_BO0
        AnimateEntity(D_us_80180E58, self);
#endif
        tempEntity->animCurFrame = self->animCurFrame + 2;
        tempEntity->zPriority = 0x6A;
        tempEntity->blendMode = BLEND_NO;
        tempEntity->drawFlags = ENTITY_DEFAULT;
        if (GetDistanceToPlayerX() > 0x40) {
            tempEntity->blendMode = BLEND_TRANSP | BLEND_SUB;
            tempEntity->drawFlags |= ENTITY_OPACITY;
            tempEntity->zPriority = self->zPriority + 1;
            SetStep(4);
        }
        PRISONER_BREAK;

    PRISONER_CASE(4):
        switch (self->step_s) {
        case 0:
            if (!AnimateEntity(D_us_80180E68, self)) {
                if (Random() & 1) {
                    SetStep(5);
                } else {
                    SetSubStep(1);
                }
            }
            break;

        case 1:
            if (!AnimateEntity(D_us_80180E7C, self)) {
                if (GetDistanceToPlayerX() < 0x40) {
                    SetSubStep(2);
                } else {
                    SetSubStep(3);
                }
            }
            break;

        case 2:
            if (!AnimateEntity(D_us_80180E8C, self)) {
                SetStep(3);
            }
            break;

        case 3:
            if (!AnimateEntity(D_us_80180E84, self)) {
                SetStep(5);
            }
            break;
        }
        tempEntity->animCurFrame = 0;
        PRISONER_BREAK;

    PRISONER_CASE(5):
        AnimateEntity(D_us_80180E94, self);
        tempEntity->animCurFrame = self->animCurFrame;
        tempEntity->opacity++;
        if (tempEntity->opacity > 0x80) {
            self->posX.i.hi -= self->ext.prisoner.unk84;
            SetStep(1);
        }
        PRISONER_BREAK;

    PRISONER_CASE(6):
        self->animCurFrame = 0;
        tempEntity->animCurFrame = 0;
        if (GetDistanceToPlayerX() > 0x40) {
            self->step = 1;
        }
        PRISONER_BREAK;

    PRISONER_CASE(8):
        tempEntity = self - 1;
        self->posX.i.hi = tempEntity->posX.i.hi;
        self->posY.i.hi = tempEntity->posY.i.hi;
        PRISONER_BREAK;

    PRISONER_CASE(16):
#if defined(PRISONER_DATA_EXTERN)
    /*
     * The pad2 debug block ends its guards with unqualified break statements.
     * In the switch build they leave the switch; here the do-while gives them
     * the same destination, which is case_end. The loop runs once because its
     * condition is false.
     */
    do {
#define PAD2_ANIM_DEBUG_FORMAT D_us_801B1C90
#endif
#include "pad2_anim_debug.h"
#if defined(PRISONER_DATA_EXTERN)
#undef PAD2_ANIM_DEBUG_FORMAT
    } while (0);
case_end:
    ;
#else
    }
#endif
}

#undef PRISONER_CASE
#undef PRISONER_BREAK
