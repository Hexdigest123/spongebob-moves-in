/* Micro event 17: character rows in Dialogs.csv order, with the localized
 * English text (FNV-1a, one LF per line, layout bars removed). */
#include "dialogue.h"
#include "editor.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

static const struct { int scene, first; const char *cast, *faces; uint32_t text; } script[] = {
    {TALK_MARS_3700,        2208, "SPVSPS",        "NCNCCC",        0x167a09de},
    {TALK_MARS_3702,        2216, "SQKPSQKS",      "CAHCCAAC",      0xe3b4ed65},
    {TALK_MARS_3704,        2226, "SPSPESPS",      "CCCCACCH",      0x2554f8f5},
    {TALK_MARS_3706,        2236, "SPSPS",         "CNANA",         0x5690bc7e},
    {TALK_MARS_3708,        2244, "ASAPASES",      "HHHCNNAC",      0x8047657a},
    {TALK_MARS_3710,        2254, "APASASASA",     "NNNHNHNHN",     0x70cb7399},
    {TALK_MARS_3712,        2265, "TSISTITTTI",    "NANANNNNNN",    0x8e1e76bf},
    {TALK_MARS_3714,        2277, "LSRES",         "NCNAC",         0x42236e8c},
    {TALK_MARS_3716,        2284, "PSPSP",         "NCNCN",         0xf1039112},
    {TALK_MARS_3718,        2291, "STITITSP",      "HNNNNNAN",      0x37aeeb54},
    {TALK_MARS_3720,        2301, "LRSLR",         "HNAAN",         0xda615d9c},
    {TALK_MARS_3722,        2308, "STLTLI",        "ANHNCN",        0x8407ef93},
    {TALK_MARS_3722_ROCKET, 2315, "APSPSS",        "NNHNAA",        0x503e5b41},
    {TALK_MARS_3724,        2323, "SPES",          "CNAC",          0x0aa4028f},
    {TALK_MARS_3726,        2329, "AASASA",        "NNCNHN",        0x2ff5697f},
    {TALK_MARS_3728,        2337, "PSASASAP",      "NCAAAAAN",      0xe735ebcf},
    {TALK_MARS_3729,        2347, "PSPESEPEPASAP", "NCNNCNNNNHAHN", 0x20765368},
    {TALK_MARS_3730,        2360, "SPS",           "HNH",           0x8f6ca5b9}
};

static Game game;

static void check_pause(int scene)
{
    CHECK(game.panel == NO_PANEL && game.talk_pause == 150);
    game.pressed = true;
    story_talk_step(&game,150);
    game.pressed = false;
    CHECK(game.talk_pause == 150);
    int step = game.fast ? 5 : 1;
    for (int t = 0; t < 150; t += step) {
        story_talk(&game,scene);
        CHECK(game.panel == NO_PANEL && game.talk_pause == 150-t);
        story_talk_step(&game,step);
    }
    story_milestone(&game,story_stage(&game.day));
    CHECK(!game.talk_pause && game.panel == NO_PANEL);
}

static int exchange(int i)
{
    static const int cast[] = {
        ['S']=SPONGEBOB, ['P']=PATRICK, ['V']=MARTIAN_TV_SPEAKER, ['Q']=SQUIDWARD,
        ['K']=KRABS, ['E']=PEARL, ['A']=SANDY, ['T']=TORPEDO_BELLY_SPEAKER,
        ['I']=IRON_EYE_SPEAKER, ['L']=PLANKTON, ['R']=KAREN_SPEAKER
    };
    int scene = script[i].scene, n = (int)strlen(script[i].cast);
    CHECK(scene < TALK_BILL && !talk_bit(scene) && !story_saved_line(&game.day,scene));
    CHECK(!story_line(scene,-1) && !story_line(scene,n) && (int)strlen(script[i].faces) == n);
    story_talk(&game,scene);
    uint32_t text = 2166136261u;
    for (int j = 0; j < n; ++j) {
        CHECK(game.panel == TALK_PANEL && game.talk_scene == scene && game.talk_index == j);
        const StoryLine *line = story_line(scene,j);
        CHECK(line && line->who == cast[(unsigned char)script[i].cast[j]]);
        CHECK(line->face >= 0 && line->face < FACE_COUNT && "NHCA"[line->face] == script[i].faces[j]);
        CHECK(story_has_next(&game.day,scene,j) == (j+1 < n));
        CHECK(*line->text && !strchr(line->text,'|'));
        for (const unsigned char *p = (const unsigned char *)line->text; *p; ++p)
            text = (text ^ *p)*16777619u;
        text = (text ^ '\n')*16777619u;
        editor_action(&game,(Action){ACT_TALK_NEXT,0});
    }
    CHECK(text == script[i].text);
    check_pause(scene);
    return n;
}

static void check_order(bool fast)
{
    game_init(&game);
    game.mode = STORY;
    game.fast = fast;
    day_init(&game.day);
    CHECK(day_town(&game.day,&game.town));
    FirstDay before = game.day;
    int id = 2208, lines = 0;
    for (size_t i = 0; i < sizeof script/sizeof *script; ++i) {
        CHECK(script[i].first == id && script[i].scene == TALK_MARS_3700+(int)i);
        int n = exchange((int)i);
        lines += n;
        id += n;
        if (id == 2241 || id == 2314) ++id; // Quest line start and completion.
        // Each objective has a start and completion, including 2336 (3727).
        if (script[i].scene != TALK_MARS_3722 && script[i].scene <= TALK_MARS_3728) id += 2;
        CHECK(!memcmp(&game.day,&before,sizeof before) && !game.dirty);
    }
    CHECK(id == 2363 && lines == 123);
    CHECK(story_saved_line(&game.day,TALK_BILL) == &game.day.newcomer_line[0]);
    CHECK(story_saved_line(&game.day,TALK_SQUILLIAM) == &game.day.newcomer_line[1]);
}

int main(void)
{
    check_order(false);
    check_order(true);
    return 0;
}
