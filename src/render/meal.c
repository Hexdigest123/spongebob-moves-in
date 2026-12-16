/* A short performance over the supplied full figures. The served food is
 * captured at drop time: the resident's next wish has already been rolled. */
#include "game.h"

#include <math.h>

static float ramp(float frame, float start, float end)
{
    float t = fminf(1,fmaxf(0,(frame-start)/(end-start)));
    return t*t*(3-2*t);
}

static float beat(float frame, float start, float end)
{
    float t = (frame-start)/(end-start);
    return t > 0 && t < 1 ? 4*t*(1-t) : 0;
}

// All celebration motion follows the resident's own clock. Draw at the
// original foot mark so the paused route can resume at the same spot.
static void inflate(const Art *art, Rectangle body, bool left, float f, Color tint)
{
    float fill = ramp(f,4,14)-ramp(f,32,49);
    float wobble = .12f*beat(f,10,19)-.075f*beat(f,19,26)+.035f*beat(f,26,32);
    float h = body.height;
    Vector2 feet = {body.x+body.width/2,body.y+h};
    float pop = beat(f,8,36);
    feet.y -= .16f*h*pop;
    if (fill < .18f) {
        float squash = .11f*(beat(f,0,6)+beat(f,46,54))-.3f*fill;
        body.height = h*(1-squash);
        body.y = feet.y-body.height;
        draw_actor(art,PUFF,body,left,tint);
        return;
    }
    float w = h*(.86f+.65f*fill+wobble), height = h*(1+.5f*fill-wobble);
    Texture2D tex = art->ui[UI_PUFFED];
    DrawTexturePro(tex,(Rectangle){0,0,left ? -tex.width : tex.width,tex.height},
                   (Rectangle){feet.x,feet.y,w,height},(Vector2){w/2,height},
                   4*pop*sinf(f*.37f),tint);
    float puff = beat(f,8,23);
    if (puff <= 0) return;
    for (int i = -2; i <= 2; ++i) {
        Vector2 ray = {sinf(i*.64f),-cosf(i*.64f)};
        Vector2 a = {feet.x+.58f*w*ray.x,feet.y-height*(.5f-.58f*ray.y)};
        DrawLineEx(a,(Vector2){a.x+.16f*h*puff*ray.x,a.y+.16f*h*puff*ray.y},
                   .045f*h*puff,tint);
    }
}

const int drum_contact_ticks[6] = {0,8,20,30,41,50};

static void drum_notes(Rectangle body, bool left, float f)
{
    float z = body.height/52, side = left ? -1 : 1;
    for (int i = 0; i < 6; ++i) {
        float u = (f-drum_contact_ticks[i])/18;
        if (u < 0 || u >= 1) continue;
        float opacity = sinf(u*PI)*(1-ramp(f,48,54));
        Vector2 p = {body.x+body.width/2+side*(14+u*18)*z,body.y+(41-31*u)*z};
        for (int pass = 0; pass <= 1; ++pass) {
            Color c = ColorAlpha(pass ? (i%2 ? GOLD : SKYBLUE) : (Color){24,43,71,255},opacity);
            Vector2 stem = {p.x+2*z,p.y-10*z};
            DrawLineEx(p,stem,(pass ? 2 : 4)*z,c);
            DrawLineEx(stem,(Vector2){stem.x+5*z,stem.y+4*z},(pass ? 2 : 4)*z,c);
            DrawCircleV(p,(pass ? 2.4f : 3.7f)*z,c);
        }
    }
}

void draw_celebration(const Game *g, const Art *art, int who, Rectangle body, Color tint)
{
    bool left = meal_left(g,who);
    float f = celebration_frame(g,who);
    if (who == PUFF) inflate(art,body,left,f,tint);
    else draw_actor(art,who,body,left,tint);
    if (who == PLANKTON) drum_notes(body,left,f);
}

static void icon(Texture2D tex, Vector2 center, float size, float angle, float alpha)
{
    if (size < 1 || alpha <= 0) return;
    float scale = size/fmaxf(tex.width,tex.height);
    float w = tex.width*scale, h = tex.height*scale;
    DrawTexturePro(tex,(Rectangle){0,0,tex.width,tex.height},(Rectangle){center.x,center.y,w,h},
                   (Vector2){w/2,h/2},angle,ColorAlpha(WHITE,alpha));
}

static void crumbs(Vector2 mouth, float side, float h, float age, int food)
{
    if (age < 0 || age > 11) return;
    float t = age/11;
    bool jelly = food == JELLIED_TOAST || food == JELLY_PATTY;
    bool salad = food == SALAD || food == SEA_SIR_SALAD;
    Color fleck = salad ? (Color){136,237,53,255} : (Color){255,187,59,255};
    if (food == JELLIED_TOAST) fleck = (Color){255,219,145,255};
    for (int i = 0; i < 5; ++i) {
        float dx = (.10f+(.19f+.075f*i)*t)*side;
        float dy = .56f*t*t - (.19f+.22f*((i*3)%5))*t;
        Vector2 p = {mouth.x+h*dx,mouth.y+h*dy};
        float r = h*(.026f+.009f*(i%3))*(1-t*t);
        Color fill = fleck;
        if (jelly && (i == 1 || i == 3)) fill = (Color){255,83,175,255};
        if (!jelly && i == 2) fill = (Color){255,99,66,255};
        DrawCircleV(p,r+.85f,ColorAlpha((Color){106,58,18,255},1-t));
        DrawCircleV(p,r,ColorAlpha(fill,1-t*t));
    }
}

typedef struct { float bite, chew, jump, tilt, squash; } MealMotion;

static MealMotion motion(int who, float f)
{
    float bite = beat(f,2,7)+beat(f,14,20);
    float chew = beat(f,8,13)+beat(f,20,25);
    float crouch = beat(f,23,29);
    float jump = beat(f,28,40);
    float land = beat(f,40,46);
    float tilt = 5*bite-3*chew-(who == SPONGEBOB ? 10*jump : 0);
    float squash = .11f*bite+.055f*chew+.14f*crouch-.08f*jump+.1f*land;
    if (who == PATRICK) squash += .08f*crouch + .1f*land;
    return (MealMotion){bite,chew,jump,tilt,squash};
}

// Keep the leash in the same hand when the animated rig gives way to
// the supplied meal portraits. The grin has a slightly higher wrist.
Vector2 sponge_hand(const Game *g, const Art *art, Rectangle body)
{
    bool left = g->walkers[SPONGEBOB].left;
    float f = meal_frame(g,SPONGEBOB);
    if (!g->meals[SPONGEBOB].left || f < 2 || f >= 46)
        return actor_anchor(art,SPONGEBOB,body,left);
    MealMotion m = motion(SPONGEBOB,f);
    float side = left ? -1 : 1;
    float x = side*body.width*(1+m.squash*.65f)*(f < 25 ? -.41f : -.39f);
    float y = -body.height*(1-m.squash)*(f < 25 ? .20f : .25f);
    float a = side*m.tilt*DEG2RAD;
    return (Vector2){body.x+body.width*.5f+x*cosf(a)-y*sinf(a),
                     body.y+body.height*(1-.31f*m.jump)+x*sinf(a)+y*cosf(a)};
}

void draw_meal(const Game *g, const Art *art, int who, Rectangle body)
{
    const Meal *meal = &g->meals[who];
    float f = meal_frame(g,who);
    bool left = meal_left(g,who);
    float side = left ? -1 : 1;
    float h = body.height;
    Vector2 feet = {body.x+body.width/2,body.y+h};

    // Two bites at the peaks of Eat.wav, then the character-specific
    // recovery beats of the 30 Hz Eating clips (body, head and hip).
    MealMotion m = motion(who,f);
    float bite = m.bite, chew = m.chew, jump = m.jump;
    float tilt = m.tilt, lift = 0, squash = m.squash;
    bool rigged = who == LARRY || who == PUFF || is_bot(who) || is_officer(who);
    if (is_bot(who)) {
        squash = tilt = 0;
    } else if (who == SPONGEBOB) {
        // A broad grin, then spring up and stretch before landing.
        lift = .31f*jump;
    } else if (who == KRABS) {
        // A very enthusiastic, slightly messy claw salute.
        lift = .12f*jump;
        tilt += 9*beat(f,24,33)-8*beat(f,33,44);
    } else if (who == PATRICK) {
        // Patrick throws his arms up and lands with a wobble.
        lift = .4f*jump;
        tilt += 12*beat(f,26,34)-10*beat(f,34,41);
    } else if (who == SQUIDWARD) {
        // A restrained nod, followed by a very brief satisfied grin.
        squash *= .55f;
        tilt += 8*beat(f,25,32)-4*beat(f,32,44);
        lift = .035f*jump;
    } else if (who == SANDY) {
        lift = .35f*jump;
        tilt -= 13*jump;
    } else if (who == HARRY) {
        squash *= .75f;
        lift = .09f*jump;
        tilt += 6*beat(f,28,40);
    } else if (who == PLANKTON) {
        lift = .32f*jump;
        tilt -= 12*jump;
    } else {
        // Dave and Judy dip down to eat, then do a quick double skip.
        squash += .06f*beat(f,3,24);
        squash += .10f*beat(f,33,37);
        lift = .18f*beat(f,26,35)+.12f*beat(f,35,44);
        tilt += 8*beat(f,26,35)-7*beat(f,35,44);
    }
    float width = body.width*(1+squash*.65f), height = h*(1-squash);
    float angle = tilt*side;
    feet.y -= lift*h;
    if (rigged || f < 2 || f >= 46) {
        draw_actor(art,who,body,left,WHITE);
    } else {
        bool closed = (f >= 6 && f < 13) || (f >= 18 && f < 25);
        Texture2D tex;
        Rectangle src;
        if (who == PLANKTON) {
            // Energized has a wide open mouth. Close it between bites.
            tex = closed ? art->people[who] : art->expressions[who][FACE_HAPPY-1];
            src = (Rectangle){0,0,tex.width,tex.height};
        } else if (who > SQUIDWARD) {
            // Standalone poses: smile on each chew and through the finish.
            tex = closed || f >= 25 ? art->expressions[who][FACE_HAPPY-1] : art->people[who];
            src = (Rectangle){0,0,tex.width,tex.height};
        } else {
            // Each portrait on the sheet has an 8 px gutter for mip filtering.
            bool neighbor = who == PATRICK || who == SQUIDWARD;
            tex = art->ui[neighbor ? UI_NEIGHBOR_MEALS : UI_MEAL_FACES];
            src = (Rectangle){8+144*(neighbor ? who-PATRICK : who),closed ? 280 : 8,128,256};
        }
        float pivot = .5f;
        // Plankton's long left antenna puts his feet right of center.
        if (who == PLANKTON) pivot += side*.15f;
        if (f >= 25 && who == SPONGEBOB) {
            tex = art->ui[UI_SPONGE_GRIN];
            src = (Rectangle){1,2,125,251};
        } else if (f >= 25 && who == KRABS) {
            // The raised claw makes this portrait wider. Keep his feet fixed.
            tex = art->ui[UI_KRABS_FEAST];
            src = (Rectangle){0,0,tex.width,tex.height};
            width *= 1.12f;
            pivot -= side*.054f;
        } else if (f >= 35 && who == DAVE) {
            src.y = 280;
        } else if (f >= 25 && who == PATRICK) {
            tex = art->ui[UI_PATRICK_CHEER];
            src = (Rectangle){0,0,tex.width,tex.height};
            width *= 1.14f;
        } else if (f >= 25 && who == SQUIDWARD) {
            if (f < 34) src.y = 280;
            else {
                tex = art->expressions[who][FACE_HAPPY-1];
                src = (Rectangle){0,0,tex.width,tex.height};
            }
        }
        src.width *= side;
        Rectangle dest = {feet.x,feet.y,width,height};
        Vector2 origin = {width*pivot,height};
        if (g->day.fur_ticks[who])
            fur_sprite(art->cast,who,tex,src,dest,origin,angle,WHITE,
                       (Vector2){width*75/h,height*75/h},false);
        else DrawTexturePro(tex,src,dest,origin,angle,WHITE);
    }

    if (f < 29) {
        // Mouth anchors measured on the unmirrored portraits, relative to
        // the feet. Apply the same lean and squash as the character.
        static const Vector2 lips[RESIDENT_COUNT] = {
            [KRABS] = {.025f,-.49f}, [SPONGEBOB] = {.12f,-.56f}, [DAVE] = {.24f,-.72f},
            [PATRICK] = {.06f,-.57f}, [SQUIDWARD] = {-.08f,-.72f},
            [SANDY] = {.06f,-.65f}, [JUDY] = {.23f,-.72f}, [HARRY] = {.29f,-.75f},
            [PLANKTON] = {.08f,-.26f}
        };
        float x = side*width*lips[who].x, y = height*lips[who].y;
        float c = cosf(angle*DEG2RAD), s = sinf(angle*DEG2RAD);
        Vector2 mouth = {feet.x+x*c-y*s,feet.y+x*s+y*c};
        if (rigged) mouth = actor_anchor(art,who,body,left);
        bool drink = recipe_drink(meal->food);
        float reach = ramp(f,0,drink ? SIP_TICK : 4.5f);
        float first = ramp(f,5,8), last = drink ? ramp(f,23,28) : ramp(f,15,18);
        float size = (74*(1-reach)+h*reach*(.41f-.15f*first))*(1-last);
        Vector2 p = {mouth.x+side*size*(.34f+.45f*chew),mouth.y+size*.16f};
        if (is_bot(who)) p = (Vector2){mouth.x,mouth.y-size*(.21f+.45f*chew)};
        if (drink) {
            // Align the carton straw to the lips, then lower between sips.
            p.x = mouth.x-size*.21f;
            p.y = mouth.y+size*(.46f+.32f*chew);
        }
        p.x += (meal->from.x-p.x)*(1-reach);
        p.y += (meal->from.y-p.y)*(1-reach)-h*.16f*beat(f,0,4.5f);
        icon(art->food[meal->food],p,size,side*(15*chew-10*bite),1);
        if (!drink) {
            crumbs(mouth,side,h,f-5,meal->food);
            crumbs(mouth,side,h,f-17,meal->food);
        }
    }

    if (f >= 22) {
        float fade = 1-ramp(f,43,50);
        float pop = ramp(f,22,29)+.16f*beat(f,28,36);
        float size = fminf(90,fmaxf(55,h*.94f))*pop;
        Vector2 p = {feet.x,feet.y-height-size*.42f-7-12*ramp(f,39,50)};
        icon(art->ui[UI_WISH_FULL],p,size,0,fade);
        p.y += size*.1f;
        icon(art->ui[UI_HEART],p,size*(.32f+.1f*beat(f,35,42)),side*7,fade);
    }
}
