/* Collect the rightmost Bun. Compare the dialogue buttons during its
 * flight with the same page after a reload, without the pickup effect. */
#include "core/day_codec.h"
#include "dialogue.h"
#include "editor.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;

static Image picture(RenderTexture2D target, Viewport view, int tick)
{
    game.clock.ticks = tick;
    BeginTextureMode(target);
    ClearBackground(BLACK);
    BeginMode2D((Camera2D){.zoom=view.scale});
    menus(&game,&art,true);
    EndMode2D();
    EndTextureMode();
    Image img = LoadImageFromTexture(target.texture);
    CHECK(img.data && img.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    ImageFlipVertical(&img);
    return img;
}

static void check_buttons(Image flying, Image restored, int divisor)
{
    for (int y = 532/divisor; y < 660/divisor; ++y) {
        int at = 4*(y*flying.width+1004/divisor);
        CHECK(!memcmp((unsigned char *)flying.data+at,(unsigned char *)restored.data+at,4*176/divisor));
    }
}

static void bun(int divisor)
{
    int w = VIEW_W/divisor, h = VIEW_H/divisor;
    Viewport view = viewport_fit(w,h);
    RenderTexture2D target = LoadRenderTexture(w,h);
    CHECK(target.id);
    game_init(&game);
    game.mode = STORY;
    FirstDay *d = &game.day;
    day_init(d);
    d->lots[PINEAPPLE_LOT] = (Cell){13,21};
    d->harvests = 3;
    d->lots[DAVE_LOT] = (Cell){20,21};
    d->wishes[DAVE].served = 1;
    d->lots[BAKERY_LOT] = (Cell){20,9};
    d->talks = talk_bit(TALK_BAKERY);
    CHECK(day_town(d,&game.town));
    for (int i = 0; i < 3; ++i) CHECK(day_start(d,job_slot(OVEN,i),BUN));
    day_step(d,recipes[BUN].seconds*SIM_HZ);
    story_click(&game,day_lot_index(d,BAKERY_LOT));
    game.pointer = viewport_pointer(view,(Vector2){1050/divisor,202/divisor});
    Action button = menus(&game,&art,false);
    CHECK(button.type == ACT_COLLECT && button.value == job_slot(OVEN,2));
    int stock = d->kitchen.stock[BUN];
    editor_action(&game,button);
    story_milestone(&game,story_stage(d));
    CHECK(game.panel == TALK_PANEL && game.talk_scene == TALK_TOAST && game.pickups.count == 1);
    CHECK(d->kitchen.stock[BUN] == stock+1 && game.pickups.bursts[0].food == BUN);
    Image leaving = picture(target,view,11);
    Image next = picture(target,view,19), skip = picture(target,view,22);
    uint8_t bytes[DAY_SAVE_BYTES];
    size_t n = day_encode(d,bytes);
    game.pointer = (Vector2){1044,635};
    button = menus(&game,&art,false);
    CHECK(button.type == ACT_TALK_SKIP);
    editor_action(&game,button);
    CHECK(game.panel == PRODUCTION_PANEL && game.station == OVEN);

    game_init(&game);
    game.mode = STORY;
    CHECK(n && day_decode(d,bytes,n) && day_town(d,&game.town));
    game.talk_past = talk_past(d);
    story_milestone(&game,story_stage(d));
    CHECK(game.panel == TALK_PANEL && game.talk_scene == TALK_TOAST && !game.pickups.count);
    Image restored = picture(target,view,0);
    // The Bun is still visible on the way down, before reaching the panel.
    int at = 4*(w*(288/divisor)+1030/divisor);
    CHECK(memcmp((unsigned char *)leaving.data+at,(unsigned char *)restored.data+at,4*32/divisor));
    check_buttons(next,restored,divisor);
    check_buttons(skip,restored,divisor);
    game.pointer = (Vector2){1044,554};
    button = menus(&game,&art,false);
    CHECK(button.type == ACT_TALK_NEXT);
    editor_action(&game,button);
    CHECK(game.talk_index == 1 && story_line(game.talk_scene,1)->who == COOK_SPEAKER);
    editor_action(&game,button);
    CHECK(game.panel == NO_PANEL && d->kitchen.stock[BUN] == stock+1 && !d->talk_moment);
    UnloadImage(leaving);
    UnloadImage(next);
    UnloadImage(skip);
    UnloadImage(restored);
    UnloadRenderTexture(target);
}

int main(void)
{
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    InitWindow(VIEW_W,VIEW_H,"Side conversations");
    if (!IsWindowReady()) return 77;
    CHECK(IsWindowHidden() && art_load(&art));
    bun(2);
    bun(1);
    art_unload(&art);
    CloseWindow();
    return 0;
}
