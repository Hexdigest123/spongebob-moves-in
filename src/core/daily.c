#include "core/daily.h"
#include "core/level.h"

// Leveling.csv: Daily Bonus Min Gold, Gold Increment and Max Gold by level.
static const struct { int min, increment, max; } gold[] = {
    {30,6,60},      {75,16,155},    {120,25,245},   {160,34,330},   {200,42,410},
    {240,50,490},   {275,57,560},   {305,62,615},   {335,67,670},   {365,72,725},
    {390,76,770},   {415,80,815},   {435,84,855},   {455,87,890},   {475,90,925},
    {495,93,960},   {515,96,995},   {530,100,1030}, {545,103,1060}, {560,105,1085},
    {575,107,1110}, {585,109,1130}, {595,111,1150}, {605,113,1170}, {615,115,1190},
    {625,116,1205}, {630,118,1220}, {635,119,1230}, {640,120,1240}, {645,120,1245},
    {645,121,1250}, {645,121,1250}, {645,121,1250}, {645,121,1250}, {645,121,1250}
};
enum { DAILY_LEVELS = sizeof gold / sizeof gold[0] };

static int month_days(int year, int month)
{
    static const int days[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    if (month < 1 || month > 12) return 0;
    bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    return days[month - 1] + (month == 2 && leap);
}

bool daily_date(int date)
{
    return date >= 19700101 && date <= 99991231 && date % 100 >= 1 &&
           date % 100 <= month_days(date / 10000, date / 100 % 100);
}

int daily_next_date(int date)
{
    if (!daily_date(date) || date == 99991231) return 0;
    int year = date / 10000, month = date / 100 % 100;
    if (date % 100 < month_days(year, month)) return date + 1;
    if (month == 12) return (year + 1) * 10000 + 101;
    return year * 10000 + (month + 1) * 100 + 1;
}

bool daily_valid(const FirstDay *day)
{
    if (!day || day->kitchen.xp < 0) return false;
    DailyBonus last = day->daily;
    if (!last.date) return !last.step && !last.level;
    return daily_date(last.date) && last.step >= 1 && last.step <= 7 &&
           last.level >= 1 && last.level <= DAILY_LEVELS &&
           last.level <= town_level(day->kitchen.xp).number;
}

Payout daily_reward(int level, int step)
{
    if (level < 1 || level > DAILY_LEVELS || step < 1 || step > 7) return (Payout){0};
    if (step == 4) return (Payout){.jelly = 1};
    int increments = step < 4 ? step - 1 : step - 2;
    int i = level - 1;
    int coins = gold[i].min + increments * gold[i].increment;
    return (Payout){.coins = coins < gold[i].max ? coins : gold[i].max};
}

int daily_step(const FirstDay *day, int today)
{
    if (!daily_date(today) || !daily_valid(day)) return 0;
    DailyBonus last = day->daily;
    if (today <= last.date) return last.step;
    if (last.step == 7 || today != daily_next_date(last.date)) return 1;
    return last.step + 1;
}

bool daily_available(const FirstDay *day, int today)
{
    return daily_date(today) && daily_valid(day) && today > day->daily.date;
}

bool day_daily_claim(FirstDay *day, int today, Payout *paid)
{
    int step = daily_step(day, today);
    if (!step || today <= day->daily.date) return false;
    int level = town_level(day->kitchen.xp).number;
    Payout reward = daily_reward(level, step);
    if (!day_credit(day, reward)) return false;
    day->daily = (DailyBonus){today, step, level};
    if (paid) *paid = reward;
    return true;
}
