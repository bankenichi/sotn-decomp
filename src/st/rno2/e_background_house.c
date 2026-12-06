// SPDX-License-Identifier: AGPL-3.0-or-later
#include "rno2.h"

/*
 * RNO2's house data is not a .data subsegment of its own. The vertex
 * constants, the pointer table, the index arrays and both the model and spawn
 * tables live in the generic A64 data blob, so emitting the header's statics
 * here would append their bytes to .data and shift every later data, rodata
 * and text symbol in the overlay. BACKGROUND_HOUSE_DATA_EXTERN aliases the
 * retail symbols instead.
 *
 * rno2.h names the entity E3D_BACKGROUND_HOUSE without the underscore that
 * E_ID() inserts, so the header takes the id from this override.
 */
#define BACKGROUND_HOUSE_DATA_EXTERN
#define BACKGROUND_HOUSE_ENTITY_ID E3D_BACKGROUND_HOUSE
#define BACKGROUND_HOUSE_GEOM_Y 0x30
#define BACKGROUND_HOUSE_ROT_Z 0x800

#include "../e_background_house.h"
