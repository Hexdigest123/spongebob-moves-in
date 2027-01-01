#ifndef TOWN_TOY_CAST_H
#define TOWN_TOY_CAST_H

#include "render/elf_worker.h"
#include "render/fran.h"
#include "render/impostor.h"
#include "ui/toy_dialogue.h"

// HEX-791 trial. The street owns the rigs. A speaking part does not put
// the robot in the street or make it a kitchen customer.
typedef struct {
    Fran *fran;
    ElfWorkers *workers;
    const Impostor *mecha;
} ToyCast;

// Borrow anew for each draw, including after a handoff, payment or resume.
ToyPortraits toy_cast_portraits(const ToyCast *cast, const ToyKitchen *k);
ElfSlot toy_worker_slot(int unit); // ELF_WORKERS for any other DID

// The host supplies the blocking and facing. The kitchen supplies the mood.
bool toy_cast_pose(const ToyCast *cast, const Art *art, const ToyKitchen *k,
                   int unit, ElfClip clip, float frame);
// Sample the result of a single TOY_SERVE in active 30 Hz ticks. False
// leaves the sheet alone: keep walking, waiting or showing the unpaid order.
bool toy_cast_reaction(const ToyCast *cast, const Art *art, const ToyKitchen *k,
                       ToyAction action, ToyResult result, float tick);

#endif
