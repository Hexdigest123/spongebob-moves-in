#include "editor.h"
#include "ui/widgets.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;

static Action hit(float x, float y)
{
    game.pointer = (Vector2){x,y};
    return menus(&game,&art,false);
}

static void press(Action a, ActionType type, int value)
{
    CHECK(a.type == type && a.value == value);
    editor_action(&game,a);
}

static void select_sponge(void)
{
    editor_action(&game,(Action){ACT_RESIDENT,SPONGEBOB});
    CHECK(game.activity_open);
    Rectangle b = game.activity_box;
    CHECK(b.y >= 167 && b.y+b.height <= 548);
    CHECK(b.x >= 153 && b.x+b.width <= VIEW_W-9);
}

static void open_walk(int kind)
{
    select_sponge();
    Rectangle b = game.activity_box;
    for (int y = b.y+8; y < b.y+b.height; y += 8) {
        Action a = hit(b.x+b.width/2,y);
        if (a.type != ACT_LEASH_PANEL || a.value != kind) continue;
        editor_action(&game,a);
        CHECK(game.panel == LEASH_PANEL && game.companion == kind);
        CHECK(hit(10,10).type == ACT_BLOCK);
        return;
    }
    CHECK(0);
}

static void close_panel(void)
{
    press(hit(987,167),ACT_CLOSE,0);
    CHECK(game.panel == NO_PANEL);
}

static void check_choices(void)
{
    static const Action expected[] = {
        {ACT_FISH_PANEL,SPONGEBOB}, {ACT_FIELDS,SPONGEBOB}, {ACT_WORK_PANEL,SPONGEBOB},
        {ACT_SPAR_PANEL,SANDY}, {ACT_SCHOOL_PANEL,DRIVING},
        {ACT_LEASH_PANEL,LEASH_GARY}, {ACT_LEASH_PANEL,LEASH_JELLY},
        {ACT_OUTING_PANEL,0}, {ACT_COOKOFF,NEPTUNE}
    };
    bool contest = day_present(&game.day,NEPTUNE);
    int count = contest ? 9 : 8;
    for (int edge = 0; edge < 2; ++edge) {
        Vector2 p = edge ? (Vector2){1250,560} : (Vector2){155,180};
        game.walkers[SPONGEBOB].position = screen_grid(game.camera,p);
        select_sponge();
        Rectangle b = game.activity_box;
        int height[9] = {0};
        for (int y = b.y; y < b.y+b.height; ++y) {
            Action a = hit(b.x+b.width/2,y);
            for (int i = 0; i < count; ++i)
                if (a.type == expected[i].type && a.value == expected[i].value) ++height[i];
        }
        for (int i = 0; i < count; ++i) CHECK(height[i] >= (contest ? 35 : 40));
    }
}

static void hud(ActionType type, int kind)
{
    for (int y = 130; y < 548; y += 16) {
        for (int x = 160; x < VIEW_W; x += 16) {
            Action a = hit(x,y);
            if (a.type != type || a.value != kind) continue;
            CHECK(!CheckCollisionPointRec(game.pointer,resident_box(&game,SPONGEBOB)));
            if (game.gary.visible) CHECK(!CheckCollisionPointRec(game.pointer,gary_box(&game)));
            editor_action(&game,a);
            return;
        }
    }
    CHECK(0);
}

int main(void)
{
    game.mode = STORY;
    game.drag_food = -1;
    game.camera = (TownCamera){project(17,17),ZOOM_HOME};
    FirstDay *d = &game.day;
    day_init(d);
    d->lots[PINEAPPLE_LOT] = (Cell){19,13};
    game.walkers[SPONGEBOB].position = screen_grid(game.camera,(Vector2){640,420});
    editor_action(&game,(Action){ACT_LEASH_PANEL,LEASH_JELLY});
    CHECK(game.panel == NO_PANEL);
    open_walk(LEASH_GARY);
    game.gary.searching = true;
    CHECK(hit(640,504).type == ACT_BLOCK);
    editor_action(&game,(Action){ACT_LEASH_START,LEASH_GARY});
    CHECK(!d->leash.kind);
    game.gary.searching = false;
    CHECK(hit(640,504).type == ACT_LEASH_START);
    close_panel();

    d->lots[PATRICK_LOT] = (Cell){12,19};
    d->lots[SQUIDWARD_LOT] = (Cell){14,19};
    d->lots[NET_LOT] = (Cell){14,12};
    d->lots[FIELDS_LOT] = (Cell){21,17};
    d->lots[SANDY_LOT] = (Cell){9,9};
    d->lots[PUFF_LOT] = (Cell){11,12};
    d->lots[SCHOOL_LOT] = (Cell){17,20};
    check_choices();
    d->lots[MUSEUM_LOT] = (Cell){21,8};
    d->neptune_joined = 1;
    check_choices();
    int coins = d->kitchen.coins, xp = d->kitchen.xp, jelly = d->jelly;
    open_walk(LEASH_GARY);
    editor_action(&game,(Action){ACT_LEASH_START,LEASH_JELLY});
    CHECK(!d->leash.kind);
    press(hit(640,504),ACT_LEASH_START,LEASH_GARY);
    CHECK(game.panel == NO_PANEL && game.dirty && d->leash.ticks == 300*SIM_HZ);
    CHECK(day_working(d,SPONGEBOB) && !day_away(d,SPONGEBOB));
    CHECK(d->work[SPONGEBOB].phase == WORK_IDLE);
    CHECK(game.gary.visible && game.gary.leashed);
    game.fast = true;
    game.gary.position = screen_grid(game.camera,(Vector2){709,401});
    hud(ACT_LEASH_PANEL,LEASH_GARY);
    CHECK(game.panel == LEASH_PANEL && game.companion == LEASH_GARY);
    CHECK(hit(640,504).type == ACT_CLOSE);
    editor_action(&game,(Action){ACT_LEASH_CLAIM,LEASH_GARY});
    CHECK(d->kitchen.coins == coins);
    close_panel();
    open_walk(LEASH_JELLY);
    CHECK(hit(640,504).type == ACT_BLOCK);
    CHECK(work_step(d,LEASH_TICKS));
    CHECK(!day_working(d,SPONGEBOB) && hit(640,504).type == ACT_BLOCK);
    close_panel();
    open_walk(LEASH_GARY);
    game.speech = SPEECH_NONE; // A new frame after selecting SpongeBob.
    press(hit(640,504),ACT_LEASH_CLAIM,LEASH_GARY);
    CHECK(game.panel == NO_PANEL && game.speech == SPEECH_FINISH);
    CHECK(d->kitchen.coins == coins+25 && d->kitchen.xp == xp+5);
    CHECK(d->leash.cooldown[LEASH_GARY-1] == 120*SIM_HZ);
    open_walk(LEASH_GARY);
    CHECK(hit(640,504).type == ACT_BLOCK);
    close_panel();
    game.gary.searching = true;
    open_walk(LEASH_JELLY);
    press(hit(640,504),ACT_LEASH_START,LEASH_JELLY);
    CHECK(d->leash.kind == LEASH_JELLY);
    hud(ACT_LEASH_PANEL,LEASH_JELLY);
    CHECK(game.panel == LEASH_PANEL && game.companion == LEASH_JELLY);
    close_panel();
    CHECK(work_step(d,LEASH_TICKS));
    hud(ACT_LEASH_CLAIM,LEASH_JELLY);
    editor_action(&game,(Action){ACT_LEASH_CLAIM,LEASH_JELLY});
    CHECK(d->leash.kind == LEASH_NONE && !d->leash.cooldown[LEASH_GARY-1]);
    CHECK(d->leash.cooldown[LEASH_JELLY-1] == 120*SIM_HZ);
    CHECK(d->kitchen.coins == coins+50 && d->kitchen.xp == xp+10 && d->jelly == jelly);
    return 0;
}
