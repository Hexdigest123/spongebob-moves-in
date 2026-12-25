#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include "core/city.h"
#include "core/day_codec.h"
#include "core/level.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#include <wchar.h>
#define make_dir(p) _mkdir(p)
#define chdir _chdir
#define rmdir _rmdir
#define getpid GetCurrentProcessId
#else
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#define make_dir(p) mkdir(p,0700)
#endif

#define SLOT "race.town1"
#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d (case %d): %s\n",__FILE__,__LINE__,scenario,#expr); exit(EXIT_FAILURE); \
} } while (0)

enum { CREATION, PLAIN, FIRST_TREE, FIRST_LAND, EXPANDED, CASE_COUNT };
enum { READY, GO, RETRY, GATES, WON = 10, LOST, TIMEOUT_SECONDS = 15 };
static int scenario;
static char folder[64];

// Each pipe byte or semaphore count releases one waiter. Both children
// finish loading and editing before the parent releases either writer.
#ifdef _WIN32
static HANDLE gates[GATES], children[2];
#else
static int gates[GATES][2];
static pid_t children[2];
static void interrupt_wait(int sig) { (void)sig; }
#endif

static void release(int gate, int count)
{
#ifdef _WIN32
    CHECK(ReleaseSemaphore(gates[gate],count,NULL));
#else
    CHECK(write(gates[gate][1],"++",count) == count);
#endif
}

static void await(int gate)
{
#ifdef _WIN32
    CHECK(WaitForSingleObject(gates[gate],TIMEOUT_SECONDS*1000) == WAIT_OBJECT_0);
#else
    char token;
    alarm(TIMEOUT_SECONDS);
    CHECK(read(gates[gate][0],&token,1) == 1);
    alarm(0);
#endif
}

static City *load(FirstDay *day)
{
    City *city = NULL;
    CHECK(city_slot_load(&city,SLOT,11) && city_attach(city,day));
    return city;
}

static void buy(City *city, int x, int y)
{
    CityQuote quote;
    CHECK(city_quote(city,(Cell){x,y},&quote) && city_purchase(city,quote));
}

static void setup(void)
{
    if (scenario == CREATION) return;
    FirstDay day;
    day_init(&day);
    day.kitchen.coins = 100000;
    if (scenario == FIRST_TREE) {
        Town town;
        day.sectors = 0xffff;
        CHECK(day_town(&day,&town) && day_build(&day,&town,(Object){PINEAPPLE,11,22}));
        day.harvests = 63;
        day.kitchen.xp = passport_xp(35);
        day.kitchen.stock[BURGER] = 1;
        CHECK(day_build(&day,&town,(Object){DAVE_HOME,24,13}) && day_deliver(&day,DAVE,0,NULL));
        CHECK(day_build(&day,&town,(Object){BAKERY,20,9}) && day_clear(&day,(Cell){26,9},0));
        CHECK(day_build(&day,&town,(Object){ROCK_HOME,15,1}));
        CHECK(day_build(&day,&town,(Object){MOAI,10,1}));
        CHECK(day_build(&day,&town,(Object){NET_STORE,12,5}));
        CHECK(day_build(&day,&town,(Object){MARKET,15,5}));
    }
    CHECK(day_save_slot(&day,SLOT,true));
    if (scenario == EXPANDED) {
        City *city = load(&day);
        buy(city,0,1);
        buy(city,-1,1);
        CHECK(city_slot_update(city,SLOT));
        city_free(city);
    }
}

static int contender(int id)
{
    FirstDay day;
    City *city = NULL;
    if (scenario == CREATION) {
        CHECK(day_read_file(&day,SLOT) == STORY_ABSENT);
        day_init(&day);
        snprintf(day.name,sizeof day.name,"Town %d",id);
    } else {
        city = load(&day);
        CHECK(!day_trees(&day,-1));
        if (scenario == FIRST_TREE) {
            // Same species, different sites: tree identity alone can't detect this stale write.
            Town town;
            CHECK(day_town(&day,&town) && day_build(&day,&town,(Object){ORANGE_TREE,9+id,0}));
            CHECK(city_sync_story(city,&town));
        }
        if (scenario == FIRST_LAND) buy(city,0,1+id);
        if (scenario == EXPANDED) buy(city,-1,2*id);
    }
    day.saved_at = 100+id;
    day.kitchen.stock[TOMATO] = 10+id;
    release(READY,1);
    await(GO);
    bool saved = city ? city_slot_update(city,SLOT) : day_save_slot(&day,SLOT,true);
    release(READY,1);
    if (saved) {
        if (city) CHECK(!city_slot_conflict(city) && !city_slot_busy(city));
    } else {
        if (city) CHECK(city_slot_conflict(city) || city_slot_busy(city));
        await(RETRY);
        if (city) {
            CHECK(!city_slot_update(city,SLOT) && city_slot_conflict(city) && !city_slot_busy(city));
        } else CHECK(!day_save_slot(&day,SLOT,true));
    }
    city_free(city);
    return saved ? WON : LOST;
}

static void spawn(int id)
{
#ifdef _WIN32
    wchar_t exe[MAX_PATH], args[128];
    DWORD n = GetModuleFileNameW(NULL,exe,MAX_PATH);
    CHECK(n && n < MAX_PATH);
    CHECK(swprintf(args,128,L"save_race_test %d %d %p %p %p",scenario,id,
                   gates[READY],gates[GO],gates[RETRY]) > 0);
    STARTUPINFOW startup = {.cb=sizeof startup};
    PROCESS_INFORMATION process;
    CHECK(CreateProcessW(exe,args,NULL,NULL,TRUE,0,NULL,NULL,&startup,&process));
    CloseHandle(process.hThread);
    children[id] = process.hProcess;
#else
    pid_t pid = fork();
    CHECK(pid >= 0);
    if (!pid) {
        folder[0] = '\0'; // Only the parent owns cleanup.
        _Exit(contender(id));
    }
    children[id] = pid;
#endif
}

static int reap(int expected)
{
#ifdef _WIN32
    int first = children[0] ? 0 : 1;
    DWORD count = children[0] && children[1] ? 2 : 1;
    DWORD index = WaitForMultipleObjects(count,children+first,FALSE,TIMEOUT_SECONDS*1000);
    CHECK(index < WAIT_OBJECT_0+count);
    int id = first+(int)(index-WAIT_OBJECT_0);
    DWORD status;
    CHECK(GetExitCodeProcess(children[id],&status));
    CloseHandle(children[id]);
    children[id] = NULL;
    CHECK(status == (DWORD)expected);
#else
    int status;
    alarm(TIMEOUT_SECONDS);
    pid_t pid = wait(&status);
    alarm(0);
    int id = pid == children[1];
    CHECK(pid > 0 && pid == children[id]);
    children[id] = 0;
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == expected);
#endif
    return id;
}

enum { IMAGE_SIZE = DAY_SAVE_BYTES+512 }; // At most two outer parcels.
static size_t snapshot(uint8_t *bytes)
{
    FILE *f = fopen(SLOT,"rb");
    CHECK(f);
    size_t size = fread(bytes,1,IMAGE_SIZE,f);
    CHECK(size >= 4 && feof(f) && !ferror(f) && !fclose(f));
    return size;
}

static void race(void)
{
    setup();
    spawn(0);
    spawn(1);
    await(READY);
    await(READY);
    release(GO,2);
    // Both calls must have returned before inspecting the file. Only the
    // winner can exit; the loser retains its original attached session.
    await(READY);
    await(READY);
    int winner = reap(WON);
    uint8_t before[IMAGE_SIZE], after[IMAGE_SIZE];
    size_t size = snapshot(before);
    release(RETRY,1);
    CHECK(reap(LOST) != winner);
    CHECK(snapshot(after) == size && !memcmp(before,after,size));
    CHECK((!memcmp(after,"BBC",3)) == (scenario == FIRST_LAND || scenario == EXPANDED));

    FirstDay day;
    City *city = load(&day);
    CHECK(day.saved_at == 100+winner && day.kitchen.stock[TOMATO] == 10+winner);
    CHECK(day_trees(&day,-1) == (scenario == FIRST_TREE));
    if (scenario == FIRST_TREE)
        CHECK(day.trees[0].kind == ORANGE_TREE && day_tree_at(&day,(Cell){9+winner,0}) == 0);
    if (scenario == FIRST_LAND)
        CHECK(city_purchases(city) == 1 && city_owned(city,(Cell){0,(1+winner)*DAY_EDGE}));
    if (scenario == EXPANDED)
        CHECK(city_purchases(city) == 3 && city_owned(city,(Cell){-1,2*winner*DAY_EDGE}));
    if (scenario == CREATION) CHECK(!strcmp(day.name,winner ? "Town 1" : "Town 0"));
    day.saved_at = 200;
    CHECK(city_slot_update(city,SLOT) && !city_slot_conflict(city) && !city_slot_busy(city));
    city_free(city);
    CHECK(city_slot_summary(&day,SLOT) && day.saved_at == 200);
    CHECK(!remove(SLOT));
}

static void cleanup(void)
{
    if (!folder[0]) return;
    for (int i = 0; i < 2; ++i) {
        if (!children[i]) continue;
#ifdef _WIN32
        TerminateProcess(children[i],EXIT_FAILURE);
        WaitForSingleObject(children[i],TIMEOUT_SECONDS*1000);
        CloseHandle(children[i]);
#else
        kill(children[i],SIGKILL);
        alarm(TIMEOUT_SECONDS);
        waitpid(children[i],NULL,0);
        alarm(0);
#endif
    }
    remove(SLOT);
    remove(SLOT ".tmp");
    remove(SLOT ".lck");
    if (chdir("..") || rmdir(folder)) {
        perror(folder);
        _Exit(EXIT_FAILURE);
    }
}

int main(int argc, char **argv)
{
#ifdef _WIN32
    if (argc == 6) {
        scenario = atoi(argv[1]);
        for (int i = 0; i < GATES; ++i) CHECK(sscanf(argv[3+i],"%p",&gates[i]) == 1);
        return contender(atoi(argv[2]));
    }
    SECURITY_ATTRIBUTES inherit = {sizeof inherit,NULL,TRUE};
    for (int i = 0; i < GATES; ++i) CHECK((gates[i] = CreateSemaphoreW(&inherit,0,2,NULL)));
#else
    (void)argv;
    struct sigaction action = {.sa_handler=interrupt_wait};
    sigemptyset(&action.sa_mask);
    CHECK(!sigaction(SIGALRM,&action,NULL));
    for (int i = 0; i < GATES; ++i) CHECK(!pipe(gates[i]));
#endif
    CHECK(argc == 1);
    snprintf(folder,sizeof folder,"save-race-%lu",(unsigned long)getpid());
    CHECK(!make_dir(folder) && !chdir(folder) && !atexit(cleanup));
    for (scenario = CREATION; scenario < CASE_COUNT; ++scenario) race();
    return 0;
}
