#ifndef TOWN_DAY_CODEC_H
#define TOWN_DAY_CODEC_H

#include "core/day.h"
#include <stddef.h>

// The city extension embeds one Story image. BBC3 and later supply the
// masks distinguishing a placement at (-1,-1) from an absent object
// and the explicit campus expansion across the original boundary.
typedef struct {
    uint64_t seam_lots;
    uint64_t seam_plots, seam_plots_hi; // BBC3 stores bits 0–31, BBCL adds 32–63, BBCT adds 64–95.
    bool outer_campus;
    // Restore these before validating the Story image. Physical plots 13+
    // are in purchase order, even when City purchases came before Story ones.
    // BBC9–BBCF have six records; BBCG onward stores one per paid City plot.
    int city_plots;
    Cell tail_plots[CITY_PLOTS];
    Job tail_jobs[CITY_PLOTS];
    // BBCH and BBCM supply the total even when the seventh or thirteenth
    // tree of one kind still fits in the original 24 Story records.
    int orchard_count;
    FruitTree tail_trees[TREE_LIMIT-STORY_TREES];
    // BBCI appends only the paid pots. The first six remain in BBE7.
    // BBCN onward uses the same records for pots 13+, including (-1,-1).
    int city_pots;
    struct {
        Cell at;
        int flipped;
        Job job;
    } pots[CITY_POTS];
} DayLayout;

enum { DAY_SAVE_BYTES = 6619 };
size_t day_encode(const FirstDay *day, uint8_t data[DAY_SAVE_BYTES]);
bool day_decode(FirstDay *day, const uint8_t *data, size_t size);
bool day_decode_city(FirstDay *day, const uint8_t *data, size_t size, int outer_parcels,
                     bool outer_cleared, const DayLayout *layout);

// Only an open failure for a missing file permits a new slot. Unsupported
// formats and damaged files stay occupied even if errno still says ENOENT.
typedef enum { STORY_UNREADABLE, STORY_ABSENT, STORY_SAVED } StoryFileState;
StoryFileState day_read_file(FirstDay *day, const char *path);
// Take the selector's preview and deletion token from one validated read.
StoryFileState city_slot_inspect(FirstDay *day, const char *path, uint64_t *revision);
bool day_save_slot(const FirstDay *day, const char *path, bool creating);
// Internal writer. The caller must hold the slot lock from before validation
// until this returns. Only successful replacement updates the checksum.
bool day_write_locked(const FirstDay *day, const char *path, uint32_t *hash);

#endif
