#include "toy_cast.h"

static FranMood fran_mood(const ToyKitchen *k)
{
    return toy_irritable(k,TOY_FRAN) ? FRAN_IRRITABLE : FRAN_NORMAL;
}

ToyPortraits toy_cast_portraits(const ToyCast *cast, const ToyKitchen *k)
{
    ToyPortraits guest = {0};
    if (cast->fran) guest.pose[TOY_FRAN_DIALOGUE] = cast->fran->portrait[fran_mood(k)].texture;
    if (cast->workers) guest.pose[TOY_ELF_ANGRY] = cast->workers->portrait.texture;
    if (cast->mecha) guest.pose[TOY_MECHA] = cast->mecha->portrait;
    return guest;
}

ElfSlot toy_worker_slot(int unit)
{
    // The street pairs the two male workers. Kitchen bits are in DID order.
    switch (unit) {
    case 3046: return ELF_3046;
    case 3047: return ELF_3047;
    case 3048: return ELF_3048;
    case 3050: return ELF_3050;
    default: return ELF_WORKERS;
    }
}

bool toy_cast_pose(const ToyCast *cast, const Art *art, const ToyKitchen *k,
                   int unit, ElfClip clip, float frame)
{
    if ((unsigned)clip >= ELF_CLIPS) return false;
    if (unit == TOY_FRAN) {
        static const FranClip takes[ELF_CLIPS] = {
            [ELF_IDLE]=FRAN_IDLE, [ELF_WALK]=FRAN_WALK, [ELF_CHEER]=FRAN_CHEER,
            [ELF_WISH]=FRAN_WISH, [ELF_EATING]=FRAN_EATING,
            [ELF_GIMMIE]=FRAN_GIMMIE, [ELF_DENY]=FRAN_DENY
        };
        if (!cast->fran) return false;
        fran_pose(cast->fran,art,fran_mood(k),takes[clip],frame,1);
        return true;
    }
    ElfSlot slot = toy_worker_slot(unit);
    if (slot == ELF_WORKERS || !cast->workers || !cast->workers->actor[slot].sheet.id) return false;
    cast->workers->actor[slot].mood = toy_irritable(k,unit) ? ELF_IRRITABLE : ELF_NORMAL;
    elf_worker_pose(cast->workers,art,slot,clip,frame);
    return true;
}

bool toy_cast_reaction(const ToyCast *cast, const Art *art, const ToyKitchen *k,
                       ToyAction action, ToyResult result, float tick)
{
    if (action.verb != TOY_SERVE || tick < 0) return false;
    if (result.status == TOY_DONE && result.count == 1) {
        if (tick < 48) return toy_cast_pose(cast,art,k,action.unit,ELF_EATING,tick);
        if (tick < 108) return toy_cast_pose(cast,art,k,action.unit,ELF_CHEER,tick-48);
    }
    if (result.status == TOY_REFUSED && action.serial == k->serial &&
        action.did == TOY_CHEER && !toy_irritable(k,action.unit) && tick < 36)
        return toy_cast_pose(cast,art,k,action.unit,ELF_DENY,tick);
    return false;
}
