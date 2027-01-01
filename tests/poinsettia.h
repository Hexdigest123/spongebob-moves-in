#ifndef TEST_POINSETTIA_H
#define TEST_POINSETTIA_H

// HEX-791: one flower opposite the sign, across the paved factory spur.
#include "north_pole.h"

static int poinsettia(Game *g, int facing)
{
    int sign = north_pole(g);
    check_clear(g,-5,6,1);
    Object o = {POINSETTIA,BLOCK-5,BLOCK+6};
    for (int face = 2; face <= 3; ++face)
        CHECK(city_check_story(g->city,&g->town,o,-1,face) == PLACE_INVALID);
    int i = street_piece(g,POINSETTIA,-5,6,facing);
    CHECK(city_validate_layout(g->city,&g->town));
    CHECK(town_at(&g->town,footprints,(Cell){o.x,o.y}) == i);
    Cell path = {o.x,o.y+1};
    CHECK(city_paved(g->city,path) && town_at(&g->town,footprints,path) < 0);
    CHECK(town_at(&g->town,footprints,(Cell){o.x,o.y+2}) == sign && !g->town.flipped[sign]);
    return i;
}

static void flower_art(const Art *art, const char *dir)
{
    CHECK(!strcmp(catalog[POINSETTIA].name,"Poinsettia"));
    CHECK(footprints[POINSETTIA].w == 1 && footprints[POINSETTIA].h == 1);
    CHECK(!art->rear[POINSETTIA].id && !art->reverse[POINSETTIA].id);
    CHECK(art->shadow[POINSETTIA].id && !art->glass[POINSETTIA].id);
    Image src = art->masks[POINSETTIA];
    CHECK(src.data && src.width == 157 && src.height == 141);
    if (dir) {
        Image alpha = ImageFromChannel(src,3);
        CHECK(ExportImage(alpha,TextFormat("%s/silhouette.png",dir)));
        ImageFlipHorizontal(&alpha);
        CHECK(ExportImage(alpha,TextFormat("%s/flipped-silhouette.png",dir)));
        UnloadImage(alpha);
    }
}

static Vector2 flower_point(Viewport v, Rectangle box, int facing, int x, int y)
{
    float u = ((facing ? 156-x : x)+.5f)/157;
    return (Vector2){v.x+v.scale*(box.x+box.width*u),v.y+v.scale*(box.y+box.height*(y+.5f)/141)};
}

static Color flower_color(Image img, Viewport v, Rectangle box, int facing, int x, int y)
{
    Vector2 p = flower_point(v,box,facing,x,y);
    return GetImageColor(img,(int)p.x,(int)p.y);
}

static void flower_colors(Image img, Viewport v, Rectangle box, int facing, int sky)
{
    Color red = flower_color(img,v,box,facing,62,111);
    Color green = flower_color(img,v,box,facing,74,22);
    Color gold = flower_color(img,v,box,facing,82,83);
    CHECK(red.r > red.g+45 && green.g > green.r+10 && gold.g > red.g+35);
    if (sky != DAY) return;
    CHECK(difference(red,(Color){221,0,34,255}) < 25);
    CHECK(difference(green,(Color){0,136,17,255}) < 45);
    CHECK(difference(gold,(Color){255,238,51,255}) < 35);
    // The asymmetric petal must switch sides in the drawing as well as in picking.
    Color tip = flower_color(img,v,box,facing,25,93);
    Color gap = flower_color(img,v,box,facing,131,93);
    CHECK(tip.r > 190 && gap.g > tip.g+90);
}

static void flower_zoom(Game *g, Art *art, Viewport v, int index)
{
    Object o = g->town.objects[index];
    int facing = g->town.flipped[index];
    Rectangle box = object_box(g,art,o,facing);
    Vector2 foot = cell_screen(g->camera,o.x,o.y);
    float z = zoom_scale(g->camera.zoom), scale = z*v.scale;
    CHECK(fabsf(box.width-56.5f*z) < .01f && fabsf(box.height-box.width*141/157) < .01f);
    CHECK(fabsf(foot.x-box.x-box.width*(facing ? .494f : .506f)) < .01f);
    CHECK(fabsf(foot.y-box.y-box.height*.807f) < .01f && catalog[POINSETTIA].shadow == .35f);

    // The low petal at (25,93) has air at its reflected position.
    const Cell points[] = {{25,93},{74,22},{82,83},{62,111},{134,66},
                           {131,93},{12,15},{144,15},{79,128},{12,123}};
    for (size_t i = 0; i < sizeof points/sizeof *points; ++i) {
        Vector2 p = flower_point(v,box,facing,points[i].x,points[i].y);
        CHECK((pick_object(g,art,viewport_pointer(v,p)) == index) == (i < 5));
    }
    const int sky[] = {DAY,DUSK,NIGHT};
    for (int i = 0; i < 3; ++i) {
        g->sky_ticks = sky[i];
        Shadows plan;
        plan_shadows(&plan,g,art);
        int casts = 0;
        for (int j = 0; j < plan.count; ++j) {
            CastShadow s = plan.casts[j];
            if (s.kind != POINSETTIA) continue;
            CHECK(s.facing == facing && s.length > 0 && s.opacity > .01f);
            CHECK(hypotf(s.foot.x-foot.x,s.foot.y-foot.y) < .01f);
            CHECK(fabsf(s.height-(foot.y-box.y)) < .01f && fabsf(s.width-.96f*box.width) < .01f);
            ++casts;
        }
        // The flower takes light from the street; it has no bulb of its own.
        Vector2 light;
        float radius;
        CHECK(casts && !light_source(g,art,o,index,facing,&light,&radius));
        if (sky[i] != DAY && g->camera.zoom != ZOOM_MAX) continue;
        Image img = street_capture(g,art,v);
        if (g->camera.zoom == ZOOM_MAX) flower_colors(img,v,box,facing,sky[i]);
        if (sky[i] == DAY) {
            g->selected = index;
            Image outline = street_capture(g,art,v);
            g->selected = -1;
            CHECK(changed(img,outline,flower_point(v,box,facing,7,68),6*scale,5*scale) > 3*scale*scale);
            CHECK(changed(img,outline,flower_point(v,box,facing,129,122),6*scale,6*scale) > 3*scale*scale);
            CHECK(!changed(img,outline,flower_point(v,box,facing,12,12),2*scale,2*scale));
            UnloadImage(outline);
        }
        UnloadImage(img);
    }
}

static void flower_depth(Game *g, Art *art, ElfWorkers *crew, Viewport v)
{
    dock_block(g);
    int index = poinsettia(g,0);
    g->camera = (TownCamera){project(BLOCK-5,BLOCK+6),ZOOM_MAX};
    art->workers = crew;
    for (int facing = 0; facing < 2; ++facing) {
        g->town.flipped[index] = facing;
        for (int front = 0; front < 2; ++front) {
            passer(art,crew,ELF_3046,block_position(-352,front ? 28 : -24),false,ELF_IDLE,6);
            Image both = street_capture(g,art,v);
            crew->actor[ELF_3046].visible = false;
            Image flower = street_capture(g,art,v);
            --g->town.count;
            Image street = street_capture(g,art,v);
            crew->actor[ELF_3046].visible = true;
            Image elf = street_capture(g,art,v);
            ++g->town.count;
            CHECK(front_matches(both,front ? elf : flower,front ? flower : elf,street,80*v.scale*v.scale));
            UnloadImage(elf);
            UnloadImage(street);
            UnloadImage(flower);
            UnloadImage(both);
        }
    }
    art->workers = NULL;
    city_free(g->city);
}

#endif
