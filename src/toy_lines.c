// HEX-791: Dialogs.csv character icons are references, never paths to load.
#include "toy_lines.h"

const ToySpeaker toy_speakers[TOY_ROLES] = {
    [TOY_PATCHY_EXCITED] = {"Patchy","Patchy_Excited_Origin.png"},
    [TOY_POTTY_BORED] = {"Potty","Potty_Bored_Origin.png"},
    [TOY_PATCHY_NEUTRAL] = {"Patchy","Patchy_Neutral_Origin.png"},
    [TOY_POTTY_EXCITED] = {"Potty","Potty_Excited_Origin.png"},
    [TOY_SANTA_NEUTRAL] = {"Santa","Santa_Neutral_Origin.png"},
    [TOY_BOB_CURIOUS] = {"SpongeBob","spongebob_quizzical.png"},
    [TOY_BOB_HAPPY] = {"SpongeBob","spongebob_happy.png"},
    [TOY_STAN_DIALOGUE] = {"Stan","Stan_Dialog_Origin.png"},
    [TOY_BOB_DETERMINED] = {"SpongeBob","spongebob_determined.png"},
    [TOY_FRAN_DIALOGUE] = {"Fran","Fran_Dialog_Origin.png"},
    [TOY_KRABS_STERN] = {"Mr. Krabs","mrkrabsportrait_stern.png"},
    [TOY_KRABS_MONEY] = {"Mr. Krabs","mrkrabsportrait_moneygrubbing.png"},
    [TOY_CITIZEN] = {"Citizen","Portrait_Green_Male_Average_Happy.png"},
    [TOY_ELF_ANGRY] = {"Male Elf","Portrait_ChristmasElf_Jerky.png"},
    [TOY_BOB_JERKTONIUM] = {"SpongeBob","spongebob_jerktonium.png"},
    [TOY_JUDY_MAD] = {"Judy","Portrait_Judy_Mad.png"},
    [TOY_BILL_MAD] = {"Bill","Portrait_Bill_Mad.png"},
    [TOY_BOB_MAD] = {"SpongeBob","Portrait_Spongebob_Mad.png"},
    [TOY_BOB] = {"SpongeBob","Portrait_SpongeBob.png"},
    [TOY_MECHA] = {"Mecha SpongeBob","MechaSpongeBob_Dialog_Origin.png"},
    [TOY_SANTA] = {"Santa","Santa_Origin.png"},
};

// EN_Sheet1.xml in supplied order. Only 642 (retired coins) and 684
// (source of sugar and salt) change words. Keep all other pauses verbatim.
enum { FIRST = 590 };
static const ToyLine lines[] = {
    // 2064 starts at !!QUEST_ID2064_TEXT1
    [590-FIRST] = {TOY_PATCHY_EXCITED,
        "Hey kids, arrr ye ready for the Holidays?||Gather 'round so ole Patchy can tell ye a happy "
        "story 'bout the time when Bikini Bottom had the perfect Christmas--"},
    [591-FIRST] = {TOY_POTTY_BORED,
        "SQUAWK!|Boring! Boooring!|Put us to sleep! Put us to sleep!"},
    [592-FIRST] = {TOY_PATCHY_NEUTRAL,
        "Sometimes I'd like to put ye to sleep, ye pesky, pin-feathered parrot!"},
    [593-FIRST] = {TOY_POTTY_EXCITED,
        "SQUAWK!||Give us mystery!||Give us excitement!!||Give us rampaging renegade robots!!!"},
    [594-FIRST] = {TOY_PATCHY_EXCITED,
        "HOLD ON, me fine feathered fanatical fan-bird!||It all started when Santa came to town to "
        "get help from the Spongy fella..."},
    [595-FIRST] = {TOY_SANTA_NEUTRAL,
        "I won't be able to make enough presents this year at the North Pole, SpongeBob.||I need help "
        "or Christmas will be ruined!"},
    [596-FIRST] = {TOY_BOB_CURIOUS,
        "Oh no!"},
    [597-FIRST] = {TOY_SANTA_NEUTRAL,
        "I need to set up more toy factories or there won't be enough presents for all the kids on "
        "Christmas!"},
    [598-FIRST] = {TOY_BOB_HAPPY,
        "More toy factories?||Where? Here?!||Can we have one here?!||Please please, can we, can we, "
        "PLEASE PLEASE?!"},
    [599-FIRST] = {TOY_SANTA_NEUTRAL,
        "I don't know, SpongeBob...||Hosting one of Santa's Toy Factories and an elf battalion is a "
        "big responsibility..."},
    [600-FIRST] = {TOY_BOB_HAPPY,
        "Please please please?!||I promise to feed them and take care of them!||Pretty-please?"},
    [601-FIRST] = {TOY_SANTA_NEUTRAL,
        "Okay, SpongeBob, if you promise to be a good host and take care of everything.||Build an "
        "apartment complex where the elves can live, and then we'll see."},
    [602-FIRST] = {TOY_BOB_HAPPY,
        "I will, Santa, you'll see!||You won't be sorry! You won't be sorry at all!"},
    // 2066 starts at !!QUEST_ID2066_TEXT1
    [606-FIRST] = {TOY_STAN_DIALOGUE,
        "You must be SpongeBob.||My name's Stan and I just moved into the apartments you built and "
        "I'm none too happy about it!"},
    [607-FIRST] = {TOY_BOB_CURIOUS,
        "What's wrong with it, Stan?||I decorated it and everything!"},
    [608-FIRST] = {TOY_STAN_DIALOGUE,
        "What? Oh, well, it's gawdy as all get out...||But what I mean is, I'm going to be the "
        "foreman of this new factory but I was supposed to retire this year!"},
    [609-FIRST] = {TOY_BOB_CURIOUS,
        "Santa's elves get to retire?||How long have you been an elf?"},
    [610-FIRST] = {TOY_STAN_DIALOGUE,
        "Well, let's just say it's been a while.||But don't distract me! If I have to do this one "
        "more time I'm going to do it right!"},
    [611-FIRST] = {TOY_STAN_DIALOGUE,
        "Let's clear us some space so we can build this toy factory!||I picked out the perfect spot "
        "for it, SpongeBob."},
    [612-FIRST] = {TOY_STAN_DIALOGUE,
        "But first, clear off all the obstacles.||There are weeds...SEA weeds no less...all over it!"},
    [613-FIRST] = {TOY_BOB_DETERMINED,
        "Your wish is my command, Stan!"},
    // 2068 starts at !!QUEST_ID2068_TEXT1
    [616-FIRST] = {TOY_STAN_DIALOGUE,
        "That'll do, SpongeBob.||I'll call Santa and tell him--"},
    [617-FIRST] = {TOY_FRAN_DIALOGUE,
        "Not so fast, old timer!||We need more than a place to sleep and a place to work!"},
    [618-FIRST] = {TOY_STAN_DIALOGUE,
        "Oh boy, here we go...||Elves these days, they're a soft bunch."},
    [619-FIRST] = {TOY_FRAN_DIALOGUE,
        "I'm Fran, the duly elected elf representative for Bikini Bottom."},
    [620-FIRST] = {TOY_BOB_CURIOUS,
        "..."},
    [621-FIRST] = {TOY_FRAN_DIALOGUE,
        "We elves need to blow off steam and take our meals somewhere.||Build us a Milk & Cookies "
        "Cafe and THEN we can tell Santa we're ready to work."},
    [622-FIRST] = {TOY_BOB_DETERMINED,
        "Your wish is my command, Fran!"},
    // 2070 starts at !!QUEST_ID2070_TEXT1
    [626-FIRST] = {TOY_FRAN_DIALOGUE,
        "Cafe...CHECK!||Cookies...CHECK!||Milk...CHECK!"},
    [627-FIRST] = {TOY_STAN_DIALOGUE,
        "Okay, here's where things stand, SpongeBob.||Santa has been informed of your progress and "
        "he's...not sorry he trusted you with this."},
    [628-FIRST] = {TOY_BOB_HAPPY,
        "Woohoo!"},
    [629-FIRST] = {TOY_STAN_DIALOGUE,
        "Yeah, okay, congratulations, etc.||Fran, if everyone's moved in, it's time to get to work!"},
    [630-FIRST] = {TOY_BOB_HAPPY,
        "Getting to work...that reminds me!||I can really make these elves happy and productive if I "
        "give them my favorite holiday treat: Grandma SquarePants Snickerdoodles!"},
    [631-FIRST] = {TOY_FRAN_DIALOGUE,
        "Sounds delicious, I want one already!||And you're right, you'll need to do a lot more than "
        "build that Cafe to keep us all happy and productive!"},
    [632-FIRST] = {TOY_BOB_CURIOUS,
        "Wait...||Grandma uses cinnamon in her Snickerdoodles! Where the heck can I get that?||This "
        "might be harder than I thought..."},
    // 2072 starts at !!QUEST_ID2072_TEXT1
    [636-FIRST] = {TOY_BOB_HAPPY,
        "Great, now I can get cinnamon!||Grandma SquarePants' Snickerdoodles coming right up!"},
    // 2074 starts at !!QUEST_ID2074_TEXT1
    [639-FIRST] = {TOY_BOB_HAPPY,
        "Ahhh...delicious snickerdoodles!||Almost as good as Grandma's!"},
    // 2076 starts at !!QUEST_ID2076_TEXT1
    [642-FIRST] = {TOY_BOB_HAPPY,
        "I better use a Poinsettia to deck|the halls and make Bikini|Bottom look more festive!"},
    // 2078 starts at !!QUEST_ID2078_TEXT1
    [645-FIRST] = {TOY_KRABS_STERN,
        "Hey, you're not just giving your new Snickerdoodles to those elves, are you?||We like treats "
        "too, you know."},
    // 2080 starts at !!QUEST_ID2080_TEXT1
    [648-FIRST] = {TOY_BOB_HAPPY,
        "Wow, that cheered him right up...Holiday Cheer is literally coming out his ears!||What "
        "should I do with this... Holiday Cheer?||Maybe I'll find a use later."},
    [649-FIRST] = {TOY_FRAN_DIALOGUE,
        "Hey, how about roasting us some chestnuts?||It's not home without chestnuts roasting on an "
        "open fire!"},
    [650-FIRST] = {TOY_BOB_CURIOUS,
        "I'll get right on that, Fran...||Except...||What's a chestnut?"},
    [651-FIRST] = {TOY_FRAN_DIALOGUE,
        "It's a NUT, obviously.||They grow on trees... chestnut trees... then you roast them... on an "
        "open fire...||Or do I need to spell it out for you?"},
    // 2080999 starts at !!QUEST_ID2080999_TEXT1
    [654-FIRST] = {TOY_BOB_HAPPY,
        "Mr Krabs!||The elves want chestnuts, and they've got to be roasted, on an open fire, so I "
        "was wondering..."},
    [655-FIRST] = {TOY_KRABS_STERN,
        "Do you think I want to make pincers full o' cash selling Roast Chestnuts to elves all season "
        "long?"},
    [656-FIRST] = {TOY_KRABS_MONEY,
        "Of course I do!||Fire up the stove!"},
    // 2081999 starts at !!QUEST_ID2082_TEXT1
    [659-FIRST] = {TOY_FRAN_DIALOGUE,
        "That's a good start but it'll take more than your folksy homespun recipes to keep everyone "
        "happy.||Keep giving treats and maybe the elves will give you some of their own favorite "
        "recipes."},
    // 2082 starts at !!QUEST_ID2082_TEXT2
    [661-FIRST] = {TOY_CITIZEN,
        "Hey, SpongeBob, what about us?||How about some of this famous fruitcake I've been hearing "
        "about?"},
    [662-FIRST] = {TOY_BOB_CURIOUS,
        "Well, I don't know how to make fruitcake but I know how to make Snickerdoodles!"},
    // 2084 starts at !!QUEST_ID2084_TEXT1
    [666-FIRST] = {TOY_CITIZEN,
        "So only elves get your fruitcake, huh, SpongeBob?||What about the rest of us?"},
    [667-FIRST] = {TOY_BOB_CURIOUS,
        "Sorry, but I don't have any fruitcake...I don't even know how--"},
    [668-FIRST] = {TOY_ELF_ANGRY,
        "Get out of my way, you big... yellow... sponge!||If you don't have any fruitcake today then "
        "you're no good to me!"},
    [669-FIRST] = {TOY_BOB_CURIOUS,
        "Gee, that wasn't very nice...||Holiday stress can sure turn folks into jerks "
        "sometimes...||Hmmm...I think I have just the thing to Cheer up the jerks that lurk among us!"},
    // 2086 starts at !!QUEST_ID2086_TEXT1
    [672-FIRST] = {TOY_BOB_JERKTONIUM,
        "Look at that!||Give an elf some Holiday Cheer and his jerky feelings come out as this jaggy "
        "lump..."},
    [673-FIRST] = {TOY_BOB_HAPPY,
        "...and now it's gone!||Well, now I know how to turn frowns upside-down!||Get Holiday Cheer "
        "from my neighbors and give it to all the stressed jerky elves!"},
    // 2088 starts at !!QUEST_ID2088_TEXT1
    [676-FIRST] = {TOY_BOB_CURIOUS,
        "Boy, making toys must be really stressful!||I make the elves happy with holiday cheer, but "
        "then as soon as I turn my back they become jerks again!"},
    [677-FIRST] = {TOY_BOB_DETERMINED,
        "I'm going to need to get lots more Cheer from my friends to keep the factory running "
        "smoothly for Santa.||Here's one now...he'll be full of cheer!"},
    [678-FIRST] = {TOY_JUDY_MAD,
        "Hey, Spongebob, What gives?!||How come only elves get your holiday fruitcake and your old "
        "pals don't?||It's not fair!"},
    [679-FIRST] = {TOY_BOB_CURIOUS,
        "Geez, I...um...I guess I'm really going to have to track down that fruitcake recipe.||What's "
        "your second choice?"},
    [680-FIRST] = {TOY_JUDY_MAD,
        "I could chew Peanut Brittle|and pretend it's fruitcake.||Here's my "
        "third-cousin-twice|removed's aunt-in-law's|neice's recipe...that she|cut out of a magazine."},
    [681-FIRST] = {TOY_BOB_HAPPY,
        "Oh boy, I know Mr. Krabs won't let me make this at the Krusty Krab...||It's time to go big "
        "or go home... and I'm not going home!"},
    // 2090 starts at !!QUEST_ID2090_TEXT1
    [684-FIRST] = {TOY_BOB_DETERMINED,
        "Let's see here... sugar, salt, peanuts...sounds easy.||Sugar and salt I can get right at the "
        "Milk & Cookie Cafe, but I'll have to grow peanuts at the Seed Store."},
    // 2092 starts at !!QUEST_ID2092_TEXT1
    [687-FIRST] = {TOY_BOB_HAPPY,
        "Holiday treats can't be beat!||If I keep feeding everyone Holiday Treats, I can learn all "
        "their Holiday recipes!"},
    // 2094 starts at !!QUEST_ID2094_TEXT1
    [692-FIRST] = {TOY_BILL_MAD,
        "SpongeBob, stop saying you don't know how to make fruitcake!||I SAW YOU giving some to an "
        "elf, and those little jerks won't share! Give us some too!"},
    [693-FIRST] = {TOY_BOB_MAD,
        "I'M NOT MAKING ANY FRUITCAKE!||I have to get to the bottom of this!||Fran, have you had any "
        "fruitcake?"},
    [694-FIRST] = {TOY_FRAN_DIALOGUE,
        "Of course I have, you gave me some yourself."},
    [695-FIRST] = {TOY_BILL_MAD,
        "Ha, see, you yellow-bellied two-faced liar!"},
    [696-FIRST] = {TOY_BOB_MAD,
        "I didn't!||It must have been somebody else!"},
    [697-FIRST] = {TOY_FRAN_DIALOGUE,
        "Of course it was you, all big and square and...shiny!||Do you have any more?"},
    [698-FIRST] = {TOY_BOB_CURIOUS,
        "I was shiny?!||That doesn't sound like me..."},
    [699-FIRST] = {TOY_FRAN_DIALOGUE,
        "Hey, shouldn't you be decking the halls some more?||It's beginning to look a lot like...NOT "
        "Christmas!||Elves will get homesick fast without more decorations!"},
    [700-FIRST] = {TOY_BOB_MAD,
        "But what about my impostor?"},
    [701-FIRST] = {TOY_FRAN_DIALOGUE,
        "You don't want me to send a note home to Santa Claus, do you?"},
    [702-FIRST] = {TOY_BOB,
        "No ma'am..."},
    // 2096 starts at !!QUEST_ID2096_TEXT1
    [705-FIRST] = {TOY_BOB_CURIOUS,
        "That's better!||At least I think so...who can tell when the elves are so jerky?||And all the "
        "Bottomites are mad at me too."},
    [706-FIRST] = {TOY_BOB,
        "I'll have to keep cheering up the elves to keep the factory going, but I really need to find "
        "this impostor..."},
    [707-FIRST] = {TOY_BOB_CURIOUS,
        "Wait a minute...there I am, over there, giving fruitcake to an elf!||And I'm...I mean "
        "he's...shiny!||I'm not shiny...that can't be me!"},
    [708-FIRST] = {TOY_BOB_HAPPY,
        "Hey you, over there, excuse me..."},
    // 2098 starts at !!QUEST_ID2098_TEXT1
    [711-FIRST] = {TOY_BOB_MAD,
        "Come back here, you... you... you big Phony SquarePants!"},
    [712-FIRST] = {TOY_BOB_CURIOUS,
        "Hmmm...he dropped a piece of paper...||It's a list of things TO DO...||With just one thing "
        "on it: Give Fruitcake to Elves."},
    [713-FIRST] = {TOY_BOB_CURIOUS,
        "My friends are right, that IS unfair, only giving fruitcake to the elves...||Why would I do "
        "that?"},
    [714-FIRST] = {TOY_BOB_MAD,
        "Wait a minute...||I'm NOT doing that...it's not me!||Who is that guy?!?"},
    [715-FIRST] = {TOY_STAN_DIALOGUE,
        "Hey, SpongeBob!||If you could take a break from your little existential crisis, we have "
        "important things to do!"},
    [716-FIRST] = {TOY_BOB_MAD,
        "What do you need now?||I've given you guys everything you could possibly want!"},
    [717-FIRST] = {TOY_STAN_DIALOGUE,
        "Oh really?||Well, son, the factory is almost full of finished toys...how are we going to get "
        "them up to the North Pole?"},
    [718-FIRST] = {TOY_BOB_CURIOUS,
        "Ummm...put stamps on everything and mail it all?"},
    [719-FIRST] = {TOY_STAN_DIALOGUE,
        "You're a genius, SpongeBob!||And we should just do that|every Christmas Day, too!||I'll tell "
        "Santa to sell the|sleigh and a few reindeer|will be glad to pack it in!"},
    [720-FIRST] = {TOY_BOB_CURIOUS,
        "..."},
    [721-FIRST] = {TOY_STAN_DIALOGUE,
        "Are we done making jokes now?||The North Pole will send a transport to pick up the inventory "
        "soon, but it will need a place to dock."},
    [722-FIRST] = {TOY_BOB,
        "An elf-helper's work is never done..."},
    // 2100 starts at !!QUEST_ID2100_TEXT1
    [725-FIRST] = {TOY_BOB_HAPPY,
        "Finished!||Isn't it the best underwater loading dock you ever saw?||When does Santa get here?"},
    [726-FIRST] = {TOY_STAN_DIALOGUE,
        "Ha, if Santa did the grunt work himself, he wouldn't need us!"},
    [727-FIRST] = {TOY_BOB,
        "Boy, I don't think Stan likes me very much.||It's that impostor, running around and making "
        "me look like a jerk!"},
    [728-FIRST] = {TOY_BOB_MAD,
        "Wait, there he is again!||Now just wait one minute, you big, shiny, phony!"},
    // 2102 starts at !!QUEST_ID2102_TEXT1
    [731-FIRST] = {TOY_BOB_CURIOUS,
        "He ran away again...no wonder everyone thinks he's a jerk... thinks I'M a jerk!||He dropped "
        "something else this time...||It's...fruitcake?!"},
    [732-FIRST] = {TOY_BOB_JERKTONIUM,
        "Inside the fruitcake is the jerkiness that comes out when I cheer up the elves!||That "
        "dastardly doppelganger is poisoning the elves with this...this...Jerktonium stuff!"},
    [733-FIRST] = {TOY_BOB_HAPPY,
        "Stan! Fran!||I have something important to show you!"},
    [734-FIRST] = {TOY_STAN_DIALOGUE,
        "Seriously, SpongeBob... haven't you done enough, being a jerk to everyone?||First it's 'Have "
        "some delicious fruitcake...' and then it's 'What fruitcake?' and 'Let's replace Santa with "
        "the Post Office!'"},
    [735-FIRST] = {TOY_FRAN_DIALOGUE,
        "What?||What about the Post Office??"},
    [736-FIRST] = {TOY_BOB_MAD,
        "Nevermind that!||Some jerk is pretending to be me and giving you fruitcake, but it's "
        "poisoned with this Jerktonium stuff that turns you guys into jerks!"},
    [737-FIRST] = {TOY_FRAN_DIALOGUE,
        "Oh, so WE'RE the jerks now, is that it? I thought this was Bikini Bottom, the friendliest "
        "place under the sea?||Jerk-tonium?? Come on, Stan, we don't have time for this nonsense."},
    [738-FIRST] = {TOY_STAN_DIALOGUE,
        "For once I agree with you, Fran...let's go.||And SpongeBob, the next time you see your "
        "'impostor' friend, tell him we want more of that delicious fruitcake."},
    [739-FIRST] = {TOY_BOB_DETERMINED,
        "They won't listen to me!||I need to catch that impostor and stop him myself!||But how...?"},
    [740-FIRST] = {TOY_BOB_HAPPY,
        "I know!||A Life-Sized Hug-Me-Tight Elf Doll will do it for me!"},
    [741-FIRST] = {TOY_BOB_HAPPY,
        "My shiny imposter looks for elves to give fruitcake to, and when he finds THIS elf, it'll "
        "grab on tight!||It won't hold him forever, but maybe just long enough for me to get him..."},
    // 2103 starts at !!QUEST_ID2102_TEXT12
    [744-FIRST] = {TOY_BOB_HAPPY,
        "I got him! The shiny impostor!||Er, I mean the Life-Sized Hug-Me-Tight Elf Doll got em!"},
    [745-FIRST] = {TOY_MECHA,
        "bzzZZzzTt...Happy-BZZzzzZ!|Holidays!||||BzzZZzzt Have some|fruitcake...BzzZZzztt!"},
    [746-FIRST] = {TOY_BOB_HAPPY,
        "Hey!||My impostor is a rampaging renegade robot!"},
    [747-FIRST] = {TOY_POTTY_EXCITED,
        "SQUAWK!||Rampaging renagade robots!!!"},
    [748-FIRST] = {TOY_PATCHY_EXCITED,
        "HOLD ON, ye impatient parrot! The story's not over!||The electronics of the Elf Doll "
        "short-circuited the SpongeBob Robot and knocked the Jerktonium fruitcake right out of him!"},
    [749-FIRST] = {TOY_FRAN_DIALOGUE,
        "Hey, there he is...can we have some more fruitcake?||Wait, there ARE two of you... exactly "
        "alike!"},
    [750-FIRST] = {TOY_BOB_MAD,
        "Whaaa...?||He's a robot!||I'm yellow, and he's... he's... he's all metal-y...||We look "
        "nothing alike!"},
    [751-FIRST] = {TOY_STAN_DIALOGUE,
        "Cool your jets, SpongeBob, and show some sensitivity...||Don't you know elves are colorblind?"},
    [752-FIRST] = {TOY_BOB_CURIOUS,
        "Um...no?"},
    [753-FIRST] = {TOY_STAN_DIALOGUE,
        "How else did you explain why Christmas colors are red and green?||Now let's take this "
        "naughty robot to the factory and dismantle it before--"},
    [754-FIRST] = {TOY_BOB_CURIOUS,
        "Wait, the Hug-Me-Tight Elf Doll squeezed all the Jerktonium right out of him!||He's not "
        "naughty anymore!||Can't we forgive him?"},
    [755-FIRST] = {TOY_FRAN_DIALOGUE,
        "Of course we can! But can you forgive us, SpongeBob?||For not believing you when you were "
        "doing so much to make us happy and not homesick?"},
    [756-FIRST] = {TOY_BOB_HAPPY,
        "Shucks, Fran, I don't even know HOW to hold a grudge!"},
    [757-FIRST] = {TOY_STAN_DIALOGUE,
        "Great... terrific... everybody forgives everybody... Happy Holidays and all that...||Now "
        "everybody back to work!||There's still plenty of toys to be made to save Christmas!"},
    // 2104 starts at !!QUEST_ID2102_TEXT26
    [759-FIRST] = {TOY_SANTA,
        "Ho, ho, ho, SpongeBob!||What a pleasant surprise... I really rolled the dice on this one but "
        "you did it, you actually helped save Christmas!"},
    [760-FIRST] = {TOY_BOB_HAPPY,
        "Glad I could help, Santa!||You know you can always count on me...||...to make all your "
        "holidays... happ-eee!"},
    [761-FIRST] = {TOY_SANTA_NEUTRAL,
        "Yes, well, okay, SpongeBob...||We finished expanding our factories up north so it's time to "
        "go home.||Let's round everyone up and go."},
    [762-FIRST] = {TOY_PATCHY_EXCITED,
        "And there ye have it, the time SpongeBob saved Christmas!||Stan the Elf Foreman even decided "
        "to stay on and retire in Bikini Bottom."},
    [763-FIRST] = {TOY_POTTY_EXCITED,
        "SQUAWK!||Because SpongeBob decorated everything to look like the North Pole?"},
    [764-FIRST] = {TOY_PATCHY_EXCITED,
        "Aye, well, mostly because he didn't want to pack up all his stuff again.||But there ye have "
        "it, all wrapped up nicely, I'd say."},
    [765-FIRST] = {TOY_POTTY_EXCITED,
        "SQUAWK! Wrong! Wrong!||Who built the impostor?||Who baked the fruitcake?||SQUAWK! Story "
        "holes! Story holes!"},
    [766-FIRST] = {TOY_PATCHY_EXCITED,
        "Aw, what does it matter, Potty!||SpongeBob saved Christmas and that's what counts!"},
    [767-FIRST] = {TOY_PATCHY_EXCITED,
        "Besides, only a real small-minded feller who smells like a bucket o' chum would try to "
        "sabotage one of Santa's toy factories and cause such a ruckus at Christmas time!"},
    [768-FIRST] = {TOY_PATCHY_EXCITED,
        "And who cares about a little guy like that?"},
    [769-FIRST] = {TOY_POTTY_EXCITED,
        "We do! We do!||Give us a hint! Give us a hint!"},
    [770-FIRST] = {TOY_PATCHY_NEUTRAL,
        "I just did, you barmy bird-brain!||Now give it a rest, story's over!||Time for everything to "
        "get back to normal!"},
    // 2105 starts at !!QUEST_ID2102_TEXT38
    [771-FIRST] = {TOY_PATCHY_NEUTRAL,
        "Hey kids! Looks like you ran out of time this Holiday...||Come back next year to hear the "
        "story of how SpongeBob saved Christmas and why there's an Elf named Stan living in Bikini "
        "Bottom now..."},
};

const ToyLine *toy_line(int row)
{
    if (row < FIRST || row-FIRST >= (int)(sizeof lines/sizeof *lines)) return NULL;
    return lines[row-FIRST].text ? &lines[row-FIRST] : NULL;
}

const ToyCaption toy_captions[TOY_EPISODES] = {
    {"Don't make Santa Sorry!","North Pole"},
    {"Happy Elves Are Productive Elves!","Large Snow Globe"},
    {"Solve the Fruitcake Mystery","Santa's Sleigh"},
};

// Quest titles, CONDITION entries or the body at 2092. Use the actual
// stations at 2070, 2088 and 2090. These labels never open another page.
const ToyInstruction *toy_instruction(int goal)
{
    static const ToyInstruction instructions[TOY_GOALS] = {
        {2064,{"Buy and place the Elf Apartments","Complete the Elf Apartments"}},
        {2066,{"Buy and place the Toy Factory","Complete the Toy Factory"}},
        {2068,{"Buy and place the Milk & Cookies Cafe","Complete the Milk & Cookies Cafe"}},
        {2070,{"Make Cinnamon at the Milk & Cookie Cafe","Collect Cinnamon"}},
        {2072,{"Make Snickerdoodles","Collect Snickerdoodles"}},
        {2074,{"Feed an Elf Snickerdoodles","Collect Reward"}},
        {2076,{"Buy and place a Poinsettia Decoration"}},
        {2078,{"Feed Mr. Krabs Snickerdoodles","Collect Reward"}},
        {2080,{"Buy and Place a Chestnut Tree","Harvest Chestnuts"}},
        {2080999,{"Make Roast Chestnuts","Feed Roast Chestnuts to an Elf"}},
        {2082,{"Serve Snickerdoodles 5 Times"}},
        {2084,{"Give Holiday Cheer to a Jerky Elf"}},
        {2086,{"Give Holiday Cheer to 5 Jerky Elves"}},
        {2088,{"Grow Peanuts at the Seed Store","Collect two batches of Peanuts"}},
        {2090,{"Make Peanut Brittle at the Milk & Cookie Cafe","Serve Peanut Brittle"}},
        {2092,{"Collect all the Recipes before the Holidays are over!"}},
        {2092111,{"Grow a Cranberry Bush"}},
        {2094,{"Buy and place a Tinsel Wrapped Pole","Buy and place a Holiday Candle","Buy and place a Plastic Xmas Tree"}},
        {2096,{"Find and tap the Shiny SpongeBob Impostor's shoulder"}},
        {2098,{"Buy and place the Loading Dock","Complete the Loading Dock"}},
        {2100,{"Find and tap the Shiny SpongeBob Impostor's shoulder"}},
        {2102,{"Buy and place the Life-Sized Hug-Me-Tight Elf Doll","Tap the Shiny SpongeBob Impostor's shoulder again"}},
    };
    for (int i = 0; i < TOY_GOALS; ++i)
        if (instructions[i].goal == goal) return &instructions[i];
    return NULL;
}
