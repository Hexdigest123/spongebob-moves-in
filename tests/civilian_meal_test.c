/* HEX-584: a matching drag and the entire meal stay above tall lots.
 * The optional --render check uses a hidden window and no audio device. */
#include "core/city_internal.h"
#include "render/civilian.h"
#include "render/homes.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: look %d left %d eating %d: %s\n", \
            __FILE__,__LINE__,subject->look,subject->left,subject->wish.eating,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;
static Art art;
static const CityHome *subject;

static HomeSprite walker(const CityHome *h)
{
    HomeView v = scene_homes(&game,&art);
    HomeSprite s = {0};
    for (size_t i = 0; i < v.count; ++i)
        if (v.items[i].fish && v.items[i].home == h) s = v.items[i];
    free_home_view(v);
    CHECK(s.home == h);
    return s;
}

// Compare the picker with the original PNG, even when the CPU mask is
// stored as a single channel. Sample texel centers in screen coordinates.
static void check_mask(const CityHome *h, Image rgba, FishPose pose, float phase)
{
    HomeSprite s = walker(h);
    Rectangle src = civilian_frame(h->look,pose,phase), b = s.box;
    Vector2 pos = civilian_position(h), feet = cell_screen(game.camera,pos.x,pos.y);
    Vector2 anchor = civilian_foot(h->look,h->left);
    if (pose != FISH_ENTER) CHECK(b.width == civilian_width(h->look) && b.height == 78);
    CHECK(fabsf(b.x+anchor.x*b.width-feet.x) < .001f);
    CHECK(fabsf(b.y+anchor.y*b.height-feet.y) < .001f);
    int hits = 0, misses = 0;
    for (int y = 2; y < src.height; y += 7)
        for (int x = 2; x < src.width; x += 7) {
            Vector2 point = {b.x+b.width*(x+.5f)/src.width,b.y+b.height*(y+.5f)/src.height};
            int sx = h->left ? (int)src.width-1-x : x;
            bool solid = GetImageColor(rgba,(int)src.x+sx,(int)src.y+y).a >= 48;
            CHECK(civilian_hit(&game,&art,s,point) == solid);
            if (solid) ++hits;
            else ++misses;
        }
    CHECK(hits && misses);
}

static void poses(CityHome *h, Image rgba)
{
    CityHome before = *h;
    for (int i = 0; i < FISH_FRAMES; ++i) {
        int tick = i*3*SIM_HZ/FISH_FRAMES;
        game.clock.ticks = tick+3*SIM_HZ-h->appearance%(3*SIM_HZ);
        check_mask(h,rgba,FISH_WAIT,(float)i/FISH_FRAMES);
    }
    ++h->next.x;
    for (int i = 0; i < HOUSE_STEP; ++i) {
        h->elapsed = i;
        check_mask(h,rgba,FISH_WALK,(float)i/HOUSE_STEP);
    }
    h->phase = HOUSE_ENTER;
    h->elapsed = HOUSE_DOOR/3;
    check_mask(h,rgba,FISH_ENTER,(float)h->elapsed/HOUSE_DOOR);
    *h = before;
    for (int sip = 0; sip < 2; ++sip) {
        h->wish.previous = sip ? LEMONADE : BURGER;
        for (int i = 0; i < CIVILIAN_MEAL_TICKS; ++i) {
            h->wish.eating = CIVILIAN_MEAL_TICKS-i;
            check_mask(h,rgba,sip ? FISH_SIP : FISH_EAT,(float)i/CIVILIAN_MEAL_TICKS);
        }
    }
    *h = before;
}

static void load_sheets(CityHome *h, bool draw)
{
    CityHome before = *h;
    game.camera.center = project(9,9);
    game.camera.zoom = ZOOM_HOME;
    for (int i = 0; i < STREET_SHEET_COUNT; ++i) {
        Image rgba = LoadImage(TextFormat("assets/%s",civilian_sheets[i]));
        CHECK(IsImageValid(rgba));
        ImageFormat(&rgba,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
        if (draw) {
            art.civilians[i] = LoadTextureFromImage(rgba);
            CHECK(IsTextureValid(art.civilians[i]));
        }
        art.civilian_masks[i] = civilian_mask(i,rgba);
        CHECK(art.civilian_masks[i]);
        const Color *pixels = rgba.data;
        for (int y = 0; y < rgba.height; ++y)
            for (int x = 0; x < rgba.width; ++x)
                CHECK(civilian_mask_hit(art.civilian_masks[i],x,y) == (pixels[y*rgba.width+x].a >= 48));
        Image invalid = rgba;
        invalid.width--;
        CHECK(!civilian_mask(i,invalid));
        for (int look = 0; look < CIVILIAN_LOOKS; ++look) {
            if (civilian_sheet(look) != i) continue;
            h->look = look;
            for (int side = 0; side < 2; ++side) {
                h->left = side;
                poses(h,rgba);
            }
        }
        UnloadImage(rgba);
    }
    game.clock.ticks = 0;
    *h = before;
}

// Find a solid part of this pose under the tall lot. The same point must
// select the lot when the fish is behind it and the fish when raised.
static Vector2 overlap(HomeSprite s)
{
    Rectangle lot = object_box(&game,&art,game.town.objects[0],0);
    Rectangle b = GetCollisionRec(s.box,lot);
    CHECK(b.width > 0 && b.height > 0);
    for (int y = 1; y < 8; ++y)
        for (int x = 1; x < 8; ++x) {
            Vector2 p = {b.x+b.width*x/8,b.y+b.height*y/8};
            if (home_sprite_hit(&game,&art,s,p)) return p;
        }
    fprintf(stderr,"No fish hit inside the overlapping lot at zoom %d\n",game.camera.zoom);
    exit(EXIT_FAILURE);
}

static void check_pick(const CityHome *h, bool raised)
{
    HomeSprite s = walker(h);
    CHECK(s.foreground == raised);
    Vector2 p = overlap(s);
    bool fish;
    CityId id = pick_house(&game,&art,p,&fish);
    if (id != (raised ? h->id : 0) || fish != raised)
        fprintf(stderr,"zoom %d drag %d eating %d raised %d: picked %llu fish %d at (%g,%g)\n",
                game.camera.zoom,game.drag_food,h->wish.eating,raised,(unsigned long long)id,fish,p.x,p.y);
    CHECK(id == (raised ? h->id : 0));
    CHECK(fish == raised);
    CHECK(pick_object(&game,&art,p) == (raised ? -1 : 0));
}

static void layers(CityHome *h)
{
    game.town = (Town){.count=1,.objects={{PINEAPPLE,10,10}}};
    art.objects[PINEAPPLE] = (Texture2D){.id=1,.width=100,.height=260};
    game.camera.center = project(9,9);
    for (int z = ZOOM_MIN; z <= ZOOM_MAX; ++z) {
        game.camera.zoom = z;
        game.drag_food = LEMONADE;
        check_pick(h,false);
        game.drag_food = BURGER;
        check_pick(h,true);
        h->wish.wait = 1;
        check_pick(h,false);
        h->wish.wait = 0;
        game.drag_food = -1;
        for (int t = CIVILIAN_MEAL_TICKS; t > 0; --t) {
            h->wish.eating = t;
            check_pick(h,true);
        }
        h->wish.eating = 0;
        check_pick(h,false);
    }

    // Find can lift a building while one fish eats and another wants lunch.
    game.house_selected = h->id;
    game.house_highlight = 1;
    game.drag_food = BURGER;
    h->wish.eating = 20;
    HomeView v = scene_homes(&game,&art);
    CHECK(v.count == 4 && v.items[1].foreground && !v.items[1].fish);
    CHECK(v.items[2].foreground && v.items[2].fish && v.items[2].home == h);
    CHECK(v.items[3].foreground && v.items[3].fish && v.items[3].home == h+1);
    // A rent bubble behind the first fish stays hidden even with a second
    // foreground fish farther down the street.
    h->rent = 0;
    Vector2 p = overlap(v.items[2]);
    HomeSprite roof = {.home=h,.box={p.x-50,p.y+35,100,150}};
    CHECK(!rent_hit(&game,v,roof,p));
    CHECK(rent_hit(&game,(HomeView){v.items,1},roof,p));
    free_home_view(v);
    game.mode = SANDBOX;
    v = scene_homes(&game,&art);
    CHECK(!v.count);
    free_home_view(v);
    game.mode = STORY;
}

static Image capture(RenderTexture2D target, const Art *assets, HomeSprite s, bool mask)
{
    BeginTextureMode(target);
    ClearBackground(BLANK);
    civilian_pose(&game,assets,s,mask);
    EndTextureMode();
    Image image = LoadImageFromTexture(target.texture);
    CHECK(IsImageValid(image));
    ImageFlipVertical(&image);
    return image;
}

static void render(CityHome *h, int food, bool left)
{
    bool sip = recipe_drink(food);
    h->wish.previous = food;
    h->wish.food = sip ? BURGER : LEMONADE;
    h->left = left;
    HomeSprite s = walker(h);
    int pad = (int)s.box.height;
    s.box.x = s.box.y = pad;
    RenderTexture2D target = LoadRenderTexture(s.box.width+2*pad,s.box.height+2*pad);
    CHECK(IsRenderTextureValid(target));
    // Compare the same pose without attachments so a different silhouette
    // or fin color cannot count as a remaining bite or reward.
    Art bare = art;
    bare.food[food] = bare.ui[UI_HEART] = bare.ui[UI_COINS] = (Texture2D){0};
    const int frames[] = {5,17,23,37,49};
    int first = 0;
    for (int i = 0; i < 5; ++i) {
        int f = frames[i];
        h->wish.eating = CIVILIAN_MEAL_TICKS-f;
        Image image = capture(target,&art,s,i == 1); // The lighting replay includes the meal.
        Image base = capture(target,&bare,s,i == 1);
        if (f <= 17) {
            Vector2 lip = civilian_mouth(s.box,h->look,left,sip ? FISH_SIP : FISH_EAT,
                                         (float)f/CIVILIAN_MEAL_TICKS);
            // Striped or pale straw, or orange bun, on the lip in both facings.
            // Horizontally scaled cells can have fractional contact points.
            int tolerance = s.box.width == 106 ? 0 : 1;
            bool contact = false;
            for (int y = (int)lip.y-tolerance; y <= (int)lip.y+tolerance; ++y)
                for (int x = (int)lip.x-tolerance; x <= (int)lip.x+tolerance; ++x) {
                    Color c = GetImageColor(image,x,y);
                    if (ColorIsEqual(c,GetImageColor(base,x,y))) continue;
                    contact |= food == KELP_SHAKE ? c.r > 145 && c.g < 125 && c.b < 125 :
                               sip ? c.g > 180 && c.b > 180 : c.r > 240 && c.g > 130 && c.b < 50;
                }
            CHECK(contact);
        }
        int prop = 0, heart = 0, coin = 0;
        for (int y = 0; y < image.height; ++y)
            for (int x = 0; x < image.width; ++x) {
                Color c = GetImageColor(image,x,y);
                if (c.a < 128 || ColorIsEqual(c,GetImageColor(base,x,y))) continue;
                if (y < s.box.y) {
                    heart += c.r > 180 && c.g < 100;
                    coin += c.r > 200 && c.g > 150 && c.b < 100;
                } else ++prop;
            }
        if (f == 5) first = prop;
        if (f == 17 && !sip) CHECK(prop < first);
        CHECK((prop > 0) == (f <= 17 || (sip && f == 23)));
        CHECK((heart > 0) == (f == 37));
        CHECK((coin > 0) == (f == 37));
        UnloadImage(base);
        UnloadImage(image);
    }
    UnloadRenderTexture(target);
}

static void check_residency(void)
{
    CityHome residents[3] = {{.look=0},{.look=STREET_CROWD},{.look=STREET_CROWD+1}};
    City town = {.homes=residents,.seed=392};
    CHECK(art_sync_civilians(&art,&town,false));
    for (int i = 0; i < STREET_SHEET_COUNT; ++i)
        CHECK(!art.civilians[i].id && !art.civilian_masks[i]);
    CHECK(art_sync_civilians(&art,&town,true)); // Free preview of Fred.
    unsigned fred = art.civilians[0].id;
    CHECK(fred && art.civilian_masks[0]);
    CHECK(art_sync_civilians(&art,&town,false)); // Cancel before spending.
    CHECK(!art.civilians[0].id && !art.civilian_masks[0]);
    town.home_count = 1;
    CHECK(art_sync_civilians(&art,&town,false));
    fred = art.civilians[0].id;
    CHECK(fred && art.civilian_masks[0]);
    CHECK(art_sync_civilians(&art,&town,true));
    int next = civilian_sheet(city_next_fish_look(&town));
    CHECK(next >= STREET_CROWD && art.civilians[next].id && art.civilian_masks[next]);
    town.home_count = 2;
    CHECK(art_sync_civilians(&art,&town,false));
    unsigned group = art.civilians[STREET_CROWD].id;
    CHECK(group && art.civilians[0].id == fred);
    town.home_count = 3;
    CHECK(art_sync_civilians(&art,&town,false));
    CHECK(art.civilians[STREET_CROWD].id == group);
    residents[0].look = CIVILIAN_LOOKS-1;
    town.home_count = 1;
    CHECK(art_sync_civilians(&art,&town,false)); // Same art owner, different town.
    for (int i = 0; i < STREET_SHEET_COUNT; ++i) {
        CHECK((art.civilians[i].id != 0) == (i == STREET_SHEET_COUNT-1));
        CHECK((art.civilian_masks[i] != NULL) == (i == STREET_SHEET_COUNT-1));
    }
    CHECK(art_sync_civilians(&art,NULL,false));
    CHECK(art_sync_civilians(&art,NULL,false));
}

int main(int argc, char **argv)
{
    SetTraceLogLevel(LOG_WARNING);
    viewport_fit(VIEW_W,VIEW_H);
    day_init(&game.day);
    game.mode = STORY;
    game.moving = -1;
    CityHome homes[2] = {
        {.id=4096,.fish=4097,.at={8,13},.cell={9,9},.next={9,9},.phase=HOUSE_STROLL,
         .rent=HOUSE_RENT,.appearance=27,.look=STREET_CROWD,.wish={.offer=2,.food=BURGER,.previous=LEMONADE}},
        {.id=4098,.fish=4099,.at={13,8},.cell={12,8},.next={12,8},.phase=HOUSE_STROLL,
         .rent=HOUSE_RENT,.wish={.offer=1,.food=BURGER}}
    };
    City city = {.story=&game.day,.home_count=2,.homes=homes};
    game.city = &city;
    subject = homes;
    bool draw = argc == 2 && !strcmp(argv[1],"--render");
    if (draw) {
        SetConfigFlags(FLAG_WINDOW_HIDDEN);
        InitWindow(64,64,"Civilian meals");
        CHECK(IsWindowReady());
        check_residency();
    }
    load_sheets(homes,draw);
    layers(homes);
    if (draw) {
        static Cast cast;
        art.cast = &cast;
        CHECK(fur_init(&cast));
        art.food[BURGER] = LoadTexture("assets/moves-in/shared/frames/debrisdeco/KrabbyPatty.png");
        art.food[LEMONADE] = LoadTexture("assets/moves-in/shared/frames/debrisdeco/Lemonade.png");
        art.food[KELP_SHAKE] = LoadTexture("assets/desktop/kelp-shake.png");
        art.ui[UI_HEART] = LoadTexture("assets/moves-in/shared/frames/SpongebobUI/valentine_heartIcon.png");
        art.ui[UI_COINS] = LoadTexture("assets/moves-in/shared/frames/debrisdeco/IconMoney_1.png");
        for (int i = 0; i < CIVILIAN_LOOKS; ++i) {
            homes->look = i;
            for (int side = 0; side < 2; ++side) {
                render(homes,BURGER,side);
                render(homes,LEMONADE,side);
                homes->wish.fur_ticks = FUR_TICKS;
                render(homes,KELP_SHAKE,side);
                homes->wish.fur_ticks = 0;
            }
        }
        for (int i = 0; i < STREET_SHEET_COUNT; ++i) UnloadTexture(art.civilians[i]);
        UnloadTexture(art.food[BURGER]);
        UnloadTexture(art.food[LEMONADE]);
        UnloadTexture(art.food[KELP_SHAKE]);
        UnloadShader(cast.fur);
        UnloadTexture(art.ui[UI_HEART]);
        UnloadTexture(art.ui[UI_COINS]);
        CloseWindow();
    }
    for (int i = 0; i < STREET_SHEET_COUNT; ++i) free(art.civilian_masks[i]);
    return 0;
}
