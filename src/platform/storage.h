#ifndef TOWN_STORAGE_H
#define TOWN_STORAGE_H

#include <stdbool.h>
#include <stddef.h>

/* Resolve the layout file and create its parent directories. A nonempty
 * TOWN_SAVE_PATH overrides the entire filename for tests. */
bool layout_path(char *dest, size_t capacity);

#endif
