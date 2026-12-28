#ifndef TOWN_ELF_WORKER_H
#define TOWN_ELF_WORKER_H

#include "render/art.h"
#include "render/view.h"

// These are visitor slots, separate from the resident and catalog IDs.
typedef enum { ELF_3046, ELF_3048, ELF_3047, ELF_3050, ELF_WORKERS } ElfSlot;
enum { ELF_PAIR_SIZE = 2 };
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

// A pair shares the source data even when both use the same mood.
typedef struct {
    RigData rig[ELF_MOODS];
    Texture2D skin[ELF_MOODS];
} ElfAppearance;

typedef struct ElfWorkers {
    ElfAppearance male, female;
    RenderTexture2D portrait; // Dialogs.csv 668, irritable only
    ElfWorker actor[ELF_WORKERS];
} ElfWorkers;

// The original isolated scene loads just 3046 and 3048. The crew adds 3047 and 3050.
bool elf_workers_load(ElfWorkers *pair, const Art *art);
bool elf_crew_load(ElfWorkers *crew, const Art *art);
const ElfAppearance *elf_appearance(const ElfWorkers *crew, ElfSlot slot);
void elf_workers_free(ElfWorkers *pair);
void elf_worker_pose(ElfWorkers *pair, const Art *art, ElfSlot slot, ElfClip clip, float frame);
void draw_elf_worker(const Art *art, TownCamera camera, ElfSlot slot, bool mask);
void draw_elf_portrait(const Art *art, Rectangle box);

#endif
