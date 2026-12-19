#ifndef TOWN_SAVE_FILE_H
#define TOWN_SAVE_FILE_H

#include <stdbool.h>
#include <stdio.h>

// Takes ownership of the open staging file. Only replace path after a
// successful write, flush, sync and close. May reuse tmp as scratch space.
bool save_finish(FILE *file, bool written, char *tmp, const char *path);

#endif
