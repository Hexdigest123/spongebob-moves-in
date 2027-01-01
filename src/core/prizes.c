#include "core/prizes.h"
#include "core/snow.h"

int prize_from_code(int code)
{
    if (code <= 0) return 0;
    int found = 0;
    for (int kind = 1; kind < KIND_COUNT; ++kind) {
        if (prize_kinds[kind] != code) continue;
        if (found) return 0;
        found = kind;
    }
    return found;
}

int prize_code(int kind)
{
    if (kind <= 0 || kind >= KIND_COUNT) return 0;
    int code = prize_kinds[kind];
    // Two rows sharing a code would make both prizes impossible to restore.
    return prize_from_code(code) == kind ? code : 0;
}

bool prize_kind(int kind) { return prize_code(kind) != 0; }

int prize_count(const FirstDay *day, int kind)
{
    int count = 0;
    for (int i = 0; i < PRIZE_LIMIT && day->prizes[i].kind; ++i)
        count += kind == -1 || day->prizes[i].kind == kind;
    return count;
}

int prizes_placed(const FirstDay *day)
{
    int count = 0;
    for (int i = 0; i < PRIZE_LIMIT; ++i) count += day->prizes[i].placed;
    return count;
}

int prizes_stored(const FirstDay *day, int kind)
{
    int count = 0;
    for (int i = 0; i < PRIZE_LIMIT && day->prizes[i].kind; ++i)
        count += !day->prizes[i].placed && (kind == -1 || day->prizes[i].kind == kind);
    return count;
}

bool prize_win(FirstDay *day, int kind)
{
    // A kind missing from the table is a mistake in the code, and a town with it couldn't be saved.
    int slot = prize_count(day,-1);
    if (!prize_kind(kind) || slot == PRIZE_LIMIT) return false;
    day->prizes[slot] = (Prize){.kind=kind};
    return true;
}

bool prizes_valid(const FirstDay *day)
{
    int count = prize_count(day,-1);
    for (int i = 0; i < PRIZE_LIMIT; ++i) {
        Prize p = day->prizes[i];
        if (i >= count) {
            if (p.kind || p.x || p.y || p.facing || p.placed) return false;
            continue;
        }
        if (!prize_kind(p.kind) || (unsigned)p.facing > 3 || (p.facing && !catalog_flippable(p.kind)) ||
            (p.facing > 1 && !catalog_rotatable(p.kind)) || (unsigned)p.placed > 1 ||
            (!p.placed && (p.x || p.y))) return false;
    }
    return true;
}

int prize_cards(const FirstDay *day, int slots[PRIZE_LIMIT])
{
    bool seen[MAX_KINDS] = {0};
    int cards = 0;
    for (int i = 0; i < PRIZE_LIMIT && day->prizes[i].kind; ++i) {
        int kind = day->prizes[i].kind, next = i;
        if (seen[kind]) continue;
        seen[kind] = true;
        while (next < PRIZE_LIMIT && (day->prizes[next].kind != kind || day->prizes[next].placed)) ++next;
        if (next < PRIZE_LIMIT) slots[cards++] = next;
    }
    return cards;
}

// Placed prizes stand in winning order between the trees and the lights.
static int first_index(const FirstDay *day, const Town *town)
{
    return town->count-day_lights(day)-prizes_placed(day);
}

int prize_index(const FirstDay *day, const Town *town, int slot)
{
    if (slot < 0 || slot >= PRIZE_LIMIT || !day->prizes[slot].placed) return -1;
    int index = first_index(day,town);
    for (int i = 0; i < slot; ++i) index += day->prizes[i].placed;
    if (index < 0 || index >= town->count) return -1;
    Prize p = day->prizes[slot];
    Object o = town->objects[index];
    return o.kind == p.kind && o.x == p.x && o.y == p.y ? index : -1;
}

int prize_slot(const FirstDay *day, const Town *town, int index)
{
    if (index < 0 || index >= town->count) return -1;
    int left = index-first_index(day,town);
    if (left < 0) return -1;
    for (int i = 0; i < PRIZE_LIMIT && day->prizes[i].kind; ++i)
        if (day->prizes[i].placed && !left--) return prize_index(day,town,i) == index ? i : -1;
    return -1;
}

bool prize_place(FirstDay *day, Town *town, int slot, Object object, int facing)
{
    if (slot < 0 || slot >= PRIZE_LIMIT || !object.kind || day->prizes[slot].kind != object.kind ||
        day->prizes[slot].placed || day_check_facing(day,town,object,-1,facing) != PLACE_OK) return false;
    FirstDay next = *day;
    next.prizes[slot] = (Prize){object.kind,object.x,object.y,facing,1};
    snow_check_place(&next);
    if (!day_town(&next,town)) return false;
    *day = next;
    return true;
}

bool prize_store(FirstDay *day, Town *town, int slot)
{
    if (prize_index(day,town,slot) < 0) return false;
    FirstDay next = *day;
    next.prizes[slot] = (Prize){.kind=day->prizes[slot].kind,.facing=day->prizes[slot].facing};
    if (!day_town(&next,town)) return false;
    *day = next;
    return true;
}
