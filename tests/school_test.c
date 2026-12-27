#include "editor.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static Game game;

static void reset(void)
{
    game_init(&game);
    game.mode = STORY;
    story_camera(&game.camera);
}

static void reload(void)
{
    const char *path = "school-test.town";
    FirstDay *d = &game.day;
    uint64_t flips = d->lot_flips;
    CHECK(day_valid(d) && day_save(d,path));
    FILE *file = fopen(path,"rb");
    char magic[4];
    CHECK(file && fread(magic,1,4,file) == 4 && !fclose(file));
    CHECK(!memcmp(magic,d->lot_backs ? "BBDQ" : "BBDM",4));
    reset();
    CHECK(day_load(d,path) && !remove(path));
    CHECK(d->lot_flips == flips && day_town(d,&game.town));
}

static void gain(const FirstDay *before, Payout pay)
{
    CHECK(game.day.kitchen.coins == before->kitchen.coins+pay.coins);
    CHECK(game.day.kitchen.xp == before->kitchen.xp+pay.xp);
    CHECK(game.day.jelly == before->jelly+pay.jelly);
}

static void check_school(int x, int y, int size, bool flipped)
{
    FirstDay *d = &game.day;
    Town *t = &game.town;
    int index = day_lot_index(d,SCHOOL_LOT);
    CHECK(index >= 0 && index < t->count && t->objects[index].kind == BOATING_SCHOOL);
    CHECK(t->objects[index].x == x && t->objects[index].y == y && t->flipped[index] == flipped);
    Footprint f = town_footprint(t,footprints,index);
    CHECK(f.w == size && f.h == size);
    // The school sits off-center. A half turn must carry it across the
    // center of the actual footprint, including the compact 3x3 fallback.
    float mid = (size-1)*.5f;
    Vector2 center = cell_screen(game.camera,x+mid,y+mid);
    float scale = zoom_scale(game.camera.zoom)*size/CAMPUS_SIZE;
    const Vector2 offsets[] = {{-56,-42},{56,-42},{56,42},{-56,42}};
    for (int facing = 0; facing < 4; ++facing) {
        int side = campus_size(&game,t->objects[index],facing);
        CHECK(side == size);
        Vector2 base = school_base(&game,t->objects[index],side,facing);
        CHECK(fabsf(base.x-center.x-offsets[facing].x*scale/sqrtf(2)) < .001f);
        CHECK(fabsf(base.y-center.y-offsets[facing].y*scale/sqrtf(2)) < .001f);
    }
    for (int j = y; j < y+size; ++j) {
        for (int i = x; i < x+size; ++i) {
            Cell c = {i,j};
            CHECK(town_at(t,footprints,c) == index);
            CHECK(!t->paths[j][i] && !day_road(d,t,c,true));
            CHECK(day_check(d,t,(Object){GARDEN,i,j},-1) == PLACE_OCCUPIED);
        }
    }
}

static void build(int lot, Object site, int cost)
{
    FirstDay *d = &game.day;
    Town *t = &game.town;
    CHECK(day_unlocked(d,lot) && lot_kinds[lot] == site.kind && lot_prices[lot] == cost);
    int coins = d->kitchen.coins;
    d->kitchen.coins = cost-1;
    CHECK(!day_begin_build(d,t,site,false) && d->kitchen.coins == cost-1);
    d->kitchen.coins = coins;
    CHECK(day_begin_build(d,t,site,false));
    if (lot == SCHOOL_LOT) check_school(site.x,site.y,CAMPUS_SIZE,false);
    CHECK(d->construction[lot] == 600*SIM_HZ && !day_build_step(d,600*SIM_HZ-1));
    CHECK(!day_built(d,lot) && !day_unlocked(d,lot));
    if (lot == SCHOOL_LOT) CHECK(!day_unlocked(d,PUFF_LOT));
    if (lot == PUFF_LOT) CHECK(!day_unlocked(d,MUSEUM_LOT) && !day_present(d,PUFF));
    if (lot == MUSEUM_LOT) CHECK(!day_school_start(d,FIELD_TRIP,1<<DAVE));

    uint64_t facing = d->lot_flips | (UINT64_C(1)<<lot);
    CHECK(day_move_facing(d,t,day_lot_index(d,lot),(Cell){site.x+1,site.y},true));
    CHECK(d->lot_flips == facing && d->kitchen.coins == coins-cost);
    reload();
    int index = day_lot_index(d,lot);
    CHECK(index >= 0 && index < t->count && t->flipped[index]);
    CHECK(t->objects[index].x == site.x+1 && t->objects[index].y == site.y);
    if (lot == SCHOOL_LOT) {
        check_school(site.x+1,site.y,CAMPUS_SIZE,true);
        for (int y = site.y; y < site.y+CAMPUS_SIZE; ++y)
            CHECK(town_at(t,footprints,(Cell){site.x,y}) == -1);
    }
    CHECK(d->construction[lot] == 1 && day_build_step(d,1) == (UINT64_C(1)<<lot));
    CHECK(day_built(d,lot) && !day_build_step(d,1));
}

static void neighborhood(void)
{
    reset();
    FirstDay *d = &game.day;
    Town *t = &game.town;
    day_init(d);
    CHECK(day_town(d,t));
    CHECK(day_build(d,t,(Object){PINEAPPLE,11,22}));
    d->harvests = 63;
    d->kitchen.coins = 50000;
    d->kitchen.stock[BURGER] = 1;
    CHECK(day_build(d,t,(Object){DAVE_HOME,20,21}));
    CHECK(day_deliver(d,DAVE,0,NULL));
    d->kitchen.xp = 800;
    CHECK(!day_unlocked(d,SCHOOL_LOT));
    CHECK(day_build(d,t,(Object){BAKERY,20,9}));
    d->kitchen.xp = 799;
    CHECK(!day_unlocked(d,SCHOOL_LOT));
    d->kitchen.xp = 800;
    CHECK(day_unlocked(d,SCHOOL_LOT) && !day_unlocked(d,PUFF_LOT));
    CHECK(CAMPUS_SIZE == 6 && day_expand(d,1));
    // The building would fit, but the track crosses the parcel boundary.
    Object edge = {BOATING_SCHOOL,15,0};
    CHECK(day_check(d,t,edge,-1) == PLACE_OUTSIDE && !day_begin_build(d,t,edge,false));
    CHECK(day_expand(d,2));
    Cell corner = {14,5};
    CHECK(day_road(d,t,corner,true));
    Object school = {BOATING_SCHOOL,9,0};
    int coins = d->kitchen.coins;
    CHECK(day_check_facing(d,t,school,-1,true) == PLACE_PATH);
    CHECK(!day_begin_build(d,t,school,true) && d->kitchen.coins == coins);
    editor_action(&game,(Action){ACT_LOT,SCHOOL_LOT});
    game.preview = school;
    game.pinned = true;
    editor_action(&game,(Action){ACT_CONFIRM,0});
    CHECK(game.tool == PLACE && game.pinned && game.message_time > 0 && !strstr(game.message,"coins"));
    CHECK(d->kitchen.coins == coins && !day_placed(d,SCHOOL_LOT));
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(day_road(d,t,corner,false));
    build(SCHOOL_LOT,(Object){BOATING_SCHOOL,9,0},1500);
    CHECK(!day_present(d,PUFF) && !day_school_start(d,DRIVING,0));
    story_click(&game,day_lot_index(d,SCHOOL_LOT));
    CHECK(game.panel == SCHOOL_PANEL && game.class_kind == DRIVING);
    editor_action(&game,(Action){ACT_CLOSE,0});
    CHECK(!day_build(d,t,(Object){PUFF_HOME,15,5}));
    build(PUFF_LOT,(Object){PUFF_HOME,16,0},1550);
    CHECK(day_home_lot(PUFF) == PUFF_LOT && day_tenant(PUFF_LOT) == PUFF);
    CHECK(day_present(d,PUFF) && day_hungry(d,PUFF) && d->wishes[PUFF].food == SALAD);
    CHECK(day_rent_left(d,PUFF) == PUFF_RENT_TICKS);
    CHECK(!day_school_start(d,COMPLAINT,0) && !day_school_start(d,FIELD_TRIP,1<<DAVE));
    d->kitchen.xp = 3725; // No level bonuses during payout checks.
}

static void crowded_campus(void)
{
    FirstDay *d = &game.day;
    Town *t = &game.town;
    int school = day_lot_index(d,SCHOOL_LOT), home = day_lot_index(d,PUFF_LOT);
    int coins = d->kitchen.coins;
    CHECK(!day_move(d,t,home,(Cell){15,5}));
    CHECK(!day_move(d,t,school,(Cell){14,0}));
    check_school(10,0,CAMPUS_SIZE,true);

    // Older BBDM saves can put the 3x3 school flush against Puff's home.
    // The house comes later in lot order and must keep all its cells.
    d->lots[SCHOOL_LOT] = (Cell){14,0};
    CHECK(day_town(d,t));
    reload();
    check_school(14,0,3,true);
    game.hovered = school;
    for (int step = 1; step <= 4; ++step) {
        editor_action(&game,(Action){ACT_FLIP,0});
        CHECK(game.moving == school && game.pinned && game.preview_flipped == (1+step)%4);
        CHECK(campus_size(&game,game.preview,game.preview_flipped) == 3 && preview_result(&game) == PLACE_OK);
    }
    CHECK(campus_size(&game,(Object){BOATING_SCHOOL,12,0},game.preview_flipped) == CAMPUS_SIZE);
    editor_action(&game,(Action){ACT_CONFIRM,0});
    CHECK(game.tool == BROWSE && !game.dirty && !game.message_time);
    check_school(14,0,3,true);
    for (int y = 0; y < 6; ++y)
        for (int x = 14; x < 20; ++x)
            CHECK(town_at(t,footprints,(Cell){x,y}) == (y >= 3 ? -1 : x < 17 ? school : home));

    // Compact is a load fallback only. Moving must make room for the track.
    CHECK(!day_move_facing(d,t,school,(Cell){12,0},false));
    CHECK(day_road(d,t,(Cell){15,5},true));
    CHECK(!day_move(d,t,school,(Cell){10,0}));
    CHECK(day_road(d,t,(Cell){15,5},false));
    CHECK(day_move_facing(d,t,school,(Cell){10,0},false));
    check_school(10,0,CAMPUS_SIZE,false);
    CHECK(town_at(t,footprints,(Cell){16,0}) == -1);
    CHECK(day_move_facing(d,t,school,(Cell){10,0},true));
    reload();
    check_school(10,0,CAMPUS_SIZE,true);
    CHECK(d->kitchen.coins == coins && town_at(t,footprints,(Cell){17,0}) == home);
}

static void sandbox_school(void)
{
    Town t = {0};
    CHECK(town_place(&t,footprints,(Object){BOATING_SCHOOL,0,0},-1));
    Footprint f = town_footprint(&t,footprints,0);
    CHECK(f.w == 3 && f.h == 3 && town_at(&t,footprints,(Cell){2,2}) == 0);
    CHECK(town_path(&t,footprints,(Cell){3,2},true));
}

static void lamp_and_rent(void)
{
    FirstDay *d = &game.day;
    CHECK(day_work_start(d,PUFF) && !day_school_start(d,DRIVING,0));
    day_step(d,SIM_HZ);
    CHECK(d->work[PUFF].phase == WORK_GOING && !day_away(d,PUFF));
    CHECK(day_work_enter(d,PUFF) && d->work[PUFF].phase == WORK_INSIDE);
    CHECK(d->work[PUFF].ticks == 300*SIM_HZ && day_away(d,PUFF));
    day_step(d,300*SIM_HZ-1);
    reload();
    CHECK(!day_work_claim(d,PUFF,NULL) && day_step(d,1));
    CHECK(!day_away(d,PUFF) && day_work_claim(d,PUFF,NULL));
    CHECK(!day_work_claim(d,PUFF,NULL) && d->work_done[PUFF] == 1);
    CHECK(d->cooldown[PUFF] == 120*SIM_HZ && !day_work_start(d,PUFF));
    day_step(d,day_rent_left(d,PUFF)-1);
    CHECK(!day_take_rent(d,PUFF) && day_step(d,1));
    reload();
    CHECK(d->visits[PUFF] == -1 && day_rent_left(d,PUFF) == 0);
    FirstDay before = *d;
    CHECK(day_take_rent(d,PUFF) && !day_take_rent(d,PUFF));
    CHECK(day_rent_left(d,PUFF) == PUFF_RENT_TICKS);
    gain(&before,(Payout){140,28,0});
}

static void finish_class(int kind, uint64_t members, int seconds, Payout reward)
{
    FirstDay *d = &game.day;
    SchoolJob *job = &d->school;
    CHECK(job->kind == kind && job->members == members && job->travel == 3*SIM_HZ);
    CHECK(!day_school_start(d,DRIVING,0));
    day_advance(d,3*SIM_HZ-1,true);
    reload();
    CHECK(job->travel == 1 && job->members == members && job->kind == kind);
    day_advance(d,2,true); // Only the tick after arrival gets accelerated.
    CHECK(!job->travel && job->ticks == seconds*SIM_HZ-20);
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        bool attending = (members & resident_bit(who)) != 0;
        CHECK(day_working(d,who) == attending && day_away(d,who) == attending);
        if (attending) CHECK(!day_work_start(d,who));
    }
    if (members & resident_bit(SPONGEBOB)) {
        CHECK(!day_spar_start(d));
        CHECK(!day_fish_start(d,SPONGEBOB,false));
    }
    FirstDay before = *d;
    day_advance(d,seconds*SIM_HZ-21,false);
    CHECK(job->ticks == 1 && !day_school_claim(d,kind,NULL));
    CHECK(day_advance(d,1,false));
    for (int who = 0; who < RESIDENT_COUNT; ++who)
        if (members & resident_bit(who)) CHECK(!day_working(d,who) && !day_away(d,who));
    reload();
    CHECK(job->kind == kind && job->members == members && !job->ticks);
    CHECK(!day_school_claim(d,kind == DRIVING ? COMPLAINT : DRIVING,NULL));
    CHECK(!job->done[kind-1] && !job->cooldown[kind-1]);
    gain(&before,(Payout){0});
    editor_action(&game,(Action){ACT_SCHOOL_PANEL,kind});
    CHECK(game.panel == SCHOOL_PANEL && game.class_kind == kind);
    editor_action(&game,(Action){ACT_CLASS_CLAIM,kind});
    CHECK(job->kind == CLASS_NONE && !job->members);
    reload();
    CHECK(!day_school_claim(d,kind,NULL));
    gain(&before,reward);
    for (int k = DRIVING; k < CLASS_COUNT; ++k) {
        CHECK(job->done[k-1] == (k == kind));
        CHECK(job->cooldown[k-1] == (k == kind ? 120*SIM_HZ : 0));
    }
    CHECK(day_valid(d));
}

static void practice_route(void)
{
    // Sample complete sessions in active time, including turns and reversing.
    // The projected tires and bow must stay inside the 6 x 6 campus.
    static Game ride;
    ride = game;
    FirstDay before = ride.day;
    ride.day.school.travel = 0;
    before.school.travel = 0;
    int earliest = 1000, latest = 0;
    for (unsigned seed = 0; seed < 10; ++seed) {
        ride.lesson_seed = seed;
        ride.clock.ticks = ride.lesson_start;
        LessonPose last = lesson_pose(&ride);
        int crashes = 0, inflations = 0;
        for (int i = 0; i < 120*SIM_HZ; ++i) {
            ride.clock.ticks = ride.lesson_start + i;
            ride.fast = i%2;
            LessonPose p = lesson_pose(&ride);
            CHECK(fabsf(p.da*p.da+p.db*p.db-1) < .001f);
            CHECK(hypotf(p.a-last.a,p.b-last.b) < 3);
            CHECK(fabsf(p.a+34*p.da) < 135.7f && fabsf(p.b+34*p.db) < 135.7f);
            for (int a = -1; a <= 1; a+=2)
                for (int b = -1; b <= 1; b+=2) {
                    CHECK(fabsf(p.a+17*a*p.da-13*b*p.db) < 135.7f);
                    CHECK(fabsf(p.b+17*a*p.db+13*b*p.da) < 135.7f);
                }
            if (p.impact >= 0 && last.impact < 0) {
                CHECK(fabsf(p.a+34*p.da+31) < 2 && fabsf(p.b+34*p.db+13) < 1);
                if (!crashes) {
                    if (i/SIM_HZ < earliest) earliest = i/SIM_HZ;
                    if (i/SIM_HZ > latest) latest = i/SIM_HZ;
                }
                ++crashes;
            }
            if (p.puff > .95f && last.puff <= .95f) ++inflations;
            CHECK(p.puff == 0 || p.impact >= 0);
            last = p;
        }
        CHECK(crashes >= 2 && crashes <= 3 && inflations == crashes);
        CHECK(!memcmp(&ride.day,&before,sizeof before));
    }
    CHECK(earliest < latest);
}

static void driving(void)
{
    FirstDay *d = &game.day;
    CHECK(!day_built(d,NET_LOT));
    d->kitchen.stock[SALAD] = 1;
    CHECK(day_deliver(d,PUFF,0,NULL) && !day_puff_claim(d,NULL));
    d->puff_rent = 1;
    story_click(&game,day_lot_index(d,SCHOOL_LOT));
    CHECK(game.panel == SCHOOL_PANEL && game.class_kind == DRIVING);
    editor_action(&game,(Action){ACT_CLASS_START,DRIVING});
    CHECK(game.panel == NO_PANEL);
    practice_route();
    finish_class(DRIVING,(1<<PUFF)|(1<<SPONGEBOB),900,(Payout){40,10,0});
    CHECK(d->visits[PUFF] == -1 && d->visits[SPONGEBOB] == -1);
    CHECK(day_take_rent(d,PUFF) && d->visits[PUFF] == -1);
    FirstDay before = *d;
    Payout paid;
    CHECK(day_puff_ready(d) && day_puff_claim(d,&paid));
    CHECK(paid.coins == puff_gift.coins && paid.xp == puff_gift.xp && paid.jelly == puff_gift.jelly);
    reload();
    CHECK(!day_puff_ready(d) && !day_puff_claim(d,NULL));
    gain(&before,paid);
}

static void complaint(void)
{
    FirstDay *d = &game.day;
    FirstDay busy = *d;
    CHECK(day_work_start(&busy,SQUIDWARD) && !day_school_start(&busy,COMPLAINT,0));
    CHECK(school_lot(COMPLAINT) == PUFF_LOT && day_school_start(d,COMPLAINT,0));
    finish_class(COMPLAINT,(1<<PUFF)|(1<<SQUIDWARD),1800,(Payout){65,14,0});
    CHECK(!day_puff_claim(d,NULL));
}

static void museum(void)
{
    FirstDay *d = &game.day;
    Town *t = &game.town;
    build(MUSEUM_LOT,(Object){MUSEUM,20,0},4300);
    CHECK(d->lot_flips == (UINT64_C(7)<<33));
    CHECK(day_build(d,t,(Object){NET_STORE,12,7}));
    CHECK(day_expand(d,0));
    CHECK(day_build(d,t,(Object){TREEDOME,0,0}));
    CHECK(day_build(d,t,(Object){JUDY_HOME,6,0}));
    CHECK(day_build(d,t,(Object){HARRY_HOME,6,2}));
    CHECK(day_build(d,t,(Object){GOO_SIGN,8,4}));
    d->larry_met = 1;
    CHECK(day_build(d,t,(Object){GYM,0,5}));
    reload();
    CHECK(d->lot_flips == (UINT64_C(7)<<33) && school_lot(FIELD_TRIP) == MUSEUM_LOT);
    CHECK(!day_school_start(d,FIELD_TRIP,0));
    CHECK(!day_school_start(d,FIELD_TRIP,1<<PUFF));
    CHECK(!day_school_start(d,FIELD_TRIP,(1<<DAVE)|(1<<PATRICK)|(1<<JUDY)|(1<<HARRY)));
    const int guests[] = {DAVE,PATRICK,JUDY,HARRY,SANDY,SPONGEBOB,SQUIDWARD,LARRY};
    for (size_t i = 0; i < sizeof guests/sizeof guests[0]; ++i) {
        FirstDay single = *d;
        CHECK(day_school_start(&single,FIELD_TRIP,1<<guests[i]));
        CHECK(single.school.members == (resident_bit(PUFF)|resident_bit(guests[i])));
        day_advance(&single,CLASS_TRAVEL+FIELD_TRIP_TICKS,false);
        Payout paid;
        CHECK(day_school_claim(&single,FIELD_TRIP,&paid));
        CHECK(paid.coins == 40 && paid.xp == 15 && !paid.jelly);
    }
}

static void museum_doors(void)
{
    FirstDay *d = &game.day;
    FirstDay before = *d;
    const uint64_t guests = resident_bit(JUDY)|resident_bit(HARRY)|resident_bit(SQUIDWARD);
    for (int facing = 0; facing < 4; ++facing) {
        *d = before;
        CHECK(day_town(d,&game.town));
        story_neighbors(&game);
        walk_step(&game,10);
        CHECK(day_school_start(d,FIELD_TRIP,guests));
        walk_step(&game,CLASS_TRAVEL);
        day_advance(d,CLASS_TRAVEL,false);
        CHECK(!d->school.travel && d->school.ticks == FIELD_TRIP_TICKS);
        int index = day_lot_index(d,MUSEUM_LOT);
        CHECK(day_move_facing(d,&game.town,index,(Cell){21,3},facing));
        story_layout_changed(&game,MUSEUM);
        if (facing & 1) {
            reload();
            story_neighbors(&game);
        }
        // The indoor visit needs no actor overlay, even on the first frame after load.
        draw_school_trip(&game,NULL);
        CHECK(resident_available(&game,DAVE));
        uint64_t group = guests | resident_bit(PUFF);
        for (int i = 0; i < RESIDENT_COUNT; ++i)
            if (group & resident_bit(i)) CHECK(day_away(d,i) && !resident_available(&game,i));

        CHECK(day_advance(d,FIELD_TRIP_TICKS,false));
        // Even a claim before the next animation tick must preserve the exit.
        CHECK(day_school_claim(d,FIELD_TRIP,NULL) && !day_school_claim(d,FIELD_TRIP,NULL));
        gain(&before,(Payout){40,25,0});
        walk_step(&game,1);
        Footprint f = town_footprint(&game.town,footprints,index);
        Vector2 center = project(21+(f.w-1)*.5f,3+(f.h-1)*.5f);
        for (int i = 0; i < RESIDENT_COUNT; ++i) {
            if (!(group & resident_bit(i))) continue;
            Walker *w = &game.walkers[i];
            CHECK(w->phase == EXIT_HOUSE && !resident_available(&game,i));
            Vector2 feet = project(w->position.x,w->position.y);
            // The top of the ramp is 45 px right and 18 px below the sprite anchor.
            CHECK(fabsf(feet.x-center.x-(facing == 0 || facing == 3 ? 45 : -45)) < 1);
            CHECK(fabsf(feet.y-center.y-(facing & 2 ? -18 : 18)) < 1);
            CHECK(town_at(&game.town,footprints,w->cell) < 0);
        }
        walk_step(&game,DOOR_TICKS);
        for (int i = 0; i < RESIDENT_COUNT; ++i)
            if (group & resident_bit(i)) CHECK(resident_available(&game,i));
    }
    *d = before;
    CHECK(day_town(d,&game.town));
    story_neighbors(&game);
}

static void excursion(void)
{
    FirstDay *d = &game.day;
    uint64_t group = resident_bit(SPONGEBOB)|resident_bit(SANDY)|resident_bit(LARRY);
    FirstDay busy = *d;
    CHECK(day_beach_start(&busy,CONTEST) && !day_school_start(&busy,FIELD_TRIP,group));
    busy = *d;
    CHECK(day_fish_start(&busy,SPONGEBOB,false) && !day_school_start(&busy,DRIVING,0));
    CHECK(!day_school_start(&busy,FIELD_TRIP,group));
    story_click(&game,day_lot_index(d,SCHOOL_LOT));
    editor_action(&game,(Action){ACT_CLASS_SELECT,FIELD_TRIP});
    CHECK(game.class_kind == FIELD_TRIP);
    editor_action(&game,(Action){ACT_CLASS_GUEST,DAVE});
    CHECK(game.class_guests == resident_bit(DAVE));
    editor_action(&game,(Action){ACT_CLASS_GUEST,DAVE});
    CHECK(!game.class_guests);
    editor_action(&game,(Action){ACT_CLASS_GUEST,SPONGEBOB});
    editor_action(&game,(Action){ACT_CLASS_GUEST,SANDY});
    editor_action(&game,(Action){ACT_CLASS_GUEST,LARRY});
    CHECK(game.class_guests == group);
    editor_action(&game,(Action){ACT_CLASS_START,FIELD_TRIP});
    CHECK(game.panel == NO_PANEL && !day_beach_start(d,LIFEGUARD));
    finish_class(FIELD_TRIP,group|resident_bit(PUFF),900,(Payout){40,25,0});
    FirstDay released = *d;
    CHECK(day_work_start(&released,PUFF)); // Lamp is independent of trip cooldown.
    CHECK(day_beach_start(d,CONTEST)); // Guests released; class cooldown belongs to the trip.
    day_advance(d,120*SIM_HZ-1,false);
    CHECK(!day_school_start(d,FIELD_TRIP,1<<JUDY));
    day_advance(d,1,false);
    CHECK(day_school_start(d,FIELD_TRIP,1<<JUDY));
}

int main(void)
{
    sandbox_school();
    neighborhood();
    crowded_campus();
    FirstDay home = game.day;
    lamp_and_rent();
    game.day = home;
    driving();
    game.day = home;
    CHECK(day_start_clearing(&game.day,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(&game.day,&game.town,(Object){MOAI,10,6}));
    CHECK(day_build(&game.day,&game.town,(Object){ROCK_HOME,15,6}));
    FirstDay neighbors = game.day;
    complaint();
    game.day = neighbors;
    museum();
    museum_doors();
    excursion();
    return 0;
}
