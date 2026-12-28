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
    [TALK_MARS_3700] = { // 2208-2213
        {SPONGEBOB, FACE_NORMAL, "We were only at Grandma's for a couple days, Patrick, but look what's happened "
                                 "to Bikini Bottom! It's all SPOOKY!"},
        {PATRICK, FACE_CURIOUS, "Turn on the TV -- let's see if there's anything on the news. . ."},
        {MARTIAN_TV_SPEAKER, FACE_NORMAL, "--and it's called, Operation: Invasion of the Bottomite Snatchers! "
                                          "By replacing everyone with exact copies, no one will know they've been "
                                          "invaded by Mars until it's too late!"},
        {SPONGEBOB, FACE_CURIOUS, "We've intercepted an alien broadcast!"},
        {PATRICK, FACE_CURIOUS, "Switch it off, switch it off! What do we do, what do we do?!"},
        {SPONGEBOB, FACE_CURIOUS, "We have to warn everybody, we have to warn everybody!"},
    },
    [TALK_MARS_3702] = { // 2216-2223
        {SPONGEBOB, FACE_CURIOUS, "Martian Monsters are invading Bikini Bottom!"},
        {SQUIDWARD, FACE_ANNOYED, "Did you take their order?"},
        {KRABS, FACE_HAPPY, "Do they have money?"},
        {PATRICK, FACE_CURIOUS, "This is serious! Though, hmmm. . . I wonder what Martian Monsters eat?"},
        {SPONGEBOB, FACE_CURIOUS, "Probably US! Or maybe just our brains!"},
        {SQUIDWARD, FACE_ANNOYED, "YOUR brains? I suppose even Martians would like junk food. . . . . .in small amounts. . ."},
        {KRABS, FACE_ANNOYED, "All right, enough messin' about! There be no Martian Invasion! "
                              "This be a ploy to get out of doing work!"},
        {SPONGEBOB, FACE_CURIOUS, "They don't believe us, Patrick! Maybe there's more news on the TV!"},
    },
    [TALK_MARS_3704] = { // 2226-2233
        {SPONGEBOB, FACE_CURIOUS, "There wasn't anything more about the Invasion on TV, just some talent show! "
                                  "One skit was even about Martians, but it was just a kid running around in a mask."},
        {PATRICK, FACE_CURIOUS, "Maybe the Martians took over the TV station!"},
        {SPONGEBOB, FACE_CURIOUS, "Yeah. . . and at the Krusty Krab, it's not that they didn't believe us. . . "
                                  "They've been replaced by Martian Duplicates!"},
        {PATRICK, FACE_CURIOUS, "Operation: Invasion of the Bottomite Snatchers!"},
        {PEARL, FACE_ANNOYED, "SpongeBob, where are those coffins you're supposed to get? We need two!"},
        {SPONGEBOB, FACE_CURIOUS, "Coffins? Gulp. For two?"},
        {PATRICK, FACE_CURIOUS, "Pssst. . . SpongeBob. . . She must be one of those \"you know whats\". . . "
                                "and she thinks we are, too! Better play along so she doesn't suspect. . ."},
        {SPONGEBOB, FACE_HAPPY, "Oh. . . right. . . Yes, Pearl. . . Two coffins. . . coming right up! "
                                "I mean, um, I'll go buy some."},
    },
    [TALK_MARS_3706] = { // 2236-2240, before the quest line starts at 2241
        {SPONGEBOB, FACE_CURIOUS, "I have a plan about how to stop this Martian Invasion!"},
        {PATRICK, FACE_NORMAL, "You mean ask Sandy how to do it?"},
        {SPONGEBOB, FACE_ANNOYED, "No, we'll fly Sandy's rocket to Mars and convince the Martians to go away!"},
        {PATRICK, FACE_NORMAL, "Sounds easy! I mean, sounds hard! How will you convince them to stop the invasion?"},
        {SPONGEBOB, FACE_ANNOYED, "Let's get there first, then we can worry about what to say. "
                                  "I saw Sandy at the Barg'N-Mart -- let's go!"},
    },
    [TALK_MARS_3708] = { // 2244-2251
        {SANDY, FACE_HAPPY, "Martian Monster invaders? Replacing everyone with exact duplicates? "
                            "Fly to Mars and stop them? That's amazing!"},
        {SPONGEBOB, FACE_HAPPY, "You believe us!"},
        {SANDY, FACE_HAPPY, "Of course not! There's no such thing as Martians! "
                            "But usually your crazy ideas aren't so entertaining!"},
        {PATRICK, FACE_CURIOUS, "Pssst. . . SpongeBob. . . She's one of those \"you know whats\". . ."},
        {SANDY, FACE_NORMAL, "I can hear you, Patrick."},
        {SPONGEBOB, FACE_NORMAL, "Nevermind, Sandy. . . We're. . . just kidding. "
                                 "It was just a show the high school kids put on TV. We'll see you later."},
        {PEARL, FACE_ANNOYED, "SpongeBob, we need that big pot now, like a witch's cauldron. Where's your list!"},
        {SPONGEBOB, FACE_CURIOUS, "One Witch's Cauldron. . . to boil folks in, I guess. . . ? "
                                  "Right away, your Leadership!"},
    },
    [TALK_MARS_3710] = { // 2254-2262
        {SANDY, FACE_NORMAL, "Hey guys. . . This invasion thing. . . there's nothing I can say to convince you "
                             "it's a load of poppycock, is there?"},
        {PATRICK, FACE_NORMAL, "Correct!"},
        {SANDY, FACE_NORMAL, "Sigh. . . Okay, well. . . I was just testing you, I reckon. "
                             "You can't be too careful -- I didn't know if you were Martian duplicates, right?"},
        {SPONGEBOB, FACE_HAPPY, "Right! And we're pretty sure we're not! Where's your rocket, Sandy?"},
        {SANDY, FACE_NORMAL, "You don't remember? You broke it on the moon? Chasing aliens that don't exist?"},
        {SPONGEBOB, FACE_HAPPY, "Sounds familiar. . . but. . . Nope! Don't remember that!"},
        {SANDY, FACE_NORMAL, "Okay, well, seeing as it was broke and all, I sold it for scrap."},
        {SPONGEBOB, FACE_HAPPY, "We'll go get it back! Who'd you sell it to?"},
        {SANDY, FACE_NORMAL, "The Junkers, Iron Eye and Torpedo Belly. I think I saw them at the Krusty Krab a bit ago."},
    },
    [TALK_MARS_3712] = { // 2265-2274
        {TORPEDO_BELLY_SPEAKER, FACE_NORMAL, "You want our rocket? HA HA HA! That bucket o' bolts'll never fly again!"},
        {SPONGEBOB, FACE_ANNOYED, "How much you want for it?"},
        {IRON_EYE_SPEAKER, FACE_NORMAL, "It's a work of art now! High class wrought iron post-modern sculpture!"},
        {SPONGEBOB, FACE_ANNOYED, "HOW. . . MUCH. . . ? Name your price."},
        {TORPEDO_BELLY_SPEAKER, FACE_NORMAL, "HA HA HA, you're a funny ol' sponge! Let me discuss it with my partner. . ."},
        {IRON_EYE_SPEAKER, FACE_NORMAL, "(Whisper. . . whisper. . .)"},
        {TORPEDO_BELLY_SPEAKER, FACE_NORMAL, "HA HA HA!"},
        {TORPEDO_BELLY_SPEAKER, FACE_NORMAL, "All right, SpongeBob. 'Cause yer a friend, and so darned yellow. . . "
                                             ". . .we'll make ya a deal."},
        {TORPEDO_BELLY_SPEAKER, FACE_NORMAL, "We heard ol' Plankton's back, bless his tiny cold heart. "
                                             "We want to see what he's servin' up now, HA, HA! Nice and fresh, "
                                             "not old stuff, but made right now."},
        {IRON_EYE_SPEAKER, FACE_NORMAL, "Then we'll CONSIDER selling you that junked rock-- "
                                        "I mean, our PRICELESS post-modern sculpture!"},
    },
    [TALK_MARS_3714] = { // 2277-2281
        {PLANKTON, FACE_NORMAL, "Boys, before you go. . . why the sudden interest in my. . . high class cuisine? "
                                "Did my wife put you up to this?"},
        {SPONGEBOB, FACE_CURIOUS, "No, no. . . it's for. . . It's for a friend."},
        {KAREN_SPEAKER, FACE_NORMAL, "If you had any friends, Plankton, you'd know things like this happen sometimes."},
        {PEARL, FACE_ANNOYED, "SpongeBob, there you are! Where's that Wagon Wheel you were supposed to get! "
                              "Do I have to do everything myself?!"},
        {SPONGEBOB, FACE_CURIOUS, "No, no, I'll get it, I'll get it! Don't report me to. . . your overlords. . . or. . . "
                                  "whoever. . ."},
    },
    [TALK_MARS_3716] = { // 2284-2288
        {PATRICK, FACE_NORMAL, "Quick, let's show the Chum food to the Junkers before they change their minds."},
        {SPONGEBOB, FACE_CURIOUS, "Yeah, but. . . What do the Martians need with a caudron and this spooky old wagon wheel?"},
        {PATRICK, FACE_NORMAL, "Maybe to make some diabolical torture device?"},
        {SPONGEBOB, FACE_CURIOUS, "Yikes! I know we need to play along so we don't get caught, but. . . . . ."
                                  "it sorta feels like WE are the Martian invaders!"},
        {PATRICK, FACE_NORMAL, "It's a strange bottom of the sea we live in, SpongeBob. . . . . .no doubt about it."},
    },
    [TALK_MARS_3718] = { // 2291-2298
        {SPONGEBOB, FACE_HAPPY, "Here's the food from the Chum Bucket!"},
        {TORPEDO_BELLY_SPEAKER, FACE_NORMAL, "HA HA HA! That looks even worse than I expected!"},
        {IRON_EYE_SPEAKER, FACE_NORMAL, "And it smells like a dead pile of decomposing. . . dead things."},
        {TORPEDO_BELLY_SPEAKER, FACE_NORMAL, "But ya gotta admit, it's pretty darn greasy, HA HA!"},
        {IRON_EYE_SPEAKER, FACE_NORMAL, "(Whisper. . . whisper. . .)"},
        {TORPEDO_BELLY_SPEAKER, FACE_NORMAL, "Yep, these Chum Shakes will do the trick! "
                                             "Make us ten of these and Sandy's Rocket is all yours again, HA HA HA!"},
        {SPONGEBOB, FACE_ANNOYED, "You want TEN Chum Shakes? Just thinking about it makes me want to--"},
        {PATRICK, FACE_NORMAL, "THROW A PARTY! Let's go, SpongeBob! Time's running out -- "
                               "we might be the last real Bottomites here!"},
    },
    [TALK_MARS_3720] = { // 2301-2305
        {PLANKTON, FACE_HAPPY, "You sure you boys don't want burgers and fries to go with these shakes! "
                               "Not that I'm complaining or anything, it's just that. . ."},
        {KAREN_SPEAKER, FACE_NORMAL, "It's just that you ARE complaining, Sheldon."},
        {SPONGEBOB, FACE_ANNOYED, "No, no, this is what they asked for! Please don't give us any free samples!"},
        {PLANKTON, FACE_ANNOYED, "Free samples! Don't try to use reverse psychology on me, SpongeBob! "
                                 "I'm one step ahead of you!"},
        {KAREN_SPEAKER, FACE_NORMAL, "And walking backwards. . ."},
    },
    [TALK_MARS_3722] = { // 2308-2313, before quest line completion at 2314
        {SPONGEBOB, FACE_ANNOYED, "Here you go. . . (glurp) TEN Chum Shakes."},
        {TORPEDO_BELLY_SPEAKER, FACE_NORMAL, "Perfect! This greasy chum will do the trick, HA HA!"},
        {PLANKTON, FACE_HAPPY, "And there's plenty more where that came from! Come back to eat at the Chum Bucket anytime!"},
        {TORPEDO_BELLY_SPEAKER, FACE_NORMAL, "HA HA HA! We're not going to EAT this slime -- "
                                             "it's to grease the bulldozer engine! We won't need more for another year or so!"},
        {PLANKTON, FACE_CURIOUS, "Aw, nuts! And now I owe Karen five bucks, too!"},
        {IRON_EYE_SPEAKER, FACE_NORMAL, "A deal's a deal, SpongeBob, that hunk of junk rocket is all yours. "
                                        "As soon as you put it in Bikini Bottom somewhere, you can, um. . . "
                                        "well. . . do whatever you do with junk rockets."},
    },
    [TALK_MARS_3722_ROCKET] = { // 2315-2320, still 3722 (TEXT8-13)
        {SANDY, FACE_NORMAL, "Okay, I'm a gonna. . . er. . . fix. . . the rocket so's it can fly. . . . . .yeah. . . "
                             "Are you guys ready for yer. . . misson?"},
        {PATRICK, FACE_NORMAL, "SpongeBob, how are you going to convince the Martians to stop the invasion?"},
        {SPONGEBOB, FACE_HAPPY, "How about I pretend I'm the Martian SpongeBob Duplicate! "
                                "Then I'll tell them the mission's a failure and they have to call it off!"},
        {PATRICK, FACE_NORMAL, "What if they think you're the real SpongeBob!"},
        {SPONGEBOB, FACE_ANNOYED, "You're right, Patrick! You'll need to disguise yourself as a Martian, like we saw on TV! "
                                  "Then they'll believe!"},
        {SPONGEBOB, FACE_ANNOYED, "Maybe there's a costume in the store that looks close enough, and we can fix it up!"},
    },
    [TALK_MARS_3724] = { // 2323-2326
        {SPONGEBOB, FACE_CURIOUS, "Huh, isn't it odd that the store had a costume EXACTLY like the Martian on TV?"},
        {PATRICK, FACE_NORMAL, "And they said a kid bought it to put on a show, but then afterwards he returned it. . . "
                               "So we're DOUBLE LUCKY!"},
        {PEARL, FACE_ANNOYED, "SpongeBob, there you are! Looks like we need another coffin."},
        {SPONGEBOB, FACE_CURIOUS, "A third coffin. . . ? Okay, you can count on me. . ."},
    },
    [TALK_MARS_3726] = { // 2329-2334, only TEXT1-6 have dialogue rows
        {SANDY, FACE_NORMAL, "The rocket's fixed, guys, but when you get to, uh, Mars, it'll look just like Bikini Bottom. "
                             "I bet they made a duplicate town up there to. . . train the duplicates."},
        {SANDY, FACE_NORMAL, "And the Martians are probably taking the real Bottomites up there when they get "
                             "replaced down here. Anyway, it'll look the same up there as it does down here."},
        {SPONGEBOB, FACE_CURIOUS, "But then how will I know who's in charge!"},
        {SANDY, FACE_NORMAL, "Well ya know I'm real, right? So if ya see me up there, that has to be my Martian duplicate, "
                             "right? And I bet she's in charge of all space missions, of course."},
        {SPONGEBOB, FACE_HAPPY, "Boy, I'm sure glad you're on our side, Sandy! You're probably smarter than everyone "
                                "here combined!"},
        {SANDY, FACE_NORMAL, "Yeah, probably. Now git on the rocket boys, scoot!"},
    },
    // 2336 (3727) only marks the end of the outward trip.
    [TALK_MARS_3728] = { // 2337-2344
        {PATRICK, FACE_NORMAL, "That didn't take long! I guess Mars is closer than I thought. "
                               "And Sandy's right, it looks the same on Mars as back home!"},
        {SPONGEBOB, FACE_CURIOUS, "Yeah. . . But shouldn't the trip have been more. . . exciting? "
                                  "It was like someone was just outside shaking the rocket and humming!"},
        {SANDY, FACE_ANNOYED, "You there! Martian SpongeBob! Martian Monster! Give me your report!"},
        {SPONGEBOB, FACE_ANNOYED, "Um, yes, sir. . . I mean Ma'am -- Martian Ma'am! "
                                  "Martian Duplicate SpongeBob reporting from Bikini Bottom! The. . . invasion. . . "
                                  "it isn't. . . um. . . it isn't going so good!"},
        {SANDY, FACE_ANNOYED, "Understood -- I'll cancel Operation: Invasion of the Bottomite Snatchers, immediately! "
                              "Take this rocket back to the real Bikini Bottom so they don't get suspicious!"},
        {SPONGEBOB, FACE_ANNOYED, "Yes, Martian Ma'am!"},
        {SANDY, FACE_ANNOYED, "Everything will be back to normal when you get there. You'll be stranded, "
                              "but your sacrifice will be remembered! You, Martian Monster, go with him. . . "
                              "to keep him company!"},
        {PATRICK, FACE_NORMAL, "Yes, Martian Sandy Ma'am! Wow, SpongeBob -- uh, I mean Martian SpongeBob. . . "
                               "That was easy!"},
    },
    [TALK_MARS_3729] = { // 2347-2359, home after the second trip completes at 2346
        {PATRICK, FACE_NORMAL, "Home again!"},
        {SPONGEBOB, FACE_CURIOUS, "That time the rocket shook even less and I didn't hear any humming. . . "
                                  "It's almost like the rocket was getting tired!"},
        {PATRICK, FACE_NORMAL, "But look, everything's still spooky! Maybe everything's not back to normal yet!"},
        {PEARL, FACE_NORMAL, "Hey guys, thanks for helping with the party!"},
        {SPONGEBOB, FACE_CURIOUS, "What party?"},
        {PEARL, FACE_NORMAL, "Duh, the Halloween party you've been helping me decorate for! "
                             "Thanks again -- it was totally coral!"},
        {PATRICK, FACE_NORMAL, "Oh yeah, I remember now. . . I signed up to do decorations, then I changed my mind "
                               "and put your name instead, SpongeBob."},
        {PEARL, FACE_NORMAL, "Nice Martian costume, Patrick! We used it to put on that play for TV, "
                             "but then we took it back to the store afterwards because it smelled terrible!"},
        {PATRICK, FACE_NORMAL, "Geez. . . when it comes to noses, some folks can be so picky. . ."},
        {SANDY, FACE_HAPPY, "Hey SpongeBob, Patrick, you're back!"},
        {SPONGEBOB, FACE_ANNOYED, "Sandy. . . tell us the truth. . . did we actually really go anywhere?"},
        {SANDY, FACE_HAPPY, "Well. . . you're a hero in your own mind, that's all that matters. Right, Patrick?"},
        {PATRICK, FACE_NORMAL, "Hey! How'd you know it was me?!"},
    },
    [TALK_MARS_3730] = { // 2360-2362, unfinished event only
        {SPONGEBOB, FACE_HAPPY, "Bikini Bottom isn't spooky anymore! Looks like everything's back to normal!"},
        {PATRICK, FACE_NORMAL, "Yeah, maybe it was just some Halloween thing. . . But I feel like we missed out "
                               "on something big. . ."},
        {SPONGEBOB, FACE_HAPPY, "We probably did. . . There's always next year!"},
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
