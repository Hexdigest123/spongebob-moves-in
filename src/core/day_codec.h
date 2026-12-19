#ifndef TOWN_DAY_CODEC_H
#define TOWN_DAY_CODEC_H

#include "core/day.h"
#include <stddef.h>

// The city extension embeds exactly one standalone Story save. Keep its
// migration, byte order, validation and timer conversions in one place.
enum { DAY_SAVE_BYTES = 6619 };
size_t day_encode(const FirstDay *day, uint8_t data[DAY_SAVE_BYTES]);
bool day_decode(FirstDay *day, const uint8_t *data, size_t size);
bool day_decode_city(FirstDay *day, const uint8_t *data, size_t size, int outer_parcels, bool outer_cleared);

// Only an open failure for a missing file permits a new slot. Unsupported
// formats and damaged files stay occupied even if errno still says ENOENT.
typedef enum { STORY_UNREADABLE, STORY_ABSENT, STORY_SAVED } StoryFileState;
StoryFileState day_read_file(FirstDay *day, const char *path);
bool day_save_slot(const FirstDay *day, const char *path, bool creating);

#endif
