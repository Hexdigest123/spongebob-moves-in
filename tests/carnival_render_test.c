/* The Glove World carnival on the boardwalk and on sand (HEX-307).
 *
 *   carnival_render_test                     silent checks in a hidden window
 *   carnival_render_test --measure           what each piece covers, in pixels
 *   carnival_render_test --time              what the carnival adds to a frame
 *   carnival_render_test --pictures FOLDER   review images
 *   carnival_render_test --clip FOLDER       frames for a film, 30 a second
 *
 * No audio device and no save files. Without a display CTest reports the test as
 * skipped. */
#include "pier.h"
#include "render/carnival.c"
#include "render/signage.c"

/* ---- a fair to look at ------------------------------------------------------ */

typedef struct { int kind, a, d, facing; } Piece;

// The street ends at a = 30, beside the entrance. The tall ones stand at the back,
// or where nothing is behind them.
static const Piece fair[] = {
    {FUN_HOUSE,10,0,0}, {THE_MITTEN,14,0,0}, {TICKET_BOOTH,31,0,0}, {HEART_A_WHIRL,36,0,0},
    {MERRY_GO_ROUND,11,5,0}, {BUDDY_BOUNCE,15,5,0}, {SAUCER_RIDE,41,5,0},
    {CARNIVAL_TENT_1,19,6,0}, {CARNIVAL_TENT_2,22,6,0}, {CARNIVAL_TENT_3,25,6,0},
    {LOVE_APPLES,28,7,0}, {TOSS_A_CLAM,30,6,0}, {KISSING_BOOTH,34,5,0},
    {GLOVEY_GLOVE,35,3,0}, {BALLOON_CART,25,4,0}
};
enum { PIECES = sizeof fair/sizeof *fair };

static bool taken[BOARDWALK_SECTIONS*DAY_EDGE][DAY_EDGE];

static void take_deck(int a, int d, Footprint lot)
{
    for (int y = a; y < a+lot.h; ++y)
        for (int x = d; x < d+lot.w; ++x) {
            CHECK(y >= DAY_EDGE && y < 5*DAY_EDGE && x >= 0 && x < DAY_EDGE && !taken[y][x]);
            taken[y][x] = true;
        }
}

static int stage_piece(int kind, Cell c, int facing)
{
    decorate(kind,c);
    game.town.flipped[game.town.count-1] = (unsigned char)facing;
    return game.town.count-1;
}

static void stage_fair(void)
{
    stage();
    memset(taken,0,sizeof taken);
    stage_ride(ROLLERCOASTER,19,0,0);
    stage_ride(FERRIS_WHEEL,26,1,0);
    take_deck(19,0,ride_lot(ROLLERCOASTER,0));
    take_deck(26,1,ride_lot(FERRIS_WHEEL,0));
    for (int i = 0; i < PIECES; ++i) {
        take_deck(fair[i].a,fair[i].d,oriented(footprints[fair[i].kind],fair[i].facing));
        stage_piece(fair[i].kind,deck(fair[i].a,fair[i].d),fair[i].facing);
    }
    static const struct { int who; float a, d; } guests[] = {
        {SPONGEBOB,28.6f,5}, {PATRICK,29.7f,4.2f}, {SQUIDWARD,30.2f,1.4f}, {KRABS,32.3f,3.1f}, {PLANKTON,30.2f,8.2f},
        {SANDY,39.4f,.4f}, {PEARL,38.6f,7.6f}, {LARRY,9.3f,5.4f}, {PUFF,42.9f,3.3f}
    };
    for (size_t i = 0; i < sizeof guests/sizeof *guests; ++i) visitor(guests[i].who,guests[i].a,guests[i].d);
}

// What the second year adds: the Fun Factory, with SpongeBob on its stairs and
// Patrick on his way there, and the Heart-A-Coaster.
static void stage_works(void)
{
    static const Piece works[] = {{HEART_COASTER,17,1,0}, {FUN_FACTORY,26,2,0}, {TICKET_BOOTH,31,2,0}};
    static const struct { int who; float a, d; } guests[] = {
        {PATRICK,28.4f,5.8f}, {SANDY,23.7f,3}, {SQUIDWARD,18.4f,6.7f}, {PLANKTON,21.3f,7.2f}, {KRABS,30,1.7f},
        {JUDY,22.4f,.2f}
    };
    stage();
    memset(taken,0,sizeof taken);
    for (size_t i = 0; i < sizeof works/sizeof *works; ++i) {
        take_deck(works[i].a,works[i].d,footprints[works[i].kind]);
        stage_piece(works[i].kind,deck(works[i].a,works[i].d),0);
    }
    for (size_t i = 0; i < sizeof guests/sizeof *guests; ++i) visitor(guests[i].who,guests[i].a,guests[i].d);
    const Cell c = deck(26,2);
    game.walkers[SPONGEBOB].position = building_door((Object){FUN_FACTORY,c.x,c.y},0);
}

// The middle of the widest piece of town without a street.
static Cell clearing(void)
{
    Cell best = {0,0};
    for (int y = 0, most = 0; y < TOWN_SIZE; ++y)
        for (int x = 0; x < TOWN_SIZE; ++x) {
            int r = 0;
            for (bool open = true; open; r += open)
                for (int i = 0; i < (2*r+1)*(2*r+1) && open; ++i) {
                    const int v = y-r+i/(2*r+1), u = x-r+i%(2*r+1);
                    open = u >= 0 && v >= 0 && u < TOWN_SIZE && v < TOWN_SIZE && !game.town.paths[v][u];
                }
            if (r > most) most = r, best = (Cell){x,y};
        }
    return best;
}

static void stand(int who, Cell c)
{
    game.neighbors[who] = game.walkers[who].cell = c;
    game.walkers[who].position = (Vector2){c.x,c.y};
}

// One piece alone on the pier, or on an empty town's sand.
static Object *alone(int kind, bool sand, int facing)
{
    stage();
    if (sand) game.town.count = 0;
    const Footprint lot = oriented(footprints[kind],facing);
    Cell c = sand ? clearing() : deck(26,(DAY_EDGE-lot.w)/2);
    if (sand) c.x -= lot.w/2, c.y -= lot.h/2;
    for (int i = 0; sand && i < RESIDENT_COUNT; ++i) stand(i,(Cell){c.x-60,c.y});
    for (int i = 0; sand && i < 2*21*21; ++i) {
        const Cell at = {c.x-9+i/2%21,c.y-9+i/2/21};
        if (!day_clear(&game.day,at,i%2)) city_clear(game.city,at,i%2);
    }
    Object *o = &game.town.objects[stage_piece(kind,c,facing)];
    const Vector2 middle = project(c.x+(lot.w-1)*.5f,c.y+(lot.h-1)*.5f);
    const Rectangle box = (game.camera = (TownCamera){middle,ZOOM_HOME},object_box(&game,&art,*o,facing));
    // The camera looks at the middle of the picture, not of the lot.
    game.camera.center.x += box.x+box.width/2-VIEW_W/2;
    game.camera.center.y += box.y+box.height/2-VIEW_H/2;
    game.camera.zoom = ZOOM_MAX;
    return o;
}

// The two of the second year last.
static const int order[] = {
    HEART_A_WHIRL, SAUCER_RIDE, BALLOON_CART, THE_MITTEN, MERRY_GO_ROUND, FUN_HOUSE,
    CARNIVAL_TENT_1, CARNIVAL_TENT_2, CARNIVAL_TENT_3, KISSING_BOOTH, TOSS_A_CLAM,
    TICKET_BOOTH, BUDDY_BOUNCE, GLOVEY_GLOVE, LOVE_APPLES, HEART_COASTER, FUN_FACTORY
};
enum { KINDS = sizeof order/sizeof *order, WIDE = 2410 };
_Static_assert(KINDS == PIECES+2,"Every piece is on a stage");

// Some of them by day and by night at 200%, in rows.
static Image details(int first, int count, bool sand, int facing)
{
    enum { GAP = 6, NAME = 30 };
    Image all = GenImageColor(WIDE,4000,(Color){10,52,72,255});
    int x = GAP, y = 0, row = 0;
    for (int i = first; i < first+count; ++i) {
        const int turned = catalog_flippable(order[i]) ? facing : 0;
        const Object o = *alone(order[i],sand,turned);
        const Rectangle b = object_box(&game,&art,o,turned);
        const int w = (int)b.width+70, h = (int)b.height+90;
        if (x+2*w+GAP > WIDE) x = GAP, y += row+NAME, row = 0;
        ImageDrawTextEx(&all,art.body,catalog[order[i]].name,(Vector2){x+4,y+4},24,1,WHITE);
        for (int night = 0; night < 2; ++night) {
            game.sky_ticks = night ? NIGHT : MIDDAY;
            set_clock(36);
            Image image = shot();
            CHECK(w <= image.width && h <= image.height);
            ImageDrawImageRec(&all,image,(Rectangle){(image.width-w)/2,(image.height-h)/2,w,h},
                              (Vector2){x+night*w,y+NAME},WHITE);
            UnloadImage(image);
        }
        x += 2*w+GAP;
        row = h > row ? h : row;
    }
    ImageCrop(&all,(Rectangle){0,0,WIDE,y+NAME+row+GAP});
    return all;
}

/* ---- numbers ---------------------------------------------------------------- */

// What a piece covers at 100% zoom over a whole loop, from the middle of its lot.
static Rectangle covers(int kind)
{
    const Image mask = art.masks[kind];
    const Definition d = catalog[kind];
    const float scale = d.width/mask.width;
    const Rectangle in = GetImageAlphaBorder(mask,.1f);
    return (Rectangle){scale*in.x-d.width*foot_across(kind,0),scale*(in.y-d.anchor*mask.height),
                       scale*in.width,scale*in.height};
}

static void measure(void)
{
    printf("| Piece | Lot | Size | Anchor | Foot | Left | Up | Right | Down | Shadow | Loop |\n"
           "|---|---|---|---|---|---|---|---|---|---|---|\n");
    for (int k = TICKET_BOOTH; carnival_kind(k); ++k) {
        const Definition d = catalog[k];
        const Rectangle r = covers(k);
        const LiveLot *lot = carnival_lot(art.cast,k);
        printf("| %s | %dx%d | %.0fx%.0f | %.4g | %.4g | %.0f | %.0f | %.0f | %.0f | %.2g | %s |\n",d.name,
               footprints[k].w,footprints[k].h,d.width,d.width*art.objects[k].height/art.objects[k].width,d.anchor,d.foot,
               r.x,-r.y,r.x+r.width,r.y+r.height,d.shadow,
               lot ? TextFormat("%d frames, %.2f s",lot->model.clips[0].count,lot->model.clips[0].count/30.) : "-");
    }
}

/* ---- checks ------------------------------------------------------------------ */

static int subject; // The piece under test, by its index in the town.

static Object view_piece(int kind, int facing)
{
    const Object o = *alone(kind,false,facing);
    subject = game.town.count-1;
    game.camera.zoom = ZOOM_HOME;
    set_clock(17);
    return o;
}

// The piece by itself, without its shadow.
static void draw_piece(void)
{
    const Object o = game.town.objects[subject];
    const int facing = game.town.flipped[subject];
    const bool turned = facing && art.reverse[o.kind].id;
    const Texture2D t = turned ? art.reverse[o.kind] : art.objects[o.kind];
    if (carnival_live(o.kind)) BeginShaderMode(art.cast->resolve);
    DrawTexturePro(t,(Rectangle){0,0,facing && !turned ? -t.width : t.width,t.height},
                   object_box(&game,&art,o,facing),(Vector2){0},0,WHITE);
    if (carnival_live(o.kind)) EndShaderMode();
}

static void draw_guest(void)
{
    draw_actor(&art,SPONGEBOB,resident_box(&game,SPONGEBOB),game.walkers[SPONGEBOB].left,WHITE);
}

// Nobody reaches over the front corner of the lot. Only the balloons, a foil and
// the swings, high in the air, pass its sides.
static void on_the_lot(void)
{
    for (int k = TICKET_BOOTH; carnival_kind(k); ++k) {
        const Rectangle r = covers(k);
        const int around = footprints[k].w+footprints[k].h, spare = k == HEART_A_WHIRL ? 36 : 8;
        CHECK(r.y+r.height > 0 && r.y+r.height <= 8*around+1);
        CHECK(-r.x <= 16*around+spare && r.x+r.width <= 16*around+spare);
    }
}

// The step from the end of a loop to its start looks like any other, nothing
// comes near the rim of the sheet, and a click finds whatever is there.
static void loops(void)
{
    for (int i = 0; i < LIVE_LOTS; ++i) {
        const LiveLot *lot = &art.cast->live[i];
        const Image mask = art.masks[models[i].kind];
        const int steps = 2*lot->model.clips[0].count;
        view_piece(models[i].kind,0);
        long most = 0, wrap = 0, moving = 0;
        Image first = {0}, last = {0};
        for (int s = 0; s <= steps; ++s) {
            set_clock(.5*s+.25); // Between two poses of the click mask.
            pose_carnival(&game,&art);
            Image next = LoadImageFromTexture(lot->sheet.texture);
            CHECK(next.format == PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
            const int w = next.width, h = next.height, rim = 2*SS;
            const Color *p = next.data, *click = mask.data;
            long missed = 0;
            for (int at = 0; at < w*h; ++at) {
                const int x = at%w, y = at/w;
                if (!p[at].a) continue;
                CHECK(x >= rim && y >= rim && x < w-rim && y < h-rim);
                // The mask has one sample for each block of the sheet.
                missed += x%SS == 0 && y%SS == 0 && !click[y/SS*mask.width+x/SS].a;
            }
            CHECK(missed < 5);
            if (!s) {
                first = next;
                last = ImageCopy(first);
                continue;
            }
            const long n = compare(last,next,40).over;
            moving += n > 0;
            if (s <= steps-3) most = n > most ? n : most;
            else wrap = n > wrap ? n : wrap;
            UnloadImage(last);
            last = next;
        }
        CHECK(!compare(first,last,0).most && wrap <= most);
        // The heart-a-whirl rests for a second between two rides, and the car of the
        // Heart-A-Coaster is behind its wall for half of one.
        CHECK(moving > .9*steps);
        UnloadImage(first);
        UnloadImage(last);
    }
}

// The car of the Heart-A-Coaster jumps once on its way, but nobody can see it.
static void unseen_jump(void)
{
    const LiveLot *lot = carnival_lot(art.cast,HEART_COASTER);
    Image before = {0};
    view_piece(HEART_COASTER,0);
    for (int i = 8*65; i <= 8*79; ++i) {
        set_clock(i/8.);
        pose_carnival(&game,&art);
        Image now = LoadImageFromTexture(lot->sheet.texture);
        CHECK(now.data && (!before.data || !compare(before,now,0).most));
        UnloadImage(before);
        before = now;
    }
    UnloadImage(before);
}

// The town's clock alone moves a piece, also in the hand of whoever places it.
static void clocked(void)
{
    for (int k = TICKET_BOOTH; carnival_kind(k); ++k)
        for (int held = 0; held < 2; ++held) {
            const Object o = view_piece(k,0);
            if (held) {
                --game.town.count;
                game.tool = PLACE;
                game.preview = o;
            }
            Image first = shot();
            WaitTime(.02);
            Image paused = shot();
            CHECK(!compare(first,paused,0).most);
            CHECK(sim_advance(&game.clock,.1,false) == 3);
            Image later = shot();
            CHECK(!carnival_live(k) || compare(first,later,40).over > 100);
            set_clock(17);
            Image again = shot();
            CHECK(!compare(first,again,0).most);
            UnloadImage(first);
            UnloadImage(paused);
            UnloadImage(later);
            UnloadImage(again);
        }
}

// Someone nearer covers a piece, someone farther away shows only around it.
static void ordered(void)
{
    for (int k = TICKET_BOOTH; carnival_kind(k); ++k)
        for (int facing = 0; facing <= catalog_flippable(k); ++facing)
            for (int front = 0; front < 2; ++front) {
                const Object o = view_piece(k,facing);
                const Footprint lot = oriented(footprints[k],facing);
                stand(SPONGEBOB,front ? (Cell){o.x+lot.w,o.y+lot.h-1} : (Cell){o.x-1,o.y});
                Image both = shot(), near = cover(front ? draw_guest : draw_piece);
                Image far = cover(front ? draw_piece : draw_guest);
                if (front) --game.town.count;
                else stand(SPONGEBOB,(Cell){o.x-60,o.y});
                Image alone = shot();
                const Color *a = near.data, *b = far.data;
                long size, shared = 0;
                for (int i = 0; i < near.width*near.height; ++i) shared += a[i].a == OPAQUE && b[i].a == OPAQUE;
                CHECK(shared > 40 && !inside(near,both,alone,&size).over);
                UnloadImage(both);
                UnloadImage(near);
                UnloadImage(far);
                UnloadImage(alone);
            }
}

// Who works at the Fun Factory comes and goes by the wooden stairs, on either
// side, and stands in front of the building there.
static void factory_door(void)
{
    const Image picture = art.masks[FUN_FACTORY];
    for (int facing = 0; facing < 2; ++facing) {
        const Object o = view_piece(FUN_FACTORY,facing);
        const Vector2 door = building_door(o,facing), other = building_door(o,!facing);
        CHECK(fabsf(door.x-o.x-other.y+o.y) < .001f && fabsf(door.y-o.y-other.x+o.x) < .001f);
        const Vector2 at = cell_screen(game.camera,door.x,door.y);
        const Rectangle b = object_box(&game,&art,o,facing);
        const int x = (int)(picture.width*(at.x-b.x)/b.width), y = (int)(picture.height*(at.y-b.y)/b.height);
        CHECK(!apart(GetImageColor(picture,facing ? picture.width-1-x : x,y),(Color){255,204,68,255}));
        game.walkers[SPONGEBOB].position = door;
        Image both = shot(), guest = cover(draw_guest), works = cover(draw_piece);
        --game.town.count;
        Image alone = shot();
        const Color *g = guest.data, *w = works.data;
        long size, shared = 0;
        for (int i = 0; i < guest.width*guest.height; ++i) shared += g[i].a == OPAQUE && w[i].a == OPAQUE;
        CHECK(shared > 400 && !inside(guest,both,alone,&size).over);
        UnloadImage(both);
        UnloadImage(guest);
        UnloadImage(works);
        UnloadImage(alone);
    }
}

// Where the piece throws its shade at a moment, as OPAQUE, and how far to the right on average.
static Image shade(double ticks, double *side)
{
    set_clock(ticks);
    Image mask = cover(draw_piece), with = shot();
    --game.town.count;
    Image bare = shot();
    ++game.town.count;
    Color *m = mask.data;
    const Color *a = with.data, *b = bare.data;
    long count = 0;
    *side = 0;
    for (int i = 0; i < mask.width*mask.height; ++i) {
        const bool dark = m[i].a == CLEAR && apart(a[i],b[i]) > 2;
        CHECK(!dark || (a[i].r <= b[i].r && a[i].g <= b[i].g+1)); // The shade is blue.
        m[i].a = dark ? OPAQUE : m[i].a == CLEAR ? CLEAR : EDGES;
        *side += dark ? i%mask.width : 0;
        count += dark;
    }
    CHECK(count > 150);
    *side /= count;
    UnloadImage(with);
    UnloadImage(bare);
    return mask;
}

// The shadow falls to the left in the morning and to the right in the evening.
// That of a ride moves with it. The morning sun shines almost along the Mitten's
// rainbow, so little of its shadow shows.
static void shadowed(void)
{
    for (int k = TICKET_BOOTH; carnival_kind(k); ++k)
        for (int facing = 0; facing <= catalog_flippable(k); ++facing) {
            double side[2], later;
            for (int evening = 0; evening < 2; ++evening) {
                view_piece(k,facing);
                game.sky_ticks = evening ? DAYLIGHT_TICKS-60*SIM_HZ : 60*SIM_HZ;
                Image first = shade(200,&side[evening]), second = shade(212,&later);
                const Color *a = first.data, *b = second.data;
                long moved = 0;
                for (int i = 0; i < first.width*first.height; ++i)
                    moved += a[i].a != b[i].a && a[i].a != EDGES && b[i].a != EDGES;
                CHECK(k == SAUCER_RIDE || k == HEART_A_WHIRL ? moved > 100 : carnival_live(k) || !moved);
                UnloadImage(first);
                UnloadImage(second);
            }
            CHECK(side[1]-side[0] > 15);
        }
}

// A view with the light on the sprites of a kind, or without it. Its pool stays.
static Image lit(int kind, bool on)
{
    const Texture2D kept = art.glass[kind];
    if (!on) art.glass[kind] = (Texture2D){0};
    Image image = shot();
    art.glass[kind] = kept;
    return image;
}

// By day nothing shines. At night the lights lie on the piece and nowhere else,
// and warm the planks around it. Glovey has none.
static void after_dark(void)
{
    for (int k = TICKET_BOOTH; carnival_kind(k); ++k)
        for (int facing = 0; facing <= catalog_flippable(k); ++facing) {
            view_piece(k,facing);
            Image mask = cover(draw_piece), on = lit(k,true), off = lit(k,false);
            CHECK(!compare(on,off,0).most);
            UnloadImage(on);
            UnloadImage(off);
            game.sky_ticks = NIGHT;
            on = lit(k,true), off = lit(k,false);
            --game.town.count;
            Image bare = shot();
            const Color *m = mask.data, *p = on.data, *q = off.data, *r = bare.data;
            long bright = 0, pool = 0, gain = 0;
            for (int i = 0; i < mask.width*mask.height; ++i) {
                CHECK(m[i].a != CLEAR || apart(p[i],q[i]) < 2); // One for the soft rim of a cone of light.
                bright += apart(p[i],q[i]) > 40;
                gain += p[i].r+p[i].g+p[i].b-q[i].r-q[i].g-q[i].b;
                pool += m[i].a == CLEAR && q[i].r > r[i].r+3;
            }
            if (k == GLOVEY_GLOVE) CHECK(!bright && !pool);
            else if (k == BALLOON_CART && facing) CHECK(!bright && !pool); // Nor has the other side of this one.
            else CHECK(bright > 30 && gain > 60*bright && pool > 2000);
            UnloadImage(mask);
            UnloadImage(on);
            UnloadImage(off);
            UnloadImage(bare);
        }
}

// A light and a piece right in front of it, on the pier or on the Sandbox's sand.
static void stage_pair(Mode mode, int source, int kind, int facing)
{
    stage();
    if (mode == SANDBOX) {
        city_free(game.city);
        game_init(&game);
        game.bubbles = false;
        game.town = (Town){0};
    }
    const Cell c = mode == SANDBOX ? (Cell){20,20} : deck(24,0);
    const Footprint from = footprints[source];
    if (mode == STORY && source == CIVILIAN_HOME) stage_home(24,0,0);
    else stage_piece(source,c,0);
    subject = stage_piece(kind,(Cell){c.x+from.w,c.y+from.h-1},facing);
    game.camera = (TownCamera){project(c.x+from.w,c.y),ZOOM_HOME};
    game.sky_ticks = NIGHT;
    set_clock(17);
    if (mode == STORY) CHECK(art_sync_civilians(&art,game.city,false));
}

// No light shines through what stands in front of it.
static void hidden_lights(void)
{
    static const int sources[] = {KISSING_BOOTH,HEART_A_WHIRL,JUKEBOX,CIVILIAN_HOME};
    for (int mode = SANDBOX; mode <= STORY; ++mode)
        for (int k = TICKET_BOOTH; carnival_kind(k); ++k) {
            long crossed = 0;
            for (int s = 0; s < 4; ++s) {
                if (sources[s] == k) continue; // They would go out together.
                stage_pair(mode,sources[s],k,catalog_flippable(k) && s%2);
                Image mask = cover(draw_piece), on = lit(sources[s],true), off = lit(sources[s],false);
                game.town.objects[subject] = game.town.objects[--game.town.count];
                Image free_on = lit(sources[s],true), free_off = lit(sources[s],false);
                long size;
                crossed += inside(mask,free_on,free_off,&size).over;
                CHECK(compare(free_on,free_off,40).over > 40);
                CHECK(!inside(mask,on,off,&size).over);
                UnloadImage(mask);
                UnloadImage(on);
                UnloadImage(off);
                UnloadImage(free_on);
                UnloadImage(free_off);
            }
            CHECK(crossed > 100);
        }
}

// The bulbs of an outing blink in daylight as well, but never through a ride.
static void outing_behind(void)
{
    for (int i = 0; i < LIVE_LOTS; ++i)
        for (int night = 0; night < 2; ++night) {
            stage();
            Object *cinema = game.town.objects;
            while (cinema->kind != CINEMA) ++cinema;
            const Cell c = deck(20,0);
            *cinema = (Object){CINEMA,c.x,c.y};
            subject = stage_piece(models[i].kind,deck(21,3),0);
            look(21,4,ZOOM_HOME);
            set_clock(17);
            game.sky_ticks = night ? NIGHT : MIDDAY;
            Image mask = cover(draw_piece), shots[2][2];
            for (int bare = 0; bare < 2; ++bare) {
                if (bare) --game.town.count;
                for (int on = 0; on < 2; ++on) {
                    game.day.outing = (Outing){.kind=MOVIE_NIGHT,.inside=on ? OUTING_PAIR : 0};
                    shots[bare][on] = shot();
                }
            }
            long size;
            CHECK(!inside(mask,shots[0][0],shots[0][1],&size).over);
            CHECK(inside(mask,shots[1][0],shots[1][1],&size).over > 100);
            for (int j = 0; j < 4; ++j) UnloadImage(shots[j/2][j%2]);
            UnloadImage(mask);
        }
}

// A click finds every part, and the gaps between the parts of a ride. The clear
// corners of the picture belong to whatever is behind.
static void clicked(void)
{
    for (int k = TICKET_BOOTH; carnival_kind(k); ++k)
        for (int facing = 0; facing <= catalog_flippable(k); ++facing) {
            const Object o = view_piece(k,facing);
            const Rectangle b = object_box(&game,&art,o,facing);
            for (int i = 0; i < 4; ++i)
                CHECK(pick_object(&game,&art,(Vector2){b.x+(i%2 ? b.width-1 : 1),b.y+(i/2 ? b.height-1 : 1)}) != subject);
            Image mask = cover(draw_piece);
            const Color *m = mask.data;
            long size = 0, missed = 0, gaps = 0;
            for (int y = 0; y < mask.height; y += 2)
                for (int x = 0; x < mask.width; x += 2) {
                    const int a = m[y*mask.width+x].a;
                    if (a == EDGES || !CheckCollisionPointRec((Vector2){x+.5f,y+.5f},b)) continue;
                    const bool hit = pick_object(&game,&art,(Vector2){x+.5f,y+.5f}) == subject;
                    size += a == OPAQUE;
                    missed += a == OPAQUE && !hit;
                    gaps += a == CLEAR && hit;
                }
            CHECK(size > 300 && !missed);
            CHECK(carnival_live(k) && k != MERRY_GO_ROUND ? gaps > size/10 : gaps < size/100);
            UnloadImage(mask);
        }
}

// Share of the ink of a line that is found again when its strip is read from the
// left in the turned picture, or from the right.
static double legible(Image from, Image turned, Label l, bool mirrored)
{
    const int w = from.width;
    long ink = 0, found = 0;
    for (int x = l.left; x <= l.right; ++x)
        for (int y = (int)(line(l,x)-l.radius)+1; y < line(l,x)+l.radius; ++y) {
            if (!inked(from,l,x,y) || ink_around(from,l,x,y) < 6) continue;
            const int column = mirrored ? x : l.left+l.right-x, row = (int)lroundf(y-line(l,x)+line(l,column));
            if (((const Color *)from.data)[row*w+column].a < 200) continue;
            ++ink;
            const Color c = ((const Color *)turned.data)[row*w+w-1-column];
            found += apart(c,((const Color *)from.data)[y*w+x]) < apart(c,wall(l));
        }
    return ink ? found/(double)ink : 0;
}

// Turned round, a piece is its own mirror image, except that its signs still
// read from the left. The balloon cart's other side has no writing.
static void signs(void)
{
    for (int k = TICKET_BOOTH; carnival_kind(k); ++k) {
        const Image from = art.masks[k];
        const int w = from.width, h = from.height;
        Image turned = facing_image(k,from);
        CHECK(!turned.data == (carnival_live(k) || k == GLOVEY_GLOVE || k == FUN_FACTORY ||
                               (k >= CARNIVAL_TENT_1 && k <= CARNIVAL_TENT_3)));
        if (!turned.data) continue;
        CHECK(turned.width == w && turned.height == h);
        const Color *p = from.data, *q = turned.data;
        for (int at = 0; at < w*h; ++at) {
            const int x = at%w, y = at/w;
            const Color c = q[y*w+w-1-x];
            bool sign = false;
            for (size_t i = 0; i < sizeof labels/sizeof *labels; ++i)
                sign |= labels[i].kind == k && x >= labels[i].left && x <= labels[i].right &&
                        fabsf(y-line(labels[i],x)) <= labels[i].radius+2;
            CHECK(c.a == p[at].a && (sign || !c.a || !apart(c,p[at])));
        }
        for (size_t i = 0; i < sizeof labels/sizeof *labels; ++i) {
            const Label l = labels[i];
            if (l.kind != k) continue;
            long before = 0, after = 0;
            for (int x = l.left; x <= l.right; ++x)
                for (int y = (int)(line(l,x)-l.radius)+1; y < line(l,x)+l.radius; ++y) {
                    before += paint(k,x,y,p[y*w+x]) == INK && owns(l,x,y);
                    after += paint(k,x,y,q[y*w+w-1-x]) == INK && owns(l,x,y);
                }
            const double reads = legible(from,turned,l,false);
            if (k == BALLOON_CART) CHECK(before && !after);
            else CHECK(labs(after-before) < before/10 && reads > .95 && reads > legible(from,turned,l,true)+.05);
        }
        UnloadImage(turned);
    }
}

// How much of the window a piece fills, in pixels of the 1280x720 view.
static double filled(void)
{
    const Object o = game.town.objects[subject];
    Rectangle b = object_box(&game,&art,o,game.town.flipped[subject]);
    b = (Rectangle){view.x+view.scale*b.x-1,view.y+view.scale*b.y-1,view.scale*b.width+2,view.scale*b.height+2};
    Image mask = cover(draw_piece);
    const Color *m = mask.data;
    double count = 0;
    for (int i = 0; i < mask.width*mask.height; ++i) {
        if (m[i].a == CLEAR) continue;
        count += m[i].a == OPAQUE ? 1 : .5;
        CHECK(CheckCollisionPointRec((Vector2){i%mask.width+.5f,i/mask.width+.5f},b));
    }
    UnloadImage(mask);
    return count/(view.scale*view.scale);
}

// Every window shows the same rides, and none of them upsets the graphics driver.
static void window_sizes(void)
{
    static const struct { int width, height; } sizes[] = {
        {1280,720}, {640,360}, {1024,768}, {2560,1080}, {3840,1080}
    };
    static double usual[LIVE_LOTS];
    for (int i = 0; i < 5; ++i) {
        const int w = sizes[i].width, h = sizes[i].height;
        if (!resize(w,h)) {
            fprintf(stderr,"This desktop allows no window of %dx%d: skipped\n",w,h);
            continue;
        }
        for (int k = 0; k < LIVE_LOTS; ++k) {
            view_piece(models[k].kind,0);
            const double size = filled();
            if (!i) usual[k] = size;
            CHECK(fabs(size/usual[k]-1) < .02);
        }
        stage_fair();
        look(23.65f,2.05f,ZOOM_MIN);
        for (int night = 0; night < 2; ++night) {
            game.sky_ticks = night ? NIGHT : MIDDAY;
            UnloadImage(shot());
        }
        rlCheckErrors();
        CHECK(!complaints);
    }
    CHECK(resize(VIEW_W,VIEW_H));
}

/* ---- pictures, film and timings ------------------------------------------------ */

// The second year on the pier at 100% and at 62.5%, and its two pieces larger below.
static Image second_year(void)
{
    enum { NEAR = 600, TALL = NEAR+386 };
    Image all = GenImageColor(WIDE,TALL,BLACK), large;
    stage_works();
    set_clock(235);
    for (int i = 0; i < 4; ++i) {
        const bool night = i%2, far = i/2;
        const int h = far ? TALL-NEAR-6 : NEAR;
        look(22.6f,2.3f,far ? ZOOM_MIN : ZOOM_HOME);
        game.sky_ticks = night ? NIGHT : MIDDAY;
        Image image = shot();
        ImageDrawImageRec(&all,image,(Rectangle){(image.width-WIDE/2)/2,(image.height-h)/2,WIDE/2,h},
                          (Vector2){night*WIDE/2,far ? NEAR+6 : 0},WHITE);
        UnloadImage(image);
    }
    large = details(PIECES,KINDS-PIECES,false,0);
    ImageResizeCanvas(&all,WIDE,TALL+large.height,0,0,BLACK);
    ImageDrawImageRec(&all,large,(Rectangle){0,0,WIDE,large.height},(Vector2){0,TALL},WHITE);
    UnloadImage(large);
    return all;
}

static void pictures(const char *folder)
{
    CHECK(resize(1280,960));
    stage_fair();
    look(23.65f,2.05f,ZOOM_HOME);
    set_clock(36);
    keep(shot(),folder,"1-carnival-day");
    game.sky_ticks = NIGHT;
    keep(shot(),folder,"2-carnival-night");
    keep(details(0,PIECES,false,0),folder,"3-details");
    keep(second_year(),folder,"4-factory-and-coaster");
    keep(details(0,KINDS,true,1),folder,"5-details-sand");
    CHECK(resize(VIEW_W,VIEW_H));
    stage_fair();
    look(23.65f,2.05f,ZOOM_MIN);
    set_clock(36);
    keep(shot(),folder,"6-smallest-zoom");
    game.sky_ticks = NIGHT;
    keep(shot(),folder,"6-smallest-zoom-night");
}

// A guest on the way along the pier, corner by corner. The pace is their own in
// town: seconds and frames of the walk to a cell.
typedef struct { float a, d; } Stop;
typedef struct { int who; float seconds, frames; Stop way[6]; } Stroller;
static const Stroller strollers[] = {
    {SPONGEBOB,.66f,26,{{15,4},{18,4},{18,5},{33,5},{33,4},{45,4}}},
    {SQUIDWARD,.83f,22,{{23,5},{33,5},{33,4},{45,4}}},
    {SANDY,.69f,24,{{42,8},{9,8}}},
    {PLANKTON,.71f,28,{{30,8},{9,8}}}
};

static Stop along(const Stroller *s, float far)
{
    for (const Stop *from = s->way;; ++from) {
        const float a = from[1].a-from->a, d = from[1].d-from->d, leg = fabsf(a)+fabsf(d);
        if (far <= leg) return (Stop){from->a+a*far/leg,from->d+d*far/leg};
        far -= leg;
    }
}

static void stroll(const Stroller *s, int tick)
{
    const float step = 1/(s->seconds*SIM_HZ);
    const Stop at = along(s,step*(tick+1)), last = along(s,step*tick);
    const Cell zero = deck(0,0);
    Walker *w = &game.walkers[s->who];
    w->position = (Vector2){zero.x+at.d,zero.y+at.a};
    w->cell = (Cell){(int)lroundf(w->position.x),(int)lroundf(w->position.y)};
    w->left = at.d-last.d < at.a-last.a;
    w->uphill = at.d-last.d+at.a-last.a < 0;
    game.gait[s->who] = (Gait){.step={at.d-last.d,at.a-last.a},.distance=fmodf(step*s->frames*(tick+1),2400),
                               .speed=step*s->frames,.weight=1};
}

// Along the pier at night, from the fun house to the saucer ride in 15 seconds.
static void clip(const char *folder)
{
    enum { FRAMES = 15*SIM_HZ };
    stage_fair();
    visitor(PATRICK,29.7f,4.2f);
    for (int i = 0; i < FRAMES; ++i) {
        const float t = i/(FRAMES-1.f), far = t-sinf(2*PI*t)/(2*PI)*.6f;
        for (size_t j = 0; j < sizeof strollers/sizeof *strollers; ++j) stroll(&strollers[j],i);
        look(13+23*far,2.6f-1.1f*far,ZOOM_MAX-1);
        set_clock(i);
        game.sky_ticks = NIGHT+i;
        char name[16];
        snprintf(name,sizeof name,"%04d",i);
        keep(shot(),folder,name);
    }
}

static void timings(void)
{
    enum { WARM = 20, FRAMES = 600 }; // Of each kind, taken in turns.
    static double ms[3][FRAMES]; // Without, with, and the difference of two neighbors.
    static const struct { const char *name; float a; int zoom, ticks; } views[] = {
        {"62.5%",23.65f,ZOOM_MIN,MIDDAY}, {"62.5%, night",23.65f,ZOOM_MIN,NIGHT}, {"100%",23.65f,ZOOM_HOME,MIDDAY},
        {"100%, night",23.65f,ZOOM_HOME,NIGHT}, {"out of view",-50,ZOOM_HOME,MIDDAY}
    };
    stage_fair();
    // The pier is full, so the two of the second year stand in the street beside it.
    stage_piece(HEART_COASTER,deck(18,-6),0);
    stage_piece(FUN_FACTORY,deck(25,-4),0);
    const int all = game.town.count;
    for (int v = 0; v < 5; ++v) {
        game.sky_ticks = views[v].ticks;
        look(views[v].a,2.05f,views[v].zoom);
        for (int i = 0; i < 2*(WARM+FRAMES); ++i) {
            // Every other frame is a little slower by itself, so every other pair swaps.
            const bool with = (i ^ i/2) & 1;
            game.town.count = with ? all : all-KINDS;
            ++game.clock.ticks;
            const double spent = frame_time();
            if (i >= 2*WARM) ms[with][i/2-WARM] = spent;
        }
        for (int i = 0; i < FRAMES; ++i) ms[2][i] = ms[1][i]-ms[0][i];
        for (int i = 0; i < 3; ++i) qsort(ms[i],FRAMES,sizeof ms[i][0],compare_times);
        printf("%-12s  without %.3f ms, with all %d pieces %.3f ms, extra %+.3f ms (medians); 95th %.3f, %.3f\n",
               views[v].name,ms[0][FRAMES/2],KINDS,ms[1][FRAMES/2],ms[2][FRAMES/2],
               ms[0][FRAMES*95/100],ms[1][FRAMES*95/100]);
    }
}

int main(int argc, char **argv)
{
    SetTraceLogLevel(LOG_WARNING);
    const char *mode = argc > 1 ? argv[1] : "";
    const bool review = argc == 3 && !strcmp(mode,"--pictures"), film = argc == 3 && !strcmp(mode,"--clip");
    const bool numbers = argc == 2 && !strcmp(mode,"--measure"), time = argc == 2 && !strcmp(mode,"--time");
    CHECK(argc == 1 || review || film || numbers || time);
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Carnival");
    if (!IsWindowReady()) {
        fprintf(stderr,"No display: skipped the checks that look at pictures\n");
        return 77;
    }
    view = viewport_fit(VIEW_W,VIEW_H);
    CHECK(art_load(&art));
    if (review) pictures(argv[2]);
    else if (film) clip(argv[2]);
    else if (numbers) measure();
    else if (time) timings();
    else {
        SetTraceLogCallback(listen);
        on_the_lot();
        loops();
        unseen_jump();
        clocked();
        ordered();
        factory_door();
        shadowed();
        after_dark();
        hidden_lights();
        outing_behind();
        clicked();
        signs();
        window_sizes();
    }
    art_sync_civilians(&art,NULL,false);
    art_unload(&art);
    city_free(game.city);
    CloseWindow();
    return EXIT_SUCCESS;
}
