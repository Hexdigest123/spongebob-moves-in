#include "dialogue.h"

#include <stddef.h>

// Dialogue sequence numbers, Dialogs.csv IDs and English Sheet1 text.
static const StoryLine scenes[TALK_COUNT][18] = {
    [TALK_INTRO] = { // 40000: 793
        {SPONGEBOB, FACE_HAPPY, "Ahh... Bikini Bottom, it's everything I dreamed it would be!"},
        {SPONGEBOB, FACE_CURIOUS, "Let me just drop off my stuff... Uh, Gary, where's my house?"},
    },
    [TALK_PINEAPPLE] = { // 40002: 797-798
        {SPONGEBOB, FACE_HAPPY, "There's the finest eating establishment ever established for eating... "
                                "The Krusty Krab!"},
        {KRABS, FACE_HAPPY, "I'm Eugene H. Krabs, sole proprietor of the Krusty Krab. "
                            "You look ready for work! How about you go plant some lettuce?!"},
    },
    [TALK_COOK] = { // 40024: 826-828
        {KRABS, FACE_ANNOYED, "This is it, laddie! The final test to be my NEW FRY COOK!! Are you ready, boy?"},
        {SPONGEBOB, FACE_NORMAL, "Mr. Krabs, I've been training my whole life for the day I could join the Krusty crew!"},
        {SPONGEBOB, FACE_HAPPY, "I'M READY!!!"},
    },
    [TALK_DAVE] = { // 40026: 831
        {DAVE, FACE_CURIOUS, "What is that amazing smell?!"},
        {DAVE, FACE_HAPPY, "It smells like pure happiness... and grease. I can't explain it, but I must move here!"},
    },
    [TALK_LUNCH] = { // 40033: 839-843
        {DAVE, FACE_HAPPY, "It tastes even better than it smells! What's this place called again?"},
        {KRABS, FACE_CURIOUS, "This is me world famous Krusty Krab! And you've just had a Krabby Patty "
                              "freshly prepared by... er, what's your name again boy?"},
        {SPONGEBOB, FACE_HAPPY, "SpongeBob Squarepants, at your service!!"},
        {KRABS, FACE_HAPPY, "CONGRATULATIONS!! SpongeBob Squarepants, welcome aboard as my new FRY COOK!"},
        {SPONGEBOB, FACE_HAPPY, "YES!!! This is the BEST DAY EVER!"},
    },
    [TALK_BAKERY] = { // 11, 37, 96: 15, 73, 152 adapted for the open bakery
        {SPONGEBOB, FACE_HAPPY, "The Bakery is open for business!"},
        {KRABS, FACE_HAPPY, "At last! A supplier for warm, toasty buns!"},
        {SPONGEBOB, FACE_HAPPY, "Need more room to build? Press L in town to pick a parcel next to ours!"},
    },
    [TALK_LAND] = { // 98: 155, with the desktop clearing action
        {SPONGEBOB, FACE_HAPPY, "Way to go buddy! Look at all that extra space."},
        {SPONGEBOB, FACE_NORMAL, "We can tidy up anytime! Click a plant, rock or shell on our land, then press Clear."},
    },
    [TALK_CLEAR] = { // 40036, 40038: 846, 854 adapted for either new neighbor
        {DAVE, FACE_HAPPY, "I love this place! It's in the middle of nowhere so I can eat my burger in peace and quiet..."},
        {SPONGEBOB, FACE_HAPPY, "Now we've got room for neighbors! Should we build Patrick's Rock or Squidward's house first?"},
        {KRABS, FACE_HAPPY, "More paying customers! Keep that grill hot, SpongeBob!"},
    },
    [TALK_KAREN] = { // 3000: 1631-1636
        {PLANKTON, FACE_NORMAL, "Bottomites should be beating down my door. But I haven't had a single customer."},
        {PLANKTON, FACE_NORMAL, "It's like nobody appreciates the raw appeal of using frozen ingredients!"},
        {KAREN_SPEAKER, FACE_NORMAL, "Maybe they understand it all too well."},
        {PLANKTON, FACE_CURIOUS, "I just need to get everyone's attention. But how?"},
        {KAREN_SPEAKER, FACE_NORMAL, "You mean, how will you get anyone's attention? "
                                     "Or do you mean, how will you not get stepped on?"},
        {PLANKTON, FACE_HAPPY, "I know how to do BOTH of those things AND drum up some business!"},
    },
    [TALK_PEARL] = { // Desktop welcome at the Anchor House.
        {PEARL, FACE_NORMAL, "Daddy! You said my new room had an ocean view!"},
        {KRABS, FACE_HAPPY, "Aye, Pearl! Just look out the porthole."},
        {PEARL, FACE_NORMAL, "We LIVE in the ocean! At least tell me you saved me a Krabby Patty."},
        {KRABS, FACE_HAPPY, "One Krabby Patty for me little girl! I'll even draw a heart in the ketchup."},
    },
#include "snow_lines.inc"
    [TALK_BILL] = { // 40036: 846-850
        {DAVE, FACE_HAPPY, "I love this place! It's in the middle of nowhere so I can eat my burger in peace and quiet..."},
        {BILL, FACE_HAPPY, "So, this is where the delicious trail of greasy goodness is coming from?"},
        {DAVE, FACE_ANNOYED, "Aw, man, this place is already going to the anchovies..."},
        {KRABS, FACE_HAPPY, "It is indeed, my hungry sir! Welcome to the world famous Krusty Krab!"},
        {BILL, FACE_HAPPY, "Never heard of it. But I'd move here if it meant I could swim in this gourmet grease "
                           "all day long. In fact, I'm going to!"},
    },
    [TALK_SQUILLIAM] = { // 2702: 1297-1300
        {SQUILLIAM, FACE_HAPPY, "Squidward, please, stop strangling that poor animal! "
                                "I can't bear to hear its horrible cries of anguish any longer!"},
        {SQUIDWARD, FACE_NORMAL, "Oh, no... Squilliam Fancyson, my old rival from high school band class..."},
        {SQUILLIAM, FACE_HAPPY, "Yes, Squiddy, and I not only have my own band, I am fabulously rich, famous, "
                                "and living your dreams!"},
        {SQUIDWARD, FACE_NORMAL, "Oh, yeah? I know something I can do better than you!"},
    },
};
_Static_assert(TALK_COUNT-TALK_BILL == NEWCOMERS, "Give each newcomer a conversation");

int snow_scene(const FirstDay *day)
{
    switch (snow_dialogue(day)) {
    case 0: return -1;
    case SNOW_EUREKA: return TALK_SNOW_EUREKA;
    case SNOW_END: return TALK_SNOW_END;
    case SNOW_FAREWELL: return TALK_SNOW_FAREWELL;
    default: return TALK_SNOW+(day->snow.step ? day->snow.step-1 : 0);
    }
}

const StoryLine *story_line(int scene, int index) {
    if (scene < 0 || scene >= TALK_COUNT || index < 0 ||
        (size_t)index >= sizeof scenes[0] / sizeof scenes[0][0]) return NULL;
    const StoryLine *line = &scenes[scene][index];
    return line->text ? line : NULL;
}

int *story_saved_line(FirstDay *day, int scene)
{
    if (scene == TALK_KAREN) return &day->karen_line;
    if (scene == TALK_PEARL) return &day->pearl_line;
    return scene >= TALK_BILL && scene < TALK_COUNT ? &day->newcomer_line[scene-TALK_BILL] : NULL;
}
