#ifndef TOWN_ELF_WORKER_H
#define TOWN_ELF_WORKER_H

#include "render/art.h"
#include "render/view.h"

// These are visitor slots, separate from the resident and catalog IDs.
typedef enum { ELF_3046, ELF_3048, ELF_WORKERS } ElfSlot;
typedef enum { ELF_NORMAL, ELF_IRRITABLE, ELF_MOODS } ElfMood;
typedef enum {
    ELF_IDLE, ELF_WALK, ELF_CHEER, ELF_WISH, ELF_EATING, ELF_GIMMIE, ELF_DENY, ELF_CLIPS
} ElfClip;

typedef struct {
    RenderTexture2D sheet;
    Vector2 position; // Feet, in cells
    bool visible, left;
    ElfMood mood;
    Vector2 hand, mouth; // Facing applied, from the feet at 100% zoom
} ElfWorker;

// Both workers can use the same mood at different points in different clips.
typedef struct ElfWorkers {
    RigData rig[ELF_MOODS];
    Texture2D skin[ELF_MOODS];
    RenderTexture2D portrait; // Dialogs.csv 668, irritable only
    ElfWorker actor[ELF_WORKERS];
} ElfWorkers;

bool elf_workers_load(ElfWorkers *pair, const Art *art);
void elf_workers_free(ElfWorkers *pair);
void elf_worker_pose(ElfWorkers *pair, const Art *art, ElfSlot slot, ElfClip clip, float frame);
void draw_elf_worker(const Art *art, TownCamera camera, ElfSlot slot, bool mask);
void draw_elf_portrait(const Art *art, Rectangle box);

#endif
