// SPDX-License-Identifier: AGPL-3.0-or-later
#include "rno2.h"

#define CANDELABRA_HIT_SFX SFX_CANDLE_HIT_WHOOSH_B
#define BREAKABLE_HIT_SFX SFX_SMALL_FLAME_IGNITE
#define OVL_BREAKABLE_ANIMSET ANIMSET_OVL(9)

enum BreakableTypes {
    CANDELABRA_WALL_DOUBLE,
    NONE,
    CANDELABRA_TALL,
    CANDELABRA_SHORT,
    CANDELABRA_TABLE,
    BRAZIER,
    CANDELABRA_WALL_TRIPLE,
    URN,
    JUG,
    BUST,
};

enum BreakableDebrisSteps {
    INIT,
    UPDATE,
    DEBRIS_NOP = 256,
};

/* RNO2 keeps the breakable tables in the shared data blob at 0x80180A64, not
   in this translation unit: the splat config assigns only the 10-entry switch
   table to unk_322E4's rodata. Declaring the tables extern instead of copying
   upstream's static definitions keeps their addresses and this TU's 40-byte
   rodata segment unchanged. The comments name upstream's table names. */
extern EInit g_EInitBreakable;
extern EInit g_EInitInteractable;
extern EInit g_EInitParticle;
extern AnimateEntityFrame* D_us_80180AC0[]; // animations
extern u8 D_us_80180AE8[];                  // hitbox_heights
extern u8 D_us_80180AF4[];                  // explosion_types
extern u16 D_us_80180B00[];                 // palettes
extern u16 D_us_80180B14[];                 // anim_sets
extern u16 D_us_80180B28[];                 // unk_5A
extern u8 D_us_80180B3C[];                  // blend_modes
extern s16 D_us_80180B48[];                 // hitbox_offsets_y
extern s16 D_us_80180B60[];                 // candelabra_debris_offsets_y

void EntityBreakable(Entity* self) {
    Entity* entity;
    s16* debrisOffsetsY;
    u16 breakableType;
    s32 debrisIndex;
    s32 debrisCount;
    s16 posY;

    breakableType = self->params >> 12;
    if (!self->step) {
        InitializeEntity(g_EInitBreakable);
        self->zPriority = g_unkGraphicsStruct.g_zEntityCenter - 20;
        self->blendMode = D_us_80180B3C[breakableType];
        self->hitboxHeight = D_us_80180AE8[breakableType];
        self->animSet = D_us_80180B14[breakableType];
        self->unk5A = D_us_80180B28[breakableType];
        self->palette = D_us_80180B00[breakableType];
#ifdef INVERTED_STAGE
        self->hitboxOffY = -D_us_80180B48[breakableType];
#else
        self->hitboxOffY = D_us_80180B48[breakableType];
#endif
        if (!breakableType) {
            self->drawFlags = ENTITY_ROTATE;
            self->rotate = ROT(180);
        }
    }

    AnimateEntity(D_us_80180AC0[breakableType], self);
    if (self->hitParams) {
        entity = AllocEntity(&g_Entities[224], &g_Entities[256]);
        if (entity != NULL) {
            CreateEntityFromCurrentEntity(E_EXPLOSION, entity);
            entity->params = D_us_80180AF4[breakableType];
        }
        switch (breakableType) {
        case CANDELABRA_WALL_DOUBLE:
            self->drawFlags = ENTITY_DEFAULT;
            self->rotate = ROT(0);
            g_api.PlaySfx(SFX_CANDLE_HIT);
            break;
        case CANDELABRA_TALL:
        case CANDELABRA_SHORT:
            self->facingLeft = GetSideToPlayer() & 1;
#ifdef INVERTED_STAGE
            posY = self->posY.i.hi + 40;
#else
            posY = self->posY.i.hi - 40;
#endif
            if (breakableType == CANDELABRA_TALL) {
                debrisCount = 4;
            } else {
                debrisCount = 3;
            }
            debrisOffsetsY = D_us_80180B60;
            if (breakableType == CANDELABRA_SHORT) {
                debrisOffsetsY += 5;
            }
            for (debrisIndex = 0; debrisIndex < debrisCount; debrisIndex++) {
                entity = AllocEntity(&g_Entities[224], &g_Entities[256]);
                if (entity != NULL) {
                    CreateEntityFromEntity(
                        E_ID(BREAKABLE_DEBRIS), self, entity);
                    entity->posY.i.hi = posY;
                    entity->params = debrisOffsetsY[debrisIndex];
                    entity->facingLeft = self->facingLeft;
                }
                entity = AllocEntity(&g_Entities[224], &g_Entities[256]);
                if (entity != NULL) {
                    CreateEntityFromEntity(E_EXPLOSION, self, entity);
                    entity->posY.i.hi = posY;
                    entity->params = EXPLOSION_SMALL;
                }
#ifdef INVERTED_STAGE
                posY -= 16;
#else
                posY += 16;
#endif
            }
            g_api.PlaySfx(CANDELABRA_HIT_SFX);
            break;
        case BUST:
            entity = AllocEntity(&g_Entities[160], &g_Entities[192]);
            if (entity != NULL) {
                CreateEntityFromCurrentEntity(E_ID(BREAKABLE_DEBRIS), entity);
                entity->params = 256;
            }
            g_api.PlaySfx(SFX_GLASS_BREAK_E);
#if defined(STAGE_IS_TOP) || defined(STAGE_IS_RTOP) || defined(STAGE_IS_RNO2)
            entity = AllocEntity(&g_Entities[160], &g_Entities[192]);
            if (entity != NULL) {
                CreateEntityFromEntity(E_PERSISTENT_ITEM_DROP, self, entity);
                entity->params = self->params & 0x1FF;
            }
            PreventEntityFromRespawning(self);
            DestroyEntity(self);
            return;
#endif
            break;
        case URN:
            g_api.PlaySfx(SFX_GLASS_BREAK_E);
            entity = AllocEntity(&g_Entities[160], &g_Entities[192]);
            if (entity != NULL) {
                CreateEntityFromEntity(E_PERSISTENT_ITEM_DROP, self, entity);
                entity->params = self->params & 0x1FF;
            }
            PreventEntityFromRespawning(self);
            DestroyEntity(self);
            return;
        case JUG:
            g_api.PlaySfx(SFX_GLASS_BREAK_E);
            entity = AllocEntity(&g_Entities[160], &g_Entities[192]);
            if (entity != NULL) {
                CreateEntityFromEntity(E_PERSISTENT_ITEM_DROP, self, entity);
#ifdef STAGE_IS_NO1
                entity->params = 3; // item drop index
#else
                entity->params = self->params & 0x1FF;
#endif
            }
            PreventEntityFromRespawning(self);
            DestroyEntity(self);
            return;
        default:
            g_api.PlaySfx(SFX_CANDLE_HIT);
            break;
        }
        ReplaceBreakableWithItemDrop(self);
    }
}

void EntityBreakableDebris(Entity* self) {
    Collider collider;
    Entity* explosion;
    Primitive* prim;
    s32 primIndex;
    s16 posX, posY;

    switch (self->step) {
    case INIT:
        // Always applies to the bust
        // Applies to the urn and jug if they have params & 0x1FF
        // Doesn't apply to any others
        if (self->params & 256) {
            InitializeEntity(g_EInitInteractable);
            self->animSet = OVL_BREAKABLE_ANIMSET;
            self->unk5A = 91;
            self->palette = PAL_BREAKABLE;
            self->animCurFrame = 21;
            self->zPriority = 106;
            self->step = DEBRIS_NOP; // No case defined, resulting in nop
            return;
        } else {
            InitializeEntity(g_EInitParticle);
            primIndex = g_api.AllocPrimitives(PRIM_GT4, 2);
            if (primIndex == -1) {
                DestroyEntity(self);
                return;
            }
            self->flags |= FLAG_HAS_PRIMS;
            self->primIndex = primIndex;
            prim = &g_PrimBuf[primIndex];
            self->ext.breakableDebris.prim = prim;
            UnkPolyFunc2(prim);
            prim->tpage = 22;
            prim->clut = PAL_BREAKABLE_DEBRIS;
            prim->u0 = prim->u2 = 152;
            prim->u1 = prim->u3 = 167;
            posY = 132;
            posY += self->params * 16;
#ifdef INVERTED_STAGE
            prim->v0 = prim->v1 = posY + 15;
            prim->v2 = prim->v3 = posY;
#else
            prim->v0 = prim->v1 = posY;
            prim->v2 = prim->v3 = posY + 15;
#endif
            prim->next->x1 = self->posX.i.hi;
            prim->next->y0 = self->posY.i.hi;
            LOH(prim->next->r2) = 16;
            LOH(prim->next->b2) = 16;
            prim->next->b3 = 128;
            prim->priority = self->zPriority;
            prim->drawMode = DRAW_UNK02;
            self->velocityX = ((Random() & 7) << 12) + FIX(0.5);
            if (!self->facingLeft) {
                self->velocityX = -self->velocityX;
            }
            self->velocityY = ((Random() & 7) << 12) - FIX(0.5);
        }
    case UPDATE:
        MoveEntity();
        self->velocityY += FIX(0.125);
        prim = self->ext.breakableDebris.prim;
        prim->next->x1 = self->posX.i.hi;
        prim->next->y0 = self->posY.i.hi;
        if (self->facingLeft) {
            LOH(prim->next->tpage) += 16;
        } else {
            LOH(prim->next->tpage) -= 16;
        }
        UnkPrimHelper(prim);
        posX = self->posX.i.hi;
        posY = self->posY.i.hi + 8;
        g_api.CheckCollision(posX, posY, &collider, 0);
        if (collider.effects & EFFECT_SOLID) {
            g_api.PlaySfx(BREAKABLE_HIT_SFX);
            explosion = AllocEntity(&g_Entities[224], &g_Entities[256]);
            if (explosion != NULL) {
                CreateEntityFromCurrentEntity(E_EXPLOSION, explosion);
                explosion->params = EXPLOSION_SMALL;
            }
            DestroyEntity(self);
        }
        break;
    }
}

INCLUDE_ASM("st/rno2/nonmatchings/unk_322E4", func_us_801B3D8C_from_bo0);

/* Compile-shaping declarations retained from the score-zero
   receipt after destination-scope filtering. */
extern u16 D_us_80180B74[7];
extern u32 D_us_80180B84[7];
extern EInit g_EInitCommon;

/* Declarations injected by the worker: used by the candidate
   below and absent from this file. Copied verbatim from the
   tree, same overlay or a shared header, never another
   overlay's. */
extern Tilemap g_Tilemap;
extern u16 g_Clut[3][0x1000];

void func_us_801B3F30_from_bo0(Entity* self) {
    u8 colorLo;
    u16 color;
    s16 deltaPosXHi;
    s16 absDeltaPosXHi;
    u32 curPal;
    s32 i;
    s32 j;

    switch (self->step) {
    case 0:
        InitializeEntity(g_EInitCommon);
        self->animSet = ANIMSET_OVL(2);
        self->animCurFrame = 3;
        self->ext.et_801B3F30.unk7C = 2;
        self->ext.et_801B3F30.unk80 = 0x10;
        self->zPriority = 0x80;
        self->blendMode = BLEND_TRANSP | BLEND_QUARTER;
        break;
    case 1:
        if (g_Tilemap.scrollY.i.hi >= 0x304) {
            deltaPosXHi = self->posX.i.hi - PLAYER.posX.i.hi;
            absDeltaPosXHi = abs(deltaPosXHi);
            if (absDeltaPosXHi < 0x80)
                self->step++;
        }
        break;
    case 2:
        if (--self->ext.et_801B3F30.unk80 == 0) {
            for (i = 0; i < 7; i++) {
                curPal = D_us_80180B84[i];
                for (j = 1; j < 16; j++) {
                    color = g_Clut[0][0x400 + curPal * COLORS_PER_PAL + j];
                    colorLo = color & 0x1F;
                    colorLo++;
                    if (colorLo > 0x1F) {
                        colorLo = 0x1F;
                    }
                    g_Clut[0][0x400 + curPal * COLORS_PER_PAL + j] =
                        (color & ~0x1F) + colorLo;
                }
            }
            LoadClut((void*)&(g_Clut[0][0x400]), 0x200, 0xF4);
            self->ext.et_801B3F30.unk80 = 0x10;
        }
        break;
    }
    if (--self->ext.et_801B3F30.unk7C == 0) {
        self->ext.et_801B3F30.unk7E++;
        self->ext.et_801B3F30.unk7C = 2;
    }
    if (self->ext.et_801B3F30.unk7E > 6) {
        self->ext.et_801B3F30.unk7E = 0;
    }
    self->palette = D_us_80180B74[self->ext.et_801B3F30.unk7E];
}


/* Compile-shaping declarations retained from the score-zero
   receipt after destination-scope filtering. */
extern EInit g_EInitCommon;
void InitializeEntity(u16 arg0[]);

void func_us_801B4148_from_bo0(Entity* self) {
    if (self->step == 0) {
        InitializeEntity(g_EInitCommon);
        self->animSet = ANIMSET_OVL(2);
        self->animCurFrame = 1;
        self->zPriority = 0xA0;
    }
}



INCLUDE_ASM("st/rno2/nonmatchings/unk_322E4", func_us_801B41A4_from_bo0);

INCLUDE_ASM("st/rno2/nonmatchings/unk_322E4", func_us_801B4210_from_bo0);
