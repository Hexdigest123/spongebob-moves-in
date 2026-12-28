/* Text save format:
 *   BBTOWN <version>      (1 by default, 2 for light modes, 3 for flips, 4 for rear views)
 *   objects <n>
 *   <kind> <x> <y> [mode [facing]] (mode in 2+, facing 0..1 in 3, 0..3 in 4)
 *   <36 chars of . or #>  (36 rows, y = 0..35; # is a path)
 *   end
 */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include <errno.h>
#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "town.h"
#include "catalog.h"
#include "save_file.h"

#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

#define SAVE_HEADER "BBTOWN "
#define MAX_SAVED_LIGHT_MODE 10

// Keep the empty sidecar in place: replacing the save must not change the
// file that competing writers lock. Closing the handle releases the lock.
SaveLockResult save_lock(SaveLock *lock, const char *path)
{
    if (!lock || !path || !*path)
        return SAVE_LOCK_ERROR;
    char sidecar[4096];
    int n = snprintf(sidecar, sizeof sidecar, "%s.lck", path);
    if (n < 0 || (size_t)n >= sizeof sidecar)
        return SAVE_LOCK_ERROR;

#ifdef _WIN32
    HANDLE handle = CreateFileA(sidecar, GENERIC_READ | GENERIC_WRITE, 0, NULL,
                                OPEN_ALWAYS, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (handle == INVALID_HANDLE_VALUE)
        return GetLastError() == ERROR_SHARING_VIOLATION ? SAVE_BUSY : SAVE_LOCK_ERROR;
    BY_HANDLE_FILE_INFORMATION info;
    if (GetFileType(handle) != FILE_TYPE_DISK || !GetFileInformationByHandle(handle, &info) ||
        (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) ||
        info.nNumberOfLinks != 1 || info.nFileSizeHigh || info.nFileSizeLow) {
        CloseHandle(handle);
        return SAVE_LOCK_ERROR;
    }
    lock->handle = handle;
#else
    int fd = open(sidecar, O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK | O_NOCTTY, 0600);
    if (fd < 0)
        return SAVE_LOCK_ERROR;
    if (flock(fd, LOCK_EX | LOCK_NB) != 0) {
        int error = errno;
        close(fd);
        return error == EWOULDBLOCK ? SAVE_BUSY : SAVE_LOCK_ERROR;
    }
    // Refuse an orphaned handle if the path changed between open and flock.
    struct stat info, named;
    if (fstat(fd, &info) != 0 || !S_ISREG(info.st_mode) || info.st_nlink != 1 || info.st_size != 0 ||
        lstat(sidecar, &named) != 0 || info.st_dev != named.st_dev || info.st_ino != named.st_ino) {
        close(fd);
        return SAVE_LOCK_ERROR;
    }
    lock->fd = fd;
#endif
    return SAVE_LOCKED;
}

void save_unlock(SaveLock *lock)
{
#ifdef _WIN32
    CloseHandle(lock->handle);
#else
    close(lock->fd);
#endif
}

bool save_finish(FILE *file, bool written, char *tmp, const char *path)
{
    bool ok = written && fflush(file) == 0;
#ifdef _WIN32
    ok = ok && _commit(_fileno(file)) == 0;
#else
    ok = ok && fsync(fileno(file)) == 0;
#endif
    if (fclose(file) != 0) ok = false;
#ifdef _WIN32
    ok = ok && MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
#else
    ok = ok && rename(tmp, path) == 0;
#endif
    if (!ok) {
        remove(tmp);
        return false;
    }

#ifndef _WIN32
    // Replacement has committed. Persist the directory entry where supported.
    char *slash = strrchr(tmp, '/');
    if (slash) slash[1] = '\0';
    int dir = open(slash ? tmp : ".", O_RDONLY | O_DIRECTORY);
    if (dir >= 0) {
        fsync(dir);
        close(dir);
    }
#endif
    return true;
}

static bool valid_facing(int kind, int facing)
{
    return facing == 0 || (facing == 1 && catalog_flippable(kind)) ||
           ((facing == 2 || facing == 3) && catalog_rotatable(kind));
}

static bool write_town_locked(const Town *t, const char *path)
{
    char tmp[4096];
    // Replay the serialized layout using the same footprints as Sandbox load.
    // Seeding the roads first also rejects paving under any occupied cell.
    Town placed = {0};
    memcpy(placed.paths, t->paths, sizeof placed.paths);
    int version = 1;
    for (int i = 0; i < t->count; i++) {
        if (t->light_mode[i] > MAX_SAVED_LIGHT_MODE ||
            !valid_facing(t->objects[i].kind, t->flipped[i]) ||
            !town_place_facing(&placed, footprints, t->objects[i], -1, t->flipped[i]))
            return false;
        if (t->flipped[i] >= 2)
            version = 4;
        else if (t->flipped[i] && version < 3)
            version = 3;
        else if (t->light_mode[i] && version == 1)
            version = 2;
    }
    int n = snprintf(tmp, sizeof tmp, "%s.tmp", path);
    if (n < 0 || (size_t)n >= sizeof tmp)
        return false;

    FILE *f = fopen(tmp, "wb");
    if (!f)
        return false;

    bool ok = fprintf(f, SAVE_HEADER "%d\nobjects %d\n", version, t->count) > 0;
    for (int i = 0; ok && i < t->count; i++) {
        Object o = t->objects[i];
        if (version >= 3)
            ok = fprintf(f, "%d %d %d %d %d\n", o.kind, o.x, o.y, t->light_mode[i], t->flipped[i]) > 0;
        else if (version == 2)
            ok = fprintf(f, "%d %d %d %d\n", o.kind, o.x, o.y, t->light_mode[i]) > 0;
        else
            ok = fprintf(f, "%d %d %d\n", o.kind, o.x, o.y) > 0;
    }
    for (int y = 0; ok && y < TOWN_SIZE; y++) {
        char row[TOWN_SIZE + 2];
        for (int x = 0; x < TOWN_SIZE; x++)
            row[x] = t->paths[y][x] ? '#' : '.';
        row[TOWN_SIZE] = '\n';
        row[TOWN_SIZE + 1] = '\0';
        ok = fputs(row, f) >= 0;
    }
    ok = ok && fputs("end\n", f) >= 0;
    return save_finish(f,ok,tmp,path);
}

/* Reads one newline-terminated line; rejects overlong lines and embedded NULs. */
static bool read_line(FILE *f, char *buf, int size)
{
    if (!fgets(buf, size, f))
        return false;
    size_t len = strlen(buf);
    if (len == 0 || buf[len - 1] != '\n')
        return false;
    buf[--len] = '\0';
    if (len > 0 && buf[len - 1] == '\r')
        buf[--len] = '\0';
    return true;
}

/* Parses exactly n integers separated by whitespace, with nothing after them. */
static bool parse_ints(const char *s, int *out, int n)
{
    for (int i = 0; i < n; i++) {
        if (i > 0 && !isspace((unsigned char)*s))
            return false;
        char *end;
        errno = 0;
        long v = strtol(s, &end, 10);
        if (end == s || errno != 0 || v < INT_MIN || v > INT_MAX)
            return false;
        out[i] = (int)v;
        s = end;
    }
    return *s == '\0';
}

static bool parse_town(FILE *f, Town *next, const Footprint *sizes)
{
    char line[128];
    int version, count;
    const size_t header = strlen(SAVE_HEADER);

    if (!read_line(f, line, sizeof line) || strncmp(line, SAVE_HEADER, header) != 0
        || !parse_ints(line + header, &version, 1) || version < 1 || version > 4)
        return false;
    if (!read_line(f, line, sizeof line) || strncmp(line, "objects ", 8) != 0
        || !parse_ints(line + 8, &count, 1) || count < 0 || count > SANDBOX_LIMIT)
        return false;

    /* Validate kind, bounds and overlap with the saved facing. */
    bool rear = false;
    for (int i = 0; i < count; i++) {
        int v[5] = {0};
        if (!read_line(f, line, sizeof line) || !parse_ints(line, v, version >= 3 ? 5 : version + 2)
            || v[3] < 0 || v[3] > MAX_SAVED_LIGHT_MODE
            || (version < 4 && v[4] > 1) || !valid_facing(v[0], v[4])
            || !town_place_facing(next, sizes, (Object){v[0], v[1], v[2]}, -1, v[4]))
            return false;
        if (v[4] >= 2) rear = true;
        next->light_mode[i] = (unsigned char)v[3];
    }

    if (version == 4 && !rear) return false;
    for (int y = 0; y < TOWN_SIZE; y++) {
        if (!read_line(f, line, sizeof line) || strlen(line) != TOWN_SIZE)
            return false;
        for (int x = 0; x < TOWN_SIZE; x++) {
            if (line[x] == '#') {
                if (!town_path(next, sizes, (Cell){x, y}, true))
                    return false;
            } else if (line[x] != '.') {
                return false;
            }
        }
    }

    return read_line(f, line, sizeof line) && strcmp(line, "end") == 0 && fgetc(f) == EOF;
}

static bool read_town(Town *next, const Footprint *sizes, const char *path, bool allow_missing)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return allow_missing && errno == ENOENT;
    bool ok = parse_town(f, next, sizes) && !ferror(f);
    return fclose(f) == 0 && ok;
}

bool town_load(Town *t, const Footprint *sizes, const char *path)
{
    if (!t || !sizes || !path)
        return false;
    Town next = {0};
    if (!read_town(&next, sizes, path, false))
        return false;
    *t = next;
    return true;
}

bool town_save(const Town *t, const char *path)
{
    SaveLock lock;
    if (!t || t->count < 0 || t->count > SANDBOX_LIMIT || save_lock(&lock,path) != SAVE_LOCKED)
        return false;
    // Another build may have saved since launch, even with a familiar
    // header (for example, a new object kind). Check before touching .tmp.
    Town previous = {0};
    bool ok = read_town(&previous, footprints, path, true) && write_town_locked(t,path);
    save_unlock(&lock);
    return ok;
}
