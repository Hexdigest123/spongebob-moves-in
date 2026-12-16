#include "ui/widgets.h"
#include "platform/intro.h"

#include <stddef.h>

typedef struct {
    Movie movie;
    Resident star;
    Kind setting;
    const char *name, *title, *second;
    const char *hint, *more;
    Color sky;
} Film;

// Movies.csv and EN_Sheet1.xml, with line breaks for the desktop cards.
static const Film films[] = {
    {MOVIE_INTRO, SPONGEBOB, PINEAPPLE, "Intro", "Greetings From", "Bikini Bottom",
     NULL, NULL, {45, 186, 218, 255}},
    {MOVIE_SPONGEBOB, SPONGEBOB, PINEAPPLE, "SpongeBob", "Color Me Happy!", NULL,
     "Finish the Pineapple.", NULL, {65, 189, 171, 255}},
    {MOVIE_KRABS, KRABS, KRUSTY_KRAB, "Mr. Krabs", "Birth of the", "Krusty Crew",
     "Put your first Krabby Patty", "on the grill.", {248, 156, 95, 255}},
    {MOVIE_PATRICK, PATRICK, ROCK_HOME, "Patrick", "Rock, Sweet Rock", NULL,
     "Finish Patrick's Rock.", NULL, {180, 137, 213, 255}},
    {MOVIE_SQUIDWARD, SQUIDWARD, MOAI, "Squidward", "Misery Doesn't", "Love Company",
     "Finish Squidward's house.", NULL, {90, 163, 209, 255}},
    {MOVIE_SANDY, SANDY, TREEDOME, "Sandy", "Welcome to the", "Neighborhood",
     "Finish the Treedome.", NULL, {95, 191, 131, 255}},
    {MOVIE_PLANKTON, PLANKTON, CHUM_BUCKET, "Plankton", "World Domination:", "The Beginning",
     "Finish the Chum Bucket.", NULL, {130, 123, 194, 255}},
};
_Static_assert(sizeof films / sizeof films[0] == MOVIE_COUNT, "Missing film card");

bool film_unlocked(const FirstDay *d, int movie)
{
    switch (movie) {
    case MOVIE_INTRO:     return true;
    case MOVIE_SPONGEBOB: return day_built(d, PINEAPPLE_LOT);
    case MOVIE_KRABS:     return (d->harvests & FIRST_BURGER) != 0;
    case MOVIE_PATRICK:   return day_built(d, PATRICK_LOT);
    case MOVIE_SQUIDWARD: return day_built(d, SQUIDWARD_LOT);
    case MOVIE_SANDY:     return day_built(d, SANDY_LOT);
    case MOVIE_PLANKTON:  return day_built(d, CHUM_LOT);
    default:              return false;
    }
}

static void still(const Ui *ui, const Film *film, int x, int y)
{
    const Art *art = ui->art;
    DrawRectangleGradientV(x-119, y, 238, 103, film->sky, (Color){182, 244, 241, 255});
    DrawRectangle(x-119, y+84, 238, 19, UI_PARCH);
    for (int i = 0; i < 6; i++) {
        DrawRectangle(x-133, y+3+17*i, 9, 10, UI_PARCH);
        DrawRectangle(x+124, y+3+17*i, 9, 10, UI_PARCH);
    }
    if (film->movie == MOVIE_INTRO) {
        ui_image(ui, art->objects[ROCK_HOME], (Rectangle){x-115,y+33,80,62}, WHITE, true);
        ui_image(ui, art->objects[MOAI], (Rectangle){x-38,y+12,76,82}, WHITE, true);
        ui_image(ui, art->objects[PINEAPPLE], (Rectangle){x+34,y+4,80,92}, WHITE, true);
    } else {
        ui_image(ui, art->objects[film->setting], (Rectangle){x-10,y+6,117,87}, WHITE, true);
        ui_image(ui, art->people[film->star], (Rectangle){x-107,y+3,108,97}, WHITE, true);
    }
}

static void caption(const Ui *ui, Font font, const char *line, const char *second,
                    int x, int y, int size, Color color)
{
    if (second) y -= size/2;
    ui_text(ui, font, line, (Vector2){x,y}, ui_fit(font,line,size,252), color);
    if (second)
        ui_text(ui, font, second, (Vector2){x,y+size}, ui_fit(font,second,size,252), color);
}

static void card(Ui *ui, const Film *film, int x, int y, bool unlocked)
{
    bool available = (ui->game->films_available & (1u << film->movie)) != 0;
    bool playable = unlocked && available;
    Rectangle r = {x-139,y,278,272};
    ui_block(ui, r);
    if (ui->draw) {
        Font font = ui_font(&ui->art->title);
        DrawRectangleRounded(r, .10f, 8, UI_SEA);
        DrawRectangleRoundedLinesEx(r, .10f, 8, 3, playable ? UI_HONEY : UI_BARK);
        ui_text(ui, font, film->name, (Vector2){x-49,y+21},
                ui_fit(font,film->name,28,158), UI_CREAM);
        ui_text(ui, font, unlocked ? "Unlocked" : "Locked", (Vector2){x+82,y+21},
                20, unlocked ? UI_KELP : UI_HONEY);
        still(ui, film, x, y+43);
        caption(ui, font, film->title, film->second, x, y+178, 26, UI_CREAM);
        if (!unlocked)
            caption(ui, ui_font(&ui->art->body), film->hint, film->more, x, y+236, 21, UI_AQUA);
        else if (!available)
            ui_text(ui, font, "Video unavailable", (Vector2){x,y+236}, 22, UI_PARCH);
    }
    if (playable)
        ui_bar_button(ui, UI_GREEN, (Rectangle){x-98,y+209,196,54}, "Play",
                      (Action){ACT_PLAY_FILM,film->movie}, true);
}

void films_panel(Ui *ui)
{
    Rectangle board = {26,12,1228,696};
    ui_block(ui, board);
    ui_panel(ui, board);
    int count = 0;
    for (int i = 0; i < MOVIE_COUNT; i++) {
        bool unlocked = film_unlocked(&ui->game->day, films[i].movie);
        count += unlocked;
        int first_x = i < 4 ? 199 : 346; // Center the three-card row half a step inward.
        card(ui, &films[i], first_x + 294*(i%4), 108 + 288*(i/4), unlocked);
    }
    if (ui->draw) {
        Font font = ui_font(&ui->art->title);
        ui_text(ui, font, "Film Collection", (Vector2){640,46}, 42, UI_CREAM);
        const char *status = ui->game->films_available
            ? TextFormat("%d of %d unlocked", count, MOVIE_COUNT)
            : TextFormat("%d of %d unlocked  -  You can still collect films while playback is off.",
                         count, MOVIE_COUNT);
        ui_text(ui, font, status, (Vector2){640,82}, 24, UI_AQUA);
    }
    ui_icon_button(ui, UI_CANCEL, GLYPH_NONE, (Vector2){1220,56}, 72,
                   NULL, (Action){ACT_CLOSE,0}, true);
}
