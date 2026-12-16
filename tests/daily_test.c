#include "core/daily.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

static void check_dates(void)
{
    const int invalid[] = {INT_MIN, 0, 19691231, 20250001, 20250100, 20250229,
                           20250431, 20251301, 21000229, 100000101, INT_MAX};
    for (size_t i = 0; i < sizeof invalid / sizeof invalid[0]; ++i) {
        CHECK(!daily_date(invalid[i]));
        CHECK(!daily_next_date(invalid[i]));
    }
    CHECK(daily_next_date(19700101) == 19700102);
    CHECK(daily_next_date(20000228) == 20000229);
    CHECK(daily_next_date(20240229) == 20240301);
    CHECK(daily_next_date(21000228) == 21000301);
    CHECK(daily_next_date(20260430) == 20260501);
    CHECK(daily_next_date(20261231) == 20270101);
    CHECK(daily_next_date(99991230) == 99991231);
    CHECK(daily_date(99991231) && !daily_next_date(99991231));
}

static void rejected(FirstDay *day, int date)
{
    FirstDay before;
    memcpy(&before, day, sizeof before);
    Payout paid = {11,22,33};
    CHECK(!day_daily_claim(day, date, &paid));
    CHECK(!memcmp(&before, day, sizeof before));
    CHECK(paid.coins == 11 && paid.xp == 22 && paid.jelly == 33);
}

static void check_invalid(void)
{
    FirstDay day = {0};
    CHECK(daily_valid(&day));
    CHECK(!daily_step(&day, 20260229) && !daily_available(&day, 20260229));
    rejected(&day, 20260229);
    const DailyBonus invalid[] = {
        {0,1,0}, {0,0,1}, {20260229,1,1}, {20260101,0,1}, {20260101,8,1},
        {20260101,1,0}, {20260101,1,2}, {20260101,1,36}
    };
    for (size_t i = 0; i < sizeof invalid / sizeof invalid[0]; ++i) {
        day.daily = invalid[i];
        CHECK(!daily_valid(&day) && !daily_step(&day, 20260301));
        CHECK(!daily_available(&day, 20260301));
        rejected(&day, 20260301);
    }
    CHECK(!daily_valid(NULL) && !daily_available(NULL, 20260301));
    CHECK(!day_daily_claim(NULL, 20260301, NULL));
}

static void check_card(void)
{
    FirstDay day = {.saved_at = 123456, .saved_fast = true, .random = 42,
                    .tree_seed = 19, .fishing_seed = 8, .rent = 100};
    const int dates[] = {20240226,20240227,20240228,20240229,20240301,20240302,20240303,20240304};
    const int coins[] = {30,36,42,0,48,54,60,30};
    int total = 0;
    for (int i = 0; i < 8; ++i) {
        int today = dates[i], step = i % 7 + 1;
        CHECK(daily_available(&day, today) && daily_step(&day, today) == step);
        Payout paid;
        CHECK(day_daily_claim(&day, today, &paid));
        CHECK(paid.coins == coins[i] && !paid.xp && paid.jelly == (step == 4));
        total += coins[i];
        CHECK(day.kitchen.coins == total && day.jelly == (i >= 3) && !day.kitchen.xp);
        CHECK(day.daily.date == today && day.daily.step == step && day.daily.level == 1);
        CHECK(!daily_available(&day, today) && daily_step(&day, today) == step);
        rejected(&day, today);
        CHECK(!daily_available(&day, 19700101) && daily_step(&day, 19700101) == step);
        rejected(&day, 19700101);
    }
    CHECK(day.saved_at == 123456 && day.saved_fast && day.rent == 100);
    CHECK(day.random == 42 && day.tree_seed == 19 && day.fishing_seed == 8);
    CHECK(day_daily_claim(&day, 20240305, NULL));
    CHECK(daily_step(&day, 20240307) == 1);
    CHECK(day_daily_claim(&day, 20240307, NULL));
    CHECK(day.kitchen.coins == total + 36 + 30 && day.jelly == 1);
}

static void check_levels(void)
{
    const Payout invalid[] = {daily_reward(0,4), daily_reward(36,4),
                              daily_reward(1,0), daily_reward(35,8)};
    for (size_t i = 0; i < sizeof invalid / sizeof invalid[0]; ++i)
        CHECK(!invalid[i].coins && !invalid[i].xp && !invalid[i].jelly);
    for (int level = 1; level <= 35; ++level) {
        Payout jelly = daily_reward(level, 4);
        CHECK(jelly.jelly == 1 && !jelly.coins && !jelly.xp);
    }
    CHECK(daily_reward(10,5).coins == 581);
    CHECK(daily_reward(20,7).coins == 1085);
    CHECK(daily_reward(30,7).coins == 1245);
    CHECK(daily_reward(35,7).coins == 1250);

    FirstDay day = {.kitchen.xp = 154};
    CHECK(day_daily_claim(&day, 20261231, NULL));
    CHECK(day.daily.level == 1 && day.kitchen.xp == 154);
    day.kitchen.xp = 155;
    CHECK(daily_valid(&day) && day.daily.level == 1);
    Payout paid;
    CHECK(day_daily_claim(&day, 20270101, &paid));
    CHECK(day.daily.level == 2 && paid.coins == 91 && day.kitchen.xp == 155);
    day.kitchen.xp = INT_MAX;
    CHECK(day_daily_claim(&day, 99991231, &paid));
    CHECK(day.daily.level == 35 && paid.coins == 645 && day.kitchen.xp == INT_MAX);
    rejected(&day, 99991231);
}

static void check_overflow(void)
{
    FirstDay day = {.kitchen.coins = INT_MAX - 29};
    CHECK(daily_available(&day, 19700101));
    rejected(&day, 19700101);
    --day.kitchen.coins;
    CHECK(day_daily_claim(&day, 19700101, NULL) && day.kitchen.coins == INT_MAX);
    day.daily = (DailyBonus){19700103,3,1};
    day.jelly = INT_MAX;
    CHECK(daily_available(&day, 19700104));
    rejected(&day, 19700104);
    --day.jelly;
    CHECK(day_daily_claim(&day, 19700104, NULL));
    CHECK(day.jelly == INT_MAX && day.kitchen.coins == INT_MAX && day.daily.step == 4);
}

int main(void)
{
    check_dates();
    check_invalid();
    check_card();
    check_levels();
    check_overflow();
    return 0;
}
