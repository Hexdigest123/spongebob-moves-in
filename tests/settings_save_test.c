/* The volume settings live beside the towns. A failed write must neither harm
 * the old file nor lose the change for good. No audio device is opened. */
#include <stdbool.h>
#include <stdio.h>
#include <errno.h>

static bool deny_read;
static FILE *open_settings(const char *path, const char *mode)
{
    if (deny_read && *mode == 'r') {
        errno = EACCES;
        return NULL;
    }
    return fopen(path,mode);
}

// Fail the read's close even though every MIX1 byte arrived.
static bool fail_close;
static int close_settings(FILE *f)
{
    int result = fclose(f);
    if (!fail_close) return result;
    fail_close = false;
    return EOF;
}

#define fopen open_settings
#define fclose close_settings
#include "platform/mixer.c"
#undef fclose
#undef fopen

#include <stdlib.h>
#ifdef _WIN32
#include <direct.h>
#define make_dir(path) _mkdir(path)
#define remove_dir(path) _rmdir(path)
#else
#include <sys/stat.h>
#include <unistd.h>
#define make_dir(path) mkdir(path,0700)
#define remove_dir(path) rmdir(path)
#endif

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

#define SETTINGS "settings-save-test.audio"
static Game game;
static Mixer mixer;

static bool same(AudioSettings a, AudioSettings b)
{
    return a.muted == b.muted && !memcmp(a.level,b.level,sizeof a.level);
}

static void cleanup(void)
{
    remove(SETTINGS);
    remove(SETTINGS ".lck");
    remove(SETTINGS ".good");
    if (remove(SETTINGS ".tmp")) remove_dir(SETTINGS ".tmp");
}

// What mixer_open does, apart from the audio device.
static void start(void)
{
    mixer = (Mixer){0};
    strcpy(mixer.settings_path,SETTINGS);
    game.sound = mixer.saved = preferences(SETTINGS);
}

static void frame(void) { mixer_update(&mixer,&game,true,.02f); }

static void two_windows(bool on_exit)
{
    cleanup();
    start();
    Mixer other = mixer;
    AudioSettings sound = game.sound;
    SaveLock lock;
    CHECK(save_lock(&lock,SETTINGS) == SAVE_LOCKED);
    game.sound.level[MIX_MUSIC] = 60;
    frame();
    CHECK(mixer.unsaved);
    save_unlock(&lock);
    sound.muted = true;
    mixer_close(&other,&sound);
    CHECK(!other.unsaved && same(preferences(SETTINGS),sound));

    if (on_exit) mixer_close(&mixer,&game.sound);
    else {
        mixer_update(&mixer,&game,false,10);
        CHECK(mixer.unsaved);
        mixer_update(&mixer,&game,true,5);
    }
    AudioSettings expected = sound;
    expected.level[MIX_MUSIC] = 60;
    CHECK(!mixer.unsaved && same(preferences(SETTINGS),expected));

    // Both windows still have their own local sound. A fresh edit from
    // either must leave the other fields alone, even on an ordinary save.
    sound.level[MIX_MOVIE] = 20;
    mixer_close(&other,&sound);
    expected.level[MIX_MOVIE] = 20;
    CHECK(same(preferences(SETTINGS),expected));
    game.sound.level[MIX_EFFECTS] = 30;
    frame();
    expected.level[MIX_EFFECTS] = 30;
    CHECK(!mixer.unsaved && same(preferences(SETTINGS),expected));
}

static void failed_read(void)
{
    start();
    AudioSettings before = game.sound;
    game.sound.level[MIX_AMBIENCE] = 90;
    deny_read = true;
    frame();
    deny_read = false;
    CHECK(mixer.unsaved && same(preferences(SETTINGS),before));
    fail_close = true;
    CHECK(!mixer_close(&mixer,&game.sound));
    CHECK(!fail_close && mixer.unsaved && same(preferences(SETTINGS),before));
    CHECK(!FileExists(SETTINGS ".tmp"));

    // A bad file must not be replaced with defaults, even at exit.
    CHECK(rename(SETTINGS,SETTINGS ".good") == 0);
    FILE *f = fopen(SETTINGS,"wb");
    CHECK(f && fputs("MIX2",f) >= 0 && !fclose(f));
    game.sound.level[MIX_MOVIE] = 40;
    frame();
    mixer_close(&mixer,&game.sound);
    CHECK(mixer.unsaved && GetFileLength(SETTINGS) == 4);
    CHECK(!remove(SETTINGS) && !rename(SETTINGS ".good",SETTINGS));
    mixer_update(&mixer,&game,true,5);
    CHECK(!mixer.unsaved && same(preferences(SETTINGS),game.sound));
}

int main(void)
{
    SetTraceLogLevel(LOG_NONE);
    cleanup();
    CHECK(!atexit(cleanup));
    start();
    AudioSettings first = {.level = {10,20,30,40}}, second = {.level = {90,0,100,5}, .muted = true};
    game.sound = first;
    frame();
    CHECK(same(preferences(SETTINGS),first) && !mixer.unsaved);

    // A folder in the way blocks the staging file, even for root.
    CHECK(!make_dir(SETTINGS ".tmp"));
    game.sound = second;
    for (int i = 0; i < 3; ++i) frame();
    mixer_close(&mixer,&game.sound);
    CHECK(mixer.unsaved && same(preferences(SETTINGS),first));

    // Nothing was changed since, but closing has to try once more.
    CHECK(!remove_dir(SETTINGS ".tmp"));
    frame();
    CHECK(same(preferences(SETTINGS),first)); // Not on every frame.
    mixer_close(&mixer,&game.sound);
    CHECK(!mixer.unsaved && same(preferences(SETTINGS),second));

    // Closing writes only what is missing.
    CHECK(!remove(SETTINGS));
    mixer_close(&mixer,&game.sound);
    CHECK(!FileExists(SETTINGS));

    // The next change also makes up for an earlier failure.
    CHECK(!make_dir(SETTINGS ".tmp"));
    game.sound = first;
    frame();
    CHECK(mixer.unsaved && !remove_dir(SETTINGS ".tmp"));
    game.sound.level[0] = 11;
    frame();
    CHECK(!mixer.unsaved && same(preferences(SETTINGS),game.sound));
    start();
    CHECK(game.sound.level[0] == 11 && game.sound.level[3] == 40 && !game.sound.muted);

    // A competing window's lock also protects its in-progress .tmp file.
    // Once released, an unchanged preference retries without quitting.
    SaveLock lock;
    CHECK(save_lock(&lock,SETTINGS) == SAVE_LOCKED);
    FILE *f = fopen(SETTINGS ".tmp","wb");
    CHECK(f && fputc('!',f) == '!' && !fclose(f));
    game.sound.muted = true;
    frame();
    CHECK(mixer.unsaved && !preferences(SETTINGS).muted);
    f = fopen(SETTINGS ".tmp","rb");
    CHECK(f && fgetc(f) == '!' && fgetc(f) == EOF && !fclose(f));
    save_unlock(&lock);
    mixer_update(&mixer,&game,true,4);
    CHECK(mixer.unsaved && !preferences(SETTINGS).muted);
    mixer_update(&mixer,&game,true,1);
    CHECK(!mixer.unsaved && same(preferences(SETTINGS),game.sound));
    CHECK(!FileExists(SETTINGS ".tmp"));
    two_windows(false);
    two_windows(true);
    failed_read();
    return 0;
}
