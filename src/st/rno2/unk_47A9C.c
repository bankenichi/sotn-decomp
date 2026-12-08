// SPDX-License-Identifier: AGPL-3.0-or-later
#include "rno2.h"

/* RNO2 keeps the flying-zombie tables in the overlay's retail data segment at
   0x80181F28, so this translation unit references them instead of emitting its
   own copies. A duplicate here would shift every later data symbol and break
   the overlay checksum. The table contents are the shared stlib variants. */
extern s16 D_us_80181F28[]; // ground sensors for the split zombie
extern s16 D_us_80181F38[]; // air sensors for the head half
extern s16 D_us_80181F48[]; // body collider
extern s16 D_us_80181F50[]; // movement collider
extern u8 D_us_80181F58[];  // float animation
extern u8 D_us_80181F64[];  // crawl animation
extern u8 D_us_80181F70[];  // lunge animation
extern u8 D_us_80181F84[];  // turn animation
extern u8 D_us_80181F90[];  // body-rip animation
extern u8 D_us_80181FA0[];  // head flail animation
extern u8 D_us_80181FA8[];  // head settle animation
extern s16 D_us_80181FB4[]; // lunge duration table
extern s16 D_us_80181FBC[24]; // head bob offsets

/* RNO2 publishes its initialisers by half rather than by the stlib overlay's
   pair numbering. */
extern EInit g_EInitFlyingZombieHalf2;
extern EInit g_EInitFlyingZombieHalf1;
extern void EntityBloodDrips(Entity*);

void EntityFlyingZombie2(Entity* self) {
    Entity* tempEntity;
    s32 i;

    if (!self->ext.flyingZombie.unk81 && (self->hitFlags & 3) &&
        self->step != 3) {
        self->hitboxState = 0;
        self->hitPoints = g_api.enemyDefs[15].hitPoints;
        SetStep(3);
        PlaySfxPositional(SFX_FLYING_ZOMBIE_PAIN);
    }
    if (self->flags & FLAG_DEAD) {
        if (!self->ext.flyingZombie.unk81) {
            self->hitboxState = 0;
            self->flags &= ~FLAG_DEAD;
            self->hitPoints = g_api.enemyDefs[15].hitPoints;
            SetStep(3);
            PlaySfxPositional(SFX_FLYING_ZOMBIE_PAIN);
        } else if (self->step != 7) {
            self->hitboxState = 0;
            SetStep(7);
        }
    }
    switch (self->step) {
    case 0:
        InitializeEntity(g_EInitFlyingZombieHalf2);
        self->zPriority -= 2;
        self->hitboxOffX = 1;
        self->hitboxOffY = 10;
        tempEntity = self + 1;
        CreateEntityFromEntity(E_FLYING_ZOMBIE1, self, tempEntity);
        /* The child spawn copies the parent's priority, so the parent's
           temporary -2 offset is undone immediately afterwards. */
        self->zPriority += 2;
        self->animCurFrame = 1;
        /* fallthrough */
    case 1:
        if (UnkCollisionFunc3(D_us_80181F28) & 1) {
            self->step_s = 0;
            self->step++;
        }
        break;

    case 2:
        switch (self->step_s) {
        case 0:
            self->facingLeft = (GetSideToPlayer() & 1) ^ 1;
            if (self->facingLeft) {
                self->velocityX = FIX(0.125);
            } else {
                self->velocityX = FIX(-0.125);
            }
            self->step_s++;
            break;

        case 1:
            AnimateEntity(D_us_80181F58, self);
            UnkCollisionFunc2(D_us_80181F50);
            if (CheckColliderOffsets(D_us_80181F48, self->facingLeft)) {
                self->velocityX = 0;
            }
            if (self->ext.flyingZombie.unk7C++ > 0x80) {
                self->ext.flyingZombie.unk7C = 0;
                self->step_s--;
            }
            if (self->animCurFrame == 7) {
                if (self->facingLeft) {
                    self->velocityX -= FIX(1.0 / 128);
                } else {
                    self->velocityX += FIX(1.0 / 128);
                }
            }
            if (self->animCurFrame == 8) {
                if (self->facingLeft) {
                    self->velocityX += FIX(1.0 / 128);
                } else {
                    self->velocityX -= FIX(1.0 / 128);
                }
            }
            break;
        }
        break;

    case 3:
        if (!self->step_s) {
            PlaySfxPositional(SFX_FLYING_ZOMBIE_BODY_RIP);
            self->ext.flyingZombie.unk81 = 1;
            for (i = 0; i < 2; i++) {
                tempEntity = AllocEntity(&g_Entities[224], &g_Entities[256]);
                if (tempEntity != NULL) {
                    CreateEntityFromEntity(E_BLOOD_SPLATTER, self, tempEntity);
                    tempEntity->facingLeft = i;
                    tempEntity->posX.i.hi += 4 - (i * 8);
                }
            }
            tempEntity = self + 1;
            tempEntity->step = 2;
            tempEntity->hitboxState = 0;
            self->step_s++;
        }
        if (!AnimateEntity(D_us_80181F90, self)) {
            tempEntity = self + 1;
            tempEntity->step = 3;
            tempEntity->step_s = 0;
            tempEntity->hitboxOffX = 0;
            tempEntity->hitboxOffY = 0;
            tempEntity->facingLeft = self->facingLeft;
            tempEntity->posY.i.hi = self->posY.i.hi - 0x1A;
            tempEntity->flags &= ~FLAG_DEAD;
            self->hitPoints = g_api.enemyDefs[14].hitPoints;
            self->animCurFrame = 0x12;
            self->hitboxState = 3;
            SetStep(5);
        }
        break;

    case 4:
        switch (self->step_s) {
        case 0:
            (self + 1)->step = 3;
            (self + 1)->animCurFrame = 0x10;
            (self + 1)->pose = 0;
            (self + 1)->poseTimer = 0;
            (self + 1)->facingLeft = self->facingLeft;
            (self + 1)->zPriority -= 8;
            (self + 1)->posY.i.hi = self->posY.i.hi - 0xA;
            self->ext.flyingZombie.unk81 = 1;
            self->animCurFrame = 0x12;
            self->ext.flyingZombie.unk7C = 8;
            self->ext.flyingZombie.unk7E = 0;
            self->step_s++;
            break;

        case 1:
            if (!--self->ext.flyingZombie.unk7C) {
                self->ext.flyingZombie.unk7E = 0;
                self->ext.flyingZombie.unk7C = 2;
                self->step_s++;
            }
            break;

        case 2:
            if (!--self->ext.flyingZombie.unk7C) {
                tempEntity = AllocEntity(&g_Entities[224], &g_Entities[256]);
                if (tempEntity != NULL) {
                    CreateEntityFromEntity(E_EXPLOSION, self, tempEntity);
                    tempEntity->params = 1;
                    tempEntity->posY.i.hi -= self->ext.flyingZombie.unk7E * 8;
                }
                self->ext.flyingZombie.unk7C = 6;
                self->ext.flyingZombie.unk7E++;
                if (self->ext.flyingZombie.unk7E > 1) {
                    PlaySfxPositional(SFX_FM_STUTTER_EXPLODE);
                    DestroyEntity(self + 1);
                    SetStep(5);
                }
            }
            break;
        }
        break;

    case 5:
        if (!AnimateEntity(D_us_80181FA8, self)) {
            self->pose = 0;
            self->poseTimer = 0;
            self->step++;
        }
        break;

    case 6:
        switch (self->step_s) {
        case 0:
            self->ext.flyingZombie.unk7C = D_us_80181FB4[Random() & 3];
            if (self->facingLeft) {
                self->velocityX = FIX(1.0 / 16);
            } else {
                self->velocityX = FIX(-1.0 / 16);
            }
            self->step_s++;
            break;

        case 1:
            AnimateEntity(D_us_80181F70, self);
            UnkCollisionFunc2(D_us_80181F50);
            if (CheckColliderOffsets(D_us_80181F48, self->facingLeft)) {
                self->velocityX = 0;
            }
            if (self->animCurFrame == 1) {
                if (self->facingLeft) {
                    self->velocityX -= FIX(5.0 / 2048);
                } else {
                    self->velocityX += FIX(5.0 / 2048);
                }
            }
            if (self->animCurFrame == 2) {
                if (self->facingLeft) {
                    self->velocityX += FIX(5.0 / 2048);
                } else {
                    self->velocityX -= FIX(5.0 / 2048);
                }
            }
            if (!--self->ext.flyingZombie.unk7C) {
                self->pose = 0;
                self->poseTimer = 0;
                self->step_s++;
            }
            break;

        case 2:
            if (!AnimateEntity(D_us_80181F84, self)) {
                self->facingLeft = Random() & 1;
                self->pose = 0;
                self->poseTimer = 0;
                self->step_s = 0;
            }
            break;
        }
        break;

    case 7:
        tempEntity = AllocEntity(&g_Entities[224], &g_Entities[256]);
        if (tempEntity != NULL) {
            CreateEntityFromEntity(E_EXPLOSION, self, tempEntity);
            tempEntity->params = 2;
        }
        PlaySfxPositional(SFX_FM_STUTTER_EXPLODE);
        DestroyEntity(self);
        break;

    case 16:
#include "../pad2_anim_debug.h"
    }
}

void EntityFlyingZombie1(Entity* self) {
    Entity* tempEntity;
    s16 angle;
    s32 dx, dy;

    if ((self->flags & FLAG_DEAD) && self->step > 5) {
        self->step = 5;
        self->step_s = 0;
        self->hitboxState = 0;
        self->ext.flyingZombie.unk7E = 0;
        self->ext.flyingZombie.unk80 = 0;
        PlaySfxPositional(SFX_FLYING_ZOMBIE_DEATH);
        PlaySfxPositional(SFX_SMALL_FLAME_IGNITE);
    }
    switch (self->step) {
    case 0:
        InitializeEntity(g_EInitFlyingZombieHalf1);
        self->hitboxOffX = -4;
        self->hitboxOffY = -14;
        self->ext.flyingZombie.unk80 = 0;
        break;

    case 1:
        self->facingLeft = (self - 1)->facingLeft;
        if ((self->hitFlags & 3) || (self->flags & FLAG_DEAD)) {
            self->hitboxState = 0;
            self->flags &= ~FLAG_DEAD;
            self->hitPoints = g_api.enemyDefs[14].hitPoints;
            (self - 1)->step = 4;
            (self - 1)->step_s = 0;
            (self - 1)->pose = 0;
            (self - 1)->poseTimer = 0;
            self->step++;
        }
        break;

    case 3:
        self->hitboxState = 3;
        if (!self->step_s) {
            self->velocityY = FIX(-13.0 / 16);
            self->step_s++;
        }
        MoveEntity();
        self->velocityY += FIX(0.5 / 16);
        if (!AnimateEntity(D_us_80181FA0, self)) {
            self->step_s = 0;
            self->step = 6;
        }
        break;

    case 5:
        switch (self->step_s) {
        case 0:
            tempEntity = &PLAYER;
            dx = self->posX.val - tempEntity->posX.val;
            dy = self->posY.val - tempEntity->posY.val;
            angle = ratan2(dx, -dy);
            self->rotate = angle;
            self->velocityX = rsin(angle) * 40;
            self->velocityY = rcos(angle) * -40;
            self->ext.flyingZombie.unk7C = 2;
            self->step_s++;
            break;

        case 1:
            if (UnkCollisionFunc3(D_us_80181F38) & 1) {
                tempEntity = AllocEntity(&g_Entities[160], &g_Entities[192]);
                if (tempEntity != NULL) {
                    CreateEntityFromEntity(E_EXPLOSION, self, tempEntity);
                    tempEntity->params = 3;
                }
                DestroyEntity(self);
            } else {
                if (!--self->ext.flyingZombie.unk7C) {
                    tempEntity =
                        AllocEntity(&g_Entities[160], &g_Entities[192]);
                    if (tempEntity != NULL) {
                        CreateEntityFromEntity(E_EXPLOSION, self, tempEntity);
                        tempEntity->params = 1;
                        tempEntity->drawFlags = ENTITY_ROTATE;
                        tempEntity->rotate = self->rotate;
                    }
                    self->ext.flyingZombie.unk7C = 6;
                }
            }
            break;
        }
        break;

    case 6:
        MoveEntity();
        self->velocityY += FIX(0.5 / 16);
        if (self->velocityY > FIX(0.5)) {
            self->velocityY = 0;
            self->step = 7;
        }
        break;

    case 7:
        if ((Random() & 0x7F) == 0) {
            self->ext.flyingZombie.unk80 = 1;
        }
        if ((Random() & 0x1F) == 0) {
            tempEntity = AllocEntity(&g_Entities[224], &g_Entities[256]);
            if (tempEntity != NULL) {
                CreateEntityFromEntity(E_BLOOD_DRIPS, self, tempEntity);
                tempEntity->posX.i.hi += (Random() & 8) - 4;
                tempEntity->posY.i.hi += 13;
                tempEntity->pfnUpdate = EntityBloodDrips;
            }
        }
        if (!self->step_s) {
            self->facingLeft = (GetSideToPlayer() & 1) ^ 1;
            if (self->facingLeft) {
                self->velocityX = FIX(0.5);
            } else {
                self->velocityX = FIX(-0.5);
            }
            self->ext.flyingZombie.unk7C = 0x60;
            self->step_s++;
        } else {
            MoveEntity();
            AnimateEntity(D_us_80181F64, self);
            if (!--self->ext.flyingZombie.unk7C) {
                self->pose = 0;
                self->poseTimer = 0;
                self->step_s = 0;
                self->step++;
            }
        }
        break;

    case 8:
        tempEntity = &PLAYER;
        if (!self->step_s) {
            self->ext.flyingZombie.unk7C = 0x40;
            angle = GetAngleBetweenEntitiesShifted(self, tempEntity);
            SetEntityVelocityFromAngle(angle, 6);
            self->step_s++;
        } else {
            if ((Random() & 0x7F) == 0) {
                self->ext.flyingZombie.unk80 = 1;
            }
            if ((Random() & 0x1F) == 0) {
                tempEntity = AllocEntity(&g_Entities[224], &g_Entities[256]);
                if (tempEntity != NULL) {
                    CreateEntityFromEntity(E_BLOOD_DRIPS, self, tempEntity);
                    tempEntity->posX.i.hi += (Random() & 8) - 4;
                    tempEntity->posY.i.hi += 13;
                    tempEntity->pfnUpdate = EntityBloodDrips;
                }
            }
            MoveEntity();
            AnimateEntity(D_us_80181F64, self);
            if (!--self->ext.flyingZombie.unk7C) {
                self->velocityY = 0;
                self->pose = 0;
                self->poseTimer = 0;
                self->step_s = 0;
                self->step--;
            }
        }
        break;
    }
    if (self->step < 2) {
        self->posX.i.hi = (self - 1)->posX.i.hi;
        self->posY.i.hi = (self - 1)->posY.i.hi;
    }
    if (self->ext.flyingZombie.unk80 && g_Timer % 3 == 0) {
        self->posY.i.hi += D_us_80181FBC[self->ext.flyingZombie.unk7E];
        self->ext.flyingZombie.unk7E++;
        if (self->ext.flyingZombie.unk7E > LEN(D_us_80181FBC) - 1) {
            self->ext.flyingZombie.unk7E = 0;
            self->ext.flyingZombie.unk80 = 0;
        }
    }
}
