#include "dialogue.h"
#include "core/games.h"
#include "core/prizes.h"
#include "ui/season.h"

#include <stdio.h>
#include <string.h>

// Dialogue sequence numbers, Dialogs.csv IDs and English Sheet1 text.
// Leave space for the longest event exchange in a single conversation.
static const StoryLine scenes[TALK_COUNT][STORY_PAGES] = {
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
    // The winter event, by goal. Dialogs.csv 1394-1551, without the lines about treats, a shop
    // and store decorations this game doesn't have. Patrick speaks for Judy, who may not live here.
    [TALK_WINTER] = { // 2800
        {SPONGEBOB, FACE_HAPPY, "Patrick, it's that time of year again!"},
        {PATRICK, FACE_NORMAL, "Time to wash my socks?"},
        {SPONGEBOB, FACE_NORMAL, "No, that's in January. It's still only December."},
        {PATRICK, FACE_CURIOUS, "ONLY December? How can you say that, SpongeBob?! It's not ONLY December... "
                                "It's CHRISTMAS TIME!"},
        {SPONGEBOB, FACE_HAPPY, "I know! That's what I'm saying! It's only a few weeks away!"},
        {PATRICK, FACE_CURIOUS, "What do we do? What do we do? What do we do?"},
        {SPONGEBOB, FACE_HAPPY, "Redecorate."},
    },
    [TALK_WINTER+1] = { // 2802, 2804
        {SPONGEBOB, FACE_CURIOUS, "I thought I had tons of stuff for the holidays... Where did it all go?"},
        {PATRICK, FACE_NORMAL, "All I see is a Santa Suit and some Christmas Tree decorations."},
        {SPONGEBOB, FACE_HAPPY, "Oooh, this Santa Suit is sweet! I bet if I put it on, "
                                "I'd look just like the jolly man himself!"},
        {PATRICK, FACE_NORMAL, "I want to dress up like the holidays, too, SpongeBob!"},
        {SPONGEBOB, FACE_HAPPY, "Great! What are you going to do?"},
        {PATRICK, FACE_HAPPY, "I'll use the rest of this stuff from your attic... ...and... "
                              "...it will be a surprise! To both of us!"},
    },
    [TALK_WINTER+2] = { // 2806
        {PATRICK, FACE_HAPPY, "BEST... ...CHRISTMAS... ...OUTFIT... ...EVER!"},
        {SPONGEBOB, FACE_CURIOUS, "I dunno, Patrick... It still looks like a pile of tree decorations to me..."},
        {PATRICK, FACE_NORMAL, "To the untrained eye, maybe, ScroogeBob SourPants! Just wait till I put it on!"},
        {SPONGEBOB, FACE_HAPPY, "Why wait? Let's dress up and spread some holiday cheer!"},
    },
    [TALK_WINTER+3] = { // 2808, 2810
        {SPONGEBOB, FACE_CURIOUS, "Judy told me to go away. She said she was still full from Thanksgiving."},
        {PATRICK, FACE_CURIOUS, "And Bill said he's still eating his Halloween candy."},
        {SPONGEBOB, FACE_CURIOUS, "Patrick, maybe WE'RE the problem. We can't get anyone into the Holiday Spirit "
                                  "because WE don't have enough ourselves."},
        {PATRICK, FACE_CURIOUS, "It's true. Everything is our fault. Always is."},
        {SPONGEBOB, FACE_NORMAL, "I know what can turn my frown upside down! Holiday treats!"},
        {SPONGEBOB, FACE_HAPPY, "First step, get ready... Second step, get set... Third step, GO! "
                                "Holiday Spirit, here I come!"},
    },
    [TALK_WINTER+4] = { // 2816
        {SPONGEBOB, FACE_HAPPY, "All right, Patrick! Powered by holiday treats, I feel the holiday spirit "
                                "and I'm ready to share it!"},
        {PATRICK, FACE_HAPPY, "Me too! I can feel the holiday spirit swelling in my belly!"},
        {SPONGEBOB, FACE_CURIOUS, "You make it sound like gas..."},
        {PATRICK, FACE_HAPPY, "It is! Fuel for Fun and Festivities! Let's go spread it around!"},
        {SPONGEBOB, FACE_NORMAL, "Just the holiday spirit part, okay? Not the gas."},
        {PATRICK, FACE_NORMAL, "But it's the season of giving! Well, okay, as long as you don't think "
                               "I'm being selfish..."},
    },
    [TALK_WINTER+5] = { // 2818
        {SPONGEBOB, FACE_HAPPY, "Nobody's telling me to go away anymore! It's a Christmas miracle!"},
        {PATRICK, FACE_HAPPY, "Dave told me to play Christmas songs on the piano! What's a piano?"},
        {SPONGEBOB, FACE_HAPPY, "Nevermind that! Time for phase two of our plan."},
        {PATRICK, FACE_HAPPY, "I didn't know we HAD a plan! What's Phase Two? Is it a secret plan?! "
                              "Don't tell me...I don't want to spoil it!"},
        {SPONGEBOB, FACE_HAPPY, "It's not a secret. It's time to decorate!"},
        {PATRICK, FACE_NORMAL, "I think I have a couple things in my basement from last year..."},
    },
    [TALK_WINTER+6] = { // 2820
        {SPONGEBOB, FACE_HAPPY, "Holy Holidays, Patrick! You have TONS of cool decorations in your basement! "
                                "Let's get decorating!"},
        {PATRICK, FACE_ANNOYED, "Hold on there, SpongeBob... These are MY decorations! "
                                "I'm not just going to give them away!"},
        {SPONGEBOB, FACE_CURIOUS, "But you said it yourself, this is the season of giving!"},
        {PATRICK, FACE_ANNOYED, "I only want to give up my decorations if I know Bikini Bottom will appreciate it."},
        {SPONGEBOB, FACE_CURIOUS, "How can everyone prove they have enough holiday spirit "
                                  "without using your decorations?"},
        {PATRICK, FACE_ANNOYED, "If that were MY problem... Well...that's NOT my problem."},
        {SPONGEBOB, FACE_NORMAL, "That makes it MY problem..."},
    },
    [TALK_WINTER+7] = { // 2822
        {SPONGEBOB, FACE_HAPPY, "Eureka! I've done it! I've solved our problem!"},
        {PATRICK, FACE_NORMAL, "I don't have a problem."},
        {SPONGEBOB, FACE_HAPPY, "Fine, the rest of us, our problem... I've invented a way for us to show our "
                                "holiday spirit and prove we'll appreciate all your decorations!"},
    },
    [TALK_WINTER+8] = { // 2826, and Stan's texts
        {SPONGEBOB, FACE_HAPPY, "I've invented a device that shoots bottles to the surface! We can write messages of "
                                "good will and holiday spirit and launch them for Santa to read!"},
        {STAN_SPEAKER, FACE_NORMAL, "You must be SpongeBob. My name's Stan and I was supposed to retire this year! "
                                    "If I have to do this one more time I'm going to do it right!"},
        {SPONGEBOB, FACE_CURIOUS, "Santa's elves get to retire? How long have you been an elf?"},
        {STAN_SPEAKER, FACE_NORMAL, "Well, let's just say it's been a while. But don't distract me!"},
        {SPONGEBOB, FACE_HAPPY, "Watch, I'll show you!"},
    },
    [TALK_WINTER+9] = { // 2827, 2829
        {PATRICK, FACE_HAPPY, "Wow, that's really cool, SpongeBob! Can you launch me up there, too?"},
        {SPONGEBOB, FACE_NORMAL, "Only if you can fit inside a bottle... Spoiler alert...you can't. So don't try."},
        {SPONGEBOB, FACE_HAPPY, "If everyone makes enough Holiday Spirit Bottles, would that convince you enough "
                                "to share your holiday decorations?"},
        {PATRICK, FACE_NORMAL, "Hmmm... Maybe..."},
        {SPONGEBOB, FACE_HAPPY, "Hey everyone! You can launch Holiday Spirit Bottles directly, "
                                "or you can do other stuff to make Holiday Wish Bottles!"},
        {SPONGEBOB, FACE_HAPPY, "The more Bottles we make, the more holiday decorations we can pry "
                                "out of Patrick's selfish little hands!"},
        {PATRICK, FACE_NORMAL, "I can hear you. And while I'm technically shellfish in the broadest sense, "
                               "I prefer \"echinoderm\"."},
        {SPONGEBOB, FACE_NORMAL, "Your genius is showing, Patrick!"},
        {PATRICK, FACE_NORMAL, "My Genius? Where?"},
    },
    [TALK_WINTER+10] = { // 2830
        {PATRICK, FACE_NORMAL, "Not bad... Everyone seems to be pulling together and making Holiday Spirit... "
                               "Long way to go, though..."},
        {SPONGEBOB, FACE_HAPPY, "I have faith in all of us Bottomites! We'll get 'er done...I hope! That's my dream!"},
        {SQUIDWARD, FACE_ANNOYED, "Not me, SpongeBob! What about MY hopes and dreams?!"},
        {SQUIDWARD, FACE_ANNOYED, "Like how I HOPE you'll stop all this holiday yammering! "
                                  "How I DREAM of the day this insufferable holiday cheer is over!"},
        {SPONGEBOB, FACE_HAPPY, "Oh, Squidward... Sounds like someone needs more holiday spirit!"},
        {SQUIDWARD, FACE_ANNOYED, "Aaargh!"},
    },
    [TALK_WINTER+11] = { // 2832
        {SPONGEBOB, FACE_CURIOUS, "Mr. Krabs, I'm worried about Squidward."},
        {KRABS, FACE_NORMAL, "He HAS been looking a bit green around the tentacles... "
                             "But he'd better still come to work!"},
        {SPONGEBOB, FACE_CURIOUS, "No, I mean he doesn't seem to have any Holiday Spirit."},
        {KRABS, FACE_NORMAL, "It's hard to believe, but not everyone likes the holidays, SpongeBob..."},
        {SPONGEBOB, FACE_CURIOUS, "But if he doesn't show any holiday spirit, Santa won't bring him a gift. "
                                  "I'll make him one myself."},
        {SPONGEBOB, FACE_HAPPY, "I'll need to search the sand for driftwood... I need to pick up a lot to find "
                                "just the exact right piece for what I have in mind..."},
    },
    [TALK_WINTER+12] = { // 2834
        {SPONGEBOB, FACE_HAPPY, "Perfect-o! Exactly the piece of driftwood I need to make a special gift "
                                "for poor old Squidward."},
    },
    [TALK_WINTER+13] = { // 2835, 2836
        {SPONGEBOB, FACE_HAPPY, "There, all done! When the time comes, I'll give Squidward his present "
                                "and then he won't feel left out!"},
        {SQUIDWARD, FACE_ANNOYED, "I'm mad as Neptune... ...AND I CAN'T TAKE IT ANY MORE!"},
        {SPONGEBOB, FACE_HAPPY, "That's okay, Squidward! Tis the season of GIVING...not TAKING! "
                                "So give in to the spirit of Christmas!"},
        {SQUIDWARD, FACE_ANNOYED, "No, SpongeBob! THIS IS ALL A HUGE WASTE OF TIME! SpongeBob has you all fooled, "
                                  "Santa isn't coming!"},
        {PATRICK, FACE_CURIOUS, "..."},
        {DAVE, FACE_NORMAL, "Bummer, dude... Major buzz kill..."},
        {SPONGEBOB, FACE_CURIOUS, "Squidward...you... You're right... What were we thinking?"},
        {SPONGEBOB, FACE_CURIOUS, "You were right, Squidward...this is a stupid holiday. "
                                  "But I still made you a present... I'll go and get it for you..."},
        {SQUIDWARD, FACE_CURIOUS, "Uh...what? A present...from SpongeBob?"},
    },
    [TALK_WINTER+14] = { // 2838
        {SPONGEBOB, FACE_CURIOUS, "Here you go, Squidward... I carved it out of driftwood for you."},
        {SPONGEBOB, FACE_CURIOUS, "It's a clarinet. Maybe you can play sad songs to remind us how pointless it is to "
                                  "keep making Holiday Wish Bottles for Patrick's decorations."},
        {SQUIDWARD, FACE_CURIOUS, "This...this is beautiful...the greatest gift I've ever gotten! Oh, I feel like a "
                                  "big jerk! What have I done to poor SpongeBob...all he wanted was to spread a little cheer!"},
        {SQUIDWARD, FACE_ANNOYED, "It's my fault everyone stopped wanting to make Holiday Spirit Bottles "
                                  "and launch them up into the sky... How can I fix this?"},
        {SQUIDWARD, FACE_NORMAL, "I have an idea!"},
    },
    [TALK_WINTER+16] = { // 2843
        {SQUIDWARD, FACE_HAPPY, "Happy Holidays, Bikini Bottom!"},
        {SPONGEBOB, FACE_HAPPY, "Squidward, you're playing the clarinet I gave you! It fills me with Holiday Spirit!"},
        {PATRICK, FACE_HAPPY, "Me too! And everyone else as far as I can see!"},
        {SQUIDWARD, FACE_HAPPY, "Good, so now you can all go back to being insufferably cheerful again!"},
        {DAVE, FACE_NORMAL, "Yes... But... I don't know about all of you, but I really feel the spirit move me "
                            "while Squidward's playing his clarinet..."},
        {SQUIDWARD, FACE_NORMAL, "You're telling me everyone might stop making Holiday Spirit Bottles "
                                 "unless I keep playing?"},
        {SPONGEBOB, FACE_HAPPY, "Better keep it up, Squidward, just to be safe!"},
        {SQUIDWARD, FACE_NORMAL, "Sigh. No good deed goes unpunished... All right, I guess I better keep "
                                 "Spreading Holiday Spirit!"},
        {SPONGEBOB, FACE_HAPPY, "Okay, everyone, keep making Holiday Spirit Bottles and get all the Holiday Decorations!"},
        {PATRICK, FACE_NORMAL, "Yeah, everybody! Time's running out!"},
    },
    [TALK_WINTER_WON] = { // 2844
        {SPONGEBOB, FACE_HAPPY, "YAY! We did it! We unlocked the big Secret Decoration!"},
        {PATRICK, FACE_HAPPY, "I knew you could do it! Actually, I'm kind of glad you did because this thing was "
                              "creeping me out. I'm sure I've heard tiny laughter from this thing..."},
        {SPONGEBOB, FACE_CURIOUS, "It looks scary...I'm not sure I want to take it out of my suitcase..."},
        {SPONGEBOB, FACE_CURIOUS, "But what is it? It's a nutcracker...but...look who it is? "
                                  "What does this mean for Bikini Bottom?!"},
        {SQUIDWARD, FACE_NORMAL, "All I know is that I'm not going to be able to keep playing forever! "
                                 "At this rate, I'll fall down exhausted soon!"},
        {SQUIDWARD, FACE_NORMAL, "Get everything you can before I collapse and Patrick locks the rest up "
                                 "in his basement again!"},
    },
    [TALK_WINTER_END] = { // 2846, 2848
        {SQUIDWARD, FACE_NORMAL, "Phew! I'm played out!"},
        {PATRICK, FACE_NORMAL, "Okay, everyone, basement's locked, holiday's over, move along, "
                               "nothing to see here, move along..."},
        {SPONGEBOB, FACE_HAPPY, "Thanks Squidward! I hope you enjoyed making us all so cheerful!"},
        {SQUIDWARD, FACE_NORMAL, "Whatever. Get off my lawn."},
        {SPONGEBOB, FACE_HAPPY, "Wow, time flies! It's too bad holidays have to end... "
                                "But it's good, too, so we can have other cool holidays later!"},
    },
    [TALK_WINTER_SHORT] = { // 2846, 2848, while Squidward hasn't played for anyone yet
        {PATRICK, FACE_NORMAL, "Okay, everyone, basement's locked, holiday's over, move along, "
                               "nothing to see here, move along..."},
        {SPONGEBOB, FACE_HAPPY, "Wow, time flies! It's too bad holidays have to end... "
                                "But it's good, too, so we can have other cool holidays later!"},
    },
    [TALK_GAMES_STORE] = { // 2300, in regular outfits
        {SQUILLIAM, FACE_HAPPY, "Hello Bikini Bottom!"},
        {SQUIDWARD, FACE_ANNOYED, "Oh, no... Squilliam Fancyson, my old rival from high school band class..."},
        {SQUILLIAM, FACE_HAPPY, "Yes, Squidward...richer than ever and better than you in every way. "
                                "Would you kindly direct me to the nearest Full of Health store?"},
        {SQUIDWARD, FACE_ANNOYED, "There isn't one. Why else do you think I eat at the Krusty Krab?"},
        {SPONGEBOB, FACE_HAPPY, "Because it has the most fantabulous food anywhere! "
                                "Only sixteen more trips to the gym and I'll burn off today's lunch...totally worth it!"},
        {SQUILLIAM, FACE_HAPPY, "This gives me a brilliant idea! But first, we need to build a Full of Health store to start things off!"},
        {SPONGEBOB, FACE_HAPPY, "Great! Can I help?"},
        {SQUILLIAM, FACE_HAPPY, "You certainly can, SpongeBob. Let me know when you've finished."},
    },
    [TALK_GAMES_CANS] = { // 2301; 2302 only asked the player to open the panel
        {SQUILLIAM, FACE_CURIOUS, "SpongeBob! No one is eating anything from the Full of Health store!"},
        {SPONGEBOB, FACE_CURIOUS, "Well it only just opened a few seconds ago..."},
        {SQUILLIAM, FACE_HAPPY, "If Bottomites need a reason to eat quality canned goods, I'll give them one!"},
        {SQUILLIAM, FACE_HAPPY, "Every time a Bottomite wants canned goods from the Full of Health store, "
                                "and then eats some, they'll earn... Gilded Doorknobs!"},
        {SPONGEBOB, FACE_HAPPY, "Doorknobs have a guild? Like an exclusive doorknob club? I bet they have a great secret handshake!"},
        {SQUILLIAM, FACE_HAPPY, "No, SpongeBob, \"gilded\" means made out of gold...very fancy! "
                                "The more Gilded Doorknobs everyone earns, the more sports facilities I'll donate to Bikini Bottom!"},
        {SQUILLIAM, FACE_HAPPY, "And finally, if everyone earns enough Gilded Doorknobs, I'll donate a whole Coliseum... "
                                "...and then I'll host the Bikini Bottom Games!"},
        {LARRY, FACE_HAPPY, "Great plan, Squilliam! This town needs more ways to stay fit!"},
        {SQUIDWARD, FACE_ANNOYED, "Oh puh-leaze! He just wants to get us to buy more stuff from his store!"},
        {SPONGEBOB, FACE_HAPPY, "So everybody wins!"},
        {SQUILLIAM, FACE_HAPPY, "All right everyone... Make cans! Eat from cans! We CAN do it!"},
    },
    [TALK_GAMES_SITE] = { // 2303: 1–4, only for a Coliseum on the map
        {SQUILLIAM, FACE_HAPPY, "Congratulations, everyone! I know you can't wait for the Coliseum so I spared no expense "
                                "to build it as fast as possible! And look...it's finished!"},
        {SPONGEBOB, FACE_HAPPY, "It looks fantastic...and strangely familiar somehow..."},
        {SQUIDWARD, FACE_ANNOYED, "Big waste of prime real estate if you ask me! What good is a Coliseum?"},
        {SQUILLIAM, FACE_HAPPY, "It's the perfect place to hold... ...drum roll please... ...the... Bikini Bottom Games!"},
    },
    [TALK_GAMES_OPEN] = { // 2303: 5–13, June 19 only
        {SQUILLIAM, FACE_HAPPY, "Over the next five days, I'll host four competitions, a new one every day, to determine the final winner!"},
        {LARRY, FACE_HAPPY, "What kind of competitions? Tests of skill, strength, and endurance?"},
        {SQUILLIAM, FACE_HAPPY, "Of course! In honor of my vast wealth, the first event is...Jelly Juggling!"},
        {LARRY, FACE_HAPPY, "Sounds challenging!"},
        {SQUIDWARD, FACE_ANNOYED, "Sounds stupid."},
        {SQUILLIAM, FACE_HAPPY, "To compete, everybody needs to eat as much canned food from the Full of Health as possible."},
        {SQUILLIAM, FACE_HAPPY, "I'll keep track of all the Gilded Doorknobs earned by everyone everywhere, "
                                "and the four Bottomites who earn the most by tomorrow advance to the next round!"},
        {SQUIDWARD, FACE_ANNOYED, "What does eating canned food to earn Gilded Doorknobs got to do with Juggling Jelly?"},
        {SQUILLIAM, FACE_HAPPY, "My games, my rules! Let the Games begin!"},
    },
    [TALK_GAMES_WIN] = { // 2304
        {SQUILLIAM, FACE_HAPPY, "And the winner of the Bikini Bottom Games is! Congratulations, {0}!!!"},
        {SQUIDWARD, FACE_ANNOYED, "Whoop-dee-do! When are you going home? Don't you have a helicopter to catch or something?"},
        {SQUILLIAM, FACE_HAPPY, "Yes, my triple-decker yacht is doubled parked, but I leave for you a parting gift... "
                                "...a statue commemorating these Bikini Bottom Games! Goodbye, adoring fans!"},
    },
    [TALK_GAMES_END] = { // 2305, the store has left
        {SQUIDWARD, FACE_ANNOYED, "No, SpongeBob, don't say it! Torches don't have a guild or clubs or secret handshakes either..."},
        {SQUIDWARD, FACE_NORMAL, "Nothing beats Canned Bread! It's the Best Thing Since Sliced!"},
        {SPONGEBOB, FACE_ANNOYED, "Ugh... I never want to see a can of anything ever again!"},
        {KRABS, FACE_ANNOYED, "You said it, SpongeBob. Come on, let's go have a Krabby Patty...with extra grease."},
        {SPONGEBOB, FACE_HAPPY, "YUM! Let's go!"},
    },
    [TALK_GAMES_MISSED] = { // 2306
        {SQUILLIAM, FACE_HAPPY, "Bikini Bottom Games are over! Sorry you missed out, and better luck next time! Goodbye for now!"},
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

// Goals of the winter event whose words here depend on them.
enum { WINTER_CLARINET = 15, WINTER_GOALS = TALK_WINTER_WON-TALK_WINTER };

int season_scene(const FirstDay *day)
{
    if (!season_untold(day)) return -1;
    if (day->season.id == SEASON_GAMES && season_def(day)->rules == games_rules) {
        const Games *g = &day->games;
        if (g->round == GAMES_OVER) {
            if (games_winner(day) < 0) return g->announced ? -1 : TALK_GAMES_MISSED;
            if (day->season.over) return g->announced ? TALK_GAMES_END : TALK_GAMES_BOTH;
            return TALK_GAMES_WIN;
        }
        if (!day->season.placed) return TALK_GAMES_STORE;
        if (g->intro) return TALK_GAMES_CANS;
        if (day->season.goal == GAMES_WAIT && prize_count(day,COLISEUM) > prizes_stored(day,COLISEUM))
            return TALK_GAMES_SITE;
        return g->round == 1 ? TALK_GAMES_OPEN : -1;
    }
    const SeasonLook *look = &season_looks[day->season.id];
    if (look->scene) return look->scene(day,0) ? TALK_EVENT : -1;
    if (day->season.id != SEASON_WINTER) return -1;
    if (day->season.over)
        return day->season.goal > WINTER_CLARINET ? TALK_WINTER_END : TALK_WINTER_SHORT;
    int scene = TALK_WINTER+day->season.goal;
    return scene <= TALK_WINTER+WINTER_GOALS && story_line(scene,0) ? scene : -1;
}

bool season_scene_done(FirstDay *day, int scene)
{
    if (scene == season_scene(day)) {
        season_told(day);
        return true;
    }
    // At midnight the map waits for the conversation to close. Remember
    // finishing (or skipping) the ceremony so the farewell won't repeat it.
    if (day->season.id == SEASON_GAMES && day->season.closed && day->games.round == GAMES_OVER &&
        scene == (games_winner(day) < 0 ? TALK_GAMES_MISSED : TALK_GAMES_WIN)) {
        day->games.announced = day->season.told = 1;
        return true;
    }
    return false;
}

const StoryLine *story_line(int scene, int index) {
    if (scene < 0 || scene >= TALK_COUNT || index < 0 ||
        (size_t)index >= sizeof scenes[0] / sizeof scenes[0][0]) return NULL;
    if (scene == TALK_GAMES_BOTH) {
        scene = index < 3 ? TALK_GAMES_WIN : TALK_GAMES_END;
        if (scene == TALK_GAMES_END) index -= 3;
    }
    const StoryLine *line = &scenes[scene][index];
    return line->text ? line : NULL;
}

StoryLine story_spoken(const FirstDay *day, int scene, int index, char words[STORY_WORDS])
{
    const StoryLine *source = story_line(scene,index);
    if (!source) return (StoryLine){0};
    StoryLine line = *source;
    if (scene >= TALK_GAMES_STORE && scene <= TALK_GAMES_MISSED && line.who == LARRY &&
        !day_present(day,LARRY)) line.who = SPONGEBOB;
    if ((scene == TALK_GAMES_WIN || scene == TALK_GAMES_BOTH) && !index) {
        int winner = games_winner(day);
        if (winner < 0) return (StoryLine){0};
        const char *slot = strstr(line.text,"{0}");
        snprintf(words,STORY_WORDS,"%.*s%s%s",(int)(slot-line.text),line.text,resident_mention(winner),slot+3);
        line.text = words;
    }
    return line;
}

int *story_saved_line(FirstDay *day, int scene)
{
    if (scene == TALK_KAREN) return &day->karen_line;
    if (scene == TALK_PEARL) return &day->pearl_line;
    return scene >= TALK_BILL && scene < TALK_COUNT ? &day->newcomer_line[scene-TALK_BILL] : NULL;
}
