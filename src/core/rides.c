#include "core/city_internal.h"
#include "core/elapsed.h"
#include "core/level.h"

#include <limits.h>

// Decorations.csv 20214 and 20217. The doorstep counts from the lot's north cell.
static const struct {
    const char *name;
    int price, turns;
    Footprint lot;
    Cell step;
} rides[RIDE_KINDS] = {
    [FERRIS_WHEEL]  = {"Ferris Wheel",WHEEL_PRICE,2,{2,3},{2,1}},
    [ROLLERCOASTER] = {"Fiery Fist O' Pain",COASTER_PRICE,1,{5,5},{5,2}}
};
_Static_assert(FERRIS_WHEEL == 0 && ROLLERCOASTER == 1 && RIDE_KINDS == 2, "Keep the BBCh ride kinds");

const Payout ride_pay = {11,5,0}; // Tasks.csv: every job of five minutes.

static bool known(RideKind kind) { return (unsigned)kind < RIDE_KINDS; }

const char *ride_name(RideKind kind) { return known(kind) ? rides[kind].name : ""; }
int ride_price(RideKind kind) { return known(kind) ? rides[kind].price : 0; }
int ride_turns(RideKind kind) { return known(kind) ? rides[kind].turns : 0; }

Footprint ride_size(RideKind kind, int facing)
{
    return known(kind) ? oriented(rides[kind].lot,facing) : (Footprint){0};
}

Cell ride_step(RideKind kind, Cell at, int facing)
{
    if (!known(kind)) return at;
    Cell step = rides[kind].step;
    return facing & 1 ? (Cell){at.x+step.y,at.y+step.x} : (Cell){at.x+step.x,at.y+step.y};
}

bool ride_carries(RideKind kind, int who)
{
    if (!known(kind) || (unsigned)who >= RESIDENT_COUNT || is_bot(who) || is_officer(who)) return false;
    // Too big for a glove.
    return kind != FERRIS_WHEEL || (who != LARRY && who != NEPTUNE && who != PEARL && who != MAN_RAY);
}

size_t city_ride_count(const City *city) { return city ? city->ride_count : 0; }

const Ride *city_ride(const City *city, size_t index)
{
    return index < city_ride_count(city) ? city->rides+index : NULL;
}

const Ride *city_ride_by_id(const City *city, CityId id)
{
    for (size_t i = 0; i < city_ride_count(city); ++i)
        if (city->rides[i].id == id) return city->rides+i;
    return NULL;
}

const Ride *city_ride_kind(const City *city, RideKind kind)
{
    for (size_t i = 0; i < city_ride_count(city); ++i)
        if (city->rides[i].kind == kind) return city->rides+i;
    return NULL;
}

const Ride *city_rider(const City *city, int who)
{
    for (size_t i = 0; i < city_ride_count(city); ++i)
        if (ride_taken(city->rides+i) && city->rides[i].visitor == who) return city->rides+i;
    return NULL;
}

// False if two rides claim the same visitor.
static bool visitors(const City *city, uint64_t *riders, uint64_t *aboard)
{
    *riders = *aboard = 0;
    for (size_t i = 0; i < city->ride_count; ++i) {
        const Ride *r = city->rides+i;
        if (!ride_taken(r)) continue;
        if ((unsigned)r->visitor >= RESIDENT_COUNT) return false;
        uint64_t bit = resident_bit(r->visitor);
        if (*riders & bit) return false;
        *riders |= bit;
        if (r->phase == RIDE_ABOARD) *aboard |= bit;
    }
    return true;
}

static Ride *in_phase(City *city, CityId id, RidePhase phase)
{
    Ride *r = city && city->attached ? (Ride *)city_ride_by_id(city,id) : NULL;
    return r && r->phase == phase ? r : NULL;
}

// The Story only mirrors who is riding, so that every activity knows who is free.
static void set_phase(City *city, Ride *r, RidePhase phase)
{
    r->phase = phase;
    r->ticks = phase == RIDE_ABOARD ? RIDE_TICKS : 0;
    if (phase == RIDE_OPEN) r->visitor = 0;
    visitors(city,&city->story->riders,&city->story->aboard);
}

static void occupy(City *city, const Ride *r, CityId id)
{
    city_occupy(city,(Object){.x=r->at.x,.y=r->at.y},ride_size(r->kind,r->facing),id);
}

bool city_ride_gate(const City *city, Cell c, CityId moving)
{
    for (size_t i = 0; i < city_ride_count(city); ++i) {
        const Ride *r = city->rides+i;
        Cell step = ride_step(r->kind,r->at,r->facing);
        if (r->id != moving && step.x == c.x && step.y == c.y) return true;
    }
    return false;
}

static PlaceResult deck(const City *city, Cell c)
{
    int section = boardwalk_section(city,city_parcel(c));
    if (!section) return PLACE_BOARDWALK;
    int left = boardwalk_left(city,section);
    return left < 0 ? PLACE_FOR_SALE : left ? PLACE_DEBRIS : PLACE_OK;
}

static PlaceResult site(const City *city, const Town *town, RideKind kind, Cell at, int facing,
                        CityId id, bool indexed)
{
    if ((unsigned)facing >= (unsigned)ride_turns(kind)) return PLACE_INVALID;
    Footprint size = ride_size(kind,facing);
    if (at.x > INT_MAX-size.w || at.y > INT_MAX-size.h) return PLACE_BOARDWALK;
    // The sections form a single column, so two opposite corners cover the lot.
    PlaceResult result = deck(city,at), far = deck(city,(Cell){at.x+size.w-1,at.y+size.h-1});
    if (far > result) result = far;
    if (result == PLACE_BOARDWALK) return result;
    Cell step = ride_step(kind,at,facing);
    PlaceResult gate = deck(city,step);
    if (gate == PLACE_BOARDWALK) gate = PLACE_GATE; // Facing the water.
    if (gate > result) result = gate;
    if (result != PLACE_OK) return result;
    result = city_dynamic_site(city,town,at,size,id,indexed);
    if (result != PLACE_OK) return result;
    if (!city_open_step(city,town,step,id)) return PLACE_GATE;
    return city_keeps_house_access(city,town,at,size,id) ? PLACE_OK : PLACE_OCCUPIED;
}

PlaceResult city_ride_check(const City *city, const Town *town, RideKind kind, Cell at, int facing, CityId moving)
{
    if (!city || !city->attached || !town || !known(kind) || !city_cursor_valid(city)) return PLACE_INVALID;
    const Ride *own = city_ride_kind(city,kind);
    if (moving) {
        if (!own || own->id != moving || ride_taken(own)) return PLACE_INVALID;
    } else if (own || city->next_id == UINT64_MAX) return PLACE_FULL;
    return site(city,town,kind,at,facing,moving,false);
}

static void append(City *city, Ride r)
{
    city->rides[city->ride_count++] = r;
    // On load, the other arrays may already have advanced the cursor.
    if (r.id >= city->next_id) city->next_id = r.id+1;
    occupy(city,&r,r.id);
    visitors(city,&city->story->riders,&city->story->aboard);
}

CityId city_ride_buy(City *city, const Town *town, RideKind kind, Cell at, int facing)
{
    if (city_ride_check(city,town,kind,at,facing,0) != PLACE_OK) return 0;
    FirstDay next = *city->story;
    next.kitchen.coins -= ride_price(kind);
    if (next.kitchen.coins < 0 || !day_credit(&next,(Payout){0,1,0})) return 0;
    *city->story = next;
    Ride r = {.id=city->next_id,.kind=kind,.at=at,.facing=facing};
    append(city,r);
    city_houses_replan(city);
    return r.id;
}

bool city_ride_move(City *city, const Town *town, CityId id, Cell at, int facing)
{
    Ride *r = (Ride *)city_ride_by_id(city,id);
    if (!r || city_ride_check(city,town,r->kind,at,facing,id) != PLACE_OK) return false;
    occupy(city,r,0);
    r->at = at;
    r->facing = facing;
    occupy(city,r,id);
    city_houses_replan(city);
    return true;
}

bool city_ride_start(City *city, CityId id, int who)
{
    Ride *r = in_phase(city,id,RIDE_OPEN);
    if (!r || !ride_carries(r->kind,who) || !ride_guest(city->story,who) || !work_valid(city->story)) return false;
    r->visitor = who;
    set_phase(city,r,RIDE_COMING);
    return true;
}

bool city_ride_enter(City *city, CityId id)
{
    Ride *r = in_phase(city,id,RIDE_COMING);
    if (r) set_phase(city,r,RIDE_ABOARD);
    return r != NULL;
}

void city_ride_abandon(City *city, CityId id)
{
    Ride *r = in_phase(city,id,RIDE_COMING);
    if (r) set_phase(city,r,RIDE_OPEN);
}

bool city_ride_claim(City *city, CityId id, Payout *paid)
{
    Ride *r = in_phase(city,id,RIDE_PAYS);
    if (!r || !day_credit(city->story,ride_pay)) return false;
    set_phase(city,r,RIDE_OPEN);
    if (paid) *paid = ride_pay;
    return true;
}

bool city_rides_step(City *city, int64_t active_ticks, bool fast)
{
    if (active_ticks <= 0) return false;
    // More than one whole ride makes no difference.
    int ticks = production_ticks(active_ticks > RIDE_TICKS ? RIDE_TICKS : (int)active_ticks,fast);
    bool done = false;
    for (size_t i = 0; i < city_ride_count(city); ++i) {
        Ride *r = city->rides+i;
        if (r->phase != RIDE_ABOARD) continue;
        if (ticks < r->ticks) r->ticks -= ticks;
        else {
            set_phase(city,r,RIDE_PAYS);
            done = true;
        }
    }
    return done;
}

static bool valid(const City *city, const Town *town, const Ride *r, CityId last, bool indexed)
{
    if (!known(r->kind) || r->id < CITY_DYNAMIC || r->id <= last || r->id == UINT64_MAX ||
        city_address(city,r->id) || city_location(city,r->id) || city_pennant_by_id(city,r->id) ||
        (unsigned)r->phase > RIDE_PAYS) return false;
    if (r->phase == RIDE_ABOARD ? r->ticks <= 0 || r->ticks > RIDE_TICKS : r->ticks != 0) return false;
    if (r->phase == RIDE_OPEN ? r->visitor != 0 :
        !ride_carries(r->kind,r->visitor) || !day_present(city->story,r->visitor)) return false;
    return site(city,town,r->kind,r->at,r->facing,indexed ? r->id : 0,indexed) == PLACE_OK;
}

bool city_ride_restore(City *city, const Town *town, Ride r)
{
    if (!city || city->attached || !town || !city_cursor_valid(city) || city_ride_kind(city,r.kind)) return false;
    // Only the other permanent arrays can leave room for a ride below the cursor.
    if (!city->home_count && !city->branch_count && !city->pennant_count && r.id < city->next_id) return false;
    CityId last = city->ride_count ? city->rides[city->ride_count-1].id :
                  city->used ? city->records[city->used-1].id : 0;
    if (!valid(city,town,&r,last,false)) return false;
    append(city,r);
    return true;
}

bool city_rides_valid(const City *city, const Town *town)
{
    if (!town || !city_cursor_valid(city) || !city->story) return false;
    CityId last = city->used ? city->records[city->used-1].id : 0;
    for (size_t i = 0; i < city->ride_count; ++i) {
        const Ride *r = city->rides+i;
        if (!valid(city,town,r,last,true) || city_ride_kind(city,r->kind) != r) return false;
        last = r->id;
    }
    uint64_t riders, aboard;
    return visitors(city,&riders,&aboard) && riders == city->story->riders && aboard == city->story->aboard &&
           (!riders || work_valid(city->story));
}
