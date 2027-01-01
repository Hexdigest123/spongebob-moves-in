#include "core/toy_sites.h"

#include "core/boardwalk.h"
#include "core/housing.h"
#include "core/level.h"
#include "core/prizes.h"

#include <string.h>

_Static_assert(TOY_SITES <= 16 && 24*60*SIM_HZ <= UINT16_MAX, "Toy ownership masks and build ticks");

static bool mapped(int slot)
{
    const ToySite *site = &toy_sites[slot];
    int kind = toy_site_kinds[slot];
    if (kind <= 0 || kind >= KIND_COUNT || kind == BOATING_SCHOOL || kind == FESTIVAL_PENNANTS ||
        kind == GARDEN || orchard_kind(kind) || light_type(kind) >= 0 || prize_kind(kind) ||
        footprints[kind].w != site->side || footprints[kind].h != site->side ||
        (site->facings > 1 && !catalog_flippable(kind)) ||
        (site->facings > 2 && !catalog_rotatable(kind))) return false;
    for (int i = 0; i < TOY_SITES; ++i)
        if (i != slot && toy_site_kinds[i] == kind) return false;
    return true;
}

static int cycle(int slot)
{
    return toy_sites[slot].rent_hours*3600*SIM_HZ;
}

bool toy_lots_valid(const FirstDay *day)
{
    if (!day) return false;
    int building = 0;
    for (int i = 0; i < TOY_SITES; ++i) {
        const ToySite *site = &toy_sites[i];
        ToyLot lot = day->toy_lots[i];
        if (!lot.placed && (lot.at.x || lot.at.y)) return false;
        if (!lot.did) {
            if (lot.placed || lot.built || lot.facing || lot.construction || lot.rent) return false;
            continue;
        }
        if (lot.did != site->did || !mapped(i) || !day_built(day,PINEAPPLE_LOT) ||
            lot.facing >= site->facings || lot.placed > 1 || lot.built > 1 ||
            (!lot.placed && !site->stashable) || lot.rent < 0 || lot.rent > cycle(i)) return false;
        if (lot.built) {
            if (lot.construction) return false;
        } else if (!lot.placed || !site->minutes || lot.construction > site->minutes*60*SIM_HZ ||
                   lot.rent || ++building > 1) return false;
    }
    return true;
}

int toy_sites_placed(const FirstDay *day)
{
    if (!day) return 0;
    int count = 0;
    for (int i = 0; i < TOY_SITES; ++i) count += day->toy_lots[i].placed;
    return count;
}

int toy_site_index(const FirstDay *day, const Town *town, int did)
{
    int slot = toy_site_slot(did);
    if (!day || !town || slot < 0 || (unsigned)town->count > MAX_OBJECTS) return -1;
    ToyLot lot = day->toy_lots[slot];
    if (!lot.placed || lot.did != did) return -1;
    // Count from the venue side. A future Fort before the prizes can
    // still count backwards from the lamps without moving this street.
    int index = DAY_OPENING+day_slots(day,FARM)-START_PLOTS+day_trees(day,-1)+!!day->season.placed;
    for (int i = 0; i < LOT_COUNT; ++i) index += day_placed(day,i);
    for (int i = 0; i < slot; ++i) index += day->toy_lots[i].placed;
    if (index < 0 || index >= town->count) return -1;
    Object o = town->objects[index];
    return o.kind == toy_site_kinds[slot] && o.x == lot.at.x && o.y == lot.at.y &&
           town->flipped[index] == lot.facing ? index : -1;
}

int toy_site_did(const FirstDay *day, const Town *town, int index)
{
    if (!day || !town || index < 0 || index >= town->count || index >= MAX_OBJECTS) return 0;
    for (int i = 0; i < TOY_SITES; ++i)
        if (town->objects[index].kind == toy_site_kinds[i] &&
            toy_site_index(day,town,toy_sites[i].did) == index) return toy_sites[i].did;
    return 0;
}

static bool same_layout(const FirstDay *day, const Town *town)
{
    Town rebuilt;
    if (!day_town(day,&rebuilt) || town->count != rebuilt.count ||
        town->expanded_index_plus1 != rebuilt.expanded_index_plus1 ||
        town->expanded_size.w != rebuilt.expanded_size.w || town->expanded_size.h != rebuilt.expanded_size.h ||
        memcmp(town->paths,rebuilt.paths,sizeof rebuilt.paths)) return false;
    for (int i = 0; i < town->count; ++i) {
        Object a = town->objects[i], b = rebuilt.objects[i];
        if (a.kind != b.kind || a.x != b.x || a.y != b.y || town->flipped[i] != rebuilt.flipped[i] ||
            town->light_mode[i] != rebuilt.light_mode[i]) return false;
    }
    return true;
}

static bool indexed(const ToyWorld *w, int slot)
{
    CityRecord r;
    CityId id = TOY_CITY_FIRST+slot;
    ToyLot lot = w->day->toy_lots[slot];
    if (!city_get(w->city,id,&r)) return !lot.placed;
    if (!lot.placed || r.type != CITY_BUILDING || r.building.placement != CITY_PLACED ||
        r.building.construction != lot.construction || r.building.facing != lot.facing ||
        r.building.object.kind != toy_site_kinds[slot] ||
        r.building.object.x != lot.at.x || r.building.object.y != lot.at.y) return false;
    int side = toy_sites[slot].side;
    for (int y = 0; y < side; ++y)
        for (int x = 0; x < side; ++x)
            if (city_at(w->city,(Cell){lot.at.x+x,lot.at.y+y}) != id) return false;
    return city_keeps_house_access(w->city,w->town,lot.at,(Footprint){side,side},0);
}

bool toy_street_valid(const ToyQuests *q, const ToyWorld *w)
{
    if (!toy_quests_valid(q) || !w || !w->day || !w->town || !same_layout(w->day,w->town) ||
        (w->day->outer_parcels && !w->city) ||
        (w->city && (city_story(w->city) != w->day || !city_validate_layout(w->city,w->town)))) return false;
    for (int i = 0; i < TOY_SITES; ++i) {
        ToyLot lot = w->day->toy_lots[i];
        if (w->city && !indexed(w,i)) return false;
        int bit = 1 << i;
        if (q->owned & bit) {
            if (!lot.did || lot.placed != !!(q->placed & bit) || lot.built != !!(q->built & bit) ||
                (!lot.built && lot.construction != q->build_ticks)) return false;
        } else if (lot.did && (!lot.built || toy_plant(lot.did))) {
            // Earlier finished purchases may precede their objective. A plant
            // or construction site always needs its original controller clock.
            return false;
        }
    }
    return true;
}

PlaceResult toy_site_check(const ToyQuests *q, const ToyWorld *w, ToySiteEdit edit)
{
    int slot = toy_site_slot(edit.did);
    if (slot < 0 || !mapped(slot) || !toy_street_valid(q,w)) return PLACE_INVALID;
    ToyLot lot = w->day->toy_lots[slot];
    bool known = q->owned & (1 << slot);
    bool open = lot.placed && lot.built;
    bool stored = lot.did && !lot.placed;
    bool positional = edit.event == TOY_PURCHASE || edit.event == TOY_RESTORE || edit.event == TOY_MOVE;
    if (!positional && (edit.at.x || edit.at.y || edit.facing)) return PLACE_INVALID;
    int moving = -1;
    switch (edit.event) {
    case TOY_EXISTING: return !known && open ? PLACE_OK : PLACE_INVALID;
    case TOY_IN_STORAGE: return !known && stored ? PLACE_OK : PLACE_INVALID;
    case TOY_FINISH: return known && !lot.built && !lot.construction ? PLACE_OK : PLACE_INVALID;
    case TOY_STORE: return known && open && toy_sites[slot].stashable ? PLACE_OK : PLACE_INVALID;
    case TOY_PURCHASE:
        if (lot.did) return PLACE_INVALID;
        break;
    case TOY_RESTORE:
        if (!known || !stored) return PLACE_INVALID;
        break;
    case TOY_MOVE:
        moving = toy_site_index(w->day,w->town,edit.did);
        if (!known || !open || moving < 0) return PLACE_INVALID;
        break;
    default: return PLACE_INVALID;
    }
    if ((unsigned)edit.facing >= (unsigned)toy_sites[slot].facings) return PLACE_INVALID;
    Object o = {toy_site_kinds[slot],edit.at.x,edit.at.y};
    if (!w->city) return day_check_facing(w->day,w->town,o,moving,edit.facing);
    if (toy_plant(edit.did) && city_ground(w->city,edit.at) == GROUND_PLANKS) return PLACE_PLANKS;
    return city_check_story(w->city,w->town,o,moving,edit.facing);
}

bool toy_site_confirm(ToyQuests *q, const ToyWorld *w, ToyPress press, ToySiteEdit edit)
{
    toy_sync(q,w);
    if (toy_site_check(q,w,edit) != PLACE_OK) return false;
    // Keep the real attached wallet for the controller and plant transaction.
    // city_sync_story stages all records and can only fail before publishing.
    FirstDay before = *w->day;
    ToyQuests next = *q;
    if (!toy_site(&next,w,press,edit.event,edit.did)) return false;
    int slot = toy_site_slot(edit.did);
    ToyLot *lot = &w->day->toy_lots[slot];
    lot->did = edit.did;
    lot->placed = !!(next.placed & (1 << slot));
    lot->built = !!(next.built & (1 << slot));
    lot->construction = lot->built ? 0 : next.build_ticks;
    if (edit.event == TOY_PURCHASE || edit.event == TOY_RESTORE || edit.event == TOY_MOVE) {
        lot->at = edit.at;
        lot->facing = edit.facing;
    } else if (edit.event == TOY_STORE) lot->at = (Cell){0};
    if (edit.event == TOY_FINISH) lot->rent = cycle(slot);

    Town town;
    if (!toy_quests_valid(&next) || !day_town(w->day,&town) ||
        (w->city && !city_sync_story(w->city,&town))) {
        *w->day = before;
        return false;
    }
    *w->town = town;
    *q = next;
    if (w->city && (edit.event == TOY_PURCHASE || edit.event == TOY_MOVE ||
                    edit.event == TOY_STORE || edit.event == TOY_RESTORE))
        city_houses_replan(w->city);
    return true;
}

bool toy_take_rent(ToyQuests *q, const ToyWorld *w, ToyPress press, int did)
{
    int slot = toy_site_slot(did);
    if (slot < 0 || !cycle(slot) || !toy_property_current(q,w,press) ||
        !toy_street_valid(q,w) || !(q->built & (1 << slot))) return false;
    ToyLot *lot = &w->day->toy_lots[slot];
    if (!lot->placed || lot->rent || !day_credit(w->day,toy_sites[slot].rent)) return false;
    lot->rent = cycle(slot);
    toy_interrupt(q);
    return true;
}
