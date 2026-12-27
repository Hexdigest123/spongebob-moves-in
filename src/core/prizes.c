#include "core/prizes.h"

int prize_count(const FirstDay *day, int kind)
{
    int count = 0;
    for (int i = 0; i < PRIZE_LIMIT && day->prizes[i].kind; ++i)
        count += kind == -1 || day->prizes[i].kind == kind;
    return count;
}

bool prize_win(FirstDay *day, int kind)
{
    int slot = prize_count(day,-1);
    if (kind <= 0 || kind >= KIND_COUNT || slot == PRIZE_LIMIT) return false;
    day->prizes[slot] = (Prize){.kind=kind};
    return true;
}

bool prizes_valid(const FirstDay *day)
{
    int count = prize_count(day,-1);
    for (int i = 0; i < PRIZE_LIMIT; ++i) {
        Prize p = day->prizes[i];
        if ((unsigned)p.kind >= KIND_COUNT || (i >= count && p.kind) || p.x || p.y || p.facing || p.placed)
            return false;
    }
    return true;
}
