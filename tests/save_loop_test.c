/* Script the desktop loop with a hidden window, no audio, and two clocks.
 * The wall clock advances once while the town is closed. The frame clock
 * lets a blocked autosave reach its retry deadline without a real wait. */
#include "core/save_file.h"
#include "editor.h"
#include "platform/intro.h"
#include "platform/mixer.h"
#include "platform/storage.h"
#include "platform/wall_clock.h"

static int pressed_key;
#define IsKeyPressed(k) ((k) == pressed_key)
#include "platform/input.c"
#undef IsKeyPressed

// Exercise the real settings writer, including shutdown, with no audio device.
#define InitAudioDevice() ((void)0)
#define IsAudioDeviceReady() false
#include "platform/mixer.c"

#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

#define BASE "save-loop-test.v1"
#define SLOT BASE ".town1"
#define AUDIO BASE ".audio"
static int step;
static double frame_seconds = 1, advance;
static bool display, missing, close_window;
static Art art;
static FirstDay original;
static SaveLock town_lock;
static void (*script)(Game *game, const Mixer *mixer);

bool layout_path(char *dest, size_t capacity)
{
    CHECK(capacity >= sizeof BASE);
    if (missing) {
        *dest = 0;
        return false;
    }
    strcpy(dest, BASE);
    return true;
}

static bool fixed_time(struct timespec *now)
{
    *now = (struct timespec){.tv_sec = 1700000000};
    return true;
}

#define wall_time fixed_time
#define SetConfigFlags(flags) SetConfigFlags(FLAG_WINDOW_HIDDEN)
#define IsWindowReady() (display = IsWindowReady())
#define IsWindowFocused() true
#define IsWindowMinimized() false
#define WindowShouldClose() close_window
#define GetTime() (step * frame_seconds + advance)
#define editor_update(g,a,dt) script(g,&mixer)
#define available_movies() 0
#define play_intro(s,m) ((void)(m), false)
#include "platform/loop.c"
#undef editor_update

static void key(Game *g, int code)
{
    pressed_key = code;
    editor_update(g,&art,(float)frame_seconds);
    pressed_key = 0;
}

static void press(Game *g, int x, int y, ActionType type)
{
    g->pointer = (Vector2){x,y};
    Action hit = menus(g,&art,false);
    CHECK(hit.type == type);
    editor_action(g,hit);
}

static void town_retry(Game *g, const Mixer *mixer)
{
    static SaveLock lock;
    FirstDay saved;
    CHECK(day_load(&saved,SLOT));
    switch (++step) {
    case 1:
        CHECK(g->panel == TITLE_PANEL && g->saves[0].state == SLOT_SAVED);
        editor_action(g,(Action){ACT_PLAY,0});
        break;
    case 2:
        CHECK(g->mode == STORY && !g->dirty);
        CHECK(saved.kitchen.jobs[0].ticks == original.kitchen.jobs[0].ticks - SIM_HZ);
        CHECK(saved.saved_at == original.saved_at + SIM_HZ);
        CHECK(save_lock(&lock,SLOT) == SAVE_LOCKED);
        CHECK(day_start(&g->day,1,TOMATO));
        g->dirty = true;
        break;
    case 3:
        CHECK(g->dirty && city_slot_busy(g->city) && !city_slot_conflict(g->city));
        CHECK(g->message_time > 0 && saved.kitchen.coins == original.kitchen.coins);
        editor_action(g,(Action){ACT_TITLE,0});
        break;
    case 4:
        CHECK(g->panel == SAVE_ERROR_PANEL && g->save_switch && g->dirty);
        editor_action(g,(Action){ACT_DISCARD_SWITCH,0});
        CHECK(!g->confirm_discard);
        editor_action(g,(Action){ACT_CLOSE,0});
        save_unlock(&lock);
        break;
    case 5: case 6: case 7: case 8:
        CHECK(g->dirty && saved.kitchen.coins == original.kitchen.coins);
        break;
    case 9:
        CHECK(!g->dirty && !city_slot_busy(g->city) && g->clock.ticks > 0);
        CHECK(saved.kitchen.coins == g->day.kitchen.coins && saved.kitchen.coins < original.kitchen.coins);
        CHECK(saved.kitchen.jobs[1].food == TOMATO);
        editor_action(g,(Action){ACT_TITLE,0});
        break;
    case 10:
        CHECK(g->panel == TITLE_PANEL && g->saves[0].day.kitchen.coins == saved.kitchen.coins);
        CHECK(save_lock(&lock,AUDIO) == SAVE_LOCKED);
        editor_action(g,(Action){ACT_MUTE,0});
        break;
    case 11:
        CHECK(mixer->unsaved == MUTE_BIT && g->sound_unsaved && !FileExists(AUDIO));
        CHECK(g->message_time > 0 && g->sound_notice == SOUND_SAVE_PENDING);
        editor_action(g,(Action){ACT_SOUND,0});
        save_unlock(&lock);
        press(g,735,600,ACT_RETRY_SAVE);
        break;
    case 12:
        CHECK(!g->sound_unsaved && !g->retry_sound && preferences(AUDIO).muted);
        CHECK(save_lock(&lock,AUDIO) == SAVE_LOCKED);
        editor_action(g,(Action){ACT_MUTE,0});
        editor_action(g,(Action){ACT_CLOSE,0});
        editor_action(g,(Action){ACT_PLAY,1});
        CHECK(g->panel == NAME_PANEL);
        break;
    case 13:
        CHECK(g->panel == NAME_PANEL && g->sound_notice == SOUND_SAVE_PENDING && g->message_time > 0);
        editor_action(g,(Action){ACT_CREATE,0}); // Close during the intro.
        break;
    case 14:
        CHECK(g->panel == SOUND_ERROR_PANEL && !g->confirm_discard);
        press(g,800,445,ACT_DISCARD_QUIT);
        CHECK(g->confirm_discard);
        press(g,800,445,ACT_CLOSE); // A double click can't confirm.
        CHECK(!g->confirm_discard && !g->quit);
        press(g,800,445,ACT_DISCARD_QUIT);
        close_window = true;
        break;
    case 15:
        CHECK(g->panel == SOUND_ERROR_PANEL && !g->quit && !g->confirm_discard);
        close_window = false;
        press(g,800,445,ACT_DISCARD_QUIT);
        break;
    case 16:
        save_unlock(&lock); // Even a newly writable file must stay untouched.
        press(g,480,445,ACT_DISCARD_QUIT);
        CHECK(g->quit);
        break;
    default:
        CHECK(false);
    }
}

static void sound_retry(Game *g, const Mixer *mixer)
{
    static SaveLock sound_lock;
    switch (++step) {
    case 1:
        CHECK(g->panel == TITLE_PANEL && g->saves[0].state == SLOT_INVALID);
        editor_action(g,(Action){ACT_SOUND,0});
        editor_action(g,(Action){ACT_QUIETER,MIX_MUSIC});
        break;
    case 2:
        CHECK(mixer->unsaved == (1u << MIX_MUSIC) && g->sound_notice == NO_SOUND_NOTICE);
        CHECK(g->sound_unsaved && g->sound.level[MIX_MUSIC] == 60);
        missing = false;
        editor_action(g,(Action){ACT_CLOSE,0});
        editor_action(g,(Action){ACT_SANDBOX,0});
        break;
    case 3:
        editor_action(g,(Action){ACT_TITLE,0});
        break;
    case 4:
        CHECK(g->panel == TITLE_PANEL && g->saves[0].state == SLOT_SAVED);
        CHECK(!g->sound_unsaved && g->sound.muted && preferences(AUDIO).muted);
        CHECK(preferences(AUDIO).level[MIX_MUSIC] == 60);
        editor_action(g,(Action){ACT_PLAY,0});
        break;
    case 5:
        CHECK(g->mode == STORY && save_lock(&town_lock,SLOT) == SAVE_LOCKED);
        CHECK(save_lock(&sound_lock,AUDIO) == SAVE_LOCKED);
        editor_action(g,(Action){ACT_MUTE,0});
        editor_action(g,(Action){ACT_QUIT,0});
        break;
    case 6:
        CHECK(g->panel == SAVE_ERROR_PANEL && g->sound_unsaved && g->dirty);
        save_unlock(&town_lock);
        press(g,800,425,ACT_RETRY_SAVE);
        break;
    case 7:
        CHECK(g->panel == SOUND_ERROR_PANEL && !g->confirm_discard && !g->dirty);
        CHECK(!g->city && save_lock(&town_lock,SLOT) == SAVE_LOCKED);
        press(g,480,445,ACT_RETRY_SAVE);
        break;
    case 8:
        CHECK(g->panel == SOUND_ERROR_PANEL && g->message_time > 0);
        save_unlock(&sound_lock);
        press(g,480,445,ACT_RETRY_SAVE);
        break;
    default:
        CHECK(false);
    }
}

static void check_sound(const Game *g, const Mixer *mixer, unsigned pending,
                        SoundNotice notice, int music, bool muted)
{
    CHECK(mixer->unsaved == pending && g->sound_unsaved == (pending != 0) && !g->retry_sound);
    CHECK(g->sound_notice == notice);
    if (notice != NO_SOUND_NOTICE) CHECK(g->message_time > 0 && g->message[0]);
    const unsigned char expected[] = {'M','I','X','1',music,50,70,70,muted};
    unsigned char disk[sizeof expected];
    FILE *f = fopen(AUDIO,"rb");
    CHECK(f && fread(disk,1,sizeof disk,f) == sizeof disk && fgetc(f) == EOF && !ferror(f));
    CHECK(!fclose(f) && !memcmp(disk,expected,sizeof disk));
}

// Make the next edit while the previous result is still visible, including
// after Esc to the selector and through Pause back to the town.
static void sound_notices(Game *g, const Mixer *mixer)
{
    static SaveLock lock;
    static char other[sizeof g->message];
    switch (++step) {
    case 1:
        CHECK(g->panel == TITLE_PANEL && save_lock(&lock,AUDIO) == SAVE_LOCKED);
        editor_action(g,(Action){ACT_SOUND,0});
        press(g,540,270,ACT_QUIETER);
        advance += 5; // The next focused frame reaches the automatic retry.
        break;
    case 2:
        check_sound(g,mixer,1u << MIX_MUSIC,SOUND_SAVE_PENDING,60,false);
        save_unlock(&lock);
        break;
    case 3:
        check_sound(g,mixer,0,SOUND_SAVE_SUCCESS,50,false);
        CHECK(save_lock(&lock,AUDIO) == SAVE_LOCKED);
        key(g,KEY_M);
        break;
    case 4:
        CHECK(g->panel == SOUND_PANEL && g->sound.muted);
        check_sound(g,mixer,MUTE_BIT,SOUND_SAVE_PENDING,50,false);
        save_unlock(&lock);
        press(g,860,270,ACT_LOUDER); // The edit also retries Mute.
        break;
    case 5:
        check_sound(g,mixer,0,SOUND_SAVE_SUCCESS,60,true);
        key(g,KEY_ESCAPE);
        break;
    case 6:
        CHECK(g->panel == TITLE_PANEL && save_lock(&lock,AUDIO) == SAVE_LOCKED);
        check_sound(g,mixer,0,SOUND_SAVE_SUCCESS,60,true);
        key(g,KEY_M);
        break;
    case 7:
        CHECK(!g->sound.muted);
        check_sound(g,mixer,MUTE_BIT,SOUND_SAVE_PENDING,60,true);
        save_unlock(&lock);
        key(g,KEY_M);
        break;
    case 8:
        check_sound(g,mixer,0,NO_SOUND_NOTICE,60,true);
        CHECK(g->message_time == 0);
        editor_action(g,(Action){ACT_SOUND,0});
        break;
    case 9:
        CHECK(g->panel == SOUND_PANEL && g->message_time == 0 && !g->sound_unsaved);
        key(g,KEY_ESCAPE);
        editor_action(g,(Action){ACT_PLAY,0});
        break;
    case 10:
        CHECK(g->mode == STORY && save_lock(&lock,AUDIO) == SAVE_LOCKED);
        key(g,KEY_M);
        break;
    case 11:
        check_sound(g,mixer,MUTE_BIT,SOUND_SAVE_PENDING,60,true);
        save_unlock(&lock);
        key(g,KEY_ESCAPE);
        editor_action(g,(Action){ACT_SOUND,0});
        press(g,735,600,ACT_RETRY_SAVE);
        break;
    case 12: case 13:
        CHECK(g->panel == (step == 12 ? SOUND_PANEL : PAUSE_PANEL));
        check_sound(g,mixer,0,SOUND_SAVE_SUCCESS,60,false);
        key(g,KEY_ESCAPE);
        break;
    case 14:
        CHECK(g->panel == NO_PANEL && save_lock(&lock,AUDIO) == SAVE_LOCKED);
        check_sound(g,mixer,0,SOUND_SAVE_SUCCESS,60,false);
        key(g,KEY_M);
        break;
    case 15:
        check_sound(g,mixer,MUTE_BIT,SOUND_SAVE_PENDING,60,false);
        save_unlock(&lock);
        key(g,KEY_M);
        break;
    case 16:
        check_sound(g,mixer,0,NO_SOUND_NOTICE,60,false);
        CHECK(g->message_time == 0 && save_lock(&lock,AUDIO) == SAVE_LOCKED);
        key(g,KEY_M);
        break;
    case 17:
        check_sound(g,mixer,MUTE_BIT,SOUND_SAVE_PENDING,60,false);
        editor_action(g,(Action){ACT_SKY,0});
        memcpy(other,g->message,sizeof other);
        key(g,KEY_ESCAPE);
        editor_action(g,(Action){ACT_SOUND,0});
        press(g,735,600,ACT_RETRY_SAVE);
        break;
    case 18:
        check_sound(g,mixer,MUTE_BIT,NO_SOUND_NOTICE,60,false);
        CHECK(g->message_time > 0 && !memcmp(other,g->message,sizeof other));
        save_unlock(&lock);
        press(g,735,600,ACT_RETRY_SAVE);
        break;
    case 19:
        check_sound(g,mixer,0,NO_SOUND_NOTICE,60,true);
        CHECK(g->message_time > 0 && !memcmp(other,g->message,sizeof other));
        close_window = true;
        break;
    default:
        CHECK(false);
    }
}

static void cleanup(void)
{
    remove(SLOT);
    remove(SLOT ".lck");
    remove(SLOT ".tmp");
    remove(AUDIO);
    remove(AUDIO ".tmp");
    remove(AUDIO ".lck");
}

int main(void)
{
    Town town;
    cleanup();
    day_init(&original);
    CHECK(day_town(&original,&town) && day_build(&original,&town,(Object){PINEAPPLE,11,22}));
    CHECK(day_start(&original,0,TOMATO));
    original.saved_at = (INT64_C(1700000000)-1)*SIM_HZ;
    CHECK(day_save_slot(&original,SLOT,true));
    CHECK(!atexit(cleanup));
    script = town_retry;
    int result = run_game();
    if (!display) return 77;
    CHECK(result == EXIT_SUCCESS && step == 16 && preferences(AUDIO).muted);
    CHECK(!FileExists(BASE ".town2"));
    step = 0;
    missing = true;
    script = sound_retry;
    CHECK(run_game() == EXIT_SUCCESS && step == 8);
    save_unlock(&town_lock); // No further town write while retrying sound.
    CHECK(!preferences(AUDIO).muted && preferences(AUDIO).level[MIX_MUSIC] == 60);
    step = 0;
    frame_seconds = .08;
    script = sound_notices;
    CHECK(run_game() == EXIT_SUCCESS && step == 19);
    return 0;
}
