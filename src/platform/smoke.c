#include "platform/smoke.h"

#include "core/day.h"
#include "platform/intro.h"
#include "platform/storage.h"
#include "render/rig_data.h"

#include <raylib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

typedef struct {
    const char *path;
    int size;
    unsigned int sha256[8];
} MediaFile;

static const MediaFile media[] = {
#include "town-media.inc"
};

static const char *media_error(const char *root, const MediaFile *file)
{
    char path[4096];
    int n = snprintf(path, sizeof path, "%s%s", root, file->path);
    if (n < 0 || (size_t)n >= sizeof path) return "path too long";
    if (!FileExists(path)) return "missing";
    if (GetFileLength(path) != file->size) return "size mismatch";

    int size = 0;
    unsigned char *data = LoadFileData(path, &size);
    if (!data) return "unreadable";
    const unsigned int *hash = size == file->size ? ComputeSHA256(data, size) : NULL;
    UnloadFileData(data);
    if (!hash) return "read failed";
    if (memcmp(hash, file->sha256, sizeof file->sha256)) return "SHA-256 mismatch";
    return NULL;
}

static bool check_assets(void)
{
    const char *root = GetApplicationDirectory();
    if (!root || !*root) return false;
    size_t count = sizeof media / sizeof *media;
    for (size_t i = 0; i < count; ++i) {
        const char *error = media_error(root, &media[i]);
        if (error) {
            fprintf(stderr, "Smoke test: media %s: %s\n", error, media[i].path);
            return false;
        }
    }
    printf("Smoke test: verified size and SHA-256 of %zu media files\n", count);

    char path[4096];
    int n = snprintf(path, sizeof path, "%sassets/moves-in/%s", root, catalog[PINEAPPLE].path);
    if (n < 0 || (size_t)n >= sizeof path) return false;
    Image image = LoadImage(path);
    if (!IsImageValid(image)) return false;
    UnloadImage(image);

    n = snprintf(path, sizeof path, "%sassets/desktop/rigs/spongebob.rig", root);
    RigData rig;
    if (n < 0 || (size_t)n >= sizeof path || !rig_load(&rig, path)) {
        fprintf(stderr, "Cannot load rig: %s\n", path);
        return false;
    }
    rig_free(&rig);

    const char *sounds[] = {"moves-in/audio/effects/Pop.wav", "desktop/clarinet.wav"};
    for (size_t i = 0; i < sizeof sounds / sizeof *sounds; ++i) {
        n = snprintf(path, sizeof path, "%sassets/%s", root, sounds[i]);
        if (n < 0 || (size_t)n >= sizeof path) return false;
        Wave wave = LoadWave(path);
        if (!IsWaveValid(wave)) return false;
        UnloadWave(wave);
    }
    return true;
}

static bool check_save(void)
{
    const char *override = getenv("TOWN_SAVE_PATH");
    char prefix[4096], path[4096];
    if (!override || !*override || !layout_path(prefix, sizeof prefix)) return false;
    int n = snprintf(path, sizeof path, "%s/layout.town1", prefix);
    if (n < 0 || (size_t)n + sizeof ".lck" > sizeof path) return false;

    FirstDay day, loaded;
    Town town;
    day_init(&day);
    strcpy(day.name, "Smoke test");
    if (!day_town(&day, &town) || !day_build(&day, &town, (Object){PINEAPPLE,13,21}) ||
        !day_start(&day, 0, TOMATO)) return false;
    day_step(&day, 1);
    // Reserve a fresh directory exclusively, including the writer's .tmp and .lck.
#ifdef _WIN32
    if (_mkdir(prefix) != 0) return false;
#else
    if (mkdir(prefix, 0700) != 0) return false;
#endif
    bool saved = day_save(&day, path);
    bool ok = saved && day_load(&loaded, path) && !strcmp(day.name, loaded.name) &&
              loaded.kitchen.jobs[0].food == TOMATO &&
              loaded.kitchen.jobs[0].ticks == day.kitchen.jobs[0].ticks &&
              day_step(&loaded, loaded.kitchen.jobs[0].ticks) && day_collect(&loaded, 0) &&
              loaded.kitchen.stock[TOMATO] > day.kitchen.stock[TOMATO];
    if (saved && remove(path) != 0) ok = false;
    memcpy(path + n, ".lck", sizeof ".lck");
    if (remove(path) != 0) ok = false;
#ifdef _WIN32
    return _rmdir(prefix) == 0 && ok;
#else
    return rmdir(prefix) == 0 && ok;
#endif
}

int smoke_test(void)
{
    SetTraceLogLevel(LOG_WARNING);
    if (!check_assets()) {
        fprintf(stderr, "Smoke test: cannot load packaged game assets\n");
        return EXIT_FAILURE;
    }
    if (!check_movies()) return EXIT_FAILURE;
    if (!check_save()) {
        fprintf(stderr, "Smoke test: save round trip failed; set TOWN_SAVE_PATH to a new disposable prefix\n");
        return EXIT_FAILURE;
    }
    puts("Smoke test passed: assets, save and production");
    return EXIT_SUCCESS;
}
