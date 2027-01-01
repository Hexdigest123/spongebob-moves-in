#ifndef TOWN_TOY_LINES_H
#define TOWN_TOY_LINES_H

#include "core/toy_quests.h"

// Portrait roles, not Resident indices. Even the absent icons have distinct
// roles so a host can supply their replacements without changing the script.
typedef enum {
    TOY_PATCHY_EXCITED, TOY_POTTY_BORED, TOY_PATCHY_NEUTRAL, TOY_POTTY_EXCITED,
    TOY_SANTA_NEUTRAL, TOY_BOB_CURIOUS, TOY_BOB_HAPPY, TOY_STAN_DIALOGUE,
    TOY_BOB_DETERMINED, TOY_FRAN_DIALOGUE, TOY_KRABS_STERN, TOY_KRABS_MONEY,
    TOY_CITIZEN, TOY_ELF_ANGRY, TOY_BOB_JERKTONIUM, TOY_JUDY_MAD,
    TOY_BILL_MAD, TOY_BOB_MAD, TOY_BOB, TOY_MECHA, TOY_SANTA, TOY_ROLES
} ToyRole;

typedef struct { const char *name, *icon; } ToySpeaker;
typedef struct { ToyRole role; const char *text; } ToyLine;
typedef struct { int goal; const char *steps[3]; } ToyInstruction;
typedef struct { const char *title, *decoration; } ToyCaption;

extern const ToySpeaker toy_speakers[TOY_ROLES];
extern const ToyCaption toy_captions[TOY_EPISODES];
const ToyLine *toy_line(int row); // Only character rows. Read q->reading, not q->line.
const ToyInstruction *toy_instruction(int goal); // Quest start DID, including silent 2092111

#endif
