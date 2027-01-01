#ifndef TOWN_GAME_H
#define TOWN_GAME_H

#include "render/art.h"
#include "render/view.h"
#include "render/walk.h"
#include "render/mood.h"
#include "render/jellies.h"
#include "render/encounters.h"
#include "render/winter.h"
#include "render/snowball.h"
#include "core/city.h"
#include "core/housing.h"
#include "core/branches.h"
#include "core/counter.h"
#include "core/pennants.h"
#include "core/season.h"
#include "core/snow.h"
#include "audio.h"
#include "pickups.h"
#include <stddef.h>

typedef enum { BROWSE, PLACE, ROADS, RELOCATE, CLEAR_BRUSH } Tool;
typedef enum { NO_PANEL, BUILD_PANEL, PAUSE_PANEL, HELP_PANEL, RESET_PANEL,
               TITLE_PANEL, NAME_PANEL, DELETE_PANEL, PRODUCTION_PANEL, PANTRY_PANEL,
               SOUND_PANEL, TASK_PANEL, LAND_PANEL, LIST_PANEL, CLEAR_PANEL, LEVEL_PANEL, FISH_PANEL,
                WORK_PANEL, DESTINATION_PANEL, DECOR_PANEL, TALK_PANEL, SALE_PANEL, RECIPES_PANEL,
                 CONSTRUCTION_PANEL, UPGRADE_PANEL, FULL_PANEL, FILMS_PANEL, SCHOOL_PANEL, LAB_PANEL,
                   WORKSHOP_PANEL, POLICE_PANEL, LEASH_PANEL, DAILY_PANEL, OUTING_PANEL, FINDS_PANEL,
                      MUSEUM_PANEL, COOKOFF_PANEL, PASSPORT_PANEL, ALLOWANCE_PANEL, CINEMA_PANEL, JAIL_PANEL,
                       SAVE_ERROR_PANEL, BRUSH_PANEL, HOUSES_PANEL, HOUSE_PANEL, CITY_PANEL,
                        RESTAURANT_PANEL, PLANT_PANEL, COUNTER_PANEL, COUNTER_EDIT_PANEL, PENNANT_PANEL,
                        WARDROBE_PANEL, SEASON_PANEL, SOUND_ERROR_PANEL, SNOW_PANEL } Panel;
typedef enum { SANDBOX, STORY } Mode;
typedef enum { SLOT_FREE, SLOT_SAVED, SLOT_INVALID } SlotState;
typedef enum { NO_SOUND_NOTICE, SOUND_SAVE_PENDING, SOUND_SAVE_SUCCESS } SoundNotice;
typedef struct {
    SlotState state;
    bool newer; // SLOT_INVALID only: a later build saved this town.
    FirstDay day;
} SaveSlot;

typedef enum {
    ACT_NONE, ACT_BLOCK, ACT_PAUSE, ACT_HELP, ACT_RESET, ACT_RESET_YES,
    ACT_CLOSE, ACT_QUIT, ACT_HOME, ACT_ZOOM, ACT_GRID, ACT_BUBBLES,
    ACT_BUILD, ACT_TAB, ACT_PICK, ACT_ROADS, ACT_ERASER,
    ACT_CONFIRM, ACT_MOVE, ACT_REMOVE, ACT_UNDO,
    ACT_PLAY, ACT_SANDBOX, ACT_TITLE, ACT_CONTACT, ACT_SPEED, ACT_PANTRY, ACT_RESIDENT,
    ACT_FIND, ACT_START_JOB, ACT_COLLECT, ACT_MEAL, ACT_LOT, ACT_RENT,
    ACT_GUIDE, ACT_LIST, ACT_LAND, ACT_PARCEL, ACT_EXPAND, ACT_VISIT, ACT_CREATE, ACT_DELETE, ACT_DELETE_YES,
    ACT_SOUND, ACT_FULLSCREEN, ACT_MUTE, ACT_QUIETER, ACT_LOUDER,
    ACT_FIND_SCENERY, ACT_CLEAR, ACT_CLEAR_JOB, ACT_CAKE_PREVIEW, ACT_CAKE_USE,
    ACT_MOVE_PAGE, ACT_LEVEL, ACT_FISH_PANEL, ACT_FISH_SOLO, ACT_FISH_PAIR, ACT_FISH_CLAIM,
    ACT_FIELDS, ACT_WORK_PANEL, ACT_WORK_START, ACT_WORK_CLAIM,
    ACT_BUILD_PAGE, ACT_QUEST_PAGE, ACT_QUEST_CLAIM, ACT_SKY, ACT_REMOVE_LIGHT,
    ACT_LIGHT_PANEL, ACT_LIGHT_MODE, ACT_POSTER_FLIP, ACT_MOMENT_CLAIM, ACT_FLIP, ACT_POPUP,
    ACT_SPAR_PANEL, ACT_SPAR_PREVIEW, ACT_SPAR_START,
    ACT_DEST_RETURN, ACT_DEST_FISH, ACT_DEST_TILE, ACT_SITE_SELECT,
    ACT_SITE_START, ACT_SITE_CLAIM, ACT_TALK_NEXT, ACT_TALK_SKIP,
    ACT_MOVIE_PANEL, ACT_MOVIE_START, ACT_RECIPES, ACT_BOOK_SELECT,
    ACT_SELL_MODE, ACT_SALE_OPEN, ACT_SALE_DELTA, ACT_SALE_ALL, ACT_SALE_CONFIRM, ACT_KAREN,
    ACT_TRAY_SCROLL, ACT_SKIP_BUILD, ACT_UPGRADE_PANEL, ACT_UPGRADE, ACT_BUILDER,
    ACT_START_ALL, ACT_COLLECT_ALL, ACT_PLANT_CONFIRM, ACT_PLANT_DELTA,
    ACT_BOOST_5, ACT_BOOST_10, ACT_DISCARD_BATCH,
    ACT_BEACH_PANEL, ACT_BEACH_START, ACT_BEACH_CLAIM, ACT_LARRY_CLAIM, ACT_GYM_SITE,
    ACT_FILMS, ACT_PLAY_FILM, ACT_SCHOOL_PANEL, ACT_CLASS_SELECT, ACT_CLASS_GUEST,
    ACT_CLASS_START, ACT_CLASS_CLAIM, ACT_PUFF_CLAIM, ACT_LAB_PANEL, ACT_LAB_START, ACT_LAB_CLAIM,
    ACT_LAB_SELL, ACT_TURN_BACK, ACT_WORKSHOP, ACT_MARKET_BUY, ACT_HARVEST_TREE,
    ACT_POLICE, ACT_POLICE_CLAIM, ACT_POLICE_RENT,
    ACT_PANTRY_PAGE, ACT_BOOK_PAGE, ACT_BOOK_LINK, ACT_BOOK_BACK, ACT_KELP_CLAIM,
    ACT_TIKI_PANEL, ACT_TIKI_VISIT, ACT_TIKI_START, ACT_TIKI_RETURN, ACT_TIKI_CLAIM, ACT_TIKI_MEET,
    ACT_GARY, ACT_LEASH_PANEL, ACT_LEASH_START, ACT_LEASH_CLAIM, ACT_TIKI_CHOOSE,
    ACT_FIELD_JELLY, ACT_LAGOON_PANEL, ACT_DAILY, ACT_DAILY_CLAIM,
    ACT_OUTING_PANEL, ACT_OUTING_START, ACT_OUTING_CLAIM,
    ACT_FINDS, ACT_LOCATE_FIND, ACT_CLAIM_FIND, ACT_ADD_FREEZER,
    ACT_STASH_PANEL, ACT_STASH_START, ACT_STASH_CLAIM,
    ACT_CRITIC_PANEL, ACT_CRITIC_START, ACT_CRITIC_CLAIM,
    ACT_STORE_DECOR, ACT_RESTORE_DECOR, ACT_STORAGE_PAGE,
    ACT_REQUEST_NEXT, ACT_REQUEST_ACCEPT, ACT_REQUEST_CANCEL, ACT_REQUEST_CLAIM,
    ACT_GIFT_TRAY, ACT_GIFT_FIND, ACT_GIFT_DRAG, ACT_GIFT_SLOT, ACT_FLOWER_STATION,
    ACT_MUSEUM, ACT_WELCOME_NEPTUNE, ACT_VISIT_MUSEUM, ACT_MUSEUM_CLAIM,
    ACT_COOKOFF, ACT_COOKOFF_START, ACT_COOKOFF_CLAIM,
    ACT_PASSPORT, ACT_STAMP_SELECT, ACT_STAMP_CLAIM, ACT_STAMP_RECIPE,
    ACT_ALLOWANCE, ACT_ALLOWANCE_START, ACT_ALLOWANCE_CLAIM, ACT_ALLOWANCE_LINE,
    ACT_WELCOME_GENE, ACT_RETRY_SAVE, ACT_DISCARD_QUIT, ACT_DISCARD_SWITCH,
    ACT_CITY_PICK, ACT_BRUSH, ACT_BRUSH_APPLY,
    ACT_FIND_ADDRESS, ACT_FOLLOW, ACT_HOUSES, ACT_HOUSE_BUILD, ACT_HOUSE_SELECT,
    ACT_HOUSE_PAGE, ACT_HOUSE_RENT, ACT_HOUSE_MOVE, ACT_HOUSE_VIEW, ACT_HOUSE_FOLLOW, ACT_CIVILIAN,
    ACT_CITY, ACT_CITY_TAB, ACT_CITY_PAGE, ACT_CITY_FILTER, ACT_CITY_DISH, ACT_CITY_DINER,
    ACT_CITY_HOME, ACT_CITY_SHOP, ACT_CITY_LOCATIONS, ACT_BRANCH_BUILD, ACT_BRANCH_FIND, ACT_BRANCH_MOVE,
    ACT_BRANCH_WELCOME, ACT_BRANCH_FINISH, ACT_BRANCH_PICKUP, ACT_BRANCH_BUILDER,
    ACT_COUNTER, ACT_COUNTER_STOCK, ACT_COUNTER_WITHDRAW, ACT_COUNTER_DELTA, ACT_COUNTER_CONFIRM,
    ACT_GIFT_EXPANSION, ACT_GIFT_MOVE, ACT_GIFT_PAGE, ACT_FIND_POT, ACT_GARDEN_PAGE,
    ACT_FESTIVAL_ACCEPT, ACT_FESTIVAL_LOG, ACT_FESTIVAL_STOP, ACT_FESTIVAL_CANCEL,
    ACT_FESTIVAL_CLAIM, ACT_FESTIVAL_STORAGE,
    ACT_PENNANT_MOVE, ACT_PENNANT_STORE, ACT_PENNANT_RESTORE,
    ACT_SEASON_SHEET,
    ACT_SEASON, ACT_SEASON_START, ACT_SEASON_CLAIM, ACT_SEASON_REWARD, ACT_SEASON_PLACE,
    ACT_SEASON_FIND, ACT_SEASON_LAUNCH, ACT_SEASON_STORAGE, ACT_STAN,
    ACT_SNOW, ACT_SNOW_START, ACT_SNOW_CLAIM, ACT_SNOW_PICK, ACT_SNOW_FIGHT,
    ACT_SNOW_PLACE, ACT_FORT_STORE, ACT_FORT_RENT,
    ACT_OUTFITS, ACT_WEAR, ACT_TUXEDO_PANEL, ACT_TUXEDO_START, ACT_TUXEDO_CLAIM,
    ACT_OUTFIT_JOB, ACT_OUTFIT_JOB_START, ACT_OUTFIT_JOB_CLAIM
} ActionType;
enum { CITY_GROWTH, CITY_DEMAND, CITY_SHOPS, CITY_PROJECTS, CITY_TABS, CITY_ROWS = 4 };
enum { PROJECT_MENU, PROJECT_LOG, PROJECT_CANCEL };
const char *gene_review(int edition);
#define CRITIC_TASK "Inspect the Krusty Krab"
const char *critic_verdict(int visit);
enum { ORCHARD_PAGE = 7, STORAGE_PAGE, GIFT_PAGE, HOMES_PAGE, STORED_PER_PAGE = 6 };
enum { HOUSE_PAGE_SIZE = 4 };
enum { PLOTS_PER_PAGE = 24, UNPAGED_POTS = 36 };
typedef struct { int ready, full, empty, next_ticks; } GardenStatus;
typedef struct { int index, pages, first, end; } GardenPage;

// Use the same half-open range of ordinals for cards, Next and pickups.
static inline GardenPage garden_page(int plots, int index)
{
    if (plots <= 0) return (GardenPage){0};
    int pages = 1+(plots-1)/PLOTS_PER_PAGE;
    if (index < 0) index = 0;
    if (index >= pages) index = pages-1;
    int first = index*PLOTS_PER_PAGE;
    return (GardenPage){index,pages,first,plots-first > PLOTS_PER_PAGE ? first+PLOTS_PER_PAGE : plots};
}

// Keep the original three rows through pot 36. Larger groups use the
// Seed Shop's two-row pages, including the first 24 pots.
static inline GardenPage planting_page(Station station, int slots, int index)
{
    if (station == FARM || (station == POTS && slots > UNPAGED_POTS)) return garden_page(slots,index);
    return (GardenPage){0,slots > 0,0,slots};
}

enum { ALLOWANCE_LINES = 4, ALLOWANCE_TILL_OPEN = 28 };
static inline AudioCue allowance_reaction(int line)
{
    return line == 1 ? CUE_KRABS_LAUGH : line == 2 ? CUE_PEARL_HEY : CUE_TAP;
}
enum { KELP_PAGE = 6, REQUEST_PAGE }; // Page 5 stays reserved for Goo Lagoon even before its sign opens.
// Overflow reserves the book's thirteenth row for controls and uses six pantry columns.
enum { BOOK_PAGED = FOOD_COUNT > 26, PANTRY_CAPACITY = 28, PRODUCTS_PER_PAGE = 24,
       PANTRY_JAR = FOOD_COUNT, PANTRY_PARTS, PANTRY_WOOD, PANTRY_ITEMS };
int pantry_items(const FirstDay *day, int items[PANTRY_ITEMS]);
typedef struct { ActionType type; int value; } Action;

typedef struct {
    CityId location; // Physical building that opened this review.
    int index, serial, food, count, maximum;
    bool withdraw;
    int pantry, available, stocked, claimed, total, customers;
    unsigned story_wishes;
    CounterPortion orders[COUNTER_SIZE]; // A new diner can replace one who just left.
} CounterReview;

typedef struct { int xp; unsigned slots; } LevelProgress;

// All three supplied eating clips run for 50 frames at 30 Hz.
enum { MEAL_TICKS = 50, MEAL_REWARD_TICK = 20, SIP_TICK = 5, CLARINET_TICKS = 3*SIM_HZ,
       CELEBRATION_TICKS = 54, PARADE_PHRASE = 6*SIM_HZ, DRUM_CYCLE = 56, DRUM_PHRASE = 4*DRUM_CYCLE };
enum { GROOM_STROLL = 8*SIM_HZ, GROOM_TICKS = 2*SIM_HZ }; // Squilliam walks, then looks into his mirror.
enum { GIFT_TICKS = 90, GIFT_CATCH = 10, SPRITZ_TICK = 29 };
enum { CAKE_TOSS_TICKS = 10, CAKE_BURST_TICKS = CAKE_TOSS_TICKS + 36 };
typedef struct { int food, left; Vector2 from; } GiftReaction;
typedef struct {
    int food, left;
    Vector2 from;
    Payout paid;
    bool celebrate;
} Meal;

typedef struct {
    Vector2 step;
    float distance, speed, weight;
} Gait;

typedef enum { DEST_BROWSE, DEST_BUILD, DEST_PLACE, DEST_INSPECT, DEST_FISH, DEST_BEACH,
               DEST_TIKI } DestinationMode;
typedef struct {
    TownCamera views[DESTINATION_COUNT];
    int map;
    DestinationMode mode;
    int selected; // also the moving object in DEST_PLACE; -1 for a new purchase
    int kind;
    bool pinned, grid;
    int flipped;
    Cell pin;
} DestinationEditor;

static inline Vector2 carried_meal(Vector2 pointer, bool left)
{
    Rectangle view = view_bounds();
    bool flip = pointer.x > view.x + view.width - 110 || (left && pointer.x > view.x + 110);
    return (Vector2){pointer.x + (flip ? -59 : 59), pointer.y-39};
}

typedef struct {
    Town town;
    FirstDay day;
    City *city; // Borrowed from the platform session. Game snapshots never free this.
    CityId branch_selected, branch_moving;
    CityId pennant_selected, pennant_moving;
    CounterReview counter;
    bool branch_preview;
    Station branch_station;
    int branch_number; // Address quoted in the preview, including for a new site.
    CityId house_moving, house_hover, house_selected, house_follow, house_press;
    bool fish_hover, rent_press;
    float house_highlight;
    size_t house_page;
    bool house_from_list;
    CityId drag_fish;
    uint64_t drag_offer;
    // The pointer gesture owns this snapshot, including full and visiting fish.
    struct { CityId fish; uint64_t offer; } *drag_wishes;
    size_t drag_wish_count;
    unsigned long long drag_started;
    Mode mode;
    Station station;
    int slot, production_index, construction_lot;
    int garden_page; // Seed Shop or Manage pots; retained while reviewing a purchase or pickup.
    struct {
        int serial, food, index, slot, slots, count, maximum, balance;
        CityId shop; // Manage pots can open at several addresses with the same Story index.
        PlotMask empty; // Bit per plot or pot ordinal, independent of the job slot IDs.
    } planting;
    int plot_number, plot_cost; // Build quote for a new plot; moves are free.
    int pot_offer; // Exact lot quoted before placement, including the free pots.
    int tree_kind, tree_slot; // Kind and next purchase index selected in Orchard.
    int full_slot, full_food;
    Panel full_return;
    bool fast, leave, launch, new_game, erase_save;
    unsigned arrivals; // bit per resident awaiting a saved move-in cinematic
    unsigned pending_finds; // Announce new arrivals once the map is visible.
    BranchSites pending_branch_open; // One notice per address, after higher-priority Story messages.
    int counter_meals;
    bool counter_festival;
    Payout counter_rewards; // Combine live pickups until the HUD can show them.
    Panel finds_return;
    int pending_talk, talk_pause;
    int snow_pick; // First fighter's resident number plus one; zero before selection.
    int replay; // selected film + 1, consumed by the platform loop
    unsigned films_available;
    Panel films_return;
    Panel lab_return;
    int move_page, build_page, quest_page;
    int gift_page[2]; // Flower and Perfume columns, retained through City > Expansion.
    TownRequest request_offer; // Frozen journal preview; rechecked on acceptance.
    int storage_page, restore_lot; // Lot or prize being placed from storage, zero outside that preview.
    bool season_prop; // The building of an event is being placed for the first time.
    int worker, party_ticks, decor_index, sky_ticks;
    int local_date; // YYYYMMDD, or 0 when the system calendar is unavailable.
    int class_kind, class_guests;
    unsigned long long lesson_start;
    unsigned lesson_seed;
    bool spar_preview;
    bool movie_preview, stash_preview, critic_preview, tuxedo_preview;
    int outfit_job; // Row of outfit_job_defs + 1 in the job panel, or zero.
    Panel work_return, outing_return, museum_return, event_return;
    int allowance_line;
    unsigned long long allowance_start; // Live tick of this line, including a replay.
    int spar_ticks;
    bool poster_flipped;
    Encounters encounters;
    int police_grin, police_cooldown;
    bool police_near;
    int fisher; // initiating resident for the current fishing panel
    int field_jelly; // One-based wild swimmer, or zero for the general fishing menu.
    unsigned long long field_tap;
    unsigned long long field_launch[TRIP_COUNT], field_kick[TRIP_COUNT];
    unsigned long long field_return[FIELD_SWIMMERS]; // Live tick when a new bell can drift in.
    Vector2 field_aim, field_spot[TRIP_COUNT]; // Preferred clearing, in meadow grid units.
    DestinationEditor destination;
    int tiki_guest;
    unsigned long long tiki_start, canoe_launch;
    SaveSlot saves[SAVE_COUNT];
    int town_slot;
    char new_name[NAME_SIZE];
    Mode next_mode;
    Meal meals[RESIDENT_COUNT];
    int celebration_left[RESIDENT_COUNT];
    int clarinet_left, parade_ticks, lift_ticks, drum_ticks;
    unsigned long long bot_start[BOT_BLUE-BOT_RED+1];
    Mood moods[RESIDENT_COUNT];
    JellySchool jellies;
    Cell neighbors[RESIDENT_COUNT];
    Walker walkers[RESIDENT_COUNT];
    CoinDash coin;
    GaryState gary;
    Winter winter; // Filled by the winter event, drawn in Story towns only.
    Snowballs snowballs;
    int companion; // Selected leash outing.
    float jelly_side; // Smoothly swing the tethered jellyfish through turns.
    bool jelly_tethered;
    int jelly_release;
    Vector2 jelly_departure;
    Gait gait[RESIDENT_COUNT];
    unsigned walk_seed;
    unsigned lagoon_seed;
    int lagoon_delay; // Live walking ticks at home before another outing.
    int lagoon_walker; // One-based casual candidate, still available for assignments.
    int beach_blocked; // Time the assigned crew spent waiting for a route.
    int drag_food, focus_who, find_index, tray_scroll;
    int following; // Resident + 1. Camera only; never holds the walker for interaction.
    bool gift_tray;
    int gift_serial, gift_focus; // Delivery count when the drag began; selected product.
    GiftReaction receiving[RESIDENT_COUNT];
    float focus_left, find_left;
    bool focus_hint, activity_open;
    Rectangle activity_box; // Screen-space hit area, pinned until this selection ends.
    Pickups pickups;
    Payout level_bonus;
    unsigned level_slots; // Newly available station cards in the current banner.
    int level_first, passport_level;
    int stamp_level;
    uint64_t stamp_start;
    bool passport_book, passport_return;
    Panel house_return;
    struct {
        Panel parent;
        int tab, filter, dish, project, project_serial;
        size_t page, dish_page;
    } overview;
    int level_ticks;
    int discovery, discovery_ticks;
    int new_outfit; // Outfit + 1 on the discovery board, or zero for a recipe.
    int special_wish; // Resident + 1 whose outfit's wish is on that board, or zero.
    uint32_t wishes_seen; // Same outfit owner bits as OUTF.
    uint32_t outfits_seen; // Announced, or owned already when the town was opened.
    int wardrobe; // Resident whose outfits are shown.
    int book_product, sale_food, sale_quantity, sale_stock;
    int pantry_page, book_page, book_depth, book_history[FOOD_COUNT];
    bool selling;
    int talk_scene, talk_index;
    Panel talk_return;
    int speech;
    int parcel; // Selected sector on the land map, or -1.
    bool land_selected;
    Cell land_plot; // Signed parcel coordinate, including (-1,-1).
    CityQuote land_quote;
    Cell clear_cell;
    int clear_part;
    Kind clear_kind;
    bool locate_scenery;
    struct {
        ClearingJob items[CLEAR_JOB_COUNT];
        int count, cost;
        bool full;
    } brush;
    struct {
        CakeArea area;
        TownCamera previous;
        bool preview, impact;
        unsigned long long until; // Cosmetic only; the transaction finishes on confirmation.
    } cake;
    SimClock clock;
    // Clip origins for new placements only. Construction owns all deadlines.
    struct { CityId id; unsigned long long tick; } site_entry[TOWN_WORK_LIMIT];
    TownCamera camera;
    Panel panel;
    Panel save_return; // Restore the exact view if a failed quit or switch is canceled.
    bool save_switch, confirm_discard;
    Panel sound_return;
    bool fullscreen;
    int display_width, display_height; // Current render size in pixels.
    bool toggle_fullscreen; // Request consumed by the platform loop.
    AudioSettings sound;
    bool sound_unsaved, retry_sound;
    AudioCue cue;
    int order_quiet; // Live ticks until another finished order may ring.
    Tool tool;
    int tab, selected, moving, hovered; // -1 means no object.
    int season_sheet; // Open sheet of the Seasons tab.
    Object preview;
    int preview_flipped; // Quarter turns; plain props alternate between 0 and 1.
    Cell hover_cell;
    bool pinned, erasing, grid, bubbles, over_world;
    Vector2 pointer;
    Action pressed_action;
    int pressed_slots, pressed_next; // Recheck the planting destination on release.
    Vector2 review_at;
    Panel review_panel;
    float review_repeat; // Guard against clicking through a planting panel change.
    bool pressed, panning, painting, batch_shift, stroke_cell;
    Vector2 press_at, last_pointer;
    Cell last_cell;
    union {
        Town history[16]; // Sandbox transactions
        unsigned char road_history[16][ROAD_BYTES]; // Story strokes must never roll back the economy
    };
    int history_count;
    size_t road_marks[16]; // Offsets into the active city's signed road edits.
    bool dirty, quit;
    char message[128];
    float message_time;
    SoundNotice sound_notice;
    int storage_gifts; // Automatic deliveries counted by the current message.
    bool pending_season_greeting;
} Game;

// Show active time left at the current speed. A negative assignment is
// still walking; target zero denotes a house with no builder option.
static inline int site_eta(const Game *g, int ticks, int target)
{
    int rate = g->fast ? 20 : 1;
    if (target > 0 && g->day.builder == target) rate *= 2;
    return ticks > 0 ? 1+(ticks-1)/rate : 0;
}

static inline int lot_eta(const Game *g, int lot)
{
    return site_eta(g,g->day.construction[lot],lot+1);
}

static inline bool story_save_conflict(const Game *g)
{
    return g->mode == STORY && city_slot_conflict(g->city);
}

static inline bool cake_airborne(const Game *g)
{
    return g->cake.until > g->clock.ticks + (CAKE_BURST_TICKS - CAKE_TOSS_TICKS);
}

static inline bool review_planting(const Game *g)
{
    if (g->station == POTS) return day_slots(&g->day,POTS) > POT_COUNT;
    return g->station == FARM && (g->day.city_plots > 0 || day_slots(&g->day,FARM) > PLOT_COUNT);
}

// Garden numbers follow purchase order across moves, unlike the job slot IDs.
static inline int garden_number(const Game *g, int index)
{
    int number = 1;
    for (int i = 0; i < index; ++i) number += g->town.objects[i].kind == GARDEN;
    return number;
}

static inline int pot_number(const Game *g, int index)
{
    if (index < 0 || index >= g->town.count) return 0;
    Object o = g->town.objects[index];
    return o.kind == FLOWER_POT ? day_pot_at(&g->day,(Cell){o.x,o.y})+1 : 0;
}

static inline PlotMask planting_mask(const FirstDay *day, Station station)
{
    _Static_assert(PLOT_COUNT+CITY_PLOTS <= PLOT_MASK_BITS && (int)POT_LIMIT <= PLOT_MASK_BITS,
                   "Extend planting mask");
    PlotMask empty = {0};
    int count = day_slots(day,station);
    for (int i = 0; i < count; ++i)
        if (day->kitchen.jobs[job_slot(station,i)].food < 0)
            plot_mask_set(&empty,i,true);
    return empty;
}

// Low 64 ordinals only. A planting confirmation must compare the whole mask.
static inline uint64_t empty_planting_slots(const FirstDay *day, Station station)
{
    return planting_mask(day,station).words[0];
}

GardenStatus garden_status(const Game *g, int page);
bool planting_current(const Game *g);
int planting_room(const Game *g, int food);

static inline bool pot_offer_current(const Game *g)
{
    return city_pot_available(g->city,&g->day,g->pot_offer) &&
           g->day.kitchen.coins >= lot_prices[g->pot_offer];
}

static inline bool plot_offer_current(const Game *g)
{
    return g->plot_number == day_slots(&g->day,FARM)+1 &&
           g->plot_number <= city_plot_limit(g->city,&g->day) &&
           g->plot_cost > 0 && g->plot_cost == city_plot_price(g->city,&g->day) &&
           g->plot_cost <= g->day.kitchen.coins;
}

static inline bool tree_available(const Game *g, int kind, int slot)
{
    const FirstDay *d = &g->day;
    return orchard_kind(kind) && (!g->city || city_story(g->city) == d) &&
           slot >= 0 && slot < city_orchard_capacity(g->city,d) &&
           day_trees(d,kind) < city_tree_limit(g->city,d,kind) &&
           d->kitchen.coins >= tree_defs[kind-APPLE_TREE].price;
}

static inline bool tree_offer_current(const Game *g)
{
    return g->preview.kind == g->tree_kind && g->tree_slot == day_trees(&g->day,-1) &&
           tree_available(g,g->tree_kind,g->tree_slot);
}

static inline bool branch_preview_current(const Game *g)
{
    Station s = g->branch_station;
    int number = g->branch_number;
    if (!g->branch_preview || city_story(g->city) != &g->day || !branch_price(s) ||
        g->preview.kind != chain_kind(s) || number < 2 || number > BRANCH_LIMIT) return false;
    if (g->branch_moving) {
        const CityBranch *b = city_numbered(g->city,s,number);
        return b && b->id == g->branch_moving;
    }
    return number == city_locations(g->city,s,true)+1 && g->day.kitchen.coins >= branch_price(s);
}

// Enter sends zero and pot offers use positive values. Bind a checkmark
// click to the shop number and distinguish a free move from a purchase.
static inline int branch_confirm_value(const Game *g)
{
    return -2*branch_target(g->branch_station,g->branch_number)-(g->branch_moving != 0);
}

// The recording starts at the same cue on each entry. Production speed
// never changes elapsed audio time or the beat of the singers' animation.
enum { TIKI_LOOP_SECONDS = 96 };
static inline float tiki_seconds(const Game *g)
{
    unsigned long long ticks = g->clock.ticks-g->tiki_start;
    return (float)((ticks % (TIKI_LOOP_SECONDS*SIM_HZ)+g->clock.remainder)/SIM_HZ);
}

// Walking and the stationary portion of each original RobotMinion routine
// share the same active clock. Production speed only shortens the assignment.
static inline int bot_performance_frame(const Game *g, int who)
{
    if (!is_bot(who) || g->day.work[who].phase != WORK_OUTSIDE) return -1;
    int pose = who == BOT_RED ? 240 : who == BOT_GREEN ? 60 : 90;
    unsigned long long elapsed = g->clock.ticks - g->bot_start[who-BOT_RED];
    int frame = (int)(elapsed % (3*SIM_HZ+pose)) - 3*SIM_HZ;
    return frame < 0 ? -1 : frame;
}

enum { MAP_SIDE = TOWN_SIZE / DAY_EDGE, MAP_PARCELS = MAP_SIDE * MAP_SIDE };
static inline bool placement_needs_work(const Game *g)
{
    if (g->mode != STORY || g->moving >= 0 || g->house_moving || g->restore_lot) return false;
    if (g->branch_preview) return !g->branch_moving;
    if (civilian_house_kind(g->preview.kind)) return true;
    for (int i = 0; i < FIRST_CITY_POT; ++i)
        if (lot_kinds[i] == g->preview.kind) return build_ticks(i) > 0;
    return false;
}

static inline int construction_site(const Game *g, int kind)
{
    if (g->mode == STORY)
        for (int lot = 0; lot < FIRST_CITY_POT; ++lot)
            if (g->day.construction[lot] && lot_kinds[lot] == kind) return lot;
    return -1;
}
static inline Cell parcel_origin(int id)
{
    return (Cell){(id % MAP_SIDE) * DAY_EDGE, (id / MAP_SIDE) * DAY_EDGE};
}

// All screen positions below are in design units. Use the same layout for hits and drawing.
Action menus(const Game *game, const Art *art, bool draw);
void restaurant_queue_openings(Game *game, BranchSites before);
const char *branch_capacity_label(Station station);
const char *garden_goal(const Game *g);
bool film_unlocked(const FirstDay *day, int movie);
LevelProgress level_progress(const FirstDay *day);
void level_feedback(Game *g, LevelProgress before);
void tray_scroll_by(Game *g, int rows);
void tray_reveal(Game *g, int food);
void pin_activity_popup(Game *game);
const char *meal_hint(int food);
int available_slot(const Game *game);
// Pantry and recipe book: a whole ripe harvest for lemons/limes, a station batch otherwise.
bool story_product_fits(const Game *g, int food);
int story_pot_target(const Game *g, int food); // Zero-based ordinal, -1 if no pot is placed.
int selected_counter(const Game *game); // Counter ID, or zero outside an eligible kitchen.
bool counter_over_limit(const Game *game, int food);
bool counter_review_current(const Game *game);
void pickup_begin(Game *g, int food, int coins, int xp);
void pickup_reward(Game *g, Vector2 origin, Payout paid);
void draw_meal(const Game *g, const Art *art, int who, Rectangle body);
void draw_receiving(const Game *g, const Art *art, int who, Rectangle body);
void draw_celebration(const Game *g, const Art *art, int who, Rectangle body, Color tint);
void animate_steps(Game *g, int ticks);
void snow_step(Game *g);
bool snow_busy(const Game *g, int who);
float snow_spot_cost(const Game *g, int kind, Cell c);
void pose_snowballs(const Game *g, const Art *art);
Rectangle snow_shake(const Game *g, int kind, Rectangle box);
void draw_house_snow(const Art *art, int kind, int facing, Rectangle box);
unsigned snow_ahead(const Game *g, float depth);
void draw_snowballs(const Game *g, const Art *art, unsigned mask);
float snow_duck(const Game *g, int who);
void draw_struck(const Thrower *t, Vector2 foot, float height, float scale);
void rig_mood(const Game *g, int who, const RigData *rig, RigMatrix *pose);
void rig_cook(const RigData *rig, RigMatrix *pose, int who, float frame);
static inline float chef_frame(const Game *g, int who)
{
    return (g->clock.ticks + (who == NEPTUNE ? 32 : 0))%64 + (float)g->clock.remainder;
}
static inline float allowance_frame(const Game *g)
{
    return (float)(g->clock.ticks-g->allowance_start+g->clock.remainder);
}
void rig_receive(const RigData *rig, RigMatrix *pose, int who, float frame, bool perfume);
void pose_actors(const Game *g, const Art *art);
void draw_actor(const Art *art, int slot, Rectangle box, bool left, Color tint);
void draw_actor_layer(const Art *art, int slot, Rectangle box, bool left, Color tint);
Vector2 actor_anchor(const Art *art, int who, Rectangle box, bool left);
float actor_scale(int who, Rectangle box); // Street pixels at 100% zoom to pixels in this box
Rectangle gary_box(const Game *g);
Vector2 gary_anchor(const Art *art, Rectangle box, bool left);
void draw_gary(const Art *art, Rectangle box, bool left, Color tint);
void draw_gary_layer(const Art *art, Rectangle box, bool left, Color tint);
// An event in the street: its calendar, its scenes, Stan and his shooter (story_season.c).
void season_opened(Game *g);
void season_live(Game *g, int ticks, bool waiting);
void season_action(Game *g, Action action);
void story_place_snow(Game *g, int kind);
bool snow_pay_waiting(const FirstDay *day);
bool snow_can_send(const Game *g, int who);
bool season_became_ready(const FirstDay *before, const FirstDay *now);
bool season_gift_ready(const Game *g); // A reward on the track can be claimed.
const char *season_busy(const Game *g, int who); // Why someone on a job of the event can't start another, or NULL
// Stan and the snow. Pass his box and winter.left to draw_stan().
Rectangle stan_box(const Game *g);
void draw_stan(const Art *art, Rectangle box, bool left, Color tint);
void draw_stan_layer(const Art *art, Rectangle box, bool left, Color tint);
void draw_bottle(const Game *g, const Art *art, Rectangle shooter, int facing);
void draw_snow(const Game *g, const Art *art);
void pose_winter(const Game *g, const Art *art);
void site_started(Game *g, CityId id);
int site_poses(const Game *g, SitePose out[TOWN_WORK_LIMIT]);
void draw_site_worker(const Art *art, int index, Vector2 feet, float zoom, bool mask);
void gary_reset(Game *g);
void gary_join_walk(Game *g);
void gary_step(Game *g);
void gary_layout_changed(Game *g);
bool gary_wait(const Game *g);
void gary_greet(Game *g);
void companion_step(Game *g, int ticks);
void draw_companion(const Game *g, const Art *art, Rectangle body);
void draw_released_jelly(const Game *g);
void draw_sparring(const Game *g, const Art *art);
Vector2 carry_grip(const Game *g, int who);
void draw_routine(const Game *g, const Art *art, int who, Rectangle box, Color tint);
void draw_school_trip(const Game *g,const Art *art);
typedef struct {
    float time, steer, jolt, puff; // seconds, signed steering and recoil, 0..1 inflation
    float a, b, da, db; // position and unit heading on the course
    float impact; // seconds after contact, or -1
} LessonPose;
LessonPose lesson_pose(const Game *g);
void draw_seated(const Art *art, int slot, Vector2 seat, float scale, bool left, bool mask);
void draw_course(const Game *g, Object o, int size, int flipped, bool preview);
Vector2 school_base(const Game *g, Object o, int size, int flipped);
int campus_size(const Game *g, Object o, int flipped);
void lesson_preview(const Game *g,const Art *art,Rectangle box);
void routine_preview(const Game *g, const Art *art, int who, Rectangle box);
Vector2 spar_center(const Game *g);
bool spar_position(const Game *g, Vector2 *out);
void draw_karate_preview(const Game *g, const Art *art, bool pair);
void draw_clarinet(const Game *g, const Art *art, Rectangle box, Color tint, bool preview);
float rock_lift(const Game *g);
void draw_lift(const Game *g, const Art *art, Rectangle box, Color tint, bool preview);
static inline float meal_frame(const Game *g, int who)
{
    return MEAL_TICKS - g->meals[who].left + (float)g->clock.remainder;
}
static inline float celebration_frame(const Game *g, int who)
{
    return CELEBRATION_TICKS - g->celebration_left[who] + (float)g->clock.remainder;
}
// Six mallet contacts in the 56-frame WalkDrum clip.
extern const int drum_contact_ticks[6];
static inline bool enjoying_meal(const Game *g, int who)
{
    return g->meals[who].left > 0 || g->celebration_left[who] > 0;
}
static inline float gift_frame(const Game *g, int who)
{
    return GIFT_TICKS - g->receiving[who].left + (float)g->clock.remainder;
}
static inline bool reacting(const Game *g, int who)
{
    return enjoying_meal(g,who) || g->receiving[who].left > 0;
}
bool can_store_decor(const Game *g, int lot);
bool allowance_available(const Game *g, int who);
Rectangle resident_box(const Game *g, int who);
Rectangle object_box(const Game *g, const Art *art, Object object, int flipped);
const Image *object_mask(const Game *g, const Art *art, Object object, int facing);
Vector2 building_door(Object house, int facing);
void walk_reset(Game *g);
void walk_layout_changed(Game *g, int changed_kind);
void walk_home_arrival(Game *g, int who);
void walk_step(Game *g, int ticks);
void walk_steps_from(Game *g, int offset, int ticks);
void snow_walk(Game *g, int offset, bool resume, bool busy[RESIDENT_COUNT]);
bool snow_stride(Game *g, int who, int duration);
bool coin_start(Game *g, unsigned seed);
bool rivalry_start(Game *g);
bool walk_can_retreat(const Game *g);
bool walk_retreat(Game *g);
void draw_coin(const Game *g, const Art *art);
Vector2 fishing_target(const Game *g, int trip);
void mood_step(Game *g, int ticks);
void jelly_step(Game *g, int ticks);
int ambient_jelly_limit(const Game *g);
void encounter_step(Game *g, int ticks);
void encounter_greet(Game *g, int who);
bool encounter_holds(const Game *g, int who);
bool encounter_annoyed(const Game *g, int who);
bool encounter_napping(const Game *g, int who);
bool encounter_left(const Game *g, int who);
bool encounter_pajamas(const Game *g);
bool net_mishap(const Game *g);
static inline float mishap_frame(const Game *g)
{
    return COMPLAINT_TICKS_LIVE-g->encounters.left+(float)g->clock.remainder;
}
void bubble_invite(Game *g);
bool bubble_rider(const Game *g, int who);
Rectangle bubble_lift(const Game *g, int who, Rectangle ground);
bool bubble_left(const Game *g);
void draw_giant_bubble(const Game *g, const Art *art);
bool street_reaction(const Game *g, int who);
void draw_encounter_props(const Game *g, const Art *art);
void draw_encounters(const Game *g, const Art *art);
static inline bool resident_available(const Game *g, int who)
{
    return day_present(&g->day,who) && !day_away(&g->day,who) && !g->walkers[who].sign_wait &&
           g->day.visits[who] <= 0 &&
           g->walkers[who].phase != ENTER_HOUSE && g->walkers[who].phase != EXIT_HOUSE;
}
// A job of an event starts its clock at once. They still walk home, and are only indoors
// once they have reached their door. Nobody can stop them on the way.
static inline bool heading_home(const Game *g, int who)
{
    return day_present(&g->day,who) && season_task(&g->day,who) && !g->walkers[who].at_work &&
           day_job(&g->day,who).phase == WORK_INSIDE;
}
static inline bool resident_outside(const Game *g, int who)
{
    return resident_available(g,who) || (heading_home(g,who) &&
           g->walkers[who].phase != ENTER_HOUSE && g->walkers[who].phase != EXIT_HOUSE);
}
// The daily and holiday parades use the clarinet. Swagger keeps its walk even after a change of clothes.
static inline bool parading(const Game *g, int who)
{
    return who == SQUIDWARD && day_job(&g->day,who).phase == WORK_OUTSIDE &&
           !snow_job(&g->day,who).phase && day_outfit_job(&g->day,who) < 0;
}
static inline bool judy_returned(const Game *g)
{
    return g->day.museum_visit && g->day.work[JUDY].phase == WORK_READY &&
           g->walkers[JUDY].venue != MUSEUM_LOT+1 && !g->walkers[JUDY].at_work;
}
static inline bool critic_returned(const Game *g)
{
    return g->day.critic.phase == CRITIC_READY && g->walkers[GENE].venue != -1 && !g->walkers[GENE].at_work;
}
static inline unsigned request_guests(const Game *g)
{
    unsigned outside = 0;
    for (int i = 0; i < RESIDENT_COUNT; ++i)
        if (resident_available(g,i) && !reacting(g,i)) outside |= 1u << i;
    return outside;
}
static inline bool lagoon_tray(const Game *g)
{
    return g->panel == DESTINATION_PANEL && g->destination.map == LAGOON &&
           g->destination.mode == DEST_BROWSE && !g->destination.grid;
}
static inline bool showing_gifts(const Game *g)
{
    return g->gift_tray && !lagoon_tray(g) && day_built(&g->day,FLOWER_LOT);
}
// A start can precede the first walking tick. A canceled Fort visit can
// also have a short trip home after its saved job has already gone away.
static inline bool snow_assigned(const Game *g, int who)
{
    return (unsigned)who < RESIDENT_COUNT &&
           (g->walkers[who].snow.leg || (g->day.snow.step && snow_job(&g->day,who).ticks));
}
static inline bool gift_target(const Game *g, int who, int food)
{
    return (unsigned)who < RESIDENT_COUNT && gift_recipient(&g->day,food) == who &&
           !snow_assigned(g,who) &&
           !g->day.gifts[food-BOUQUET].cooldown && resident_available(g,who) && !reacting(g,who) &&
           !bubble_rider(g,who) &&
           !(who == SPONGEBOB && (g->day.work[SANDY].phase == WORK_SPAR || g->day.leash.ticks ||
                                  day_trip(&g->day,who) >= 0 || bubble_rider(g,g->encounters.rider-1)));
}
static inline bool meal_target(const Game *g, int who)
{
    if (g->panel == NO_PANEL) return resident_available(g,who) && !snow_assigned(g,who);
    return lagoon_tray(g) && g->day.lagoon.phase == LAGOON_STROLL && lagoon_busy(&g->day,who);
}
static inline uint64_t civilian_drag_offer(const Game *g, size_t index, const CityHome *h)
{
    if (g->drag_fish == h->fish) return g->drag_offer;
    if (!g->drag_wishes) return h->wish.offer;
    if (index >= g->drag_wish_count || g->drag_wishes[index].fish != h->fish) return 0;
    return g->drag_wishes[index].offer;
}
static inline bool civilian_match(const Game *g, size_t index, const CityHome *h)
{
    return g->drag_food == h->wish.food && civilian_hungry(h) &&
           h->wish.offer == civilian_drag_offer(g,index,h) && !civilian_reserved(&g->day,g->drag_food);
}
const char *civilian_drop_blocker(const Game *g, const CityHome *h, uint64_t offer);
static inline int shore_reaction(const Game *g)
{
    if (g->day.lagoon.phase != LAGOON_STROLL) return 0;
    int who = g->day.lagoon.visitor;
    Meal m = g->meals[who];
    if (who == SQUIDWARD) return m.left ? m.left+CLARINET_TICKS : g->clarinet_left;
    return m.left + (m.celebrate ? CELEBRATION_TICKS : g->celebration_left[who]);
}
// A wish may be on a narrow street behind a tall house. Lift the actual
// recipient into the interaction layer for both drawing and drop tests.
static inline bool resident_foreground(const Game *g, int who)
{
    if (snow_assigned(g,who)) return false;
    int trip = day_trip(&g->day,who);
    return (g->drag_food >= 0 && (day_hungry(&g->day,who) || gift_target(g,who,g->drag_food))) ||
            (who == PATRICK && g->day.builder > 0) ||
           (g->focus_left > 0 && g->focus_who == who) ||
            (trip >= 0 && g->day.trips[trip].ticks > 0) ||
            (who == PATRICK && g->day.work[who].phase == WORK_OUTSIDE) ||
            ((who == SANDY || who == SPONGEBOB) && g->day.work[SANDY].phase == WORK_SPAR) ||
             (who == SQUIDWARD && g->clarinet_left > 0) ||
             (who == SQUIDWARD && g->encounters.retreat) ||
             encounter_holds(g,who) || reacting(g,who);
}
static inline PlaceResult preview_result(const Game *g)
{
    if (g->mode == STORY && g->preview.kind == FESTIVAL_PENNANTS) {
        const CityPennant *p = city_pennant_by_id(g->city,g->pennant_moving);
        if (!p || p->placed != (g->pennant_selected != 0) || (p->placed && p->id != g->pennant_selected) ||
            g->moving >= 0 || g->branch_preview || g->house_moving || g->restore_lot ||
            city_story(g->city) != &g->day) return PLACE_INVALID;
        return city_pennant_check(g->city,&g->town,p->id,(Cell){g->preview.x,g->preview.y},g->preview_flipped);
    }
    if (g->mode == STORY && g->moving < 0 && orchard_kind(g->preview.kind) && !tree_offer_current(g))
        return PLACE_INVALID;
    if (g->mode == STORY && g->moving < 0 && g->preview.kind == FLOWER_POT && !pot_offer_current(g))
        return PLACE_INVALID;
    if (g->mode == STORY && g->branch_preview) {
        if (!branch_preview_current(g)) return PLACE_INVALID;
        return city_branch_check(g->city,&g->town,g->branch_station,(Cell){g->preview.x,g->preview.y},
                                 g->preview_flipped,g->branch_moving);
    }
    if (g->mode == STORY && civilian_house_kind(g->preview.kind))
        return city_house_check(g->city,&g->town,(Cell){g->preview.x,g->preview.y},
                                g->preview_flipped,g->house_moving);
    if (g->mode == STORY && g->city)
        return city_check_story(g->city,&g->town,g->preview,g->moving,g->preview_flipped);
    return g->mode == STORY ? day_check_facing(&g->day,&g->town,g->preview,g->moving,g->preview_flipped) :
           town_check_facing(&g->town,footprints,g->preview,g->moving,g->preview_flipped);
}
static inline bool street_layout(const Game *g)
{
    return g->city && (g->day.signed_layout || city_home_count(g->city));
}
static inline int sandbox_house_kind(const Town *town)
{
    unsigned houses = 0;
    for (int i = 0; i < town->count; ++i) houses += civilian_house_kind(town->objects[i].kind);
    return CIVILIAN_HOME+houses%CIVILIAN_STYLES;
}
static inline bool town_land(const Game *g, Cell c)
{
    if (g->mode != STORY) return town_inside(c);
    return town_inside(c) ? day_owned(&g->day,c) : city_owned(g->city,c);
}
void game_init(Game *game);
size_t decoration_count(const Game *g); // Everything in storage.
size_t stored_pennants(const Game *g);
size_t storage_cards(const Game *g); // Copies of a prize share a card.
int pennant_key(const Game *g, CityId id);
void editor_update(Game *game, const Art *art, float dt);
void editor_cancel_pointer(Game *game);
void editor_message(Game *game, const char *text);

void draw_landscape(const Game *game, const Art *art);
void draw_destination_land(const Game *g, const Art *art, int map, TownCamera camera);
float lagoon_position(const Game *g, bool *left, float *stride);
static inline bool meal_left(const Game *g, int who)
{
    bool left = g->walkers[who].left;
    if (lagoon_busy(&g->day,who)) lagoon_position(g,&left,NULL);
    return left;
}
// Distance in live ticks from the sign, positive on the town side. The
// street gets one last step, then the beach takes over at the same instant.
enum { SIGN_STEP = SIM_HZ, SHORE_STEPS = LAGOON_TRAVEL-SIGN_STEP };
static inline float lagoon_gate(const Game *g, int who)
{
    const LagoonTrip *trip = &g->day.lagoon;
    if (trip->visitor == who) {
        float left = trip->ticks-g->clock.remainder;
        if (trip->phase == LAGOON_ARRIVING) return left-SHORE_STEPS;
        if (trip->phase == LAGOON_RETURN) return SIGN_STEP-left;
    }
    if (beach_busy(&g->day,who)) {
        int wait = g->walkers[who].sign_wait;
        if (g->day.beach.travel == BEACH_APPROACH && wait)
            return SIGN_STEP-wait-g->clock.remainder;
        if (g->day.beach.travel > 0)
            return g->day.beach.travel-g->clock.remainder-(BEACH_TRAVEL-SIGN_STEP)-wait;
    }
    return -SHORE_STEPS;
}
float ticki_channel(float x);
Cell destination_preview(const Game *g);
const char *tiki_visit_blocker(const Game *g);
void draw_scenery(const Game *game, const Art *art);
void draw_town(const Game *game, const Art *art);
Rectangle ground_find_box(const Game *g, int kind);
void unload_outline(void);
int pick_object(const Game *game, const Art *art, Vector2 point);
int run_game(void);

#endif
