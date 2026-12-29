// Control brick: what the master effects add to the DSP brick's effect interface (fx.h).
//
// Divisions: the master effects use the ICD-3 table (fx_divisions, FREE .. 1/2). The beat repeat steps on to 1, 2
// and 4 bars, indices fx_division_count .. fx_division_count + 2. Those exist on the control brick only: they are
// never written to a DSP brick and the other master effects stop at 1/2.

#ifndef MASTER_FX_H
#define MASTER_FX_H

#include <stdint.h>

#include "fx.h"

// fx_table indices (fx/master_table.c)
#define MASTER_FX_ECHO 0
#define MASTER_FX_FILTER 1
#define MASTER_FX_REPEAT 2
#define MASTER_FX_REVERB 3

#define MASTER_BAR_DIVISIONS 3  // 1, 2, 4 bars
#define MASTER_BAR_BEATS 4

// valid division indices of fx_table[fx]: 0 .. count - 1
uint8_t master_fx_division_count(uint8_t fx);

// length of a division in quarter notes, ICD-3 table or bars; 0 for FREE or an unknown index
float master_division_beats(uint8_t division);

#endif
