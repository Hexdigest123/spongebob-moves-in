#include "storage.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <direct.h>
#define SEPARATORS "/\\"
#else
#define SEPARATORS "/"
#endif

#define LAYOUT_FILE "bikini-bottom/layout.v1"

static int format_path(char *dest, size_t capacity)
{
    const char *override = getenv("TOWN_SAVE_PATH");
    if (override && *override)
        return snprintf(dest, capacity, "%s", override);

    const char *suffix = LAYOUT_FILE;
#ifdef _WIN32
    const char *base = getenv("LOCALAPPDATA");
    if (!base || !base[0] || base[1] != ':' || !base[2] || !strchr(SEPARATORS, base[2]))
        return -1;
#else
#ifdef __APPLE__
    const char *base = getenv("HOME");
    suffix = "Library/Application Support/" LAYOUT_FILE;
#else
    const char *base = getenv("XDG_DATA_HOME");
    if (!base || base[0] != '/') {
        base = getenv("HOME");
        suffix = ".local/share/" LAYOUT_FILE;
    }
#endif
    if (!base || base[0] != '/')
        return -1;
#endif
    const char *sep = strchr(SEPARATORS, base[strlen(base) - 1]) ? "" : "/";
    return snprintf(dest, capacity, "%s%s%s", base, sep, suffix);
}

static bool ensure_directory(const char *path)
{
#ifdef _WIN32
    struct _stat info;
    return _mkdir(path) == 0 ||
           (errno == EEXIST && _stat(path, &info) == 0 && (info.st_mode & _S_IFDIR));
#else
    struct stat info;
    return mkdir(path, 0700) == 0 ||
           (errno == EEXIST && stat(path, &info) == 0 && S_ISDIR(info.st_mode));
#endif
}

static bool prepare_path(char *path)
{
    /* Temporarily terminate each directory prefix, leaving the filename alone. */
    for (char *p = path + 1; *p; p++) {
        if (!strchr(SEPARATORS, *p) || strchr(SEPARATORS, p[-1]))
            continue;
#ifdef _WIN32
        if (p == path + 2 && path[1] == ':')
            continue;
#endif
        char sep = *p;
        *p = '\0';
        bool ok = ensure_directory(path);
        *p = sep;
        if (!ok)
            return false;
    }

    /* A missing file is normal on first launch. */
#ifdef _WIN32
    struct _stat info;
    return _stat(path, &info) == 0 ? (info.st_mode & _S_IFREG) != 0 : errno == ENOENT;
#else
    struct stat info;
    return stat(path, &info) == 0 ? S_ISREG(info.st_mode) : errno == ENOENT;
#endif
}

bool layout_path(char *dest, size_t capacity)
{
    if (!dest || !capacity)
        return false;
    int n = format_path(dest, capacity);
    if (n <= 0 || (size_t)n >= capacity ||
        strchr(SEPARATORS, dest[n - 1]) || !prepare_path(dest)) {
        dest[0] = '\0';
        return false;
    }
    return true;
}
