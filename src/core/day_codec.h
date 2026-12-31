#ifndef TOWN_DAY_CODEC_H
#define TOWN_DAY_CODEC_H

#include "core/day.h"
#include <stddef.h>

// The city extension embeds one Story image. BBC3 and later supply the
// masks distinguishing a placement at (-1,-1) from an absent object
// and the explicit campus expansion across the original boundary.
typedef struct {
    uint64_t seam_lots; // As stored, see day_seam_word.
    PlotMask seam_plots; // BBC3, BBCL, BBCT, BBCZ and BBCd each add 32 bits.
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
    // Pots 7-12 at that origin also need their bit in seam_lots.
    int city_pots;
    struct {
        Cell at;
        int flipped;
        Job job;
    } pots[CITY_POTS];
} DayLayout;

// The stored lot mask was laid out before Frank's house. Its bits are the
// lots up to the Jail, then the first six paid pots. The homes that follow
// the Jail in memory keep their own flags in BBEE and BBEF.
enum { SEAM_LOTS = 52, SEAM_POTS = 6 };
uint64_t day_seam_word(const FirstDay *day);

// The image holds the fixed fields, BBD1 to BBEF. Optional parts can follow it, see day_parts.c.
// The optional budget includes the BBF1 framing, part headers and checksum.
enum { DAY_IMAGE_BYTES = 6915, DAY_PART_BYTES = 16384, DAY_SAVE_BYTES = DAY_IMAGE_BYTES + DAY_PART_BYTES };
size_t day_encode_image(const FirstDay *day, uint8_t data[DAY_IMAGE_BYTES]);
// Zero unless this is a known fixed image with the right length and checksum.
int day_image_version(const uint8_t *data, size_t size);
bool day_decode_image(FirstDay *day, const uint8_t *data, size_t size, int outer_parcels,
                      bool outer_cleared, const DayLayout *layout);
size_t day_encode(const FirstDay *day, uint8_t data[DAY_SAVE_BYTES]);
bool day_decode(FirstDay *day, const uint8_t *data, size_t size);
bool day_decode_city(FirstDay *day, const uint8_t *data, size_t size, int outer_parcels,
                     bool outer_cleared, const DayLayout *layout);

// Whether a later build wrote these bytes: a later format letter or a part we
// don't know, under a valid checksum. Ask only when day_decode has refused them.
bool day_newer(const uint8_t *data, size_t size);
bool day_newer_city(const uint8_t *data, size_t size, int outer_parcels,
                    bool outer_cleared, const DayLayout *layout);
bool day_intact(const uint8_t *data, size_t size); // The checksum at the end holds.

// Only an open failure for a missing file permits a new slot. Unsupported
// formats and damaged files stay occupied even if errno still says ENOENT.
typedef enum { STORY_UNREADABLE, STORY_ABSENT, STORY_SAVED } StoryFileState;
StoryFileState day_read_file(FirstDay *day, const char *path);
// Take the selector's preview and deletion token from one validated read.
StoryFileState city_slot_inspect(FirstDay *day, const char *path, uint64_t *revision);
// Same read as inspect, with a reason for locking an unreadable card.
StoryFileState city_slot_preview(FirstDay *day, const char *path, uint64_t *revision, bool *newer);
bool day_save_slot(const FirstDay *day, const char *path, bool creating);
// Internal writer. The caller must hold the slot lock from before validation
// until this returns. Only successful replacement updates the checksum.
bool day_write_locked(const FirstDay *day, const char *path, uint32_t *hash);

#endif
