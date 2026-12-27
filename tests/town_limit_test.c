/* HEX-594, HEX-586, HEX-593: the menus of a town as large as it gets. The last plot,
 * trees, pot and shops are bought with clicks. Then every page of the garden, the pots
 * and the locations has to lead to its own growers and shops, and everything ripe needs
 * a pickup in the street. The last part reads the panels in a hidden window with the
 * game's fonts. Without a display CTest reports the test as skipped after the rest. */
#include "city_menu.h"
#include "core/city_internal.h"
#include "core/level.h"
#include "editor.h"
#include "ui/widgets.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)
#include "growing_city.h"

// Everything the panels write.
typedef struct { char text[128]; Rectangle box; float size; } Line;
static Line lines[600];
static int line_count;
static void say(Font font, const char *text, Vector2 at, float size, float gap, Color tint)
{
    // The shadow and outline of a text come first, its letters last. Keep those.
    Line *l = line_count ? &lines[line_count-1] : NULL;
    if (!l || strncmp(l->text,text,sizeof l->text-1) || l->size != size ||
        hypotf(l->box.x-at.x,l->box.y-at.y) > size*.4f) {
        CHECK(line_count < 600);
        l = &lines[line_count++];
    }
    Vector2 area = MeasureTextEx(font,text,size,gap);
    snprintf(l->text,sizeof l->text,"%s",text);
    l->box = (Rectangle){at.x,at.y,area.x,area.y};
    l->size = size;
    DrawTextEx(font,text,at,size,gap,tint);
}
#define DrawTextEx say
#define ui_panel wooden_panel
#include "ui/widgets.c"
#undef ui_panel
// A panel covers what the town and its trackers wrote before.
void ui_panel(const Ui *ui, Rectangle r)
{
    if (ui->draw) line_count = 0;
    wooden_panel(ui,r);
}
#include "ui/neighborhood.c"
#define label job_label
#include "ui/production.c"
#undef label
#undef DrawTextEx

enum { LAST = CITY_LOCATIONS, ALL_PLOTS = 12*LAST, ALL_TREES = 24*LAST, ALL_POTS = 6*LAST };
static const char nearly[] = "town-limit-test.town1", full[] = "town-limit-test.town2";
static Game game;
static Art art;
static Viewport view;

static Action hit(float x, float y)
{
    // Small windows only have whole pixels to click on.
    Vector2 pixel = {floorf(view.x+x*view.scale),floorf(view.y+y*view.scale)};
    game.pointer = viewport_pointer(view,pixel);
    return menus(&game,&art,false);
}

static void press(float x, float y, ActionType type)
{
    Action a = hit(x,y);
    if (a.type != type) fprintf(stderr,"At %.0f,%.0f: got %d:%d, wanted %d\n",x,y,a.type,a.value,type);
    CHECK(a.type == type);
    editor_action(&game,a);
}

// City leads back to the panel it was opened from.
static void close_panels(void)
{
    for (int i = 0; game.panel != NO_PANEL; ++i) {
        CHECK(i < 3);
        editor_action(&game,(Action){ACT_CLOSE,0});
    }
}

static void open_game(const char *path)
{
    city_free(game.city);
    game_init(&game);
    game.mode = STORY;
    game.city = NULL;
    CHECK(city_slot_load(&game.city,path,99) && city_attach(game.city,&game.day));
    CHECK(day_town(&game.day,&game.town) && city_validate_layout(game.city,&game.town));
    CHECK(city_branches_valid(game.city,&game.town));
    story_camera(&game.camera);
    story_neighbors(&game);
    walk_reset(&game);
}

/* ---- buying the last of everything ---------------------------------------------- */

static void open_build(int page)
{
    close_panels();
    editor_action(&game,(Action){ACT_BUILD,0});
    if (page == ORCHARD_PAGE) press(830,148,ACT_BUILD_PAGE);
    if (page == GIFT_PAGE) press(910,75,ACT_BUILD_PAGE);
    CHECK(game.panel == BUILD_PANEL && game.build_page == page);
}

static void open_expansion(int page)
{
    open_build(0);
    press(424,72,ACT_CITY);
    if (page) press(780,625,ACT_CITY_PAGE);
    CHECK(game.panel == CITY_PANEL && game.overview.tab == CITY_GROWTH && game.overview.page == (size_t)page);
}

// The card of a grower at the last free place, one coin short and then paid.
static void buy_grower(int page, float x, float y, int kind, int price, float confirm)
{
    int coins = game.day.kitchen.coins;
    open_build(page);
    game.day.kitchen.coins = price-1;
    CHECK(hit(x,y).type == ACT_BLOCK);
    game.day.kitchen.coins = coins;
    press(x,y,ACT_LOT);
    CHECK(game.tool == PLACE && game.preview.kind == kind);
    Cell at = grower_site(planted++);
    game.pinned = true;
    game.preview.x = at.x;
    game.preview.y = at.y;
    CHECK(preview_result(&game) == PLACE_OK);
    press(confirm,630,ACT_CONFIRM);
    CHECK(game.tool == BROWSE && game.day.kitchen.coins == coins-price && city_at(game.city,at));
    // The same card has nothing left to sell, whatever the player still tries.
    open_build(page);
    CHECK(hit(x,y).type == ACT_BLOCK);
}

static void buy_shop(int row, Station s)
{
    int chain = 0, price = branch_price(s), coins = game.day.kitchen.coins;
    while (chains[chain] != s) ++chain;
    const float y = 340+72*(row%CITY_ROWS);
    open_expansion(row/CITY_ROWS);
    Action buy = hit(1058,y);
    CHECK(buy.type == ACT_BRANCH_BUILD && buy.value == branch_offer_key(s,LAST));
    editor_action(&game,(Action){ACT_BRANCH_BUILD,branch_offer_key(s,LAST+1)});
    CHECK(!game.branch_preview && game.panel == CITY_PANEL);
    editor_action(&game,buy);
    CHECK(game.branch_preview && game.branch_station == s && game.branch_number == LAST);
    Cell at = shop_site(chain,LAST);
    game.pinned = true;
    game.preview.x = at.x;
    game.preview.y = at.y;
    CHECK(preview_result(&game) == PLACE_OK);
    press(catalog_rotatable(game.preview.kind) ? 958 : 800,634,ACT_CONFIRM);
    const CityBranch *b = city_numbered(game.city,s,LAST);
    CHECK(b && b->at.x == at.x && b->at.y == at.y && game.day.kitchen.coins == coins-price);
    CHECK(city_branch_finish(game.city,b->id,branch_skip_cost(b)));
    CHECK(!b->opening || city_branch_welcome(game.city,b->id));

    // From now on the row leads to the shops. Neither the old button nor a made-up
    // one for number 51 opens another preview.
    open_expansion(row/CITY_ROWS);
    CHECK(!city_menu_offer(&game,s,city_progress(game.city)) && !city_menu_offer(&game,s,goal(LAST+1)));
    editor_action(&game,buy);
    editor_action(&game,(Action){ACT_BRANCH_BUILD,branch_offer_key(s,LAST+1)});
    CHECK(!game.branch_preview && game.panel == CITY_PANEL);
    CHECK(hit(1058,y).type == ACT_CITY_LOCATIONS && hit(1058,y).value == (int)s);
}

static const Station rows[CHAINS] = {GRILL,SHAKE_BAR,OVEN,JUICER,FREEZER,FRUIT,FLORIST,PERFUMERY};
static void last_purchases(void)
{
    FirstDay *d = &game.day;
    CHECK(city_plot_limit(game.city,d) == ALL_PLOTS && city_pot_limit(game.city,d) == ALL_POTS);
    CHECK(city_orchard_capacity(game.city,d) == ALL_TREES);
    buy_grower(0,1015,589,GARDEN,CITY_PLOT_PRICE,714);
    for (int i = 0; i < TREE_TYPES; ++i)
        buy_grower(ORCHARD_PAGE,259+254*i,593,APPLE_TREE+i,tree_defs[i].price,714);
    buy_grower(GIFT_PAGE,640,369,FLOWER_POT,CITY_POT_PRICE,800);
    CHECK(day_slots(d,FARM) == ALL_PLOTS && day_trees(d,-1) == ALL_TREES && day_slots(d,POTS) == ALL_POTS);
    for (int i = 0; i < CHAINS; ++i) buy_shop(i,rows[i]);
    CHECK(city_branch_count(game.city) == (size_t)CHAINS*(LAST-1));

    // Old offers for growers are void as well.
    int coins = d->kitchen.coins, objects = game.town.count;
    open_build(0);
    for (int i = -1; i <= TREE_TYPES; ++i) {
        editor_action(&game,(Action){ACT_LOT,i < 0 ? PLOT_OFFER : i < TREE_TYPES ? TREE_OFFER+i : LAST_CITY_POT});
        CHECK(game.panel == BUILD_PANEL && game.tool == BROWSE);
    }
    CHECK(!city_plot_price(game.city,d) && d->kitchen.coins == coins && game.town.count == objects);
    CHECK(!strcmp(garden_goal(&game),TextFormat("All %d plots placed!",ALL_PLOTS)));
    close_panels();
}

/* ---- pages ------------------------------------------------------------------------ */

static void ripen(void)
{
    FirstDay *d = &game.day;
    for (int i = 0; i < ALL_PLOTS; ++i) d->kitchen.jobs[job_slot(FARM,i)] = (Job){i%2 ? ONION : LETTUCE,0};
    for (int i = 0; i < ALL_POTS; ++i) d->kitchen.jobs[job_slot(POTS,i)] = (Job){i%2 ? CUP_CORAL : SEA_FLOWER,0};
    for (int i = 0; i < ALL_TREES; ++i) d->trees[i].ticks = 0;
    for (int food = 0; food < FOOD_COUNT; ++food) d->kitchen.stock[food] = 0;
    d->shakes_made = d->shakes_served+counter_held(game.city,KELP_SHAKE);
}

static void open_growers(Station station)
{
    close_panels();
    if (station == FARM) story_click(&game,2); // Seed Shop
    else {
        story_click(&game,day_lot_index(&game.day,FLOWER_LOT));
        press(974,474,ACT_FLOWER_STATION);
    }
    CHECK(game.panel == PRODUCTION_PANEL && game.station == station && game.slot == -1);
}

// Five tabs at a time between two arrows.
enum { TABS = 5, BACK = 154, NEXT = 1126, TAB_Y = 182 };
static float tab_x(int page) { return 116+1060*(page%TABS+1)/6.0f; }

static void check_page(Station station, int page, int total)
{
    int pages = (total+PLOTS_PER_PAGE-1)/PLOTS_PER_PAGE, first = page*PLOTS_PER_PAGE;
    int count = total-first > PLOTS_PER_PAGE ? PLOTS_PER_PAGE : total-first, columns = (count+1)/2;
    CHECK(game.garden_page == page && garden_status(&game,page).ready == count);
    for (int i = 0; i < count; ++i) {
        Action card = hit(230+936*(2*(i%columns)+1)/(2.0f*columns),244+68*(i/columns));
        CHECK(card.type == ACT_COLLECT && card.value == job_slot(station,first+i));
    }
    int group = page-page%TABS;
    for (int p = group; p < group+TABS; ++p) {
        Action tab = hit(tab_x(p),TAB_Y);
        if (p == page || p >= pages) CHECK(tab.type == ACT_BLOCK);
        else CHECK(tab.type == ACT_GARDEN_PAGE && tab.value == p);
    }
    Action back = hit(BACK,TAB_Y), next = hit(NEXT,TAB_Y);
    if (group) CHECK(back.type == ACT_GARDEN_PAGE && back.value == group-1);
    else CHECK(back.type == ACT_BLOCK);
    if (group+TABS < pages) CHECK(next.type == ACT_GARDEN_PAGE && next.value == group+TABS);
    else CHECK(next.type == ACT_BLOCK);
}

// Every grower has a card on one page. Tabs and arrows reach them all, both ways.
static void garden_pages(Station station, int total)
{
    int pages = (total+PLOTS_PER_PAGE-1)/PLOTS_PER_PAGE;
    CHECK(day_slots(&game.day,station) == total && pages > 6);
    open_growers(station);
    if (game.garden_page) editor_action(&game,(Action){ACT_GARDEN_PAGE,0});
    for (int p = 0; p < pages; ++p) {
        if (p) press(p%TABS ? tab_x(p) : NEXT,TAB_Y,ACT_GARDEN_PAGE);
        check_page(station,p,total);
    }
    editor_action(&game,(Action){ACT_GARDEN_PAGE,pages});
    CHECK(game.garden_page == pages-1);
    for (int p = pages-1; p-- > 0;) {
        press(p%TABS == TABS-1 ? BACK : tab_x(p),TAB_Y,ACT_GARDEN_PAGE);
        CHECK(game.garden_page == p);
    }

    // The last bed: harvest it and sow again.
    int last = job_slot(station,total-1), food = game.day.kitchen.jobs[last].food;
    while (game.garden_page/TABS < (pages-1)/TABS) press(NEXT,TAB_Y,ACT_GARDEN_PAGE);
    if (game.garden_page != pages-1) press(tab_x(pages-1),TAB_Y,ACT_GARDEN_PAGE);
    int count = total-(pages-1)*PLOTS_PER_PAGE, columns = (count+1)/2;
    press(230+936*(2*columns-1)/(2.0f*columns),312,ACT_COLLECT);
    CHECK(game.day.kitchen.jobs[last].food < 0 && game.day.kitchen.stock[food] == recipes[food].yield);
    CHECK(available_slot(&game) == last);
    press(1064,station == POTS ? 444 : 412,ACT_START_JOB);
    CHECK(game.day.kitchen.jobs[last].food >= 0 && available_slot(&game) == -1);
    game.day.kitchen.jobs[last].ticks = 0;
    game.day.kitchen.stock[food] = 0;
}

// Each of the 400 shops is on one page of Locations, under its own number.
static void location_pages(void)
{
    static bool seen[CHAINS*LAST];
    memset(seen,0,sizeof seen);
    CityPage v;
    open_expansion(0);
    press(771,130,ACT_CITY_TAB);
    size_t shops = 0;
    for (size_t page = 0;; ++page) {
        city_menu_page(&game,&v);
        CHECK(v.page == page && v.count > 0);
        for (int row = 0; row < CITY_ROWS; ++row) {
            Action find = hit(1058,258+94*row);
            if (row >= v.count) {
                CHECK(find.type == ACT_BLOCK);
                continue;
            }
            const CityBranch *b = find.type == ACT_BRANCH_FIND ? city_branch(game.city,find.value) : NULL;
            CHECK(b || find.type == ACT_CITY_SHOP);
            int chain = 0;
            while (rows[chain] != (b ? b->station : (Station)find.value)) ++chain;
            int i = chain*LAST+(b ? b->number : 1)-1;
            CHECK(!seen[i] && i == (int)shops);
            seen[i] = true;
            ++shops;
        }
        if (page+1 == v.pages) break;
        press(780,625,ACT_CITY_PAGE);
    }
    CHECK(shops == (size_t)CHAINS*LAST && hit(780,625).type == ACT_BLOCK);

    // The row of a chain opens on its first page. Its last shop is twelve pages on.
    for (int i = 0; i < CHAINS; ++i) {
        open_expansion(i/CITY_ROWS);
        press(1058,340+72*(i%CITY_ROWS),ACT_CITY_LOCATIONS);
        CHECK(hit(1058,258).type == ACT_CITY_SHOP && hit(1058,258).value == (int)rows[i]);
        for (int n = CITY_ROWS; n < LAST; n += CITY_ROWS) press(1000,186,ACT_CITY_PAGE);
        CHECK(hit(1000,186).type == ACT_BLOCK);
        press(1058,258+94*((LAST-1)%CITY_ROWS),ACT_BRANCH_FIND);
        CHECK(game.panel == NO_PANEL && game.house_highlight &&
              game.house_selected == city_numbered(game.city,rows[i],LAST)->id);
    }
}

// Every page of Gifts, for both shops.
static void gift_pages(void)
{
    for (int i = 0; i < 2; ++i) {
        Station s = i ? PERFUMERY : FLORIST;
        float x = 511*i;
        open_build(GIFT_PAGE);
        for (int n = 2; n <= LAST; ++n) {
            int row = (n-2)%GIFT_ROWS;
            if (n > 2 && !row) press(x+525,580,ACT_GIFT_PAGE);
            Action find = hit(x+475,432+50*row);
            CHECK(find.type == ACT_BRANCH_FIND && city_branch(game.city,find.value) == city_numbered(game.city,s,n));
        }
        CHECK(hit(x+525,580).type == ACT_BLOCK && hit(640,369).type == ACT_BLOCK);
    }
}

// Build > Move has an address for everything, up to the last page.
static void move_pages(void)
{
    open_build(0);
    press(320,148,ACT_LIST);
    int page = 0;
    for (int i = 0; i < game.town.count; ++i) {
        if (i/9 > page) press(1045,600,ACT_MOVE_PAGE), ++page;
        int x = 299+341*(i%3), y = 252+119*(i%9/3);
        CHECK(hit(x-100,y).type == ACT_MOVE && hit(x-100,y).value == i);
        Action find = hit(x+48,y+22);
        Object o = game.town.objects[i];
        CHECK(find.type == ACT_FIND_ADDRESS && (CityId)find.value == city_at(game.city,(Cell){o.x,o.y}));
    }
    CHECK(hit(1045,600).type == ACT_BLOCK);
    close_panels();
}

/* ---- street ------------------------------------------------------------------------- */

// Every ripe plot, tree and pot in view has one pickup of its own to click.
static void ripe_street(Vector2 center, float zoom)
{
    static Rectangle boxes[PICKUP_CAPACITY];
    static unsigned char plots[ALL_PLOTS], trees[ALL_TREES], pots[ALL_POTS];
    memset(plots,0,sizeof plots);
    memset(trees,0,sizeof trees);
    memset(pots,0,sizeof pots);
    game.camera = (TownCamera){center,zoom};
    Ui ui = {.game=&game,.art=&art,.live=true};
    int n = pickup_targets(&ui,boxes);
    for (int i = 0; i < n; ++i) {
        Action a = hit(boxes[i].x+boxes[i].width/2,boxes[i].y+boxes[i].height/2);
        if (a.type == ACT_HARVEST_TREE) ++trees[a.value];
        else if (a.type == ACT_COLLECT) {
            int number;
            Station s = job_address(a.value,&number);
            if (s == FARM) ++plots[number];
            else if (s == POTS) ++pots[number];
        } else CHECK(a.type == ACT_BRANCH_PICKUP || a.type == ACT_RENT || a.type == ACT_POLICE_RENT ||
                     a.type == ACT_HOUSE_RENT);
    }
    int growers = 0, plot = 0, pot = 0, tree = 0;
    for (int i = 0; i < game.town.count; ++i) {
        Object o = game.town.objects[i];
        bool seen = in_view(cell_screen(game.camera,o.x,o.y));
        int found = -1;
        if (o.kind == GARDEN) found = plots[plot++];
        else if (o.kind == FLOWER_POT) found = pots[pot++];
        else if (orchard_kind(o.kind)) found = trees[tree++];
        if (found < 0) continue;
        CHECK(found == seen || (found == 1 && orchard_kind(o.kind))); // A crown can reach into view.
        growers += seen;
    }
    CHECK(plot == ALL_PLOTS && pot == ALL_POTS && tree == ALL_TREES && growers > 20);
}

/* ---- what it says --------------------------------------------------------------------- */

static void read_screen(void)
{
    game.message_time = 0;
    BeginDrawing();
    ClearBackground(BLACK);
    BeginMode2D((Camera2D){.offset={view.x,view.y},.zoom=view.scale});
    menus(&game,&art,true);
    EndMode2D();
    EndDrawing();
    Rectangle v = view_bounds();
    for (int i = 0; i < line_count; ++i) {
        Rectangle b = lines[i].box;
        CHECK(b.x >= v.x && b.y >= v.y && b.x+b.width <= v.x+v.width && b.y+b.height <= v.y+v.height);
    }
}

// On screen this many times, shrunk by at most a third, and clear of other texts.
static void reads(const char *text, int times, float size)
{
    int found = 0;
    for (int i = 0; i < line_count; ++i) {
        if (strcmp(lines[i].text,text)) continue;
        ++found;
        Rectangle a = lines[i].box;
        if (lines[i].size < size*2/3) fprintf(stderr,"%s: size %.1f of %.0f\n",text,lines[i].size,size);
        CHECK(lines[i].size >= size*2/3);
        // The letters fill about the middle half of the line.
        a.y += a.height/4;
        a.height /= 2;
        for (int j = 0; j < line_count; ++j) {
            Rectangle b = lines[j].box;
            b.y += b.height/4;
            b.height /= 2;
            if (j != i && CheckCollisionRecs(a,b)) fprintf(stderr,"%s runs into %s\n",text,lines[j].text);
            CHECK(j == i || !CheckCollisionRecs(a,b));
        }
    }
    if (found != times) {
        fprintf(stderr,"\"%s\" is on screen %d times instead of %d:\n",text,found,times);
        for (int i = 0; i < line_count; ++i) fprintf(stderr,"  %s\n",lines[i].text);
    }
    CHECK(found == times);
}

static void last_goal(void)
{
    open_expansion(0);
    read_screen();
    reads("Next: 50 of each shop",1,25);
    reads("+12 plots, +24 trees, +6 pots",1,28);
    reads("That's the last goal. A town holds up to 50 of each shop,",1,22);
    reads("600 plots, 1200 trees and 300 pots.",1,22);
    reads("49 allowed",CITY_ROWS,24);
    reads("50th: 485/495 homes",CITY_ROWS,21);
    reads("4800/4900 meals",CITY_ROWS,21);
    reads("Town limit",0,20);
    open_growers(FARM);
    read_screen();
    reads("588/588 - Esc, then Q for goals",1,23);
    open_growers(POTS);
    read_screen();
    reads("For 300 pots: 495 occupied homes and 4900 civilian meals.",1,23);
}

static void town_limit(void)
{
    ripen();
    for (int page = 0; page < 2; ++page) {
        open_expansion(page);
        read_screen();
        reads("Town limit reached!",1,25);
        reads("50 of each shop",1,28);
        reads("Occupied homes   495 / 495",1,26);
        reads("Civilian meals   4900 / 4900",1,26);
        reads("A town holds up to 50 of each shop,",1,22);
        reads("600 plots, 1200 trees and 300 pots.",1,22);
        reads("Plots: 12 Story + 588 City  /  All 600 plots placed!",1,22);
        reads("Trees: 24 Story + 1176 City  /  1200 of 1200 planted",1,22);
        reads("Pots: 6 free + 294 at 400 coins  /  300 of 300 placed",1,22);
        reads("50 open",CITY_ROWS,23);
        reads("50 allowed",CITY_ROWS,24);
        reads("Town limit",CITY_ROWS,20);
        reads("All 50 built!",CITY_ROWS,21);
        reads("No room for more",CITY_ROWS,21);
    }
    open_growers(FARM);
    if (game.garden_page) editor_action(&game,(Action){ACT_GARDEN_PAGE,0});
    read_screen();
    reads("600/600 plots - town limit",1,23);
    reads("1-24",1,21);
    reads("97-120",1,21);
    reads("480 ready",1,17);
    reads("1 / 25",1,30);
    press(NEXT,TAB_Y,ACT_GARDEN_PAGE);
    press(NEXT,TAB_Y,ACT_GARDEN_PAGE);
    read_screen();
    reads("241-264",1,21);
    reads("240 ready",2,17);
    editor_action(&game,(Action){ACT_GARDEN_PAGE,24});
    read_screen();
    reads("577-600",1,21);
    reads("480 ready",1,17);
    reads("25 / 25",1,30);
    open_growers(POTS);
    editor_action(&game,(Action){ACT_GARDEN_PAGE,12});
    read_screen();
    reads("289-300",1,21);
    reads("240 ready",1,17);
    reads("13 / 13",1,30);
    reads("300 / 300 pots placed",1,26);
    reads("Town limit reached: 300 pots is the most.",1,23);
    open_build(GIFT_PAGE);
    read_screen();
    reads("Shared pots: 300 / 300 placed    -    First 6 free, then 400 coins each.",1,23);
    reads("Town limit: 300 pots and 50 of each shop. Use Manage pots to plant or harvest.",1,23);
    reads("1 / 17",2,26);
    open_build(ORCHARD_PAGE);
    read_screen();
    reads("Orchard: 1200 / 1200 trees    -    1200 ripe    -    Harvest in town. Fruit regrows for free.",1,23);
    reads("All orchard space unlocked! The town limit is 300 trees of each kind.",1,22);
    reads("300/300 trees   300 ripe",TREE_TYPES,23);
    reads("Limit reached",TREE_TYPES,0);
    open_expansion(0);
    press(771,130,ACT_CITY_TAB);
    game.overview.page = 12;
    read_screen();
    reads("Krusty Krab 49",1,27);
    reads("Krusty Krab 50",1,27);
    close_panels();
}

static bool window(int width, int height)
{
    // raylib caps a new window at the monitor's size, but not a later change.
    for (int i = 0, steady = 0; i < 200 && steady < 5; ++i) {
        bool fits = GetRenderWidth() == width && GetRenderHeight() == height;
        steady = fits ? steady+1 : 0;
        if (!fits) SetWindowSize(width,height);
        BeginDrawing();
        EndDrawing();
        WaitTime(.01);
    }
    return GetRenderWidth() == width && GetRenderHeight() == height;
}

static void flat_art(void)
{
    static Color solid = {255,255,255,255};
    for (int k = 0; k < KIND_COUNT; ++k) {
        art.objects[k] = (Texture2D){.id=1,.width=40,.height=40};
        art.masks[k] = art.rear_masks[k] = (Image){&solid,1,1,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8};
    }
}

int main(void)
{
    static const int shapes[][2] = {{640,360},{VIEW_W,VIEW_H}};
    remove(nearly); // A failed run may have left them behind.
    remove(full);
    flat_art();
    begin();
    for (int n = 1; n < LAST; ++n) {
        reach_goal(n);
        take_step(n);
    }
    CHECK(city_slot_save(city,nearly));
    reach_goal(LAST);
    while (day_slots(&day,FARM) < ALL_PLOTS-1) place_grower(GARDEN);
    for (int kind = APPLE_TREE; kind <= LIME_TREE; ++kind)
        while (day_trees(&day,kind) < ALL_TREES/TREE_TYPES-1) place_grower(kind);
    while (day_slots(&day,POTS) < ALL_POTS-1) place_grower(FLOWER_POT);
    CHECK(city_slot_save(city,full));

    view = viewport_fit(shapes[0][0],shapes[0][1]);
    open_game(full);
    last_purchases();
    city_free(city); // Only its free sites were needed.
    ripen();
    for (int i = 0; i < 2; ++i) {
        view = viewport_fit(shapes[i][0],shapes[i][1]);
        garden_pages(FARM,ALL_PLOTS);
        garden_pages(POTS,ALL_POTS);
        location_pages();
        gift_pages();
        close_panels();
        for (int r = 0; r < 3; ++r) ripe_street(project(-DAY_EDGE*2*r+4,-DAY_EDGE*2*r+4),ZOOM_MIN);
    }
    move_pages();
    CHECK(city_slot_save(game.city,full));

    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_HIDDEN | FLAG_MSAA_4X_HINT);
    InitWindow(VIEW_W,VIEW_H,"Town limit");
    bool ready = IsWindowReady();
    if (ready) {
        art = (Art){0};
        CHECK(art_load(&art));
        for (int i = 0; i < 2; ++i) {
            CHECK(window(shapes[i][0],shapes[i][1]));
            view = viewport_fit(shapes[i][0],shapes[i][1]);
            open_game(nearly);
            last_goal();
            open_game(full);
            town_limit();
        }
        art_unload(&art);
        CloseWindow();
    } else fprintf(stderr,"No display: skipped the checks that read the panels\n");
    city_free(game.city);
    CHECK(!remove(nearly) && !remove(full));
    return ready ? EXIT_SUCCESS : 77;
}
