#ifndef TOWN_SAVE_FILE_H
#define TOWN_SAVE_FILE_H

#include <stdbool.h>
#include <stdio.h>

typedef struct {
#ifdef _WIN32
    void *handle;
#else
    int fd;
#endif
} SaveLock;

typedef enum { SAVE_LOCKED, SAVE_BUSY, SAVE_LOCK_ERROR } SaveLockResult;

// Try once for exclusive access to path. Call save_unlock only after SAVE_LOCKED.
SaveLockResult save_lock(SaveLock *lock, const char *path);
void save_unlock(SaveLock *lock);

// Takes ownership of the open staging file. Only replace path after a
// successful write, flush, sync and close. May reuse tmp as scratch space.
bool save_finish(FILE *file, bool written, char *tmp, const char *path);

#endif
