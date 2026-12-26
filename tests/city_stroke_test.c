#include "core/city_internal.h"
#include "core/city_stroke.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#define make_dir(p) _mkdir(p)
#define remove_dir(p) _rmdir(p)
#else
#include <sys/stat.h>
#include <unistd.h>
#define make_dir(p) mkdir(p,0700)
#define remove_dir(p) rmdir(p)
#endif

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static char path[96], tmp[100];

static CityId bench(City *c, int x)
{
    return city_add(c,(CityRecord){.type=CITY_BUILDING,
        .building={.object={BENCH,x,13},.placement=CITY_PLACED}});
}

static void check_row(const City *city, bool painted)
{
    CHECK(!city_paved(city,(Cell){-27,13}));
    for (int x = -26; x < 0; ++x)
        CHECK(city_paved(city,(Cell){x,13}) == (painted || x == -18));
}

static void clearing(City *city, CityStroke *undo)
{
    Cell roots[3*CITY_CELLS];
    bool under_road = city_cleared(city,(Cell){-26,13},0);
    size_t count = 0;
    for (int y = 9; y <= 17; ++y)
        for (int x = -27; x < 0; ++x)
            if (city_obstacle(city,(Cell){x,y})) roots[count++] = (Cell){x,y};
    CHECK(count > 3 && city_clear(city,roots[0],1));
    CityStroke road = {.city=city};
    CHECK(city_stroke_line(&road,roots[0],roots[0]) && !road.count);
    CHECK(city_stroke_finish(&road,NULL,undo) && undo->count == 25);
    for (int pass = 0; pass < 3; ++pass) {
        CityStroke clear = {.city=city,.clearing=true};
        for (int y = 9; y <= 17; ++y) {
            Cell a = {-30,y}, b = {14,y};
            CHECK(city_stroke_line(&clear,a,b) && city_stroke_line(&clear,b,a));
        }
        CHECK(clear.count == count);
        for (size_t i = 0; i < count; ++i) CHECK(!city_obstacle(city,roots[i]));
        if (pass == 0) city_stroke_cancel(&clear);
        else if (pass == 1) {
            CHECK(!make_dir(tmp) && !city_stroke_finish(&clear,path,undo) && !remove_dir(tmp));
        } else CHECK(city_stroke_finish(&clear,path,undo));
        for (size_t i = 0; i < count; ++i) CHECK(city_obstacle(city,roots[i]) == (pass < 2));
        CHECK(city_cleared(city,roots[0],1) && undo->count == 25);
        CHECK(city_cleared(city,(Cell){-26,13},0) == under_road && !city_cleared(city,(Cell){4,10},0));
        check_row(city,true);
    }
    // A road undo must leave even later clearings intact.
    CHECK(city_stroke_undo(undo,path) && !city_stroke_undo(undo,path));
    check_row(city,false);
    City *loaded = NULL;
    CHECK(city_load(&loaded,path,0));
    check_row(loaded,false);
    for (size_t i = 0; i < count; ++i) CHECK(city_cleared(loaded,roots[i],0));
    city_free(loaded);
}

static void roads(City *c)
{
    for (int x = -27; x < 0; ++x) {
        Cell at = {x,13};
        if (city_obstacle(c,at)) CHECK(city_clear(c,at,0));
    }
    CHECK(bench(c,-27) && city_pave(c,(Cell){-18,13},true));
    CHECK(city_save(c,path));
    CityStroke undo = {0}, s = {.city=c};
    Cell a = {-29,13}, b = {-1,13};
    // Start outside, cross an occupied lot, hit bare sand first and then
    // cross an existing road. Only the newly paved tiles belong to undo.
    CHECK(city_stroke_line(&s,a,b) && city_stroke_line(&s,b,a) && s.count == 25);
    check_row(c,true);
    City *other = NULL;
    CHECK(city_load(&other,path,0));
    check_row(other,false);
    CHECK(city_stroke_finish(&s,path,&undo));
    CHECK(city_load(&other,path,0));
    check_row(other,true);
    CHECK(!make_dir(tmp) && !city_stroke_undo(&undo,path));
    check_row(c,true);
    s = (CityStroke){.city=c};
    CHECK(city_stroke_line(&s,a,b) && s.count == 26 && !s.paved);
    CHECK(!city_stroke_finish(&s,path,&undo) && !remove_dir(tmp));
    check_row(c,true);
    clearing(c,&undo);
    check_row(other,true);
    city_free(other);

    // One click, then erase both islands in one pass across bare sand.
    s = (CityStroke){.city=c};
    CHECK(city_stroke_line(&s,b,b) && s.count == 1 && city_stroke_finish(&s,path,&undo));
    s = (CityStroke){.city=c};
    CHECK(city_stroke_line(&s,b,a) && city_stroke_line(&s,a,b) && s.count == 2 && !s.paved);
    CHECK(city_stroke_finish(&s,path,&undo));
    CityId blocker = bench(c,-18);
    CHECK(blocker && !city_stroke_undo(&undo,path) && !city_paved(c,b));
    CHECK(city_remove(c,blocker) && city_stroke_undo(&undo,path));
    CHECK(city_paved(c,b) && city_paved(c,(Cell){-18,13}));
    city_stroke_forget(&undo);
}

static void diagonals(City *city)
{
    Cell start = {-24,10};
    for (int x = -25; x < -3; ++x) {
        Cell end = {x,16};
        CityStroke s = {.city=city};
        CHECK(city_stroke_line(&s,start,end));
        CHECK(s.count == (size_t)(abs(x-start.x)+7));
        for (size_t i = 1; i < s.count; ++i) {
            Cell a = s.cells[i-1], b = s.cells[i];
            CHECK(abs(a.x-b.x)+abs(a.y-b.y) == 1);
        }
        size_t count = s.count;
        CHECK(city_stroke_line(&s,end,start) && s.count == count);
        city_stroke_cancel(&s);
        CHECK(!city_paved(city,start) && !city_paved(city,end));
    }
}

int main(void)
{
    char folder[64];
    int i;
    for (i = 0; i < 1000; ++i) {
        snprintf(folder,sizeof folder,"city-stroke-%d",i);
        if (!make_dir(folder)) break;
    }
    CHECK(i < 1000);
    snprintf(path,sizeof path,"%s/test.preview2",folder);
    snprintf(tmp,sizeof tmp,"%s.tmp",path);
    FirstDay day;
    day_init(&day);
    City *city = city_import(&day,UINT64_C(0xb9c00722));
    CHECK(city);
    unsigned char before[sizeof day];
    memcpy(before,city_story(city),sizeof before);
    for (int x = 0; x >= -3; --x) CHECK(city_extend(city,(Cell){x,1}));
    roads(city);
    CHECK(city_pave(city,(Cell){-18,13},false));
    diagonals(city);
    CityStroke s = {.city=city};
    CHECK(city_stroke_line(&s,(Cell){9,13},(Cell){26,13}) && !s.count);
    city_stroke_cancel(&s);
    CHECK(!memcmp(city_story(city),before,sizeof before));
    city_free(city);
    char lock[sizeof path + 4];
    snprintf(lock,sizeof lock,"%s.lck",path);
    CHECK(!remove(path) && !remove(lock) && !remove_dir(folder));
    puts("City strokes: connected painting, erase, generated roots, undo and failed writes");
    return 0;
}
