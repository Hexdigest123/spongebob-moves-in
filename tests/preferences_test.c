/* Repeat wishes through the delivery path, independently of the weight table. */
#include "core/dishes.h"
#include "core/preferences.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

#define MEAL(food) (UINT64_C(1) << (food))
static const uint64_t menu[RESIDENT_COUNT] = {
    [KRABS] = MEAL(BURGER)|MEAL(SALAD)|MEAL(JELLIED_TOAST)|MEAL(JELLY_PATTY)|MEAL(SEA_SIR_SALAD),
    [SPONGEBOB] = MEAL(BURGER)|MEAL(SALAD),
    [DAVE] = MEAL(BURGER)|MEAL(SALAD),
    [PATRICK] = MEAL(BURGER)|MEAL(JELLIED_TOAST)|MEAL(JELLY_PATTY)|MEAL(ORANGE_JUICE),
    [SQUIDWARD] = MEAL(SALAD)|MEAL(JELLIED_TOAST),
    [SANDY] = MEAL(BURGER)|MEAL(SALAD)|MEAL(JELLIED_TOAST)|MEAL(JELLY_PATTY),
    [JUDY] = MEAL(SALAD)|MEAL(APPLE_JUICE)|MEAL(VEGGIE_PATTY), // The other new dishes need stock.
    [HARRY] = MEAL(SALAD)|MEAL(SEA_SIR_SALAD)|MEAL(APPLE_JUICE)|MEAL(ORANGE_JUICE)
};

static void serve(FirstDay *d, int who)
{
    Wish *w = &d->wishes[who];
    ++d->kitchen.stock[w->food];
    CHECK(day_deliver(d,who,w->served,NULL));
    CHECK(!d->wish_age[who]);
    CHECK(wish_food(w->food) && day_recipe(d,w->food));
}

static void sample(const FirstDay *town, uint64_t unlocked, int residents)
{
    CHECK(day_valid(town));
    for (int who = 0; who < residents; ++who) {
        uint64_t seen = 0;
        int counts[FOOD_COUNT] = {0};
        for (unsigned seed = 1; seed <= 10000; ++seed) {
            FirstDay d = *town;
            d.random = seed;
            // A common meal leaves all rare families eligible for this draw.
            d.wishes[who].food = (menu[who] & MEAL(BURGER)) ? BURGER : SALAD;
            if (!d.wishes[who].served) d.wishes[who].served = 1;
            serve(&d,who);
            int food = d.wishes[who].food;
            ++counts[food];
            seen |= MEAL(food);
        }
        printf("%s:",resident_names[who]);
        for (int food = 0; food < FOOD_COUNT; ++food)
            if (counts[food]) printf(" %s=%d",recipes[food].name,counts[food]);
        puts("");
        CHECK(seen == ((menu[who] | MEAL(TOAST)) & unlocked));
        if (!(unlocked & MEAL(TOAST))) {
            if (who == DAVE) CHECK(counts[BURGER] > 2500 && counts[BURGER] < 3100);
            if (who == SPONGEBOB) CHECK(counts[BURGER] > 4700 && counts[BURGER] < 5300);
        } else {
            if (who == DAVE || who == SPONGEBOB)
                CHECK(counts[TOAST] > 1000 && counts[TOAST] < 3500);
            CHECK(counts[APPLE_JUICE] + counts[ORANGE_JUICE] < 1800);
            CHECK(counts[JELLIED_TOAST] + counts[JELLY_PATTY] < 3000);
            CHECK(counts[SEA_SIR_SALAD] < 1800);
        }
    }
}

static void rare_repeats(const FirstDay *town)
{
    const unsigned drinks = MEAL(APPLE_JUICE)|MEAL(ORANGE_JUICE);
    const unsigned jelly = MEAL(JELLIED_TOAST)|MEAL(JELLY_PATTY);
    const unsigned family[FOOD_COUNT] = {
        [APPLE_JUICE]=drinks, [ORANGE_JUICE]=drinks,
        [JELLIED_TOAST]=jelly, [JELLY_PATTY]=jelly,
        [SEA_SIR_SALAD]=MEAL(SEA_SIR_SALAD)
    };
    for (int who = 0; who <= HARRY; ++who) {
        for (int food = 0; food < FOOD_COUNT; ++food) {
            if (!family[food] || !(menu[who] & MEAL(food))) continue;
            for (unsigned seed = 1; seed <= 512; ++seed) {
                FirstDay d = *town;
                d.random = seed;
                d.wishes[who] = (Wish){food,0,2};
                serve(&d,who);
                CHECK(!(family[food] & MEAL(d.wishes[who].food)));
            }
        }
    }
}

static void juice_limit(const FirstDay *town)
{
    for (unsigned seed = 1; seed <= 512; ++seed) {
        FirstDay d = *town;
        d.random = seed;
        // Judy's apple juice reserves the bar even during her fullness wait.
        d.wishes[JUDY] = (Wish){APPLE_JUICE,(int)(seed % 2),1};
        serve(&d,PATRICK);
        CHECK(!recipe_drink(d.wishes[PATRICK].food));
        d.wish_age[HARRY] = WISH_TICKS-1;
        CHECK(day_wish_step(&d,1) == (1u << HARRY));
        CHECK(!recipe_drink(d.wishes[HARRY].food));

        d = *town;
        d.random = seed;
        day_wish_step(&d,WISH_TICKS);
        int drinks = 0;
        for (int who = 0; who <= HARRY; ++who)
            drinks += recipe_drink(d.wishes[who].food);
        CHECK(drinks <= 1);
    }
}

static void expiry(FirstDay d)
{
    FirstDay before = d;
    CHECK(WISH_TICKS == 300 * SIM_HZ);
    CHECK(!day_wish_step(&d,WISH_TICKS-1));
    CHECK(day_wish_step(&d,1) == (1u << (HARRY+1))-1);
    for (int who = 0; who <= HARRY; ++who) {
        Wish w = d.wishes[who];
        CHECK(!d.wish_age[who] && day_hungry(&d,who));
        CHECK(w.food != before.wishes[who].food && w.served == before.wishes[who].served);
        CHECK((menu[who] | MEAL(TOAST)) & MEAL(w.food));
        CHECK(day_recipe(&d,w.food));
    }
    CHECK(!memcmp(d.kitchen.stock,before.kitchen.stock,sizeof d.kitchen.stock));
    CHECK(d.kitchen.coins == before.kitchen.coins && d.kitchen.xp == before.kitchen.xp);
    CHECK(d.jelly == before.jelly && d.growth_orders == before.growth_orders);
    CHECK(day_valid(&d));
}

static void paused_wishes(FirstDay d)
{
    CHECK(!day_wish_step(&d,10));
    CHECK(d.wish_age[DAVE] == 10 && !d.wish_age[PATRICK]);
    d.visits[DAVE] = VISIT_TICKS;
    CHECK(day_work_start(&d,KRABS) && day_work_enter(&d,KRABS));
    serve(&d,SPONGEBOB);
    CHECK(!day_wish_step(&d,20));
    CHECK(d.wish_age[DAVE] == 10 && d.wish_age[KRABS] == 10);
    CHECK(!d.wish_age[SPONGEBOB] && !d.wish_age[PATRICK]);
    d.visits[DAVE] = 0;
    CHECK(day_wish_step(&d,WISH_TICKS-10) == (1u << DAVE));
}

static void missed_lessons(FirstDay d)
{
    const int teachers[] = {KRABS,SPONGEBOB};
    for (int i = 0; i < 2; ++i) {
        int who = teachers[i];
        if (i) d.croutons_made = 1;
        serve(&d,who);
        day_step(&d,d.wishes[who].wait);
        CHECK(d.wishes[who].food == TOAST);
        d.wish_age[who] = WISH_TICKS-1;
        CHECK(day_wish_step(&d,1) == (1u << who));
        CHECK(d.wishes[who].food != TOAST && !d.learned[i]);
        serve(&d,who);
        CHECK(d.wishes[who].food == TOAST && !d.learned[i]);
        day_step(&d,d.wishes[who].wait);
        serve(&d,who);
        CHECK(d.learned[i] && day_valid(&d));
    }
}

static void plankton_timeout(FirstDay d)
{
    Town town;
    CHECK(day_town(&d,&town));
    CHECK(day_build(&d,&town,(Object){CHUM_BUCKET,10,5}));
    CHECK(d.wishes[PLANKTON].food == TOAST);
    d.wish_age[PLANKTON] = WISH_TICKS-1;
    CHECK(day_wish_step(&d,1) == (1u << PLANKTON));
    CHECK(d.wishes[PLANKTON].food == SALAD && day_valid(&d));
    serve(&d,PLANKTON);
    CHECK(d.wishes[PLANKTON].food == TOAST);
}

static void gene_offer(FirstDay d, int food)
{
    d.wish_age[GENE] = WISH_TICKS-1;
    CHECK(day_wish_step(&d,1) == (1u<<GENE));
    CHECK(d.wishes[GENE].food == food && !d.wish_age[GENE] && day_valid(&d));
    serve(&d,GENE);
    CHECK(preference_weight(GENE,d.wishes[GENE].food) && day_valid(&d));
    if (recipe_drink(food)) CHECK(!recipe_drink(d.wishes[GENE].food));
    if (food == SEA_SIR_SALAD) CHECK(d.wishes[GENE].food != food);
}

static void gene_preferences(FirstDay d)
{
    // Wishtables.csv 5, limited to dishes that the desktop town can make.
    static const unsigned weights[FOOD_COUNT] = {
        [SEA_SIR_SALAD]=400000, [LEMONADE]=799999, [ORANGE_NUT]=799999,
        [BANANA_BREAD]=799999, [BRUSCHETTA]=400000, [TOAST]=9
    };
    CHECK(resident_unit(GENE) == 3011);
    for (int food = 0; food < FOOD_COUNT; ++food) {
        CHECK(preference_weight(GENE,food) == weights[food]);
        CHECK(unit_accepts_food(3011,food) == (weights[food] != 0));
    }

    Town town;
    d.kitchen.xp = 17775;
    CHECK(day_town(&d,&town) && day_build(&d,&town,(Object){CINEMA,23,17}));
    CHECK(day_build(&d,&town,(Object){ORANGE_TREE,9,0}));
    CHECK(day_build(&d,&town,(Object){LEMON_TREE,13,4}));
    CHECK(day_welcome_gene(&d) && day_valid(&d));
    gene_offer(d,SEA_SIR_SALAD);
    d.wishes[HARRY] = (Wish){SEA_SIR_SALAD,1,1};
    gene_offer(d,TOAST); // The only salad is spoken for and the other dishes need stock.
    d.kitchen.stock[BANANA_BREAD] = 1;
    gene_offer(d,BANANA_BREAD);
    d.wishes[DAVE] = (Wish){BANANA_BREAD,1,2};
    gene_offer(d,TOAST);
    d.kitchen.stock[LEMONADE] = 1;
    gene_offer(d,LEMONADE);
    d.kitchen.stock[LEMONADE] = 0;
    d.kitchen.stock[ORANGE_NUT] = 1;
    gene_offer(d,ORANGE_NUT);
    d.wishes[JUDY] = (Wish){APPLE_JUICE,1,1};
    gene_offer(d,TOAST); // A queued drink reserves the whole family.
}

static void man_ray_preferences(FirstDay d)
{
    // Wishtables.csv 17, limited to dishes that the desktop town can make.
    static const unsigned weights[FOOD_COUNT] = {
        [BURGER]=1111111, [LEMONADE]=1111111, [DUTCHMANS_DOUBLE]=1111111,
        [TOMATO_BISQUE]=1111111, [TOAST]=1
    };
    CHECK(resident_unit(MAN_RAY) == 3010);
    for (int food = 0; food < FOOD_COUNT; ++food) {
        CHECK(preference_weight(MAN_RAY,food) == weights[food]);
        CHECK(unit_accepts_food(3010,food) == (weights[food] != 0));
    }

    Town town;
    d.kitchen.xp = 23375;
    CHECK(day_town(&d,&town) && day_build(&d,&town,(Object){JAIL,9,9}));
    CHECK(day_build(&d,&town,(Object){LEMON_TREE,13,4}) && day_valid(&d));
    d.wish_age[MAN_RAY] = WISH_TICKS-1;
    CHECK(day_wish_step(&d,1) == (1u<<MAN_RAY) && d.wishes[MAN_RAY].food == TOAST);
    CHECK(!d.wishes[MAN_RAY].served && day_valid(&d));
    d.kitchen.stock[LEMONADE] = 1;
    uint64_t seen = 0;
    for (unsigned seed = 1; seed <= 512; ++seed) {
        FirstDay roll = d;
        roll.random = seed;
        serve(&roll,MAN_RAY);
        int next = roll.wishes[MAN_RAY].food;
        seen |= MEAL(next);
        if (next != LEMONADE) continue;
        CHECK(day_step(&roll,roll.wishes[MAN_RAY].wait) && day_offer(&roll,MAN_RAY).coins == 86);
        serve(&roll,MAN_RAY);
        CHECK(!recipe_drink(roll.wishes[MAN_RAY].food) && day_valid(&roll));

        roll = d;
        roll.random = seed;
        roll.wishes[JUDY] = (Wish){APPLE_JUICE,1,1};
        serve(&roll,MAN_RAY);
        CHECK(!recipe_drink(roll.wishes[MAN_RAY].food));
    }
    CHECK(seen == (MEAL(BURGER)|MEAL(TOAST)|MEAL(LEMONADE)));
}

static void legacy_wishes(FirstDay d)
{
    const char *path = "preferences-test.town";
    // The old shared menu could give every resident a meal outside their tastes.
    for (int who = 0; who <= HARRY; ++who) {
        int food = who == HARRY ? BURGER : who == PATRICK ? APPLE_JUICE : ORANGE_JUICE;
        CHECK(!preference_weight(who,food));
        d.wishes[who] = (Wish){food,100+who,3+who};
    }
    CHECK(day_save(&d,path));
    FILE *file = fopen(path,"rb");
    char magic[4];
    CHECK(file && fread(magic,1,sizeof magic,file) == sizeof magic);
    CHECK(!fclose(file) && !memcmp(magic,"BBD7",4));
    FirstDay loaded;
    CHECK(day_load(&loaded,path) && !remove(path));
    CHECK(loaded.random == d.random);
    for (int who = 0; who <= HARRY; ++who) {
        Wish a = d.wishes[who], b = loaded.wishes[who];
        CHECK(a.food == b.food && a.wait == b.wait && a.served == b.served);
    }
    day_step(&loaded,200);
    for (int who = 0; who <= HARRY; ++who) serve(&loaded,who);
    CHECK(day_valid(&loaded));
}

int main(void)
{
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        CHECK(!preference_weight(who,FOOD_KELP));
        CHECK((preference_weight(who,KELP_SHAKE) > 0) ==
              (who == DAVE || who == SPONGEBOB || who == PATRICK));
    }
    CHECK(preference_weight(SANDY,LEMONADE) == 769230);
    CHECK(preference_weight(SQUIDWARD,LIMEADE) == 654545);
    CHECK(preference_weight(HARRY,LIMEADE) == 999999);
    CHECK(preference_weight(HARRY,CITRUS_SLURVEY) == 999999);
    CHECK(preference_weight(KRABS,CITRUS_SLURVEY) == 719999);
    CHECK(preference_weight(PATRICK,ORANGE_NUT) == 999999);
    CHECK(!preference_weight(PATRICK,LIMEADE) && !preference_weight(SANDY,ORANGE_NUT));
    CHECK(resident_unit(SQUIDWARD) == 3016);
    CHECK(!unit_accepts_food(3016,BURGER) && !unit_accepts_food(3016,JELLY_PATTY));
    CHECK(!unit_accepts_food(3052,BURGER) && !unit_accepts_food(3052,JELLY_PATTY));
    for (int who = BOT_RED; who <= BOT_BLUE; ++who) {
        CHECK(resident_unit(who) == 3053 + who - BOT_RED);
        for (int food = 0; food < FOOD_COUNT; ++food) {
            CHECK(preference_weight(who,food) == preference_weight(PLANKTON,food));
            CHECK(unit_accepts_food(resident_unit(who),food) ==
                  (food == TOAST || food == CHUM_BURGER || food == KRABBY_KLONE ||
                   food == CHUM_SHAKE || food == CHUM_FRIES));
        }
    }
    FirstDay d;
    Town town;
    day_init(&d);
    CHECK(day_town(&d,&town));
    CHECK(day_build(&d,&town,(Object){PINEAPPLE,11,22}));
    d.harvests = 63;
    d.kitchen.coins = 50000;
    d.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&d,&town,(Object){DAVE_HOME,20,21}));
    CHECK(!day_wish_step(&d,WISH_TICKS));
    CHECK(!d.wish_age[DAVE] && d.wishes[DAVE].food == BURGER);
    CHECK(day_deliver(&d,DAVE,0,NULL));
    day_step(&d,d.wishes[DAVE].wait);
    uint64_t unlocked = MEAL(BURGER)|MEAL(SALAD);
    puts("Starter (seeds 1-10000)");
    sample(&d,unlocked,3);
    paused_wishes(d);

    CHECK(day_build(&d,&town,(Object){BAKERY,20,9}));
    missed_lessons(d);
    CHECK(day_expand(&d,1));
    CHECK(day_start_clearing(&d,(Cell){26,9},0,CLAM,NULL));
    CHECK(day_build(&d,&town,(Object){MOAI,10,1}));
    CHECK(day_build(&d,&town,(Object){ROCK_HOME,15,1}));
    CHECK(day_build(&d,&town,(Object){NET_STORE,12,5}));
    d.kitchen.xp = 800;
    CHECK(day_expand(&d,2));
    CHECK(day_build(&d,&town,(Object){JUDY_HOME,24,0}));
    CHECK(day_build(&d,&town,(Object){HARRY_HOME,24,2}));
    CHECK(day_build(&d,&town,(Object){TREEDOME,18,0}));
    CHECK(day_build(&d,&town,(Object){MARKET,15,5}));
    FirstDay limited = d;
    limited.wishes[KRABS].served = 2;
    limited.learned[0] = 93;
    unlocked |= MEAL(TOAST)|MEAL(JELLIED_TOAST);
    puts("Before Jelly Patty, Juice Bar and Sea Sir Salad (seeds 1-10000)");
    sample(&limited,unlocked,HARRY+1);
    expiry(limited);
    plankton_timeout(limited);

    CHECK(day_build(&d,&town,(Object){JUICE_BAR,9,5}));
    d.jelly_toast_made = 1;
    legacy_wishes(d);
    d.wishes[KRABS].served = d.wishes[SPONGEBOB].served = 2;
    d.learned[0] = 93;
    d.croutons_made = 1;
    d.learned[1] = 31;
    // Nobody has a recipe left to share, so Toast comes up by chance again.
    for (int food = FIRST_DISH; food < FOOD_COUNT; ++food) dish_learn(&d,food);
    CHECK(dish_learned(&d,VEGGIE_PATTY) && !dish_learned(&d,WANNANANA) && !dish_learned(&d,KRABBY_KLONE));
    for (int who = 0; who <= HARRY; ++who) CHECK(day_lesson(&d,who) < 0);
    unlocked |= MEAL(JELLY_PATTY)|MEAL(APPLE_JUICE)|MEAL(ORANGE_JUICE)|MEAL(SEA_SIR_SALAD)|MEAL(VEGGIE_PATTY);
    puts("Full menu (seeds 1-10000)");
    sample(&d,unlocked,HARRY+1);
    rare_repeats(&d);
    juice_limit(&d);
    expiry(d);
    gene_preferences(d);
    man_ray_preferences(d);
    return 0;
}
