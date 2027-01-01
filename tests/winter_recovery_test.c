/* A failed close can keep a January 6 town open past midnight. Use real
 * slot locks, shutdown, title cards, keyboard input and hidden rendering. */
#include "core/outfits.h"
#include "core/prizes.h"
#include "editor.h"

static bool away;
static bool focus(void)
{
    bool here = !away;
    away = false;
    return here;
}

#define IsWindowFocused() focus()
#define BASE "winter-recovery-test.v1"
#include "save_loop.h"

enum { PLACE_GOAL = 7, SUIT_GOAL = 14 };
static const char *const paths[] = {BASE ".town1", BASE ".town2", BASE ".town3"};
static SaveLock town_lock, sound_lock;
static int slot, bottles;
static bool claimed, full;
static uint64_t revision;
static time_t midnight, december;

static void cleanup(void)
{
    for (int i = 0; i < SAVE_COUNT; ++i) {
        remove(paths[i]);
        remove(TextFormat("%s.tmp",paths[i]));
        remove(TextFormat("%s.lck",paths[i]));
    }
    remove(AUDIO);
    remove(AUDIO ".tmp");
    remove(AUDIO ".lck");
}

static void prepare(int index, int count, bool first, bool packed)
{
    cleanup();
    slot = index;
    bottles = count;
    claimed = first;
    full = packed;
    wall_seconds = midnight-1;
    FirstDay d;
    day_init(&d);
    d.kitchen.coins = 5000;
    d.kitchen.xp = 900;
    d.harvests = 63;
    d.lots[PINEAPPLE_LOT] = (Cell){11,21};
    d.lots[DAVE_LOT] = (Cell){16,13};
    d.wishes[DAVE].served = 1;
    d.lots[BAKERY_LOT] = (Cell){20,9};
    d.newcomer_line[0] = LINES_DONE;
    d.sectors |= 1<<1;
    CHECK(day_clear(&d,(Cell){10,2},0));
    d.lots[PATRICK_LOT] = (Cell){15,21};
    d.lots[SQUIDWARD_LOT] = (Cell){13,5};
    outfits_step(&d);
    CHECK(outfit_earn(&d,OUTFIT_TREE) && outfit_earn(&d,OUTFIT_SANTA));
    CHECK(season_date(&d,20270106) == SEASON_STARTED);
    d.season.goal = count ? SUIT_GOAL : PLACE_GOAL;
    d.season.told = 1;
    if (count) {
        d.season.count = count;
        d.season.placed = 1;
        d.season.x = 19;
        d.season.y = 21;
        d.season.loading = 600*SIM_HZ;
        CHECK(season_task_start(&d,season_goal(&d)->tasks[0]-1));
        CHECK(season_run(&d,600*SIM_HZ) && d.season.loaded == 1);
        CHECK(day_job(&d,SQUIDWARD).phase == WORK_READY);
        if (claimed) CHECK(season_claim(&d,0));
        if (full) while (prize_win(&d,HOLIDAY_TREE)) {}
    }
    d.saved_at = (int64_t)wall_seconds*SIM_HZ;
    CHECK(day_valid(&d) && day_save_slot(&d,paths[slot],true));
    CHECK(city_slot_inspect(&d,paths[slot],&revision) == STORY_SAVED && revision);
}

static void play(Game *g)
{
    CHECK(IsWindowState(FLAG_WINDOW_HIDDEN) && GetScreenWidth() == VIEW_W/scale);
    CHECK(GetScreenHeight() == VIEW_H/scale && g->panel == TITLE_PANEL);
    for (int i = 0; i < SAVE_COUNT; ++i)
        CHECK(g->saves[i].state == (i == slot ? SLOT_SAVED : SLOT_FREE));
    editor_action(g,(Action){ACT_PLAY,slot});
}

static void failed_close(Game *g, const Mixer *m)
{
    FirstDay saved;
    uint64_t disk;
    CHECK(city_slot_inspect(&saved,paths[slot],&disk) == STORY_SAVED);
    CHECK(saved.season.count == bottles && saved.season.loaded == 1 && !saved.season.over);
    CHECK(day_job(&saved,SQUIDWARD).phase == WORK_READY);
    if (g->panel != SOUND_ERROR_PANEL) CHECK(disk == revision && !saved.saved_fast);
    switch (++step) {
    case 1:
        play(g);
        break;
    case 2:
        CHECK(g->local_date == 20270106 && g->mode == STORY && g->town_slot == slot);
        CHECK(save_lock(&town_lock,paths[slot]) == SAVE_LOCKED && save_lock(&sound_lock,AUDIO) == SAVE_LOCKED);
        key(g,KEY_SPACE);
        key(g,KEY_M);
        close_window = true;
        break;
    case 3:
        CHECK(g->panel == SAVE_ERROR_PANEL && g->dirty && g->sound_unsaved && g->fast);
        close_window = false;
        wall_seconds = midnight+1;
        break;
    case 4:
        CHECK(g->local_date == 20270107 && g->day.season.closed && !g->day.season.over);
        press(g,800,425,ACT_RETRY_SAVE); // Still blocked, even across midnight.
        break;
    case 5:
        CHECK(g->panel == SAVE_ERROR_PANEL && !g->confirm_discard && m->unsaved == MUTE_BIT);
        save_unlock(&town_lock);
        if (full) {
            press(g,640,509,ACT_DISCARD_QUIT);
            press(g,480,425,ACT_DISCARD_QUIT);
        } else press(g,800,425,ACT_RETRY_SAVE);
        break;
    case 6:
        CHECK(g->panel == SOUND_ERROR_PANEL && !g->city && !g->confirm_discard);
        CHECK(saved.saved_fast == !full && saved.season.closed == !full);
        CHECK(full ? disk == revision : disk != revision);
        CHECK(!FileExists(AUDIO));
        save_unlock(&sound_lock);
        press(g,480,445,ACT_RETRY_SAVE);
        break;
    default: CHECK(false);
    }
}

static void paid(FirstDay *d)
{
    CHECK(day_valid(d) && d->season.over && !d->season.loaded && d->season.count == bottles+8);
    CHECK(d->season.claimed == 3 && !season_task_claim(d,SQUIDWARD,NULL));
    CHECK(d->kitchen.coins == 5076 && d->kitchen.xp == 919);
    CHECK(outfit_owned(d,OUTFIT_SQUIDWARD_SANTA));
    CHECK(prizes_stored(d,-1) == (full ? PRIZE_LIMIT : 2));
    CHECK(prizes_stored(d,WINTER_PLANT_2) == !full && prizes_stored(d,WINTER_PLANT_5) == !full);
    for (int i = 0; i < 2; ++i) CHECK(d->season.owed[SEASON_WINTER][i] == full);
}

static void settle(Game *g, const Mixer *m)
{
    static char notice[sizeof g->message];
    FirstDay saved;
    CHECK(day_load(&saved,paths[slot]));
    switch (++step) {
    case 1:
        CHECK(g->sound.muted && saved.saved_fast == !full && saved.season.closed == !full);
        play(g);
        break;
    case 2: {
        CHECK(g->fast == !full && saved.season.over && saved.season.count == bottles+1);
        CHECK(!saved.season.placed && saved.kitchen.coins == 5006 && saved.kitchen.xp == 901);
        CHECK(!outfit_owned(&saved,OUTFIT_SQUIDWARD_SANTA));
        int gifts = (bottles == 119 ? 2 : 1) - claimed;
        CHECK(g->message_time > 0 && g->sound_notice == NO_SOUND_NOTICE);
        CHECK(strstr(g->message,full || !gifts ? "over!" : gifts == 1 ? "1 gift is" : "2 gifts are"));
        CHECK(save_lock(&sound_lock,AUDIO) == SAVE_LOCKED);
        key(g,KEY_M);
        break;
    }
    case 3:
        CHECK(m->unsaved == MUTE_BIT && g->message_time > 0 && !g->sound_notice);
        editor_action(g,(Action){ACT_SEASON_CLAIM,SQUIDWARD});
        if (bottles == 112 && !full) CHECK(strstr(g->message,"Storage"));
        memcpy(notice,g->message,sizeof notice);
        break;
    case 4:
        paid(&saved);
        CHECK(g->new_outfit == OUTFIT_SQUIDWARD_SANTA+1 && g->discovery_ticks == 5*SIM_HZ);
        save_unlock(&sound_lock);
        key(g,KEY_M);
        break;
    case 5:
        CHECK(!m->unsaved && !g->sound_unsaved && preferences(AUDIO).muted);
        CHECK(!g->sound_notice && g->message_time > 0 && !strcmp(g->message,notice));
        CHECK(g->discovery_ticks > 0 && g->new_outfit == OUTFIT_SQUIDWARD_SANTA+1);
        press(g,640,554,ACT_OUTFITS);
        editor_action(g,(Action){ACT_WEAR,OUTFIT_SQUIDWARD_SANTA});
        editor_action(g,(Action){ACT_TITLE,0});
        break;
    case 6:
        paid(&saved);
        CHECK(outfit_worn(&saved,SQUIDWARD) == OUTFIT_SQUIDWARD_SANTA);
        play(g);
        break;
    case 7:
        paid(&g->day);
        CHECK(!g->discovery_ticks && outfit_worn(&g->day,SQUIDWARD) == OUTFIT_SQUIDWARD_SANTA);
        close_window = true;
        break;
    default: CHECK(false);
    }
}

// Switch towns across the cutoff, then return at the next opening. The
// selector must keep the closed event intact until that town actually runs.
static void next_winter(Game *g, const Mixer *m)
{
    FirstDay saved;
    CHECK(day_load(&saved,paths[slot]) && !m->unsaved);
    switch (++step) {
    case 1:
        play(g);
        break;
    case 2:
        CHECK(save_lock(&town_lock,paths[slot]) == SAVE_LOCKED);
        editor_action(g,(Action){ACT_TITLE,0});
        break;
    case 3:
        CHECK(g->panel == SAVE_ERROR_PANEL && g->save_switch && g->dirty);
        wall_seconds = midnight+1;
        break;
    case 4:
        CHECK(g->day.season.closed && !saved.season.closed);
        press(g,800,425,ACT_RETRY_SAVE);
        break;
    case 5:
        CHECK(g->panel == SAVE_ERROR_PANEL && g->day.season.closed && !saved.season.closed);
        save_unlock(&town_lock);
        press(g,800,425,ACT_RETRY_SAVE);
        break;
    case 6: {
        CHECK(g->panel == TITLE_PANEL && g->saves[slot].day.season.closed);
        CHECK(saved.season.closed && !saved.season.over && saved.season.count == bottles);
        CHECK(saved.kitchen.coins == 5000 && saved.kitchen.xp == 900);
        // Simulate a partial write left behind before replacement.
        FILE *f = fopen(TextFormat("%s.tmp",paths[slot]),"wb");
        CHECK(f && fwrite("BBF1",1,4,f) == 4 && !fclose(f));
        wall_seconds = december;
        play(g);
        break;
    }
    case 7: case 8:
        CHECK(saved.season.over && saved.season.count == bottles+1);
        CHECK(saved.kitchen.coins == 5006 && saved.kitchen.xp == 901);
        CHECK(!FileExists(TextFormat("%s.tmp",paths[slot])));
        CHECK(g->storage_gifts == 1 + (bottles == 119) - claimed);
        // The script clock starts at launch. Only the second frame has elapsed time.
        if (step == 8) key(g,0);
        break;
    case 9:
        CHECK(saved.season.opened == 20271201 && !saved.season.count);
        CHECK(g->new_outfit == OUTFIT_SQUIDWARD_SANTA+1 && g->pending_season_greeting);
        CHECK(g->storage_gifts == 2-claimed && strstr(g->message,claimed ? "1 gift is" : "2 gifts are"));
        CHECK(bottles == 119 ? g->message_time < 2.5f : g->message_time == 2.5f);
        g->message_time = .01f;
        key(g,0);
        break;
    case 10:
        CHECK(!g->pending_season_greeting && !g->storage_gifts);
        CHECK(!strcmp(g->message,season_def(&g->day)->opening));
        editor_action(g,(Action){ACT_TITLE,0});
        break;
    case 11:
        CHECK(g->saves[slot].day.kitchen.coins == 5076);
        play(g);
        break;
    case 12:
        CHECK(!g->pending_season_greeting && !g->storage_gifts && !g->message_time);
        CHECK(!season_task_claim(&g->day,SQUIDWARD,NULL) && !season_claim(&g->day,0));
        CHECK(saved.kitchen.coins == 5076 && saved.kitchen.xp == 919);
        CHECK(outfit_owned(&saved,OUTFIT_SQUIDWARD_SANTA));
        CHECK(prizes_stored(&saved,WINTER_PLANT_2) == 1 && prizes_stored(&saved,WINTER_PLANT_5) == 1);
        close_window = true;
        break;
    default: CHECK(false);
    }
}

static void preview(Game *g, const Mixer *m)
{
    static unsigned long long tick;
    switch (++step) {
    case 1: play(g); break;
    case 2:
        editor_action(g,(Action){ACT_SEASON,0});
        editor_action(g,(Action){ACT_SEASON_PLACE,0});
        CHECK(g->tool == PLACE && g->season_prop && !g->pinned);
        key(g,KEY_ENTER);
        CHECK(save_lock(&sound_lock,AUDIO) == SAVE_LOCKED);
        key(g,KEY_M);
        break;
    case 3: case 4:
        CHECK(!g->sound_notice && g->message_time > 0 && strstr(g->message,"open spot"));
        CHECK(m->unsaved == (step == 3 ? MUTE_BIT : 0));
        if (step == 3) {
            save_unlock(&sound_lock);
            key(g,KEY_M);
        } else {
            g->preview = (Object){BOTTLE_SHOOTER,19,21};
            g->pinned = true;
        }
        break;
    case 5:
        away = true;
        wall_seconds = midnight+1;
        break;
    case 6:
        CHECK(g->day.season.closed && g->local_date == 20270107 && g->pinned);
        tick = g->clock.ticks;
        key(g,KEY_ENTER);
        CHECK(g->tool == BROWSE && g->panel == SEASON_PANEL && !g->pinned && !g->season_prop);
        key(g,KEY_ESCAPE);
        break;
    case 7:
        CHECK(g->clock.ticks == tick && !g->day.season.placed);
        break;
    case 8:
        CHECK(g->day.season.over && !g->day.season.count && !prize_count(&g->day,-1));
        close_window = true;
        break;
    default: CHECK(false);
    }
}

static void run(void (*scenario)(Game *, const Mixer *), int steps)
{
    step = 0;
    close_window = false;
    script = scenario;
    int result = run_game();
    if (!display) exit(77);
    CHECK(result == EXIT_SUCCESS && step == steps);
}

int main(void)
{
    struct tm end = {.tm_year=127,.tm_mday=7,.tm_isdst=-1};
    struct tm start = {.tm_year=127,.tm_mon=11,.tm_mday=1,.tm_isdst=-1};
    midnight = mktime(&end);
    december = mktime(&start);
    CHECK(midnight > 0 && december > midnight && !atexit(cleanup));
    frame_seconds = .08;
    for (scale = 2; scale >= 1; --scale) {
        prepare(0,0,false,false);
        run(preview,8);
        for (int i = 0; i < 5; ++i) {
            prepare(i%SAVE_COUNT,i < 2 ? 112 : 119,i%2,i == 4);
            run(failed_close,6);
            run(settle,7);
            FirstDay saved;
            CHECK(day_load(&saved,paths[slot]));
            paid(&saved);
            printf("%dx%d slot %d: %d bottles, %d outstanding, full=%d, paid once, suit worn\n",
                   VIEW_W/scale,VIEW_H/scale,slot+1,bottles,2-claimed,full);
            if (!full) {
                prepare(slot,bottles,claimed,false);
                run(next_winter,12);
                printf("Closed-event retry: %d new gifts, then greeting, +76 coins and +19 XP once\n",2-claimed);
            }
        }
    }
    return 0;
}
