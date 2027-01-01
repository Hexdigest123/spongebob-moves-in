/* Meals use the resident's rig or illustrated poses. Capture the served
 * food on delivery: the next wish has already been rolled. */
#include "game.h"
#include "render/games_street.h"
#include "render/outfit_art.h"

#include <math.h>
#include <rlgl.h>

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

static void meal_pose(const Game *g, const Art *art, int who, Rectangle body, Color tint);

void draw_celebration(const Game *g, const Art *art, int who, Rectangle body, Color tint)
{
    bool left = meal_left(g,who);
    float salute = games_cheer_frame(g,who);
    if (salute >= 0 && (who == DAVE || who == JUDY || who == HARRY || (who >= FRANK && who <= BILL))) {
        // The plain fish have the happy double skip at the end of a
        // meal instead of a separate cheer clip.
        meal_pose(g,art,who,body,tint);
        return;
    }
    float f = salute >= 0 ? salute : celebration_frame(g,who);
    if (who == NEPTUNE || who == MAN_RAY) {
        // Both cheers are stored at two-thirds size to fit the cast sheet.
        body.y -= body.height*.5f;
        body.height *= 1.5f;
    }
    if (who == PUFF && salute < 0) inflate(art,body,left,f,tint);
    else draw_actor(art,who,body,left,tint);
    if (who == PLANKTON && salute < 0) drum_notes(body,left,f);
}

static void icon(Texture2D tex, Vector2 center, float size, float angle, float alpha)
{
    if (size < 1 || alpha <= 0) return;
    float scale = size/fmaxf(tex.width,tex.height);
    float w = tex.width*scale, h = tex.height*scale;
    DrawTexturePro(tex,(Rectangle){0,0,tex.width,tex.height},(Rectangle){center.x,center.y,w,h},
                   (Vector2){w/2,h/2},angle,ColorAlpha(WHITE,alpha));
}

// Unlike a meal the object stays intact in the recipient's hand. Its quad
// is depth-sorted inside the cast cell from the moment of contact onward.
void draw_receiving(const Game *g, const Art *art, int who, Rectangle body)
{
    GiftReaction reaction = g->receiving[who];
    bool left = g->walkers[who].left, perfume = reaction.food == CAPSIZE;
    float side = left ? -1 : 1, z = zoom_scale(g->camera.zoom);
    float f = gift_frame(g,who);
    GiftProp prop = art->cast->gift[who];
    float angle = side*prop.angle*DEG2RAD;
    Vector2 feet = {body.x+body.width/2,body.y+body.height};
    Vector2 hand = {feet.x+side*z*prop.grip.x,feet.y+z*prop.grip.y};
    draw_actor(art,who,body,left,WHITE);
    // Keep the handheld drawing out of the green fur shader.
    if (f < GIFT_CATCH || art->cast->furry[who]) {
        float u = ramp(f,0,GIFT_CATCH), distance = (prop.handle-.5f)*prop.size*z;
        Vector2 start = reaction.from;
        Vector2 center = {start.x+(hand.x+distance*sinf(angle)-start.x)*u,
                          start.y+(hand.y-distance*cosf(angle)-start.y)*u-32*sinf(u*PI)};
        Texture2D tex = art->cast->presents[perfume];
        float size = 74+(prop.size*z-74)*u;
        if (size > .2f)
            DrawTexturePro(tex,(Rectangle){0,0,side*tex.width,tex.height},(Rectangle){center.x,center.y,size,size},
                           (Vector2){size/2,size/2},side*(prop.angle*u-24*sinf(u*PI)),WHITE);
        if (f < GIFT_CATCH) return;
    }
    if (art->cast->masking) return;
    // The atomizer emits from the cap, not the character's mouth.
    float d = (prop.handle-(perfume ? .16f : .32f))*z*prop.size;
    Vector2 top = {hand.x+d*sinf(angle),hand.y-d*cosf(angle)};
    if (perfume) {
        float spout = side*.32f*z*prop.size;
        top.x -= spout*cosf(angle);
        top.y -= spout*sinf(angle);
        for (int i = 0; i < 19; ++i) {
            float t = (f-SPRITZ_TICK-i%6)/17;
            if (t <= 0 || t >= 1) continue;
            float a = -.48f+.062f*((i*7)%17), r = (9+(i*11)%14)*z*t;
            Vector2 p = {top.x-side*r*cosf(a),top.y+r*sinf(a)-5*z*t*t};
            float size = z*(.6f+.35f*(i%4)+1.4f*t);
            DrawCircleV(p,size,ColorAlpha(i%3 ? PINK : WHITE,.85f*(1-t)));
            if (i%3 == 0) DrawCircleLinesV(p,size,ColorAlpha(WHITE,1-t));
        }
    } else {
        // Two short trails curl in from the flowers on the two breaths.
        for (int j = 0; j < 2; ++j) {
            float t = (f-22-13*j)/13;
            if (t < 0 || t > 1) continue;
            for (int k = 0; k < 2; ++k) {
                Vector2 last = top;
                for (int i = 0; i <= 12; ++i) {
                    float u = i/12.f;
                    float x = 5+6*u+2*sinf(u*7-4*t+k)+k*4;
                    Vector2 p = {top.x-side*z*x,top.y-z*(6+9*u+5*t)};
                    if (i) DrawLineEx(last,p,1.3f*z,ColorAlpha(WHITE,.88f*sinf(t*PI)*sinf(u*PI)));
                    last = p;
                }
            }
        }
    }
    for (int i = 0; i < 3; ++i) {
        float t = (f-50-5*i)/26;
        if (t < 0 || t >= 1) continue;
        Vector2 p = {feet.x+side*z*((i-1)*(16+9*t)+4*sinf(5*t+i)),
                     resident_shape(g,who,body).y-z*(9+25*t+10*sinf(PI*t))};
        icon(art->ui[UI_HEART],p,z*(i == 1 ? 18 : 13)*ramp(t,0,.24f),side*(i-1)*15,1-ramp(t,.65f,1));
    }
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
        if (food == SEA_SALT) fill = i%2 ? (Color){255,247,189,255} : (Color){255,225,96,255};
        else if (!jelly && i == 2) fill = (Color){255,99,66,255};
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
    float tilt = 5*bite-3*chew;
    float squash = .11f*bite+.055f*chew+.14f*crouch-.08f*jump+.1f*land;
    if (who == PATRICK) squash += .08f*crouch + .1f*land;
    return (MealMotion){bite,chew,jump,tilt,squash};
}

// Lift the can from beside the diner and tip its rim to the lips twice.
// The label stays upright in both facings. All distances are local to the
// figure: no pointer, screen position, meal reward or wish bubble involved.
static GiftProp tin(int who, int can, float f, Vector2 lip, float h, bool left)
{
    MealMotion m = motion(who,f);
    float up = ramp(f,0,5), finish = ramp(f,17,22);
    float size = h*(who == MAN_RAY ? .34f : .42f)*(1-finish)*ramp(f,0,2);
    float reach = .43f-.22f*m.bite+.06f*m.chew;
    float down = .18f+.27f*(1-up)+.06f*m.chew;
    float angle = -18*m.bite+10*m.chew;
    if (can == CAN_MILK) {
        // The bottle is already tilted 21 degrees in its icon.
        angle = (left ? -21 : 21)-47*m.bite;
        reach = .31f+.11f*m.chew;
        down = .45f-.17f*m.bite+.25f*(1-up);
    }
    if (who == PEARL || who == GENE || who == MAN_RAY || who == LARRY) down += .08f;
    if (is_bot(who)) {
        reach = 0;
        down = -.29f-.21f*m.chew;
    }
    Vector2 center = {lip.x+size*reach,lip.y+size*down};
    return (GiftProp){center,angle,size,.5f};
}

void games_rig_can(const Game *g, const Art *art, int who, Vector2 feet, float height, float scale)
{
    float f = games_bite_frame(g,who);
    if (f >= 22) return;
    int can = g->games_street[who].can-1;
    Vector2 lip = art->cast->anchor[who];
    if (who == SPONGEBOB || who == KRABS || who == PATRICK || who == SQUIDWARD) {
        Vector2 mouth = who == SPONGEBOB ? art->cast->sponge_mouth : art->cast->dressed_mouth[who];
        lip = (Vector2){height*mouth.x,height*mouth.y};
    }
    bool left = g->walkers[who].left;
    GiftProp p = tin(who,can,f,lip,height,left);
    // In front of the mouth card, behind the closer fin, fingers or claw.
    float z = who == PEARL ? -.51f : who == PUFF || who == MAN_RAY ? -.473f :
              who == LARRY ? -.465f : who == SPONGEBOB ? -.482f : -.479f;
    float turn = p.angle*DEG2RAD, c = cosf(turn), s = sinf(turn);
    rlCheckRenderBatchLimit(4);
    rlSetTexture(art->cans[can].id);
    rlBegin(RL_QUADS);
    rlColor4ub(255,255,255,255);
    for (int i = 0; i < 4; ++i) {
        float u = i >= 2, v = i == 1 || i == 2;
        float dx = (u-.5f)*p.size, dy = (v-.5f)*p.size;
        rlTexCoord2f(left ? 1-u : u,v);
        rlVertex3f(feet.x+scale*(p.grip.x+dx*c-dy*s),feet.y+scale*(p.grip.y+dx*s+dy*c),z);
    }
    rlEnd();
    rlSetTexture(0);
}

static void meal_pose(const Game *g, const Art *art, int who, Rectangle body, Color tint)
{
    const Meal *meal = &g->meals[who];
    bool can = games_biting(g,who);
    float salute = games_cheer_frame(g,who);
    float f = can ? games_bite_frame(g,who) : salute >= 0 ? 25+salute*21/CELEBRATION_TICKS : meal_frame(g,who);
    bool left = meal_left(g,who);
    float side = left ? -1 : 1;
    float h = body.height;
    Vector2 feet = {body.x+body.width/2,body.y+h};

    // Two bites at the peaks of Eat.wav, then the character-specific
    // recovery beats of the 30 Hz Eating clips (body, head and hip).
    MealMotion m = motion(who,f);
    float bite = m.bite, chew = m.chew, jump = m.jump;
    float tilt = m.tilt, lift = 0, squash = m.squash;
    bool dressed = resident_dress(art,g,who).meal != NULL;
    bool rigged = dressed || actor_eats_on_rig(who);
    if (dressed || is_bot(who) || who == SPONGEBOB || who == PEARL || who == GENE || who == MAN_RAY) {
        squash = tilt = 0;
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
        // Dave, Judy and the later households dip down to eat, then do
        // a quick double skip.
        squash += .06f*beat(f,3,24);
        squash += .10f*beat(f,33,37);
        lift = .18f*beat(f,26,35)+.12f*beat(f,35,44);
        tilt += 8*beat(f,26,35)-7*beat(f,35,44);
    }
    float width = body.width*(1+squash*.65f), height = h*(1-squash);
    float angle = tilt*side;
    feet.y -= lift*h;
    if (rigged || f < 2 || f >= 46) {
        draw_actor(art,who,body,left,tint);
    } else {
        bool closed = (f >= 6 && f < 13) || (f >= 18 && f < 25);
        Texture2D tex;
        Rectangle src;
        if (who == PLANKTON || who == BILL) {
            // Their happy faces have a wide open mouth. Close it between bites.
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
        if (f >= 25 && who == KRABS) {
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
            fur_sprite(art->cast,who,tex,src,dest,origin,angle,tint,
                       (Vector2){width*75/h,height*75/h},false);
        else DrawTexturePro(tex,src,dest,origin,angle,tint);
    }

    if (salute >= 0 || (can && (rigged || f >= 22))) return;
    if (f < 29) {
        // Mouth anchors measured on the unmirrored portraits, relative to
        // the feet. Apply the same lean and squash as the character.
        static const Vector2 lips[RESIDENT_COUNT] = {
            [KRABS] = {.025f,-.49f}, [DAVE] = {.24f,-.72f},
            [PATRICK] = {.06f,-.57f}, [SQUIDWARD] = {-.08f,-.72f},
            [SANDY] = {.06f,-.65f}, [JUDY] = {.23f,-.72f}, [HARRY] = {.29f,-.75f},
            [PLANKTON] = {.08f,-.26f},
            [FRANK] = {.22f,-.78f}, [MARTHA] = {.23f,-.79f}, [TOMMY] = {.29f,-.80f}, [BILL] = {.31f,-.86f}
        };
        float x = side*width*lips[who].x, y = height*lips[who].y;
        float c = cosf(angle*DEG2RAD), s = sinf(angle*DEG2RAD);
        Vector2 mouth = {feet.x+x*c-y*s,feet.y+x*s+y*c};
        if (can) {
            int kind = g->games_street[who].can-1;
            GiftProp p = tin(who,kind,f,(Vector2){0},h,left);
            Vector2 point = {mouth.x+side*p.grip.x,mouth.y+p.grip.y};
            icon(art->cans[kind],point,p.size,side*p.angle,1);
            return;
        }
        if (who == SPONGEBOB) {
            Vector2 lip = art->cast->sponge_mouth;
            mouth = (Vector2){feet.x+side*h*lip.x,feet.y+h*lip.y};
        } else if (dressed) {
            Vector2 lip = art->cast->dressed_mouth[who];
            mouth = (Vector2){feet.x+side*h*lip.x,feet.y+h*lip.y};
        } else if (rigged) mouth = actor_anchor(art,who,body,left);
        bool drink = recipe_drink(meal->food);
        float reach = ramp(f,0,drink ? SIP_TICK : 4.5f);
        float first = ramp(f,5,8), last = drink ? ramp(f,23,28) : ramp(f,15,18);
        float portion = who == MAN_RAY && !drink ? .75f : 1;
        float size = (74*(1-reach)+h*reach*portion*(.41f-.15f*first))*(1-last);
        float turn = side*(15*chew-10*bite);
        float reach_out = who == SPONGEBOB ? .25f+.18f*chew : .34f+.45f*chew;
        Vector2 p = {mouth.x+side*size*reach_out,mouth.y+size*.16f};
        // Pearl cups the food under her chin, below the heart on her cheek.
        if (who == PEARL) p = (Vector2){mouth.x+side*size*(.15f+.3f*chew),mouth.y+size*.34f};
        // Gene brings both fins together just below his moustache.
        if (who == GENE) p = (Vector2){mouth.x+side*size*(.12f+.2f*chew),mouth.y+size*.29f};
        // Man Ray's glove closes under the grille. Leave the eyes visible.
        if (who == MAN_RAY) p = (Vector2){mouth.x+side*size*(.10f+.2f*chew),mouth.y+size*.38f};
        if (is_bot(who)) p = (Vector2){mouth.x,mouth.y-size*(.21f+.45f*chew)};
        if (drink) {
            // Rotate the cup around the straw tip (or the open glass rim),
            // not its center. The labels stay readable in both facings.
            float tip = meal->food == ORANGE_NUT ? 0 : meal->food == SALTY_BANANA ? .11f :
                        meal->food == CITRUS_SLURVEY ? .17f : .21f;
            float a = turn*DEG2RAD;
            p.x = mouth.x-size*(tip*cosf(a)+.44f*sinf(a));
            p.y = mouth.y+size*(.44f*cosf(a)-tip*sinf(a));
        }
        p.x += (meal->from.x-p.x)*(1-reach);
        p.y += (meal->from.y-p.y)*(1-reach)-h*.16f*beat(f,0,4.5f);
        icon(art->food[meal->food],p,size,turn,1);
        if (!drink) {
            crumbs(mouth,side,h,f-5,meal->food);
            crumbs(mouth,side,h,f-17,meal->food);
        }
    }

    if (f >= 22) {
        float fade = 1-ramp(f,43,50);
        float pop = ramp(f,22,29)+.16f*beat(f,28,36);
        float size = fminf(90,fmaxf(55,h*.94f))*pop;
        float hat = body.y-resident_shape(g,who,body).y;
        Vector2 p = {feet.x,feet.y-height-hat-size*.42f-7-12*ramp(f,39,50)};
        icon(art->ui[UI_WISH_FULL],p,size,0,fade);
        p.y += size*.1f;
        icon(art->ui[UI_HEART],p,size*(.32f+.1f*beat(f,35,42)),side*7,fade);
    }
}

void draw_meal(const Game *g, const Art *art, int who, Rectangle body)
{
    meal_pose(g,art,who,body,WHITE);
}
