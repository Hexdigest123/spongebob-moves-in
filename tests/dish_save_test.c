/* HEX-160 and HEX-788: keep DISH and CHUM separate. A town without the
 * later foods keeps its exact older image and optional parts. */
#include "dish_town.h"
#include "core/dishes.h"
#include "core/elapsed.h"
#include "core/outfits.h"
#include "core/preferences.h"
#include "core/prizes.h"

#include <limits.h>
#include <string.h>

// As in prizes_test.c, use test decorations until an event registers a kind.
const bool prize_kinds[MAX_KINDS] = {[BENCH]=true, [MAILBOX]=true};

enum { STORY_AT = 44, LIMIT = DAY_SAVE_BYTES+16384 };
static const char path[] = "dish-save-test.town1";

static uint32_t get32(const uint8_t *p)
{
    uint32_t v = 0;
    for (int i = 0; i < 4; ++i) v |= (uint32_t)p[i] << (8*i);
    return v;
}

static void put32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8*i));
}

static uint32_t checksum(const uint8_t *data, size_t size)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < size; ++i) hash = (hash ^ data[i])*16777619u;
    return hash;
}

static void sign(uint8_t *data, size_t size) { put32(data+size-4,checksum(data,size-4)); }

static size_t read_file(uint8_t data[LIMIT])
{
    FILE *f = fopen(path,"rb");
    CHECK(f);
    size_t n = fread(data,1,LIMIT,f);
    CHECK(feof(f) && !ferror(f) && !fclose(f));
    return n;
}

static void write_file(const uint8_t *data, size_t n)
{
    FILE *f = fopen(path,"wb");
    CHECK(f && fwrite(data,1,n,f) == n && !fclose(f));
}

static void unchanged(const uint8_t *data, size_t n)
{
    static uint8_t disk[LIMIT];
    CHECK(read_file(disk) == n && !memcmp(data,disk,n));
}

static unsigned rnd(unsigned n)
{
    static unsigned seed = 160;
    seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
    return seed%n;
}

/* ---- the Story ------------------------------------------------------------ */

// Food numbers are in every file, so these stay. Later foods come after them.
static void numbers(void)
{
    const struct { int number, food, did; } saved[] = {
        {40,TOMATO_BISQUE,28}, {41,DUTCHMANS_DOUBLE,16}, {42,SEAWEED_SALAD,22}, {43,CRYING_JOHNNY,15},
        {44,BRUSCHETTA,27}, {45,VEGGIE_PATTY,40}, {46,KETCHUP_KABOBS,95}, {47,KRABBY_KLONE,9511},
        {48,WANNANANA,30011}, {49,LEMON_GELATO,40005}, {50,SAILORS_SURPRISE,25}
    };
    CHECK(CAPSIZE == 39 && FIRST_DISH == 40 && FOOD_COUNT >= 51);
    for (size_t i = 0; i < sizeof saved/sizeof *saved; ++i)
        CHECK(saved[i].food == saved[i].number && recipes[saved[i].food].did == saved[i].did);
}

// The start of DISH, or zero. The larger town in weeks() also has HOME.
static size_t dish_part(const uint8_t *story, size_t size)
{
    if (memcmp(story,"BBF1",4)) return 0;
    size_t part = 8+get32(story+4)+4;
    uint32_t count = get32(story+part-4);
    if (!memcmp(story+part,"HOME",4)) {
        part += 8+get32(story+part+4);
        if (!--count) {
            CHECK(part+4 == size);
            return 0;
        }
    }
    CHECK(count == 1 && !memcmp(story+part,"DISH",4));
    CHECK(part+8+get32(story+part+4)+4 == size);
    return part+8;
}

// The town comes back as it was, and gives the same bytes again.
static FirstDay reads_back(const FirstDay *d)
{
    static uint8_t data[DAY_SAVE_BYTES], again[DAY_SAVE_BYTES];
    FirstDay back;
    size_t size = day_encode(d,data);
    CHECK(size && !!dish_part(data,size) == !!d->dishes && day_decode(&back,data,size));
    CHECK(day_encode(&back,again) == size && !memcmp(again,data,size));
    CHECK(back.dishes == d->dishes && back.random == d->random);
    CHECK(!memcmp(&back.kitchen,&d->kitchen,sizeof d->kitchen));
    CHECK(!memcmp(back.wishes,d->wishes,sizeof d->wishes));
    CHECK(!memcmp(back.wish_age,d->wish_age,sizeof d->wish_age));
    CHECK(!memcmp(&back.request,&d->request,sizeof d->request));
    return back;
}

static bool guest(int who) { return who != PLANKTON && (who < BOT_RED || who > BOT_BLUE); }

// A neighbor who eats this dish, preferably one who can take part in a Lunch for Two.
static int eater(int food)
{
    int who = -1;
    for (int i = 0; i < RESIDENT_COUNT; ++i)
        if (unit_accepts_food(resident_unit(i),food) && (who < 0 || !guest(who))) who = i;
    CHECK(who >= 0);
    return who;
}

// Each dish in every mix of pantry, kitchen, wishes, full stomachs and Lunch for Two.
static void combinations(void)
{
    enum { STOCK = 1, COOKING = 2, READY = 4, WISH = 8, FULL = 16, OTHERS = 32, MIXES = 64 };
    enum { NO_LUNCH, WAITING, SERVED, LUNCHES };
    const FirstDay town = dish_town();
    int towns = 0;
    for (int food = FIRST_DISH; food <= SAILORS_SURPRISE; ++food) {
        const Station station = recipes[food].station;
        const int who = eater(food), friend = who == PATRICK ? SANDY : PATRICK;
        for (int mix = 0; mix < MIXES; ++mix)
            for (int lunch = 0; lunch < LUNCHES; ++lunch) {
                // Nobody waits for a dish of the order that isn't in their cloud.
                if (lunch == WAITING && (!(mix & WISH) || (mix & FULL))) continue;
                if (lunch && !guest(who)) continue;
                FirstDay d = town;
                CHECK(dish_learn(&d,food) && !dish_learn(&d,food));
                for (int i = FIRST_DISH; (mix & OTHERS) && i <= SAILORS_SURPRISE; ++i) dish_learn(&d,i);
                if (mix & STOCK) d.kitchen.stock[food] = 3;
                if (station == FREEZER) d.extra_freezers = 1;
                CHECK(day_slots(&d,station) >= 2);
                if (mix & COOKING)
                    d.kitchen.jobs[job_slot(station,0)] = (Job){food,day_recipe_ticks(&d,food)-food};
                if (mix & READY) d.kitchen.jobs[job_slot(station,1)] = (Job){food,0};
                Wish *w = &d.wishes[who];
                if (!w->served) w->served = 1;
                if (mix & WISH) w->food = food;
                if (mix & FULL) w->wait = meal_fullness(food)+3*SIM_HZ;
                else if (mix & WISH) d.wish_age[who] = WISH_TICKS-food;
                if (lunch) {
                    int first = who < friend ? 0 : 1;
                    d.request.line[first] = (RequestLine){who,food,w->served+(lunch == WAITING)};
                    d.request.line[!first] = (RequestLine){friend,d.wishes[friend].food,d.wishes[friend].served+1};
                }
                CHECK(day_valid(&d));
                reads_back(&d);
                ++towns;
            }
    }
    CHECK(towns > 1000);
}

// Cook, collect and serve through the game's own functions, with a break after each step.
static void cooking(void)
{
    for (int food = FIRST_DISH; food <= SAILORS_SURPRISE; ++food) {
        FirstDay d = dish_town();
        const Station station = recipes[food].station;
        const int slot = job_slot(station,0), who = eater(food);
        CHECK(!day_recipe(&d,food) && !day_can_start(&d,slot,food) && dish_learn(&d,food));
        d = reads_back(&d);
        for (int i = 0; i < FOOD_COUNT; ++i) d.kitchen.stock[i] = recipes[food].needs[i];
        CHECK(day_start(&d,slot,food));
        for (int i = 0; i < FOOD_COUNT; ++i) CHECK(!d.kitchen.stock[i]);
        d = reads_back(&d);
        int half = day_recipe_ticks(&d,food)/2, xp = d.kitchen.xp, coins = d.kitchen.coins;
        day_production_step(&d,half,false);
        CHECK(d.kitchen.jobs[slot].ticks == half && !day_collect(&d,slot));
        d = reads_back(&d);
        CHECK(day_production_step(&d,half,false) && !d.kitchen.jobs[slot].ticks);
        d = reads_back(&d);
        CHECK(day_collect(&d,slot) && d.kitchen.stock[food] == 1 && d.kitchen.xp == xp+recipes[food].xp);
        d = reads_back(&d);
        d.wishes[who] = (Wish){food,0,d.wishes[who].served};
        d.wish_age[who] = 0;
        d = reads_back(&d);
        CHECK(day_offer(&d,who).coins == meal_coins(food) && day_deliver(&d,who,d.wishes[who].served,NULL));
        CHECK(!d.kitchen.stock[food] && d.kitchen.coins == coins+meal_coins(food));
        CHECK(d.wishes[who].wait > meal_fullness(food) && d.wishes[who].wait <= meal_fullness(food)+3*SIM_HZ);
        d = reads_back(&d);
        CHECK(dish_learned(&d,food) && !dish_learn(&d,food));
    }
}

// Stop one tick before both 24-hour recipes finish, reload, then come back
// to full shelves. A blocked collection or payout must leave the town intact.
static void long_recipes(void)
{
    const int foods[] = {TOMATO_BISQUE, KRABBY_KLONE};
    for (int fast = 0; fast <= 1; ++fast) {
        FirstDay d = dish_town();
        d.saved_at = 1800000000LL*SIM_HZ;
        d.saved_fast = fast;
        int rate = fast ? 20 : 1;
        for (int i = 0; i < 2; ++i) {
            int food = foods[i], slot = job_slot(recipes[food].station,0);
            CHECK(dish_learn(&d,food));
            for (int j = 0; j < FOOD_COUNT; ++j) d.kitchen.stock[j] += recipes[food].needs[j];
            CHECK(day_start(&d,slot,food) && d.kitchen.jobs[slot].ticks == 86400*SIM_HZ);
            d.kitchen.stock[food] = day_stock_limit(&d,food);
        }
        d = reads_back(&d);
        CHECK(d.saved_fast == fast);
        day_elapsed(&d,d.saved_at+86400*SIM_HZ/rate-1);
        d = reads_back(&d);
        for (int i = 0; i < 2; ++i) {
            int slot = job_slot(recipes[foods[i]].station,0);
            CHECK(d.kitchen.jobs[slot].ticks == rate && !day_collect(&d,slot));
        }
        day_elapsed(&d,d.saved_at+1);
        d = reads_back(&d);
        for (int i = 0; i < 2; ++i) {
            int food = foods[i], slot = job_slot(recipes[food].station,0), who = eater(food);
            CHECK(d.kitchen.jobs[slot].food == food && !d.kitchen.jobs[slot].ticks);
            d.wishes[who] = (Wish){food,0,1};
            d.kitchen.coins = INT_MAX;
            d = reads_back(&d);
            FirstDay original = d;
            CHECK(!day_collect(&d,slot) && !day_deliver(&d,who,1,NULL));
            CHECK(!memcmp(&d,&original,sizeof d));
            d.kitchen.coins -= meal_coins(food);
            CHECK(day_deliver(&d,who,1,NULL) && d.kitchen.coins == INT_MAX);
            d = reads_back(&d);
            CHECK(day_collect(&d,slot) && !day_collect(&d,slot));
            CHECK(d.kitchen.stock[food] == day_stock_limit(&d,food));
        }
    }
}

// Two copies of a town live through the same weeks. One is saved and opened again
// after every step. They have to stay the same town, whatever is learned and served.
static void weeks(bool expanded)
{
    static uint8_t data[DAY_SAVE_BYTES], again[DAY_SAVE_BYTES];
    FirstDay open = dish_town();
    if (expanded) add_dish_homes(&open);
    int residents = day_population(&open);
    FirstDay saved = open;
    int served[FOOD_COUNT] = {0}, cooked[FOOD_COUNT] = {0}, lunches = 0;
    for (int step = 0; step < 12000; ++step) {
        unsigned random = rnd(1u<<30);
        for (int copy = 0; copy < 2; ++copy) {
            FirstDay *d = copy ? &saved : &open;
            for (int i = 0; i <= SAILORS_SURPRISE; ++i) // Exercise the original DISH menu.
                if (!wish_food(i) && day_recipe(d,i)) d->kitchen.stock[i] = stock_limit(i,0);
            int food = (int)(random%(SAILORS_SURPRISE+1)), slots = day_slots(d,recipes[food].station);
            for (int i = 0; i < slots && wish_food(food); ++i)
                if (day_start(d,job_slot(recipes[food].station,i),food)) break;
            for (int i = 0; i < STORY_JOBS; ++i) {
                Job *job = &d->kitchen.jobs[i];
                int pot = job->food;
                if (job->ticks > SIM_HZ && (random >> i%24)%8 == 0) job->ticks = SIM_HZ;
                if (pot >= 0 && (random >> i%24)%8 == 1 && day_collect(d,i) && copy) ++cooked[pot];
            }
            int who = (int)(random/13%residents), meal = d->wishes[who].food;
            if (random%5 && day_hungry(d,who) && day_deliver(d,who,d->wishes[who].served,NULL) && copy)
                ++served[meal];
            if (random%17 == 0 && d->wishes[who].wait > 1) d->wishes[who].wait = 1;
            TownRequest offer = request_preview(d,UINT64_MAX,NULL);
            if (offer.line[0].target && random%4 == 0) CHECK(day_request_accept(d,UINT64_MAX,offer));
            if (request_progress(d) == 2 && random%6 == 0) {
                CHECK(day_request_claim(d,NULL));
                lunches += copy;
            } else if (random%300 == 0) day_request_cancel(d);
            int ticks = 1+(int)(random/17%900);
            day_advance(d,ticks,random%2);
            day_wish_step(d,ticks);
            CHECK(day_valid(d));
        }
        size_t size = day_encode(&open,data);
        CHECK(size && day_encode(&saved,again) == size && !memcmp(data,again,size));
        saved = reads_back(&saved);
    }
    // Over Toast they learned the ten, and ate and cooked them all. Nobody shares the last one.
    CHECK(lunches > 50);
    for (int food = FIRST_DISH; food <= SAILORS_SURPRISE; ++food) {
        bool taught = food != SAILORS_SURPRISE;
        CHECK(dish_learned(&open,food) == taught && !!served[food] == taught && !!cooked[food] == taught);
    }
}

// Both checksums come from a86473b, the last build that knew forty foods.
static const uint32_t story_before = 0xf80e65c2, city_before = 0xdffddcc9;

static void untouched(void)
{
    static uint8_t data[DAY_SAVE_BYTES], again[DAY_SAVE_BYTES];
    FirstDay d = dish_town(), back;
    size_t size = day_encode(&d,data);
    CHECK(size == DAY_IMAGE_BYTES && checksum(data,size) == story_before);
    CHECK(day_decode(&back,data,size) && day_encode(&back,again) == size && !memcmp(data,again,size));
    // Everything from an older town is still in the image once it has learned a dish.
    for (int food = FIRST_DISH; food <= SAILORS_SURPRISE; ++food) {
        FirstDay next = d;
        CHECK(dish_learn(&next,food));
        size_t more = day_encode(&next,again);
        CHECK(more > size && !memcmp(again+8,data,size));
        CHECK(!day_encode_image(&next,again)); // This one would lose the dish without a word.
        next.dishes = 0;
        CHECK(day_encode(&next,again) == size && !memcmp(data,again,size));
        // No dish without its recipe.
        next.kitchen.stock[food] = 1;
        CHECK(!day_valid(&next) && !day_encode(&next,again));
    }
}

// A town with something in every field of the part.
static FirstDay busy_town(void)
{
    FirstDay d = dish_town();
    for (int food = FIRST_DISH; food <= SAILORS_SURPRISE; ++food)
        if (food != LEMON_GELATO) CHECK(dish_learn(&d,food));
    d.kitchen.stock[TOMATO_BISQUE] = 2;
    d.kitchen.stock[SEAWEED_SALAD] = 4;
    d.kitchen.jobs[job_slot(GRILL,1)] = (Job){CRYING_JOHNNY,900};
    d.kitchen.jobs[job_slot(CHUM_GRILL,0)] = (Job){KRABBY_KLONE,0};
    d.wishes[JUDY] = (Wish){VEGGIE_PATTY,0,3};
    d.wishes[LARRY] = (Wish){SEAWEED_SALAD,0,1};
    d.wishes[SPONGEBOB] = (Wish){TOAST,meal_fullness(TOMATO_BISQUE)+60,5};
    d.request = (TownRequest){.line={{JUDY,VEGGIE_PATTY,4},{LARRY,SEAWEED_SALAD,2}}};
    CHECK(day_valid(&d));
    return d;
}

static void refused(const uint8_t *data, size_t size)
{
    static FirstDay keep = {.name="keep"};
    static const FirstDay before = {.name="keep"};
    CHECK(!day_decode(&keep,data,size) && !memcmp(&keep,&before,sizeof keep));
}

static void prerequisites(void)
{
    uint8_t data[DAY_SAVE_BYTES];
    FirstDay d;
    day_init(&d);
    for (int stage = 0; stage < 3; ++stage) {
        if (stage) {
            d = dish_town();
            d.learned[1] = 0;
            if (stage == 1) d.learned[0] = d.croutons_made = 0;
        }
        for (int food = FIRST_DISH; food < SAILORS_SURPRISE; ++food) CHECK(!dish_learn(&d,food));
        CHECK(day_valid(&d) && dish_learn(&d,SAILORS_SURPRISE));
        d = reads_back(&d);
        CHECK(!dish_learn(&d,SAILORS_SURPRISE));
        size_t size = day_encode(&d,data), at = dish_part(data,size);
        CHECK(at && get32(data+at) == 1u << (SAILORS_SURPRISE-FIRST_DISH));
        put32(data+at,1); // Same shape and stock, but Bisque needs both Bakery lessons.
        sign(data,size);
        refused(data,size);
    }

    // Earlier towns can have a substitute still queued while learning new recipes.
    d = dish_town();
    d.wishes[MARTHA] = (Wish){JELLY_PATTY,meal_fullness(TOAST),1};
    CHECK(dish_learn(&d,VEGGIE_PATTY) && dish_learn(&d,DUTCHMANS_DOUBLE));
    d = reads_back(&d);
    CHECK(!day_recipe(&d,WANNANANA) && day_recipe(&d,VEGGIE_PATTY) &&
          day_lesson(&d,PATRICK) == WANNANANA && d.wishes[MARTHA].food == JELLY_PATTY);
    day_advance(&d,d.wishes[MARTHA].wait,false);
    d.kitchen.stock[JELLY_PATTY] = 1;
    CHECK(day_deliver(&d,MARTHA,1,NULL) && day_valid(&d));
}

// Give the recipe exactly enough kelp. In the altered file, leave one
// extra kelp unspent in a valid older image and keep both checksums valid.
static void check_kelp(const FirstDay *d)
{
    uint8_t bytes[DAY_SAVE_BYTES];
    reads_back(d);
    size_t n = day_encode(d,bytes);
    FirstDay shortfall = *d;
    ++shortfall.kitchen.stock[FOOD_KELP];
    CHECK(!day_valid(&shortfall));
    FirstDay image = dishes_hidden(&shortfall);
    CHECK(n && day_encode_image(&image,bytes+8) == get32(bytes+4));
    sign(bytes,n);
    refused(bytes,n);
}

static void kelp_dishes(void)
{
    const int foods[] = {DUTCHMANS_DOUBLE,SEAWEED_SALAD,SAILORS_SURPRISE};
    for (size_t i = 0; i < sizeof foods/sizeof *foods; ++i) {
        int food = foods[i], cost = recipes[food].needs[FOOD_KELP], slot = job_slot(GRILL,0);
        FirstDay d = dish_town();
        CHECK(dish_learn(&d,food) && cost > 0);
        d.kelp_harvests = d.shakes_made+(cost+1)/2;
        for (int j = 0; j < FOOD_COUNT; ++j) d.kitchen.stock[j] = recipes[food].needs[j];
        d.kitchen.stock[FOOD_KELP] += cost%2;
        CHECK(day_valid(&d) && day_start(&d,slot,food));
        check_kelp(&d);
        CHECK(day_production_step(&d,d.kitchen.jobs[slot].ticks,false));
        check_kelp(&d);
        CHECK(day_collect(&d,slot));
        check_kelp(&d);
    }
}

// Keep staging's part order even while a critic visit and cooking overlap.
static void shared_file(void)
{
    uint8_t data[DAY_SAVE_BYTES], again[DAY_SAVE_BYTES];
    FirstDay d = busy_town(), back;
    CHECK(outfit_earn(&d,OUTFIT_NAVY) && outfit_wear(&d,KRABS,OUTFIT_NAVY));
    CHECK(day_critic_start(&d) && day_critic_arrive(&d));
    size_t size = day_encode(&d,data);
    CHECK(size && !memcmp(data,"BBF1",4));
    size_t count = 8+get32(data+4), outfit = count+4, critic = outfit+16, dish = critic+24;
    CHECK(get32(data+count) == 3 && !memcmp(data+outfit,"OUTF",4));
    CHECK(!memcmp(data+critic,"CRIT",4) && !memcmp(data+dish,"DISH",4));
    CHECK(day_decode(&back,data,size) && day_encode(&back,again) == size && !memcmp(data,again,size));
    CHECK(back.dishes == d.dishes && back.critic.phase == CRITIC_LOOKING && outfit_worn(&back,KRABS) == OUTFIT_NAVY);
    // Move CRIT after DISH, keeping all payloads and both checksums valid.
    memcpy(again+critic,data+dish,size-dish-4);
    memcpy(again+size-4-24,data+critic,24);
    sign(again,size);
    refused(again,size);
}

static void damaged(void)
{
    static uint8_t data[DAY_SAVE_BYTES], bad[DAY_SAVE_BYTES+1], again[DAY_SAVE_BYTES];
    const FirstDay d = busy_town();
    FirstDay back;
    const size_t size = day_encode(&d,data), part = dish_part(data,size), end = size-4;
    CHECK(part && day_decode(&back,data,size));

    // Without a new checksum, no wrong byte and no shorter or longer file gets through.
    for (size_t i = 0; i < size; ++i) {
        memcpy(bad,data,size);
        bad[i] ^= 1u << (i%8);
        refused(bad,size);
    }
    for (size_t n = 0; n < size; ++n) refused(data,n);
    memcpy(bad,data,size);
    bad[size] = 0;
    refused(bad,size+1);

    // With one, a number in the part is either refused or a town that saves as this very file.
    const uint32_t values[] = {0,1,2,FIRST_DISH-1,FIRST_DISH,LEMON_GELATO,SAILORS_SURPRISE,
                               PAPRIKA,CHUM_SLURRY,CHUM_SHAKE,CHUM_FRIES,FOOD_COUNT,
                               RESIDENT_COUNT,STORY_JOBS,(1u<<DISH_COUNT)-1,1u<<DISH_COUNT,INT32_MAX,1u<<31,UINT32_MAX};
    // Another stock, slot or time makes another sound town. The words around them fit only once:
    // the mask, ten stocks, two jobs, three wishes and the order.
    enum { STOCKS = 1, JOBS = STOCKS+DISH_COUNT-1, WISHES = JOBS+1+2*3, ORDER = WISHES+1+3*3, FULL = WISHES+3 };
    CHECK(end-part == 4*(ORDER+2) && get32(data+part+4*JOBS) == 2 && get32(data+part+4*WISHES) == 3);
    int kept = 0;
    for (size_t at = part; at < end; at += 4)
        for (size_t v = 0; v < sizeof values/sizeof *values+2; ++v) {
            uint32_t old = get32(data+at);
            uint32_t value = v < 2 ? old+(v ? 1u : UINT32_MAX) : values[v-2];
            if (value == old) continue;
            memcpy(bad,data,size);
            put32(bad+at,value);
            sign(bad,size);
            if (day_decode(&back,bad,size)) {
                size_t word = (at-part)/4;
                CHECK((word >= STOCKS && word < WISHES && word != JOBS) || word == FULL);
                CHECK(day_encode(&back,again) == size && !memcmp(again,bad,size));
                ++kept;
            } else refused(bad,size);
        }
    CHECK(kept > 100);

    // One word too few or too many, no part, the same one twice, and nothing in it.
    memcpy(bad,data,size);
    put32(bad+part-4,(uint32_t)(end-part-4));
    sign(bad,size-4);
    refused(bad,size-4);
    memcpy(bad,data,size);
    put32(bad+part-4,(uint32_t)(end-part+4));
    put32(bad+end,0);
    sign(bad,size+4);
    refused(bad,size+4);
    memcpy(bad,data,size);
    put32(bad+part-12,0);
    sign(bad,part-8+4);
    refused(bad,part-8+4);
    size_t length = end-(part-8);
    memcpy(bad+end,data+part-8,length);
    memcpy(bad,data,end);
    put32(bad+part-12,2);
    sign(bad,size+length);
    refused(bad,size+length);
    memcpy(bad,data,part);
    put32(bad+part-4,0);
    sign(bad,part+4);
    refused(bad,part+4);

    // The image belongs to the part. Another town's image, valid on its own, doesn't fit.
    CHECK(dishes_hidden(&d).wishes[LARRY].food == SALAD);
    for (int change = 0; change < 3; ++change) {
        FirstDay image = dishes_hidden(&d);
        if (change == 0) image.request = (TownRequest){0}, image.wishes[LARRY].food = TOAST; // Seaweed Salad in the part
        if (change == 1) image.kitchen.jobs[job_slot(GRILL,1)] = (Job){PATTY,60}; // Crying Johnny in the part
        if (change == 2) image.wishes[SPONGEBOB].wait -= 60; // Longer than the image can say in the part
        CHECK(day_valid(&image) && !image.dishes);
        memcpy(bad,data,size);
        CHECK(day_encode_image(&image,bad+8) == part-20 && memcmp(bad+8,data+8,part-20));
        sign(bad,size);
        refused(bad,size);
    }

    // A slot on disk: the game reports it as unreadable and doesn't write to it.
    CHECK(day_save_slot(&d,path,true) && day_read_file(&back,path) == STORY_SAVED);
    City *city = NULL;
    FirstDay live;
    CHECK(city_slot_load(&city,path,7) && city_attach(city,&live) && live.dishes == d.dishes);
    memcpy(bad,data,size);
    put32(bad+part,get32(bad+part) | 1u << DISH_COUNT);
    sign(bad,size);
    write_file(bad,size);
    City *none = NULL;
    uint64_t revision;
    CHECK(day_read_file(&back,path) == STORY_UNREADABLE && !day_load(&back,path));
    CHECK(city_slot_inspect(&back,path,&revision) == STORY_UNREADABLE && !city_slot_load(&none,path,7) && !none);
    CHECK(!city_slot_save(city,path) && !day_save_slot(&d,path,true) && !day_save_slot(&d,path,false));
    unchanged(bad,size);
    city_free(city);
    CHECK(!remove(path));
}

/* ---- the City ------------------------------------------------------------- */

static FirstDay day;
static Town town;
static City *city;
static CityId grill;
static uint8_t before[LIMIT]; // A City town that has learned none of the dishes.
static size_t before_size;

static void resume(void)
{
    CHECK(city_slot_load(&city,path,0) && city_attach(city,&day) && day_town(&day,&town));
}

static void found_city(void)
{
    city = dish_city(&day,&town,path);
    grill = city_second(city,GRILL)->id;
    CHECK(city_slot_save(city,path));
    before_size = read_file(before);
    // Its bytes are those of the last build with forty foods, also after a break.
    CHECK(checksum(before,before_size) == city_before);
    resume();
    CHECK(city_slot_save(city,path));
    unchanged(before,before_size);
}

// The one place outside the Story part that holds the dish.
typedef enum { KITCHEN, COUNTER, WISH, EATEN, MENU, MEAL, PLACES } Place;

static void restart(void)
{
    write_file(before,before_size);
    resume();
}

static void eat(int food)
{
    CityHome *h = city->homes;
    h->wish.food = food;
    h->wish.wait = h->wish.eating = 0;
    ++day.kitchen.stock[food];
    CHECK(city_deliver(city,h->fish,h->wish.offer,food,NULL) && h->wish.previous == food);
}

static bool place_dish(Place place, int food)
{
    const Station station = recipes[food].station;
    const bool ordered = civilian_food(&day,food);
    CityHome *h = city->homes;
    if (place == KITCHEN) {
        if (station != GRILL) return false;
        for (int i = 0; i < FOOD_COUNT; ++i) day.kitchen.stock[i] = recipes[food].needs[i];
        CHECK(branch_start(city,grill,0,food));
        return true;
    }
    if (place == COUNTER) {
        int index = station == GRILL ? COUNTER_GRILL_2 : station == JUICER ? COUNTER_JUICE : COUNTER_ICE;
        day.kitchen.stock[food] = 1;
        CHECK(counter_change(city,index,food,1) == ordered);
        day.kitchen.stock[food] = 0;
        return ordered;
    }
    if (!ordered) {
        CHECK(!(civilian_menu(city,NULL) >> food & 1));
        h->wish.food = food;
        CHECK(!city_slot_save(city,path));
        return false;
    }
    if (place == WISH) h->wish.food = food;
    if (place == EATEN) {
        eat(food);
        CHECK(h->wish.wait > meal_fullness(food) && h->wish.food != food);
    }
    if (place == MENU || place == MEAL) {
        Festival offer;
        CHECK(festival_preview(city,&offer) && (offer.eligible >> food & 1) && festival_accept(city,&offer));
    }
    if (place == MEAL) {
        eat(food);
        eat(h->favorite); // Now only the festival's log remembers the dish.
    }
    return true;
}

static bool holds_dish(Place place, int food)
{
    const CityHome *h = city->homes;
    switch (place) {
    case KITCHEN: return city->branches[0].jobs[0].food == food;
    case COUNTER: return counter_held(city,food) == 1;
    case WISH: return h->wish.food == food;
    case EATEN: return h->wish.previous == food;
    case MENU: return city->festival.eligible >> food & 1;
    case MEAL: return city->festival.log[0].food == food;
    default: return false;
    }
}

// The same file around another Story.
static size_t with_story(uint8_t *out, const uint8_t *file, size_t size, const uint8_t *story, size_t bytes)
{
    size_t old = get32(file+4);
    memcpy(out,file,STORY_AT);
    put32(out+4,(uint32_t)bytes);
    memcpy(out+STORY_AT,story,bytes);
    memcpy(out+STORY_AT+bytes,file+STORY_AT+old,size-STORY_AT-old);
    size += bytes-old;
    sign(out,size);
    return size;
}

// Not a single house may appear from such a file, and nothing may write over it.
static void refused_city(const uint8_t *bad, size_t size)
{
    write_file(bad,size);
    City *open = city, *none = NULL;
    FirstDay now = day, summary = {.name="keep"};
    uint64_t revision;
    CHECK(!city_slot_summary(&summary,path) && !strcmp(summary.name,"keep"));
    CHECK(city_slot_inspect(&summary,path,&revision) == STORY_UNREADABLE && !strcmp(summary.name,"keep"));
    CHECK(!city_slot_load(&none,path,1) && !none && !city_slot_load(&city,path,1) && city == open);
    CHECK(!memcmp(&now,&day,sizeof day) && !city_slot_save(city,path));
    unchanged(bad,size);
}

static void check_city_kelp(void)
{
    static uint8_t good[LIMIT], bad[LIMIT], story[DAY_SAVE_BYTES];
    CHECK(city_slot_save(city,path));
    size_t size = read_file(good);
    resume();
    CHECK(city_slot_save(city,path));
    unchanged(good,size);
    ++day.kitchen.stock[FOOD_KELP];
    size_t n = day_encode(&day,story); // Only the branch and its counter put us over budget.
    CHECK(n && !city_branch_jobs_valid(city,city_second(city,GRILL)) && !city_slot_save(city,path));
    --day.kitchen.stock[FOOD_KELP];
    refused_city(bad,with_story(bad,good,size,story,n));
    write_file(good,size);
    resume();
}

static void city_kelp(void)
{
    const int foods[] = {DUTCHMANS_DOUBLE,SEAWEED_SALAD,SAILORS_SURPRISE};
    for (size_t i = 0; i < sizeof foods/sizeof *foods; ++i) {
        restart();
        int food = foods[i], cost = recipes[food].needs[FOOD_KELP];
        CHECK(dish_learn(&day,food));
        // Two served shakes, one still in the pantry and one at the counter.
        day.kelp_harvests = day.shakes_made = 4;
        day.kitchen.stock[KELP_SHAKE] = 2;
        CHECK(counter_change(city,COUNTER_SHAKE,KELP_SHAKE,1));
        int batches = food == SAILORS_SURPRISE ? 1 : 2;
        day.kelp_harvests += batches*cost/2;
        for (int j = 0; j < FOOD_COUNT; ++j) day.kitchen.stock[j] += batches*recipes[food].needs[j];
        if (batches == 2) {
            int slot = job_slot(GRILL,0);
            CHECK(day_start(&day,slot,food) && day_production_step(&day,day_recipe_ticks(&day,food),false));
            CHECK(city_original_collect(city,&day,slot) && counter_change(city,COUNTER_GRILL_2,food,1));
        }
        CHECK(branch_start(city,grill,0,food));
        check_city_kelp();
        CHECK(city_branches_step(city,day_recipe_ticks(&day,food),false));
        check_city_kelp();
        CHECK(branch_collect(city,grill,0) && day.kitchen.stock[food] == 1);
        if (batches == 2) check_city_kelp(); // Only the held serving is outside Story.
    }
}

// Corresponding Story and City files from wardrobe dc3cade, with the same
// test prize table. The tuxedo can be earned elsewhere during the search.
static void wardrobe(FirstDay *d)
{
    CHECK(day_tuxedo_start(d) && day_work_enter(d,SQUIDWARD));
    for (int i = 0; i <= OUTFIT_NAVY; ++i)
        CHECK(outfit_earn(d,i) && outfit_wear(d,outfit_defs[i].who,i));
    CHECK(day_critic_start(d) && day_critic_arrive(d));
    for (int i = 0; i < 256; ++i) CHECK(prize_win(d,i%2 ? BENCH : MAILBOX));
    CHECK(!prize_win(d,BENCH) && day_valid(d));
}

// Every part together. A long wait belongs to DISH even if Bob now wants
// Toast. His class membership and the projected wait both belong to HOME.
static void household_parts(void)
{
    FirstDay d = dish_town(), back;
    add_dish_homes(&d);
    wardrobe(&d);
    d.outfit_wishes = (uint32_t)resident_bit(KRABS);
    CHECK(dish_learn(&d,TOMATO_BISQUE));
    d.wishes[KRABS] = (Wish){TOMATO_BISQUE,0,1};
    d.wishes[BOB] = (Wish){TOAST,meal_fullness(TOMATO_BISQUE)+3*SIM_HZ,2};
    CHECK(day_school_start(&d,FIELD_TRIP,resident_bit(LENNY)|resident_bit(BOB)));
    const int diners[] = {PLANKTON,BOT_RED,BOT_GREEN,BOT_BLUE};
    for (int i = 0; i < 4; ++i) d.wishes[diners[i]] = (Wish){CHUM_FRIES,14430+10*i,2};
    for (int i = 0; i < 3; ++i) {
        d.kitchen.jobs[job_slot(FRUIT,i)] = (Job){PAPRIKA,i};
        d.kitchen.jobs[job_slot(CHUM_GRILL,i)] = (Job){CHUM_SHAKE,i};
    }
    d.kitchen.jobs[34] = (Job){CHUM_SLURRY,1};
    d.kitchen.jobs[35] = (Job){CHUM_GREASE,2};
    d.jelly = 1000;
    for (int i = 0; i < GIFT_SLOTS; ++i) {
        if (i) CHECK(day_add_gift_slot(&d,FLORIST) && day_add_gift_slot(&d,PERFUMERY));
        d.kitchen.stock[SEA_FLOWER] = 7;
        d.kitchen.stock[CUP_CORAL] = 2;
        CHECK(day_start(&d,58+i,BOUQUET) && day_start(&d,65+i,CAPSIZE));
    }
    uint8_t bytes[DAY_SAVE_BYTES], again[DAY_SAVE_BYTES];
    size_t n = day_encode(&d,bytes);
    CHECK(n && get32(bytes+4) == 6915 && !memcmp(bytes+8,"BBEF",4));
    size_t at = 12+DAY_IMAGE_BYTES;
    CHECK(get32(bytes+at-4) == 7);
    const char *tags[] = {"OUTF","TUXE","CRIT","PRIZ","HOME","DISH","CHUM"};
    const int sizes[] = {12,8,16,5124,512,48,172};
    for (int i = 0; i < 7; ++i) {
        CHECK(!memcmp(bytes+at,tags[i],4) && get32(bytes+at+4) == (uint32_t)sizes[i]);
        if (i == 4) {
            const uint8_t *bob = bytes+at+8+7*64;
            CHECK(get32(bob) == BOB && get32(bob+16) == 2 && get32(bob+28) == TOAST);
            CHECK(get32(bob+32) == (uint32_t)day_wish_wait_limit(&d,FIRST_DISH));
        }
        at += 8+sizes[i];
    }
    CHECK(at+4 == n && day_decode(&back,bytes,n));
    CHECK(back.outfit_wishes == resident_bit(KRABS) && school_busy(&back,BOB));
    CHECK(!memcmp(back.wishes,d.wishes,sizeof d.wishes) && !memcmp(&back.kitchen,&d.kitchen,sizeof d.kitchen));
    CHECK(day_encode(&back,again) == n && !memcmp(bytes,again,n));
    CHECK(day_school_step(&back,CLASS_TRAVEL+school_duration(FIELD_TRIP),false));
    CHECK(!school_busy(&back,BOB) && day_school_claim(&back,FIELD_TRIP,NULL));
}

static void all_parts(void)
{
    static uint8_t saved[LIMIT], bad[LIMIT], story[DAY_SAVE_BYTES];
    FirstDay d = dish_town();
    wardrobe(&d);
    size_t size = day_encode(&d,story);
    CHECK(size == 12119 && checksum(story,size) == 0x9630b263);

    restart();
    wardrobe(&day);
    CHECK(city_slot_save(city,path));
    size = read_file(saved);
    CHECK(size == 14892 && checksum(saved,size) == 0x06dba515);
    resume();
    CHECK(city_slot_save(city,path));
    unchanged(saved,size);
    CHECK(dish_secret(&day,SAILORS_SURPRISE) && outfit_worn(&day,KRABS) == OUTFIT_NAVY);
    for (int i = FIRST_DISH; i <= SAILORS_SURPRISE; ++i) CHECK(dish_learn(&day,i));
    day.kitchen.stock[SEAWEED_SALAD] = 4;
    day.wishes[LARRY] = (Wish){SEAWEED_SALAD,0,1};
    day.kitchen.jobs[job_slot(GRILL,0)] = (Job){TOMATO_BISQUE,86400*SIM_HZ};
    day.kitchen.jobs[job_slot(CHUM_GRILL,0)] = (Job){KRABBY_KLONE,35};
    CHECK(city_slot_save(city,path));
    size = read_file(saved);
    CHECK(size == 15000 && checksum(saved,size) == 0xcdaade57);
    const uint8_t *s = saved+STORY_AT;
    size_t bytes = get32(saved+4), count = 8+get32(s+4), first = count+4;
    size_t tux = first+16, crit = tux+16, prizes = crit+24, dish = prizes+8+4+256*20;
    CHECK(get32(s+count) == 5 && !memcmp(s+first,"OUTF",4) && !memcmp(s+tux,"TUXE",4));
    CHECK(!memcmp(s+crit,"CRIT",4) && !memcmp(s+prizes,"PRIZ",4) && get32(s+prizes+8) == 256);
    CHECK(!memcmp(s+dish,"DISH",4) && dish+8+get32(s+dish+4)+4 == bytes);
    resume();
    CHECK(day.outfits == d.outfits && day.outfits_worn == d.outfits_worn && day.tuxedo.ticks == TUXEDO_TICKS);
    CHECK(day.critic.phase == CRITIC_LOOKING && !memcmp(day.prizes,d.prizes,sizeof d.prizes));
    CHECK(day.wishes[LARRY].food == SEAWEED_SALAD && day.kitchen.jobs[job_slot(CHUM_GRILL,0)].ticks == 35);
    CHECK(city_slot_save(city,path));
    unchanged(saved,size);

    // Unknown part, unsupported flags, an extra prize, and swapped PRIZ/DISH.
    // Renew both checksums so these exercise the readers, not just the checksum.
    for (int i = 0; i < 5; ++i) {
        memcpy(story,s,bytes);
        if (i == 0) memcpy(story+dish,"NEXT",4);
        if (i == 1) put32(story+dish+8,UINT32_MAX);
        if (i == 2) put32(story+prizes+8,257);
        if (i == 3) {
            size_t length = bytes-4-dish;
            memcpy(story+prizes,s+dish,length);
            memcpy(story+prizes+length,s+prizes,dish-prizes);
        }
        if (i == 4) put32(story+tux+12,TUXEDO_TICKS+1);
        sign(story,bytes);
        refused_city(bad,with_story(bad,saved,size,story,bytes));
    }
    write_file(saved,size);
    day_elapsed(&day,day.saved_at+86400*SIM_HZ);
    CHECK(day.critic.phase == CRITIC_READY && day.tuxedo.phase == WORK_READY);
    CHECK(day_tuxedo_claim(&day,NULL) && day_critic_claim(&day,NULL));
    CHECK(day_collect(&day,job_slot(GRILL,0)) && day_collect(&day,job_slot(CHUM_GRILL,0)));
    CHECK(city_slot_save(city,path));
    resume();
    CHECK(day.critic.done == 1 && !day_tuxedo_offered(&day) && prize_count(&day,-1) == 256);
    CHECK(day.kitchen.stock[TOMATO_BISQUE] == 1 && day.kitchen.stock[KRABBY_KLONE] == 1);
}

// Fill all eight original slots and all four clouds. Confirm that taking the
// last CHUM state out restores exactly the five earlier parts, including DISH.
static void chum_orders(void)
{
    static uint8_t prior[LIMIT], saved[LIMIT], bad[LIMIT], story[DAY_SAVE_BYTES];
    restart();
    wardrobe(&day);
    for (int i = FIRST_DISH; i <= SAILORS_SURPRISE; ++i) CHECK(dish_learn(&day,i));
    day.kitchen.jobs[job_slot(GRILL,0)] = (Job){TOMATO_BISQUE,1};
    day.wishes[LARRY] = (Wish){SEAWEED_SALAD,0,1};
    int eaters[] = {PLANKTON,BOT_RED,BOT_GREEN,BOT_BLUE};
    for (int i = 0; i < 4; ++i)
        day.wishes[eaters[i]] = (Wish){first_meal(eaters[i]),i ? 0 : meal_fullness(TOMATO_BISQUE),3};
    FirstDay old = day;
    CHECK(city_slot_save(city,path));
    size_t original = read_file(prior);
    for (int i = PAPRIKA; i <= CHUM_FRIES; ++i) day.kitchen.stock[i] = i-PAPRIKA+1;
    for (int i = 0; i < 3; ++i) {
        day.kitchen.jobs[job_slot(FRUIT,i)] = (Job){PAPRIKA,i};
        day.kitchen.jobs[job_slot(CHUM_GRILL,i)] = (Job){i ? CHUM_FRIES : CHUM_SHAKE,5*i};
    }
    day.kitchen.jobs[34] = (Job){CHUM_SLURRY,7200*SIM_HZ};
    day.kitchen.jobs[35] = (Job){CHUM_GREASE,14400*SIM_HZ};
    for (int i = 0; i < 4; ++i) day.wishes[eaters[i]].food = i%2 ? CHUM_SHAKE : CHUM_FRIES;
    CHECK(day_valid(&day) && city_slot_save(city,path));
    size_t size = read_file(saved);
    const uint8_t *s = saved+STORY_AT;
    size_t bytes = get32(saved+4), count = 8+get32(s+4), part = bytes-4-180;
    CHECK(size == original+180 && get32(s+count) == 6);
    CHECK(!memcmp(s+part,"CHUM",4) && get32(s+part+4) == 172);
    CHECK(!memcmp(s+count+4,prior+STORY_AT+count+4,part-count-4));
    size_t jobs = part+8+5*4, wishes = jobs+4+8*12;
    CHECK(get32(s+jobs) == 8 && get32(s+wishes) == 4);
    resume();
    CHECK(city_slot_save(city,path));
    unchanged(saved,size);
    CHECK(day.wishes[PLANKTON].food == CHUM_FRIES && day.wishes[PLANKTON].wait == meal_fullness(TOMATO_BISQUE));
    CHECK(day.kitchen.jobs[41].food == CHUM_FRIES && day.kitchen.jobs[39].ticks == 2);

    // Both checksums are good. Reject wrong stations, overlapping or
    // duplicate slots, locked diners, impossible timers and foreign foods.
    const struct { size_t at; uint32_t value; } faults[] = {
        {part,0}, {part+4,168}, {part+8,UINT32_MAX}, {jobs,9}, {jobs+4,0},
        {jobs+4,26}, {jobs+4,3}, {jobs+8,CHUM_GREASE}, {jobs+8,APPLE},
        {jobs+12,30*SIM_HZ+1}, {wishes,5}, {wishes+4,DAVE}, {wishes+4,BOT_RED},
        {wishes+8,PAPRIKA}, {wishes+8,KRABBY_KLONE}, {wishes+12,INT_MAX}
    };
    for (size_t i = 0; i < sizeof faults/sizeof *faults; ++i) {
        memcpy(story,s,bytes);
        put32(story+faults[i].at,faults[i].value);
        sign(story,bytes);
        refused_city(bad,with_story(bad,saved,size,story,bytes));
    }
    write_file(saved,size);
    day = old;
    CHECK(city_slot_save(city,path));
    unchanged(prior,original);
}

static void chum_image(void)
{
    uint8_t bytes[DAY_SAVE_BYTES], prior[DAY_SAVE_BYTES];
    FirstDay d = dish_town();
    size_t n = day_encode(&d,prior);
    CHECK(n == DAY_IMAGE_BYTES && !memcmp(prior,"BBEF",4));
    // Plankton's BBDG cloud and the BBDN mill and Bucket slots otherwise
    // look like legal jobs and wishes. They must use CHUM, even on their own.
    const struct { int offset, food, slot; } edits[] = {
        {3451,CHUM_SHAKE,-1}, {3451,CHUM_FRIES,-1}, {3963,CHUM_SLURRY,34},
        {3971,CHUM_GREASE,35}, {3979,CHUM_SHAKE,36}, {3987,CHUM_FRIES,37}
    };
    for (size_t i = 0; i < sizeof edits/sizeof *edits; ++i) {
        FirstDay used = d;
        if (edits[i].slot < 0) used.wishes[PLANKTON].food = edits[i].food;
        else used.kitchen.jobs[edits[i].slot] = (Job){edits[i].food,0};
        CHECK(day_valid(&used) && !day_encode_image(&used,bytes));
        CHECK(day_encode(&used,bytes) == n+16+36+12 && !memcmp(prior,bytes+8,n));
        memcpy(bytes,prior,n);
        put32(bytes+edits[i].offset,edits[i].food);
        sign(bytes,n);
        refused(bytes,n);
    }
}

static void three_slots(void)
{
    const char *names[] = {"chum.v1.town1","chum.v1.town2","chum.v1.town3"};
    FirstDay d = dish_town(), back;
    uint8_t saved[3][DAY_SAVE_BYTES], disk[DAY_SAVE_BYTES];
    size_t length[3];
    for (int i = 0; i < 3; ++i) {
        remove(names[i]);
        if (i == 1) CHECK(dish_learn(&d,KRABBY_KLONE));
        if (i == 2) d.kitchen.stock[PAPRIKA] = 1;
        length[i] = day_encode(&d,saved[i]);
        CHECK(length[i] && day_save_slot(&d,names[i],true));
        CHECK(city_slot_summary(&back,names[i]) && back.kitchen.stock[PAPRIKA] == (i == 2));
        CHECK(dish_learned(&back,KRABBY_KLONE) == !!i);
    }
    CHECK(length[0] == 6915 && length[2] == length[1]+36);
    const size_t n = length[2], part = n-40;
    CHECK(!memcmp(saved[2]+part,"CHUM",4));
    for (int i = 0; i < 4; ++i) {
        uint8_t bad[DAY_SAVE_BYTES];
        memcpy(bad,saved[2],n);
        if (i == 0) memcpy(bad+part,"NEXT",4);
        if (i == 1) put32(bad+part+8,0); // No job, wish or stock.
        if (i == 2) put32(bad+part+8,UINT32_MAX);
        if (i == 3) bad[n-1] ^= 1;
        else sign(bad,n);
        refused(bad,n);
        FILE *f = fopen(names[2],"wb");
        CHECK(f && fwrite(bad,1,n,f) == n && !fclose(f));
        uint64_t revision = 1;
        CHECK(city_slot_inspect(&back,names[2],&revision) == STORY_UNREADABLE && !revision);
        CHECK(!day_save_slot(&d,names[2],false) && !day_save_slot(&d,names[2],true));
        for (int j = 0; j < 3; ++j) {
            f = fopen(names[j],"rb");
            CHECK(f && fread(disk,1,sizeof disk,f) == length[j] && !fclose(f));
            CHECK(!memcmp(disk,j == 2 ? bad : saved[j],length[j]));
        }
    }
    for (int i = 0; i < 3; ++i) CHECK(!remove(names[i]));
}

static void city_places(void)
{
    static uint8_t saved[LIMIT], bad[LIMIT], story[DAY_SAVE_BYTES];
    int files = 0;
    for (int food = FIRST_DISH; food <= SAILORS_SURPRISE; ++food)
        for (Place place = 0; place < PLACES; ++place) {
            restart();
            CHECK(!holds_dish(place,food) && dish_learn(&day,food));
            if (!place_dish(place,food)) continue;
            ++files;
            CHECK(holds_dish(place,food) && city_slot_save(city,path));
            size_t size = read_file(saved), bytes = get32(saved+4), part = dish_part(saved+STORY_AT,bytes);
            CHECK(part);
            resume();
            CHECK(holds_dish(place,food) && dish_learned(&day,food) && city_slot_save(city,path));
            unchanged(saved,size);

            // The part is missing. What's left is a sound Story on its own.
            FirstDay alone = dishes_hidden(&day), back;
            size_t n = day_encode(&alone,story);
            CHECK(n && n == get32(saved+STORY_AT+4) && !memcmp(story,saved+STORY_AT+8,n));
            refused_city(bad,with_story(bad,saved,size,story,n));
            // It has learned another dish, but not this one.
            int other = food == TOMATO_BISQUE ? VEGGIE_PATTY : TOMATO_BISQUE;
            CHECK(dish_learn(&alone,other) && (n = day_encode(&alone,story)) && day_decode(&back,story,n));
            refused_city(bad,with_story(bad,saved,size,story,n));
            // A damaged part, with both checksums renewed. Any other number is another sound town.
            for (size_t at = STORY_AT+part; at < STORY_AT+bytes-4; at += 4)
                for (int bit = 0; bit < 32; bit += 5) {
                    memcpy(bad,saved,size);
                    bad[at+(size_t)bit/8] ^= 1u << (bit%8);
                    sign(bad+STORY_AT,bytes);
                    sign(bad,size);
                    if (!day_decode(&back,bad+STORY_AT,bytes)) {
                        refused_city(bad,size);
                        continue;
                    }
                    write_file(bad,size);
                    City *sound = NULL;
                    if (!city_slot_load(&sound,path,1)) {
                        refused_city(bad,size);
                        continue;
                    }
                    FirstDay live;
                    CHECK(city_attach(sound,&live) && dish_learned(&live,food) && city_slot_save(sound,path));
                    unchanged(bad,size);
                    city_free(sound);
                }
        }
    // Five places for each of the nine dishes the fish order. A second grill for the seven
    // cooked there, and for Sailor's Surprise.
    CHECK(files == 9*5+7+1);
    city_free(city);
    city = NULL;
    CHECK(!remove(path));
}

int main(void)
{
    remove(path);
    numbers();
    untouched();
    combinations();
    cooking();
    long_recipes();
    weeks(false);
    weeks(true);
    prerequisites();
    kelp_dishes();
    shared_file();
    damaged();
    chum_image();
    three_slots();
    found_city();
    city_kelp();
    all_parts();
    household_parts();
    chum_orders();
    city_places();
    puts("Dishes stay in every save.");
    return 0;
}
