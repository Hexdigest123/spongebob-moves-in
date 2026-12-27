#include "ui/widgets.h"
#include "render/homes.h"
#include "render/lighting.h"
#include "render/scenery.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

static double seconds(const Game *g)
{
    return ((double)g->clock.ticks + g->clock.remainder) / SIM_HZ;
}

static Rectangle square(Vector2 p, float r)
{
    return (Rectangle){p.x-r, p.y-r, 2*r, 2*r};
}

static Vector2 between(Vector2 a, Vector2 b, float t)
{
    return (Vector2){a.x + (b.x-a.x)*t, a.y + (b.y-a.y)*t};
}

static void sparkle(Vector2 p, float r, Color color)
{
    if (r < 1) return;
    Vector2 tips[] = {{p.x,p.y-r}, {p.x-r*.75f,p.y}, {p.x,p.y+r}, {p.x+r*.75f,p.y}};
    for (int i = 0; i < 4; ++i) {
        Vector2 a = tips[i], b = tips[(i+1)%4];
        Vector2 notch = between(p, between(a,b,.5f), .38f);
        DrawTriangle(p,a,notch,color);
        DrawTriangle(p,notch,b,color);
    }
}

typedef struct {
    Vector2 source, target, center;
    Action action;
    int food;
    float radius;
} Marker;

// Toast, tray, Build, discovery, activity menu and the worker overflow strip.
enum { MAX_RESERVED = 6+FIND_COUNT+BRANCH_LIMIT*STATION_COUNT };
typedef struct {
    Rectangle area;
    Marker markers[PICKUP_CAPACITY];
    Rectangle reserved[MAX_RESERVED];
    float plate_width[MAX_RESERVED];
    int count, occupied, edge_signs, discovery;
    float radius;
    bool porthole[MAX_RESERVED];
    float corner[MAX_RESERVED]; // Only the last retries round the shop signs.
} Layout;

static bool clear_of_box(const Layout *layout, int i, Vector2 p, float radius)
{
    Rectangle b = layout->reserved[i];
    float margin = radius+layout->corner[i], pad = margin+1;
    if (p.x < b.x-pad || p.x > b.x+b.width+pad || p.y < b.y-pad || p.y > b.y+b.height+pad) return true;
    return !CheckCollisionCircleRec(p,margin,b);
}

static bool clear_of_hud(const Layout *layout, Vector2 p, float radius)
{
    for (int i = 0; i < layout->occupied; ++i)
        if (!clear_of_box(layout,i,p,radius)) return false;
    return true;
}

static float distance_squared(Vector2 a, Vector2 b)
{
    float dx = a.x-b.x, dy = a.y-b.y;
    return dx*dx + dy*dy;
}

// Keep the full hover envelope free, including bob travel. Search outwards
// from the preferred point only when another marker or resident is in the way.
static bool free_center(Layout *layout, int index)
{
    Marker *marker = &layout->markers[index];
    Vector2 target = marker->target;
    float r = marker->radius + 6;
    Rectangle area = layout->area;
    float left = area.x+r, right = area.x+area.width-r;
    float top = area.y+r, bottom = area.y+area.height-r;
    target.x = fminf(right, fmaxf(left, target.x));
    target.y = fminf(bottom, fmaxf(top, target.y));
    float step = r*.5f;
    float cost = INFINITY;
    // If even six diameters away is crowded, fit the whole set together.
    for (int ring = 0; ring*ring < cost && ring <= 24; ++ring) {
        for (int y = -ring; y <= ring; ++y) {
            for (int x = -ring; x <= ring; ++x) {
                if (y != -ring && y != ring && x != -ring && x != ring) continue;
                Vector2 p = {target.x+x*step, target.y+y*step};
                if (p.x < left || p.x > right || p.y < top || p.y > bottom) continue;
                float distance = x*x+y*y;
                if (distance >= cost) continue;
                bool clear = clear_of_hud(layout,p,r);
                for (int i = 0; clear && i < index; ++i) {
                    const Marker *other = &layout->markers[i];
                    float gap = r + other->radius + 6;
                    clear = distance_squared(p,other->center) >= gap*gap;
                }
                if (clear) {
                    marker->center = p;
                    cost = distance;
                }
            }
        }
    }
    return isfinite(cost);
}

static int grid_cells(const Layout *layout, Vector2 *cells, int capacity, float half, bool stagger, float inset)
{
    Rectangle area = layout->area;
    int count = 0, row = 0;
    float r = fmaxf(12,half); // Keep the full envelope clear of signs, controls and screen edges.
    float step = stagger ? sqrtf(3.f)*half : 2*half;
    // Cull distant reservations once per row. Leave a pixel for rounding
    // at fractional edges; raylib still decides every potential collision.
    int active[sizeof layout->reserved/sizeof *layout->reserved];
    float pad = r+1;
    for (float y = area.y+r+inset; y <= area.y+area.height-r; y += step, ++row) {
        int n = 0;
        for (int i = 0; i < layout->occupied; ++i) {
            Rectangle b = layout->reserved[i];
            if (y >= b.y-pad && y <= b.y+b.height+pad) active[n++] = i;
        }
        float left = area.x+r+inset + (stagger && row%2 ? half : 0);
        for (float x = left; x <= area.x+area.width-r; x += 2*half) {
            Vector2 p = {x,y};
            int i = 0;
            for (; i < n; ++i) {
                Rectangle b = layout->reserved[active[i]];
                if (x >= b.x-pad && x <= b.x+b.width+pad && CheckCollisionCircleRec(p,r,b)) break;
            }
            if (i == n) cells[count++] = p;
            if (count == capacity) return count;
        }
    }
    return count;
}

// Half-unit rows across VIEW_H. Radius 10 to click, 12 to draw.
enum { SCAN_MARGIN = 12, SCAN_PAD = SCAN_MARGIN+1,
       SCAN_ROWS = 2*(VIEW_H-2*SCAN_MARGIN)+1, BAND_ROWS = 32,
       SCAN_BANDS = (SCAN_ROWS+BAND_ROWS-1)/BAND_ROWS,
       BIN_WIDTH = 16, BINS = 2*VIEW_W/BIN_WIDTH, BIN_SIZE = 4 };

// Keep reservations in their original order: jumping past a sign can
// leave a different gap if another sign overlaps it. As in grid_cells,
// include one extra unit for rounding and let raylib test the candidates.
typedef struct { unsigned char count, index[BIN_SIZE]; } ScanBin;
typedef struct {
    int count, end;
    unsigned char index[MAX_RESERVED];
    ScanBin bins[BINS];
} ScanBand;
_Static_assert(MAX_RESERVED <= 256, "ScanBand index is too small");

// view_bounds extends at most half a screen beyond either side.
static int scan_bin(float x)
{
    if (x <= -VIEW_W/2) return 0;
    if (x >= VIEW_W+VIEW_W/2-BIN_WIDTH) return BINS-1;
    return (int)(x+VIEW_W/2)/BIN_WIDTH;
}

static int scan_bands(const Layout *layout, ScanBand *bands, int rows, float start, float dy)
{
    int n = 0;
    for (int i = 0; i < rows; i += BAND_ROWS) {
        ScanBand *band = &bands[n++];
        band->end = i+BAND_ROWS < rows ? i+BAND_ROWS : rows;
        float a = start+i*dy, b = start+(band->end-1)*dy;
        float top = fminf(a,b), bottom = fmaxf(a,b);
        band->count = 0;
        memset(band->bins,0,sizeof band->bins);
        for (int j = 0; j < layout->occupied; ++j) {
            Rectangle box = layout->reserved[j];
            float pad = SCAN_PAD+layout->corner[j];
            if (bottom < box.y-pad || top > box.y+box.height+pad) continue;
            band->index[band->count++] = j;
            int last = scan_bin(box.x+box.width+pad);
            for (int k = scan_bin(box.x-pad); k <= last; ++k) {
                ScanBin *bin = &band->bins[k];
                if (bin->count > BIN_SIZE) continue;
                if (bin->count < BIN_SIZE) bin->index[bin->count] = j;
                ++bin->count; // BIN_SIZE+1 switches to the complete list.
            }
        }
    }
    return n;
}

// A crowded bin falls back to its entire band, in the same order.
static inline const Rectangle *scan_hit(const Layout *layout, const ScanBand *band, Vector2 p)
{
    const ScanBin *bin = &band->bins[scan_bin(p.x)];
    bool full = bin->count > BIN_SIZE;
    const unsigned char *index = full ? band->index : bin->index;
    int n = full ? band->count : bin->count;
    for (int i = 0; i < n; ++i) {
        const Rectangle *b = &layout->reserved[index[i]];
        float margin = SCAN_MARGIN+layout->corner[index[i]], pad = margin+1;
        if (p.y < b->y-pad || p.y > b->y+b->height+pad || p.x > b->x+b->width+pad) continue;
        if (p.x >= b->x-pad && CheckCollisionCircleRec(p,margin,*b)) return b;
    }
    return NULL;
}

// Scattered shop numbers can leave even the tightest staggered grid short.
// As a last resort, sweep left to right, tracking the first available x
// on each scanline around the signs and previously placed hit circles.
static int packed_cells(const Layout *layout, Vector2 *cells, int scale)
{
    Rectangle area = layout->area;
    int next[SCAN_ROWS] = {0}, count = 0;
    int diameter = 20*scale;
    int rows = (int)((area.height-2*SCAN_MARGIN)*scale)+1;
    if (rows > SCAN_ROWS) return 0;
    ScanBand bands[SCAN_BANDS];
    int n = scan_bands(layout,bands,rows,area.y+SCAN_MARGIN,1.f/scale);
    // A later circle can only push rows farther right, so the minimum
    // from a band's last visit remains a lower bound for the whole band.
    int lower[SCAN_BANDS] = {0};
    for (int x = 0; x <= (area.width-2*SCAN_MARGIN)*scale; ++x) {
        for (int k = 0; k < n; ++k) {
            if (lower[k] > x) continue;
            const ScanBand *band = &bands[k];
            int first = k*BAND_ROWS;
            for (int y = first; y < band->end; ++y) {
                if (next[y] > x) continue;
                Vector2 p = {area.x+SCAN_MARGIN+x/(float)scale,area.y+SCAN_MARGIN+y/(float)scale};
                const Rectangle *b = scan_hit(layout,band,p);
                if (b) {
                    // Skip until the left edge of the envelope clears this box.
                    next[y] = (int)((b->x+b->width-area.x)*scale)+1;
                    continue;
                }
                cells[count++] = p;
                if (count == PICKUP_CAPACITY) return count;
                // Strictly beyond the hit diameter, including on diagonals.
                for (int dy = -diameter; dy <= diameter; ++dy) {
                    if (y+dy < 0 || y+dy >= rows) continue;
                    int start = x+1+(int)sqrtf(diameter*diameter-dy*dy);
                    if (next[y+dy] < start) next[y+dy] = start;
                }
            }
            int low = next[first];
            for (int i = first+1; i < band->end; ++i)
                if (next[i] < low) low = next[i];
            lower[k] = low;
        }
    }
    return count;
}

// Give a row beside a drop of more than four units a six-unit head start.
// This only ranks candidates; never move the center. Keep the first tie.
static inline int best_row(const float *next, int rows, int first, int end, float right, float *best)
{
    int row = -1;
    for (int i = first; i < end; ++i) {
        float t = next[i];
        if (t > right || t >= *best+6) continue;
        if (!i || i+1 == rows || next[i-1] > t+4 || next[i+1] > t+4) t -= 6;
        if (t < *best) { *best = t; row = i; }
    }
    return row;
}

// At maximum density, advance each scanline directly to the edge of a
// circle or sign. Prefer narrow gaps before a nearby circle seals them.
static int gap_cells(const Layout *layout, Vector2 *cells, int steps, bool bottom, float diameter)
{
    // Every circle in a sweep has the same profile. A row exactly one
    // diameter away never moves, so only store the interior offsets.
    enum { MAX_STEPS = 60 };
    if (steps < 1 || steps > MAX_STEPS) return 0;
    float reach[2*MAX_STEPS];
    float pitch = diameter/steps;
    reach[steps] = sqrtf(diameter*diameter);
    for (int i = 1; i < steps; ++i) {
        float d = i*pitch;
        reach[steps-i] = reach[steps+i] = sqrtf(diameter*diameter-d*d);
    }
    Rectangle a = layout->area;
    float next[SCAN_ROWS], x = a.x+SCAN_MARGIN, right = a.x+a.width-SCAN_MARGIN;
    float start = bottom ? a.y+a.height-SCAN_MARGIN : a.y+SCAN_MARGIN, dy = bottom ? -pitch : pitch;
    int rows = (int)((a.height-2*SCAN_MARGIN)/pitch)+1, row = 0, count = 0;
    if (rows > SCAN_ROWS) return 0;
    ScanBand bands[SCAN_BANDS];
    float score[SCAN_BANDS];
    int winner[SCAN_BANDS];
    int n = scan_bands(layout,bands,rows,start,dy);
    while (count < layout->count) {
        // Initially check all rows, then only those touched by the last hit circle.
        int first = count && row >= steps ? row-steps+1 : 0;
        int end = count && row+steps < rows ? row+steps : rows;
        for (int i = first; i < end; ++i) {
            Vector2 p = {count ? x+reach[steps+i-row] : x, start+i*dy};
            if (count && next[i] >= p.x) continue;
            // Each jump may land inside an earlier reservation.
            const ScanBand *band = &bands[i/BAND_ROWS];
            while (p.x <= right) {
                const Rectangle *b = scan_hit(layout,band,p);
                if (!b) break;
                float h = fmaxf(0,fmaxf(b->y-p.y,p.y-b->y-b->height));
                float margin = SCAN_MARGIN+layout->corner[b-layout->reserved];
                float dx = sqrtf(fmaxf(0,margin*margin-h*h));
                p.x = fmaxf(p.x,b->x+b->width+dx)+.01f;
            }
            next[i] = p.x;
        }
        // Only the touched bands and their immediate neighbor rows can
        // change rank. Scan in row order to keep the first equal score.
        int from = first ? (first-1)/BAND_ROWS : 0;
        int to = end < rows ? end/BAND_ROWS+1 : n;
        for (int k = from; k < to; ++k) {
            score[k] = INFINITY;
            winner[k] = best_row(next,rows,k*BAND_ROWS,bands[k].end,right,&score[k]);
        }
        float best = INFINITY;
        row = -1;
        for (int k = 0; k < n; ++k) {
            if (score[k] >= best) continue;
            // At a rounding boundary t-6 < best can coexist with t >= best+6.
            // In that case repeat the original comparison with the prior lead.
            if (next[winner[k]] >= best+6) {
                int i = best_row(next,rows,k*BAND_ROWS,bands[k].end,right,&best);
                if (i >= 0) row = i;
            } else {
                best = score[k];
                row = winner[k];
            }
        }
        if (row < 0) break;
        x = next[row];
        cells[count++] = (Vector2){x,start+row*dy};
    }
    return count;
}

// At full harvest the last few stars sometimes need the spare space below
// the top rail and above the journal. Keep the whole drawing envelope inside
// those limits. Displaced workers can still use their usual strip at y=572.
static void use_margins(Layout *layout)
{
    Rectangle view = view_bounds();
    layout->area = (Rectangle){view.x,view.y+96,view.width,576-96-2*view.y};
    Rectangle tray = tray_box();
    layout->reserved[1] = (Rectangle){tray.x-4,tray.y-1,tray.width+8,tray.height+1};
    layout->reserved[layout->occupied++] = (Rectangle){520+view.x,572-view.y,233-2*view.x,140};
    for (int i = MAX_RESERVED-layout->edge_signs; i < MAX_RESERVED; ++i) {
        int j = layout->occupied++;
        layout->reserved[j] = layout->reserved[i];
        layout->plate_width[j] = layout->plate_width[i];
        layout->porthole[j] = layout->porthole[i];
    }
}

// Only fill the shortfall. The rail starts more than 27 units below the
// viewport edge, except for the level alert. Leave the alert clear even
// when hidden. use_margins has already included signs along the edges.
static int above_rail(const Layout *layout, Vector2 *cells, int count)
{
    Rectangle view = view_bounds();
    Vector2 alert = {716,view.y+28};
    int first = count;
    // Work out from the middle on whole physical pixels at 640x360.
    for (int i = 0; count < layout->count; ++i) {
        float offset = ((i+1)/2)*22;
        if (offset > view.width/2-12) break;
        Vector2 p = {VIEW_W/2 + (i%2 ? offset : -offset),view.y+14};
        if (CheckCollisionCircles(p,12,alert,15) || !clear_of_hud(layout,p,12)) continue;
        cells[count++] = p;
    }
    if (count == layout->count) return count;

    // Keep every street position. Refill just this row from the left,
    // taking the first clear eighth-unit step after each sign or hit circle.
    // This grid includes all the original centers, with a minimum gap of
    // 20.125 between centers for the same radius-10 hit circles.
    count = first;
    float left = ceilf((view.x+12)*8)/8;
    for (float x = left; x <= view.x+view.width-12 && count < layout->count; x += .125f) {
        Vector2 p = {x,view.y+14};
        if (CheckCollisionCircles(p,12,alert,15) || !clear_of_hud(layout,p,12)) continue;
        cells[count++] = p;
        x += 20;
    }
    return count;
}

// Keep the last column outside Build's hover art and label. The street
// centers stop at y=564, leaving a full 22 units before this column.
static int beside_build(const Layout *layout, Vector2 *cells, int count, bool tight)
{
    Rectangle view = view_bounds();
    float step = tight ? 20.25f : 22;
    for (float y = 586; y <= VIEW_H-12 && count < layout->count; y += step) {
        Vector2 p = {VIEW_W-14-view.x,y-view.y};
        if (clear_of_hud(layout,p,12)) cells[count++] = p;
    }
    return count;
}

// On the fullest streets, use the gaps between the fixed HUD controls.
// These pairs sit 22 or more units below the top row and at least 24
// above the street. Skip the gap beside the level alert on the upper line.
static int rail_gaps(const Layout *layout, Vector2 *cells, int count)
{
    Rectangle v = view_bounds();
    const float gaps[] = {v.x+12,560,732,904,1015-v.x,1099-v.x,1183-v.x,1268-v.x};
    for (int y = 84; y >= 36 && count < layout->count; y -= 48)
        for (size_t i = 0; i < sizeof gaps/sizeof *gaps && count < layout->count; ++i) {
            Vector2 p = {gaps[i],v.y+y};
            if (CheckCollisionCircles(p,12,(Vector2){716,v.y+28},15)) continue;
            if (clear_of_hud(layout,p,12)) cells[count++] = p;
        }
    return count;
}

// Keep the journal and worker strip free. Leave space for the text,
// hover art and shadows of the controls along the lower edge.
static int lower_gaps(const Layout *layout, Vector2 *cells, int count, bool tight)
{
    Rectangle v = view_bounds();
    // Under the speed button, then under Finds and Move.
    int total = tight ? 17 : 15;
    for (int i = 0; i < total && count < layout->count; ++i) {
        float x = i < 5 ? v.x+410+i*22 : 766-v.x+(i-5)*(tight ? 20.25f : 22);
        Vector2 p = {x,708-v.y};
        if (clear_of_hud(layout,p,12)) cells[count++] = p;
    }
    // Between the four round buttons. The street ends at y=564.
    // On the last retry, lift the pair beside Move to clear the longer row.
    const Vector2 gaps[] = {
        {867,666},{867,687},{tight ? 982.5f : 984,tight ? 667 : 670},
        {tight ? 982.5f : 984,tight ? 687.25f : 691},{1104,670},{1104,691},
        {1118,708},{1238,708},{970,586},{992,586},{1094,586}
    };
    for (size_t i = 0; i < sizeof gaps/sizeof *gaps && count < layout->count; ++i) {
        Vector2 p = {gaps[i].x-v.x,gaps[i].y-v.y};
        if (clear_of_hud(layout,p,12)) cells[count++] = p;
    }
    return count;
}

// Only after exhausting the street and both rails, fill inward from
// the ends of the toast. Retain the middle 384 units even while following
// a resident (350-wide button). The first column sits 10 units inside
// the original reservation. Street centers on these rows are more than
// 11 units outside it, even at the top corner. The rail ends at y=84.
// Use the same positions and text limit while messages come and go.
static int beside_toast(Layout *layout, Vector2 *cells, int count)
{
    Rectangle *toast = &layout->reserved[0];
    if (toast->width != TOAST_TEXT+2*TOAST_PAD) return count;
    float next[2][3] = {0};
    float first = toast->x+10, edge = toast->x;
    const float margin = 15; // 12 for the bubble plus the 2.5-unit toast outline
    toast->x = VIEW_W/2-192;
    toast->width = 384;
    for (float x = first; x <= toast->x-margin && count < layout->count; x += .125f) {
        for (int row = 0; row < 3 && count < layout->count; ++row) {
            for (int side = 0; side < 2 && count < layout->count; ++side) {
                if (x < next[side][row]) continue;
                Vector2 p = {side ? VIEW_W-x : x,toast->y-2+21*row};
                if (!clear_of_hud(layout,p,12)) continue;
                cells[count++] = p;
                next[side][row] = x+20.125f;
                edge = x+margin;
            }
        }
    }
    toast->x = edge;
    toast->width = VIEW_W-2*edge;
    return count;
}

// A sign can split each of the three rows beside the message. Sweep the
// street again with the fitted strip in place, including its outline and
// the Follow button. Only if still short, fit the temporary recipe banner
// inside its usual bounds. Keep the menu pinned through both retries.
static int fit_banners(Layout *layout, Vector2 *grid, Vector2 **cells, int count)
{
    Rectangle toast = layout->reserved[0];
    if (toast.width > TOAST_TEXT+2*TOAST_PAD || toast.width < 384) return count;
    Rectangle best = toast;
    int board = layout->discovery;
    bool compact = false;
    layout->reserved[0] = (Rectangle){445,toast.y-6,390,61};
    for (int pass = 0; count < layout->count && pass < (board ? 4 : 3); ++pass) {
        if (board && pass == 1) layout->reserved[board] = discovery_box(true);
        Vector2 *retry = *cells == grid ? grid+PICKUP_CAPACITY : grid;
        int sweep = board && pass ? pass-1 : pass;
        int n = gap_cells(layout,retry,sweep ? 60 : 40,sweep != 1,20.01f);
        n = above_rail(layout,retry,n);
        n = beside_build(layout,retry,n,false);
        n = rail_gaps(layout,retry,n);
        n = lower_gaps(layout,retry,n,false);
        if (n <= count) continue;
        *cells = retry;
        count = n;
        best = (Rectangle){448,toast.y,384,52};
        compact = board && pass;
    }
    layout->reserved[0] = best;
    if (board) layout->reserved[board] = discovery_box(compact);
    return count;
}

// A staggered pair of short rows fits above Speed. Check the discovery
// board and the edge signs here too, including when a sign is clipped.
static int last_gaps(const Layout *layout, Vector2 *cells, int count)
{
    Rectangle v = view_bounds();
    const Vector2 gaps[] = {
        {409+v.x,584.5f-v.y},{430+v.x,584.5f-v.y},{451+v.x,584.5f-v.y},
        {419.5f+v.x,601.75f-v.y},{440.5f+v.x,601.75f-v.y},{507+v.x,600-v.y},
        {766-v.x,586-v.y},{865-v.x,585-v.y},{886-v.x,585-v.y},
        {981-v.x,603-v.y},{1103.5f-v.x,604-v.y},{1268-v.x,57+v.y}
    };
    for (size_t i = 0; i < sizeof gaps/sizeof *gaps && count < layout->count; ++i)
        if (clear_of_hud(layout,gaps[i],12)) cells[count++] = gaps[i];
    return count;
}

// The trial sweep starts just under the hit diameter. Keep a little slack
// above 20^2 for rounding when converting accepted centers to rectangles.
static const float trial_diameter = 19.25f, clear_squared = 400.02f;

// Two individually valid sweeps can leave holes in different places.
// Match each new point to an old point it conflicts with. A failed search
// reaches one more new point than old: swap that whole group for a net
// gain of one. Use a queue so long alternating paths cost no stack frames.
static int combine_cells(Vector2 *cells, int count, const Vector2 *trial, int n, int room)
{
    if (!count || n == room) {
        memcpy(cells,trial,n*sizeof *cells);
        return n;
    }
    enum { FREE = -1, REPLACED = -2, NEIGHBORS = 6 };
    struct { uint16_t index[NEIGHBORS], count; } conflicts[PICKUP_CAPACITY];
    int owner[PICKUP_CAPACITY], seen[PICKUP_CAPACITY] = {0};
    int queue[PICKUP_CAPACITY], via[PICKUP_CAPACITY], parent[PICKUP_CAPACITY];
    int old = count;
    for (int i = 0; i < old; ++i) owner[i] = FREE;
    for (int root = 0; root < n && count < room; ++root) {
        int links = 0;
        for (int i = 0; i < old; ++i) {
            if (owner[i] == REPLACED || distance_squared(trial[root],cells[i]) > clear_squared) continue;
            if (links == NEIGHBORS) return count;
            conflicts[root].index[links++] = i;
        }
        conflicts[root].count = links;
        queue[0] = root;
        int end = 1, free_slot = FREE;
        for (int head = 0; head < end && free_slot == FREE; ++head) {
            int next = queue[head];
            for (int k = 0; k < conflicts[next].count; ++k) {
                int i = conflicts[next].index[k];
                if (owner[i] == REPLACED || seen[i] == root+1) continue;
                seen[i] = root+1;
                parent[i] = next;
                if (owner[i] == FREE) {
                    free_slot = i;
                    break;
                }
                via[owner[i]] = i;
                queue[end++] = owner[i];
            }
        }
        if (free_slot != FREE) {
            // Reverse the path to leave the prior matches intact elsewhere.
            int i = free_slot;
            while ((owner[i] = parent[i]) != root) i = via[owner[i]];
        } else {
            // All conflicts are inside this group. Further trials already
            // clear these new points since they came from the same sweep.
            for (int k = 1; k < end; ++k) {
                int i = via[queue[k]];
                cells[i] = trial[queue[k]];
                owner[i] = REPLACED;
            }
            cells[count++] = trial[root];
        }
    }
    return count;
}

// Separate neighboring centers and push them off signs. The provisional
// points never reach the display or click map. Local contacts limit work;
// verify each survivor against all reservations and accepted points.
typedef struct { uint16_t a, b; } Contact;

static int separate_cells(const Layout *layout, Vector2 *points, int n, Vector2 *out, int room)
{
    enum { CONTACTS = 10*PICKUP_CAPACITY, ROUNDS = 34, STEPS = 36, RAMP = 20 };
    _Static_assert(PICKUP_CAPACITY <= UINT16_MAX && MAX_RESERVED <= UINT16_MAX, "Extend contact indices");
    Contact contacts[CONTACTS];
    bool removed[PICKUP_CAPACITY] = {0};
    int pairs = 0, boxes = CONTACTS;
    Rectangle area = layout->area;
    float left = area.x+12, right = area.x+area.width-12;
    float top = area.y+12, bottom = area.y+area.height-12;
    // List the reservations beside each column in their original order, since
    // contacts push in turn. Allow the widest reach below plus one unit for
    // rounding; the exact tests still decide.
    unsigned char beside[BINS][MAX_RESERVED];
    int listed[BINS] = {0};
    for (int j = 0; j < layout->occupied; ++j) {
        Rectangle b = layout->reserved[j];
        float reach = 21+layout->corner[j];
        int last = scan_bin(b.x+b.width+reach);
        for (int k = scan_bin(b.x-reach); k <= last; ++k) beside[k][listed[k]++] = j;
    }
    int remaining = n, best = 0;
    for (int round = 0; round < ROUNDS && remaining > best; ++round) {
        // Refresh local contacts every other round. The initial push can
        // reach farther than the small adjustments in the following rounds.
        if (!(round%2)) {
            pairs = 0;
            boxes = CONTACTS;
            float reach = round ? 28 : 36, pad = round ? 18 : 20;
            for (int i = 0; i < n; ++i) {
                if (removed[i]) continue;
                Vector2 p = points[i];
                for (int j = i-1; j >= 0; --j) {
                    if (points[j].x+reach+(round ? 42 : 8) < p.x) break;
                    if (removed[j] || distance_squared(p,points[j]) >= reach*reach) continue;
                    if (pairs == boxes) return best;
                    contacts[pairs++] = (Contact){i,j};
                }
                int bin = scan_bin(p.x);
                for (int k = 0; k < listed[bin]; ++k) {
                    int j = beside[bin][k];
                    Rectangle b = layout->reserved[j];
                    float reach_box = pad+layout->corner[j];
                    if (p.x+reach_box <= b.x || p.x-reach_box >= b.x+b.width ||
                        p.y+reach_box <= b.y || p.y-reach_box >= b.y+b.height) continue;
                    if (pairs == boxes) return best;
                    contacts[--boxes] = (Contact){i,j};
                }
            }
        }
        float pressure[PICKUP_CAPACITY] = {0};
        const float relax = round == ROUNDS-1 ? 1.42f : 1.74f;
        for (int step = 0; step < STEPS; ++step) {
            // Increase spacing gradually to avoid displacing an entire row.
            float diameter = 20.015f;
            if (!round && step < RAMP) diameter = trial_diameter+(diameter-trial_diameter)*(step+1)/RAMP;
            for (int i = 0; i < pairs; ++i) {
                int a = contacts[i].a, b = contacts[i].b;
                float x = points[a].x-points[b].x, y = points[a].y-points[b].y;
                float d = x*x+y*y;
                if (d >= diameter*diameter || !d || removed[a] || removed[b]) continue;
                float push = .5f*relax*(diameter/sqrtf(d)-1);
                points[a].x += push*x;
                points[a].y += push*y;
                points[b].x -= push*x;
                points[b].y -= push*y;
                if (step == STEPS-1) {
                    pressure[a] += push;
                    pressure[b] += push;
                }
            }
            for (int i = CONTACTS-1; i >= boxes; --i) {
                Vector2 *p = &points[contacts[i].a];
                Rectangle b = layout->reserved[contacts[i].b];
                float margin = 12.01f+layout->corner[contacts[i].b];
                float x = p->x < b.x ? p->x-b.x : p->x > b.x+b.width ? p->x-b.x-b.width : 0;
                float y = p->y < b.y ? p->y-b.y : p->y > b.y+b.height ? p->y-b.y-b.height : 0;
                float d = x*x+y*y;
                if (d >= margin*margin || !d) continue;
                float push = relax*(margin/sqrtf(d)-1);
                p->x += push*x;
                p->y += push*y;
            }
            for (int i = 0; i < n; ++i) {
                Vector2 p = points[i];
                p.x = p.x < left ? left : p.x;
                p.y = p.y < top ? top : p.y;
                points[i] = (Vector2){p.x > right ? right : p.x,p.y > bottom ? bottom : p.y};
            }
        }
        int active = 0;
        for (int i = 0; i < n; ++i) active += pressure[i] > .0001f;
        if (active < 110 || round == ROUNDS-1) {
            Vector2 clear[PICKUP_CAPACITY];
            float rightmost[PICKUP_CAPACITY];
            int count = 0;
            for (int i = 0; i < n && count < room; ++i) {
                if (removed[i]) continue;
                int bin = scan_bin(points[i].x), k = 0;
                while (k < listed[bin] && clear_of_box(layout,beside[bin][k],points[i],12.001f)) ++k;
                if (k < listed[bin]) continue;
                // The sweep is still roughly left to right. Only skip a
                // prefix if its *furthest* point is safely out of reach.
                bool blocked = false;
                for (int j = count-1; j >= 0 && rightmost[j]+21 >= points[i].x; --j) {
                    if (distance_squared(points[i],clear[j]) > clear_squared) continue;
                    blocked = true;
                    break;
                }
                if (blocked) continue;
                rightmost[count] = count && rightmost[count-1] > points[i].x ? rightmost[count-1] : points[i].x;
                clear[count++] = points[i];
            }
            if (count > best) {
                memcpy(out,clear,count*sizeof *out);
                best = count;
            }
            if (best == room) break;
        }
        // Release just the most crowded point. Removing several at once
        // can lose a pickup when the rest would have settled on their own.
        int index = -1;
        float high = .0004f;
        for (int i = 0; i < n; ++i) {
            if (pressure[i] <= high) continue;
            high = pressure[i];
            index = i;
        }
        if (index >= 0) {
            removed[index] = true;
            --remaining;
        }
    }
    return best;
}

// Separate up to four opposing sweeps of one area and combine them.
static int fill_area(const Layout *layout, Vector2 *cells, int room)
{
    int best = 0;
    for (int pass = 0; pass < 4 && best < room; ++pass) {
        Vector2 points[PICKUP_CAPACITY], trial[PICKUP_CAPACITY];
        int n = gap_cells(layout,points,pass < 2 ? 40 : 48,!(pass%2),trial_diameter);
        int clear = separate_cells(layout,points,n,trial,room);
        best = combine_cells(cells,best,trial,clear,room);
    }
    return best;
}

// separate_cells expects its points roughly from left to right.
static void insert_point(Vector2 *points, int count, Vector2 p)
{
    for (; count && points[count-1].x > p.x; --count) points[count] = points[count-1];
    points[count] = p;
}

// Close the rows of one column that are within reach of a box.
enum { HOLE_PITCH = 3, HOLE_ROWS = VIEW_H/HOLE_PITCH };
static void close_rows(bool *closed, Vector2 top, Rectangle b, float reach)
{
    float dx = fmaxf(0,fmaxf(b.x-top.x,top.x-b.x-b.width));
    if (dx >= reach) return;
    float dy = sqrtf(reach*reach-dx*dx);
    int i = (int)ceilf(fmaxf(0,b.y-dy-top.y)/HOLE_PITCH);
    for (; i < HOLE_ROWS && top.y+i*HOLE_PITCH < b.y+b.height+dy; ++i) closed[i] = true;
}

// Add up to 60 provisional centers, widest holes first. A bubble needs a
// hole of radius 10; the separation has to win back whatever is missing.
static int widest_holes(const Layout *layout, Vector2 *points, int count, int shift)
{
    Rectangle a = layout->area;
    int rows = (int)((a.height-24-shift)/HOLE_PITCH)+1, limit = count+60;
    if (rows > HOLE_ROWS) return count;
    if (limit > PICKUP_CAPACITY) limit = PICKUP_CAPACITY;
    for (float r = 9.5f; r > 5; --r) {
        int first = 0;
        for (Vector2 top = {a.x+12+shift,a.y+12+shift}; top.x <= a.x+a.width-12; top.x += HOLE_PITCH) {
            bool closed[HOLE_ROWS] = {0};
            for (int i = 0; i < layout->occupied; ++i)
                close_rows(closed,top,layout->reserved[i],layout->corner[i]+2+r);
            while (first < count && points[first].x <= top.x-10-r) ++first;
            for (int i = first; i < count && points[i].x < top.x+10+r; ++i)
                close_rows(closed,top,(Rectangle){points[i].x,points[i].y,0,0},10+r);
            for (int i = 0; i < rows; ++i) {
                if (closed[i]) continue;
                if (count == limit) return count;
                Vector2 p = {top.x,top.y+i*HOLE_PITCH};
                insert_point(points,count++,p);
                close_rows(closed,top,(Rectangle){p.x,p.y,0,0},10+r);
            }
        }
    }
    return count;
}

// Let the whole area share the squeeze around those extra centers. Shift the
// grid of holes each time. The total is the same whichever set comes first,
// so keep the new centers: the next pass then starts from another layout.
static int top_up(const Layout *layout, Vector2 *cells, int count, int room, int passes)
{
    for (int pass = 0; pass < passes && count < room; ++pass) {
        Vector2 points[PICKUP_CAPACITY], trial[PICKUP_CAPACITY];
        int n = 0;
        for (; n < count; ++n) insert_point(points,n,cells[n]);
        n = widest_holes(layout,points,n,pass%HOLE_PITCH);
        n = separate_cells(layout,points,n,trial,room);
        count = combine_cells(trial,n,cells,count,room);
        memcpy(cells,trial,count*sizeof *cells);
    }
    return count;
}

// Everything painted on the two rails, with hover art and shadows. A round
// control is a short upright line plus its radius. Side -1 stays with the
// left edge of a wide view, 1 with the right edge and 0 with the center.
// Build and the worker strip are already among the reservations.
static const struct { int side; Rectangle box; float corner; } controls[] = {
    // Options, town name, coins, level with its alert, and jelly.
    {-1,{55,60,0,3.3f},33}, {-1,{70,29,309,67},0}, {0,{401,29,119,66},0}, {0,{520,60,0,0},31},
    {0,{573,29,119,66},0}, {0,{692,60,0,0},31}, {0,{716,28,0,0},15}, {0,{745,29,119,66},0}, {0,{864,60,0,0},31},
    // Clock, both zoom buttons and Home.
    {1,{917,29,56,62},0}, {1,{973,60,0,0},31},
    {1,{1057,60,0,3.2f},31.5f}, {1,{1141,60,0,3.2f},31.5f}, {1,{1225,60,0,3.2f},32.1f},
    // Journal, speed, and Finds with its count. Then Move, Pantry and the
    // label of Build.
    {-1,{12,580,384,127},0}, {-1,{405,614,110,71},0},
    {1,{809,635,0,5.1f},51.9f}, {1,{775,664,68,31},0}, {1,{841,604,0,0},17},
    {1,{925,635,0,5.1f},51.9f}, {1,{891,664,68,31},0}, {1,{1044,635,0,5.5f},54.9f}, {1,{1001,665,86,34},0},
    {1,{1134,661,92,42},0}
};

// The fixed rim positions leave room between the round controls. Sweep a
// rail like a narrow street with its controls as the signs. The bubbles stay
// 12 units inside its edges, so they cannot reach the street.
static int fill_rail(const Layout *layout, Vector2 *cells, int room, bool lower)
{
    Rectangle v = view_bounds();
    float y = lower ? -v.y : v.y;
    Layout rail = {.area={v.x,y+(lower ? 572.1f : .1f),v.width,lower ? 147.8f : 95.8f},.count=PICKUP_CAPACITY};
    for (size_t i = 0; i < sizeof controls/sizeof *controls; ++i) {
        Rectangle b = controls[i].box;
        if (lower != (b.y > VIEW_H/2)) continue;
        rail.reserved[rail.occupied] = (Rectangle){b.x-controls[i].side*v.x,b.y+y,b.width,b.height};
        rail.corner[rail.occupied++] = controls[i].corner;
    }
    for (int i = 0; i < layout->occupied; ++i) {
        Rectangle b = layout->reserved[i];
        float r = layout->corner[i];
        if (!CheckCollisionRecs((Rectangle){b.x-r,b.y-r,b.width+2*r,b.height+2*r},rail.area)) continue;
        if (rail.occupied == MAX_RESERVED) return 0;
        rail.reserved[rail.occupied] = b;
        rail.corner[rail.occupied++] = r;
    }
    return top_up(&rail,cells,fill_area(&rail,cells,room),room,4);
}

// First sweep the street again around the fixed rim positions. With rails,
// keep the best street so far, replace the rim and fill the last holes.
static int spread_pickups(Layout *layout, Vector2 *grid, Vector2 **cells, int count, bool rails)
{
    Rectangle toast = layout->reserved[0];
    if (toast.width > TOAST_TEXT+2*TOAST_PAD || toast.width < 384) return count;
    int board = layout->discovery;
    Rectangle previous = layout->reserved[board];
    if (board) layout->reserved[board] = discovery_box(true);
    layout->reserved[0] = (Rectangle){445,toast.y-6,390,61};
    Vector2 *retry = *cells == grid ? grid+PICKUP_CAPACITY : grid;
    int rim = 0, best = 0;
    if (rails) {
        // Follow Build's round outline too, with its hover art and shadow.
        Rectangle v = view_bounds(), a = layout->area;
        layout->reserved[2] = (Rectangle){1180-v.x,624-v.y,0,6.7f};
        layout->corner[2] = 67.8f;
        for (int i = 0; i < count; ++i) {
            Vector2 p = (*cells)[i];
            if (p.y > a.y && p.y < a.y+a.height) retry[best++] = p;
        }
        Vector2 rail[PICKUP_CAPACITY];
        rim = fill_rail(layout,rail,layout->count-best,true);
        rim += fill_rail(layout,rail+rim,layout->count-best-rim,false);
        best = top_up(layout,retry,best,layout->count-rim,9);
        memcpy(retry+best,rail,rim*sizeof *rail);
    } else {
        rim = above_rail(layout,retry,0);
        rim = beside_build(layout,retry,rim,true);
        rim = rail_gaps(layout,retry,rim);
        rim = lower_gaps(layout,retry,rim,true);
        rim = last_gaps(layout,retry,rim);
        // The street stays between y=108 and 564 at the minimum viewport.
        // Every rim position is at least 20.5 units away from that band.
        best = fill_area(layout,retry+rim,layout->count-rim);
    }
    if (rim+best > count) {
        layout->reserved[0] = (Rectangle){448,toast.y,384,52};
        *cells = retry;
        return rim+best;
    }
    if (board) layout->reserved[board] = previous;
    layout->reserved[0] = toast;
    return count;
}

// Only after exhausting rectangular layouts, follow the painted contours
// in address_plate and shake_porthole. A rounded rectangle is its inner
// rectangle plus a disk. Add that disk to the bubble for every clearance
// test, including the final check after separation. Leave the marquee alone.
static void round_plates(Layout *layout)
{
    for (int i = 0; i < layout->occupied; ++i) {
        if (!layout->plate_width[i]) continue;
        Rectangle b = layout->reserved[i];
        Vector2 p = {b.x+b.width/2,b.y+b.height/2};
        if (layout->porthole[i]) {
            float r = catalog[KELPSHAKE].width*(b.height/40)*.131f;
            // Cover the 1.03r shadow at y+.09r and both .239r studs at ±.92r.
            layout->reserved[i] = (Rectangle){p.x-.1f*r,p.y+.045f*r,.2f*r,0};
            layout->corner[i] = 1.09f*r;
        } else {
            // The ink is 32 units high, from -15 to +17, with .65 roundness.
            float z = b.height/34, w = layout->plate_width[i];
            float corner = 10.4f*z;
            layout->reserved[i] = (Rectangle){p.x-w/2+corner,p.y-15*z+corner,w-2*corner,32*z-2*corner};
            layout->corner[i] = corner+.01f;
        }
    }
}

static void place_markers(Layout *layout)
{
    if (!layout->count) return;
    Rectangle area = layout->area;
    float r = floorf(layout->markers[0].radius+7);
    int columns = area.width/(2*r), rows = area.height/(2*r);
    if (layout->count <= columns*rows) {
        int i = 0;
        while (i < layout->count && free_center(layout,i)) ++i;
        if (i == layout->count) return;
    }

    // Skip square grids that cannot fit even without reservations. Allow
    // an extra column and row for rounding at fractional viewport edges.
    while (r > 16 && (columns+1)*(rows+1) < layout->count) {
        --r;
        columns = area.width/(2*r);
        rows = area.height/(2*r);
    }

    // Keep the existing square grid whenever it fits. In a crowded town
    // with an activity menu open, offset alternate rows by one radius:
    // the circles remain two radii apart with a shorter vertical step.
    enum { MAX_CELLS = 2*PICKUP_CAPACITY };
    Vector2 grid[MAX_CELLS], *cells = grid;
    int count = 0;
    bool stagger = false;
    for (;;) {
        count = grid_cells(layout,cells,MAX_CELLS,r,stagger,0);
        if (count >= layout->count || r <= 12) break;
        if (r == 16 && !stagger) stagger = true;
        else --r;
    }
    // Slide the last grid first. If still short, tighten only the gaps:
    // centers stay at least 20.5 apart for the same radius-10 hit circles.
    static const struct { float half, inset; } retry[] = {
        {12,4},{12,6},{12,8},{11.5f,0},{11,0},{10.5f,0},
        {10.5f,8},{10.5f,4},{10.5f,6},{10.25f,0},{10.25f,6},{10.25f,4},{10.25f,8}
    };
    // A short grid fits in half the buffer; keep it while trying the other half.
    for (size_t i = 0; count < layout->count && i < sizeof retry/sizeof *retry; ++i) {
        Vector2 *shifted = cells == grid ? grid+PICKUP_CAPACITY : grid;
        int n = grid_cells(layout,shifted,PICKUP_CAPACITY,retry[i].half,true,retry[i].inset);
        if (n > count) {
            cells = shifted;
            count = n;
        }
    }
    // Keep both original sweeps. If still short, try fractional advances
    // at 40 then 60 scanlines per diameter, starting at opposite edges.
    for (int pass = 1; count < layout->count && pass <= 11; ++pass) {
        if (pass == 6) {
            // Only after every earlier layout fails, reclaim the blank
            // space beside a single digit. Protect the whole painted plate.
            for (int i = 0; i < layout->occupied; ++i) {
                Rectangle *box = &layout->reserved[i];
                float width = layout->plate_width[i];
                if (!width || width >= box->width) continue;
                box->x += (box->width-width)*.5f;
                box->width = width;
            }
        }
        if (pass == 9) use_margins(layout);
        Vector2 *packed = cells == grid ? grid+PICKUP_CAPACITY : grid;
        int sweep = pass % 3;
        int n = pass <= 2 ? packed_cells(layout,packed,pass) :
                gap_cells(layout,packed,sweep == 0 ? 40 : 60,sweep != 1,20.01f);
        if (n > count) {
            cells = packed;
            count = n;
        }
    }
    if (count < layout->count) count = above_rail(layout,cells,count);
    if (count < layout->count) count = beside_build(layout,cells,count,false);
    if (count < layout->count) count = rail_gaps(layout,cells,count);
    if (count < layout->count) count = lower_gaps(layout,cells,count,false);
    if (count < layout->count) count = beside_toast(layout,cells,count);
    if (count < layout->count) count = fit_banners(layout,grid,&cells,count);
    if (count < layout->count) count = last_gaps(layout,cells,count);
    if (count < layout->count) count = spread_pickups(layout,grid,&cells,count,false);
    if (count < layout->count) {
        round_plates(layout);
        count = spread_pickups(layout,grid,&cells,count,false);
    }
    if (count < layout->count) count = spread_pickups(layout,grid,&cells,count,true);
    if (count < layout->count) layout->count = count;
    for (int i = 0; i < layout->count; ++i) {
        Marker *m = &layout->markers[i];
        int best = 0;
        float nearest = distance_squared(m->target,cells[0]);
        for (int j = 1; j < count; ++j) {
            float distance = distance_squared(m->target,cells[j]);
            if (distance < nearest) {
                nearest = distance;
                best = j;
            }
        }
        m->center = cells[best];
        m->radius = fminf(m->radius,r-7);
        cells[best] = cells[--count];
    }
}

static void add_marker(Layout *layout, Vector2 source, Vector2 target, ActionType type, int slot, int food)
{
    if (layout->count == PICKUP_CAPACITY) return;
    layout->markers[layout->count++] = (Marker){
        .source=source,.target=target,.action={type,slot},.food=food,.radius=layout->radius
    };
}

static Station building_station(int kind)
{
    switch (kind) {
    case KRUSTY_KRAB: return GRILL;
    case BAKERY: return OVEN;
    case PINEAPPLE: return HOME_KITCHEN;
    case MARKET: return FRUIT;
    case JUICE_BAR: return JUICER;
    case KELPSHAKE: return SHAKE_BAR;
    case ICE_CREAM: return FREEZER;
    case FLOWER_SHOP: return FLORIST;
    case PERFUME_SHOP: return PERFUMERY;
    case CHUMINATOR: return CHUM_MILL;
    case CHUM_BUCKET: return CHUM_GRILL;
    default: return STATION_COUNT;
    }
}

// A roof or crown can be visible even when the base is below the screen.
static bool visible_column(Rectangle view, Vector2 base, float top)
{
    return base.x >= view.x && base.x < view.x+view.width &&
           base.y >= view.y && top < view.y+view.height;
}

// Size the rows by owned slots. Collecting one job leaves a gap so the
// remaining jobs keep their preferred positions, even when some are running.
static Vector2 slot_target(const Layout *layout, Vector2 roof, float avoid_width, int slots, int ordinal)
{
    float r = layout->radius;
    int width = slots > 6 ? 4 : 3;
    int row = ordinal / width;
    int columns = slots - row*width;
    if (columns > width) columns = width;
    if (avoid_width > 0) {
        // When the HUD would push a row down onto the sign or stopper,
        // place both rows beside the shop before resolving other collisions.
        Rectangle toast = layout->reserved[0];
        float top = roof.y-r-15 - ((slots-1)/width)*2*(r+8);
        float min_y = toast.y+toast.height+r+8;
        if (top < min_y) {
            float half = (slots < width ? slots : width)*(r+8);
            float offset = half+avoid_width*.5f;
            bool right = roof.x+offset+half <= layout->area.x+layout->area.width;
            roof.x += right ? offset : -offset;
            roof.y += min_y-top;
        }
    }
    return (Vector2){roof.x + (2*(ordinal%width)-columns+1)*(r+8),
                     roof.y - r - 15 - row*2*(r+8)};
}

// A compact grid spans the whole street. Protect every visible address,
// including the original's 1 and the second grill's illuminated 2.
static Rectangle reserve_number(Layout *layout, const Ui *ui, Object o, int facing, const CityBranch *b)
{
    Rectangle box = object_box(ui->game,ui->art,o,facing);
    float width;
    Rectangle plate = shop_number_box(ui->game,o.kind,box,facing,b,&width);
    if (plate.width && layout->occupied+layout->edge_signs < MAX_RESERVED-1) {
        // Save edge signs at the other end until we need the margins.
        int slot;
        if (CheckCollisionRecs(plate,layout->area)) slot = layout->occupied++;
        else if (CheckCollisionRecs(plate,view_bounds())) slot = MAX_RESERVED-1-layout->edge_signs++;
        else return box;
        layout->reserved[slot] = plate;
        layout->plate_width[slot] = width;
        layout->porthole[slot] = o.kind == KELPSHAKE;
    }
    return box;
}

static void gather_markers(Layout *layout, const Ui *ui)
{
    static const float roof_height[KIND_COUNT] = {
        [PINEAPPLE] = 151, [DAVE_HOME] = 165, [ROCK_HOME] = 76, [MOAI] = 130,
        [BAKERY] = 114, [KRUSTY_KRAB] = 107, [MARKET] = 180, [JUICE_BAR] = 128, [KELPSHAKE] = 199,
        [ICE_CREAM] = 93, [ANCHOR_HOME] = 154, [CINEMA] = 126, [JAIL] = 144,
        [FLOWER_SHOP] = 119, [PERFUME_SHOP] = 168,
        [TREEDOME] = 156, [JUDY_HOME] = 165, [HARRY_HOME] = 160, [GYM] = 119, [PUFF_HOME] = 108,
        [CHUMINATOR] = 96, [CHUM_BUCKET] = 163, [WORKSHOP] = 129, [POLICE_STATION] = 138,
    };
    const Game *g = ui->game;
    Rectangle view = view_bounds();
    layout->area = (Rectangle){view.x+5,view.y+118,view.width-10,566-118-2*view.y};
    // Keep targets stable and exposed while successive collection toasts fade.
    float strip = TOAST_TEXT+2*TOAST_PAD;
    layout->reserved[layout->occupied++] = (Rectangle){(VIEW_W-strip)/2,view.y+110,strip,52};
    layout->reserved[layout->occupied++] = tray_box();
    layout->reserved[layout->occupied++] = (Rectangle){1117-view.x,561-view.y,126,126}; // Build
    if (g->discovery_ticks > 0) {
        layout->discovery = layout->occupied;
        layout->reserved[layout->occupied++] = discovery_box(false);
    }
    for (int i = 0; i < FIND_COUNT; ++i)
        if (g->day.finds.item[i].tile) layout->reserved[layout->occupied++] = ground_find_box(g,i);
    if (g->activity_open && g->focus_left > 0 && resident_available(g,g->focus_who)) {
        Rectangle b = g->activity_box; // Include the popup's three-pixel hit margin.
        layout->reserved[layout->occupied++] = (Rectangle){b.x-3,b.y-3,b.width+6,b.height+6};
    }
    // Keep building targets stationary as pedestrians walk past. During
    // meal dragging these bubbles yield to the moving wish clouds instead.
    float z = zoom_scale(g->camera.zoom);
    float r = layout->radius = fminf(32, 18+8*z);
    const Job *jobs = g->day.kitchen.jobs;
    int plot = 0, pots = 0;
    for (int i = 0; i < g->town.count; ++i) {
        Object o = g->town.objects[i];
        if (o.kind == NET_STORE || orchard_kind(o.kind)) continue;
        int lot = 0;
        if (o.kind != GARDEN && o.kind != KRUSTY_KRAB && o.kind != FLOWER_POT) {
            while (lot < LOT_COUNT && lot_kinds[lot] != o.kind) ++lot;
            if (lot == LOT_COUNT) continue;
        }
        Footprint f = town_footprint(&g->town,footprints,i);
        Vector2 p = cell_screen(g->camera,o.x+(f.w-1)/2.f,o.y+(f.h-1)/2.f);
        if (o.kind == GARDEN || o.kind == FLOWER_POT) {
            bool pot = o.kind == FLOWER_POT;
            int slot;
            if (pot) {
                // day_town appends pots in order. Check the live position too:
                // a partially rebuilt view may still have the prior ordering.
                int index = pot_lot(pots);
                int ordinal = day_placed(&g->day,index) && g->day.lots[index].x == o.x &&
                              g->day.lots[index].y == o.y ? pots : day_pot_at(&g->day,(Cell){o.x,o.y});
                ++pots;
                slot = job_slot(POTS,ordinal);
            } else slot = job_slot(FARM,plot++);
            if (slot < 0 || !in_view(p) || jobs[slot].food < 0 || jobs[slot].ticks) continue;
            // Fan out from the back, left and right plots of the starter patch.
            float side = slot == 1 ? -1 : slot == 2 ? 1 : 0;
            Vector2 target = {p.x + side*(r+12), pot ? p.y-r-76*z : p.y-(side ? r+14 : 2*r+20)-10*z};
            add_marker(layout,p,target,ACT_COLLECT,slot,jobs[slot].food);
            continue;
        }

        Station station = building_station(o.kind);
        if (city_branch_count(g->city) && branch_slots(station))
            reserve_number(layout,ui,o,g->town.flipped[i],NULL);
        // Cull before adjusting for the HUD or spreading out jobs.
        Vector2 roof = {p.x,p.y - z*roof_height[o.kind]};
        if (o.kind == ROCK_HOME && g->day.work[PATRICK].phase == WORK_OUTSIDE)
            roof.y -= 86*z;
        if (!visible_column(view,p,roof.y)) continue;
        Vector2 target = {roof.x,roof.y-r-15};
        if (o.kind == POLICE_STATION) {
            for (int who = OFFICER_TALL; who <= OFFICER_SHORT; ++who) {
                if (day_rent_left(&g->day,who)) continue;
                target.x = roof.x + (who == OFFICER_TALL ? -1 : 1)*(r+9);
                add_marker(layout,roof,target,ACT_POLICE_RENT,who,-1);
            }
            continue;
        }
        if (station == STATION_COUNT) {
            if (!day_rent_left(&g->day,day_tenant(lot)))
                add_marker(layout,roof,target,ACT_RENT,lot,-1);
            continue;
        }
        // Reserve position zero for home rent.
        int home = station == HOME_KITCHEN;
        int slots = day_slots(&g->day,station) + home;
        float avoid = station == FLORIST || station == PERFUMERY ? catalog[o.kind].width*z : 0;
        for (int j = 0; j < slots; ++j) {
            target = slot_target(layout,roof,avoid,slots,j);
            if (home && !j) {
                if (!day_rent_left(&g->day,SPONGEBOB))
                    add_marker(layout,roof,target,ACT_RENT,lot,-1);
            } else {
                int slot = job_slot(station,j-home);
                if (jobs[slot].food >= 0 && !jobs[slot].ticks)
                    add_marker(layout,roof,target,ACT_COLLECT,slot,jobs[slot].food);
            }
        }
    }

    for (size_t i = 0; i < city_branch_count(g->city); ++i) {
        const CityBranch *b = city_branch(g->city,i);
        if (b->id == g->branch_moving) continue;
        int kind = chain_kind(b->station);
        Footprint f = oriented(footprints[kind],b->facing);
        Vector2 base = cell_screen(g->camera,b->at.x+(f.w-1)*.5f,b->at.y+(f.h-1)*.5f);
        Vector2 roof = {base.x,base.y-(grill_marquee(b) ? 138 : roof_height[kind])*z};
        float avoid = b->station == FLORIST || b->station == PERFUMERY ? catalog[kind].width*z : 0;
        Rectangle box = reserve_number(layout,ui,branch_object(b),b->facing,b);
        if (b->number > 2) {
            roof.y = box.y;
            avoid = box.width;
        }
        if (b->construction || !visible_column(view,base,roof.y)) continue;
        for (int j = 0; j < b->slots && j < BRANCH_JOB_COUNT; ++j) {
            Job job = b->jobs[j];
            if (job.food < 0 || job.ticks) continue;
            Vector2 target = slot_target(layout,roof,avoid,b->slots,j);
            add_marker(layout,roof,target,ACT_BRANCH_PICKUP,(int)i*BRANCH_JOB_COUNT+j,job.food);
        }
    }

    // Let ripe trees spread around existing jobs without moving those targets.
    int trees = 0;
    for (int i = 0; i < g->town.count; ++i) {
        Object o = g->town.objects[i];
        if (!orchard_kind(o.kind)) continue;
        int slot = trees++;
        if (slot >= TREE_LIMIT || g->day.trees[slot].x != o.x || g->day.trees[slot].y != o.y)
            slot = day_tree_at(&g->day,(Cell){o.x,o.y});
        if (slot < 0 || g->day.trees[slot].kind != o.kind || g->day.trees[slot].ticks) continue;
        Vector2 p = cell_screen(g->camera,o.x,o.y);
        Vector2 crown = {p.x,object_box(g,ui->art,o,0).y};
        if (!visible_column(view,p,crown.y)) continue;
        Vector2 target = {crown.x,crown.y-r-15};
        add_marker(layout,crown,target,ACT_HARVEST_TREE,slot,tree_defs[o.kind-APPLE_TREE].food);
    }

    // Place smaller clearing bubbles last so they yield to all existing
    // pickups. Keep the same target when the timer turns into a reward.
    layout->radius = fminf(23, 15+4*z);
    for (int i = 0; i < CLEAR_JOB_COUNT; ++i) {
        const ClearingJob *job = &g->day.clearing[i];
        SceneryHit piece;
        if (!job->kind || !scenery_piece(g,ui->art,job->cell,job->part,&piece) ||
            piece.kind != job->kind) continue;
        Rectangle box = piece.box;
        if (!CheckCollisionRecs(box,view)) continue;
        Vector2 source = {box.x + box.width*.5f, box.y + box.height*.35f};
        Vector2 target = {source.x, box.y-layout->radius-9};
        add_marker(layout,source,target,ACT_CLEAR_JOB,i,-1);
    }
}

// Hover and draw often gather exactly the same geometry. Keep one placement
// on the UI thread; sources, actions and food always come from the live town.
typedef struct {
    Rectangle view, area, reserved[MAX_RESERVED], placed_toast, placed_discovery;
    float plate_width[MAX_RESERVED];
    bool porthole[MAX_RESERVED];
    int occupied, edge_signs, requested, placed, discovery;
    struct {
        Vector2 target, center;
        float radius, placed_radius;
    } markers[PICKUP_CAPACITY];
} PlacementCache;

static bool same_geometry(const PlacementCache *cache, const Layout *layout)
{
    // The last sweep also uses the exact viewport and the deferred signs
    // at the far end of the (zero-initialized) reservations array.
    Rectangle view = view_bounds();
    if (cache->requested != layout->count || cache->occupied != layout->occupied ||
        cache->discovery != layout->discovery ||
        cache->edge_signs != layout->edge_signs || memcmp(&cache->view,&view,sizeof view) ||
        memcmp(&cache->area,&layout->area,sizeof layout->area) ||
        memcmp(cache->reserved,layout->reserved,sizeof layout->reserved) ||
        memcmp(cache->plate_width,layout->plate_width,sizeof layout->plate_width) ||
        memcmp(cache->porthole,layout->porthole,sizeof layout->porthole))
        return false;
    for (int i = 0; i < layout->count; ++i) {
        const Marker *m = &layout->markers[i];
        if (cache->markers[i].radius != m->radius ||
            memcmp(&cache->markers[i].target,&m->target,sizeof m->target)) return false;
    }
    return true;
}

static void place_cached(Layout *layout)
{
    static _Thread_local PlacementCache last;
    if (!layout->count) return;
    if (same_geometry(&last,layout)) {
        layout->count = last.placed;
        layout->reserved[0] = last.placed_toast;
        if (layout->discovery) layout->reserved[layout->discovery] = last.placed_discovery;
        for (int i = 0; i < layout->count; ++i) {
            layout->markers[i].center = last.markers[i].center;
            layout->markers[i].radius = last.markers[i].placed_radius;
        }
        return;
    }

    // Save inputs before placement can narrow signs, shrink radii or drop a tail.
    last.view = view_bounds();
    last.area = layout->area;
    last.occupied = layout->occupied;
    last.edge_signs = layout->edge_signs;
    last.discovery = layout->discovery;
    memcpy(last.reserved,layout->reserved,sizeof layout->reserved);
    memcpy(last.plate_width,layout->plate_width,sizeof layout->plate_width);
    memcpy(last.porthole,layout->porthole,sizeof layout->porthole);
    last.requested = layout->count;
    for (int i = 0; i < layout->count; ++i) {
        last.markers[i].target = layout->markers[i].target;
        last.markers[i].radius = layout->markers[i].radius;
    }
    place_markers(layout);
    last.placed_toast = layout->reserved[0];
    if (layout->discovery) last.placed_discovery = layout->reserved[layout->discovery];
    last.placed = layout->count;
    for (int i = 0; i < layout->count; ++i) {
        last.markers[i].center = layout->markers[i].center;
        last.markers[i].placed_radius = layout->markers[i].radius;
    }
}

static void trail(const Ui *ui, Vector2 source, Vector2 p, float r, Color tint)
{
    float length = hypotf(source.x-p.x,source.y-p.y);
    if (length < r+8) return;
    int dots = (int)fminf(6,1+(length-r-8)/15);
    for (int i = 0; i < dots; ++i) {
        float t = (i+.65f)/dots;
        Vector2 q = between(source,p,t*(length-r)/length);
        ui_image(ui,ui->art->ui[UI_BUBBLE],square(q,3+4*t),tint,true);
    }
}

void pickup_bubbles(Ui *ui)
{
    pickup_targets(ui,NULL);
}

int pickup_targets(Ui *ui, Rectangle bounds[PICKUP_CAPACITY])
{
    return pickup_layout(ui,bounds,NULL);
}

int pickup_layout(Ui *ui, Rectangle bounds[PICKUP_CAPACITY], PickupHud *hud)
{
    Layout layout = {0};
    gather_markers(&layout,ui);
    place_cached(&layout);
    if (hud) {
        hud->toast_text = layout.reserved[0].width-2*TOAST_PAD;
        hud->compact_discovery = layout.discovery && layout.reserved[layout.discovery].width == discovery_box(true).width;
    }
    Color tint = ui->draw ? bubble_tint(ui->game->sky_ticks) : WHITE;
    if (ui->draw)
        for (int i = 0; i < layout.count; ++i) {
            Marker m = layout.markers[i];
            trail(ui,m.source,m.center,m.radius,tint);
        }
    float time = (float)fmod(seconds(ui->game), 120*PI);
    for (int i = 0; i < layout.count; ++i) {
        Marker m = layout.markers[i];
        float r = m.radius;
        if (bounds) bounds[i] = square(m.center,r+7);
        bool hot = ui_hover_circle(ui,m.center,r+5);
        if (hot) ui->act = m.action;
        if (!ui->draw) continue;
        const FirstDay *day = &ui->game->day;
        int slot = m.action.value;
        bool clearing = m.action.type == ACT_CLEAR_JOB;
        int yield = m.action.type == ACT_HARVEST_TREE ? day->trees[slot].yield : 0;
        float phase = time*2.5f + (m.action.type == ACT_RENT ? -1-slot : slot)*1.7f;
        // On the tightest grids the ordinary 20-pixel fruit count and
        // warning would cover one another. Keep both inside the hit cell.
        bool compact = r < 16;
        float extent = r+7;
        Vector2 p = {m.center.x,m.center.y + (compact ? 1 : 2.5f)*sinf(phase)};
        float size = hot ? r+3 : compact ? r+2 : r;
        Color sea = ColorTint(UI_SEA,tint);
        DrawCircleV((Vector2){p.x,p.y+2},size+1,ColorAlpha(sea,.36f));
        bool full = yield ? day->kitchen.stock[m.food] > city_stock_limit(ui->game->city,day,m.food)-yield :
                            m.food >= 0 && !city_batch_fits(ui->game->city,day,m.food);
        DrawCircleV(p,size,ColorAlpha(full ? UI_HONEY : ColorTint(UI_AQUA,tint),.75f));
        DrawRing(p,size-1,size+2,0,360,48,hot ? UI_HONEY : full ? UI_CORAL : sea);
        ui_image(ui,ui->art->ui[UI_BUBBLE],square(p,size),ColorAlpha(tint,.82f),false);
        DrawRing(p,size-2,size,0,360,48,tint);
        if (size > 9) DrawRing(p,size-7,size-4,207,250,10,tint);
        DrawCircleV((Vector2){p.x-size*.34f,p.y-size*.74f},size*.09f,tint);
        int ticks = clearing ? day->clearing[slot].ticks : 0;
        if (hot && ticks > 0) {
            int left = (ticks-1)/SIM_HZ + 1;
            const char *label = city_work_queued(ui->game->city,day,&day->clearing[slot].ticks) ?
                                "Wait" : TextFormat("%d:%02d",left/60,left%60);
            Font font = ui->art->title;
            ui_text(ui,font,label,p,ui_fit(font,label,20,size*1.72f),UI_CREAM);
        } else {
            Texture2D icon = clearing ? ui->art->ui[ticks ? UI_TIMER : UI_XP] :
                             m.food < 0 ? ui->art->ui[UI_COINS] : ui->art->food[m.food];
            Vector2 image = p;
            if (compact && (yield || full)) image.x -= size*.2f;
            ui_image(ui,icon,square(image,size*.69f),tint,true);
            if (m.action.type == ACT_POLICE_RENT) {
                Vector2 badge = {p.x-size*.48f,p.y+size*.43f};
                Color trim = ColorTint(slot == OFFICER_TALL ? UI_AQUA : UI_CORAL,tint);
                DrawRing(p,size-2,size+1,0,360,48,trim);
                DrawCircleV(badge,size*.51f,trim);
                DrawCircleV(badge,size*.44f,sea);
                ui_image(ui,ui->art->people[slot],square(badge,size*.38f),tint,true);
            }
            if (yield) {
                Vector2 count = compact ? (Vector2){m.center.x+extent*.33f,m.center.y+extent*.45f} :
                                          (Vector2){p.x+size*.46f,p.y+size*.46f};
                float badge = compact ? extent*.4f : 10;
                DrawCircleV(count,badge,UI_SEA);
                ui_text(ui,ui->art->title,TextFormat("%d",yield),count,badge*1.8f,UI_CREAM);
            }
        }
        Vector2 shine = compact ? (Vector2){m.center.x+extent*.33f,m.center.y-extent*.45f} :
                                  (Vector2){p.x+size*.63f,p.y-size*.69f};
        float badge = compact ? extent*.4f : 11;
        if (full) {
            DrawCircleV(shine,badge,UI_SEA);
            ui_text(ui,ui->art->title,"!",shine,compact ? badge*1.9f : 21,UI_HONEY);
        } else sparkle(shine,hot ? badge : fminf(badge,3+6*powf(fmaxf(0,cosf(phase)),6)),tint);
    }
    return layout.count;
}

static void begin(Game *g, Vector2 origin, int food, Payout paid)
{
    Pickups *fx = &g->pickups;
    fx->bursts[fx->next] = (PickupBurst){origin, seconds(g), food, paid.coins, paid.xp,
                                         paid.jelly, g->panel == DESTINATION_PANEL ? g->destination.map+1 : 0};
    fx->next = (fx->next+1) % PICKUP_CAPACITY;
    if (fx->count < PICKUP_CAPACITY) ++fx->count;
}

void pickup_begin(Game *g, int food, int coins, int xp)
{
    begin(g,g->pointer,food,(Payout){coins,xp,0});
}

void pickup_reward(Game *g, Vector2 origin, Payout paid)
{
    begin(g,origin,-1,paid);
}

static void pop(const Ui *ui, Vector2 origin, float t)
{
    if (t >= 1) return;
    Color tint = bubble_tint(ui->game->sky_ticks);
    for (int i = 0; i < 12; ++i) {
        float angle = i*PI/6 + .22f;
        float d = 12 + (40 + 13*(i%3))*t*(2-t);
        Vector2 p = {origin.x+d*cosf(angle),origin.y+d*sinf(angle)-42*t*t};
        float r = (7 + i%5)*(1-t*t);
        if (i%3 == 0) sparkle(p,r,ColorTint(UI_CREAM,tint));
        else ui_image(ui,ui->art->ui[UI_BUBBLE],square(p,r),ColorAlpha(tint,1-t*t),false);
    }
}

static Vector2 arc(Vector2 from, Vector2 to, float t)
{
    Vector2 p = between(from,to,t*t*(3-2*t));
    float top = view_bounds().y;
    float height = fminf(124,.35f*(from.y+to.y-2*top));
    p.y -= fminf(height,p.y-top-32)*4*t*(1-t);
    return p;
}

static void flight(const Ui *ui, Texture2D icon, Vector2 from, Vector2 to, float age, float r)
{
    float t = age/.74f;
    if (t < 0 || t >= 1.25f) return;
    // Leave the street lighting behind as the reward reaches the HUD.
    Color tint = ColorLerp(bubble_tint(ui->game->sky_ticks),WHITE,fminf(1,t));
    for (int i = 1; i <= 7; ++i) {
        float u = t-i*.035f;
        if (u < 0 || u >= 1) continue;
        Vector2 p = arc(from,to,u);
        p.y += 8*sinf(i*4.f);
        sparkle(p,9-i,i%2 ? tint : ColorTint(UI_HONEY,tint));
    }
    if (t < 1) {
        float scale = 1+.28f*sinf(PI*t)-.42f*t*t;
        ui_image(ui,icon,square(arc(from,to,t),r*scale),tint,true);
    } else {
        float pulse = sinf((t-1)*4*PI);
        for (int i = 0; i < 5; ++i) {
            float a = i*2*PI/5;
            sparkle((Vector2){to.x+32*cosf(a),to.y+32*sinf(a)},10*pulse,UI_CREAM);
        }
    }
}

void pickup_effects(Ui *ui)
{
    const Game *g = ui->game;
    if (!ui->draw || g->mode != STORY || g->panel == PAUSE_PANEL ||
        g->panel == HELP_PANEL || g->panel == RESET_PANEL || g->panel == SOUND_PANEL) return;
    // Meal rewards have their own clock and follow the resident even when
    // the player has already panned over to serve the next wish.
    int scene = g->panel == DESTINATION_PANEL ? g->destination.map+1 : 0;
    Rectangle view = view_bounds();
    Vector2 coins = {scene ? 399+view.x : 432,view.y+60};
    Vector2 xp = {scene ? 239+view.x : 604,view.y+60};
    Vector2 jelly = {scene ? 1085-view.x : 776,view.y+60};
    Vector2 pantry = {1044-view.x,635-view.y};
    if (g->panel == PASSPORT_PANEL) jelly = (Vector2){940,495};
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (!g->meals[i].left) continue;
        bool shore = lagoon_busy(&g->day,i);
        if (scene != (shore ? LAGOON+1 : 0)) continue;
        // Fit the staggered flights and the last arrival sparkle before landing.
        float age = (meal_frame(g,i) - MEAL_REWARD_TICK) * 1.08f / (MEAL_TICKS-MEAL_REWARD_TICK);
        if (age < 0) continue;
        Rectangle b = shore ? lagoon_box(g,g->destination.views[LAGOON],NULL) : resident_box(g,i);
        if (shore && !b.width) continue;
        Vector2 p = {b.x+(meal_left(g,i) ? b.width+26 : -26),b.y+b.height*.35f};
        Payout paid = g->meals[i].paid;
        pop(ui,p,age/.46f);
        if (paid.coins) flight(ui,ui->art->ui[UI_COINS],p,coins,age,23);
        if (paid.xp) flight(ui,ui->art->ui[UI_XP],p,xp,age-.14f,20);
        if (paid.jelly) flight(ui,ui->art->ui[UI_JELLY],p,jelly,age-.07f,20);
    }
    double now = seconds(g);
    for (int i = 0; i < g->pickups.count; ++i) {
        PickupBurst b = g->pickups.bursts[i];
        if (b.scene != scene) continue;
        float age = (float)(now-b.start);
        if (age < 0 || age > 1.2f) continue;
        pop(ui,b.origin,age/.46f);
        if (b.food == PANTRY_WOOD) {
            flight(ui,ui->art->ui[UI_DRIFTWOOD],b.origin,pantry,age,26);
        } else if (b.food >= 0 && b.food < FOOD_COUNT) {
            Vector2 to = wish_food(b.food) ? meal_center(g,b.food) : pantry;
            // A visible row can have negative x on a wide screen.
            if (to.y < 0) {
                Rectangle tray = tray_box();
                to = (Vector2){tray.x+tray.width/2,tray.y+28};
            }
            flight(ui,ui->art->food[b.food],b.origin,to,age,26);
        }
        if (b.coins > 0)
            flight(ui,ui->art->ui[UI_COINS],b.origin,coins,
                   age-(b.food < 0 ? 0 : .10f),23);
        if (b.xp > 0)
            flight(ui,ui->art->ui[UI_XP],b.origin,xp,age-.20f,20);
        if (b.jelly > 0)
            flight(ui,ui->art->ui[UI_JELLY],b.origin,jelly,age-.10f,20);
    }
}
