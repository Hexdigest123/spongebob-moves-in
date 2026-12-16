/* Headless first-day conversations: use the same action boundary as the loop. */
#include "editor.h"
#include "dialogue.h"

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

static void play(int scene, Panel resume)
{
    static const int counts[] = {2,2,3,2,5,3,2,3};
    static const int speakers[][5] = {
        [TALK_INTRO] = {SPONGEBOB,SPONGEBOB},
        [TALK_PINEAPPLE] = {SPONGEBOB,KRABS},
        [TALK_COOK] = {KRABS,SPONGEBOB,SPONGEBOB},
        [TALK_DAVE] = {DAVE,DAVE},
        [TALK_LUNCH] = {DAVE,KRABS,SPONGEBOB,KRABS,SPONGEBOB},
        [TALK_BAKERY] = {SPONGEBOB,KRABS,SPONGEBOB},
        [TALK_LAND] = {SPONGEBOB,SPONGEBOB},
        [TALK_CLEAR] = {DAVE,SPONGEBOB,KRABS}
    };
    FirstDay before;
    memcpy(&before,&game.day,sizeof before);
    CHECK(story_stage(&game.day) == scene && game.panel == TALK_PANEL);
    click(62,64,ACT_BLOCK); // Pause underneath the dialogue.
    act(ACT_GUIDE,0);
    act(ACT_SPEED,0);
    act(ACT_START_JOB,BURGER);
    CHECK(!game.fast);
    for (int i = 0; i < counts[scene]; ++i) {
        CHECK(game.panel == TALK_PANEL && game.talk_scene == scene && game.talk_index == i);
        const StoryLine *line = story_line(scene,i);
        CHECK(line && line->who == speakers[scene][i] && line->text && *line->text);
        if (i == 1) act(ACT_TALK_NEXT,0); // Enter
        else click(1090,554,ACT_TALK_NEXT);
    }
    CHECK(game.panel == resume && !story_line(scene,counts[scene]));
    CHECK(!memcmp(&before,&game.day,sizeof before));
}

static void place(int lot, int x, int y)
{
    int stage = story_stage(&game.day);
    act(ACT_GUIDE,0);
    CHECK(game.panel == TASK_PANEL);
    act(ACT_LOT,lot);
    CHECK(game.tool == PLACE);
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
        story_build_step(&game,1);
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
    CHECK(game.panel == TALK_PANEL);
    click(1090,635,ACT_TALK_SKIP);
    CHECK(game.panel == PRODUCTION_PANEL && game.station == GRILL);
    act(ACT_CLOSE,0);

    // The early town fits the legacy BBD3 format, without dialogue state.
    const char *path = "dialogue_test.v1";
    CHECK(day_save(d,path));
    FILE *file = fopen(path,"rb");
    char header[4];
    CHECK(file && fread(header,1,sizeof header,file) == sizeof header);
    CHECK(fclose(file) == 0 && !memcmp(header,"BBD3",sizeof header));
    game_init(&game);
    game.mode = STORY;
    CHECK(day_load(d,path));
    CHECK(remove(path) == 0);
    CHECK(day_town(d,&game.town));
    story_camera(&game.camera);
    story_neighbors(&game);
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

int main(void)
{
    game_init(&game);
    game.mode = STORY;
    day_init(&game.day);
    CHECK(day_town(&game.day,&game.town));
    story_camera(&game.camera);
    story_talk(&game,TALK_INTRO);
    play(TALK_INTRO,NO_PANEL);

    place(PINEAPPLE_LOT,11,22);
    play(TALK_PINEAPPLE,NO_PANEL);
    CHECK(game.day.kitchen.coins == 110);
    check_speech();
    check_cooking();
    int coins = game.day.kitchen.coins;
    place(DAVE_LOT,20,21);
    play(TALK_DAVE,NO_PANEL);
    CHECK(game.day.kitchen.coins == coins-DAVE_PRICE+10);

    coins = game.day.kitchen.coins;
    act(ACT_MEAL,BURGER);
    CHECK(game.drag_food == BURGER);
    int before = story_stage(&game.day);
    story_drop(&game,DAVE);
    story_milestone(&game,before);
    play(TALK_LUNCH,NO_PANEL);
    CHECK(game.day.wishes[DAVE].served == 1 && !game.day.kitchen.stock[BURGER]);
    CHECK(game.day.kitchen.coins == coins+57);

    story_talk(&game,TALK_LUNCH);
    act(ACT_TALK_NEXT,0);
    CHECK(game.panel == TALK_PANEL && game.talk_index == 1);
    act(ACT_CLOSE,0); // Esc dismisses the conversation without pausing.
    CHECK(game.panel == NO_PANEL);
    act(ACT_GUIDE,0);
    CHECK(game.panel == TASK_PANEL && game.day.kitchen.coins == coins+57);
    act(ACT_CLOSE,0);
    place(BAKERY_LOT,20,9);
    play(TALK_BAKERY,NO_PANEL);
    act(ACT_PARCEL,1);
    int xp = game.day.kitchen.xp;
    act(ACT_EXPAND,1);
    CHECK(game.day.kitchen.xp == xp+25);
    play(TALK_LAND,NO_PANEL);
    story_milestone(&game,story_stage(&game.day));
    CHECK(game.panel == NO_PANEL);
    game.panel = CLEAR_PANEL;
    game.clear_cell = (Cell){10,2};
    game.clear_part = 0;
    game.clear_kind = FLOWERS;
    act(ACT_CLEAR,0);
    CHECK(game.day.kitchen.xp == xp+55);
    play(TALK_CLEAR,NO_PANEL);
    CHECK(day_unlocked(&game.day,PATRICK_LOT) && day_unlocked(&game.day,SQUIDWARD_LOT));
    act(ACT_GUIDE,0);
    CHECK(game.panel == TASK_PANEL && game.day.kitchen.xp == xp+55);
    return 0;
}
