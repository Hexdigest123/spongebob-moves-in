#include "ui/widgets.h"
#include "render/outfit_art.h"

#include <math.h>
#include <stddef.h>

Rectangle lagoon_box(const Game *g, TownCamera camera, bool *left)
{
    LagoonTrip trip = g->day.lagoon;
    if (g->panel != DESTINATION_PANEL || g->destination.map != LAGOON ||
        trip.phase == LAGOON_HOME || lagoon_gate(g,trip.visitor) >= 0) return (Rectangle){0};
    int who = trip.visitor;
    float x = lagoon_position(g,left,NULL);
    float y = 257-.43f*sqrtf(x*x+400);
    float z = zoom_scale(camera.zoom);
    Vector2 origin = cell_screen(camera,6.5f,6.5f);
    float h = (who == PLANKTON ? 55 : who == LARRY || who == NEPTUNE || who == REG ? 98 :
               who == MAN_RAY ? 94 : who == PEARL || who == KEVIN ? 93 :
               who == SQUIDWARD || who == SQUILLIAM ? 90 :
               who == BILL || who == LENNY ? 87 : 79)*z;
    Rectangle box = {origin.x+x*z-h*.5f,origin.y+y*z-h,h,h};
    if (!CheckCollisionRecs(box,view_bounds())) return (Rectangle){0};
    return box;
}

void lagoon_guest(Ui *ui, TownCamera camera)
{
    if (!ui->draw) return;
    const Game *g = ui->game;
    bool left;
    Rectangle box = lagoon_box(g,camera,&left);
    if (!box.width) return;
    float h = box.height, z = zoom_scale(camera.zoom);
    Vector2 feet = {box.x+h*.5f,box.y+h};
    int who = g->day.lagoon.visitor;
    float visible = fminf(1,-lagoon_gate(g,who)/8);
    Rectangle shape = resident_shape(g,who,box);
    feet.x += shape_shift(shape,box);
    DrawEllipseV(feet,shape.width*.34f,7*z,ColorAlpha(UI_BARK,.29f*visible));
    draw_actor(ui->art,who,box,left,ColorAlpha(WHITE,visible));
}
