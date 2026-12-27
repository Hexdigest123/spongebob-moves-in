#include "dialogue.h"

#include <stddef.h>

// Dialogue sequence numbers, Dialogs.csv IDs and English Sheet1 text.
static const StoryLine scenes[TALK_COUNT][20] = {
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
    [TALK_BAKERY] = { // 11, 37, then 20 if the first parcel is still for sale.
        {COOK_SPEAKER, FACE_NORMAL, "The Bakery is open for business!"},
        {COOK_SPEAKER, FACE_HAPPY, "You gotta try a bun fresh out of the oven, it will melt in your mouth!"},
        {KRABS, FACE_HAPPY, "At last! A supplier for warm, toasty buns!"},
        {REALTOR_SPEAKER, FACE_HAPPY, "DING DONG!"},
        {SPONGEBOB, FACE_CURIOUS, "Where did you come from?!"},
        {REALTOR_SPEAKER, FACE_HAPPY, "I'm Ding Dong from Bikini Bottom Realty.  Word is quickly spreading "
                                     "about Bikini Bottom."},
        {SPONGEBOB, FACE_HAPPY, "I do what I can."},
        {REALTOR_SPEAKER, FACE_HAPPY, "Well, it's getting crowded here and we need more space for new friends!"},
        {KRABS, FACE_HAPPY, "And new customers!"},
    },
    [TALK_LAND] = { // 74, with the desktop clearing action
        {REALTOR_SPEAKER, FACE_HAPPY, "Way to go!  But we need to clean that stuff up so there will be "
                                     "even more room to build!"},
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
    [TALK_TOAST] = { // 232
        {SPONGEBOB, FACE_HAPPY, "Mr. Krabs wants more cheap food to sell at the Krusty Krab. "
                                "I wonder what goodies we can get from the Bakery?"},
        {COOK_SPEAKER, FACE_HAPPY, "I have goodies that'll go BOOM on your tastebuds!  Ready... Set...  TOAST!"},
    },
    [TALK_ROCK] = { // 422
        {REALTOR_SPEAKER, FACE_HAPPY, "I got an unusual request from a pink starfish.  He wants us to build him "
                                     "a rock.  Why do I always get the strange ones?"},
    },
    [TALK_MOAI] = { // 430
        {REALTOR_SPEAKER, FACE_HAPPY, "Hello Mr. Tentacles, this is Bikini Bottom Realty calling.  "
                                     "Do I have a place for you!"},
        {SQUIDWARD, FACE_NORMAL, "Perfect.  Nothing but peace and quiet without any annoying neighbors."},
    },
    [TALK_POLICE] = { // 404
        {REALTOR_SPEAKER, FACE_HAPPY, "Jaywalking is running rampant. Build a Police Station to get some law "
                                     "on the streets."},
    },
    [TALK_CINEMA] = { // 424, using the name on the cinema panel
        {REALTOR_SPEAKER, FACE_HAPPY, "Okay, try to not flip out!  The critic wants to build a Movie Theater here!"},
        {REALTOR_SPEAKER, FACE_HAPPY, "Let's build the Reef Cinema!  Then Bikini Bottom will get its first celebrity!"},
    },
    [TALK_JAIL] = { // 414
        {REALTOR_SPEAKER, FACE_HAPPY, "We need a place to lock up criminal masterminds like Man Ray!  "
                                     "Let's build a Jail!"},
    },
    [TALK_TUNA] = { // 2910
        {SPONGEBOB, FACE_CURIOUS, "Mr. Krabs, whatever happened to Plankton?"},
        {KRABS, FACE_NORMAL, "He made the biggest mistake of his short life… And by that I mean, "
                             "his life of being short!"},
        {KRABS, FACE_NORMAL, "He tried to open the Chum Bucket the same day I opened me Krusty Krab! "
                             "Let's just say his restaurant came up short too!"},
        {SPONGEBOB, FACE_CURIOUS, "That was a long time ago. What's he doing now?"},
        {KRABS, FACE_ANNOYED, "Plotting to get the secret recipe to me Krabby Patties, I bet! "
                              "We need to stay vigilant! No tellin' when he'll strike!"},
        {TUNA_SPEAKER, FACE_NORMAL, "Meanwhile… ...in Bikini Bottom… ...at a secret undisclosed location "
                                    "of a hidden nature..."},
        {KAREN_SPEAKER, FACE_NORMAL, "Sheldon! What are you doing now?"},
        {PLANKTON, FACE_ANNOYED, "What d'ya think I'm doing?"},
        {KAREN_SPEAKER, FACE_NORMAL, "Sitting in the dark, licking your wounds, eating Chum Burgers, "
                                     "dreaming of world domination… So, same as always."},
        {PLANKTON, FACE_CURIOUS, "You're right about the licking, the eating, the dreaming... "
                                 "But I also noticed my Chum Burgers are tasting a lot better lately..."},
        {PLANKTON, FACE_HAPPY, "No one else buys Chum so Barg'N-Mart freezes it now. As if Chum could go bad! "
                               "But now I've discovered frozen ingredients makes food taste better!"},
        {KAREN_SPEAKER, FACE_NORMAL, "Are you sure about that? I've never eaten anything, but I've heard "
                                     "frozen food just has less taste--"},
        {PLANKTON, FACE_HAPPY, "Don't you see? I can harness the power of frozen water to make tasty chum! "
                               "I don't need the secret formula to Krabby Patties!"},
        {PLANKTON, FACE_HAPPY, "It's time to rebuild the Chum Bucket! But this time... ...Supersized!"},
    },
    [TALK_CRICKET] = { // 2918
        {PLANKTON, FACE_HAPPY, "It's finished! It's perfect! It's ALIVE--wait...I mean...it's time to announce "
                               "the Grand Re-Opening of..."},
        {PLANKTON, FACE_HAPPY, "The Chum Bucket 2.0!"},
        {CRICKET_SPEAKER, FACE_NORMAL, "(chirp, chirp)"},
        {PLANKTON, FACE_NORMAL, "What? Nobody wants to taste the future?"},
        {PATRICK, FACE_CURIOUS, "Hmmm...I've never eaten a calendar before... Do you suck on it or bite into it?"},
        {SPONGEBOB, FACE_CURIOUS, "I thought you said frozen food was the future, Plankton. "
                                  "That doesn't look frozen to me."},
        {PLANKTON, FACE_ANNOYED, "The INGREDIENTS were frozen, not the burger! Philistines! "
                                 "They're not taking me seriously..."},
        {PLANKTON, FACE_HAPPY, "I'M SUPER SERIOUS! I need more recipes, and to step up production, "
                               "and make my own chum ingredients, so I won't have to buy all my Chum Chunks "
                               "from the Barg'N-Mart any more..."},
        {PLANKTON, FACE_HAPPY, "I'll also need to be able to freeze those Chum Chunks myself... It's Inventing Time!"},
    },
    [TALK_CUSTOMER] = { // 3004
        {KAREN_SPEAKER, FACE_NORMAL, "Sheldon, look, there's a customer outside."},
        {PLANKTON, FACE_ANNOYED, "How gullible do you think I am?"},
        {KAREN_SPEAKER, FACE_NORMAL, "So, you expect customers to come, but you don't actually believe they will come?"},
        {PLANKTON, FACE_ANNOYED, "What can I say, Karen? I'm a complex single-celled organism."},
        {CUSTOMER_SPEAKER, FACE_NORMAL, "Can I get a Chum Burger?"},
        {PLANKTON, FACE_ANNOYED, "A likely story! What do you really want?"},
        {CUSTOMER_SPEAKER, FACE_NORMAL, "A Chum Shake and Chum Fries to go with it?"},
        {PLANKTON, FACE_HAPPY, "Really?! Yes, here's your order, come again soon! How about in about an hour?"},
        {KAREN_SPEAKER, FACE_NORMAL, "There, Sheldon, now you can stop complaining. "
                                     "You ARE going to stop complaining, right?"},
        {PLANKTON, FACE_HAPPY, "I'm going to pull out all the stops! He's going to tell his friends how great "
                               "my restaurant is, and I need to be ready!"},
    },
    [TALK_CAUGHT] = { // 3010
        {CUSTOMER_SPEAKER, FACE_NORMAL, "Can I have another Chum Burger, Chum Fries, and Chum Shake?"},
        {KRABS, FACE_ANNOYED, "What's going on here? Why are you ordering all this Chum, fella? "
                              "You fertilizing your garden?"},
        {CUSTOMER_SPEAKER, FACE_NORMAL, "No. This food is delicious. Can I have it To Go?"},
        {KRABS, FACE_CURIOUS, "Let's see you eat it here. You know, so we can see you really eat it. "
                              "Not spread it on your garden."},
        {CUSTOMER_SPEAKER, FACE_ANNOYED, "No way! That TV set over there is only paying me to order meals. "
                                         "You couldn't pay me enough to actually eat them!"},
        {KRABS, FACE_HAPPY, "Ha! Just like I thought!"},
        {PLANKTON, FACE_ANNOYED, "Karen! How could you?"},
        {KAREN_SPEAKER, FACE_NORMAL, "I'd do just about anything to stop your complaining. "
                                     "What are you going to do now, go off and sulk?"},
        {PLANKTON, FACE_ANNOYED, "No, KAREN, I'm NOT going to go off and sulk!"},
    },
    [TALK_JELLYSPOTTERS] = { // 416
        {REALTOR_SPEAKER, FACE_HAPPY, "It's time for the Biannual Jellyfish Convention!  Let's build the Jellyspotters Stand!"},
    },
    [TALK_SPITOON] = { // 426
        {REALTOR_SPEAKER, FACE_HAPPY, "Bikini Bottom is looking way too respectable!  Let's build the Salty Spitoon!"},
    },
    [TALK_NAVY_3600] = { // 2116-2120, before the quest line offer at 2121
        {KRABS, FACE_HAPPY, "SpongeBob! Me old navy shipmates are coming fer a reunion!"},
        {SPONGEBOB, FACE_CURIOUS, "Oh no! We better get you to the gym right away!"},
        {KRABS, FACE_ANNOYED, "What are ye talkin' about, lad?"},
        {SPONGEBOB, FACE_CURIOUS, "You don't want your navy buddies seeing you like. . . like this, do you?"},
        {KRABS, FACE_ANNOYED, "I'll have ye know, SpongeBob, they call me Armor Abs Krabs! And as soon as I get "
                              "me old uniform, yer gonna see it still fits me like another shell!"},
    },
    [TALK_NAVY_3600_HALL] = { // 2122-2124, still 3600 (TEXT6-8)
        {KRABS, FACE_HAPPY, "While I look fer it, go reserve the Bikini Bottom Convention Hall."},
        {SPONGEBOB, FACE_CURIOUS, "We have one of those?"},
        {KRABS, FACE_ANNOYED, "That be yer problem, lad, not mine."},
    },
    [TALK_NAVY_3602] = { // 2127-2138
        {IRON_EYE_SPEAKER, FACE_NORMAL, "Hey you! Squid!"},
        {SQUIDWARD, FACE_ANNOYED, "That's SquidWARD. Can I take your order?"},
        {IRON_EYE_SPEAKER, FACE_NORMAL, "I ORDER you to go and get me Armor Abs Krabs!"},
        {SQUIDWARD, FACE_ANNOYED, "No special requests, SIR. Just what you see on the menu."},
        {IRON_EYE_SPEAKER, FACE_NORMAL, "I'm itchin' to punch old Eugene Krabs in the gut! He ever tell you of "
                                        "the time I punched him so hard his eye stalks tied in a knot? HA HA HA!"},
        {SPONGEBOB, FACE_CURIOUS, "Um. . . Mr. Krabs isn't here. . ."},
        {SQUIDWARD, FACE_ANNOYED, "But I'll tell him you came by to relive the glory days of. . . stomach punching."},
        {SQUIDWARD, FACE_NORMAL, "Mr. Krabs, some guy with an iron bar stuck in his eye was looking for you. . . "
                                 "get it? He had an IRON BAR in his EYE and he couldn't SEE you anywhere. . . ?"},
        {KRABS, FACE_HAPPY, "Iron Eye were here? He had one heck of a left jab, but it were no match fer me armor abs!"},
        {SQUIDWARD, FACE_ANNOYED, "And he couldn't SEE. . . Oh, why do I bother?"},
        {KRABS, FACE_CURIOUS, "But I don't want anyone to see me out of me uniform! SpongeBob, I can't find me "
                              "navy locker anywhere in me entire hoard! Ye know what that means?"},
        {SPONGEBOB, FACE_CURIOUS, "Oh Boy! I work more for free!"},
    },
    [TALK_NAVY_3604] = { // 2141-2147
        {SPONGEBOB, FACE_CURIOUS, "Patrick, I can't find Mr. Krabs' navy locker anywhere!"},
        {PATRICK, FACE_CURIOUS, "Hmmm. . . was it a grey box, about your height, that you could open and put stuff in?"},
        {SPONGEBOB, FACE_HAPPY, "Yes! Where did you see it!"},
        {PATRICK, FACE_CURIOUS, "Under the dumpster behind the Krusty Krab, with the rest of the junk "
                                "Mr. Krabs can't get himself to throw away."},
        {SPONGEBOB, FACE_CURIOUS, "There's a dumpster behind the Krusty Krab? And here I've just been piling up "
                                  "our trash in closets. . . Anyway, let's go get it!"},
        {PATRICK, FACE_NORMAL, "Oh, it's not there anymore. I took it a long time ago to use as a table by my bed. "
                               "But then a guy saw me carrying it home and offered to buy it off me."},
        {SPONGEBOB, FACE_CURIOUS, "Patrick, you have to go find it! I'd go with you but I have to go reserve "
                                  "the Convention Hall. . ."},
    },
    [TALK_NAVY_3606] = { // 2150-2158
        {IRON_EYE_SPEAKER, FACE_NORMAL, "Hey, you're that squishy yellow brick I saw at the Krusty Krab! "
                                        "You find Armor Abs Krabs yet?"},
        {SPONGEBOB, FACE_CURIOUS, "Um. . . no. . . I came to reserve the hall for your reunion--"},
        {IRON_EYE_SPEAKER, FACE_NORMAL, "Already done! Me and Torpedo Belly here just took care of it!"},
        {TORPEDO_BELLY_SPEAKER, FACE_NORMAL, "Hey, did Armor Abs ever tell you how I got this torpedo in my belly?"},
        {SPONGEBOB, FACE_CURIOUS, "Erm. . . Sir. . . I don't see any torpedo in your belly. . ."},
        {TORPEDO_BELLY_SPEAKER, FACE_NORMAL, "What, you think I'd leave it there forever?"},
        {IRON_EYE_SPEAKER, FACE_NORMAL, "You left it in there for twenty years!"},
        {TORPEDO_BELLY_SPEAKER, FACE_NORMAL, "I took it out eventually! Anyway, I never went back to that sandwich "
                                             "shop again. Worst belly ache ever."},
        {PATRICK, FACE_NORMAL, "SpongeBob, I found the locker! He said it smelled so bad he sold it again. "
                               "I guess we have to go buy it back now?"},
    },
    [TALK_NAVY_3608] = { // 2161-2166
        {KRABS, FACE_HAPPY, "Ah, me old navy locker! Thanks, lads! Let me open er up. . ."},
        {SPONGEBOB, FACE_ANNOYED, "Oh man. . . that reeks! And it's got a skeleton in it! Who is that, Mr. Krabs?"},
        {KRABS, FACE_NORMAL, "Hmmm. . . that looks to be Corporal Sterling. . . Heh, forgot all about that prank. . ."},
        {KRABS, FACE_ANNOYED, "And me uniform isn't here! Where could it be?  I won't let me old chums see me "
                              "dressed like. . . like the fast food king that I am!"},
        {SPONGEBOB, FACE_NORMAL, "It's just as well, Mr. Krabs. It wouldn't have fit you now anyway. Let's go--"},
        {KRABS, FACE_ANNOYED, "No, SpongeBob, it'll fit, I promise ye. It's gotta be around here somewhere. Keep at it!"},
    },
    [TALK_NAVY_3610] = { // 2169-2178
        {KRABS, FACE_CURIOUS, "Iron Eye's back, and this time he brought Torpedo Belly! Go out there and distract 'em!"},
        {IRON_EYE_SPEAKER, FACE_NORMAL, "Hey, is that you I see back there, SpongeBrick! Where's Eugene got to now?"},
        {SPONGEBOB, FACE_CURIOUS, "Oh. . . hi. . . so. . . um. . . Say, what about that iron eye of yours? "
                                  "I bet that's an interesting story. . ."},
        {IRON_EYE_SPEAKER, FACE_NORMAL, "What iron eye?"},
        {SPONGEBOB, FACE_CURIOUS, "Oh. . . Erm. . . I mean. . ."},
        {TORPEDO_BELLY_SPEAKER, FACE_NORMAL, "HA HA HA! He's just joshing you, boy! Just know this, when you look "
                                             "through a spyglass, it's best not to be running around at the same time!"},
        {SPONGEBOB, FACE_HAPPY, "Oh. . . ha ha ha ha ha! Seriously, though, Mr. Krabs isn't here."},
        {IRON_EYE_SPEAKER, FACE_NORMAL, "All righty then! I reckon just tell him we'll SEE him at the reunion! "
                                        "Bye, SpongeBrick!"},
        {KRABS, FACE_NORMAL, "Phew, that were close! Ye gots to find me uniform, SpongeBob! "
                             "Did ye look in my stash under the dumpster?"},
        {SPONGEBOB, FACE_CURIOUS, "Patrick's right? We really have a dumpster?"},
    },
    [TALK_NAVY_3612] = { // 2181-2186
        {SPONGEBOB, FACE_CURIOUS, "Okay, so maybe now if I look under the dumpster, I might find more of Mr. Krab's "
                                  "stuff? That makes no sense, but I'm out of ideas and almost out of time!"},
        {PATRICK, FACE_CURIOUS, "You didn't tell me you were looking for Mr. Krabs' old navy uniform. "
                                "I took it out of the locker a long time ago to wear on Halloween, but then I lost it."},
        {SPONGEBOB, FACE_CURIOUS, "A Halloween costume? And you lost it?!"},
        {PATRICK, FACE_NORMAL, "It's not really LOST lost. . . It's under my rock somewhere."},
        {SPONGEBOB, FACE_ANNOYED, "You have to go find it! Right now!"},
        {PATRICK, FACE_NORMAL, "How do you expect me to find it in this mess?"},
    },
    // 2188-2189 close the objective and quest line. Quest 3613 grants silently.
    [TALK_NAVY_3614] = { // 2190
        {KRABS, FACE_HAPPY, "Ah, me old navy uniform! Now watch, SpongeBob. . . It'll slip right on "
                            "like an old dirty sock. . ."},
    },
    [TALK_NAVY_3616] = { // 2193-2199
        {KRABS, FACE_NORMAL, "Sailor's Surprise is me Special Wish, a recipe no one craves but me, "
                             "and only when I be wearing me Navy Uniform."},
        {PATRICK, FACE_CURIOUS, "What was that noise? It sounded like a jacket ripping, but a lot louder."},
        {SPONGEBOB, FACE_CURIOUS, "See, Mr. Krabs! Your jacket tore straight up the back!"},
        {KRABS, FACE_NORMAL, "I guess I did put on a couple pounds since the good ole days."},
        {SPONGEBOB, FACE_CURIOUS, "It's okay, Mr. Krabs, I'll tie it closed with some rope. . . . . .there, "
                                  "it looks okay. . . From the front at least."},
        {KRABS, FACE_NORMAL, "That'll do, SpongeBob, thank ye. I just won't turn me back on me friends!"},
        {SPONGEBOB, FACE_HAPPY, "Ha ha ha! Good one, Mr. Krabs! Now go show your old chums you're still "
                                "the king of manly toughness!"},
    },
    [TALK_NAVY_3617] = { // 2202-2207, after quest completion at 2201
        {TORPEDO_BELLY_SPEAKER, FACE_NORMAL, "Enough, Krabs! My belly can't take no more! "
                                             "You're going to open up my scar!"},
        {IRON_EYE_SPEAKER, FACE_NORMAL, "You're still a tough old shell of a man, Krabs! And you've proven again "
                                        "that you'd never turn your back on a friend!"},
        {KRABS, FACE_NORMAL, "True, me hearties, but I can say the same of ye lot. I've seen not but yer faces "
                             "the whole time we've been here!"},
        {TORPEDO_BELLY_SPEAKER, FACE_NORMAL, "Well, there's a reason for that, to be perfectly honest. . . "
                                             "We couldn't fit in our clothes from our younger days, so we can't "
                                             "turn our backs or you'll see all the stitching!"},
        {IRON_EYE_SPEAKER, FACE_NORMAL, "How about you, \"Armor Abs?\" Anything you want to tell us?"},
        {KRABS, FACE_NORMAL, "I reckon I do. . . Ye should go to the gym, like I do!"},
    },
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

const StoryLine *story_line(int scene, int index) {
    if (scene < 0 || scene >= TALK_COUNT || index < 0 ||
        (size_t)index >= sizeof scenes[0] / sizeof scenes[0][0]) return NULL;
    const StoryLine *line = &scenes[scene][index];
    return line->text ? line : NULL;
}

bool story_has_next(const FirstDay *day, int scene, int index)
{
    if (scene == TALK_BAKERY && index+1 >= talk_pages(day,scene)) return false;
    return story_line(scene,index+1) != NULL;
}

int *story_saved_line(FirstDay *day, int scene)
{
    if (day->talk_moment && day->talk_moment == talk_bit(scene)) return &day->talk_page;
    if (scene == TALK_KAREN) return &day->karen_line;
    if (scene == TALK_PEARL) return &day->pearl_line;
    return scene >= TALK_BILL && scene < TALK_BILL+NEWCOMERS ? &day->newcomer_line[scene-TALK_BILL] : NULL;
}
