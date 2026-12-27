/* HEX-594: a large town has thousands of plants and shops, so walk.c marks everything
 * hidden behind them for a whole planning window at once. Every cell of the window, and
 * any point between the cells, must get the answer of the plain search below. */
#include "render/walk.c"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static int pick(int n)
{
    static uint32_t seed = 594;
    seed = seed*1103515245u+12345u;
    return (int)((seed>>12)%(uint32_t)n);
}

static int coverings(const Town *town, Vector2 p, int ignore)
{
    int count = 0;
    for (int i = 0; i < town->count; ++i) {
        Object o = town->objects[i];
        if (o.kind == ignore) continue;
        Footprint f = town_footprint(town,footprints,i);
        Vector2 base = project(o.x+(f.w-1)*.5f,o.y+(f.h-1)*.5f);
        if (base.y >= p.y && base.y-p.y < (o.kind == GARDEN ? 30 : 170) &&
            fabsf(base.x-p.x) < catalog[o.kind].width*.5f+20) ++count;
    }
    return count;
}

int main(void)
{
    static Town town;
    // A lamp outside both far edges can still hide the last cell: its base
    // is 5 + 5 projected rows (160 pixels) in front of that cell.
    bool hidden[TOWN_SIZE*TOWN_SIZE];
    town.count = 1;
    town.objects[0] = (Object){STREET_LIGHT,4,4};
    find_hidden(&town,(Cell){-TOWN_SIZE,-TOWN_SIZE},-1,hidden);
    CHECK(hidden[TOWN_SIZE*TOWN_SIZE-1]);
    find_hidden(&town,(Cell){-TOWN_SIZE,-TOWN_SIZE},STREET_LIGHT,hidden);
    CHECK(!hidden[TOWN_SIZE*TOWN_SIZE-1]);

    static const int centers[] = {0,0,-40,63,-1000,5000,-70000};
    enum { CENTERS = sizeof centers/sizeof *centers, ROUNDS = 2*KIND_COUNT+300 };
    int behind = 0, open = 0, multiple = 0;
    for (int round = 0; round < ROUNDS; ++round) {
        // First a few of each kind on its own, in every direction, then mixed towns.
        int spread = 8+pick(80), cx = centers[pick(CENTERS)], cy = centers[pick(CENTERS)];
        memset(&town,0,sizeof town);
        town.count = round < 2*KIND_COUNT ? 4 : 1+pick(round%10 ? 60 : 900);
        for (int i = 0; i < town.count; ++i) {
            int kind = round < 2*KIND_COUNT ? round/2 : pick(KIND_COUNT);
            while (footprints[kind].w <= 0 || footprints[kind].h <= 0) kind = pick(KIND_COUNT);
            town.objects[i] = (Object){kind,cx+pick(spread)-spread/2,cy+pick(spread)-spread/2};
            town.flipped[i] = pick(4);
        }
        if (round%7 == 0) {
            int i = pick(town.count);
            town.objects[i].kind = BOATING_SCHOOL;
            town.expanded_index_plus1 = i+1;
            town.expanded_size = (Footprint){CAMPUS_SIZE,CAMPUS_SIZE};
        }
        Cell origin = {cx-pick(TOWN_SIZE+20)+5,cy-pick(TOWN_SIZE+20)+5};
        int ignore = pick(3) ? -1 : (int)town.objects[pick(town.count)].kind;
        memset(hidden,1,sizeof hidden); // Leftovers of an earlier search.
        find_hidden(&town,origin,ignore,hidden);
        for (int i = 0; i < TOWN_SIZE*TOWN_SIZE; ++i) {
            Cell c = {origin.x+i%TOWN_SIZE,origin.y+i/TOWN_SIZE};
            Vector2 point = project(c.x,c.y);
            int expected = coverings(&town,point,ignore);
            CHECK(hidden[i] == (expected != 0));
            if (ignore == -1) {
                CHECK(walk_cover(&town,point) == expected);
                multiple += expected > 1;
            }
            behind += expected != 0;
            open += !expected;
            Vector2 p = project(c.x+pick(100)/100.f-.5f,c.y+pick(100)/100.f-.5f);
            CHECK(obscured(&town,p,ignore) == (coverings(&town,p,ignore) != 0));
        }
    }
    CHECK(behind > 10000 && open > 10000 && multiple > 1000);
    return EXIT_SUCCESS;
}
