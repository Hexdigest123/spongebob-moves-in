#include "core/patchy_map.h"
#include "core/patchy.h"
#include "core/scenery.h"

int patchy_thing_at(const PatchyTown *town, Cell c)
{
    for (int i = town->thing_count-1; i >= 0; --i) {
        const PatchyThing *t = &town->things[i];
        if (c.x >= t->x && c.y >= t->y && c.x < t->x+t->w && c.y < t->y+t->h) return i;
    }
    return -1;
}

bool patchy_street(const PatchyTown *town, Cell c)
{
    return c.x >= 0 && c.y >= 0 && c.x < town->width && c.y < town->height &&
           town->ground[c.y][c.x] == '#' && patchy_thing_at(town,c) < 0;
}

Cell patchy_chest_cell(const PatchyTown *town, int today, int chest)
{
    // Each chest has its own share of the places, so two never lie on the same one.
    int first = town->chest_count*chest/PATCHY_CHESTS, end = town->chest_count*(chest+1)/PATCHY_CHESTS;
    return town->chests[first+(int)(cell_hash(today,chest)%(unsigned)(end-first))];
}

void patchy_route(const PatchyTown *town, int walker, Cell route[PATCHY_ROUTE])
{
    static const Cell side[] = {{1,0},{0,1},{-1,0},{0,-1}};
    int heading = walker%4;
    route[0] = town->walkers[walker].start;
    for (int n = 1; n < PATCHY_ROUTE; ++n) {
        // Mostly straight on, sometimes around a corner, back only from a dead end.
        int turn = (int)(cell_hash(walker,n)%5);
        const int tries[] = {turn == 0 ? 1 : turn == 1 ? 3 : 0, 0, 1, 3, 2};
        route[n] = route[n-1];
        for (int i = 0; i < 5; ++i) {
            Cell step = side[(heading+tries[i])%4], to = {route[n-1].x+step.x,route[n-1].y+step.y};
            if (!patchy_street(town,to)) continue;
            heading = (heading+tries[i])%4;
            route[n] = to;
            break;
        }
    }
}

PatchySpot patchy_on_route(const Cell route[PATCHY_ROUTE], int cell_ticks, unsigned long long ticks)
{
    enum { LAST = PATCHY_ROUTE-1, LEGS = 2*LAST };
    unsigned pace = (unsigned)cell_ticks;
    int leg = (int)(ticks/pace%LEGS);
    float part = (float)(ticks%pace)/(float)pace;
    Cell a = route[leg < LAST ? leg : LEGS-leg], b = route[leg < LAST ? leg+1 : LEGS-leg-1];
    int dx = b.x-a.x, dy = b.y-a.y;
    return (PatchySpot){(float)a.x+part*(float)dx,(float)a.y+part*(float)dy,dx < dy,dx+dy < 0};
}
