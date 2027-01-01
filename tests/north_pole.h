#ifndef TEST_NORTH_POLE_H
#define TEST_NORTH_POLE_H

// HEX-791: one decoration on the furnished dock street. Nothing in FirstDay.
#include "toy_dock_street.h"
#include "render/lighting.h"
#include "render/shadows.h"

static int north_pole(Game *g)
{
    // On the near side of the factory spur, by the parcels.
    check_clear(g,-5,8,1);
    Object o = {NORTH_POLE,BLOCK-5,BLOCK+8};
    for (int face = 1; face < 4; ++face)
        CHECK(city_check_story(g->city,&g->town,o,-1,face) == PLACE_INVALID);
    int i = street_piece(g,NORTH_POLE,-5,8,0);
    CHECK(city_validate_layout(g->city,&g->town));
    CHECK(town_at(&g->town,footprints,(Cell){o.x,o.y}) == i);
    CHECK(city_paved(g->city,(Cell){o.x,o.y-1}));
    return i;
}

static void pole_art(const Art *art, const char *dir)
{
    CHECK(!strcmp(catalog[NORTH_POLE].name,"North Pole"));
    CHECK(footprints[NORTH_POLE].w == 1 && footprints[NORTH_POLE].h == 1);
    CHECK(!art->reverse[NORTH_POLE].id && !art->rear[NORTH_POLE].id);
    CHECK(art->glass[NORTH_POLE].id && art->shadow[NORTH_POLE].id);
    Image src = art->masks[NORTH_POLE];
    CHECK(src.width == 130 && src.height == 272 && src.data);
    Image mask = light_mask(NORTH_POLE,src);
    CHECK(mask.data && mask.width == src.width && mask.height == src.height);
    // A stroke on each letter, left to right. The stripes, green bevel,
    // spaces between letters and ground remain unlit.
    const Cell letters[] = {{29,126},{42,114},{53,110},{62,105},{74,98},
                            {83,94},{94,90},{104,82},{110,80}};
    for (size_t i = 0; i < sizeof letters/sizeof *letters; ++i)
        CHECK(GetImageColor(mask,letters[i].x,letters[i].y).a > 220);
    CHECK(GetImageColor(mask,55,23).a > 170);
    Color glint = GetImageColor(mask,61,18);
    CHECK(glint.a > 170 && glint.g == 255 && glint.b == 255);
    for (int y = 0; y < src.height; ++y)
        for (int x = 0; x < src.width; ++x) {
            Color c = GetImageColor(src,x,y);
            int a = GetImageColor(mask,x,y).a;
            CHECK(a <= c.a);
            if (a) CHECK(y < 40 ? c.r > 115 && c.r >= c.g : y < 132 && c.r > c.b+70 && c.g > c.b+80);
        }
    if (dir) {
        Image alpha = ImageFromChannel(src,3), lights = ImageFromChannel(mask,3);
        CHECK(ExportImage(alpha,TextFormat("%s/silhouette.png",dir)));
        CHECK(ExportImage(lights,TextFormat("%s/lights.png",dir)));
        UnloadImage(alpha);
        UnloadImage(lights);
    }
    UnloadImage(mask);
}

static Vector2 pole_point(Viewport v, Rectangle box, float x, float y)
{
    return (Vector2){v.x+v.scale*(box.x+box.width*x/130),v.y+v.scale*(box.y+box.height*y/272)};
}

static Image pole_unlit(Game *g, Art *art, Viewport v)
{
    Texture2D saved = art->glass[NORTH_POLE];
    art->glass[NORTH_POLE] = (Texture2D){0};
    Image result = street_capture(g,art,v);
    art->glass[NORTH_POLE] = saved;
    return result;
}

static Color pole_color(Image img, Viewport v, Rectangle box, int x, int y)
{
    Vector2 p = pole_point(v,box,x,y);
    return GetImageColor(img,(int)p.x,(int)p.y);
}

static void pole_zoom(Game *g, Art *art, Viewport v, int sign)
{
    Object o = g->town.objects[sign];
    Rectangle box = object_box(g,art,o,0);
    float z = zoom_scale(g->camera.zoom), scale = z*v.scale;
    Vector2 foot = cell_screen(g->camera,o.x,o.y);
    CHECK(fabsf(box.width-46.4f*z) < .01f && fabsf(box.height-box.width*272/130) < .01f);
    CHECK(fabsf(foot.x-box.x-.446f*box.width) < .01f && fabsf(foot.y-box.y-.957f*box.height) < .01f);
    CHECK(catalog[NORTH_POLE].shadow == .18f);
    const Cell points[] = {{55,20},{10,126},{118,64},{52,181},{56,247},
                           {9,61},{111,127},{12,215},{106,239}};
    for (size_t i = 0; i < sizeof points/sizeof *points; ++i) {
        Vector2 p = pole_point(v,box,points[i].x,points[i].y);
        CHECK((pick_object(g,art,viewport_pointer(v,p)) == sign) == (i < 5));
    }
    Vector2 ball = pole_point(v,box,55,22), ink = pole_point(v,box,72,102);
    Vector2 shaft = pole_point(v,box,55,211), gap = pole_point(v,box,110,211);
    const int sky[] = {DAY,DUSK,NIGHT};
    for (int i = 0; i < 3; ++i) {
        g->sky_ticks = sky[i];
        Shadows plan;
        plan_shadows(&plan,g,art);
        int casts = 0;
        for (int j = 0; j < plan.count; ++j) {
            CastShadow s = plan.casts[j];
            if (s.kind != NORTH_POLE) continue;
            CHECK(!s.facing && s.length > 0 && s.opacity > .01f);
            CHECK(hypotf(s.foot.x-foot.x,s.foot.y-foot.y) < .01f);
            CHECK(fabsf(s.height-(foot.y-box.y)) < .01f);
            ++casts;
        }
        CHECK(casts);
        Vector2 light;
        float radius;
        float power = light_source(g,art,o,sign,0,&light,&radius);
        Image lit = street_capture(g,art,v), dark = pole_unlit(g,art,v);
        if (g->camera.zoom == ZOOM_MAX) {
            Color board = pole_color(lit,v,box,19,128);
            Color first = pole_color(lit,v,box,32,118), last = pole_color(lit,v,box,109,80);
            CHECK(first.r > board.r+70 && last.r > board.r+70);
            CHECK(first.g > first.b+50 && last.g > last.b+50);
            if (sky[i] == DAY) {
                CHECK(difference(board,(Color){51,136,17,255}) < 25);
                CHECK(difference(pole_color(lit,v,box,55,167),(Color){204,34,34,255}) < 25);
                CHECK(difference(pole_color(lit,v,box,54,207),WHITE) < 25);
            }
        }
        if (sky[i] == DAY) {
            CHECK(!power && same(lit,dark));
            g->selected = sign;
            Image outline = street_capture(g,art,v);
            g->selected = -1;
            CHECK(changed(lit,outline,ball,12*scale,12*scale) > 3*scale*scale);
            CHECK(changed(lit,outline,shaft,10*scale,10*scale) > 3*scale*scale);
            CHECK(!changed(lit,outline,gap,3*scale,3*scale));
            UnloadImage(outline);
        } else {
            CHECK(power > .3f && fabsf(radius-60*z) < .01f);
            CHECK(hypotf(light.x-foot.x,light.y-foot.y) < .01f);
            CHECK(changed(lit,dark,ball,7*scale,7*scale) > 5*scale*scale);
            CHECK(changed(lit,dark,ink,17*scale,12*scale) > 5*scale*scale);
            CHECK(!changed(lit,dark,shaft,6*scale,6*scale));
            CHECK(!changed(lit,dark,gap,4*scale,4*scale));
        }
        UnloadImage(lit);
        UnloadImage(dark);
    }
}

static void pole_depth(Game *g, Art *art, ElfWorkers *crew, Viewport v)
{
    game_init(g);
    g->camera = (TownCamera){project(17,17),ZOOM_MAX};
    Object o = {NORTH_POLE,18,18};
    Rectangle box = object_box(g,art,o,0);
    // Behind, in front, then across just the word "Pole": the covered
    // letters must disappear without switching off the visible ones.
    Vector2 first = pole_point(v,box,32,118), last = pole_point(v,box,111,81);
    Vector2 gap = pole_point(v,box,100,174);
    const Object houses[] = {{PINEAPPLE,16,16},{PINEAPPLE,19,19},{PINEAPPLE,19,18}};
    for (int i = 0; i < 3; ++i) {
        g->town = (Town){0};
        CHECK(town_place(&g->town,footprints,o,-1));
        CHECK(town_place(&g->town,footprints,houses[i],-1));
        CHECK(pick_object(g,art,viewport_pointer(v,first)) == (i == 1));
        CHECK(pick_object(g,art,viewport_pointer(v,last)) == (i != 0));
        CHECK(pick_object(g,art,viewport_pointer(v,gap)) == 1);
        g->sky_ticks = NIGHT;
        Image lit = street_capture(g,art,v), dark = pole_unlit(g,art,v);
        int n = changed(lit,dark,first,6*v.scale,6*v.scale);
        int e = changed(lit,dark,last,6*v.scale,6*v.scale);
        CHECK(i == 1 ? !n : n > 12*v.scale*v.scale);
        CHECK(i != 0 ? !e : e > 12*v.scale*v.scale);
        UnloadImage(lit);
        UnloadImage(dark);
    }
    dock_block(g);
    int sign = north_pole(g);
    g->camera = (TownCamera){project(BLOCK-6,BLOCK+7),ZOOM_MAX};
    art->workers = crew;
    for (int front = 0; front < 2; ++front) {
        passer(art,crew,ELF_3046,block_position(-416,front ? 64 : 0),false,ELF_IDLE,6);
        Image both = street_capture(g,art,v);
        crew->actor[ELF_3046].visible = false;
        Image pole = street_capture(g,art,v);
        --g->town.count;
        Image street = street_capture(g,art,v);
        crew->actor[ELF_3046].visible = true;
        Image elf = street_capture(g,art,v);
        ++g->town.count;
        CHECK(front_matches(both,front ? elf : pole,front ? pole : elf,street,140*v.scale*v.scale));
        UnloadImage(elf);
        UnloadImage(street);
        UnloadImage(pole);
        UnloadImage(both);
    }
    // Let the worker's hat cover the N. The final e must still glow.
    g->sky_ticks = NIGHT;
    passer(art,crew,ELF_3046,block_position(-428,40),false,ELF_IDLE,6);
    box = object_box(g,art,g->town.objects[sign],0);
    Image lit = street_capture(g,art,v), dark = pole_unlit(g,art,v);
    CHECK(!changed(lit,dark,pole_point(v,box,32,118),4*v.scale,4*v.scale));
    CHECK(changed(lit,dark,pole_point(v,box,111,81),6*v.scale,6*v.scale) > 12*v.scale*v.scale);
    UnloadImage(lit);
    UnloadImage(dark);
    art->workers = NULL;
    city_free(g->city);
}

#endif
