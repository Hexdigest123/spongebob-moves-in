/* The author of the quest will schedule these scenes. Exercise them by name
 * here without assigning them a bit, reward or entry in the town file. */
#include "dialogue.h"
#include "editor.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#expr); exit(EXIT_FAILURE); \
} } while (0)

// Dialogs.csv character rows only. FNV-1a of the English lines, one LF each,
// replacing each supplied || with one space. Keep the two halves of 3600 apart.
static const struct { int scene; const char *cast; uint32_t text; } script[] = {
    {TALK_NAVY_3600,      "KSKSK",        0xd3b498ab},
    {TALK_NAVY_3600_HALL, "KSK",          0x38647847},
    {TALK_NAVY_3602,      "IQIQISQQKQKS", 0x74d97d82},
    {TALK_NAVY_3604,      "SPSPSPS",      0x5786deb3},
    {TALK_NAVY_3606,      "ISITSTITP",    0x1077cc9d},
    {TALK_NAVY_3608,      "KSKKSK",       0xf6345b82},
    {TALK_NAVY_3610,      "KISISTSIKS",   0x2ac7eb36},
    {TALK_NAVY_3612,      "SPSPSP",       0x5f448fec},
    {TALK_NAVY_3614,      "K",            0xc2b942d6},
    {TALK_NAVY_3616,      "KPSKSKS",      0xd7a516dd},
    {TALK_NAVY_3617,      "TIKTIK",       0x6c675d82}
};

static Game game;

static void check_scene(int i)
{
    static const int cast[] = {
        ['K']=KRABS, ['S']=SPONGEBOB, ['P']=PATRICK, ['Q']=SQUIDWARD,
        ['I']=IRON_EYE_SPEAKER, ['T']=TORPEDO_BELLY_SPEAKER
    };
    int scene = script[i].scene, n = (int)strlen(script[i].cast);
    CHECK(scene < TALK_BILL && !talk_bit(scene) && !story_saved_line(&game.day,scene));
    CHECK(!story_line(scene,-1) && !story_line(scene,n));
    story_talk(&game,scene);
    uint32_t text = 2166136261u;
    for (int j = 0; j < n; ++j) {
        CHECK(game.panel == TALK_PANEL && game.talk_scene == scene && game.talk_index == j);
        const StoryLine *line = story_line(scene,j);
        CHECK(line && line->who == cast[(unsigned char)script[i].cast[j]]);
        CHECK(line->face >= 0 && line->face < FACE_COUNT && *line->text);
        if (line->who >= RESIDENT_COUNT) CHECK(line->face == FACE_NORMAL);
        CHECK(story_has_next(&game.day,scene,j) == (j+1 < n));
        for (const unsigned char *p = (const unsigned char *)line->text; *p; ++p)
            text = (text ^ *p)*16777619u;
        text = (text ^ '\n')*16777619u;
        editor_action(&game,(Action){ACT_TALK_NEXT,0});
    }
    CHECK(text == script[i].text && game.panel == NO_PANEL && game.talk_pause == 150);
    story_talk_step(&game,149);
    story_talk(&game,scene);
    CHECK(game.panel == NO_PANEL && game.talk_pause == 1);
    story_talk_step(&game,1);
    story_milestone(&game,story_stage(&game.day));
    CHECK(game.panel == NO_PANEL && !game.talk_pause);
}

int main(void)
{
    game_init(&game);
    game.mode = STORY;
    day_init(&game.day);
    CHECK(day_town(&game.day,&game.town));
    FirstDay before = game.day;
    for (size_t i = 0; i < sizeof script/sizeof *script; ++i) check_scene((int)i);
    CHECK(!memcmp(&game.day,&before,sizeof before) && !game.dirty);
    CHECK(story_saved_line(&game.day,TALK_BILL) == &game.day.newcomer_line[0]);
    CHECK(story_saved_line(&game.day,TALK_SQUILLIAM) == &game.day.newcomer_line[1]);
    return 0;
}
