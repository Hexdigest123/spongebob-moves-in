/* HEX-791: physical pointer coordinates and pressed keys. --lines prints the
 * script, --pictures DIR exports the original review. --street [DIR] runs
 * the four-building review, --clip DIR exports its silent 30 Hz frames. */
#include "ui/toy_dialogue.h"
#include "toy_cast_street.h"
#include "core/day_codec.h"
#include "core/level.h"
#include "core/season.h"
#include "editor.h"
#include "render/boardwalk.h"
#include "render/outfit_art.h"
#include "render/scenery.h"
#include "ui/widgets.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Game game;
static FirstDay *const day = &game.day;
static ToyQuests q;
static ToyWorld world;
static ToyReader reader;
static Viewport view;
static Art art;
static RenderTexture2D target;
static const char *pictures;
static bool street;
static int pages, groups, seen[772], objectives, smallest, longest;

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s (width %d, goal %d, line %d, reading %d)\n", \
            __FILE__,__LINE__,#expr,view.width,q.goal,q.line,q.reading); exit(1); \
} } while (0)

static void transcript(bool print)
{
    int total = 0, roles[TOY_ROLES] = {0};
    for (int i = 589; i <= 772; ++i) {
        const ToyGroup *g = toy_group(i);
        const ToyLine *line = toy_line(i);
        CHECK((g != NULL) == (line != NULL));
        if (!line) continue;
        CHECK((unsigned)line->role < TOY_ROLES && line->text[0]);
        const ToySpeaker *s = &toy_speakers[line->role];
        CHECK(s->name && s->icon && !strstr(line->text,"!!QUEST_"));
        CHECK(!strstr(line->text,"Christmas Coins") && !strstr(line->text,"Spice Shack"));
        if (print) printf("%d\t%d\t!!QUEST_ID%d_TEXT%d\t%s\t%s\t%s\n",i,g->scene,
                          g->text_id,g->text_number+i-g->first,s->icon,s->name,line->text);
        ++total;
        ++roles[line->role];
    }
    CHECK(total == 132 && !toy_line(INT_MIN) && !toy_line(INT_MAX));
    for (int i = 0; i < TOY_ROLES; ++i) CHECK(roles[i]);
    CHECK(roles[TOY_MECHA] == 1 && toy_line(745)->role == TOY_MECHA);
    CHECK(!strcmp(toy_line(745)->text,
          "bzzZZzzTt...Happy-BZZzzzZ!|Holidays!||||BzzZZzzt Have some|fruitcake...BzzZZzztt!"));
    CHECK(roles[TOY_STAN_DIALOGUE] == 19 && roles[TOY_FRAN_DIALOGUE] == 16);
    CHECK(roles[TOY_CITIZEN] == 2 && roles[TOY_PATCHY_NEUTRAL] == 3);
    CHECK(roles[TOY_SANTA_NEUTRAL] == 5 && roles[TOY_SANTA] == 1);
    CHECK(toy_line(672)->role == TOY_BOB_JERKTONIUM && toy_line(732)->role == TOY_BOB_JERKTONIUM);
    CHECK(strstr(toy_line(642)->text,"Poinsettia") && strstr(toy_line(642)->text,"deck|the halls"));
    CHECK(strstr(toy_line(684)->text,"Milk & Cookie Cafe") && strstr(toy_line(684)->text,"Seed Store"));
    CHECK(strlen(toy_line(734)->text) == 201 && strlen(toy_line(771)->text) == 193);
    CHECK(strlen(toy_line(659)->text) == 187 && !toy_line(660));
    CHECK(!toy_instruction(2081999) && toy_instruction(2092111) && !toy_line(690));
    for (int i = 0; i < TOY_GOALS; ++i) CHECK(toy_instruction(toy_goals[i].start));
    CHECK(strstr(toy_instruction(2070)->steps[0],"Milk & Cookie Cafe"));
    CHECK(strstr(toy_instruction(2088)->steps[0],"Seed Store"));
    CHECK(strstr(toy_instruction(2090)->steps[0],"Milk & Cookie Cafe"));
}

// Inspect the actual text issued by the widgets, including every word wrap.
static bool checking, next_label, skip_label, numbered, preview, earned;
static char spoken[320];
static int rows, names;
static float bottom, gap;
static void record(Font font, const char *text, Vector2 at, float size, float space, Color tint)
{
    if (checking) {
        Vector2 m = MeasureTextEx(font,text,size,space);
        CHECK(at.x >= 0 && at.y >= 0 && at.x+m.x <= VIEW_W && at.y+m.y <= VIEW_H);
        for (const char *p = text; *p; ++p) CHECK(font.glyphs[GetGlyphIndex(font,*p)].value == *p);
        if (q.reading && font.texture.id == art.body.texture.id && at.x == 304 && tint.a == 255) {
            CHECK(size >= 32 && at.x+m.x <= 1212 && at.y >= 358 && at.y+m.y <= 598);
            CHECK(at.y >= bottom && !strchr(text,'|'));
            CHECK(strlen(spoken)+strlen(text)+2 <= sizeof spoken);
            if (rows) {
                strcat(spoken," ");
                gap = fmaxf(gap,at.y-bottom);
            }
            strcat(spoken,text);
            bottom = at.y+m.y;
            if (size < smallest) smallest = size;
            if (++rows > longest) longest = rows;
        }
        if (q.reading) {
            const ToyGroup *g = toy_group(q.reading);
            next_label |= !strcmp(text,q.reading == g->last ? "Finish" : "Next");
            skip_label |= !strcmp(text,"Skip");
            if (at.y > 610 && ColorIsEqual(tint,UI_HONEY)) {
                CHECK(!strcmp(text,toy_speakers[toy_line(q.reading)->role].name));
                CHECK(at.x >= 40 && at.x+m.x <= 268);
                ++names;
            }
            if (at.y > 610 && at.x >= 280 && at.x < 400 && ColorIsEqual(tint,UI_CREAM)) {
                char count[32];
                snprintf(count,sizeof count,"%d / %d",q.reading-g->first+1,g->last-g->first+1);
                CHECK(!strcmp(text,count));
                numbered = true;
            }
            bool won = !strncmp(text,"Earned:",7);
            if (won || !strncmp(text,"Episode reward:",15)) {
                int episode = won ? (q.reading == 626 ? 0 : q.reading == 661 ? 1 : 2) :
                                    (g->scene == 2064 ? 0 : g->scene == 2070 ? 1 : 2);
                static const char *const required[] = {
                    "25 XP, 25 coins and North Pole", "25 XP, 15 coins and Large Snow Globe",
                    "25 XP, 15 coins and Santa's Sleigh"
                };
                CHECK(strstr(text,required[episode]) && at.x >= 192 && at.x+m.x <= 1088);
                preview |= !won;
                earned |= won;
            }
        } else {
            CHECK(at.x >= 182 && at.x+m.x <= 1098);
            if (ColorIsEqual(tint,UI_CREAM)) {
                const ToyInstruction *task = toy_instruction(q.goal);
                CHECK(task && rows < 3 && task->steps[rows] && !strcmp(text,task->steps[rows]));
                CHECK(at.y >= bottom);
                bottom = at.y+m.y;
                ++rows;
            }
        }
    }
    DrawTextEx(font,text,at,size,space,tint);
}
#define DrawTextEx record
#include "ui/widgets.c"
#undef DrawTextEx

static void check_words(void)
{
    char expected[sizeof spoken];
    int n = 0;
    for (const char *p = toy_line(q.reading)->text; *p; ++p) {
        CHECK(n+1 < (int)sizeof expected);
        if (*p != '|') expected[n++] = *p;
        else if (p[1] != '|') expected[n++] = ' ';
    }
    expected[n] = '\0';
    CHECK(!strcmp(expected,spoken));
    CHECK(next_label && skip_label && numbered && names == 1);
    CHECK(preview == (toy_group(q.reading)->scene == 2064 ||
                      toy_group(q.reading)->scene == 2070 || toy_group(q.reading)->scene == 2082));
    CHECK(earned == (q.reading == 626 || q.reading == 661 || q.reading == 759));
    if (q.reading == 745) CHECK(rows == 4 && gap > 70);
    else CHECK(gap < 20);
}

static bool sample(int row)
{
    switch (row) {
    case 590: case 591: case 595: case 621: case 626: case 642: case 656:
    case 659: case 661: case 668: case 672: case 680: case 684: case 692:
    case 702: case 719: case 732: case 734: case 744: case 745: case 757:
    case 759: case 770: case 771: return true;
    case 0: return q.goal == 2070 || q.goal == 2088 || q.goal == 2092111;
    default: return false;
    }
}

static void render(void)
{
    if (!target.id) return;
    bool keep = pictures && sample(q.reading);
    int id = q.reading ? q.reading : q.goal;
    ToyPortraits guests = {0};
    if (street && q.reading) guests = cast_page(&game,&q);
    if (keep) pose_actors(&game,&art);
    BeginTextureMode(target);
    ClearBackground(UI_SEA);
    BeginMode2D((Camera2D){.offset={view.x,view.y},.zoom=view.scale});
    if (street && q.reading) cast_draw();
    if (keep) {
        draw_landscape(&game,&art);
        draw_boardwalk(&game,boardwalk_state(&game),&art);
        draw_scenery(&game,&art);
        draw_town(&game,&art);
    }
    checking = true;
    next_label = skip_label = numbered = preview = earned = false;
    rows = names = 0;
    spoken[0] = '\0';
    bottom = gap = 0;
    if (q.reading) {
        Action a = toy_dialogue_panel(&q,&game,&art,street ? &guests : NULL,true);
        CHECK(a.type == ACT_BLOCK);
        check_words();
    } else {
        CHECK(objectives < TOY_GOALS && q.goal == toy_goals[objectives].start);
        CHECK(toy_dialogue_panel(&q,&game,&art,NULL,true).type == ACT_NONE);
        toy_objective(&q,&game,&art);
        CHECK(rows && (rows == 3 || !toy_instruction(q.goal)->steps[rows]));
        ++objectives;
    }
    checking = false;
    EndMode2D();
    EndTextureMode();
    if (street && q.reading) cast_compare(&game,&q);
    if (keep) {
        Image image = LoadImageFromTexture(target.texture);
        CHECK(image.width == view.width && image.height == view.height);
        ImageFlipVertical(&image);
        char path[1024];
        snprintf(path,sizeof path,"%s/%d-%d.png",pictures,id,view.width);
        CHECK(ExportImage(image,path));
        UnloadImage(image);
    }
}

static void costumes(void)
{
    if (!target.id) return;
    CHECK(!day_present(day,JUDY) && !day_present(day,BILL));
    CHECK(toy_portrait(&game,&art,NULL,TOY_JUDY_MAD).image.id == art.expressions[JUDY][FACE_ANNOYED-1].id);
    CHECK(toy_portrait(&game,&art,NULL,TOY_BILL_MAD).image.id == art.expressions[BILL][FACE_ANNOYED-1].id);
    CHECK(toy_portrait(&game,&art,NULL,TOY_STAN_DIALOGUE).image.id == art.stan_figure.id);
    CHECK(toy_portrait(&game,&art,NULL,TOY_CITIZEN).placeholder);
    CHECK(toy_portrait(&game,&art,NULL,TOY_MECHA).placeholder);
    CHECK(toy_portrait(&game,&art,NULL,TOY_KRABS_MONEY).placeholder);
    CHECK(toy_portrait(&game,&art,NULL,TOY_BOB_DETERMINED).placeholder);
    CHECK(toy_portrait(&game,&art,NULL,TOY_BOB).image.id == art.people[SPONGEBOB].id);
    CHECK(outfit_earn(day,OUTFIT_SANTA) && outfit_wear(day,SPONGEBOB,OUTFIT_SANTA));
    ToyPortrait dressed = toy_portrait(&game,&art,NULL,TOY_BOB);
    CHECK(dressed.image.id == outfit_picture(&art,OUTFIT_SANTA).id && dressed.image.id != art.people[SPONGEBOB].id);
    CHECK(fabsf(dressed.aspect-176.f/254) < .001f);
    CHECK(toy_portrait(&game,&art,NULL,TOY_BOB_JERKTONIUM).image.id == art.expressions[SPONGEBOB][FACE_CURIOUS-1].id);
    CHECK(toy_portrait(&game,&art,NULL,TOY_BOB_MAD).image.id == art.expressions[SPONGEBOB][FACE_ANNOYED-1].id);
    ToyPortraits guest = {0}; // Check mapping and atlas dimensions without drawing substitutes.
    guest.pose[TOY_SANTA].id = 111;
    guest.pose[TOY_MECHA].id = 222;
    guest.pose[TOY_FRAN_DIALOGUE] = (Texture2D){.id=333,.width=332,.height=384};
    CHECK(toy_portrait(&game,&art,&guest,TOY_SANTA_NEUTRAL).image.id == 111);
    CHECK(toy_portrait(&game,&art,&guest,TOY_SANTA).aspect == 229.f/209);
    CHECK(toy_portrait(&game,&art,&guest,TOY_MECHA).image.id == 222);
    CHECK(toy_portrait(&game,&art,&guest,TOY_FRAN_DIALOGUE).aspect == 332.f/384);
}

static bool frame(int x, bool press, bool release, int key)
{
    Vector2 pixel = {floorf(view.scale*x),floorf(view.scale*648)};
    game.pointer = viewport_pointer(view,pixel);
    return toy_reader_update(&reader,&q,&world,&game,&art,(ToyReadInput){press,release,key});
}

static void click(int x)
{
    CHECK(frame(x,true,false,0) && game.pressed);
    CHECK(frame(x,false,false,0) && frame(x,false,true,0) && !game.pressed);
}

static void close_and_return(int row)
{
    CHECK(frame(1100,true,false,0) && reader.held == ACT_TALK_NEXT);
    ToyPress old = reader.ticket;
    toy_reader_close(&reader,&q,&game);
    CHECK(!game.pressed && !reader.row && q.reading == row && !q.quiet);
    // The ordinary town codec and a separate in-memory quest snapshot.
    static uint8_t bytes[DAY_SAVE_BYTES];
    size_t n = day_encode(day,bytes);
    ToyQuests kept = q;
    CHECK(n && toy_quests_valid(&kept));
    q = (ToyQuests){0};
    CHECK(day_decode(day,bytes,n) && day_town(day,&game.town));
    q = kept;
    toy_interrupt(&q);
    CHECK(frame(1100,false,true,KEY_ESCAPE) && q.reading == row);
    CHECK(!toy_ack(&q,&world,old,row) && reader.row == row);
    CHECK(frame(0,false,false,0));
}

static void credit(int episode, int coins, int xp)
{
    int extra = episode == 0 ? 5 : 0; // Café completion XP
    CHECK(q.earned == (1 << (episode+1))-1 && q.paid == q.earned && !q.given);
    CHECK(day->kitchen.xp == xp+extra+25);
    CHECK(day->kitchen.coins == coins+(episode ? 15 : 25)+level_rewards(xp,day->kitchen.xp).coins);
    CHECK(toy_owed_prize(&q,episode) == (episode == 0 ? 20075 : episode == 1 ? 20081 : 20085));
    CHECK(!toy_settle(&q,day));
}

// Fork from each displayed row. Skip and Esc both dismiss exactly one group.
static void skip(int row, bool keyboard)
{
    FirstDay before = *day;
    ToyQuests saved = q;
    int scene = toy_group(row)->scene;
    bool full = keyboard && (row == 659 || row == 745);
    if (full) day->kitchen.coins = INT_MAX;
    if (keyboard) CHECK(frame(0,false,false,KEY_ESCAPE));
    else click(840);
    CHECK(!q.reading && !reader.row && q.quiet == 150 && toy_quests_valid(&q));
    CHECK(!frame(840,false,true,KEY_ENTER));
    if (scene == 2081999 || scene == 2103) {
        if (full) {
            CHECK(q.paid == saved.paid && day->kitchen.xp == before.kitchen.xp);
            CHECK(!toy_settle(&q,day) && toy_owed_prize(&q,scene == 2081999 ? 1 : 2));
            day->kitchen.coins = before.kitchen.coins;
            CHECK(toy_settle(&q,day));
        }
        credit(scene == 2081999 ? 1 : 2,before.kitchen.coins,before.kitchen.xp);
        CHECK(q.line == (scene == 2081999 ? 661 : 759));
    } else {
        CHECK(!memcmp(&before,day,sizeof before) && q.earned == saved.earned);
        if (scene == 2104) CHECK(q.phase == TOY_RETIRED);
        if (scene == 2105) CHECK(q.phase == TOY_PAUSED && q.line == saved.line);
    }
    *day = before;
    q = saved;
    CHECK(frame(0,false,false,0) && q.reading == row);
}

static void cutoff(void)
{
    world.today = (q.opened/10000+1)*10000+107;
    world.left = 0;
    CHECK(season_date(day,world.today) == SEASON_ENDED);
    toy_sync(&q,&world);
    season_told(day);
}

static void exchange(int scene)
{
    if (q.quiet) {
        CHECK(q.quiet == 150);
        toy_quest_step(&q,&world,150,false);
        world.priority = true;
        toy_quest_step(&q,&world,150,true);
        world.priority = false;
        world.covered = true;
        toy_quest_step(&q,&world,150,true);
        world.covered = false;
        CHECK(q.quiet == 150);
        toy_quest_step(&q,&world,149,true);
        CHECK(!frame(0,false,false,KEY_ENTER) && q.quiet == 1);
        toy_quest_step(&q,&world,1,true);
    }
    world.priority = true;
    CHECK(!frame(0,false,false,0));
    CHECK(toy_dialogue_panel(&q,&game,&art,NULL,false).type == ACT_NONE);
    world.priority = false;
    CHECK(frame(0,false,false,KEY_ENTER));
    const ToyGroup *g = toy_group(q.reading);
    CHECK(g && g->scene == scene && g->first == q.reading);
    ++groups;
    int coins = day->kitchen.coins, xp = day->kitchen.xp;
    for (int row = g->first; row <= g->last; ++row) {
        CHECK(q.reading == row && toy_quests_valid(&q));
        CHECK(day->kitchen.coins == coins && day->kitchen.xp == xp);
        CHECK(frame(0,true,false,0) && frame(1100,false,true,0) && q.reading == row);
        CHECK(frame(1100,true,false,0) && frame(840,false,true,0) && q.reading == row);
        CHECK(frame(840,true,false,0));
        world.covered = true;
        CHECK(!frame(840,false,true,KEY_ESCAPE));
        world.covered = false;
        CHECK(frame(840,false,true,0) && q.reading == row);
        if (game.fast && row == 745) {
            CHECK(frame(840,true,false,0));
            cutoff();
            CHECK(frame(840,false,true,0) && q.reading == 745 && q.phase == TOY_CAPTURED);
        }
        close_and_return(row);
        if (!seen[row]++) render();
        skip(row,false);
        skip(row,true);
        if ((row+view.width/640) % 2) click(1100);
        else CHECK(frame(0,false,false,row%3 ? KEY_ENTER : KEY_KP_ENTER));
        CHECK(frame(1100,false,true,0) == (row < g->last));
        ++pages;
    }
    CHECK(!reader.row && !q.reading && q.quiet == 150 && toy_quests_valid(&q));
    if (scene == 2081999) credit(1,coins,xp);
    else if (scene == 2103) credit(2,coins,xp);
    else CHECK(day->kitchen.coins == coins && day->kitchen.xp == xp);
    if (q.phase == TOY_ACTIVE && !q.line && !game.fast) render();
}

static void next_winter(void)
{
    int pending = q.line, goal = q.goal;
    CHECK(q.phase == TOY_TIMEOUT);
    exchange(2105);
    CHECK(q.phase == TOY_PAUSED && q.line == pending && q.goal == goal);
    toy_quest_step(&q,&world,150,true);
    CHECK(!frame(0,false,false,0) && !toy_begin(&q,&world));
    world.today = q.opened+10000;
    world.left = 86400*SIM_HZ;
    CHECK(season_date(day,world.today) == SEASON_STARTED);
    season_told(day);
    CHECK(toy_begin(&q,&world) && q.line == pending && q.goal == goal);
}

static ToyPress ticket(void) { return toy_press(&q,&world); }

static void site(int did)
{
    bool plant = did == TOY_CHESTNUTS || did == TOY_CRANBERRIES;
    CHECK(toy_site(&q,&world,ticket(),plant || did == TOY_CAFE_SITE ? TOY_PURCHASE : TOY_EXISTING,did));
    if (did != TOY_CAFE_SITE) return;
    toy_quest_step(&q,&world,q.build_ticks,true);
    int coins = day->kitchen.coins, xp = day->kitchen.xp;
    CHECK(!q.earned && toy_site(&q,&world,ticket(),TOY_FINISH,did));
    credit(0,coins,xp);
}

static void cook(ToyVerb verb, int did, int who)
{
    ToyAction a = {verb,did,who,q.kitchen.serial};
    CHECK(toy_cook(&q,&world,ticket(),a).status == TOY_DONE);
}

static void make(int did)
{
    if (did != TOY_CHESTNUTS && did != TOY_CRANBERRIES) cook(TOY_START,did,0);
    toy_quest_step(&q,&world,toy_ticks(did),true);
    cook(TOY_COLLECT,did,0);
}

static void cookies(int who)
{
    make(TOY_CINNAMON);
    if (q.line) exchange(2072);
    make(9106);
    make(9107);
    make(TOY_SNICKERDOODLES);
    if (q.line) exchange(2074);
    cook(TOY_SERVE,TOY_SNICKERDOODLES,who);
}

static void tap(int target_did, ToyMotion outcome)
{
    CHECK(toy_motion(&q,&world,ticket(),TOY_APPROACH,TOY_DOUBLE,target_did));
    CHECK(toy_motion(&q,&world,ticket(),TOY_SHOULDER,TOY_DOUBLE,target_did));
    if (outcome == TOY_CATCH && game.fast) {
        ToyPress old = ticket();
        cutoff();
        next_winter();
        CHECK(!toy_motion(&q,&world,old,outcome,TOY_DOUBLE,target_did));
        CHECK(toy_motion(&q,&world,ticket(),TOY_APPROACH,TOY_DOUBLE,target_did));
        CHECK(toy_motion(&q,&world,ticket(),TOY_SHOULDER,TOY_DOUBLE,target_did));
    }
    CHECK(toy_motion(&q,&world,ticket(),outcome,TOY_DOUBLE,target_did));
}

static void journey(bool fast)
{
    pages = groups = 0;
    q = (ToyQuests){0};
    game_init(&game);
    game.mode = STORY;
    game.fast = fast;
    if (street) cast_start(view,target,fast);
    game.sky_ticks = 300*SIM_HZ;
    game.walk_seed = 1357;
    day_init(day);
    day->kitchen.coins = 25000;
    CHECK(day_town(day,&game.town) && day_build(day,&game.town,(Object){PINEAPPLE,11,22}));
    day->harvests = 63;
    day->kitchen.stock[BURGER] = 1;
    CHECK(day_build(day,&game.town,(Object){DAVE_HOME,20,21}) && day_deliver(day,DAVE,0,NULL));
    CHECK(day_build(day,&game.town,(Object){BAKERY,20,9}) && day_expand(day,1));
    CHECK(day_start_clearing(day,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(day,&game.town,(Object){ROCK_HOME,15,1}));
    day->kitchen.xp = 1875;
    day->random = 0x9e3779b9u ^ 165;
    world = (ToyWorld){.day=day,.town=&game.town,.today=20270106,.left=86400*SIM_HZ};
    CHECK(season_date(day,world.today) == SEASON_STARTED && !toy_begin(&q,&world));
    season_told(day);
    CHECK(day_valid(day) && toy_begin(&q,&world));
    story_neighbors(&game);
    story_camera(&game.camera);
    game.camera.center.y += 78;
    costumes();
    int residents = day_population(day);
    exchange(2064); site(9042);
    exchange(2066); site(9043);
    exchange(2068); site(TOY_CAFE_SITE);
    exchange(2070); cookies(3046);
    exchange(2076); site(20068);
    exchange(2078); cookies(TOY_KRABS);
    exchange(2080); site(TOY_CHESTNUTS); make(TOY_CHESTNUTS);
    exchange(2080999); make(TOY_ROASTED); cook(TOY_SERVE,TOY_ROASTED,TOY_FRAN);
    CHECK(q.line == 659 && q.earned == 1);
    if (fast) cutoff();
    exchange(2081999);
    CHECK(q.line == 661 && q.earned == 3);
    if (fast) next_winter();
    exchange(2082);
    const int elves[] = {3045,3046,3047,3048,3050};
    for (int i = 0; i < 5; ++i) cookies(elves[i]);
    exchange(2084);
    if (street) cast_orders(&q,&world);
    else {
        cook(TOY_HANDOFF,0,3046);
        make(TOY_CHEER); cook(TOY_SERVE,TOY_CHEER,3046);
    }
    exchange(2086);
    if (street) cast_orders(&q,&world);
    else {
        cook(TOY_HANDOFF,0,0);
        for (int i = 0; i < 5; ++i) {
            make(TOY_CHEER);
            cook(TOY_SERVE,TOY_CHEER,elves[i]);
        }
    }
    exchange(2088);
    for (int i = 0; q.goal != 2092111; ++i) {
        CHECK(i < 33);
        make(TOY_PEANUTS);
        make(TOY_PEANUTS);
        if (!i) exchange(2090);
        make(TOY_SALT);
        make(9107);
        make(TOY_BRITTLE);
        cook(TOY_SERVE,TOY_BRITTLE,3047);
        if (!i) exchange(2092);
    }
    CHECK(!frame(0,false,false,0));
    if (!fast) render();
    site(TOY_CRANBERRIES); make(TOY_CRANBERRIES);
    exchange(2094); site(20069); site(20070); site(20071);
    exchange(2096); tap(3046,TOY_PAPER);
    exchange(2098); site(TOY_DOCK);
    exchange(2100); tap(TOY_DOCK,TOY_FRUITCAKE);
    exchange(2102); site(TOY_DOLL); tap(TOY_DOLL,TOY_CATCH);
    CHECK(q.phase == TOY_CAPTURED && q.earned == 3);
    exchange(2103);
    CHECK(q.line == 759 && q.earned == 7);
    exchange(2104);
    toy_quest_step(&q,&world,150,true);
    CHECK(q.phase == TOY_RETIRED && !frame(0,false,false,0) && !toy_begin(&q,&world));
    CHECK(day_population(day) == residents && !day_present(day,JUDY) && !day_present(day,BILL));
    CHECK(!day->season.count && !q.given && q.paid == 7);
    CHECK(pages == (fast ? 133 : 131) && groups == (fast ? 26 : 24));
    fprintf(stderr,"%dx%d %s: %d pages, %d exchanges, all closed/resumed and skipped both ways\n",
            view.width,view.height,fast ? "interrupted" : "continuous",pages,groups);
}

int main(int argc, char **argv)
{
    bool print = argc == 2 && !strcmp(argv[1],"--lines");
    transcript(print);
    if (print) return 0;
    bool clip = argc == 3 && !strcmp(argv[1],"--clip");
    street = clip || ((argc == 2 || argc == 3) && !strcmp(argv[1],"--street"));
    if (argc == 3 && !strcmp(argv[1],"--pictures")) pictures = argv[2];
    else CHECK(street || argc == 1);
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    InitWindow(VIEW_W,VIEW_H,"Toy Factory conversations");
    bool display = IsWindowReady();
    if (display) CHECK(art_load(&art));
    if (!display && street) return argc == 3 ? 1 : 77;
    if (street) cast_open(&art,!clip && argc == 3 ? argv[2] : NULL,clip ? argv[2] : NULL);
    for (int width = clip ? VIEW_W : 640; width <= VIEW_W; width += street ? 320 : 640) {
        view = viewport_fit(width,width*9/16);
        if (display) {
            target = LoadRenderTexture(view.width,view.height);
            CHECK(target.id);
        }
        smallest = INT_MAX;
        longest = objectives = 0;
        memset(seen,0,sizeof seen);
        journey(false);
        journey(true);
        if (street) cast_finish();
        for (int i = 590; i <= 771; ++i) CHECK(seen[i] == 2*(toy_line(i) != NULL));
        if (display) {
            CHECK(objectives == TOY_GOALS);
            UnloadRenderTexture(target);
            fprintf(stderr,"132 pages and %d objectives fitted: speech minimum %.1f px, at most %d rows\n",
                    objectives,smallest*view.scale,longest);
        }
    }
    if (!display) return pictures ? 1 : 77;
    if (street) cast_close();
    art_unload(&art);
    CloseWindow();
    return 0;
}
