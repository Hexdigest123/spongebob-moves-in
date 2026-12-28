/* HEX-304: Dialogs.csv, character rows 444–588. English from EN_Sheet1.xml,
 * including the two QUEST_ID202014 keys for 2014. Leave wrapping to the panel. */
#include "dialogue.h"
#include "core/halloween.h"

#include <stddef.h>

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-field-initializers" // Omitted portraits use PORTRAIT_DEFAULT.
static const StoryLine lines[64][6] = {
    [2000-2000] = {
        {KRABS, FACE_ANNOYED, "SpongeBob! Help this old fella and be quick about it! He was clean shaven when he first came in here!"},
        {JENKINS_SPEAKER, FACE_HAPPY, "I'll have me a Rusty on Rye, please."},
        {SPONGEBOB, FACE_CURIOUS, "What the barnacle is a Rusty on Rye?"},
        {KRABS, FACE_ANNOYED, "That sandwich was made at a place that stood here long before the Krusty Krab. A place called Rusty's Rib Eye."},
        {KRABS, FACE_HAPPY, "You ain't getting that recipe unless you're versed in talking to the unliving!", PORTRAIT_KRABS_MONEYGRUBBING},
        {JENKINS_SPEAKER, FACE_NORMAL, "Well then, I'm gonna park myself in this town until you can make me a Rusty on Rye!"},
    },
    [2002-2000] = {
        {FORTUNE_TENT_SPEAKER, FACE_NORMAL, "Did I hear you need to speak with the unliving? That may be something I can help you with. Fetch me these items and then we may begin!"},
        {SPONGEBOB, FACE_NORMAL, "Hmmm. We need to go shopping at the Barg' N-Mart for these ingredients...", PORTRAIT_SACRED_TEXT},
    },
    [2004-2000] = {
        {SPONGEBOB, FACE_NORMAL, "Hey, um, are you a psychic?", PORTRAIT_SACRED_TEXT},
        {FORTUNE_TENT_SPEAKER, FACE_HAPPY, "Yes, I am. And you are SpongeBob SquarePants, no?"},
        {SPONGEBOB, FACE_NORMAL, "Whoa! Did your crystal ball tell you that?", PORTRAIT_SACRED_TEXT},
        {FORTUNE_TENT_SPEAKER, FACE_NORMAL, "No, it's on your name tag. Now hurry with those ingredients, there is a full moon tonight!"},
    },
    [2005-2000] = {
        {SPONGEBOB, FACE_NORMAL, "Ahh, the Barg' N-Mart, Bikini Bottom's most wonderful megastore.", PORTRAIT_SACRED_TEXT},
    },
    [2006-2000] = {
        {FORTUNE_TENT_SPEAKER, FACE_HAPPY, "Now we are ready to begin the Séance! Mix those ingredients together to make the summoning salve!"},
        {SPONGEBOB, FACE_NORMAL, "Mustard? Who would've thought this simple condiment could be such a strong metaphysical conductor!", PORTRAIT_SACRED_TEXT},
    },
    [2008-2000] = {
        {SPONGEBOB, FACE_NORMAL, "As consort to the spirit world, I now commence this séance.", PORTRAIT_SACRED_TEXT},
        {SPONGEBOB, FACE_NORMAL, "By the power of this sacred text-and yellow mustard-I hereby summon the spirit of Rusty's Rib Eye!", PORTRAIT_SACRED_TEXT},
    },
    [2010-2000] = {
        {SPONGEBOB, FACE_NORMAL, "Hey! I didn't summon you guys!", PORTRAIT_SACRED_TEXT},
        {CASPER_SPEAKER, FACE_ANNOYED, "No, summoning Rusty's Rib Eye did. With that, you've conjured up some spirited appetites!"},
        {SPONGEBOB, FACE_NORMAL, "You must be Rusty Rickets! How about spilling the beans on the old Rusty on Rye Recipe.", PORTRAIT_SACRED_TEXT},
        {RUSTY_SPEAKER, FACE_NORMAL, "Flip flip flip! Fa la la!"},
        {SPONGEBOB, FACE_NORMAL, "Well that was just...gibberish. How about showing me how to make one.", PORTRAIT_SACRED_TEXT},
        {RYE_SPEAKER, FACE_NORMAL, "Driftwood, Shellac and Spackle? That certainly sounds...industrial. Hey, I know where to get those items!"},
    },
    [2012-2000] = {
        {SPONGEBOB, FACE_NORMAL, "Alright, let's make this bad boy!", PORTRAIT_SACRED_TEXT},
    },
    [2014-2000] = {
        {CASPER_SPEAKER, FACE_ANNOYED, "That Rusty on Rye you made for Old Man Jenkins smelled absolutely grotesque!! You must make me one at once!"},
        {SPONGEBOB, FACE_HAPPY, "Boy, these are some demanding ghosts! We're gonna need more supplies."},
    },
    [2015-2000] = {
        {SPONGEBOB, FACE_HAPPY, "Ewww! Ectoplasm! Hey, maybe this stuff is like Jellyfish Jelly for ghosts!"},
    },
    [2016-2000] = {
        {SPONGEBOB, FACE_HAPPY, "Hey, Old Man Jenkins dropped a new recipe!"},
        {KRABS, FACE_HAPPY, "You know the drill, SpongeBob! Throw it on the menu!", PORTRAIT_KRABS_MONEYGRUBBING},
        {SPONGEBOB, FACE_CURIOUS, "It's made with Spackle and Barbecue Sauce!"},
        {KRABS, FACE_ANNOYED, "Eh, second thought, that sounds like a Rusty's Rib Eye sort of recipe."},
        {RUSTY_SPEAKER, FACE_NORMAL, "Flabba foo!"},
    },
    [2017-2000] = {
        {SPONGEBOB, FACE_HAPPY, "Hmmm. This sauce certainly looks... Terrifying. What on earth can I make with this?"},
        {CASPER_SPEAKER, FACE_ANNOYED, "What on Earth, probably nothing. But my ghost friends may have some new recipes, and that sauce will definitely hit the spot!"},
    },
    [2020-2000] = {
        {CASPER_SPEAKER, FACE_ANNOYED, "This place isn't looking scary enough. Hey you, \"Big Face,\" make this town scary or we'll haunt you while you cook!"},
        {SPONGEBOB, FACE_HAPPY, "Right away, your ghoulishnesses!"},
    },
    [2021-2000] = {
        {CASPER_SPEAKER, FACE_ANNOYED, "You call that scary? That wouldn't even scare Old Man Jenkins, and everything scares him. You'll have to do better than that, \"Big Face!\""},
    },
    [2022-2000] = {
        {SPONGEBOB, FACE_HAPPY, "Boy, these ghosts are serious about their scary. Well, I can be scary too. That's why they call me SpongeBob ScarePants!"},
        {KRABS, FACE_HAPPY, "Nobody calls you that. You very well know that we call you SpongeBob ScaredyPants!", PORTRAIT_KRABS_MONEYGRUBBING},
    },
    [2024-2000] = {
        {CASPER_SPEAKER, FACE_ANNOYED, "Not bad, but this would barely get a gasp out of the living. Why don't you add a haunted house for some real screams!"},
    },
    [2026-2000] = {
        {FORTUNE_TENT_SPEAKER, FACE_NORMAL, "Hello again, SpongeBob. How did the Séance go?"},
        {SPONGEBOB, FACE_NORMAL, "It worked a little too well I'm afraid. All these ghosts are here now, and they're pretty demanding!"},
        {CASPER_SPEAKER, FACE_ANNOYED, "One haunted house, that's all we asked for! How about a masked maniac to add some scary charm?"},
    },
    [2028-2000] = {
        {CASPER_SPEAKER, FACE_ANNOYED, "Rusty had a doctor's appointment and needs you to take over in the kitchen. And be quick about it, we're hungry, \"Big Face!\""},
        {SPONGEBOB, FACE_CURIOUS, "My name is SpongeBob Scared... I mean, SquarePants! And a doctor's appointment? He's not even alive, why would he need a doctor?"},
        {CASPER_SPEAKER, FACE_ANNOYED, "It's a Witch Doctor."},
    },
    [2030-2000] = {
        {FORTUNE_TENT_SPEAKER, FACE_HAPPY, "These ghosts are so rude, one of them just called me Ma'am?!"},
        {SPONGEBOB, FACE_NORMAL, "That's... terrible! What can we do to get rid of these pesky poltergeists?"},
        {FORTUNE_TENT_SPEAKER, FACE_NORMAL, "Help me set up shop in Bikini Bottom, and then those ghosts will be toast."},
    },
    [2031-2000] = {
        {SPONGEBOB, FACE_CURIOUS, "I can't seem to get the ghosts to leave!"},
        {FORTUNE_TENT_SPEAKER, FACE_NORMAL, "Do not give up SpongeBob, continue feeding them everyday. That Ectoplasm is very valuable, you know."},
        {SPONGEBOB, FACE_HAPPY, "I live to serve Bikini Bottom and its citizens, but these ghosts are another story... They're not so easy to please!"},
        {FORTUNE_TENT_SPEAKER, FACE_HAPPY, "Just keep them content. I have spent much time consulting my crystal ball, and I have foreseen that at the end of the haunting season, your luck will change!"},
    },
    [2032-2000] = {
        {FORTUNE_TENT_SPEAKER, FACE_HAPPY, "Something has to be done about these ghosts, SpongeBob!"},
        {SPONGEBOB, FACE_HAPPY, "Well, we summoned them with Mustard! So what can we use to banish them... Oh no way, it can't be that easy!"},
        {FORTUNE_TENT_SPEAKER, FACE_NORMAL, "Sometimes the answer is right under your big, yellow nose. Well done, SpongeBob!"},
    },
    [2033-2000] = {
        {FORTUNE_TENT_SPEAKER, FACE_NORMAL, "The ghosts are still here! We must have missed something. Say, what is the expiration date on that Ketchup?"},
        {SPONGEBOB, FACE_CURIOUS, "It says November 1st of this year! Boy, Mr. Krabs needs to buy some new ketchup."},
        {FORTUNE_TENT_SPEAKER, FACE_HAPPY, "That is the missing piece to the puzzle, SpongeBob. When that ketchup expires, so too will these ghosts!"},
    },
    [2044-2000] = {
        {SLASHER_SPEAKER, FACE_NORMAL, "(Growl) (Grunt) (Grunt)"},
        {SPONGEBOB, FACE_CURIOUS, "What's that, Slasher? You're hungry?"},
        {SLASHER_SPEAKER, FACE_NORMAL, "(Grunt) (Growl) (Growl) (Growl) (Grunt)"},
        {SPONGEBOB, FACE_HAPPY, "And you need extra protein and carbs after biking all around town? Why not try some delicious Krabby Patties?!"},
    },
    [2046-2000] = {
        {SLASHER_SPEAKER, FACE_NORMAL, "(Grunt) (Growl) (Grunt)"},
        {SPONGEBOB, FACE_CURIOUS, "What's that, Slasher? You want us to place a Clock Tower in town?"},
        {SLASHER_SPEAKER, FACE_NORMAL, "(Growl) (Grunt) (Grunt) (Grunt) (Growl)"},
        {SPONGEBOB, FACE_HAPPY, "Slasher ol' pal, I never pegged you as the architectural type. We'll have a Clock Tower in—wait for it—no time at all!"},
    },
    [2048-2000] = {
        {JENKINS_SPEAKER, FACE_HAPPY, "Good thing you can make a mean Rusty on Rye because I've got a mighty hankerin' for one, or two... Heck, why don't you make me five?!"},
    },
    [2050-2000] = {
        {JENKINS_SPEAKER, FACE_HAPPY, "Hmm, my house seems to be lacking that special something. Something to really make this place home... Something that says, “go away crows!”"},
    },
    [2052-2000] = {
        {JENKINS_SPEAKER, FACE_HAPPY, "Almost there, but I need one more thing to make my home truly complete. Something classy."},
    },
    [2054-2000] = {
        {ANGLER_SPEAKER, FACE_NORMAL, "Man, this town is dead. How about a few gravestones, that should liven the place up a bit! Heh."},
        {SPONGEBOB, FACE_HAPPY, "Real comedian, this guy."},
    },
    [2056-2000] = {
        {ANGLER_SPEAKER, FACE_NORMAL, "And how about something that honors the tall tales of horror... on the high seas."},
        {SPONGEBOB, FACE_HAPPY, "Where does he come up with this stuff?"},
    },
    [2058-2000] = {
        {ANGLER_SPEAKER, FACE_NORMAL, "Heh, I can just feel the scariness brewing! So let's place a Witch's Cauldron."},
    },
    [2062-2000] = {
        {JENKINS_SPEAKER, FACE_HAPPY, "I see you learned how to make the Rusty on Rye! Well what you waitin' for, I got a mighty hankering for one!"},
    },
    [2063-2000] = {
        {JENKINS_SPEAKER, FACE_HAPPY, "That there's the best dang sandwich I've ever tasted! Great job, there little yellow fella!"},
    }
};
#pragma GCC diagnostic pop

const StoryLine *halloween_line(int did, int index)
{
    if (did < 2000 || did > 2063 || (unsigned)index >= 6) return NULL;
    const StoryLine *line = &lines[did-2000][index];
    return line->text ? line : NULL;
}

// Each group precedes the action it describes. No clock or dialogue state
// changes here. 2033 explains the failure before the date marker is reached.
const StoryLine *halloween_scene(const FirstDay *day, int index)
{
    static const int groups[H_GOALS][3] = {
        [H_SHOP]={2000,2002,2004}, [H_MUSTARD]={2005,2006}, [H_SITE]={2008},
        [H_SUPPLIES]={2010}, [H_COOK]={2012}, [H_FIRST]={2062}, [H_CASPER]={2063,2014},
        [H_SAUCE]={2015,2016}, [H_PATCH]={2017,2020}, [H_TREE1]={2021,2022},
        [H_HOUSE]={2024}, [H_BURGERS]={2026,2044}, [H_CLOCK]={2026,2046}, [H_ROUND]={2028},
        [H_TENT]={2030}, [H_PESKY]={2031}, [H_FIVE]={2048}, [H_SCARECROW]={2050},
        [H_BOAT]={2052}, [H_GRAVE1]={2054}, [H_SHIP]={2056}, [H_CAULDRON]={2058},
        [H_KEBOBS]={2032}, [H_EXPIRY]={2033}
    };
    if (index < 0 || !halloween_poltergeist(day) || !season_untold(day)) return NULL;
    int goal = day->season.goal;
    if (goal == H_SEANCE) return day->halloween.short_scene ? halloween_line(2000,index) : NULL;
    if (goal == H_PATCH && !day->halloween.first) return halloween_line(2020,index);
    if (goal == H_CLOCK && !day->halloween.short_scene) return halloween_line(2046,index);
    if (goal == H_EXPIRY && day->halloween.short_scene) return NULL;
    for (int i = 0; i < 3 && groups[goal][i]; ++i) {
        const StoryLine *line;
        for (int j = 0; (line = halloween_line(groups[goal][i],j)); ++j)
            if (!index--) return line;
    }
    return NULL;
}
