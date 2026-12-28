/* Headless first-day conversations: use the same action boundary as the loop. */
#include "editor.h"
#include "dialogue.h"
#include "core/level.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;

static void act(ActionType type, int value)
{
    int before = story_stage(&game.day);
    editor_action(&game,(Action){type,value});
    story_milestone(&game,before);
}

static void click(float x, float y, ActionType type)
{
    game.pointer = (Vector2){x,y};
    Action hit = menus(&game,&art,false);
    CHECK(hit.type == type);
    act(hit.type,hit.value);
}

static void breathe(void)
{
    CHECK(game.panel == NO_PANEL && game.talk_pause == TALK_PAUSE);
    story_talk_step(&game,TALK_PAUSE-1);
    story_milestone(&game,story_stage(&game.day));
    CHECK(game.panel == NO_PANEL && game.talk_pause == 1);
    story_talk_step(&game,1);
    story_milestone(&game,story_stage(&game.day));
}

static void play(int scene, Panel resume)
{
    const int counts[] = {2,2,3,2,5,day_expansions(&game.day) ? 3 : 9,2,3};
    static const int speakers[][9] = {
        [TALK_INTRO] = {SPONGEBOB,SPONGEBOB},
        [TALK_PINEAPPLE] = {SPONGEBOB,KRABS},
        [TALK_COOK] = {KRABS,SPONGEBOB,SPONGEBOB},
        [TALK_DAVE] = {DAVE,DAVE},
        [TALK_LUNCH] = {DAVE,KRABS,SPONGEBOB,KRABS,SPONGEBOB},
        [TALK_BAKERY] = {COOK_SPEAKER,COOK_SPEAKER,KRABS,REALTOR_SPEAKER,SPONGEBOB,
                         REALTOR_SPEAKER,SPONGEBOB,REALTOR_SPEAKER,KRABS},
        [TALK_LAND] = {REALTOR_SPEAKER,SPONGEBOB},
        [TALK_CLEAR] = {DAVE,SPONGEBOB,KRABS}
    };
    FirstDay before;
    memcpy(&before,&game.day,sizeof before);
    CHECK(game.panel == TALK_PANEL && game.talk_scene == scene);
    if (game.pending_talk) CHECK(story_stage(&game.day) > scene && game.pending_talk == scene+1);
    else CHECK(story_stage(&game.day) == scene);
    click(62,64,ACT_BLOCK); // Pause underneath the dialogue.
    act(ACT_GUIDE,0);
    act(ACT_SPEED,0);
    act(ACT_START_JOB,BURGER);
    CHECK(!game.fast);
    for (int i = 0; i < counts[scene]; ++i) {
        CHECK(game.panel == TALK_PANEL && game.talk_scene == scene && game.talk_index == i);
        const StoryLine *line = story_line(scene,i);
        CHECK(line && line->who == speakers[scene][i] && line->text && *line->text);
        CHECK(story_has_next(&game.day,scene,i) == (i+1 < counts[scene]));
        if (i == 1) act(ACT_TALK_NEXT,0); // Enter
        else click(1090,554,ACT_TALK_NEXT);
    }
    CHECK(game.panel == resume && game.talk_pause == TALK_PAUSE);
    before.talk_moment = 0;
    before.talk_page = 0;
    CHECK(!memcmp(&before,&game.day,sizeof before));
}

// Bill comes by once the open Bakery has no more lessons to give.
static void bill(void)
{
    static const int speakers[BILL_LINES] = {DAVE,BILL,DAVE,KRABS,BILL};
    FirstDay before;
    memcpy(&before,&game.day,sizeof before);
    CHECK(!game.pending_talk && day_unlocked(&game.day,BILL_LOT));
    for (int i = 0; i < BILL_LINES; ++i) {
        CHECK(game.panel == TALK_PANEL && game.talk_scene == TALK_BILL && game.talk_index == i);
        CHECK(game.day.newcomer_line[0] == i+1 && story_line(TALK_BILL,i)->who == speakers[i]);
        click(1090,554,ACT_TALK_NEXT);
    }
    CHECK(game.panel == NO_PANEL && !story_line(TALK_BILL,BILL_LINES));
    before.newcomer_line[0] = LINES_DONE;
    CHECK(!memcmp(&before,&game.day,sizeof before));
}

static void place(int lot, int x, int y)
{
    int stage = story_stage(&game.day);
    act(ACT_GUIDE,0);
    CHECK(game.panel == TASK_PANEL);
    click(980,289,ACT_LOT);
    CHECK(game.tool == PLACE && game.preview.kind == lot_kinds[lot]);
    game.preview.x = x;
    game.preview.y = y;
    game.pinned = true;
    act(ACT_CONFIRM,0);
    CHECK(day_placed(&game.day,lot) && !day_built(&game.day,lot));
    CHECK(game.panel == NO_PANEL && story_stage(&game.day) == stage);
    if (lot == DAVE_LOT) {
        story_click(&game,day_lot_index(&game.day,lot));
        CHECK(game.panel == CONSTRUCTION_PANEL && !day_present(&game.day,DAVE));
        int jelly = game.day.jelly;
        CHECK(jelly >= 2);
        act(ACT_SKIP_BUILD,lot); // The loop checks milestones after input.
        CHECK(game.day.jelly == jelly-2);
    } else {
        story_build_step(&game,build_ticks(lot)-1);
        CHECK(game.panel == NO_PANEL && story_stage(&game.day) == stage);
        bool reading = lot == BAKERY_LOT && day_has_cleared(&game.day);
        if (reading) act(ACT_GUIDE,0);
        story_build_step(&game,1);
        if (reading) {
            CHECK(game.panel == TASK_PANEL && game.pending_talk == TALK_BAKERY);
            act(ACT_CLOSE,0);
        }
    }
    CHECK(day_built(&game.day,lot) && game.tool == BROWSE);
}

static void check_speech(void)
{
    game.speech = SPEECH_NONE;
    act(ACT_RESIDENT,SPONGEBOB);
    CHECK(game.focus_who == SPONGEBOB && game.speech == SPEECH_SELECT);
    story_deselect(&game);
    CHECK(day_moment_ready(&game.day,SPONGEBOB,0));
    int xp = game.day.kitchen.xp, jelly = game.day.jelly;
    game.speech = SPEECH_NONE;
    act(ACT_MOMENT_CLAIM,SPONGEBOB);
    CHECK(game.speech == SPEECH_FINISH);
    game.speech = SPEECH_NONE;
    act(ACT_MOMENT_CLAIM,SPONGEBOB);
    CHECK(game.speech == SPEECH_NONE && game.day.kitchen.xp == xp+1 && game.day.jelly == jelly+1);
}

static void grill(void)
{
    act(ACT_FIND,KRUSTY_KRAB);
    story_click(&game,game.find_index);
    CHECK(game.panel == PRODUCTION_PANEL && game.station == GRILL);
}

static void reload(void)
{
    // The opening lessons before the Bakery need no dialogue state.
    FirstDay before = game.day;
    const char *path = "dialogue_test.v1";
    CHECK(city_slot_save(game.city,path));
    FILE *file = fopen(path,"rb");
    char header[4];
    CHECK(file && fread(header,1,sizeof header,file) == sizeof header);
    CHECK(fclose(file) == 0 && !memcmp(header,day_expansions(&before) ? "BBC2" : "BBD3",4));
    city_free(game.city);
    game_init(&game);
    game.mode = STORY;
    CHECK(city_slot_load(&game.city,path,1234) && city_attach(game.city,&game.day));
    game.talk_past = talk_past(&game.day);
    CHECK(remove(path) == 0);
    CHECK(day_town(&game.day,&game.town));
    story_camera(&game.camera);
    story_neighbors(&game);
    story_milestone(&game,story_stage(&game.day));
    CHECK(game.panel == NO_PANEL && !game.pending_talk && story_stage(&game.day) == story_stage(&before));
    CHECK(day_expansions(&game.day) == day_expansions(&before) && day_has_cleared(&game.day) == day_has_cleared(&before));
    CHECK(game.day.kitchen.coins == before.kitchen.coins && game.day.kitchen.xp == before.kitchen.xp &&
          game.day.jelly == before.jelly);
}

static void check_cooking(void)
{
    FirstDay *d = &game.day;
    Kitchen *k = &d->kitchen;
    d->harvests = 3; // Both starter crops; stock enough ingredients for two jobs.
    k->coins = 200;
    for (int i = 0; i < FOOD_COUNT; ++i) k->stock[i] = 2*recipes[BURGER].needs[i];
    grill();
    int xp = k->xp, jelly = d->jelly;
    act(ACT_START_JOB,BURGER);
    CHECK(k->jobs[job_slot(GRILL,0)].food == BURGER);
    CHECK(k->coins == 210 && k->xp == xp+10 && d->jelly == jelly+2);
    play(TALK_COOK,PRODUCTION_PANEL);
    CHECK(game.station == GRILL && available_slot(&game) == job_slot(GRILL,1));
    story_talk(&game,TALK_COOK);
    CHECK(game.panel == PRODUCTION_PANEL);
    act(ACT_CLOSE,0);
    breathe();
    grill();
    story_talk(&game,TALK_COOK);
    CHECK(game.panel == TALK_PANEL);
    click(1090,635,ACT_TALK_SKIP);
    CHECK(game.panel == PRODUCTION_PANEL && game.station == GRILL);
    act(ACT_CLOSE,0);

    reload();
    CHECK(story_stage(d) == TALK_COOK);
    grill();
    act(ACT_START_JOB,BURGER);
    CHECK(game.panel == PRODUCTION_PANEL && k->jobs[job_slot(GRILL,1)].food == BURGER);
    CHECK(k->coins == 210 && k->xp == xp+10 && d->jelly == jelly+2);
    day_step(d,recipes[BURGER].seconds*SIM_HZ);
    act(ACT_COLLECT,job_slot(GRILL,0));
    CHECK(k->stock[BURGER] == 1 && game.panel == PRODUCTION_PANEL);
    act(ACT_CLOSE,0);
}

static void expand(void)
{
    int coins = game.day.kitchen.coins, xp = game.day.kitchen.xp;
    act(ACT_PARCEL,1);
    act(ACT_EXPAND,0);
    CHECK(day_expansions(&game.day) == 1 && game.day.kitchen.coins == coins && game.day.kitchen.xp == xp+25);
}

static void clear_piece(void)
{
    int coins = game.day.kitchen.coins, xp = game.day.kitchen.xp;
    game.panel = CLEAR_PANEL;
    game.clear_cell = (Cell){10,2};
    game.clear_part = 0;
    game.clear_kind = FLOWERS;
    act(ACT_CLEAR,0);
    CHECK(day_has_cleared(&game.day) && game.day.kitchen.xp == xp+30);
    CHECK(game.day.kitchen.coins == coins-5+25+level_rewards(xp,xp+30).coins);
}

static void tutorial(bool early_land, bool early_clear)
{
    game_init(&game);
    game.mode = STORY;
    day_init(&game.day);
    game.city = city_import(&game.day,1234);
    CHECK(city_attach(game.city,&game.day));
    CHECK(day_town(&game.day,&game.town));
    story_camera(&game.camera);
    story_talk(&game,TALK_INTRO);
    play(TALK_INTRO,NO_PANEL);
    breathe();

    if (early_land) {
        expand();
        CHECK(game.panel == NO_PANEL && story_stage(&game.day) == TALK_INTRO);
        if (early_clear) clear_piece();
        CHECK(game.panel == NO_PANEL && story_stage(&game.day) == TALK_INTRO && !game.pending_talk);
        CHECK(!day_unlocked(&game.day,PATRICK_LOT) && !day_unlocked(&game.day,SQUIDWARD_LOT));
        reload();
    }
    place(PINEAPPLE_LOT,11,22);
    play(TALK_PINEAPPLE,NO_PANEL);
    breathe();
    CHECK(game.day.kitchen.coins == (early_clear ? 130 : 110));
    check_speech();
    check_cooking();
    int coins = game.day.kitchen.coins;
    place(DAVE_LOT,20,21);
    play(TALK_DAVE,NO_PANEL);
    breathe();
    CHECK(game.day.kitchen.coins == coins-DAVE_PRICE+10);

    coins = game.day.kitchen.coins;
    int xp = game.day.kitchen.xp;
    act(ACT_MEAL,BURGER);
    CHECK(game.drag_food == BURGER);
    int before = story_stage(&game.day);
    story_drop(&game,DAVE);
    story_milestone(&game,before);
    play(TALK_LUNCH,NO_PANEL);
    breathe();
    CHECK(game.day.wishes[DAVE].served == 1 && !game.day.kitchen.stock[BURGER]);
    coins += 57 + level_rewards(xp,game.day.kitchen.xp).coins;
    CHECK(game.day.kitchen.coins == coins);

    story_talk(&game,TALK_LUNCH);
    act(ACT_TALK_NEXT,0);
    CHECK(game.panel == TALK_PANEL && game.talk_index == 1);
    act(ACT_CLOSE,0); // Esc dismisses the conversation without pausing.
    CHECK(game.panel == NO_PANEL);
    breathe();
    act(ACT_GUIDE,0);
    CHECK(game.panel == TASK_PANEL && game.day.kitchen.coins == coins);
    act(ACT_CLOSE,0);
    CHECK(!day_unlocked(&game.day,PATRICK_LOT) && !day_unlocked(&game.day,SQUIDWARD_LOT));
    xp = game.day.kitchen.xp;
    place(BAKERY_LOT,20,9);
    play(TALK_BAKERY,NO_PANEL);
    breathe();
    CHECK(game.day.kitchen.coins == coins-BAKERY_PRICE && game.day.kitchen.xp == xp);
    if (!early_land) {
        bill();
        breathe();
        expand();
    }
    if (!early_clear) {
        play(TALK_LAND,NO_PANEL);
        breathe();
        if (early_land) {
            bill();
            breathe();
        }
        story_milestone(&game,story_stage(&game.day));
        CHECK(game.panel == NO_PANEL && !day_unlocked(&game.day,PATRICK_LOT));
        clear_piece();
    }
    play(TALK_CLEAR,NO_PANEL);
    breathe();
    if (early_clear) {
        bill();
        breathe();
    }
    CHECK(game.panel == TALK_PANEL && game.talk_scene == TALK_ROCK);
    act(ACT_TALK_SKIP,0);
    breathe();
    CHECK(game.panel == TALK_PANEL && game.talk_scene == TALK_MOAI);
    act(ACT_TALK_SKIP,0);
    reload();
    CHECK(game.day.newcomer_line[0] == LINES_DONE);
    CHECK(day_unlocked(&game.day,PATRICK_LOT) && day_unlocked(&game.day,SQUIDWARD_LOT));
    coins = game.day.kitchen.coins;
    act(ACT_PARCEL,2);
    act(ACT_EXPAND,0);
    CHECK(game.panel == NO_PANEL && day_expansions(&game.day) == 2 && game.day.kitchen.coins == coins-50);
    CHECK(!day_start_clearing(&game.day,(Cell){10,2},0,FLOWERS,NULL));
    act(ACT_GUIDE,0);
    CHECK(game.panel == TASK_PANEL && game.day.kitchen.xp == xp + (early_land ? 0 : 25) + (early_clear ? 0 : 30));
    city_free(game.city);
    game.city = NULL;
}

int main(void)
{
    tutorial(false,false);
    tutorial(true,false);
    tutorial(true,true);
    return 0;
}
