/* Break one save at every system call that touches the file system.
 *
 * A child saves once while its parent traces it. The first run counts the
 * calls. Each later run stops, fails or shortens exactly one of them, or lets
 * the disk fill up or turn read-only from there on. Then:
 * - the file is the complete old town or the complete new one,
 * - the writer's answer matches the file,
 * - the same session can save again, and so can the next start.
 * A killed process keeps what the kernel already has, so for a power loss only
 * the order is checked: sync the file, replace the old one, sync the folder. */
#if defined(__linux__) && defined(__x86_64__)
#define _GNU_SOURCE
#include "core/city.h"
#include "core/day_codec.h"
#include "core/level.h"
#include "core/save_file.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ptrace.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/user.h>
#include <sys/wait.h>
#include <unistd.h>

#define SLOT "layout.v1.town1"
#define SANDBOX "layout.v1"
#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d (%s, call %d, fault %d): %s\n",__FILE__,__LINE__,current,call_at,fault_at,#expr); \
    exit(EXIT_FAILURE); \
} } while (0)

enum { SKIPPED = 77, CALLS = 512 };
enum { SAVED = 10, RETRIED, LIED, STUCK, LITTERED };
typedef enum {
    KILL_BEFORE, KILL_AFTER, KILL_HALF, HALF, FULL_DISK, READ_ONLY,
    ONE_ERROR // From here on: errors[fault-ONE_ERROR], once.
} Fault;
static const int errors[] = {EIO, ENOSPC, EACCES, EROFS, EMFILE, EINTR};
enum { FAULTS = ONE_ERROR + (int)(sizeof errors/sizeof *errors) };

typedef struct {
    uint8_t bytes[1<<16];
    size_t size;
    bool present;
} Image;

typedef struct {
    const char *name, *path;
    bool (*save)(void);   // One save by the running game, from the state it holds in memory.
    bool (*resume)(void); // The next start: open what is there and save it again.
} Scenario;

static const char *current = "setup";
static int call_at, fault_at = -1;
static char folder[64];
static Image before, after;
static pid_t owner;

static FirstDay day;
static Town town;
static City *city;

static void cleanup(void)
{
    if (!folder[0] || getpid() != owner) return;
    static const char *const paths[] = {SLOT, SANDBOX};
    for (int i = 0; i < 2; ++i) {
        char name[64];
        remove(paths[i]);
        snprintf(name,sizeof name,"%s.tmp",paths[i]);
        remove(name);
        snprintf(name,sizeof name,"%s.lck",paths[i]);
        remove(name);
    }
    if (!chdir("..")) rmdir(folder);
}

static void read_image(const char *path, Image *image)
{
    image->size = 0;
    FILE *f = fopen(path,"rb");
    image->present = f != NULL;
    if (!f) {
        CHECK(errno == ENOENT);
        return;
    }
    image->size = fread(image->bytes,1,sizeof image->bytes,f);
    CHECK(feof(f) && !ferror(f) && !fclose(f));
}

static bool holds(const char *path, const Image *image)
{
    static Image now;
    read_image(path,&now);
    return now.present == image->present && now.size == image->size && !memcmp(now.bytes,image->bytes,now.size);
}

static bool littered(const char *path)
{
    char tmp[64];
    snprintf(tmp,sizeof tmp,"%s.tmp",path);
    return access(tmp,F_OK) == 0;
}

static void restore(const char *path)
{
    char tmp[64];
    snprintf(tmp,sizeof tmp,"%s.tmp",path);
    remove(tmp);
    remove(path);
    if (!before.present) return;
    FILE *f = fopen(path,"wb");
    CHECK(f && fwrite(before.bytes,1,before.size,f) == before.size);
    CHECK(!fclose(f));
}

/* ---- the traced save ------------------------------------------------------ */

// Everything counts except memory and signals, so a new kind of call in the
// writer is tested without having to be listed here.
static bool touches_files(long call)
{
    switch (call) {
    case SYS_brk: case SYS_mmap: case SYS_munmap: case SYS_mremap: case SYS_madvise: case SYS_mprotect:
    case SYS_futex: case SYS_getrandom: case SYS_rt_sigprocmask: case SYS_rt_sigaction: case SYS_sigaltstack:
    case SYS_gettid: case SYS_getpid: case SYS_prctl: case SYS_sched_yield: return false;
    default: return true;
    }
}

static bool opens_for_writing(const struct user_regs_struct *r)
{
    long flags = r->orig_rax == SYS_openat ? (long)r->rdx : r->orig_rax == SYS_open ? (long)r->rsi : 0;
    return (flags & O_ACCMODE) != O_RDONLY || (flags & O_CREAT);
}

typedef struct {
    long number;
    bool can_split;
} Call;

static bool applies(int fault, Call call)
{
    if (fault == KILL_HALF || fault == HALF) return call.can_split;
    if (fault == FULL_DISK) return call.number == SYS_write;
    return true;
}

// The end of the call decides what the writer sees.
typedef enum { CARRY_ON, ANSWER, STOP } Ending;
typedef struct { Ending ending; long answer; } Effect;

static void skip_call(pid_t pid, struct user_regs_struct *r)
{
    r->orig_rax = (unsigned long long)-1;
    CHECK(!ptrace(PTRACE_SETREGS,pid,NULL,r));
}

static Effect enter(pid_t pid, struct user_regs_struct *r, int fault, bool first)
{
    long call = (long)r->orig_rax;
    bool changes = opens_for_writing(r) || call == SYS_write || call == SYS_rename || call == SYS_renameat ||
                   call == SYS_renameat2 || call == SYS_unlink || call == SYS_unlinkat;
    if (first && (fault == KILL_HALF || fault == HALF || fault == FULL_DISK) && r->rdx > 1) {
        r->rdx /= 2;
        CHECK(!ptrace(PTRACE_SETREGS,pid,NULL,r));
        return (Effect){fault == KILL_HALF ? STOP : CARRY_ON,0};
    }
    if (fault == FULL_DISK) {
        if (call != SYS_write) return (Effect){CARRY_ON,0};
        skip_call(pid,r);
        return (Effect){ANSWER,-ENOSPC};
    }
    if (fault == READ_ONLY) {
        if (!changes) return (Effect){CARRY_ON,0};
        skip_call(pid,r);
        return (Effect){ANSWER,call == SYS_write ? -EIO : -EROFS};
    }
    if (!first) return (Effect){CARRY_ON,0};
    if (fault == KILL_AFTER) return (Effect){STOP,0};
    if (fault == KILL_BEFORE) {
        skip_call(pid,r);
        return (Effect){STOP,0};
    }
    CHECK(fault >= ONE_ERROR && fault < FAULTS);
    // A failed close still gives up the descriptor, and with it the lock.
    if (call != SYS_close) skip_call(pid,r);
    return (Effect){ANSWER,-errors[fault-ONE_ERROR]};
}

// Returns the child's exit code, or 0 if it was killed. A dry run has no
// fault and fills in the calls.
static int trace(const Scenario *s, int at, int fault, Call *calls, int *count)
{
    fflush(NULL);
    pid_t pid = fork();
    CHECK(pid >= 0);
    if (!pid) {
        if (ptrace(PTRACE_TRACEME,0,NULL,NULL)) _exit(SKIPPED);
        raise(SIGSTOP);
        syscall(SYS_getppid); // The parent counts between these two.
        bool saved = s->save();
        syscall(SYS_getppid);
        if (!holds(s->path,saved ? &after : &before)) _exit(LIED);
        bool left = littered(s->path);
        if (!saved && !s->save()) _exit(STUCK);
        if (!holds(s->path,&after)) _exit(LIED);
        if (littered(s->path)) _exit(STUCK);
        _exit(left ? LITTERED : saved ? SAVED : RETRIED);
    }
    int status;
    CHECK(waitpid(pid,&status,0) == pid);
    if (WIFEXITED(status)) return WEXITSTATUS(status);
    CHECK(WIFSTOPPED(status) && !ptrace(PTRACE_SETOPTIONS,pid,NULL,PTRACE_O_TRACESYSGOOD | PTRACE_O_EXITKILL));
    bool entering = true, saving = false;
    int n = 0, pass = 0;
    Effect effect = {CARRY_ON,0};
    for (;;) {
        CHECK(!ptrace(PTRACE_SYSCALL,pid,NULL,pass) && waitpid(pid,&status,0) == pid);
        pass = 0;
        if (WIFEXITED(status)) return WEXITSTATUS(status);
        CHECK(WIFSTOPPED(status));
        if (WSTOPSIG(status) != (SIGTRAP | 0x80)) {
            pass = WSTOPSIG(status);
            continue;
        }
        struct user_regs_struct r;
        CHECK(!ptrace(PTRACE_GETREGS,pid,NULL,&r));
        if (entering) {
            long call = (long)r.orig_rax;
            effect = (Effect){CARRY_ON,0};
            if (call == SYS_getppid) saving = !saving;
            else if (saving && touches_files(call)) {
                ++n;
                if (calls) {
                    CHECK(n <= CALLS);
                    calls[(*count)++] = (Call){call,call == SYS_write && r.rdx > 1};
                } else if (n >= at) effect = enter(pid,&r,fault,n == at);
            }
            // The kernel keeps the data either way. Don't wait for the disk.
            if (effect.ending == CARRY_ON && (call == SYS_fsync || call == SYS_fdatasync)) {
                skip_call(pid,&r);
                effect = (Effect){ANSWER,0};
            }
        } else if (effect.ending == ANSWER) {
            r.rax = (unsigned long long)effect.answer;
            CHECK(!ptrace(PTRACE_SETREGS,pid,NULL,&r));
        } else if (effect.ending == STOP) {
            CHECK(!kill(pid,SIGKILL) && waitpid(pid,&status,0) == pid && WIFSIGNALED(status));
            return 0;
        }
        entering = !entering;
    }
}

// Save undisturbed, but leave this process as it was before the save.
static void save_in_child(const Scenario *s)
{
    fflush(NULL);
    pid_t pid = fork();
    CHECK(pid >= 0);
    if (!pid) _exit(s->save() ? SAVED : STUCK);
    int status;
    CHECK(waitpid(pid,&status,0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == SAVED);
}

static void check_order(const Call *calls, int count)
{
    bool synced = true, replaced = false;
    for (int i = 0; i < count; ++i) {
        if (calls[i].number == SYS_write) synced = false;
        if (calls[i].number == SYS_fsync) synced = true;
        if (calls[i].number != SYS_rename) continue;
        CHECK(synced);
        replaced = true;
        synced = false; // The folder still has to follow.
    }
    CHECK(replaced == after.present && synced);
}

// The last sync and close before the replacement can still report lost data.
static bool must_fail(const Call *calls, int count, int fault)
{
    if (fault < ONE_ERROR) return false;
    for (int i = call_at-1; i < count && i <= call_at+1; ++i)
        if (calls[i].number == SYS_rename) return true;
    return false;
}

static int total, kept_old, got_new, retried;

static void break_everywhere(const Scenario *s)
{
    static Call calls[CALLS];
    current = s->name;
    call_at = 0;
    fault_at = -1;
    read_image(s->path,&before);
    save_in_child(s);
    read_image(s->path,&after);
    CHECK(!holds(s->path,&before)); // The two towns have to differ to tell them apart.
    CHECK(s->resume());
    restore(s->path);

    int count = 0, status = trace(s,0,0,calls,&count);
    if (status == SKIPPED) {
        fprintf(stderr,"Tracing isn't allowed here: skipped\n");
        exit(SKIPPED);
    }
    CHECK(status == SAVED && count > 5);
    check_order(calls,count);
    for (call_at = 1; call_at <= count; ++call_at)
        for (fault_at = 0; fault_at < FAULTS; ++fault_at) {
            if (!applies(fault_at,calls[call_at-1])) continue;
            restore(s->path);
            status = trace(s,call_at,fault_at,NULL,NULL);
            ++total;
            if (status) {
                CHECK(status != LIED);
                CHECK(status != STUCK);
                CHECK(status != LITTERED || fault_at == READ_ONLY); // It can't be removed there.
                CHECK(status == SAVED || status == RETRIED || status == LITTERED);
                CHECK(status != SAVED || !must_fail(calls,count,fault_at));
                retried += status != SAVED;
                continue;
            }
            bool old = holds(s->path,&before);
            CHECK(old || holds(s->path,&after));
            ++*(old ? &kept_old : &got_new);
            CHECK(s->resume() && !littered(s->path));
        }
    restore(s->path);
    printf("%-34s %3d calls\n",s->name,count);
}

/* ---- the towns ------------------------------------------------------------ */

// A late town, so that the file takes more than one write.
static void late_town(void)
{
    day_init(&day);
    snprintf(day.name,sizeof day.name,"North Shore");
    CHECK(day_town(&day,&town) && day_build(&day,&town,(Object){PINEAPPLE,11,22}));
    day.harvests = 63;
    day.kitchen.coins = 100000;
    day.kitchen.stock[BURGER] = 1;
    CHECK(day_build(&day,&town,(Object){DAVE_HOME,20,21}) && day_deliver(&day,DAVE,0,NULL));
    CHECK(day_build(&day,&town,(Object){BAKERY,20,9}));
    day.kitchen.xp = passport_xp(JAIL_LEVEL);
    CHECK(day_begin_build(&day,&town,(Object){JAIL,9,9},0));
}

static void open_slot(void)
{
    CHECK(city_slot_load(&city,SLOT,11) && city_attach(city,&day));
}

static bool create(void) { return day_save_slot(&day,SLOT,true); }
static bool update(void)
{
    bool saved = city_slot_update(city,SLOT);
    // Nothing else wrote to this slot. Even a failed read or close of the
    // previous version must not offer to discard the player's edits.
    CHECK(!city_slot_conflict(city));
    return saved;
}
static bool layout(void) { return town_save(&town,SANDBOX); }

static bool create_or_open(void)
{
    FirstDay found;
    StoryFileState state = day_read_file(&found,SLOT);
    return state == STORY_ABSENT ? day_save_slot(&day,SLOT,true) :
           state == STORY_SAVED && !day_save_slot(&day,SLOT,true) && day_save_slot(&found,SLOT,false);
}

static bool reopen(void)
{
    City *next = NULL;
    static FirstDay live;
    if (!city_slot_load(&next,SLOT,11) || !city_attach(next,&live)) return false;
    ++live.kitchen.coins;
    bool ok = city_slot_update(next,SLOT);
    city_free(next);
    return ok;
}

static bool reopen_layout(void)
{
    Town found = town; // A missing layout is a first launch, not an error.
    return (access(SANDBOX,F_OK) || town_load(&found,footprints,SANDBOX)) && town_save(&found,SANDBOX);
}

static bool erase(void)
{
    FirstDay card;
    uint64_t revision;
    StoryFileState state = city_slot_inspect(&card,SLOT,&revision);
    return state == STORY_SAVED && city_slot_delete(SLOT,revision);
}

static bool erase_or_find_empty(void)
{
    FirstDay card;
    return day_read_file(&card,SLOT) == STORY_ABSENT || reopen();
}

static void buy(int x, int y)
{
    CityQuote quote;
    CHECK(city_quote(city,(Cell){x,y},&quote) && city_purchase(city,quote));
}

// On a 4 KiB buffer the final write has one byte. It can fail or be
// interrupted before or after, but there is no halfway point.
static void last_byte(void)
{
    Call single = {SYS_write,false};
    CHECK(!applies(KILL_HALF,single) && !applies(HALF,single) && applies(FULL_DISK,single));
    memset(&town,0,sizeof town);
    int bytes = snprintf(NULL,0,"%d 10 10\n",MAILBOX);
    int needed = 4097 - (int)strlen("BBTOWN 1\nobjects 000\nend\n") - TOWN_SIZE*(TOWN_SIZE+1);
    int count = (needed+bytes-1)/bytes, shorter = count*bytes-needed;
    for (int i = 0; i < count; ++i) {
        int x = i < shorter ? i : 10+i%26;
        CHECK(town_place(&town,footprints,(Object){MAILBOX,x,10+i/26},-1));
    }
    break_everywhere(&(Scenario){"Sandbox of 4097 bytes",SANDBOX,layout,reopen_layout});
    CHECK(after.size == 4097);
}

int main(void)
{
    owner = getpid();
    snprintf(folder,sizeof folder,"save-fault-%ld",(long)owner);
    CHECK(!mkdir(folder,0700) && !chdir(folder) && !atexit(cleanup));

    late_town();
    break_everywhere(&(Scenario){"new town",SLOT,create,create_or_open});
    CHECK(create());
    open_slot();
    day.kitchen.coins -= 40;
    day.kitchen.stock[TOMATO] += 3;
    break_everywhere(&(Scenario){"Story over Story",SLOT,update,reopen});
    buy(0,1);
    break_everywhere(&(Scenario){"first City land over Story",SLOT,update,reopen});
    CHECK(update());
    buy(-1,1);
    CHECK(city_pave(city,(Cell){-1,13},true));
    break_everywhere(&(Scenario){"City over City",SLOT,update,reopen});
    break_everywhere(&(Scenario){"delete",SLOT,erase,erase_or_find_empty});

    Town start = town;
    memset(&town,0,sizeof town);
    CHECK(town_place(&town,footprints,(Object){PINEAPPLE,1,1},-1));
    break_everywhere(&(Scenario){"new Sandbox layout",SANDBOX,layout,reopen_layout});
    CHECK(layout());
    town = start;
    break_everywhere(&(Scenario){"Sandbox over Sandbox",SANDBOX,layout,reopen_layout});
    last_byte();

    city_free(city);
    printf("%d faults: %d saves failed and worked on the next try, %d kills kept the old file, %d the new one\n",
           total,retried,kept_old,got_new);
    return 0;
}
#else
#include <stdio.h>

int main(void)
{
    fprintf(stderr,"Needs Linux on x86-64: skipped\n");
    return 77;
}
#endif
