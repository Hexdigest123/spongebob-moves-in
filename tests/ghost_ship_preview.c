/* Hidden, silent review, reading a copy of a City with the boardwalk.
 * ghost-ship-preview TOWN FOLDER
 * ghost-ship-preview TOWN --film FILE   (raw RGBA 1280x720, 60 fps)
 * The approach route, clock and camera are staged. All poses, lighting,
 * the reward and collection use the game code. Separate daytime pictures
 * show a town where three rewards have accumulated. */
#include "editor.h"
#include "core/drops.h"
#include "render/boardwalk.h"
#include "render/civilian.h"
#include "render/flyby.h"
#include "render/homes.h"
#include "render/scenery.h"
#include "ui/widgets.h"

#include <math.h>
#include <rlgl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;
static const Vector2 spot = {41,30};

static void tick(void)
{
    mood_step(&game,1);
    animate_steps(&game,1);
    jelly_step(&game,1);
    story_finds_step(&game,1);
    city_street_step(game.city,1,false);
    day_advance(&game.day,1,false);
    story_build_step(&game,1);
    encounter_step(&game,1);
    ++game.clock.ticks;
    ++game.day.saved_at;
    ++game.sky_ticks;
    if (game.message_time > 0) game.message_time -= 1.f/SIM_HZ;
}

static void stage(const char *town)
{
    game_init(&game);
    CHECK(city_slot_load(&game.city,town,1234));
    CHECK(art_sync_civilians(&art,game.city,false));
    CHECK(city_attach(game.city,&game.day));
    game.mode = STORY;
    game.walk_seed = 1357;
    game.sky_ticks = 750*SIM_HZ;
    game.day.saved_at = SKY_TICKS+game.sky_ticks;
    game.last_ship = game.day.saved_at;
    CHECK(day_town(&game.day,&game.town));
    story_neighbors(&game);
    game.encounters.quiet = 40*SIM_HZ;
    for (int i = 0; i < 11*SIM_HZ; ++i) tick();
    // Same corner and stroll as the original review.
    static const Cell corners[] = {{43,35},{41,35},{41,26},{44,26},{44,16}};
    Cell path[32], at = corners[0];
    int n = 0;
    for (int i = 1; i < 5; ++i)
        while (at.x != corners[i].x || at.y != corners[i].y) {
            at.x += (corners[i].x > at.x)-(corners[i].x < at.x);
            at.y += (corners[i].y > at.y)-(corners[i].y < at.y);
            path[n++] = at;
        }
    Walker *w = &game.walkers[SPONGEBOB];
    *w = (Walker){.cell=corners[0],.position={43,35},.random=w->random,.duration=20,
                  .rest=FLYBY_HUSH-7*20,.remaining=n};
    for (int i = 0; i < n; ++i) w->route[n-1-i] = path[i];
    game.gait[SPONGEBOB] = (Gait){0};
    CHECK(street_stroller(&game,SPONGEBOB));
    flyby_send(&game.flyby,&game,SPONGEBOB,false);
}

static void frame_at(Vector2 at, float x, float y, int zoom)
{
    Vector2 p = project(at.x,at.y);
    float z = zoom_scale(zoom);
    game.camera = (TownCamera){{p.x+(VIEW_W*.5f-x)/z,p.y+(VIEW_H*.5f-y)/z},zoom};
}

static Image shoot(void)
{
    pose_actors(&game,&art);
    BeginDrawing();
    ClearBackground((Color){10,52,72,255});
    draw_landscape(&game,&art);
    draw_boardwalk(&game,boardwalk_state(&game),&art);
    draw_scenery(&game,&art);
    draw_town(&game,&art);
    menus(&game,&art,true);
    rlDrawRenderBatchActive();
    Image frame = LoadImageFromScreen();
    EndDrawing();
    CHECK(frame.width == VIEW_W && frame.height == VIEW_H && frame.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    return frame;
}

static void collect(void)
{
    int id = game.flyby.drop, slot = drop_slot(&game.day,id);
    CHECK(id && slot >= 0);
    Rectangle box = drop_box(&game,slot);
    game.pointer = (Vector2){box.x+box.width/2,box.y+box.height/2};
    Action hit = menus(&game,&art,false);
    CHECK(hit.type == ACT_CLAIM_FIND && hit.value == -id);
    editor_action(&game,hit);
    CHECK(drop_slot(&game.day,id) < 0 && game.message_time > 0 && day_valid(&game.day));
}

static void film(const char *path)
{
    FILE *out = fopen(path,"wb");
    CHECK(out);
    for (; game.flyby.ticks; tick()) {
        if (game.flyby.ticks == 399) collect();
        for (int half = 0; half < 2; ++half) {
            game.clock.remainder = half*.5;
            float t = game.flyby.ticks-1+game.clock.remainder;
            float u = fminf(1,fmaxf(0,(t-45)/160));
            u = u*u*(3-2*u);
            float z = zoom_scale(3);
            frame_at(spot,760+(1-u)*370*z,495+(1-u)*290*z,3);
            Image frame = shoot();
            CHECK(fwrite(frame.data,4,VIEW_W*VIEW_H,out) == VIEW_W*VIEW_H);
            UnloadImage(frame);
        }
    }
    CHECK(!fclose(out));
}

static void save(const char *folder, const char *name)
{
    Image image = shoot();
    CHECK(ExportImage(image,TextFormat("%s/%s.png",folder,name)));
    UnloadImage(image);
}

// Sample town picking with and without the airborne layers, keeping the
// same walkers, routes, camera and instantaneous point of the flight.
static void check_picks(void)
{
    Flyby active = game.flyby;
    Rectangle body = resident_box(&game,SPONGEBOB);
    game.flyby = (Flyby){.who=-1};
    Rectangle calm = resident_box(&game,SPONGEBOB);
    int hits = 0, checked = 0;
    for (int y = 3; y < VIEW_H; y += 12)
        for (int x = 3; x < VIEW_W; x += 12) {
            Vector2 p = {x,y};
            if (CheckCollisionPointRec(p,body) || CheckCollisionPointRec(p,calm)) continue;
            SceneryHit hit;
            bool fish = false, other = false;
            game.flyby = (Flyby){.who=-1};
            int object = pick_object(&game,&art,p);
            CityId house = pick_house(&game,&art,p,&fish);
            bool scenery = pick_scenery(&game,&art,p,&hit), crate = pick_clutter(&game,&art,p,&hit);
            game.flyby = active;
            CHECK(object == pick_object(&game,&art,p));
            CHECK(house == pick_house(&game,&art,p,&other) && fish == other);
            CHECK(scenery == pick_scenery(&game,&art,p,&hit) && crate == pick_clutter(&game,&art,p,&hit));
            ++checked;
            hits += object >= 0 || house || scenery || crate;
        }
    game.flyby = active;
    CHECK(hits > 0);
    printf("Tick %d: %d points checked, %d underlying hits\n",active.ticks,checked,hits);
}

static void pictures(const char *folder)
{
    for (; game.flyby.ticks; tick()) {
        switch (game.flyby.ticks) {
        case 118:
            frame_at(flyby_ship(&game.flyby,0).at,600,590,ZOOM_HOME);
            save(folder,"1-flyover");
            check_picks();
            break;
        case 253:
            CHECK(game.flyby.drop && game.flyby.who == SPONGEBOB);
            frame_at(spot,760,500,ZOOM_HOME);
            save(folder,"2-scare");
            check_picks();
            frame_at(spot,760,500,ZOOM_MIN);
            save(folder,"5-far");
            frame_at(spot,760,500,ZOOM_MAX);
            save(folder,"6-close");
            break;
        case 374:
            frame_at(spot,740,466,3);
            save(folder,"3-drop");
            editor_action(&game,(Action){ACT_FINDS,0});
            CHECK(game.panel == FINDS_PANEL);
            save(folder,"7-finds");
            editor_action(&game,(Action){ACT_CLOSE,0});
            break;
        case 399: collect(); break;
        case 410: save(folder,"4-collect"); break;
        }
    }
    game.sky_ticks = DAYLIGHT_TICKS/2;
    game.pointer = (Vector2){0};
    frame_at(spot,700,400,ZOOM_HOME);
    CHECK(drop_offer(&game.day,&game.town,game.city,(Cell){41,30},2,0));
    CHECK(drop_offer(&game.day,&game.town,game.city,(Cell){44,28},3,UINT32_MAX));
    CHECK(drop_offer(&game.day,&game.town,game.city,(Cell){40,34},4,UINT32_C(3950000000)));
    CHECK(drops_valid(&game.day,&game.town,game.city));
    save(folder,"8-day");
    editor_action(&game,(Action){ACT_FINDS,0});
    CHECK(game.panel == FINDS_PANEL);
    save(folder,"9-three");
}

int main(int argc, char **argv)
{
    CHECK(argc == 3 || (argc == 4 && !strcmp(argv[2],"--film")));
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Ghost ship preview");
    CHECK(IsWindowReady());
    viewport_fit(VIEW_W,VIEW_H);
    CHECK(art_load(&art));
    stage(argv[1]);
    if (argc == 4) film(argv[3]);
    else pictures(argv[2]);
    art_sync_civilians(&art,NULL,false);
    art_unload(&art);
    city_free(game.city);
    CloseWindow();
    return 0;
}
