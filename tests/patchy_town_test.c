/* HEX-280: the table of Patchy's town that the game ships. The visit and the
 * drawing rely on everything in here, whichever table is in place. */
#include "core/patchy.h"
#include "core/patchy_map.h"
#include "render/rides.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static const PatchyTown *const town = &patchy_town;

static char ground(int x, int y)
{
    return x >= 0 && y >= 0 && x < town->width && y < town->height ? town->ground[y][x] : ' ';
}

static void grounds(void)
{
    CHECK(town->width > 5 && town->width <= PATCHY_SIDE && town->height > 5 && town->height <= PATCHY_SIDE);
    for (int y = 0; y < town->height; ++y)
        CHECK((int)strlen(town->ground[y]) == town->width && (int)strspn(town->ground[y]," .#=~") == town->width);
}

// Whether p stands behind q, so that p has to be drawn first.
static bool behind(const PatchyThing *p, const PatchyThing *q)
{
    return (p->x+p->w <= q->x && p->y < q->y+q->h) || (p->y+p->h <= q->y && p->x < q->x+q->w);
}

static void things(void)
{
    CHECK(town->thing_count > 0 && town->thing_count <= PATCHY_THINGS);
    for (int i = 0; i < town->thing_count; ++i) {
        const PatchyThing *t = &town->things[i];
        CHECK(t->name && *t->name && t->w > 0 && t->h > 0);
        CHECK(!strchr(t->name,'~'));
        if (t->kind == PATCHY_PICTURE) CHECK(t->picture >= 0 && t->picture < town->picture_count);
        else if (t->kind == PATCHY_RIDE) {
            CHECK(t->picture >= 0 && t->picture < RIDE_KINDS);
            const Footprint lot = ride_lot((RideKind)t->picture,t->flipped);
            CHECK(t->w == lot.w && t->h == lot.h);
        } else CHECK(t->kind >= 0 && t->kind < KIND_COUNT);
        for (int y = t->y; y < t->y+t->h; ++y)
            for (int x = t->x; x < t->x+t->w; ++x) CHECK(ground(x,y) != ' ' && ground(x,y) != '~');
        for (int k = 0; k < i; ++k) CHECK(!behind(t,&town->things[k]));
    }
    CHECK(town->picture_count >= 0 && town->picture_count <= PATCHY_PICTURES);
    for (int i = 0; i < town->picture_count; ++i) {
        const PatchyPicture *p = &town->pictures[i];
        CHECK(p->x >= 0 && p->y >= 0 && p->w > 0 && p->h > 0 && p->width > 0);
        CHECK(p->anchor > 0 && p->anchor <= 1 && p->shadow >= 0 && fabsf(p->foot) <= .5f);
    }
}

static void walkers(void)
{
    CHECK(town->walker_count >= 0 && town->walker_count <= PATCHY_WALKERS);
    for (int i = 0; i < town->walker_count; ++i) {
        const PatchyWalker *w = &town->walkers[i];
        CHECK(w->who >= 0 && w->who < RESIDENT_COUNT && patchy_street(town,w->start));
        for (int k = 0; k < i; ++k) CHECK(town->walkers[k].who != w->who);
        Cell route[PATCHY_ROUTE];
        int moves = 0;
        patchy_route(town,i,route);
        for (int n = 1; n < PATCHY_ROUTE; ++n) {
            const int step = abs(route[n].x-route[n-1].x)+abs(route[n].y-route[n-1].y);
            CHECK(step < 2 && patchy_street(town,route[n]));
            moves += step;
        }
        CHECK(moves > 0);
    }
}

static void chests(void)
{
    CHECK(town->chest_count >= 3*PATCHY_CHESTS);
    for (int i = 0; i < town->chest_count; ++i) {
        const Cell c = town->chests[i];
        CHECK(ground(c.x,c.y) != ' ' && ground(c.x,c.y) != '~' && patchy_thing_at(town,c) < 0);
        for (int k = 0; k < i; ++k) CHECK(memcmp(&c,&town->chests[k],sizeof c));
    }
}

static void lines(const PatchyLine *line, int count)
{
    CHECK(line && count > 0);
    for (int i = 0; i < count; ++i) {
        CHECK(line[i].text && *line[i].text && (unsigned)line[i].face < PATCHY_FACES);
        const char *name = line[i].face == PATCHY_EXCITED ? "Patchy the Pirate" : "Potty the Parrot";
        CHECK(line[i].speaker && !strcmp(line[i].speaker,name));
    }
}

int main(void)
{
    grounds();
    things();
    walkers();
    chests();
    CHECK(town->title && !strcmp(town->title,"Patchy's Bikini Bottom!"));
    CHECK(town->loading && !strcmp(town->loading,"LOADING"));
    CHECK(town->enter && !strcmp(town->enter,"PATCHY'S BIKINI BOTTOM"));
    CHECK(town->leave && !strcmp(town->leave,"YOUR BIKINI BOTTOM"));
    CHECK(town->invitation_count == 6 && town->arrival_count == 7 && town->homecoming_count == 1);
    lines(town->invitation,town->invitation_count);
    lines(town->arrival,town->arrival_count);
    lines(town->homecoming,town->homecoming_count);
    CHECK(town->invitation[1].face == POTTY_EXCITED && town->arrival[5].face == POTTY_BORED);
    CHECK(strstr(town->arrival[6].text,"click the Home button"));
    CHECK(strstr(town->homecoming[0].text,"every day"));
    printf("Patchy's town passed: %d by %d cells, %d things, %d pictures, %d walkers, %d places for chests.\n",
           town->width,town->height,town->thing_count,town->picture_count,town->walker_count,town->chest_count);
    return 0;
}
