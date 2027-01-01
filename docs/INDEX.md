# Desktop town game · agent index

For agents only. The paths below start at the repository root. Move a row from
**Planned** to **Present** when the files land. Keep the Linear ID with its path.
Update references in this index, asset loading and packaging in the same change
when something moves. Linear owns workflow status; this index owns file locations.
Review examples and feedback live on the corresponding Linear tickets.

## Present

| What to find | Path | Context |
|---|---|---|
| Agent entry point | `AGENTS.md` | Maintenance rules |
| Player introduction and installation steps | `README.md`, `docs/town-scenes.jpg` · Include the strip in the Source ZIP only. | [HEX-497](https://linear.app/hexdigest/issue/HEX-497) |
| [Fish of Bikini Bottom](fish.html) | `docs/fish.html`, `docs/fish-poses.js`, `docs/fish-portraits.png`, `tools/fish_portraits.py` | HEX-578, HEX-598 · Offline gallery of 53 civilian designs, seven Story fish, three beach swimmers, extra portraits and other cast. Compare multiple IDs with a comma-separated search or [review the seven corrections](fish.html?q=24,24A,71,38,38A,40,27&pose=walk). Select a pose, open a card and use Pause or the frame slider. The gallery loads the same 14 animation sheets as the game. Rebuild the static cast portraits with Pillow and the full local import. |
| [Food of Bikini Bottom](food.html) | `docs/food.html`, `docs/food-icons.png`, `tools/food_icons.py` | HEX-160 · Offline list of the 116 dishes and drinks of the original game: shop, ingredients, time, coins, XP and who wishes for them, next to what’s playable here. Filter by shop, resident, ingredient or what’s still needed. Views have their own address, such as [Squidward’s wishes](food.html#who=Squidward). When a dish joins the menu, change the first word of its line in `dishes` to `yes`: counts, order and “Still needed” follow. `parts`, `shops` and `people` work the same way. Refusals repeat `unit_accepts_food` in `src/core/day.c`. After adding a line, rebuild the pictures with Pillow and the full local import. |
| Scope, review and decisions | [HEX-1](https://linear.app/hexdigest/issue/HEX-1) | [Project P-HEX-10](https://linear.app/hexdigest/project/spongebob-my-bikini-bottom-2a611fe033d7) |
| Playable and planned progression | [Offline dependency tree](progression.html) · `docs/progression.html` | HEX-417 · Inline JSON `#data` holds the entries and `#art` the thumbnails. `needs` requires all parents, `any` one alternative, `planned` marks proposals and `unconfirmed` an unknown gate. Use Connections, Unlock path or Whole tree. The snapshot is independent of town saves. |
| Local 32×32 placement template | `assets/templates/placement.aseprite`, `assets/templates/placement.png` | [HEX-33](https://linear.app/hexdigest/issue/HEX-33) · Alignment test for HEX-29. Hide `Marker`, use `Artwork` and align the `placement` slice pivot `(16,28)` to the cell center. Keep guides hidden on export. |
| Git checkout and runtime sources | `.gitattributes`, `.gitignore`, `CMakeLists.txt`, `docs/runtime-assets.tsv` | [HEX-492](https://linear.app/hexdigest/issue/HEX-492) · Source keys and SHA-256 for the shipped subset of the local import catalog. Paths in the table are relative to `assets/moves-in/`. |
| Desktop CI and paired downloads | [Build, verify and publish](RELEASE.md) · `docs/RELEASE.md`, `.github/workflows/{ci,release}.yml`, `packaging/{build.sh,check.sh,deps.sh,mingw.cmake,package.py,release.py,controls.txt,credits.txt}`, `CMakeLists.txt` | HEX-32, HEX-491–493, HEX-496 · `dist/` contains the installer, AppImage, Play and Source ZIPs and SHA256SUMS. Hosted checks and repository rules are managed on GitHub. |
| Public beta releases | [Beta 1 notes](releases/v0.1.0-beta.1.md) · `docs/releases/v0.1.0-beta.1.md`, `packaging/{release.py,test_release.py}` | HEX-32, HEX-496 · A `vX.Y.Z-beta.N` tag on a verified `main` commit publishes both desktop downloads as a prerelease. The notes filename matches the tag. Run `python3 packaging/test_release.py` for offline publication checks. |
| Windows wizard, upgrades and backups | `packaging/windows/{build.ps1,setup.iss,game.rc.in,game.manifest,verify.ps1,profile.c}`, `src/main.c`, `src/platform/{storage.c,mixer.c,wall_clock.h,loop.c}`, `src/render/jellies.c` | HEX-494–495, HEX-567 · A stable per-user app ID remembers the previous directory. Setup snapshots the five save files before copying program files. |
| Game icon and Windows panels | `packaging/bikini-bottom.{png,ico}`, `packaging/windows/welcome.png`, `src/render/sprites.c` | HEX-565–566 · Adapted from `assets/moves-in/shared/interface/splash_bg.png`. Icon crop `(469,309)`–`(1009,849)`, rounded rim, ten ICO sizes 16–256. The 410×785 welcome and finish panel uses the town scene with extended sky and sand. |
| Linux x86_64 AppImage | `packaging/linux/{build,verify}.sh`, `packaging/bikini-bottom.png` | HEX-498 · AppRun launches `usr/bikini-bottom` with the supplied libraries in `usr/lib/`. |
| Offline package smoke mode | `src/main.c`, `src/platform/{smoke,intro}.{c,h}`, `CMakeLists.txt`, `tests/rig_data_test.c`, `packaging/{check.sh,linux/verify.sh,windows/verify.ps1}` | HEX-310, HEX-495 · `--smoke-test` needs a fresh disposable `TOWN_SAVE_PATH`. The build generates `town-media.inc` and `town-media.txt` from `town_asset()`. Check every installed file’s size and SHA-256, decode samples and frames, then save and resume production. No display or audio device needed. |
| Save recovery and desktop progression | `src/core/{save.c,save_file.h,day_save.c,town.h}`, `src/{game.h,editor.c,editor.h}`, `src/platform/{loop.c,mixer.c}`, `src/ui/{menus.c,passport.c}`, `tests/{editor,core,save_recovery,progression,day_save}_test.c`, `CMakeLists.txt`, `packaging/controls.txt`, `docs/RELEASE.md` | HEX-10, HEX-31, HEX-310 · Story and Sandbox share the staged write and replacement routine. Exercise failed writes and replacements, interrupted saves, future versions, three independent slots, outstanding claims and the level 35 Passport. |
| Concurrent saves and deletion | `src/core/{save.c,save_file.h,day_codec.h,day_save.c,city.h,city_internal.h,city_save.c}`, `src/platform/{loop,smoke}.c`, `src/{game.h,editor.c,ui/menus.c}`, `tests/{save_race,save_recovery,city,city_stroke,editor}_test.c`, `CMakeLists.txt` | HEX-601 · Hold a nonblocking, per-path OS lock from before reading the previous save through replacement or deletion. `city_slot_update` verifies the loaded version, including during migration. `city_slot_delete` checks the version from `city_slot_inspect`. Keep the empty `.lck` file in place between writes. |

## Present · desktop game and sandbox

Install Git LFS and run `git lfs install` before cloning. In an existing
clone, run `git lfs pull` before configuring CMake. The checkout contains the
game's media, fonts and licenses, editable production art and prebuilt rigs.
The original ZIP and complete asset library are local development references.
Building and playing require neither of them.

From the project root, with CMake 3.20+, a C11 compiler, pkg-config, raylib
6.2+ (tested with 6.2.0 on Linux) and FFmpeg 6+ development libraries
(`libavcodec`, `libavformat`, `libswscale`, `libavutil`, `libswresample`):

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/bikini-bottom
```

For a debug build use a separate directory with `-DCMAKE_BUILD_TYPE=Debug`
and `-DTOWN_SANITIZERS=ON`. For a build without video dependencies or
cinematics set `-DTOWN_VIDEO=OFF`.

**Choose Your Town:** click a free card, type an optional name (24 printable
ASCII characters) and choose Create. Each new town plays the supplied
46.72-second `assets/moves-in/shared/video/1_intro.m4v`. Space, Enter, Esc
or Skip advances to the opening neighborhood. Saved cards continue directly.
Esc → Switch town saves and returns to the selector. The red X on a saved
card opens a delete confirmation. The beta notice identifies this as a
community recreation of the original *SpongeBob Moves In!* Click the
fishhook or **merckel.dev** to open `https://merckel.dev` in the
default browser.

If a save fails during play, the game retries after five seconds. On a
failed switch or quit, the town stays open. Check disk space and folder
access, then choose **Save and switch** or **Save and quit**. **Go back**
returns to the previous view with autosave enabled. **Quit without
saving → Quit and discard** abandons changes since the last successful save.
Unreadable Story slots stay locked. An unreadable Sandbox layout opens a
temporary, unsaved session and leaves the original file alone.

If another window is saving the same town, the game keeps the local edits
and can retry. If that window has saved a change or deleted the town, the
older session cannot replace it. On a failed switch, the player can discard
local edits after a second confirmation and return to the town selector.
Deleting a town requires the version shown on its card. A changed slot
refreshes the list. Each slot and Sandbox have their own lock. Sandbox
has no check for edits committed between writes.

**Film Collection:** press V in a Story town, or Esc → Movies. The seven cards
use saved milestones: Intro is always unlocked, the Pineapple unlocks
SpongeBob, the first patty on the grill unlocks Mr. Krabs, and opening their
homes unlocks Patrick, Squidward, Sandy and Plankton. Only the supplied films
play. Characters without a supplied film enter directly, with no custom trailer.
Playback stops live movement but counts toward Story production on return.
A replay returns to the gallery without
restarting a conversation or paying a reward. M toggles mute. Skip, Space,
Enter and Esc end playback. A video-disabled build still tracks unlocked cards.

**Conversations:** Next or Enter advances a line; Skip or Escape
returns to the town or the active kitchen. The town clock continues while
reading. A new town, first Pineapple, first Krabby Patty on the grill,
Dave's arrival and first lunch, the Bakery, first parcel and first
clearing each trigger a scene once. A reload uses the current milestones.
After the Chum Bucket movie, Karen and Plankton talk. Resume on the saved
line or replay the conversation from Plankton → Talk to Karen.
Bill drops in on Dave and Mr. Krabs once the Bakery is open, and Squilliam
greets Squidward once he has moved in. Each of these two plays once per
town. An interrupted one resumes on the saved line; a finished or skipped
one never returns.

**Display:** press F11 or use the Fullscreen switch under Settings on the
town selector or pause menu. The game fills the current monitor at its
desktop resolution. Toggle again to restore the window. F11 works during
films, too. Settings shows the current render size. The game starts windowed
on each launch and keeps the selected mode when switching towns.

The map fills windows from 4:3 through 32:9. Extra width reveals more of
the street; taller windows show more above and below. Panels stay centered
and movies keep their original aspect ratios. Resizing ends a pointer drag.

**Sound:** open Settings at the bottom left of the selector or on the pause
panel. The four levels control music, ambient loops, action effects and the
intro soundtrack. M toggles mute, including during the movie; when entering
a name it types normally. The `MIX1` settings file adds `.audio` to the
sandbox filename, shared across slots. Losing focus suspends playback.
The application owns the audio device from startup to shutdown; the intro
uses it exclusively while the mixer is suspended.
Directly selecting SpongeBob alternates a greeting and a brief laugh. A completed
activity plays a separate line on collection. The effects slider controls
speech; the mixer drops repeat taps and defers completion until the voice is free.
Street event sounds follow the effects slider.
Street cues play alongside player actions, once at each animation beat.
Opening the Krusty Krab plays the supplied pirate theme. A Patty or
Krabby Patty sizzles on the grill; ketchup and fries start with a short
pop. Collect a patty and ketchup to hear the different pickup cues. The
Pineapple kitchen opens with a meow. Station effects soften during speech.
A Shift-click plays one action sound, and disabled recipes stay quiet.

**Story controls:** Q or the bottom-left tracker opens the task journal.
The tracker follows actual harvests, ingredients, jobs and deliveries. Click
a garden plot for its own slot, the Seed Shop to manage all placed plots,
the Krusty Krab to cook or the bakery to bake. The journal and pantry can
locate a building; only a map click opens it. Pop round bubbles for each
finished job and home rent. I opens the pantry. Space switches production,
hunger, construction, assignment and rent timers between 1× and 20×.
Motion, music, wish expiry, market refreshes and lighting stay at normal speed.

**Story clock:** each slot resumes at its saved 1× or 20× speed. On load,
refocus or return from a movie (including a replay), count elapsed system
time once. This covers quitting, switching towns, minimizing and tabbing out.
The new-town clock starts after the intro. A missing timestamp starts a fresh
clock; a backward adjustment resets the baseline without undoing progress.

Construction opens buildings in deadline order, starts rent at opening and
queues move-in films after saving. Patrick doubles building speed only if
already on site. Crops, batches, trees, clearing, rent, fishing, running
activities, lab work, destination jobs and cooldowns advance. School and
beach trips first use up their fixed travel delay at 1×. Pickups wait for
collection. Walking, visits, hunger, wish expiry and market rotation require
live play. While focused, Pause, Help, Reset, Settings, the save error
prompt and the film gallery
stop both clocks; time away from the window still counts for production.

**Batch production:** hold either Shift key and click a recipe to fill every
free slot at that station, up to available ingredients, coins and jelly.
Shift-click a finished item on the map or in production to collect every
ready job at that station, including different recipes. A single garden
plot also reaches the entire garden with Shift. Once the first City plot is
placed, Shift-planting previews the affordable quantity, yield and total
cost. Change the quantity with − / +, then confirm. Ordinary clicks affect one slot.
Running jobs and uncollected items occupy their slots.

**Efficiency:** click Upgrade & boost in production to review and buy permanent
10%, 20% and 30% reductions from the base recipe duration. Successive tiers
cost 50, 100 and 150 earned jelly. Existing tiers are kept. Each station upgrades separately;
the Seed Shop covers all garden plots. Active batches keep their completed
fraction. The recipe book, production panels, City locations and task
tracker show time remaining at the selected speed, including boosts.
For example, a three-minute shake takes nine real seconds at 20×.
Temporary boosts cost 10 jelly for five minutes or 20 for ten. They
double production for running and new batches at that station, including
at maximum tier. At 20× town speed production runs at 40× but the boost
counts down at 1× even when idle or away. Only the part of an absence
covered by the boost gets double speed. Each production address can have
one saved boost. The Seed Shop controls the whole garden.

**Stack limits:** start at 40 for crops and fruit, 20 for prepared ingredients
(including plain Toast) and 10 for finished meals and drinks. Each additional
placed garden plot adds 10 per crop; each extra market slot adds 10 per fruit.
For each tree fruit, the pantry uses the greater of the market limit and
six times the number of that kind planted. Twelve orange trees give room
for 72 oranges, including in a town with just the original market.
Each extra kitchen slot adds 5 per prepared ingredient or meal at that
station. The minimum covers one full
run of every usable slot and the largest ingredient requirement, rounded up
to whole batches. Capacity is derived from the town, not stored separately.

| Item | Starting capacity | Fully expanded |
|---|---:|---:|
| Tomatoes, lettuce, onions, potatoes and kelp | 40 (3 plots) | 1,450 (144 plots) |
| Krabby Patty, Salad, Sea Sir Salad, Jelly Patty and Kelp Fries | 10 (2 grill slots) | 145 (7 original + 2 per additional grill) |
| Patty and ketchup | 20 | 155 |
| Bun, plain Toast and Sponge Cake Square Bake | 20 | 205 (7 original + 3 per additional Bakery) |
| Banana Banana Bread | 10 | 195 |
| Croutons | 24 (3 batches) | 320 (40 batches) |
| Jellied Toast | 10 (1 kitchen slot) | 35 (6 slots) |
| Apples, oranges, lemons and limes | 40 | 432 each with 72 matching trees; 25 market slots give 270 before the tree allowance |
| Bananas / each of six Juice Bar drinks | 40 / 10 | 270 (25 fruit slots) / 125 (25 presses) |
| Sea Salt Ice Cream and Salty Banana / Banana Ice Cream | 10 / 20 | 425 / 435 (84 freezers) |
| Flower and Cup Coral | 40 (1 pot) | 750 (72 pots) |
| Friendly Flower Bouquet and Capsize For Her | 10 (1 slot) | 425 per gift (7 slots at each of twelve addresses) |
| Kelp Shake | 10 (2 blenders) | 120 (24 blenders) |
| Chum Chunks / Patty / Burger | 21 / 20 / 10 | 21 / 25 / 15 |

Currency is separate. Older over-limit stock remains
usable and sellable. The limit applies on collection, not on starting a job.
If the whole batch cannot fit, the orange pickup with an exclamation mark
and the station's Full button offer Wait, Pantry or Discard batch. Waiting
keeps the goods at the station until collected. Discard frees only that
slot, without XP, progress or changes to existing stock. Shift-collect
skips blocked batches while collecting those that fit.

At the original limits of twelve plots and seven grill slots, each crop
holds 130, each grilled meal holds 35 and Patty and Ketchup hold 45.
The rotating market offers use the same total storage as the Pantry.

**Pantry:** I → Recipe book shows all 40 recipes on two pages (24 + 16),
with missing stock, unlock conditions, quantities and times. Select an
ingredient to follow its recipe; Back retraces links across pages. Locate
centers the actual station. Pantry and Sell use a single page through 28
visible stacks and two pages only above 28. After Dave’s first delivery,
I → Sell marks eligible goods with coins. Choose a stack, change the amount
with − / + or Max and review the return before confirming. Jelly stays in
the wallet. Desktop prices are based on one fifth of the wish coin reward,
rounded down and capped by production cost (one coin minimum).

**Day and night:** town, Jellyfish Fields, Goo Lagoon and Ticki Tacka Town
lighting follow the local system clock.
Every quarter-hour begins with ten minutes of day followed by five of night
(`:10–:15`, `:25–:30`, `:40–:45`, `:55–:00`). Dawn and dusk blend around
the boundary. The sun/moon badge counts down to the next change. Opening a
save, changing towns or resuming uses the current phase. Sky phase is not saved.
Ground finds, meals, costumes, nets and companion walks receive the street's
sky and local lighting. Giant bubbles, wish clouds, placement ghosts and
reward bubbles take on sky colors with a brighter minimum. Collected items
brighten as they fly to the HUD. The rocket's portholes light up at night;
the island jukebox uses the same cycling light as the one in town.

**Decor and lights:** once the Pineapple opens, B → Decor → Classics has
the Hall Monitor poster, Bubble Stand, Town Sign and Palm Hammock. Click the
poster in town to turn it upside down. Landmarks and Beach & fun add 13
pieces, from the Wishing Well to the jukebox. Each Story piece has its own
lot. The Glove World balloon bobs; the Dutchman’s eyes and jukebox light up.
Use **Put away** on a piece or its Decor card, then **B → Decor → Storage**
to place it again for free. Each of the 17 pieces stays owned and keeps
its facing. Esc cancels the preview and leaves the item stored. Removing
a decoration keeps its journal progress. The rocket stays in use through
the Mars trip, reward and exit; afterward it can be stored even on cooldown.
The outing panel can restore a stored rocket. Light returns still refund coins.
B → Lights offers seven kinds, up to
24 total lights per Story town. Click one to preview night colors (original,
amber, aqua, rose, violet), set Off / Dim / Bright, move or return it for its
price. In Sandbox use B → After dark, or Decor for the original streetlight;
select a lamp and click Lighting. B → Seasons has decorations for one season
after the other, eight cards to a sheet. Previous and Next turn the sheets,
the buttons between them jump to a season, and the menu opens again on the
last sheet. At night the baubles of the winter tree and garland, the
reindeer's harness and the snow globe glow, each light in a color of its own.
Window masks preserve the illustrated
frames. Each lit pane or shade casts a soft wash down to a wider pool on
the sand and paths. Adjacent bulbs share one pool. Buildings
cast soft shadows away from the sun and the two strongest local sources.
Ambient and chased jellyfish and Squidward's wooden sign take local shade.
Sandy’s completed Treedome lights the tree, lawn and furniture behind the
glass and casts light beyond the rim in all four facings.
Patrick’s street nap uses the same sky and nearby
lamps as his walk, including when he passes the last building on the street.

**Prizes (HEX-285, HEX-324):** decorations won in events and duels belong to
the town for good and can't be sold. A win goes to B → Decor → Storage, where
every kind has one card with the number left. With the Pineapple open,
players place, move and put away prizes for free: on the map, on outer City
land and on boardwalk planks. The first copy won is placed first. A town
holds 256 prizes (`PRIZE_LIMIT`). As none ever leaves the list, `prize_win`
returns false from then on. Winter saves every copy owed by event and reward
position. When space opens, each successful delivery removes one copy from
that count. Putting away a placed prize doesn't free a slot.
To add a kind, give it a footprint, name and
picture in `src/catalog.c` and a row in `src/core/prize_kinds.c`.
`catalog_flippable` or `catalog_rotatable` decides whether it can be turned.
It can't be anything the Story sells, which `tests/catalog_test.c` checks.
Tests of the list define their own `prize_kinds`, so keep that file down to
the table.

**Patrick's Holiday Decorations (HEX-285, HEX-305):** a winter event from
December 1 to January 6 by the computer's date. It starts once Patrick lives
in town. Snow falls, and the Holidays button below Home opens the event's
panel with 17 goals that tell the supplied story. At goal 8 the player puts
the free Bottle Shooter on any clear spot, and Stan comes to look after it.
Move works on it like on any building. Click the shooter to launch every
bottle it has loaded, or Stan to open the panel. From goal 9 on, Holiday
Spirit Bottles come from:

| Source | Takes | Bottles | Coins | XP |
|---|---|---:|---:|---:|
| Bottle Shooter, holds 8 | 10 min each | 1 each | 6 each | 1 each |
| Hot cocoa, holiday TV or time off at home | 45 min | 5 | 50 | 11 |
| Spread Holiday Spirit! in the streets | 60 min | 7 | 65 | 14 |
| The jobs of goals 11 and 13–16, once each | 4–24 min | 42 in all | 65–120 | 14–30 |

SpongeBob, Patrick and Squidward do these jobs, each one at a time. Squidward
spreads spirit only after goal 16. Shooter and jobs run in real time, also at
20×, because the calendar doesn't run any faster either. Goal 4 counts ten
pieces of Toast, Jellied Toast, Sponge Cake Square Bake or Banana Banana
Bread when they're picked up and pays 250 coins and 25 XP. Goal 12 counts 25
driftwood. Goals 1, 2 and 15 earn Santa for SpongeBob, Patrick's Holiday Tree
Suit and Squidward's Santa Suit, respectively. Click the new outfit banner
or choose Outfits on the resident to change clothes. The choice carries
through the streets, event panel and conversations, including after reload.
From goal 11 the story waits for Squidward's home, while bottles and gifts go on.

Ten gifts follow at 60, 120 … 600 bottles and four more at 720, 840, 960 and
1,080. Click one on the track to take it to B → Decor → Storage. With two
visits a day of half an hour, a simulated town has ten gifts on day 11 and
all fourteen on day 19. At local midnight after January 6, production stops
and no new job can start, even with a panel open. `editor_expire_season_preview`
returns a first placement to the closed Holidays panel, including before the
first click or Enter on refocus. Ordinary moves can finish. The shooter, Stan
and snow leave when the current interaction ends. Running jobs finish and wait for pickup, loaded bottles count
and gifts that were reached go to storage by themselves. What was won stays.
Uncollected jobs pay automatically when the next event starts, including
any outfit earned by the job. If a gift arrives then, its Storage notice
takes priority over the greeting and the outfit banner still appears.
A full wallet leaves the coins and XP due
until there's room. This also covers the last load and completed treat goal.
The event returns each December with a new counter and new goals. Changing
the computer's date never pays anything twice.

The town plays the holiday mix during the event. Settings → Music also
controls this mix. The usual score resumes when the event ends. Effects
controls the goal chimes, the sound of picking up bottles and SpongeBob’s
two greetings during the treat goal. Click a placed gift for its description.

**Wishes:** drag a matching meal from the left tray onto a hungry
resident or their white wish cloud. Click a resident for a brief hint; click
elsewhere to release them immediately. Holding the mouse, dragging meals and
panning leave walkers and nets moving. Clicks follow the pressed resident;
where targets overlap the nearest matching meal recipient wins, with Story
residents winning exact ties. O or the Wishes header finds the next hungry
Story resident. Use Build → Houses → Follow to find a civilian. A wrong meal, an
empty drop, Esc or focus loss costs nothing. Food counts come from the same
stock as the pantry. Rewards are committed on drop, before the flight.
Up to six full-width rows are visible. Scroll with the wheel over the tray
or use the footer arrows. Selecting a hungry resident reveals their row.

Drag meals to a matching wish in town and at Goo Lagoon, including after
Dave's first lunch. Clicking a resident or a wish never spends food (HEX-262).
After opening a second Krusty Krab or KelpShake, the player can also put
ready meals and drinks on shop counters for civilian pickup (HEX-589).

**Lunch for Two:** after Patrick and Squidward move in, **Q → Requests**
offers two current wishes from neighbors outside. Both meals must be in
stock, including two servings for two identical wishes. Plankton and the
Toasterbots aren't on the supplied guest list. Another pair cycles through
eligible combinations. An expired preview must be refreshed before acceptance.
Accepting holds the two wish timers without reserving food. Find each diner
and drag the dish onto their Q-marked cloud in either order. If stock runs
out, Find kitchen locates a ready batch, the batch due first or a kitchen
with room to start one. Q tracks both drops, then offers
one extra 10% of the combined base wish coins (rounded up) and 10 XP.
Canceling resumes the remaining timers and keeps any delivery already made.

Each ordinary offer lasts five active minutes, independent of production
speed. The cloud bar shows time left; hover, select, or wait for the last
30 seconds for a countdown. Unavailable residents inside or away suspend
their timers. Dave's required first lunch is exempt. Expiry replaces the
requested dish and forfeits the old offer without changing earned currency,
stock, deliveries or quest progress. A missed Toast lesson can return.
New towns roll a seed once and save the evolving stream. The ordinary menu
respects unlocks, diets and individual preferences. Common meals get more
weight than drinks, jelly recipes and Sea Sir Salad. Across current and
queued requests, new rolls allow one drink across all eight recipes, two jelly meals
and one Sea Sir Salad. Rare families do not repeat back-to-back. Requests
from older saves remain valid until served or refreshed.
Each meal lasts 50 active ticks. Solid food uses two bites and a chew;
all eight drinks use the supplied LiquidSlurp at straw contact (tick 5).
SpongeBob's eating clip moves the arms and mouth on the walking rig.
The food follows the mouth while the leash stays attached to his hand.
After a successful delivery, SpongeBob blows bubbles, Mr. Krabs counts
bills, Sandy does karate, Mrs. Puff inflates, Larry flexes, Plankton drums
and Patrick cartwheels. Each gets 54 active ticks after eating. Squidward
plays his three-second clarinet flourish. Other residents keep their usual
reactions. Meals can overlap; a pending home visit resumes after the last
pose. Celebrations pay no extra reward and do not replay on reload.
Expressions change independently. Outdoor waits trigger a look of impatience
after 25 seconds for Squidward, 35 for Mr. Krabs, 45 for Dave, 52 for Patrick
and 60 for SpongeBob. No penalty. A meal resets the wait. Squidward usually
looks unimpressed or skeptical. His smiles are brief, and he keeps his
clarinet flourish after a meal. While the critic inspects the Krusty Krab,
Mr. Krabs switches between peering over and squinting.

**Street life:** walkers favor streets. After one expansion or four residents,
one in three ordinary route searches looks for an open spot at least 12
tiles from the starting point. Shorter outings can begin wherever the last
walk ended. If a long walk is blocked, the resident can stroll locally. A home
visit starts when a placed home’s rent comes due: 300 s for the Pineapple
(10 coins, 1 XP) or 1,800 s for Dave (25 coins, 2 XP), from
`assets/moves-in/source/obb/assets/Spreadsheets/export/CharacterBuildings.csv`.
Mr. Krabs has no Story home and keeps roaming. Dijkstra routes residents
onto the nearest accessible street, then to the house or the closest
reachable street end for a bubble transfer. A transfer shows a puff at the
street end and the actual entry at the resident’s own door. Followers wait
briefly for a moving leader and detour around a stopped one; 30 seconds
blocked cancels the visit without consuming rent. Inside, the resident and
wish disappear for five active seconds. Pink, blue, lilac and gold jellyfish
drift over owned land using their own random stream. The city shows at
most three jellyfish at a time, including those being chased, walked on a
leash or released. Jellyfish Fields keeps its separate population.
Each visitor fades out after 50–110 active seconds. New arrivals are 95%
pink, 3% blue, 1.5% lilac and 0.5% gold. There are no guaranteed rare spawns.

**Town planning:** B opens Build. Pick a building, move the preview over
your land, click to pin (click again to change spots), then confirm with
Enter or the checkmark. Esc cancels. E or Move lets you choose any existing
building or plot on the map. In Build → Move, click the picture to move
an item or its Find button to center the view without picking it up.
Moving is free, keeps production
and rent, and lets walkers replan from their current positions. Hover a
building and press F to turn right or Shift+F to turn left. Each press turns
90°; keep going through 0°, 90°, 180°, 270° and back to 0°. Turn left and
Turn right also work in the placement preview. A gold chevron marks the
entrance side. Sandbox uses the selected item. Signs, lamps and ordinary
props still have two facings (F or Flip). Garden plots have no alternate facing.
Confirm a turn in place or pin a new location if a rectangular footprint
needs more space. Lettering, lights, picking and doorways follow the facing.

**Construction:** in Story, confirming a new home or business pays once and
reserves its footprint. The striped sign and site panel show the remaining
time at the current town speed, including Patrick's help once he arrives.
Open the site to wait, spend one jelly per 30 seconds of remaining base
work (rounded up, independent of both speed bonuses), or send
Patrick after his Rock opens. He walks to one site and builds at double speed
on arrival. Click the sign to call him back. Moving an unfinished site keeps
progress and sends him to the new location. Finishing automatically opens
the building, grants its rewards and triggers any first arrival. Old buildings,
travel signs, plots, decorations, lights and Sandbox have no construction delay.

| Building | Base time at 1× |
|---|---:|
| Pineapple / Dave's house / Bakery | 0:30 / 0:45 / 1:00 |
| Net Store, Judy's house, Barg'N-Mart | 2:00 |
| Bill's house | 2:30 |
| Harry's house | 3:00 |
| Frank's house | 4:00 |
| Patrick's Rock, Squidward's house, Juice Bar, Chum Bucket, Chuminator, Police Station, KelpShake, Ice Cream Shop, Martha's house, Tommy's house | 5:00 |
| Treedome, Reef Cinema, Gym, Boating School, Mrs. Puff's house, Fry Cook Museum, Plankton's Workshop, Jail, Squilliam's Tower | 10:00 |

**Asphalt:** once the Pineapple opens press R or click Build → Asphalt.
Left drag paints, right drag erases, middle drag pans. The Erase toggle also
works with the left button. Ctrl+Z undoes a whole stroke without undoing
production, purchases or other progress. R, Esc or Done returns to town.
Paving is free on owned, unoccupied tiles outside active clearing roots.
Routes replan after a stroke or undo. In towns with outer parcels, residents
can leave a disconnected road and cross open sand to reach their destination.
Each paved step costs one and each sand step costs three. If the entrance
is sealed, a transfer can still be made from an accessible edge or street end.
Click the XP star and a resident portrait to follow a walk. Drag the map,
use the movement keys, press Esc or click Stop to release the camera.

**Land:** L, Build → Land or clicking unowned sand opens the map in Story
from day one. Pan to an edge and choose a neighboring +. Review the price,
balance and next price. Enter confirms, Esc cancels and Home recenters.
An owned parcel offers Visit. R and C enter Road and Clear directly from
Land once unlocked. L returns to Land from either tool. The starter 18×18 contains four free 9×9
parcels. The first seven purchases cost 10, 50, 160, 240, 400, 700 and
1,200 coins. Each later purchase costs 1,000 more, up to 50,000 from
purchase 56 onward. Quest 40039 pays back the first 10 coins and grants
25 XP once. Older 16-parcel towns keep all 12 purchases. Their next one
costs 7,200. Buying early can delay Dave and the Bakery; the free
Pineapple still pays rent. Six parcels in the east are boardwalk sections
instead of sand, and the ten around them are water and never for sale (HEX-283).

The original 36×36 map and all new parcels share one view. Story sites,
homes, shops, gardens, orchards, decorations and lights can span purchased
parcel boundaries. Clear obstructing scenery on the new sand first. Rent,
jobs, boosts and construction stay with the same address during a move.
Trips use the current entrance, including visits west and north of zero.
Town finds and drifting jellyfish still originate in the original square.

**Town finds:** after Dave’s first lunch, T or the Finds chest opens a
list of free pickups and their timers. Its badge counts available items.
Notices wait for conversations and messages to finish. Zoom or drag
from either pickup to move the view without collecting it.
Locate centers a find. Click it on the sand or use Collect on its row.
New chests favor clear sand just to the left or right of a building,
with a brief glint on the clasp. If both sides are blocked, search open
sand before resorting to the last legal gaps. Loose wood favors open sand.
Each reward is rolled on arrival and remains until collected. A waiting
find occupies one tile; collect before building or paving there. A full
town retries after five seconds. Searches use active time at either speed;
editing the layout, pausing and time away do not advance them.

The desktop introduction places four pieces of loose driftwood together
after 10–20 seconds and the first treasure chest after 30 seconds. The
driftwood tutorial starts after lunch because the original seasonal
building gate in quest 2530 is unavailable. The Pantry holds resource
9004 separately from food. Click its tile to reopen Finds. Buried
driftwood still uses the paid clearing rules below.

Claiming restarts that item's regular schedule: one chest every 16–36
active hours, one bundle of 1–5 driftwood every 5–120 active minutes.
A chest pays 5, 10, 15, 20 or 25 XP and 0, 1, 2, 3 or 10 jelly. The
five jelly weights total 101 and are drawn proportionally.

**Building and clearing:** each Story town has two shared slots. Each
timed Story building, civilian house or piece of scenery uses one. Check
the counter in Build. A third start costs nothing and must be tried again
after a timer finishes. A ready star already frees its slot. The first
instant clear, cakes, immediate placements, moves, roads, kitchen queues
and resident assignments have separate rules. If an older save has more
than two paid jobs, the excess wait with their time left intact. Story
lots go first, then debris records, then homes in address order. Waiting
jobs start automatically, including while away. Their signs read **Queued**.
Wait for construction to resume before sending Patrick to a queued site.

**Clearing:** after the first expansion, click an individual piece on owned
land, review its price, time and reward, then confirm Clear. The journal's
Locate button highlights an example. The first chosen piece adapts quest
40040 and tutorial debris 4095: 5 coins, instant, +5 XP and 1–2 jelly,
plus 25 coins and 25 XP once. Other pieces show timer bubbles; pop the XP
star to collect. The save holds 16 clearing records, including unclaimed
stars. Timers run at production speed. A job reserves its
root until collection. After the first clear, C or Asphalt → Clear starts
multi-selection. Drag over scenery, review the total and confirm once. Esc
cancels. Middle drag pans. A paid batch shares the same job slots as
individual clearings. Outer roots need clearing before paving.

**Exploding cake:** at level 8 with the Bakery open and the first ordinary
clear complete, click scenery and choose Exploding cake. The free 5×5 preview
shows the price, current jelly balance and any shortfall. Back or Esc returns
to the single-piece offer. **Spend 25 jelly** buys and uses one cake, clearing
all gold-outlined pieces instantly. A changed area requires a fresh preview.
The price covers the entire area. No coins or Pantry items are spent and
there is no reward. Both parts of a clump can count. Roads, buildings,
decorations, ground finds, unowned tiles and roots with active or ready
clearing jobs stay intact. The cake lands after ten active ticks. Its
three-quarter-second boom follows the Effects slider and softens during speech.

**New neighbors:** after opening the Bakery, expanding and clearing one piece, Q or B offers both
new homes in either order. Patrick’s Rock costs 800 coins and pays 70 coins
and 6 XP every 12 production hours. Squidward’s Easter Island house costs
1,200 coins and pays 30 coins and 2 XP every hour. Each gives 10 XP, plays
one skippable move-in movie and starts a new wish. A free move or reload
does not play the movie again.

**Town progress:** click the XP star for the level, population, next goal
and current capacity. XP is cumulative; `Leveling.csv` supplies all 35
thresholds and coin/jelly awards. Each action pays for all thresholds crossed
by its XP, once. Older towns start at their saved XP. The level star previews
the next award. These base capacities come from the neighborhood and wishes:

| Milestone | Plot limit | Grill | Bakery (when built) |
|---|---:|---:|---:|
| Starter | 3 | 2 | 3 |
| Either Patrick or Squidward | 4 | 3 | 3 |
| Both residents | 5 | 4 | 4 |
| 55 wishes after both move in | 8 | 5 | 5 |
| 150 wishes after both move in | 12 | 6 | 6 |

Plots 6–12 unlock individually at 25, 40, 55, 75, 100, 125 and 150 new
deliveries. B → Build or Q offers each available plot for coins, in order:
25, 50, 75, 100, 150, 200, 250, 300, 400. Kitchen slots unlock automatically
except additional Ice Cream Shop freezers, which cost 25 jelly each.
`job_slot` maps a station and its zero-based position to a saved job.
`job_address` recovers both from a saved job. `day_lot_index` returns
the compact live town index.

**Town Passport:** XP star → Town Passport opens the first ready stamp, or
the first unfinished goal. Five tabs preview every goal from 11 through 35.
The level unlocks its stamp, not the existing resident or business. Earlier
progress counts. Click a card for its next step and a shortcut. **Stamp it!**
adds one jelly per card, five for Full house, separate from the automatic
level payout. No order is required. Stock checks leave the drink in the
Pantry, and the stamp stays after serving or selling it.

**Civilian homes:** From level 11, Build → Houses links to Full house.
At level 35, claim that stamp with 17 Story residents. The other stamps
can wait. Choose Later to return to the Passport or start a house in the
same town. Reopen the list from Build → Houses or the XP star. Previewing,
turning or cancelling costs nothing. Confirm a 2×2 site on owned sand with
an open step in front of the door. The first playtest uses 500 coins, 60
production seconds to build, and 25 coins per 30 production minutes in rent.
At 20×, that is three seconds to build and 90 seconds between payments.
Construction and rent advance while away. Walking and door visits use live time.

Each finished house has one named fish. Click the building, fish or directory
entry to find home, follow the fish, move for free or collect one waiting
payment. Click a rent bubble to collect directly. Moving keeps the household,
house style, resident and timers together. The first five addresses use five
different buildings. Sandbox's Build → Homes card cycles through the same
four-facing buildings without tenants. Older builds cannot read new styles.

In towns with extra shops, keep rent coins clear of shop numbers. When two
rims overlap, try nearby points above the same roofs. Drawing and picking
use the same neighbors, including houses just outside the view. Check this
at minimum zoom, after a fractional pan and while hovering over a coin.
`src/render/homes.c` checks three passes of neighbors within reach in both
axes. In a tightly packed block one coin can still cover another. Collect
the front coin first or collect through the home or directory.

Fresh towns use all 53 civilian looks, starting with Fred, before repeating
one. Lettered variants are separate looks. The first Morty, Scooter, Lou,
Harold, Suzy, Old Man Walker and Steve get their reference names. Repeated
looks draw from the town name list. Older households keep their names,
appearances and seeds. Their next purchase draws from the new designs.
Click Follow to reveal the requested dish in the tray. Drag it to the fish
or cloud. A delivery consumes one serving and credits one reward and one
civilian meal. Build → Houses shows the town total. Each resident has a
favorite, an inexpensive alternative and a food they never request. Scarce
orders require spare stock after Story reservations. Each scarce family has
one slot per five occupied homes, rounded up. Chum Burgers remain exclusive
to Story. Kelp Shakes join the civilian drink menu after Dave first turns
green. Civilian meals never advance named tasks.
The five-minute wish clock pauses at the door, inside and while away.
Fullness uses production speed during live play. Expiry replaces the offer
without a charge or reward. A meal held across expiry must be picked up again.

| Levels | Stamp goals in order |
|---|---|
| 11–15 | Welcome Judy, open Barg'N-Mart, unlock Jelly Patty, plant an Apple Tree, stock Apple Juice |
| 16–20 | Welcome Harry, plant a Lemon Tree, stock Lemonade, plant a Lime Tree, unlock Citrus Slurvey |
| 21–25 | Welcome Mrs. Puff, claim Judy’s Museum visit, open Ice Cream, stock Salty Banana, collect Patrick’s stash |
| 26–30 | Welcome Neptune, open the Flower Shop, place a pot, deliver a bouquet, open the Perfume Shop |
| 31–35 | Deliver perfume, collect the grill prize, welcome Larry, open the Workshop, welcome 17 residents |

Level 13 still teaches Flower. Its producer opens at 27. At 35, the XP
star shows stamp progress and the next unfinished goal or a completed
Passport. The star’s red ! can mean a daily bonus or a ready stamp.

**Daily bonus:** click the XP star → Daily bonus. The red ! marks an
available reward. Click Today or Collect bonus once per local calendar
date in each Story town. The next date opens at local midnight, even
across a daylight-saving change. At 1× and 20×, production and the
15-minute sky cycle have no effect on eligibility. A clock rollback
cannot repay a date. Unclaimed dates give no catch-up rewards.

The desktop seven-day card uses the six coin amounts from each level’s
minimum through maximum in `Leveling.csv`, with 1 jelly instead of coins
on Day 4. The desktop rule treats `-1` in Daily Bonus Jelly Days at
levels 2–35 as inheriting the first row’s Day 4. Each coin amount uses
the level at collection. Missing a
day or completing Day 7 starts the next card at Day 1. The original
daily prompt and reset rule are in `!!DIALOG_HEADING_ID2104_TEXT1` and
`!!DESCRIPTION_ID2104_TEXT1` in the supplied English sheet.

**Level jobs:** each card in Town progress adds one extra job slot once the
station is open and both the level and population requirements are met.
These bonuses stack with the table above. A town that has already qualified
gets the extra capacity on load. The game checks the same requirements after
a move-in or opening. A banner announces the new slot even if the last
requirement is a building or a resident. Only crossing an XP threshold pays
the level’s coins and jelly.

| Level | Total XP | Residents | Station | Maximum jobs |
|---|---:|---:|---|---:|
| 6 | 1,150 | 4 | Bakery | 7 |
| 7 | 1,500 | 5 | Barg'N-Mart fruit orders | 3 |
| 8 | 1,875 | 5 | Juice Bar | 3 |
| 9 | 2,325 | 6 | Chum Bucket grill, with Chuminator open | 3 |
| 10 | 2,925 | 7 | Krusty Krab | 7 |

**Jellyfishing:** after Patrick and Squidward have both moved in, buy the
2×2 Net Store for 250 coins via Q or B. Nets are permanent. Click either
SpongeBob or Patrick, then Jellyfishing, or click the shop. Choose the
leader and go solo or invite the other friend. Both can take separate solo
trips. On a two-minute production timer (6 seconds at 20×), the friends
chase one target per trip. Click a nearby timer to inspect; collect from
the bubble beside the resident. Solo fishing gives 2 XP and one jar;
fishing together gives 4 XP and three jars including a teamwork jar.
Town trips use the same color weights as ambient visitors. For a rare target
there is a separate 15% chance of catching it: +2 jars for a total of 3 or
5. Escapes still give the usual catch. Trip results are determined at start.

**Recipe discovery:** Q → Bakery follows five goals after Dave's first
delivery. Build the Bakery to make plain Toast (10 coins, 30 seconds).
Serve Mr. Krabs his current meal. His next wish is Toast; drag plain Toast
to him to learn Croutons. Bake one Toast into eight Croutons in 80 seconds.
After collecting a batch, serve SpongeBob's current meal, then his Toast
wish, to learn Sea Sir Salad. Cook 12 Lettuce and 12 Croutons at the
Krusty Krab for 900 production seconds (45 seconds at 20×). Discovery
happens on delivery, independently of journal claims. Completed goals
count even if they precede earlier claims. Collect the five rewards in
order. The pantry locates ingredients and dishes on the map.

**Grill and Bakery specials:** serve Mr. Krabs his Toast wish to learn
Croutons. The following two finished dishes also require that discovery.
Their ingredients unlock independently, and only collected stock beyond
current and queued wishes can generate a new request.

| Recipe | Source | Ingredients | Time | XP | Sell |
|---|---|---|---|---:|---:|
| Sponge Cake Square Bake | Level 8, Bakery | 25 coins | 15 min | 1 | 14 |
| Banana Banana Bread | Bakery | 1 cake base + 4 market bananas | 5 min | 13 | 23 |
| Potato ×2 | Level 9, Net Store open, Seed Shop | 18 coins | 20 min | 4 | 8 each |
| Kelp Fries | Krusty Krab | 5 potatoes + 3 kelp | 1 h | 20 | 26 |

SpongeBob, Dave, Larry, the critic and Martha can ask for bread (118 coins, 10 minutes full).
Sandy or Pearl can ask for fries (132 coins, 90 minutes full). Each gives 1 XP plus
the normal bonus. At 20×, baking bread takes 15 seconds and frying a side
takes three minutes.

**Jelly recipes:** The Pineapple has
one kitchen slot when the store opens. Combine Toast with one jar there.
Get another slot for the first Jellied Toast, one per resident above five,
and one at 55 growth wishes (up to six). Rent has its own pickup.
Collecting Jellied Toast unlocks Jelly Patty (Krabby Patty + one jar) at
the Krusty Krab. Each takes 30 production seconds. Both finished foods
join the Wishes tray. Squidward can request Salad and Jellied Toast. He
and Plankton cannot be given either patty. Rent and home cooking
have separate pickups; the Pineapple panel also offers rent.

**Destinations:** place a travel sign via B → Places (200 coins for Jellyfish
Fields or Goo Lagoon, 300 for Ticki Tacka Town). Click
the sign to leave town and use B on the other map for its own six-piece
catalog. Each holds up to 32 pieces and has its own camera. Drag to
pan, scroll to zoom, G toggles the grid, Home recenters. Click to pin and
confirm with Enter or the checkmark. Turn traps, castles, stadiums, towers and Bubble Stands
with F / Shift+F or the turn buttons. Use Flip (F) for other decorations.
Select a piece to move it or return
it for its price. Collect rewards before returning pieces; venues must
be idle and rested. Esc backs out one step. To town restores the town view.
Town and all three destinations keep producing while the Story slot is active.

**Jellyfish Fields:** after claiming a catch, place the sign and visit.
The 26×26 meadow keeps old placements at their original coordinates.
The entire meadow has at most ten jellyfish, counting active chase
targets and occupants of working traps. Click a wild jellyfish, choose a
leader and start a solo or paired chase. The selected swimmer keeps its
identity, color and motion. The hunters follow it into open space and
alternate swings. The leader scoops the bell into the mesh. Pink catches
stay in the net. Blue, lilac and gold have a 15% chance of staying for two
extra jars; an escaping swimmer rejoins its flight and the base catch is
still yours. A caught swimmer leaves a six-second gap before a new bell
drifts in. Go fishing uses the usual color weights and chooses the nearest
available swimmer of that color, falling back to pink. Clicking a swimmer
chooses its color directly instead.
Click the moving target, hunter or net to check progress. G hides wild
swimmers for editing. Reloading retains the party, target, time and result.
Clearings are replanned when loading a town and stay fixed during editing.
Place up to three 50-coin traps; each holds one jar after three production
minutes. Click its bubble to collect and rearm. Decorate with Jelly Hives,
flowers, reef arches, coral and kelp.
Trips there take three production minutes
(9 seconds at 20×), with three jars solo or seven together and the usual +2
rare bonus. The sign and trip timer both lead back to the scene. The town
keeps running. Away fishers resume in town once their timer ends.

**Goo Lagoon:** the Net Store unlocks the beach sign. Click the orange
"Welcome to Goo Lagoon" board in town to travel. Animated water runs along
the top of a continuous beach. Home frames the shore and three background
swimmers above the original 14×14 grid. Martha is one of them until she
moves to town. Place the Sand Castle
(100 coins, 3×3) to build turrets in two production minutes for 5 XP or
the Sand Stadium (200 coins, 4×4) for a three-minute sand match worth 15
coins and 5 XP. Select a venue to start, then click the ready bubble. The
other four pieces are a lifeguard tower, umbrella, hammock and Mussel Beach sign.

**Beach stroll:** after 45–105 active seconds with the sign, each eligible
route choice has a one-in-three chance to become a walk to Goo Lagoon.
Look for a portrait marked “Walking” beside the sign. The resident takes
ordinary steps to an open tile beside it, favoring streets on equally short
paths. A moved sign changes the route. If there is no path, the resident
stays in town. You can follow by panning or click the sign ahead of them.

The visitor walks behind the board, then onto the sand from the left.
Each crossing takes three active seconds: one in town and two on the
beach. After 90 active seconds on shore, the visitor walks out the same
way and emerges at the sign’s current location. There are 150–270 quiet
seconds between outings. Drag the requested meal from the left tray
onto the walker or their wish cloud. The walker pauses to eat and react,
then continues. Hunger runs on shore and pauses in transit. Due rent
queues until the resident returns. Larry's shifts and contests can run
alongside another guest's walk. A stroll has no charge or payout.

**Ticki Tacka Town:** placing the Jellyfish Fields sign unlocks this instant
one-cell sign. The editable island has Bubble Stands, Tiki Torches, Palm
Hammocks, flowers, jukeboxes and shells. The green building tiles sit on
the sand around the channel. Click the water, mat or Music Grove button,
select an available SpongeBob or
Squidward and send him on a three-second trip. Only one guest visits at a
time. Select each of 14 singers for a greeting; first meetings persist.
Visit Music Grove again to start the chorus or send him home early.
Squidward wears a floral shirt, lei and straw hat as he paddles a
40-second circuit between the banks. His chorus lasts
five real minutes at either speed. SpongeBob dances on the near bank for
three production minutes (9 seconds at 20×). Claim once for 40 coins, 10 XP
and one jelly. Collection starts the return and a two-minute production
cooldown. Both travel legs take three active seconds. A running chorus
and cooldown include time away. The sign and its timer return to the
island. *Squidward’s Tiki Land* starts on entry and loops every 96 seconds;
the recording and singer responses follow the unscaled island clock.
Multi-tile pieces must fit on one bank. A stand or hammock that spanned
two banks in an older save keeps its original slots and can be selected
and moved from its origin. Press G to edit beneath the performers.

**Larry:** the first visit to Goo Lagoon in each Story slot, including an
older town with the sign, introduces Larry directly on the beach. Click Larry or the
bottom-left beach button to see his goals. Place his 3×3 Gym from there or
from B → Build. The desktop price is 2,900 coins; the original premium
price was 290 jelly. Construction takes ten production minutes and awards
10 XP. The Gym is Larry's home and pays 240 coins and 30 XP per production
day. Click the Gym or Larry to start Pump iron. He first requests Salad.
Q → Goo Lagoon appears with the sign. Serve Larry a meal and collect any
of his three activities to claim his welcome gift once from the journal
or beach: 100 coins, 25 XP and 1 jelly.

**Beach assignments:** Larry walks to the sign for his shift. For the contest,
Larry and Sandy wait for each other there. They can use the same path
one at a time. After 30 seconds blocked, the assignment cancels without a cooldown. Once
they reach the sign, three seconds of unscaled travel precede the production
timer. The shift and contest have separate cooldowns. The Lagoon stays editable; visit town
while the pair are away and click the timer or reward by the sign to return.
Hover the contest card to see the individual shares and teamwork bonus.
Both return to town on completion. Collect the shared payout once at the beach.

**Boating School:** after the Bakery and level 5, use B → Services to place the
school (1,500 coins). Click the completed school to place Mrs. Puff's separate
home (1,550 coins). She moves in when her house opens; it pays 140 coins and
28 XP every 12 production hours. Serve her first meal and claim a driving
lesson to earn her welcome gift of 100 coins, 25 XP and 1 jelly. Click the
school, the appropriate building or a resident to start a class. A three-second
trip precedes each timer. The Fry Cook Museum (4,300 coins) opens after her
home. Select one to three available pupils. A school outing reserves the
teacher and all pupils. They stay inside the museum after arrival, including
on reload, and leave by its current door on completion. Claim the shared
reward once before choosing another class.

The Museum also hosts Judy’s independent visit and is King Neptune’s home.
After collecting a Krabby Patty and opening the Museum (either order), choose
**Welcome Neptune** there for one resident and 10 XP. A previously built
Museum uses the same invitation. Neptune starts with a Krabby Patty wish;
his other table 12 meals are Toast, Jellied Toast, Jelly Patty, Apple Juice
and Salty Banana. Museum rent pays 80 coins and 12 XP every three hours.
Judy can visit before the invitation. She shares her work slot with Sniff
fresh buns but keeps separate rewards and cooldowns. Collect at Judy’s
return bubble or the Museum after she steps out.

Open **Grill contest** from the Museum, the Krusty Krab or either chef.
Both walk to the Krusty Krab; the clock starts with the second arrival.
The contest uses no kitchen slots. Click the restaurant timer to watch
the chefs. SpongeBob is free when the timer ends. The single prize waits
at the restaurant until three patties fit. Each new activity has its own
two-minute cooldown after collection.

The Story school includes its attached 6×6 driving course. Click the building
or the track to open lessons. The course moves and flips with the school.
Older 3×3 schools use a compact course until all 36 cells are free and owned.
Sandbox retains its 3×3 landmark. SpongeBob and Mrs. Puff sit in the practice
boat, which drives a ten-second lap in active time. An occasional wrong turn
leads up the apron to the school door. The school shakes, Mrs. Puff inflates
and SpongeBob backs out and rejoins the track. The gag never changes the
lesson payout, remaining production time, stock or wish rolls.

**Gary the Snail:** the Pineapple’s open door lets him wander out, glide
around and return. He has no resident slot, rent, meals or population bonus.
Click him to hear the supplied meow and see a heart. His wander never
prompts the player or blocks a leash walk. On a new walk, a bubble
brings Gary over if needed. SpongeBob waits for the
landing, then Gary follows his last step and slides clear of his heels.

**Resident activities:** click a resident to open their action popup. The
menu and its buttons stay fixed in screen space until dismissed. Walkers
continue moving and activity pickups and timers make room for the menu. Pick
an activity, check its time and payout and click Start. Multiple residents
can work at once. Timers appear by the resident or destination; when done,
click the separate pickup beside their wish to collect once. Progress and
unclaimed results survive a town switch. Collecting starts a two-minute
cooldown on that task (six seconds at 20×). Solo karate is independent of
sparring. Each location has two solo fishing timers and one shared team
timer. Both partners see the same team cooldown. 20× speeds up work timers;
walks, individual movements and musical phrases stay at normal speed.

Indoor assignments give the player time to restock before residents
return for their next meal. Street performers can still eat during a job.
The shorter desktop timers keep the same rewards. For example, Weekly
allowance earns 70 coins per resident-hour before the
cooldown. For comparison, two Salads earn 26 coins, cost 5 coins in crops
and keep each recipient full for just over five minutes. Serving meals
regularly can earn more when ingredients and kitchen slots are available.

| Resident | Action | Production time | Claim |
|---|---|---|---|
| Mr. Krabs | Count money at the Krusty Krab (after Pineapple placement) | 5 min | 5 XP, 11 coins |
| Pearl + Mr. Krabs | Weekly allowance at the Krusty Krab | 1 hour | 140 coins and 30 XP together |
| SpongeBob | Jellyfish Dance at home (after opening the Net Store) | 2 min | 15 XP, 1 jelly |
| SpongeBob | Walk Gary (after Pineapple; follows at snail pace and waits at turns) | 5 min | 5 XP, 25 coins |
| SpongeBob | Walk a jellyfish (after Net Store; releases it without a catch) | 5 min | 5 XP, 25 coins |
| SpongeBob + Patrick | Mermaid Man movie night at the Reef Cinema | 45 min | 27 XP, 120 coins, 1 jelly together |
| SpongeBob + Patrick | Pretend trip to Mars in Sandy's rocket | 30 min | 25 XP, 100 coins, 1 jelly together |
| Dave | Sightseeing with a camera | 3 min | 5 XP |
| Dave | Popcorn outing at the Reef Cinema | 45 min | 11 XP, 50 coins |
| The critic | Brainstorm puns at the Reef Cinema | 1 hour | 14 XP, 65 coins and a review |
| The critic | Inspect the Krusty Krab (ten seconds of notes outside, then the time inside) | 30 min | 10 XP, 40 coins and a verdict |
| Man Ray | Visit cronies at the Jail | 1 hour | 18 XP, 70 coins |
| Plankton | Drum up business outside the Chum Bucket | 1 hour | 14 XP, 65 coins |
| Plankton | Mini robot experiment with Karen | 15 min | 8 XP, 20 coins, 1 part |
| Red T119C / Green T119A / Blue T119B | Breakdance / Short-Circuit / Malfunction | 1 hour each | 14 XP, 65 coins each |
| Larry | Pump iron at the Gym | 1 hour | 14 XP, 65 coins |
| Larry | Lifeguard shift at Goo Lagoon | 45 min | 11 XP, 50 coins |
| Larry + Sandy | Weightlifting contest | 45 min | 29 XP, 125 coins, 1 jelly together |
| Mrs. Puff | Chat with lamp at home | 5 min | 5 XP, 11 coins |
| Mrs. Puff + SpongeBob | Driving lesson at school | 15 min | 10 XP, 40 coins |
| Mrs. Puff + Squidward | Compare notes at home | 30 min | 14 XP, 65 coins |
| Mrs. Puff + 1–3 pupils | Museum field trip | 15 min | 10 XP + 5 XP per pupil, 40 coins |
| Patrick | Lift my rock | 2 min | 5 XP |
| Patrick | Secret ice cream (after the Ice Cream Shop opens) | 30 min | 1 Sea Salt Ice Cream, 40 coins, 10 XP |
| Squidward | Clarinet parade | 5 min | 5 XP, 11 coins |
| Squidward | Look for Old Tuxedo at home (once per town) | 1 hour | 14 XP, 65 coins and his tuxedo |
| Sandy | Karate practice | 5 min | 5 XP, 11 coins |
| Sandy + SpongeBob | Spar by the Treedome | 5 min | 12 XP, 22 coins together |
| Judy | Sniff fresh buns | 5 min | 5 XP, 11 coins |
| Judy | Admire the exhibits at the Fry Cook Museum | 90 min | 26 XP, 85 coins |
| King Neptune + SpongeBob | Grill contest at the Krusty Krab | 1 hour | 33 XP, 3 Krabby Patties including the team bonus |
| Harry | Practice scowling | 5 min | 5 XP, 11 coins |
| Frank | Organize receipts at home | 5 min | 5 XP, 11 coins |
| Martha | Watch soap operas at home | 5 min | 5 XP, 11 coins |
| Tommy | Polish monocle at home | 5 min | 5 XP, 11 coins |
| Bill | Krabby Patty lunch at the Krusty Krab | 5 min | 5 XP, 11 coins |
| Squilliam | Groom unibrow | 5 min | 5 XP, 11 coins |

Outdoor jobs unlock when that resident moves in. Patrick walks to his actual
rock before beginning his reps. The other five performers roam the streets.
Squilliam strolls with his mirror and stops to look into it after every
eight seconds of walking.
Their meals still work, rent walks wait and no one can fish and work at the
same time. Squidward plays, takes a breath, then repeats, quieter at a distance.
The indoor timers begin at the door. Grill, home kitchen and rent keep working.

**Karate:** after Sandy moves in, click Sandy → Karate practice → Solo or
With SpongeBob. SpongeBob → Karate with Sandy opens the duo preview. Sandy
wears her green padded mitts; SpongeBob has red mitts and a solid red,
block-shaped headguard fitted to the moving body plane for the match. Both
partners must be available. They travel to open ground near the Treedome;
the timer begins once they face each other. One timer and one result on
Sandy cover both partners. Her recorded completion does not count as a
Pineapple dance. The workout lasts 15 seconds at 20×, plus travel time.

**Police Station:** level 4 (475 XP) and an open Bakery unlock the supplied
3×3 building in B → Services. Price: 600 coins. The desktop build takes
five production minutes instead of the original six hours. Opening grants
10 XP and welcomes two residents without a movie. Both count toward the
population gates for homes and production capacity. Find either officer at
the station. Sage initially asks for Salad and Coral for a Krabby Patty.
Their regular requests use unit 3003's table 3: Krabby Patty, Toast and
Apple Juice. Each has a separate rent visit and bubble: 25 coins and 2 XP
every six production hours, splitting the original payout between them.

Start **Work Hard...ly** from either officer or the station. Both can work
indoors at once. Each five-minute shift pays 11 coins and 5 XP and has a
separate two-minute cooldown on collection. Serve both officers and claim
either shift to collect **First shift** at the station once (100 coins,
25 XP, 1 jelly). On a nearby pass, the pair exchange two seconds of grins
with their eyes on Patrick, walking or napping. They must separate and
wait at least 24 active seconds to trigger again. The reaction is cosmetic.

**Random street events:** after opening the Pineapple, Story picks one
eligible event every 40–60 active seconds in town, at either speed. Each
choice excludes the previous event type. If none can run, the game tries
again in 2–5 seconds. The clock, previous pick and individual cooldowns
are local to the current session. Building and destination views pause
the countdown. There are eight possibilities:

- Two passing neighbors wave, nod and exchange a pair of chirps. A solo
  walker can do a little two-step to a banjo riff with floating notes.
- Dave, Judy, Harry, Frank, Martha, Tommy or Bill stumbles and yelps at
  impact. Up to two free neighbors stop to check on them. The stumble has
  no speech balloons.
- Mr. Krabs cries “Money, money, money!” and sprints to scoop up a loose coin. The coin is part of the
  animation and does not change the player's balance.
- Plankton sneaks up to the Krusty Krab and Mr. Krabs shouts as he gives chase.
- Man Ray tries to hand a dropped coin back to a passing neighbor on a
  paved street. The four-second scene has a 120–210 second cooldown. A
  selection, delivery or new job ends the encounter. The player's wallet
  and both wishes stay unchanged by the gag.
- Patrick snores on a street or SpongeBob blows an enormous bubble that
  whooshes and pops. A nearby idle neighbor can ride inside the bubble,
  then land back on the same stretch of street. The rider's wish stays
  available in midair; a meal can start during the ride. A passenger adds
  no second pickup. Selecting the rider keeps them airborne. Due rent
  waits until landing. The bubble
  waits 90–150 seconds before becoming eligible and has a random
  4–7 minute cooldown after each appearance. Each of these two moments earns 1 XP
  and a 10% chance of 1 jelly. One pickup per actor can wait.

**Offscreen play:** street events, invitations, routes and rewards use
world positions, including while panning. A sound that starts offscreen
stays silent when the camera returns. The bubble's visible lift can adapt
to the height of the HUD.

**Street reactions:**
The Pineapple's vibration, lights and notes follow the 125 BPM recording;
the mix changes with camera distance and zoom. Squidward grumbles for
four seconds about nearby town fishing or the party (in pajamas), then
cools down for 30 seconds. Two ordinary disturbances bring out his sign.
If Patrick is within reach during a fishing complaint and Squidward has
a clear route home, Patrick can accidentally net him. Squidward shakes
free, walks up to his own door and puts up the sign for 24 active seconds.
He replans around traffic, waits up to five seconds for a passage and
stays inside for two seconds after reaching the entrance.
This detour has no rent payout. Fishing continues on the production clock,
including when a catch becomes ready during the gag. These
responses, the officers’ knowing looks and ordinary walking detours are
independent of the random event clock.

**Journal and growth:** Q → Local life / Jellyfish / New neighbors includes
nine three-step chains. Claim each step in order for 25/50/100 coins and
10/15/25 XP, plus 1 jelly on the third step. B → Places → Homes adds Sandy after two expansions and the Net Store,
Judy after level 4 and five residents, Harry after level 5 and six. All
three require the store, grant 10 XP, and leave the delivery milestones
for plots 6–12 intact. Their homes cost 1,500/250/600 coins. The Treedome
pays 100 coins and 18 XP per six production hours; the other two homes
each pay 40 coins and 3 XP every three hours.

**Frank, Martha and Tommy:** three more households under B → Places → Homes.
Each waits for a level and for the house before it to open. A locked card
names both. Opening a house welcomes its resident for 10 XP.

| Resident | Opens at | House | Rent | Wishes, first one first |
|---|---|---|---|---|
| Frank | Level 8, Harry's house | 800 coins, 4 min, 2×2 | 50 coins, 4 XP every 6 h | Krabby Patty, Limeade, Salty Banana, Toast |
| Martha | Level 9, Frank's house | 1,000 coins, 5 min, 2×1 | 60 coins, 5 XP every 8 h | Krabby Patty, Jelly Patty, Orange Nut, Salty Banana, Banana Banana Bread, Toast |
| Tommy | Level 11, Martha's house | 1,200 coins, 5 min, 2×2 | 70 coins, 6 XP every 12 h | Toast, Sea Sir Salad, Jellied Toast, Jelly Patty |

All three join street encounters, beach strolls and museum field trips. They
have no quests or stamps of their own. Frank also asks for bouquets.

**Bill and Squilliam:** two more homes under B → Places → Homes. Neither
needs a level, and nothing else in town waits for them. Older towns that
already meet the condition can build right away.

| Resident | Opens at | House | Rent | Wishes, first one first |
|---|---|---|---|---|
| Bill | The Bakery | 150 coins, 2½ min, 2×2 | 30 coins, 2 XP every hour | Krabby Patty, Salad, Toast |
| Squilliam | All three rewards of Squidward's Peace at last | 2,500 coins, 10 min, 2×2 | 80 coins, 12 XP every 3 h | Toast, Sea Sir Salad, Jellied Toast, Jelly Patty |

Opening Bill's house pays 25 XP, the tower 10 XP. Bill walks to the Krusty
Krab for his lunch and comes out with his reward. Both join street
encounters, beach strolls and museum field trips. They have no quests or
stamps of their own.

**Pearl:** level 5 and an open Bakery unlock the Anchor House at
**B → Places → Homes**. The desktop price is 720 coins and construction takes
five production minutes. Opening pays 10 XP and welcomes Pearl. Next or
Enter advances her four-line conversation with Mr. Krabs; Skip or Esc
ends it. An interrupted welcome resumes on the saved line.
Pearl starts with a Krabby Patty wish. If it expires, serve the dish
shown in her new cloud. Her other requests follow wish table 13.
Select Pearl → Anchor House to locate it.
Her hourly visit pays 60 coins and 8 XP on collection. Moving or turning
the house preserves rent and the completed introduction. Mr. Krabs
stays at the restaurant.

**Weekly allowance:** after Pearl's introduction, click her or Mr. Krabs
and choose Weekly allowance, or open the Krusty Krab → Allowance. Read
their exchange with Next line or Enter, then start talks. Both must be free.
The second coin rolls back into the till during Mr. Krabs’s counteroffer
and returns to Pearl on the final line. Read again replays the exchange
without changing the wallet or restarting a job.
The timer starts when the second arrives at the restaurant. Cooking and
other residents' activities continue. Click the timer to check on them.
At 20×, one production hour takes three minutes. Both leave at the end.
Collect once from Pearl’s bubble at the restaurant or from the panel for
140 coins and 30 XP, including a team bonus of 10 coins and 2 XP. The
two-minute cooldown is independent of Count money. A blocked trip cancels
for both with no payout or cooldown.

**Man Ray:** at level 18 with the Bakery open, use B → Services → Jail.
Place the 4×4 site for 12,000 coins. It takes ten production minutes to
open. Man Ray moves in for 10 XP and asks for a Krabby Patty. Later
wishes include Toast and stocked Lemonade. His rent pays 120 coins and
10 XP every 24 production hours. Click Man Ray → Find Jail to locate
the building, or use the Jail's Find Man Ray button to locate him outside.

Open the Jail for **Visiting hours**. Serve one meal and claim a Visit
cronies reward in either order. The two checkmarks use the saved delivery
and job counts. The visit takes one production hour after he enters
(3 minutes at 20×), with a two-minute cooldown on collection.
Man Ray speaks when the Jail opens. Direct clicks cycle through three
short reactions. He comments after finishing his food or drink. At the start
of Visit cronies, listen for the latch when he enters, followed by his line.
Collecting the reward triggers a separate response. These use the Effects
slider. Muting or switching towns clears waiting lines.

**Reef Cinema:** level 5 and a Bakery unlock the 1,600-coin theater in
B → Places. Click the theater → Dave's outing or Dave → Popcorn outing.
The screening starts when he enters (2:15 at 20×). His reward and
two-minute cooldown are independent of sightseeing. The two jobs share
Dave's time.

**The critic:** Gene Scallops in the supplied game, `GENE` in the code.
Click an open Reef Cinema → Welcome the critic, including
in older towns. He moves in once for 10 XP. Drag Toast to his first
wish. His table 5 also includes Sea Sir Salad, Orange Nut, Lemonade and
Banana Banana Bread. Select The critic → Reef Cinema to locate his home. Collect
60 coins and 5 XP every eight production hours at the theater. The town
holds 25 Story residents. The Full house stamp still requires 17.

Click the critic or the cinema → Brainstorm puns → Start writing. Once inside,
he works for an hour (3 minutes at 20×). Claim at his bubble or through
the panel. His latest review stays on the cinema stage. The two-minute
cooldown starts on collection. He, Dave and the movie-night pair can
use the same door and work independently.

Click the critic → Inspect the Krusty Krab → Start inspection. The camera
follows him to a spot beside the restaurant, where he looks it up and down
and takes notes for ten seconds at any speed. Then he goes inside for 30
minutes (90 seconds at 20×), comes back out and writes the last line. Only
then can his verdict be claimed, at his bubble or through the panel. Mr.
Krabs is nervous for as long as the critic is there. He does one of his two
jobs at a time, each with its own count and two-minute cooldown. If the
restaurant moves, he goes to the new address. With several Krusty Krabs he
inspects the original. A blocked walk cancels after 30 seconds with no
cooldown. While the game is closed, the walk to the restaurant waits and
everything after it goes on. Without a free spot beside the restaurant he
goes straight in.

**Movie or Mars:** once Patrick moves in, click either friend → Movie or
Mars. The cinema's Movie night for two button and the rocket's Trip to Mars
button open the same choice. Place the 100-coin rocket using B → Decor →
Landmarks or directly from the outing panel. Start movie night or Blast off!
reserves both friends. Follow the portraits to the venue; the first arrival
waits inside. Moving the venue changes the route and the exit. A blocked
walk cancels after 30 seconds with no cooldown. Both may eat on the way.

The marquee lights or rocket exhaust start with the second arrival.
Smoke rolls continuously from the fins until the trip ends. The rocket
is silent at launch and while panning or zooming. At 20×
the show takes 2:15 and the imaginary flight takes 1:30. The clock
continues offline once both are inside. They return together and leave a
single pickup at the venue. Claim it there or in the panel. Each total
includes a teamwork bonus of 20 coins, 5 XP and 1 jelly. Collect before
choosing another outing. Only the one just claimed rests for two production
minutes. Dave can use the cinema at the same time.

**Chum Bucket:** collect a Krabby Patty at the grill and open the Net Store
to unlock the 500-coin restaurant under B → Places. On first opening
Plankton arrives in his original skippable short. He roams and asks for
plain Toast, switching to Salad if missed. Like Mr. Krabs, he works from a business without home rent.
Click Plankton → Drum up business for a march around the entrance. The
timer starts on arrival. The 56-frame mallet pattern and drum sound run
in real time even at 20× (three minutes for the job).

Click the Chum Bucket or choose B → Services to place the Chuminator
(500 coins). The mill and the Bucket start with two independent slots
each, with separate upgrades and boosts. Grind 60 coins into three Chum
Chunks in 30 minutes at the mill. At the Bucket, grill one chunk into a Chum
Patty in 1 hour, then combine one patty and one bun into a Chum Burger in
2 hours. Pantry sales pay 4, 6 and 10 coins respectively. Keep a burger
in stock for Plankton’s next eligible wish. Drag it from the Wishes tray
for 50 coins and 1 XP plus the ordinary bonus. The Toasterbots can request it
after they move in. New requests account for burgers already spoken for.

**Flowers and perfume:** **B → Gifts** shows the shops and the next pot.
Level 13 (6,150 XP) teaches Flower, including in older towns. This is a
recipe, not an item. Level 27 (189,975 XP) and an open Pineapple allow
the 2×3 Flower Shop for 7,000 coins. Open it to place up to six 1×1 pots
for free. At 15 occupied civilian homes and 100 civilian meals the limit
rises to 12 pots. It reaches 18 at 25/200, 24 at 35/300, 30 at 45/400,
36 at 55/500, 42 at 65/600, 48 at 75/700, 54 at 85/800, 60 at 95/900,
66 at 105/1000 and 72 at 115/1100.
Each pot after the first six costs 400 coins. Each new pot grants 5 XP. Click a
pot to plant there or use **Manage pots** at any gift shop to see them all.
Once a paid pot is placed, Shift-click a recipe to review quantity and
cost. Shift-click a ripe plant to collect all that fit. Full stacks wait.
Each growing job stays with its pot when moved. Shop and pot upgrades
and boosts are independent.

Level 30 (329,075 XP), a placed pot and Judy or Mrs. Puff unlock the 2×2
Perfume Shop for 10,000 coins. Both shops open in five production minutes
for 10 XP, start with one slot and offer six more at 25 jelly each.

| Product | Station | Cost | Time | XP | Sell |
|---|---|---|---|---:|---:|
| Flower | Flower Pot | 20 coins | 5 min | 1 | 11 |
| Cup Coral | Flower Pot | 30 coins | 15 min | 3 | 15 |
| Friendly Flower Bouquet | Flower Shop | 5 Flowers | 30 min | 20 | 36 |
| Capsize For Her | Perfume Shop | 2 Flowers + 2 Cup Coral | 15 min | 22 | 43 |

Collect a finished gift, use **Find** on the purple Gifts tray and drag
the item to its recipient or heart. Meal clouds remain visible beside the
hearts, including Q markers and timers. **Wishes** returns to the food tray.
When a gift is out of stock, **Shop** locates a ready batch, the batch
due first or an open slot. The number identifies which shop to visit.
Each shop shows the current recipient and payout. Bouquets rotate between
SpongeBob, Dave, Judy and Frank (180 coins, 1 XP). Perfume rotates between Judy
and Mrs. Puff (215 coins, 1 XP). Only residents in town enter the rotation.
Each gift has its own two-minute production cooldown (6 seconds at 20×).
The Flower Shop rotates four ways; pots and the Perfume Shop flip. Wrong drops keep
stock. Handoffs use a separate 90-tick pose on each recipient. The wrapper
meets the hand or fin at tick 10. Two sniffs or a spritz at tick 29 precede
a happy hop and a return to the same walk. Meals and new assignments wait
for the three-second reaction. Each recipient has independent sound playback.
Hearts and scent effects use the live clock even at 20×. Each reward is
committed on the drop; no pose is
saved. Gifts do not advance wish progress, change hunger, draw a new meal
or complete a lunch request.
The desktop scent uses the current cast's tables instead of the original
starter 70006, which only Sophie requests. Cup Coral yields the flower
ingredient alone; the separate Coral Bits resource is outside this chain.

**Ice Cream Shop:** at level 23 (84,175 XP) with the Pineapple open, use
B → Places to buy the 2×2 shop for 6,500 coins. It uses the Juice Bar's
five-minute desktop build time and pays 10 XP. Start with one freezer.
Add up to six more for 25 jelly each. Jobs run in parallel and move with
the building. The two shops share permanent upgrades. Boosts and freezer
purchases apply only to the selected shop.

| Recipe | Source | Ingredients | Time | XP | Sell |
|---|---|---|---|---:|---:|
| Sea Salt Ice Cream | Ice Cream Shop | 8 coins | 5 min | 1 | 7 |
| Banana ×2 | Level 8, Barg'N-Mart | 12 coins | 10 sec | 1 | 5 each |
| Banana Ice Cream | Ice Cream Shop | 4 bananas | 10 min | 17 | 17 |
| Salty Banana | Ice Cream Shop | 1 of each scoop | 5 min | 13 | 18 |

Bananas are a regular order, independent of rotating specials. The banana
scoop is an ingredient. SpongeBob and Dave roll for Sea Salt (38 coins)
or Salty Banana (94 coins); King Neptune, Frank and Martha can also request it.
Both require stock beyond existing requests. Both pay
1 XP plus the ordinary bonus and give ten minutes of fullness.

Click Patrick → Secret ice cream to send him inside his rock. His search
timer starts on arrival. The rock shakes in place. Claim the scoop beside
the rock or in his activity panel. A full Pantry or wallet keeps the reward
waiting. The search and Lift my rock use separate counts and two-minute
cooldowns, but Patrick can only do one at a time.

**KelpShake:** opening the Net Store unlocks kelp at the Seed Shop and
Q → Best Frenemies. Plant for 12 coins per plot. Collect two kelp and 2 XP
after ten production minutes. One collected harvest and an open Chum Bucket
unlock the 3×3 restaurant in B → Services or the journal. Pay 1,000 coins;
it opens after five production minutes for 10 XP. Click the restaurant to
blend two kelp into one Kelp Shake in three production minutes for 12 XP.
Each location has two slots and its own boost. Both locations share their
permanent tier. The Juice Bar upgrades separately.
Pantry sales pay 5 coins per kelp and 11 per shake.

**Best Frenemies:** follow Mr. Krabs and Plankton from rivalry to truce in
the journal. Collect two shakes. Dave has priority for the next drink when
available with a timed wish or between tastes. Holding his lunch in
Requests before the first taste leaves the Juice Bar open to others.
Existing orders stay in place.
Serve his current wish, then
give him two requested shakes within 20 active minutes, with a normal meal
between them. Each shake pays 55 coins and 1 XP plus the usual bonus and
gives 240 seconds of fullness. Dave grows green fur on the second shake.
After he recovers, claim the partners’ gift once: 100 coins, 25 XP and 1 jelly.

From Dave’s first transformation, SpongeBob and Patrick can also request
stocked shakes. Civilians can request spare portions and can ask for a
second after the first drink's fullness ends. Check Build → Houses for the
personal timer. Each drinker has a separate 20-minute window and 90-second
fur timer. A late shake starts a new window; extra shakes during the effect
do not extend it. Both timers use active play at 1× even at 20× production
speed. They resume on reload without counting time away.

**Restaurant chase:** when Mr. Krabs and Plankton are both free, they can
approach the Krusty Krab. Plankton tries “Just browsing!” and the pair dash
away from the entrance. The route uses the restaurant’s live position and
facing and favors open streets. Selecting or feeding either resident, a new
assignment or editing the layout can interrupt the encounter. After a
completed run, give them 2½–4½ active minutes and time to return to the
neighborhood before another approach. It gives no reward, takes no job slot
and runs on the normal walking clock.

**Karen’s lab:** click the Chum Bucket or Plankton → Karen’s lab. An idle
Plankton can run a 15-minute experiment while the kitchens work. Claim 20
coins, 8 XP and one robot part. The lab has its own two-minute cooldown.
Store up to 20 parts. Click their pantry tile to find the Bucket; trade
them at the lab for 10 coins each.

**Plankton’s Workshop:** B → Services lists the requirements. Open the Chum
Bucket and Chuminator, deliver a Chum Burger to Plankton, claim one experiment
and claim Drum up business. Sold robot parts still count. The 2×2 Workshop
costs 500 coins and takes ten production minutes. Opening pays 10 XP, adds
three residents and introduces the trio through the Workshop panel. Click
the Workshop to assign several jobs in succession or a robot to follow a
single job. Each takes three minutes at 20×. Each robot has a separate cooldown
and asks for Toast or an available Chum Burger. Red represents the household
for one rent visit and one 100-coin, 18-XP payment every six production hours.

**Orchard:** the Net Store unlocks Barg'N-Mart (350 coins). Open it to
use B → Orchard. Plant one 1×1 tree of each kind at its unlock level, then
one more of that kind every two levels, up to six each (24 total) in
Story. At 15 occupied civilian homes and 100 civilian meals, the limit
rises to twelve each (48 total). The next limits are 18 each (72 total)
at 25/200, 24 each (96 total) at 35/300, 30 each (120 total) at 45/400,
36 each (144 total) at 55/500, 42 each (168 total) at 65/600,
48 each (192 total) at 75/700, 54 each (216 total) at 85/800,
60 each (240 total) at 95/900, 66 each (264 total) at 105/1000 and
72 each (288 total) at 115/1100.
No second shop is required. Each card
shows how many are planted and ripe. **Find ripe tree** prefers a crop
that fits in the pantry. A click collects one tree even with Shift held.

| Tree | Level | Coins | Growth at 1× |
|---|---:|---:|---:|
| Orange | 6 | 600 | 20 min |
| Apple | 14 | 1,100 | 3 h |
| Lemon | 17 | 2,500 | 6 h |
| Lime | 19 | 3,600 | 10 h |

Click a growing tree to check time or a ripe tree or its bubble to harvest.
Each cycle fixes a yield of 2–6 fruit. Moving or reloading keeps the yield
and timer. If the full crop won't fit, it stays on the tree. Planting and
each harvest give 1 XP apiece. Regrowth is free and starts on collection.
Town speed affects growth; market upgrades and boosts do not.

**Juice Bar:** Barg'N-Mart also unlocks the bar (1,500 coins). Both shops
start with two slots. The market still sells pairs of apples or oranges
in 10 seconds for 10 or 8 coins. Lemons and limes come only from trees.
All six drinks below require the open bar. The four new drinks enter wish rolls
only with uncommitted stock. Fullness precedes a 1–3 second wish delay.

| Drink | Additional gate | Ingredients | Base time | Fullness | Residents |
|---|---|---|---:|---:|---|
| Apple Juice | None | 4 apples | 2 min | 360 s | Judy, Harry, Sage, Coral, King Neptune |
| Orange Juice | None | 4 oranges | 1 min | 420 s | Patrick, Harry |
| Orange Nut | Level 8 and an Orange Tree | 4 oranges, 1 Orange Juice | 5 min | 600 s | Patrick, the critic, Martha |
| Lemonade | Lemon Tree | 4 lemons | 4 min | 480 s | Sandy, the critic, Man Ray |
| Limeade | Lime Tree | 4 limes | 8 min | 864 s | Squidward, Harry, Frank |
| Citrus Slurvey | Lemon and Lime Trees | 1 Orange Juice, 4 Lemonade, 4 Limeade | 6 h | 21,600 s | Mr. Krabs, Harry |

Orange Nut substitutes for Patrick's table 10 smoothie (DID 30006).

**Barg'N-Mart specials:** click the store on the map. Under the fruit
orders, each Buy 1 spends the shown coins for one ingredient straight into
the pantry. The shelf works with all fruit slots busy. It refreshes every
five active minutes, independent of production speed, and each save keeps
its own timer and quantities. A click held across a refresh is cancelled.
The six selections rotate through lettuce, tomato, bun, onion, ketchup,
patty and plain Toast. Once the Chuminator opens, every other selection
includes one Chum Chunk at 15, 20 or 25 coins (DID 9500). The other prices
are desktop specials for ingredients used by current recipes.

**Saves:** use a disposable `TOWN_SAVE_PATH` when testing. The normal Linux
sandbox file is `bikini-bottom/layout.v1` under `$XDG_DATA_HOME` or
`$HOME/.local/share`. The populated sandbox keeps its existing buildings
and roads format. Each independent game slot adds `.town1`, `.town2` or
`.town3` to that filename. BBD3 stores the name, all nine positions, owned
parcels, food, balances, milestone flags, jobs, rent, orders, cooldowns and
bonus RNG. It adds Dave’s timer and visit counters. Routes are transient;
pending walks replan on load. BBD4 adds a 324-byte cleared-piece mask after
the name and, when jobs exist, 16 eight-byte clearing slots. BBD5 (993 bytes)
starts at either new move-in and stores all clearing slots, the two extra
homes, wishes, rents, signed visits, nine plot origins, jobs 8–23 and the
post-arrival growth counter. A BBD5 burger wish for Squidward changes to
salad on load, preserving his wait and delivery count. BBD6 (1,061 bytes)
starts when the store is purchased: its origin, fishing seed, participants,
timers, colors, results, new stock, home job 24 and first toast flag follow
the BBD5 payload. BBD7 (1,673 bytes) includes all preceding sections plus
the new lots and residents, stocks 11–14, jobs 25–28, trip destinations and
claims, indoor activities, journal rewards and 24 individually configured
lights. BBD8 (1,781 bytes) adds 13 decor lots and the pending moment bitmask.
BBD9 (1,789 bytes) adds separate opening and lot facing masks. BBDA (1,951
bytes) stores 162 bytes of asphalt differences (XOR with starter streets).
BBDB (2,023 bytes) appends phase, ticks and completed count for each of the
six outdoor jobs. BBDC (same size) marks team karate: `WORK_SPAR_GOING`, `WORK_SPAR` and
`WORK_SPAR_READY` in Sandy’s slot. Routes, posing clocks and sparring marks
are transient. BBDD (2,083 bytes) adds 15 cooldowns. BBDE (3,411 bytes)
appends the Lagoon sign, Pineapple jobs 29–33 and both 32-slot maps with
site IDs, coordinates, work and cooldown timers. BBDF (3,439 bytes) adds
the second journal claim mask, discovered product DIDs (93, 31), batch
counts and stocks 15–16. It also covers early Toast and Toast wishes.
BBDG (3,479 bytes) adds the two business lots, Plankton’s wish and
Dave’s movie selection, completion count and cooldown. The unsigned
facing mask uses all 32 bits. The wire format keeps its eight legacy
resident entries, bonus shift of 8 and 15 original cooldown slots.
BBDH (3,483 bytes) adds a pending Karen line. BBDI (3,499 bytes) adds
Plankton's work phase, ticks, completed count and cooldown.
BBDJ (3,691 bytes) appends nine active wish ages, 32 construction timers,
six efficiency tiers and Patrick's signed assignment (0 free, negative
one-based lot en route, positive on site). Earlier formats start with fresh
clocks, finished buildings and standard production times.
BBDK (3,715 bytes) appends six remaining boost timers in station order.
Item limits use the existing stock and production fields.
BBDL (3,807 bytes) starts at Larry's meeting. The 23 new LE32 fields
store the meeting and gift, Gym rent, lot origin, upper facing bit and
construction, Larry's wish, visit, work and cooldown, plus the active
Lagoon assignment, travel, duration, completions and cooldowns. Travel
`-1` reserves the crew during the street approach; on load they plan a
fresh walk. Once through the sign, positive travel and production clocks
count offline. The in-memory lot mask is now 64 bits. Earlier versions preserve the original
32-bit mask, cooldown ordering, nine resident ages and 32 lot clocks.
BBDM (3,939 bytes) adds 33 LE32 fields at 3,803: the school, home and
museum origins, flips (bits 33–35) and construction; Mrs. Puff's rent,
wish, visit, work and welcome reward; class members, timer, travel,
completions and cooldowns. School placement is independent of meeting Larry.
BBDN (4,039 bytes) appends the Chuminator lot and facing (bit 36), three
stock counts, four jobs (34–37), two tiers, two boosts, lab progress,
robot parts and first Chum Burger collection/delivery flags at byte 3,935.
BBDO (4,043 bytes) adds the lamp facing mask at 4,035. BBDP (4,051 bytes)
adds separate 32-bit Meadow and Lagoon facing masks at 4,039 and 4,043.
BBDQ (4,071 bytes) adds rear bits for the opening at 4,047, 64 bits for
Story lots at 4,051 and 32 bits for each destination at 4,059 and 4,063.
The low bit still swaps the footprint axes. The high bit selects a rear
elevation and the opposite entrance. Old 0/1 facings keep their meaning.
BBDR (4,203 bytes) adds Workshop rent at 4,067, the lot, low facing bit and
construction at 4,071, then three 36-byte records at 4,087 for meals, wish
age, visits, jobs, claims and cooldowns. The pending welcome at 4,195
survives switching towns. The checksum follows at 4,199.
BBDS (4,263 bytes) stores the market round, elapsed active ticks and three
sold counts at 4,199, followed by job pairs 38–42 at 4,219 (oven, fruit,
juicer, Chum grill and grill). The checksum is at 4,259. Older saves
start on the first shelf with zero sales and the five new job records empty.
BBDT (4,783 bytes) adds stocks 20–25 at 4,259, then 24 tree records
(kind, x, y, ticks, yield) at 4,283. The independent tree seed is at
4,763, UTC ticks (30 Hz, LE64) at 4,767, the 20× flag at 4,775 and
FNV-1a checksum at 4,779. Earlier slots start without trees or new stock
and establish their first checkpoint at 1× without retroactive progress.
BBDU (4,887 bytes) adds the Police Station (lot 38 of 39) from placement.
Origin, low facing bit and construction begin at 4,779. The rear bit
remains in BBDQ. Officers 14 and 15 at 4,795 and 4,835 each store rent
and the nine BBDR fields. Welcome and gift flags are at 4,875 and 4,879,
followed by FNV-1a at 4,883. The old team cooldown ordering is preserved.
BBDV (5,087 bytes) starts as early as planting kelp. It supports 28 products,
45 jobs, 9 stations and 40 Story lots. KelpShake (lot 39) adds its origin,
low facing bit and construction at 4,883; the rear bit stays in BBDQ.
Stocks 26–27 start at 4,899, jobs 43–44 at 4,907 and station 8’s tier and
boost at 4,923. Harvest, blend and delivery counts start at 4,931, Dave’s
fur, recovery and gift flags at 4,943. The 16 resident windows and 16 fur
timers start at 4,955 and 5,019 respectively. FNV-1a follows at 5,083.
Earlier formats retain their layouts and start with empty KelpShake state.
BBDW (5,767 bytes) starts with placement of Ticki Tacka Town’s sign (lot 40
of 41). Sign x, y and facing start at 5,083; phase, remaining ticks,
cooldown, meeting bits and completed sessions at 5,095; 32 island slots at
5,115; low and high facing masks at 5,755 and 5,759; FNV-1a at 5,763.
Earlier formats retain exactly two destination arrays and open no new sign.
BBDX (5,791 bytes) stores companion walks with or without the island:
kind and ticks at 5,763, Gary and jellyfish completion counts at 5,771,
their cooldowns at 5,779 and FNV-1a at 5,787. A nonzero kind with zero
ticks waits for collection. The walk timers advance offline. Routes are
transient. BBDY (5,795 bytes) stores an active
Squidward island visit at 5,787 and FNV-1a at 5,791. Active visits in W
and X imply SpongeBob. BBDZ (5,811 bytes) adds the active Lagoon phase,
remaining ticks, guest and remaining stroll time at early departure at
5,791, 5,795, 5,799 and 5,803, with FNV-1a at 5,807. A spontaneous
approach is an ordinary transient walk. Only reaching the sign starts
the saved trip. Earlier crossings resume on foot at the saved tick.
Z stores the actual Ticki visitor, or zero when absent. Once home, saves
use the earliest applicable format.
BBE0 (5,827 bytes) extends the Z payload while a targeted Fields hunt
is active. The Lagoon can be idle. One-based swimmer IDs at 5,807 and
5,811 are zero for untargeted or completed trips. At 5,815 and 5,819,
zero means normal timing; a positive value is the remaining live ticks
of a committed swing plus one, so switching to 1× and reloading cannot
rewind a capture. FNV-1a is at 5,823. Older untargeted hunts retain
their saved palette, time and outcome.
BBE1 (5,839 bytes) appends the most recent local calendar date as
YYYYMMDD at 5,823, the card position at 5,827 and level at collection
at 5,831. FNV-1a is at 5,835. A town uses BBE1 after its first daily
claim, including when no Fields hunt is active. Earlier saves start
with an unclaimed card.
BBE2 (5,867 bytes) adds the shared outing kind, arrival mask and remaining
ticks at 5,835, 5,839 and 5,843. Movie and Mars claim counts start at
5,847, cooldowns at 5,855 and FNV-1a at 5,863. The daily card can be blank.
The first outing uses BBE2 even during the walk. Reload restores each
indoor guest and replans any unfinished route. A kind with zero ticks is
an unclaimed team result. Prior saves start with both outings idle.
BBE3 (5,907 bytes) begins when town searches start. The private seed
and driftwood count are at 5,863 and 5,867. Chest and wood records at
5,871 and 5,887 each store active ticks, one-based row-major tile
(zero while waiting), jelly or wood amount, and XP. FNV-1a is at 5,903.
Older eligible towns begin the introduction on their first active tick.
BBE4 (6,019 bytes) begins on placement of the Ice Cream Shop. At 5,903:
lot 41's origin, flip and construction ticks. The rear bit stays in BBDQ.
Four stocks (28–31) start at 5,919; seven jobs (45–51) at 5,935. Freezer
tier, boost and purchased slot count begin at 5,991. Patrick's search flag,
claim count and cooldown start at 6,003. FNV-1a is at 6,015. The search
uses Patrick's existing work phase and ticks. Earlier towns have no shop
or search, and the finds clock may be unstarted in BBE4.
BBE5 (6,023 bytes) appends a 32-bit storage mask at 6,015, followed by
FNV-1a at 6,019. Bits 12–28 correspond to the single-copy decor lots.
Stored pieces have no live cell, but retain their BBD9/BBDQ facing bits.
The shop is optional. Emptying storage returns to the earliest compatible
format. Destination slots are stable; removing a lamp compacts its facing
bit with its color and brightness. Unowned lots cannot have facing bits.
BBE6 (6,063 bytes) stores Potato, Kelp Fries, Sponge Cake Square Bake and
Banana Banana Bread (food IDs 32–35) at 6,019. At 6,035 two request lines
each store a resident ID, food ID and next delivery count. Zero targets
mean no request. The resident's existing served counter tracks completion.
FNV-1a is at 6,059. BBE6 also covers bananas ordered before the Ice Cream
Shop, new jobs in old slots, new wishes and fullness beyond the old menu.
BBE7 (6,399 bytes) begins on placement of the Flower Shop. The two
shops start at 6,059 (origin, flip, construction ticks); the six ordered
pot origins and flip bits start at 6,091. The Flower Shop rear bit stays
in BBDQ. Four stocks (IDs 36–39) begin at 6,163. Jobs 52–57 are pots,
58–64 the florist, 65–71 perfume (from 6,179). Three station tiers and
boosts begin at 6,339. From 6,363 each shop stores recipient + 1,
delivery count, cooldown and extra slots. FNV-1a is at 6,395.
BBE8 (6,455 bytes) begins when Neptune joins or Judy starts her first
Museum visit. From 6,395: welcome flag, rent, resident 16’s nine fields
(wish, wait, served, age, visit, work phase, ticks, claims, cooldown)
and Judy’s visit flag, claims and cooldown. FNV-1a is at 6,451. BBDV’s
shake arrays keep 16 slots and BBDD’s group cooldown offsets stay fixed.
Older saves load without an automatic welcome. While the chefs compete,
their existing work records store arrivals separately, then the same
remaining time. Only Neptune keeps a ready record.
BBE9 (6,459 bytes) starts on the first explicit Passport claim. At 6,451,
one unsigned word stores stamps 11–35 in bits 0–24. FNV-1a is at 6,455.
Reject unknown bits, unmet permanent goals and stamps above the town level.
All earlier layouts start unstamped; opening a preview pays nothing.
BBEA (6,519 bytes) starts with Anchor House placement. At 6,455 it appends
the origin, low facing bit and construction ticks. The rear bit uses BBDQ.
Pearl’s rent starts at 6,471 and her nine resident fields at 6,475.
Her one-based welcome line at 6,511 is zero once dismissed. FNV-1a is
at 6,515. Earlier saves keep their existing homes, cooldowns and stamps.
BBEB uses the same 6,519 bytes once an allowance job starts. Pearl’s
previously unused work, completion and cooldown fields record the shared
assignment. Mr. Krabs has a matching trip and timer until the talks end.
BBEC (6,563 bytes) begins when the critic joins. At 6,515 it adds his welcome
flag, rent and resident 18’s nine fields in BBE8 order. The checksum
starts at 6,559. Earlier cinemas keep their existing screenings and offer
the invitation. His puns store desktop ticks directly.
BBED (6,619 bytes) begins with Jail placement. At 6,559 it adds the
origin, low facing bit and construction ticks. The rear bit uses BBDQ.
Man Ray’s rent is at 6,575, followed by resident 19’s nine fields in
BBE8 order at 6,579. The checksum starts at 6,615.
BBEE (6,791 bytes) begins with placement of Frank's, Martha's or Tommy's
house. Their 56-byte records start at 6,615, 6,671 and 6,727: origin,
facing (0–3, never in BBDQ), construction ticks, rent and nine fields in
BBE8 order. Bits 0–2 at 6,783 mark a house that really stands at (-1,-1),
possible only on signed City land. The checksum starts at 6,787. Towns
without these homes keep the format they had. City files embed this image
and need no version of their own for it.
BBEF (6,915 bytes) begins with placement of Bill's house or Squilliam's
Tower, or once one of their conversations has opened. The BBEE homes stay
where they are and may all be absent. At 6,787 and 6,843 Bill and Squilliam
follow in the same 56-byte records. Two signed words at 6,899 hold their
conversations: 0 before it opens, then the one-based line, −1 once read or
skipped. Reject a line before its trigger. Bits 0–1 at 6,907 mark a house at
(-1,-1). The checksum starts at 6,911. Any town with a Bakery is written as
BBEF as soon as Bill has started talking.
`BBF1` adds optional parts behind the Story image, for features that most
towns never use. It wraps the complete older image, which keeps its own
checksum: magic, LE32 image size, image, LE32 part count, then per part a
four-letter tag, LE32 size and payload, then FNV-1a over all of it. Add
new saved state as a row in the table in `src/core/day_parts.c` instead of
extending the fixed fields. Parts keep the table's order. A town without
any part keeps the older image byte for byte. An unknown tag belongs to a
newer build, so the file is refused and stays occupied. `DAY_IMAGE_BYTES`
is the largest image (6,915 bytes). `DAY_PART_BYTES` allows 16,384 more
including all framing, so `DAY_SAVE_BYTES` is 23,299 for either a standalone
Story or the Story inside a City. Append each part with its payload maximum
to `STORY_PARTS` in `src/core/day_parts.c`. The same rows bound each writer
and the compile-time sum. Check room before writing; return `SIZE_MAX` on
failure and zero only for an absent part. `tests/save_capacity_test.c`
checks both sides of the limit through the Story, City and slot APIs.
`OUTF` holds the LE32 masks of owned and worn outfits, `TUXE`
the LE32 phase and ticks of Squidward's tuxedo search. The search can't use
his work slot, because the fixed image refuses him indoors.
`CRIT` holds the critic's phase, ticks, completed inspections and cooldown
as four LE32 values. `tests/season_test.c` saves all five parts together
in this order, with a full prize list, and checks both job clocks at 20×.
`CARN` follows `SEAS` only when at least one of its three LE32 words is nonzero:
the last event held in each alternating pair, the rides won and still to build
(both bitsets), and the real ticks before gifts pay event currency again.
For an alternating event its own bit must match the placement goal even
after removal. An event without a building records its turn when it starts.

`SEAS` already saves the current goal. The calendar rules (HEX-285, HEX-309,
`src/core/season.{h,c}`, `tests/season_frame_test.c`) need no extra bytes.
Use `GOAL_DATE` with `SeasonGoal.date` in MMDD order from the opening day,
e.g. `1101` for November 1. `season_date` completes due dates, skipping
unfinished earlier goals without their rewards. Jobs keep their clocks and
pickups. An unplaced `GOAL_PLACE` stops the jump; check the date again after
placement. `SeasonDef.rules(day,today,change)` runs after these checks, once
per valid call for the active event. `SEASON_SAME` includes repeated dates
and clock rollbacks. `SEASON_ENDED` runs before removal and automatic claims.
The final callback may credit a last award while clocks, starts and gifts stay
closed. A due date waits for a blocked goal payment. At expiry the calendar
queues the payment under the original goal key. It also checks saved `done`
progress before replacing an older ended event. `src/story_season.c` marks
progress for saving even if neither the wallet nor storage changes.
Use `season_earn(day,count)` for positive earnings up to `SEASON_TOP`. With
`load_limit = 0` a building can host `AT_EVENT` jobs without loading currency
or paying rent.

`tests/season_walk_test.c` checks the three indoor job destinations: home,
another lot and the event site. `src/render/walk.{h,c}` keeps the alternate
door through the exit. `src/story.c` and `src/ui/activities.c` use the site
for the camera and job timer. A ready pickup still lets a rent visit finish.

`PRIZ` holds an LE32 count from 1 to 256, then five signed LE32 values per
prize in the order they were won: kind, x, y, facing (0–3) and placed (0 or
1). Only in `PRIZ`, codes 118–131 still identify the fourteen original winter
gifts in track order. `src/core/day_parts.c` translates them to layout kinds
119–132, since the town catalog reserves 118 for `BILL_HOME`. `PRIZ` code
132 is unused. A stored prize is at 0,0 and keeps its facing. Loading checks every
placed one like any other building. The first prize on outer land turns
`BBC2` into `BBC3`. A save that would lose a prize or change its kind is
refused.
`SEAS` holds 25 signed LE32 fields: event (1 is winter, 2–5 reserved), the date its window
opened (YYYYMMDD), over (0 or 1), currency, a mask of claimed rewards, goal
(from 0), told, progress on that goal, then placed, x, y, pieces loaded and
ticks to the next one for its building, then job (from 1, 0 for none), phase
and ticks for each of four jobs. For single copies without flags the original
LE32 masks of owed rewards follow, one per event ID from 1 through the last
nonzero mask, including zeros in between. Otherwise `0x80010000`
starts an extended tail. Flag 1 adds a positive LE64 UTC tick checkpoint
after the header only while a rewind puts the ordinary save time behind it.
Offline event timers resume after that checkpoint. Flag 2 records that the
calendar has closed production while the building is still on screen. The
two flags are mutually exclusive. The ordered LE32 records pack event ID in bits
24–31, source key in 16–23 and copies in 0–15. Keys 0–30 are prizes; key
31 pays one loaded piece, 32–63 pay tasks 0–31, 64–95 pay goals 0–31
and 96–159 pay tasks 32–95, using the source event's table for coins, XP
and jelly. These are zero-based indexes; job and goal task numbers on disk
still start at 1. Only a goal can owe a payment for the current ending;
job debts arise when a later window starts. For key 31 only, zero copies
introduces an additional unsigned LE32 count greater than 65,535. Each
source's annual windows since 1970 and its building capacity bound the count.
The maximum `SEAS` payload is 4,620 bytes (25 fields, header, checkpoint
and up to 161 words per event for seven events). Only a town that has had an
event carries this part. Keep `SeasonId` and every job, goal and reward
index stable. Unnamed tables cannot incur or redeem debts.
`tests/season_keys_test.c` exercises both task ranges beside the first and
last goal, invalid keys and tables, clock rollback and deferred payments.
In an older ended winter, 10/10 treats still on goal 4 mean the wallet
blocked payment. `season_date` settles that goal before the next opening.
Even when it only records a debt the town becomes dirty. Decoding and
previewing a slot leave progress and rewards untouched.
`tests/season_debt_test.c` uses two test tables with different prizes, pay
and building sizes. Only tables with `launch_currency` opt into the
mandatory launch and story checks. Winter earns zero before the
first launch, except for the automatic final load of 1–8 if the event ends
with the shooter still unused. Goal 11 needs 60, goal 17 at least 102
after five story jobs, and a finished track at least 1,080. Repeat jobs
and launches can take the counter to 10,000 even while the story waits
for Squidward. These are minimums, not spending thresholds.
Long assignment timers retain their original units on disk. Convert the
remaining fraction to desktop ticks on load, rounding up. Reverse the
conversion on save, rounding down. This preserves existing progress and
avoids accumulating rounding errors on repeated saves. Walking, travel,
production slots, rent and cooldowns keep their existing units.
The writer selects the earliest compatible format from
BBD3 onward; a Story town with a clock timestamp uses at least BBDT. Sandbox BBTOWN 2 adds per-object light mode and BBTOWN 3 adds
facing; version 4 uses the same columns and permits rear facings 2 and 3
on buildings. Default layouts still use version 1. BBD1 and BBD2 upgrade on the next save;
BBD1 starts with the original six positions and four parcels. Unreadable
slots are not offered as empty.

### Toy Factory kitchen · isolated model (HEX-791)

`src/core/toy_kitchen.h` is the story interface. Nothing starts on the
calendar, and the model has no field in `FirstDay` or the save. Run
`ctest -R '^toy_kitchen$'` in the build. `tests/toy_kitchen_test.c` keeps a
separate kitchen snapshot while the town round-trips through its normal codec.

Initialize `ToyKitchen` to zero once. Supply a fresh `ToyAccess` with the
authorized stations, additional reserved stock and coins, attached City if
any, and real ticks left in the admitted winter interval. Zero closes all
actions. `toy_step` consumes that interval once, including time away; the
caller owns the clock checkpoint. Pause the kitchen when the adventure
closes and keep it for re-entry. Like winter story jobs, hour-long and
longer recipes take one real minute per source hour at both speeds. Shorter
times stay in seconds. Each station has one separate holiday slot. A stack
holds 255. Toast (92) and Apple (10001) stay in the town pantry; check
`day_recipe`, current and queued orders, and room for the entire refund on
cancellation. Other currencies, station jobs and ordinary meal offers stay
independent.

Each non-plant batch reserves one place in its own stack from start until
pickup or cancellation, including when ready or paused. Only collected
stock can be spent. For example, with 254 Vanilla and another at the café,
canceling Bread Pudding would require a 256th place. `TOY_REFUSED` leaves
both jobs, timers, pantries, wallet and serial intact. Cancel the still
running Vanilla first to refund both jobs, or collect it and finish the
pudding. At 253 Vanilla both the refund and pickup fit in either order.
The tree and bush can each hold a ripe harvest. Check room for the whole
yield at pickup; the next growth cycle starts even if pickup fills the stack.

Check `toy_valid` before resuming a retained snapshot. Older isolated
trials could leave 255 in stock plus a running or ready batch of that same
non-plant product. The kitchen rejects that snapshot and leaves it untouched.
Restore the last valid town and kitchen together or replay the trial from
the start. No released save contains this state.

Capture a `ToyAction` with the current `serial` at press. Only `toy_act`
returning `TOY_DONE` supplies evidence to the current objective. Confirm
placement before starting a plant; publish the placement with that success.
Use original DIDs. Restrict `open[]` to the stations eligible at this point,
and set `unit` and `wish` only for an available holiday order. Clear that
offer after delivery. A blocked payment returns `TOY_OWED`: keep the changed
kitchen and present the same order again. The pending fields preserve a miss,
a specific recipe and the bonus as applicable. Retry before advancing that
objective. Only a paid order consumes the serving and changes mood or progress.

| Story row | Evidence from the kitchen |
|---|---|
| 2070, 2072 | Collect Cinnamon 9108 at Milk & Cookie Café 9044, then start and collect Snickerdoodles 9101 at the Bakery. The café covers 9045 and, after the lesson, 9046. |
| 2074, 2078 | Serve 9101 to an elf, then on the later order to Mr. Krabs 3005. His base pay is 25 coins and 1 XP plus the table 1 bonus (row 106). |
| 2080, 2080999/2081999 | Start 10010 on placement and collect Chestnuts. Start 9102 at the Krusty Krab, collect and serve to an elf. |
| 2082 | Count five new servings of 9101. Earlier servings, ordinary jobs, street finds and Snow Wars have no callback here. |
| 2084, 2086 | Set `cheer_quest` and issue `TOY_HANDOFF` once for a named elf, then in 2086 once with unit zero for the five. Serve 9100 from Elf Apartments to each irritable visitor. The wave and mood mask survive re-entry. |
| 2088, 2090 | Collect two individual batches of 9115 from Seed Shop 1102. The story keeps `lesson` true thereafter. Start, collect and serve Peanut Brittle 9103 from level 8 (source minimum 13). |
| 2092 | `learned == TOY_ALL`. The desktop count is eleven; the English objective says “all”. Serving 9103 alone suffices. Cooking learned dishes keeps source levels and stations, including Juice Bar 1054. |
| 2092111/2093111 | Start 10011 on placement. Collection is separate so the story can distinguish planting from a harvest. Both plants cost 900 once, grant 1 XP on placement and 1 per 1,800-second harvest, and regrow on collection. |

Sources in `assets/moves-in/catalog/files.tsv`: under
`source/obb/assets/Spreadsheets/export/`, `Recipes.csv` IDs 21–22, 49–53,
71–73, 136 and 150–167, `Resources.csv` by product DID, `Trees.csv` 1–2,
`ItemIdentities.csv` 92–93 and `Dialogs.csv` 634–691. Read names from
`data/localization-data/EN_Sheet1.xml`: 9008 Salt of the Sea, 9109 Cocoa
Brick, 9119 Xmas Cookie, 9121 Gingerbread Man. `Units.csv` 42–47 assign
Stan, Fran and the four workers tables 103 and 104. `Wishtables.csv` 41–46
omit Snickerdoodles and Peanut Brittle: supply explicit story orders.
`BonusPaytables.csv` 518–529 give each missing eligible recipe 3% in one
draw. After two misses the desktop awards a uniformly selected missing
recipe on the third qualifying delivery. Rows 530–544 give the separate
XP/jelly bonus, including on Cheer. The desktop uses one bonus table per
recipient where tables 1 and 104 overlap. Cheer overrides a wish and pays zero
base coins and XP. Only Fran and the four workers receive Cheer.

Size for later planning: `random` and `serial` 4 bytes each; eight
`{did,ticks}` pairs of 2+2; `learned` 2; three pending DIDs 2 each;
`owed_bonus` 1; stock 31; next yields 2; `misses`, `wave`, `irritable`
1 each. Total **85 field bytes**, 88 in memory. Reserve **96 payload
bytes** for the kitchen, or 104 with a separate 8-byte part header, leaving
745 of the projected 849 bytes for other Toy Factory records. Encode fields
individually if integrated. No part or tag has been allocated.

### Toy Factory quests · isolated trial (HEX-791)

`src/core/toy_quests.{h,c}` wraps the frozen kitchen from `a3f6bc9`.
Run `ctest -R '^toy_(quests|kitchen)$'` in the build. For an action ledger,
run `./toy_quests_test --trace` or `./toy_quests_test --interruptions`.
The TSV goes to stdout and the summaries to stderr. Tests start with a
valid disposable town and an empty holiday pantry. Only the trials call the
controller. There is no calendar registration, scene in the live game,
map kind, art import or save change.

**Finish orders before the doll (2102).** Call `toy_orders_finished(q,&pending)`
before staging the last approach. On false, show the six non-plant stations
with work in `pending.batches` (one bit per `ToyStation`). Use the DID and
ticks in `q->kitchen.batch[station]`. `ready` and `stored` can overlap.
Restore a stored café via `toy_site` with `TOY_RESTORE` and `TOY_CAFE_SITE`
(9044) for free. Collect ready batches or cancel running ones for a full
refund. A refused refund leaves every input and the timer intact. For an
owed delivery, retry `TOY_SERVE` with `pending.delivery` and `pending.recipient`.
The query works across timeout; actions resume in the next admitted winter.

The controller rechecks orders on approach, shoulder and catch and closes
new batches during the final shot. The two regrowing plants never block it.
`ToyPress.readiness` invalidates early pickups when a station or plant
becomes ready. The current dialogue page and a queued shoulder, escape or
catch keep their original tickets through that change. A deliberate pickup,
move, block or other interruption still invalidates the shot.
`tests/toy_quests_test.c` covers all six stations
together, Toast and Apple refunds, blocked jelly and coin payouts, and
ripening during each of the three shots. Ordinary town jobs remain separate.

**Source boundaries.** In `assets/moves-in/catalog/files.tsv`, follow
`source/obb/assets/Spreadsheets/export/Dialogs.csv` (Windows-1252) IDs
590–771 and `data/localization-data/EN_Sheet1.xml`. `toy_goals` pairs the
22 start and completion DIDs and their row IDs in file order. `toy_groups`
maps 132 character rows to 25 exchanges. `toy_group(row)` gives the key
`!!QUEST_ID{text_id}_TEXT{text_number + row - first}`. Resolve placeholder
objectives against `!!CONDITION_ID{start}_TEXT{n}` where present. Keep the
English pauses within their original utterances. See the [conversation
trial](#toy-factory-conversations--hidden-trial-hex-791) for the English
script, desktop wording and portrait roles.

| Start DIDs in order | Evidence that ends each objective |
|---|---|
| 2064 → 2066 → 2068 | Completed Apartments 9042, Factory 9043, Café 9044. Earn episode one at row 625. |
| 2070 → 2072 → 2074 | Collect Cinnamon, make and collect Snickerdoodles, then deliver to a factory elf. |
| 2076 → 2078 → 2080 | Place 20068, deliver a new cookie to Krabs, plant and harvest 10010. |
| 2080999 | Cook and serve 9102 to an elf. Complete 2081999, hear Fran at 659 (`2082_TEXT1`), then earn episode two at 660. |
| 2082 → 2084 → 2086 | Five new cookie deliveries. Report the first handoff and cheer that elf. Report the next handoff and cheer five distinct irritable elves. |
| 2088 → 2090 → 2092 | Collect two individual peanut batches. Make and serve Brittle. Learn all eleven, counting the 2090 draw. |
| 2092111 | Silent start 690, `!!QUEST_GROW_CRANBERRY_BUSH`. Plant 10011 and take the first harvest to complete 2093111 at 691. |
| 2094 → 2096 | Have 20069/20070/20071 standing together, then tap 3049 during the elf handoff. First escape leaves the paper. |
| 2098 → 2100 → 2102 | Finish Dock 9047. Second tap and escape leave the cake. Place doll 20072, tap again and confirm capture at its arms. |

**Controller contract and desktop choices**

1. Zero `ToyQuests` once. Pass the current `FirstDay`, matching live `Town`,
   attached `City` if any, current date, winter ticks left and reservations in
   `ToyWorld`. `toy_begin` requires an open winter, level 8, SpongeBob,
   Patrick and Krabs present and idle, completed Bakery and the actual
   opening Krusty Krab and Seed Shop. Krabs is always present in `day_present`.
   Set `priority` for pending Patchy, Snow Wars, films and earlier greetings;
   the controller also checks `season_untold`. Set `covered` for obscured
   input. A queued exchange waits for a clear map. `toy_speak` resumes the
   exact reading row. `toy_ack` accepts only that row once. The introductory
   group must finish before the objective can take input. The trial waits
   150 free-map ticks (5 s) between groups; work can overlap this wait.
2. The caller owns a single real clock checkpoint. Pass each live or away
   interval once to `toy_quest_step` with the **starting** window and
   remaining unscaled ticks, before applying a date change. It clips work
   at expiry and reduces `left`. Away time cannot satisfy the free-map
   wait. Apply the shared calendar and call `toy_sync` before input, including
   during panels. A rewind before opening suspends access. Finish any open
   exchange and Fran's earned reply, then show 2105 (771 alone) once for an
   unfinished winter. Retain the suspended line or objective. After that
   acknowledgement only a later winter can resume it via `toy_begin`.
   A confirmed catch commits to 2103 (744–757) and 2104 (759–770) even
   across expiry. Row 758 earns episode three. The common text prefix
   `2102_TEXT` spans four groups: 1–11, 12–25, 26–37 and 38. Retirement
   is final. No off-season work or change to the shooter or Stan. Later
   staging should give the existing Stan the shooter first, the apartments
   when needed, and retirement there outside winter after 2104.
3. Keep the exact action and `toy_press` ticket from press through release.
   Capture a fresh ticket for each subsequent animation callback. Call
   `toy_sync` on both edges of an eligibility change and `toy_interrupt`
   for every menu, target, external reservation or focus change and load.
   Discard all outstanding inputs on restore. A canceled shot must be
   staged again. Validate the paired snapshot with `toy_quests_valid` and
   the town's own validation. Save the pending page, mood, order and RNG
   together, including changes on `TOY_OWED`. Never advance on a refused,
   canceled or unpaid delivery. `toy_orders` derives a fresh request from
   the objective, placed sites and recipient. Both unit and wish disappear
   on withdrawal. Use `toy_offer` for batch availability, `toy_cook` to
   commit. During 2092 the scripted order repeats Brittle after each success.
   Optional discovered cooking retains the kitchen's gates. No ordinary
   fullness, task, pickup or other event can contribute a serving.
4. `toy_site` is the future map callback. Check ownership **before** offering
   a purchase. Report a verified completed copy with `TOY_EXISTING`, or
   `TOY_IN_STORAGE` then a legal `TOY_RESTORE` for a stored copy. No charge
   or XP for either. Report `TOY_PURCHASE` only for confirmed, legal new
   placement; publish its coordinates only on success. Use `TOY_FINISH`
   once the construction timer reaches zero. A blocked completion payout
   leaves the site ready. One construction at a time; supplied hours become
   real minutes. The café and dock can be stored, as can the five purchased
   decorations. Restore a stored café to resume its slot. Plants are paired
   with kitchen batches; their only purchase path calls `toy_act` once.
   Keep their placement with the kitchen on re-entry. Required purchases
   never use prize slots. Rent and actual map legality remain with later
   integration.
5. `toy_motion` takes evidence from the staged shot: 3049 approaching
   the handoff recipient with the real SpongeBob present, then the built
   dock, then the placed doll. Only a shoulder hit on the double enables
   that shot's outcome callback. `toy_clue` exposes each clue only after
   the corresponding escape. Neither is inventory. On a blocked approach
   report `TOY_BLOCKED`, move the existing toy and retry for free. The
   rendered shoulder, positioning and animation timing still need review.
6. `toy_episodes` previews rewards at 603/633/663. Only the completion
   rows earn them. `toy_settle` retries whole wallet credits with normal
   level rewards. `toy_owed_prize` and `toy_claim` retain separate rights
   until an adapter accepts a new copy, including a second `SNOW_GLOBE`.
   Retry outside winter too. North Pole 20075, Large Snow Globe 20081 and
   Santa's Sleigh 20085 stay DIDs here. With 25 XP each and 25/15/15 coins
   the total is **75 XP, 55 coins and three prizes**. The two 15s preserve
   the amount of retired resource 52 as ordinary coins, a desktop choice.
   No individual quest payout, new balance, bottle or gift change.

**Costs and test measurements.** `CharacterBuildings.csv` 33–34,
`RentOnlyBuildings.csv` 3–4, `Decorations.csv` 113–117, `Trees.csv` 1–2 and
`ItemIdentities.csv` supply the site data. Apartments and Factory use ten
coins per source jelly. The four buildings cost 1,500/700/1,500/1,200,
take 4/24/6/24 minutes and grant 5/5/5/25 XP. Decorations cost
70/50/150/50/900, each grants 1 XP. Both plants cost 900 each. Total
site fees **7,920**. Seven cookies and six Cheer cost 104, each Brittle
another 28. The route starts with 18,000 coins, 1,875 XP, 21 jelly and
`day.random = 0x9e3779b9u ^ seed`. No Juice Bar or Apple supply. Both
speeds give the same figures:

| Seed | Brittle | All eleven | Retirement | Spent | Meal coins | Ending coins / XP / jelly | Kitchen actions |
|---|---:|---:|---:|---:|---:|---|---:|
| 165 | 28 | 3:12:45 | 4:07:10 | 8,808 | 2,588 | 12,335 / 3,643 / 34 | 398 |
| 192 | 33 | 3:32:45 | 4:27:10 | 8,948 | 3,003 | 13,110 / 3,903 / 45 | 453 |

These are simulated real-time waits, with 40 seconds of additional quiet
time and parallel peanut production. Reading, navigation, pathfinding and
animation take zero time in the harness. Wallet totals include 500/1,000
level coins respectively. Both towns reach level 9 before Brittle; seed 74
also proves first service at level 8. The kitchen counts include 177/202
starts (including planting), 177/202 collections, 42/47 deliveries and two
handoffs. Add nine other placements, four building completions, three taps
and 131 page acknowledgements. With handoffs automatic, that is 543/598
player confirmations before menu navigation or journal entry. The collection
alone after 2090 takes 296/351 kitchen actions. See the menu trial below for
the corresponding pointer counts.

**Optional-state estimate only.** The controller adds 26 field bytes:
opening and goal 8, two rows 4, three site masks and build ticks 8,
phase/quiet/count 3, earned/paid/given 3. Exclude transient inputs and
chase staging. With the kitchen's 96-byte allowance, eleven potential site
records at 11 bytes each (DID 2, signed x/y 4 each, facing 1), four 4-byte
rent clocks, an 8-byte clock checkpoint, one version byte and one 8-byte
part header, budget **276 bytes**. This leaves 573 of the projected 849.
Recheck the shared capacity and map IDs before integration. No native
struct dump, new part or bytes in an untouched town.

### Holiday kitchen menu · isolated trial (HEX-791)

`src/ui/toy_menu.{h,c}`, `tests/toy_menu_test.c`, `CMakeLists.txt`. The menu
links only into `toy_menu_test` and `toy_panels_test`.
Run `ctest -R '^toy_menu$'` in the build. With a display,
`./toy_menu_test --pictures FOLDER` writes examples to an existing directory
using hidden Town windows. `./toy_menu_test --trace` writes a TSV of menu
clicks to stdout. No audio, saves, new media or live Story entry point.

The trial button opens **Holiday kitchen** after admission and the café
lesson. The top strip follows the current order on every page. **Current
order** shows the dish and its inputs. Start and collect each separately;
only a running batch can be canceled. The kitchen uses the real holiday
clock at either town speed. **Recipe book** separates learning all eleven
from cooking them. **Finish orders** includes stored stations and shows
the same single Retry for an unpaid delivery. Restore requests the original
café (9044). The five visitors are Fran and Elf 1–4 (3046/3047/3048/3050).
The trial uses the first eligible recipient unless the player selects an
irritable visitor. A pending delivery always keeps its original recipient.

**Quick steps** appear only on Current order during 2092, after row 687.
Start Peanuts alongside the first Brittle in 2090 to have a batch ready.
Otherwise start Peanuts manually. The strip previews the next actions and
price; the header names the recipient. Each row needs a separate release:

| Earliest time | Actions confirmed together | Coins |
|---|---|---:|
| 0:00 | Collect Peanuts if still at the Seed Store. Start Peanuts and Salt. | 18 |
| 0:30 | Collect Salt and start Sugar. | 2 |
| 1:00 | Collect Sugar. | 0 |
| 2:00 | Collect Peanuts and start Brittle. Choose whether to start the next Peanuts. | 0 or 8 |
| 4:00 | Collect Brittle and serve the visitor. | 0 |

With ten recipes and two misses the last card is guaranteed, so step four
omits the extra Peanuts. If an earlier delivery wins, pick up any extra
Peanuts in **Finish orders**. Manual controls stay available throughout.
Changing the order, recipient, price choice, wallet or reservations during
a press cancels it. Every action goes through `toy_cook`. A refusal or
unpaid delivery ends that press. `ToyReply.completed` and `spent` report
the committed actions and gross cost; `cooking` reports the last attempt.
Nothing waits in a queue. At the shared XP limit a pickup or reward can
remain blocked; the kitchen keeps the batch or unpaid portion.

Start with a zeroed `ToyMenu` per town. Use `toy_menu_panel` to draw or hit-test,
`toy_menu_update` for pointer edges and Escape. Keep the active menu modal.
Call `toy_menu_interrupt` on focus, viewport, reservation or target changes.
The host steps `toy_quest_step` once with unscaled ticks, keeping `free_map`
false during the panel. `TM_FIND` returns an ordinary food DID. `TM_PLANT`
and `TM_RESTORE` leave the menu for placement. Validate a legal site and
capture a fresh `ToyPress` for that confirmation. Returning to the trial
button resumes unfinished orders after restoration. The test supplies
placement, exchange and mood callbacks separately from cooking input.

The 640×360, 960×540 and 1280×720 replays use integer screen positions at
1× and 20×. Filter `--trace` by width, speed, seed and `method`, then count
`probe=0`, `goal=2092`, `line=0`. Each route includes one entry. The test
compares the two methods after every step: holiday stock, timers, serial,
RNG, discoveries, progress, coin balance, XP, jelly and elapsed ticks.

| Seed | 2092 manual presses | Quick presses | Wait | First berry pickup, manual / quick presses |
|---|---:|---:|---:|---:|
| 74 | 275 | 126 | 100 min | 400 / 251 |
| 165 | 297 | 136 | 108 min | 422 / 261 |
| 192 | 352 | 161 | 128 min | 477 / 286 |
| 4, 55 | 265 | 121 | 96 min | 393 / 249 |

Seed 74 serves the first Brittle at level 8. Seeds 4 and 55 finish early
and include three more presses for the spare Peanuts after 2092. Totals
through the first berry pickup include navigation and placement requests.
They exclude map confirmations, dialogue, scripted handoffs, interrupted
presses and optional checks. The quiet gap before each conversation can
run only on the free map: keeping the menu open through production adds
50 seconds to the controller timings above. The trial stops before the chase.

### Toy Factory conversations · hidden trial (HEX-791)

Only `toy_lines_test` and `toy_panels_test` link `src/toy_lines.{h,c}` and
`src/ui/toy_dialogue.{h,c}`. In a silent build with disposable saves, run
`ctest -R '^toy_lines$' --output-on-failure`. `./toy_lines_test --lines`
prints the compiled TSV (row, scene, text key, source icon, caption, speech).
`./toy_lines_test --pictures DIR` writes selected `<row or goal>-<width>.png`
views into an existing directory. `tests/toy_lines_test.c` uses a hidden
window, physical pointer coordinates and pressed keys at 640×360 and 1280×720.
It checks the actual glyphs, lines and bounds, closes and resumes every page
with a town round trip plus a separate in-memory quest copy, and tries both
Skip controls from each page. Placement and motion are controller callbacks.
No live entry point, asset import, audio or persistent Toy state.

**Copy.** `toy_line` contains only the 132 character records. `toy_group`
owns boundaries and numbering, including Fran's one-page 659 and the four
groups sharing `2102_TEXT`. One bar forces a line break; two separate
paragraphs. Four leave two additional empty line heights on 745, keeping
the whole robot utterance on a single page. Two speech edits:

- 642 drops the first paragraph about Christmas Coins and changes “use
  these” to “use a Poinsettia” in the decorating request (20068).
- 684 replaces “Spice Shack” with “Milk & Cookie Cafe”. Use the singular
  station label with the desktop font's unaccented `e`. Keep “Milk &
  Cookies Cafe” in 621 and the 2068 conditions, and the friends and
  neighbors references in 673 and 677. Holiday Cheer comes from the apartments.

`toy_instruction` supplies the 22 separate objective cards from the English
conditions or title, flattening bars into spaces. Use `!!DIALOG_BODY_ID2092_TEXT1`
for the placeholder and `!!QUEST_GROW_CRANBERRY_BUSH` for silent 2092111.
2070 makes and collects Cinnamon at the café in place of building the Spice
Shack; 2088 grows and collects two batches of Peanuts at the Seed Store
in place of building the Treat Shop. 2090 adds the café to “Make Peanut
Brittle”. “Collect Reward” refers to service. Episode titles, prize labels
and amounts appear as previews during 2064/2070/2082; earned rights appear
on 626/661/759. Only the controller grants them.

**Reading.** After clock and priority checks, pass `viewport_pointer` via
`game->pointer`, left button edges and a pressed key to `toy_reader_update`.
On true consume the entire frame, even on dismissal. Draw `toy_dialogue_panel`
only for an active reader. Never dispatch its hits to ordinary Story talk.
Use `toy_objective` separately while working. `toy_speak` opens or resumes
`q->reading`, which can be 771 while `q->line` holds a different page.
The opening gesture is discarded. Next/Finish or Enter acknowledges one row;
Skip or Esc acknowledges through this group's last row using fresh tickets.
An interrupted press cannot advance. Call `toy_reader_close` before losing
the window, focus or control of the map; it leaves the unread row intact.
Advance the five-second wait via `toy_quest_step` on unobscured free-map
ticks only. The uninterrupted route has 131 pages. The interrupted trial
shows 771 once in each of two unfinished winters, then crosses expiry after
the confirmed catch on 745 and continues through retirement.

**Portraits for integration.** `toy_speakers` keeps all 21 source icon names.
Pass borrowed `ToyPortraits.pose` textures to replace labeled stand-ins.
Rows below refer to `assets/moves-in/catalog/files.tsv`; keep the original
atlas proportions. No guest requires a home, arrival, reward or new resident.

| Speaker | Source and host slot |
|---|---|
| Patchy and Potty | Reuse Patchy excited 10811, Potty bored 9372 and excited 10034 from the visit. Patchy neutral 11196 at 592/770/771. No visit or chest trigger. |
| Santa | Bind `TOY_SANTA` once for both icons at 595/597/599/601/759/761. Use the entire red sleigh 12273 at 229:209 with the name Santa. |
| Stan, Fran, Male Elf | `Art.stan_figure` (9106) for all 19 Stan pages. Lend Fran's dialogue and the angry worker's portrait render targets for the missing references (16 pages and 668); the panel flips and resolves these two. |
| Mr. Krabs | Stern 12737 at 645/655; share moneygrubbing 10217 at 656 with Halloween and the Navy opening. |
| Citizen, Judy, Bill | Generic happy 11850 at 661/666 regardless of Dave or Tyler. Existing mad faces 9087 and 13001 at 678/680 and 692/695 even without their houses. |
| SpongeBob | Only 10874 at 702/706/722/727 follows `resident_picture` and `picture_frame`. Reuse happy 9070, quizzical 11636 and mad 10482 from the mood sheet. Supply determined 11110. Use quizzical for missing `spongebob_jerktonium.png` at 672/732. |
| Mecha SpongeBob | Only 745. Lend `MechaSpongeBobPortrait.png` (14331, 234:212) for missing `MechaSpongeBob_Dialog_Origin.png`. |

### Toy Factory panels · combined trial (HEX-791)

`src/ui/toy_panels.{h,c}`, `tests/toy_panels_test.c`, `CMakeLists.txt`.
Run `ctest -R '^toy_panels$' --output-on-failure` in a silent build with a
disposable save path. `./toy_panels_test --trace` writes a TSV of page,
order, objective and callback events. `./toy_panels_test --pictures DIR`
writes paired hidden renders to an existing directory. Only the test target
links this host. It keeps the reader's labeled stand-ins and uses in-memory
quests, with no Toy save fields or live Story entry point.

1. Keep a zeroed `ToyPanels` beside `ToyQuests`. Pass each unscaled interval
   once to `toy_panels_step` before changing the calendar. The kitchen runs
   at 1× even in a 20× town. Only the free map counts toward the 150 ticks
   between exchanges. While waiting, the town shows the time remaining.
2. After calendar and eligibility changes call `toy_panels_update` once per
   frame with a viewport, screen pixel, focus, left-button edges and a pressed
   key. Forward only `TOY_MAP_INPUT` to the map and `TOY_OTHER_INPUT` to
   earlier dialogue. `priority` and `season_untold` suspend the trial even
   mid-page. Report external target or reservation changes with
   `toy_panels_interrupt`. Use `toy_panels_close` on window close or load.
   The next opening resumes the unread page and discards the opening gesture.
3. Draw `toy_panels_draw` over the town. **Listen**, **To town**, X or Esc
   leave the menu; a queued exchange opens on a subsequent free frame. After
   a delivery the receipt stays visible until the player acts. On the silent
   bush objective (2092111), return to town to read the instructions, then
   reopen **Holiday kitchen**. Plant and Restore request separate map
   confirmations via `ToyDispatch.reply`. At the doll, **Finish orders**
   leads to remaining work before the approach.

Each 640×360 and 1280×720 route at 1× and 20× uses the manual menu and
reader for all 22 goals, 25 exchanges and 132 pages. Site confirmations,
visitor handoffs and chase evidence use controller callbacks. Seed 165
keeps the unpaid 28th Brittle delivery and ready Salt over expiry; 192
retains 661 under 771 and needs 33 deliveries; 74 renews after the final
tap and needs 26. All learn eleven recipes and retire after a second expiry
on 745. The test straddles the last tick of Chestnuts on 654, Cranberries
on 692 and Salt on 705 (Next and Skip) and 708 (Finish). `toy_ack` checks
the current row, revision and serial. Focus loss, resizing, leaving the
button and a changed page still cancel the press. A pickup still checks
readiness even when a different station has just finished.

**Grouped confirmations · provisional join (HEX-791).** Run
`ctest -R '^toy_confirmations$' --output-on-failure` or use
`./toy_panels_test --confirmations` with `--trace` or `--pictures DIR`.
The original `toy_panels` routes remain separate. The same hidden host now
compares manual and quick play from admission through retirement at both
sizes and speeds. The paired trace adds `method`, cumulative kitchen start
fees, accepted menu clicks, stock and station timers. The test compares
the whole holiday kitchen, clock, goals and balances after each step.

- Row 687 follows the first Brittle. A held press over the confirmation
  strip at free-map tick 149 and a release plus Esc at tick 150 cannot skip
  the opening page. Each quick step gets a second click. Salt ripening
  during an unchanged exit, tab or recipe selection preserves navigation;
  purchases, pickups and grouped steps still require matching readiness.
- Seed 165: 28 deliveries, 748 coins for repeats. The guaranteed last card
  omits the next Peanuts. The trial fills the wallet to `INT_MAX−82`;
  the unpaid Fudge and a new Salt batch survive 771. Restore the café,
  collect Salt and Retry once. Seed 4: 25 deliveries, 672 coins for repeats.
  Expiry interrupts the 8-coin choice before it spends. Renew and confirm
  again. Hot Chocolate wins early; take the spare Peanuts in Finish orders.
- Both routes reach silent 2092111, collect berries, open 692 via Listen
  and finish the final Salt before the doll. At retirement the only stock
  is Chestnuts/Cranberries/Salt/Peanuts: **3/4/2/0** and **4/4/1/1**
  respectively. Gross kitchen fees are 908 and 822 coins, including 140
  through the first order, the final Salt and, for 165, the recovery Salt.
  Site purchases and ordinary town production are separate.

### Infinity City · Story land and engineering checks

**City after Full house (HEX-586, HEX-592):** `src/core/expansion.{c,h}`
derives each chain's allowance from the permanent occupied homes and cumulative
civilian meal counts. Both survive moves and reloads; no duplicate save counter
is needed. `src/core/demand.{c,h}` shares a single scan between the dish totals
and named diners. `shop_demand` adds waiting and assigned orders across all
dishes from the selected producer, using the active filter before pagination.
The Expansion title includes the Story population above the two civilian goals.
`src/city_menu.{c,h}`, `src/ui/{city,level,neighborhood,menus}.c`,
`src/ui/widgets.h`, `src/{game.h,story.c,editor.c,platform/input.c}` route
Build and Town progress to the City pages. `tests/{city_menu,expansion,demand}_test.c`,
`CMakeLists.txt`, `packaging/controls.txt` cover thresholds, stock, scrolling
and navigation. The Assigned filter lists civilians walking to stocked counters.

**Krusty Krab 2 (HEX-576, HEX-577, HEX-579, HEX-586, HEX-590, HEX-592):**

| What to find | Path | Context |
|---|---|---|
| Paid sites, production and saved addresses | `src/core/{branches.h,branches.c,branch_jobs.c,production.h,production.c,day.h,day.c,day_save.c,city.c,city_internal.h,city_save.c,housing.c,house_walk.c,demand.c,work.c}` | City owns the extra address. The original jobs stay in Story. The new grill receives two local slots and its own boost. Both use the same recipe book, tier and pantry. `city_street_step` and `city_houses_away` advance branches before earlier work changes its deadlines. |
| Restaurant interaction | `src/{game.h,editor.h,editor.c,restaurant.c,city_menu.c,story.c,platform/input.c,platform/loop.c}`, `src/ui/{widgets.h,widgets.c,activities.c,city.c,menus.c,museum.c,pickups.c,production.c,recipes.c,story.c}` | Expansion offers the second grill at five occupied homes and twenty civilian meals. Locate in City → Locations. The permanent building ID and job ordinal identify each pickup. The preview and the confirmation both check the selected lot. |
| Number and opening ribbon | `assets/desktop/grill-marquee.{aseprite,png}`, `src/render/{art.h,sprites.c,homes.h,homes.c,town.c,lighting.c,shadows.c,walk.c,landscape.c}` | The supplied `assets/moves-in/characters/mr-krabs/frames/building/{KrustyKrab,KrustyKrab_producing}.png` stay intact. Export the entire transparent 1364×1092 canvas. Each 682×546 column uses forward lettering for even or odd facing. Draw the upper row for the illuminated 2 and the lower row until the first opening acknowledgment. |
| Address and gameplay checks | `tests/{branch_jobs,branches,branch_save,branch_render,passport}_test.c`, `CMakeLists.txt`, `packaging/controls.txt` | Check a free move across the boundary, separate boosts, shared upgrade, split jobs, Patrick's arrival, save recovery and the once-only opening. |

**KelpShake 2 (HEX-591):** At ten occupied homes and fifty civilian meals,
`src/core/{expansion,branches,branch_jobs,work,day_save,city_save}.c` and
`src/core/{day,branches}.h` support two blenders per address, one shared harvest
history and one builder. `src/{game.h,restaurant.c,city_menu.c,story.c}` and
`src/ui/{activities,city,menus,pickups,production,recipes}.c` select the chain
before placement and the permanent address after purchase. `src/platform/loop.c`,
`src/editor.h`, `src/restaurant.c` and `tests/station_audio_test.c` handle the
opening message and the usual order-ready cue for live branch pickups.
`restaurant_order_pause` adds quiet after each "Order up!" once a town has more
than `STORY_JOBS` work slots: .3 seconds per extra slot, up to a minute (HEX-78).
Openings always ring.
`src/render/{homes.h,town.c,lighting.c,walk.c}`
use `assets/desktop/{kelpshake,kelpshake-rear}.png` with upright numbers and
two local activity lights. Check Patrick, map pickups and navigation in
`tests/{passport,branch_render}_test.c`; see `tests/{branches,branch_jobs,shake_branch_save}_test.c`
and `CMakeLists.txt` for purchase order, job accounting and save checks.
`docs/progression.html` and `packaging/controls.txt` describe the unlock.

**Bakery 2 and Barg'N-Mart 2 (HEX-594, HEX-586, HEX-592):** At 15 occupied
homes and 100 civilian meals, open City → Expansion. Bakery 2 is on page one
(2,000 coins, one production minute, three ovens). Barg'N-Mart 2 is on page
two (2,500 coins, two production minutes, two fruit slots). Each needs its
original open. Both can be built before buying another restaurant. The two
markets share specials, quantities and refresh time. Baking Croutons at
either Bakery counts toward the next lesson. Only a delivery to the named
resident teaches the recipe.

| What to find | Path | Checks |
|---|---|---|
| Sites and production | `src/core/{branches.h,branches.c,branch_jobs.c,work.c,day.h,day_save.c,orchard.c,market.c}` | Slot counts, Patrick, auto-opening, shared upgrades, local boosts. Use `city_harvest_tree` for the whole fruit batch against storage from both markets. Lemons and limes still come from trees. |
| Numbered locations and controls | `src/{game.h,restaurant.c,city_menu.c,story.c,platform/loop.c}`, `src/ui/{city,menus,activities,pickups,production,recipes}.c`, `src/render/{town.c,homes.h,lighting.c,walk.c}` | The existing shop art carries upright number plates. Locations keeps pairs on the same page. Confirm the last special at one shop, then check the other. |
| Counter addresses and saves | `src/core/{counter.h,counter.c,city_route.c,city_save.c}`, `tests/{branch_save,shake_branch_save,counter_save,branches,branch_render,city_menu,demand,passport,station_audio}_test.c` | Migrate both purchase orders, resume Patrick and local queues, and serve Toast or Banana Banana Bread at either Bakery. `docs/progression.html` and `packaging/controls.txt` cover play. |

**Juice Bar 2 and Ice Cream Shop 2 (HEX-594, HEX-592):** With 15 occupied
homes and 100 civilian meals, open City → Expansion. Page one offers Juice
Bar 2 (3,000 coins, two presses). Page two offers Ice Cream Shop 2 (6,500
coins, one freezer). Each original must be open. Either new shop takes
five production minutes and opens automatically. Buy up to six additional
freezers at each shop for 25 jelly apiece. Patrick's Secret ice cream job
still uses his Rock and a single cooldown.

| What to find | Path | Checks |
|---|---|---|
| Extra presses and freezers | `src/core/{day.h,branches.h,branches.c,branch_jobs.c,city_save.c}`, `src/{game.h,restaurant.c,story.c}`, `src/ui/{menus,production,recipes}.c` | Use `branch_slots` for starting capacity and the address's `slots` for owned capacity. Recheck the shop and count on purchase. Include all working freezers in stock limits. |
| Addresses and customers | `src/core/{counter.h,counter.c}`, `src/city_menu.c`, `src/ui/{city,counter,housing,wishes}.c`, `src/render/{town.c,homes.h,lighting.c}` | Juice and ice cream counters join service when Krusty Krab 2 or KelpShake 2 opens. Only numbered pairs display the original's 1. Follow either customer and compare both shops' jobs in Locations. |
| Capacity and task journal | `src/ui/{level,tasks}.c`, `src/ui/widgets.h`, `src/restaurant.c`, `tests/{discovery,requests,passport}_test.c` | Count slots across both grills and bakeries. Bakery guidance and Lunch for Two follow a ready or earlier batch and can find space at a second shop. Recheck the site and price before using jelly to finish a branch. |
| Checks and player directions | `tests/{branches,branch_render,counter_save,demand,discovery,level,passport,city_menu,station_audio}_test.c`, `docs/progression.html`, `packaging/controls.txt` | Test independent purchases, wrong-shop and stale confirmations, moves, Boost and Upgrade, the seventh freezer, Patrick's single reward and simultaneous pickups. |

**Flower Shop 2 and Perfume Shop 2 (HEX-594, HEX-592):** At 15 occupied
homes and 100 civilian meals, every chain in City → Expansion can have
two locations. On page two, Flower Shop 2 costs 7,000 coins and Perfume
Shop 2 costs 10,000. Each needs its own original open and takes five
production minutes. Each starts with one slot and can buy six more for
25 jelly each. All gift shops share up to 72 pots. Each product keeps
one recipient, cooldown and Passport history. Gifts stay on the Gifts
tray and never count as civilian meals. After Full house, Build → Gifts
lists additional addresses below the originals. Find or move an owned
shop, including one still under construction. For an unpurchased location,
open its Expansion page and use Back to return to Gifts.

| What to find | Path | Checks |
|---|---|---|
| Sites, production and saved gifts | `src/core/{branches.h,branches.c,branch_jobs.c,day.h,gifts.c,city_save.c}`, `tests/{branches,counter_save}_test.c` | Open the second Flower Shop before placing a pot. Verify that only a town with a pot can have a paid bouquet job. Preserve the slots at each shop and the two shared gift histories. |
| Navigation and gift controls | `src/{game.h,story.c,restaurant.c,city_menu.c,platform/input.c}`, `src/ui/{city,menus,neighborhood,production,recipes,tasks,wishes}.c`, `src/ui/widgets.h` | Build → Gifts links to each branch by address. Manage pots returns to the selected address. `ui_producer_target` locates the next pickup or available shop. Add slot checks the shop and count. A changed finish price cancels the payment. |
| Address signs and pickup bubbles | `src/render/{town.c,homes.h,lighting.c}`, `src/pickups.h`, `src/ui/{pickups,activities}.c`, `tests/{branch_render,pantry}_test.c` | Four Flower Shop facings and two Perfume Shop facings. Seven slots use rows of four and three. Crowded pickups use a compact grid with staggered rows if needed. Check 424, 456, 498, 530, 572, 604, 646, 678, 720, 752, 794, 826, 868, 900, 942 and 947 pickups with an activity open and the last menu row before and after the discovery banner fades. |
| Walkthroughs and controls | `tests/{city_menu,gifts,passport,station_audio}_test.c`, `docs/progression.html`, `packaging/controls.txt` | Check the two shop pairs in either order. Retrieve gifts, give them to their named recipients and verify the single reward and cooldown for each. |

**Crowded activity rewards (HEX-593):** `src/ui/{activities,pickups}.c`,
`tests/{activities,pantry}_test.c`. Leave the pickup grid in place. If there is no room
near an on-screen worker, draw the reward or timer between Speed and Finds.
Frame the worker's face in the reward bubble. Alternate row directions and
center shorter rows to limit movement as residents enter and leave the view.
Reserve ground finds, the discovery banner and the pinned activity menu.
Check all five workers with ripe trees, full fruit storage and up to
947 pickups. Slide the staggered grid a few pixels if a shop sign or menu
would hide a clearing reward. If that still leaves a shortage, reduce the
gap between rows and columns and try shifting the tightest grid too
(`shift_grid`). Skip square grids too small even without obstacles. Check each grid row
against nearby signs and controls. When no grid fits, `packed_cells`
sweeps from left to right, fitting circles into gaps between signs. If
both sweeps fall short, `gap_cells` follows the curved edges of the
clearance around signs and fills narrow gaps first. If that still leaves a
shortage, reserve just the painted 36-unit plate for single digits. Retain
full clearance for the shake porthole, marquee and longer numbers.
`use_margins` includes the spare space below the top rail and above the
journal. If all sweeps still fall short, `above_rail` fits only the missing
targets above the rail, leaving the level alert clear even when hidden.
If the centered row is too short, pack that row from the left with at
least 20.125 units between centers. Only then can `beside_build` use the
last column beyond the Build button and its label. If needed, `rail_gaps`
and `lower_gaps` use the spaces between the fixed controls. `beside_toast`
fills from the ends of the message strip, keeping the center clear for
Follow. If signs split those rows, `fit_banners` retries the sweep with
the fitted message in place. Only if still short, fit the temporary
recipe notice into 352×72 at the same bottom edge. `last_gaps` checks
twelve more spaces around the fixed controls. These steps, from
`packed_cells` on, are in `retry_street`; it stops at the first that fits.
Before trying them, `close_up` checks whether full spacing can hold every
reward at all: with both notices fitted, the plates of single digits
narrowed and every rim position used. If not, it skips `retry_street` and
moves the street closer together until all fit, a quarter unit at a time.
Each step gets up to three sweeps. Their results differ by a few rewards,
which can decide a step. Hit circles in the street shrink with the spacing;
the rim keeps full circles and signs keep their full clearance. Never drop
a reward instead. `closed_street` checks this with more rewards than any
town can have. `panned_harvest` replays a pan with 31 shops moved, where
full spacing leaves out up to six stars, and one with 33 ripe plots, where
it just fits. A pan lays out the street on every frame: about 4 ms with
942 rewards, so keep each step cheap.
`pickup_layout` passes both choices through `PickupHud` and `story_hud` to
`fitted_toast` and `discovery` in `src/ui/{widgets.h,story.c,menus.c}`. The activity menu
stays pinned; `panned_menu` replays a 646-pickup pan with ten moved shops.
The targets stay in place as messages appear and fade. `edge_clearance`
checks the hit circles, hover art and label bounds. `crowded_edges` checks
four pinned menu positions after moving Flower Shop 6 and turning nearby signs.
`turned_signs` and `sand_pickups` replay earlier streets with 530, 572 and
604 rewards, including all sixteen clearing stars.
Keep the edges of the tray, visible signs, Build and the worker strip
between Speed and Finds free. The Gifts button is three units wider than
the tray on each side. Keep hit circles disjoint. At 640×360 they are ten
physical pixels across wherever full spacing fits, and at least nine in
the fullest towns found so far.
Use the same layout for drawing and hit testing. Both sweeps group
32 scanlines at a time. `scan_bands` indexes reservations in 16-unit
columns. A fifth overlapping reservation switches that column to the full
band list. Both lists keep the original order of signs. `gap_cells` computes
circle offsets once per sweep and updates the best row in each affected
band, including the rows immediately above and below the circle. Keep the
first tie and repeat the original comparison when rounding can affect the
six-unit bonus. `sweep_edges` in `tests/pantry_test.c` compares placement
against a full scan in both directions.
`place_cached` reuses the last centers, radii and both banner sizes on the UI thread
when the viewport, reservations (including edge signs), plate widths and
ordered targets and radii all match. Gather the live reward, action and
source for every call so one town can never supply another town's pickup.
`gather_markers` checks each pot or tree's expected position against its
live coordinates. A mismatch falls back to `day_pot_at` or `day_tree_at`;
`reordered_growers` in `tests/pantry_test.c` swaps records under a cached view.

**City gardens (HEX-593):** `src/core/{expansion,production,day}.{c,h}` keeps
three additional paid plots available at 5/20, six total at 10/50, twelve
at 15/100, 24 at 25/200, 36 at 35/300, 48 at 45/400, 60 at 55/500,
72 at 65/600, 84 at 75/700, 96 at 85/800, 108 at 95/900, 120 at 105/1000 and 132 at 115 occupied
civilian homes and 1,100 civilian meals. With all twelve Story plots the garden can reach 144
without a second shop. Each City plot costs 400 coins and adds ten
spaces per crop when placed.
`day_plot_limit` still governs Story milestones. `city_plot_limit` includes
the additional allowance and `city_plot_price` charges for any earned Story
plots first. Jobs 72–83 belong to plots 13–24 and jobs 84–89 to pots
7–12. Plots 25–48 use jobs 90–113, plots 49–60 use jobs 126–137,
plots 61–72 use jobs 144–155, plots 73–84 use jobs 162–173,
plots 85–96 use jobs 180–191, plots 97–108 use jobs 198–209,
plots 109–120 use jobs 216–227, plots 121–132 use jobs 234–245 and
plots 133–144 use jobs 252–263.
`src/core/production.c` preserves the first 126 jobs in their original runs.
Starting at job 126, each group of 18 holds twelve plots followed by six pots.
`tests/production_test.c` checks both directions against every saved ID.
The array of physical sites stays in purchase order.
The Seed Shop shows up to 24 jobs per page. Show the plot number on the
Plant button only for numbered cards or a single plot. Shift-click a crop to set
the quantity and review the total across the whole garden. `planting_room`
in `src/story.c` counts growing and ripe batches of that ingredient across
all six pages or all pots before showing how much of the new order fits. Shift-collect
skips full stacks and keeps those batches ready. `src/{game.h,editor.c,story.c}` and
`src/ui/{activities,level,menus,neighborhood,production,recipes,tasks}.c`
handle individual plots and Seed Shop quantity, cost and timing.
Shift works across the whole recipe row. In `src/platform/input.c`, ignore
repeated presses near the previous click until clicks pause for half a second.
This keeps a double-click from paying for the order or planting one extra
crop after payment. Changing the quantity or confirming elsewhere on the
button works immediately. The planting review keeps street movement and pickups active through
`src/render/walk.c` and `src/ui/menus.c`.
`src/core/{city_save.c,day_save.c,day_codec.h}` restore all jobs and origins
before validating the layout, then check allowances after reading the homes.
`tests/{day,day_save,production,expansion,city_menu,pantry,passport,shake_branch_save,walk}_test.c` cover old
layouts, new jobs, offline harvesting, mixed purchases and both restaurant
chains. `four_blenders` checks an hour of 12, 14, 18 and 24 kelp plots at 1× and
20× with an eight-kelp buffer and a reload halfway through. See
`packaging/controls.txt` and `docs/progression.html` for play.

**City orchards (HEX-593):** `city_tree_limit` and `city_orchard_capacity`
in `src/core/expansion.{c,h}` check the original market, Story milestones
and the shared 15/100, 25/200, 35/300, 45/400, 55/500, 65/600, 75/700,
85/800, 95/900, 105/1000 and 115/1100 goals. Each adds six trees per kind, up to 72 each and 288 overall.
`city_tree_allowance` gives the total extra spaces for City goals.
`src/core/{day.c,day.h,orchard.c}` keep trees in purchase order.
`src/core/{branch_jobs.c,production.c,production.h}` apply the same fruit
limit to every market and to each whole harvest. `src/{game.h,story.c}` and
`src/ui/{city,neighborhood,recipes,story}.c` cover purchases, the City shortcut,
ripe counts and recipe details. For lemons and limes, `story_product_fits`
uses the actual ripe yield to warn about space. Apples and oranges still
have two-fruit market orders. Check `tests/{orchard,orchard_story,expansion,city_menu,passport,pantry,counter_save,day_save,shake_branch_save}_test.c`
for placement, storage, offline growth and cross-version validation.

**City flower pots (HEX-593):** `city_pot_allowance` in `src/core/expansion.{c,h}`
grants six more paid pot spaces at each of 15/100, 25/200, 35/300, 45/400,
55/500, 65/600, 75/700, 85/800, 95/900, 105/1000 and 115/1100.
`city_pot_limit` requires the original Flower Shop. Place the six free
pots first. Each later pot costs 400 coins. Every new pot earns 5 XP.
`src/core/{day,production}.{c,h}` and `src/core/city.c` keep pots 1–6 in
lots 44–49 (jobs 52–57), 7–12 in lots 57–62 (jobs 84–89), 13–24 in
lots 63–74 (jobs 114–125), 25–30 in lots 75–80 (jobs 138–143),
31–36 in lots 81–86 (jobs 156–161), 37–42 in lots 87–92 (jobs 174–179),
43–48 in lots 93–98 (jobs 192–197), 49–54 in lots 99–104 (jobs 210–215),
55–60 in lots 105–110 (jobs 228–233), 61–66 in lots 111–116 (jobs 246–251)
and 67–72 in lots 117–122 (jobs 264–269).
Use `pot_lot`, `day_pot_at` and `job_slot(POTS,ordinal)` to skip Anchor House,
Jail, the last five homes, gift shops and gardens.
The first pot holds 40 of each ingredient in the pantry. Each later pot
adds ten spaces. With 42 or more pots, the pantry can hold the 441 Flowers
and 126 Cup Coral needed to start 63 bouquets and 63 perfumes at once.
With 48 or more pots, all ten pairs can start 70 of each gift together
using 490 Flowers and 140 Cup Coral.
`src/{game.h,story.c}`, `src/render/town.c` and
`src/ui/{activities,city,level,menus,neighborhood,pickups,production,recipes,story}.c`
handle offers, batch planting, numbered pot jobs and returning to the
selected shop. Pots 25–30 keep their three rows of ten. For 31–36 pots
use three rows of eleven or twelve. Starting at pot 37, Manage pots
shows page tabs. Pots 49–72 are on the third page. Shift actions reach all pages.
The recipe book and pantry use `story_pot_target` to
find the requested harvest or an available pot.
`tests/{day,expansion,production,branches,gifts,city_menu,passport,pantry,counter_save,shake_branch_save,signed_day,day_save}_test.c`
cover payments, mixed harvests, plant timers, shop addresses and saves.
All six garden pages and three pot pages are now full. Before adding plot 145
or pot 73, make room for another tab in `garden_tabs`. A static assert in
`src/ui/production.c` stops the build until then. `pot_seams` and `pot_flips`
are multiword masks with bit 0 for pot 7 and room for 192 paid pots. The 64-bit
`lot_flips`, `lot_backs` and `seam_lots` cover only lots before
`FIRST_CITY_POT` and have room for six more of those.

The first land purchase upgrades that slot to `BBC2`. Saving a Story
footprint outside the original square upgrades it to `BBC3`. A first
civilian house requires `BBC4`, even on the original sand. Loading a town
with occupied homes initializes wishes; the next save uses at least `BBC5`.
The first purchase that needs a stored look ID upgrades the town to `BBC6`.
Buying Krusty Krab 2 upgrades it to `BBC7`. After the home count comes a
64-bit branch count. After the look bytes comes a 100-byte record per shop,
including seven job positions and the opening or builder state. The original
Story image keeps its own builder indices. Earlier builds cannot open `BBC7`.
Buying KelpShake 2 uses `BBC8`, with one or two records in purchase order.
The station identifies the shop Patrick is helping. A grill alone keeps `BBC7`.
The first paid City plot uses `BBC9`. The branch count can be zero. After
the counts come four bytes for the number of paid City plots and six
16-byte records for plots 13–18 (signed x, y, crop and remaining ticks).
Back up the town before switching builds. The earliest readers for `BBC6`,
`BBC7`, `BBC8`, `BBC9` and `BBCA` are Waves 26, 31, 34, 35 and 36 respectively.
Wave 20 cannot read `BBC3`, Wave 23 cannot read `BBC4` and Wave 24 cannot
read `BBC5` or the new Fred name index in a construction-only `BBC4`.
Existing towns that use none of these features retain their Story formats.
No separate land executable is required.

**Personal Kelp Shake tastings (HEX-591):** After Dave first turns green,
`src/core/{housing.h,civilian_wishes.c}` allows spare drinks in civilian
wishes. `src/core/city_save.c` writes `BBCA` when a civilian requests or
has consumed a shake. It allows a zero paid-plot count and appends three
32-bit fields per home after the branches: lifetime drinks, tasting ticks,
fur ticks. Validate the sum against collected drinks less named servings
and stock. Story retains its own named counters and one gift.
`src/render/{civilian.h,civilian.c,fur.c,homes.c}` applies the effect to
the current animation frame using the mouth position and `assets/desktop/kelp-shake.png`.
`src/ui/{housing,city,menus,production,tasks}.c` and `src/restaurant.c` show timers,
eligibility and the next pickup. See `tests/{civilian_wishes,civilian_meal,shake_branch_save,passport}_test.c`,
`docs/progression.html` and `packaging/controls.txt`. Run `civilian_meal_test --render`
to check the straw against all 53 mouths in both directions.

**Civilian counters (HEX-589, HEX-592):** Open any extra Krusty Krab or KelpShake to
enable four optional spaces at each open Krusty Krab, Bakery, Juice Bar
and Ice Cream Shop. KelpShake counters also require Dave's first
transformation. The player chooses prepared meals and quantities.
Stocking moves each serving out of `Kitchen.stock`,
which always means free stock. Counter meals still occupy storage. A
withdrawal returns the serving, taking unclaimed food first. Named Story
orders have priority when stocking. A manual delivery can use a separate
serving and release the customer's claim.

| What to find | Path | Checks |
|---|---|---|
| Stocking and delivery | `src/core/{counter.h,counter.c,city_internal.h,civilian_wishes.c,branch_jobs.c,work.c,day.h,market.c}` | Only finished meals accepted by the selected shop. Include held portions in collection, discards, contest rewards, market Toast, Patrick's stash and committed kelp. Recheck the wish and credit the same reward once, at arrival. |
| Live trips | `src/core/{counter_walk,city_route,house_walk}.c`, `src/platform/loop.c` | Match by waiting time, travel distance and permanent identity. Check for an entrance at every hop. Keep the wish clock running. No pickup while away. |
| Player controls | `src/{game.h,editor.h,editor.c,restaurant.c,story.c}`, `src/ui/{counter.c,widgets.h,menus.c,production.c,recipes.c,story.c,work.c}`, `src/platform/input.c`, `src/render/walk.c` | Counter → Stock or Withdraw → quantity → confirm. Check the original and selected branch independently. |
| Customer tracking | `src/core/demand.{c,h}`, `src/city_menu.c`, `src/ui/{city,housing,wishes}.c` | City → Live wishes → Assigned. Follow the actual fish across a parcel boundary. Show held and free quantities and the destination. |
| Persistence and tests | `src/core/{city.h,city_save.c}`, `tests/{counter_save,branches,city_menu,demand,passport}_test.c`, `CMakeLists.txt`, `packaging/controls.txt`, `docs/progression.html` | Save and reload a tick before pickup, move a restaurant, withdraw, try a stale confirmation and serve by hand while the diner walks. |

`BBCB` requires Wave 37 or newer. It includes the `BBCA` fields followed by
eight 20-byte records in grill and slot order: a food index (zero means
empty), fish ID and offer serial. Unassigned meals have zero IDs. Routes
resume from the household's saved cell and stride. `BBCC` requires Wave 38:
if another shop holds food, the counter section includes both grills, both
KelpShakes, the Juice Bar, Ice Cream Shop and Bakery, in that order. `BBCC`
also covers a stocked original grill before Krusty Krab 2 has opened. The
four spaces at each address keep their positions. Emptying the counters
restores the earliest format that can hold the town. For towns with a second
restaurant, compare the last loaded or saved slot checksum before replacing an
existing City file, including after withdrawing the last meal.

Buying Bakery 2 or Barg'N-Mart 2 requires `BBCD` (Wave 39). Keep the
100-byte branch records in purchase order. After the tasting records,
write a 32-bit count of stocked counters. Each has a 64-bit building ID
and four 20-byte portions, in counter index order. Skip empty counters and
reject unknown, duplicate or out-of-order addresses. The previous seven
counter indices and `BBCB` / `BBCC` layouts stay fixed for earlier saves.

Buying Juice Bar 2 or Ice Cream Shop 2 uses `BBCE` (Wave 40) with the
same layout as `BBCD`. The second freezer shop's purchased capacity is
the slot count in its 100-byte record. Story retains the first shop's
extra freezer count. Reject a replacement that loses a paid freezer at
either location. After the Bakery 2 counter come Juice Bar 2 and Ice
Cream Shop 2 in the address order used for stocked counters.

Buying Flower Shop 2 or Perfume Shop 2 uses `BBCF` (Wave 41). Both use
the branch record's local slot count. The Story image keeps both sets of
gift recipients, delivery counts, cooldowns and original slot upgrades.
Neither gift shop adds a food counter. Earlier towns keep their formats.

The seventh paid City plot requires `BBCG` (Wave 42), even if not all
twelve Story plots have been earned. Keep `BBC9` through `BBCF` at six
16-byte garden records. `BBCG` stores one record per paid City plot
after the count. These cover physical plots 13 onward, with unused entries
empty until outstanding Story purchases fill the gaps. A move onto
(-1, -1) sets the corresponding plot mask bit. With paid City plots,
an intervening save also blocks stale replacements in towns without branches.

The seventh tree of any one kind requires `BBCH` (Wave 43), even if
the orchard still fits in the original 24 records. `src/core/{day_codec.h,day_save.c,city_save.c}`
leave `BBDT` and every earlier City layout intact. `BBCH` uses one garden
record per paid City plot, including zero when none were bought, then a
32-bit total tree count and one 20-byte record for each tree from 25 on
(kind, signed x and y, remaining ticks, yield). Restore these before checking
the Story layout, then verify the unlock against the loaded households.
The tree kind marks presence, so (-1, -1) needs no separate mask.
For both plain Story and City slots, `src/core/{city_internal.h,city_save.c}`
track the checksum read from disk or returned after a successful save.
If either copy has a tree, an intervening save blocks the older session
from replacing it. This also applies when a town first buys outer land.
`tests/{outer_save,shake_branch_save}_test.c` cover both formats and the
transition between them.

The seventh flower pot requires `BBCI` (Wave 44). The original six stay
in the `BBE7` section. `src/core/{city_save.c,day_save.c,day_codec.h}`
write one record per paid garden plot, followed by the `BBCH` orchard
section (zero count unless a kind exceeds six), then a 32-bit paid pot
count from one to six. Each 20-byte pot record stores signed x and y,
facing, crop and remaining ticks. The existing lot mask distinguishes
(-1, -1) from an absent pot. A stale save cannot replace a pot placement,
move or harvest, including in Story before the first paid pot.

**Expansion calculations (HEX-593, HEX-594):** `city_earned_growers` in
`src/core/expansion.{c,h}` returns the extra plots, trees and pots earned
from civilian progress. Only the live allowance queries cap these totals
at the current layout limits. `tests/expansion_test.c` checks both values
past 35/300 and at maximum progress. `src/core/{branches,branch_jobs}.c`
validates consecutive purchases within each chain, including unfinished
sites. `src/city_menu.c` groups addresses into four-row pages, keeping
their purchase indices and opening the first page of the selected chain.
`src/core/counter.c` preserves IDs 1–10 and assigns the rest in blocks of
five. Check all names, IDs and stock totals in `tests/counter_mapping_test.c`.

**Third through twelfth locations (HEX-586, HEX-592, HEX-594):** At 25 occupied
civilian homes and 200 civilian meals, each eligible chain can have three
locations. At 35 homes and 300 meals, each can have four. At 45 homes and
400 meals, each can have five. At 55 homes and 500 meals, each can have
six. At 65 homes and 600 meals, each can have seven. At 75 homes and
700 meals, each can have eight. At 85 homes and 800 meals, each can
have nine. At 95 homes and 900 meals, each can have ten. At 105 homes and
1,000 meals, each can have eleven. At 115 homes and 1,100 meals, each can
have twelve (96 addresses in all). Compare numbers 9–12 on the third
Locations page. Build → Gifts lists numbers 11 and 12 on the
fourth page of each column. Open the original
and buy the other locations in order within that chain. Sites count, so
two purchases can overlap if both workers are free. Each address uses
the second shop's price, duration and starting capacity. Only Krusty Krab 2
has the illuminated marquee and Grand Opening. Numbers 3–12 have upright
plates and open automatically. The 125/1,200 milestone is a preview.
With eight kelp in reserve and immediate harvesting, twenty kelp plots
can supply all six base-speed blenders for 120 shakes per production hour.
Eight blenders consume 320 kelp per production hour at base speed.
Start with 27 ripe plots and ten extra kelp, or 28 plots and eight extra.
Replant immediately for 160 shakes per hour. At 27 plots, eight extra kelp
leave one blender idle for a minute before the second harvest. Ten blenders
can make 200 shakes per production hour. Start with 34 ripe plots and 12
kelp in reserve, then cycle through 33, 33 and 34 plots at each harvest.
Twelve base-speed blenders can make 240 shakes per production hour. Start
with 40 ripe plots and 16 kelp in reserve. Replant immediately. Without a
reserve, start with 48 ripe plots and repeat 36, 36, 48. A full pantry
holds five batches of 12 shakes, including any held at counters.
Fourteen blenders can make 280 shakes per production hour. Start with 47
ripe plots and 18 kelp in reserve, then replant 47, 46 and 47 in rotation.
Without a reserve, start with 56 ripe plots and replant 42, 42 and 56.
Sixteen blenders can make 320 shakes per production hour. Start with 54
ripe plots and 20 kelp in reserve, then replant 53, 53 and 54 in rotation.
Without a reserve, start with 64 ripe plots and replant 48, 48 and 64.
Eighteen blenders can make 360 shakes per hour with 60 ripe plots and 24
kelp in reserve. Twenty blenders can make 400 with 67 ripe plots and 26
kelp in reserve. Replant 67, 66 and 67 in rotation. Without a reserve,
start with 80 ripe plots and replant 60, 60 and 80.
Twenty-two blenders can make 440 with 74 ripe plots and 28 kelp in
reserve. Replant 73, 73 and 74 in rotation. Without a reserve, start
with 88 ripe plots and replant 66, 66 and 88.
Twenty-four blenders can make 480 with 80 ripe plots and 32 kelp in
reserve. Replant 80 after each harvest. Without a reserve, start with
96 ripe plots and replant 72, 72 and 96.
Harvest before restarting the blenders when timers coincide.

| What | Paths | Checks |
|---|---|---|
| Ownership, work and production | `src/core/{branches.c,branches.h,branch_jobs.c,work.c,day.h,city_save.c}`, `tests/{branches,branch_jobs,counter_save}_test.c` | Look up a sibling with `city_numbered`, retain its permanent ID. `branch_target` and `branch_site_bit` use the station and address number. Move, finish and reload one site while Patrick is working at another. |
| Locations, menus and guidance | `src/{city_menu.c,city_menu.h,editor.c,game.h,restaurant.c,story.c}`, `src/ui/{activities,city,level,menus,neighborhood,production,recipes,story,tasks,wishes}.c`, `tests/{city_menu,passport,station_audio}_test.c` | Show up to four addresses per page and name the next shop when a chain continues. Check Build → Gifts, local purchases, boosts, shared upgrades, blocked pickups, the selected pot return address and stale confirmations. |
| Map and pickups | `src/render/{town.c,lighting.c,homes.c,homes.h,walk.c}`, `src/ui/{widgets.c,widgets.h,pickups.c}`, `src/pickups.h`, `tests/{branch_render,house_render,pantry}_test.c` | Reuse existing shop art. Check placement, signs, all facings, night lighting, hit targets, free moves and full queues across all twelve locations. Production pickups and rent coins use `shop_number_box` to avoid covering numbers. Keep the same roof offset when drawing and picking rent. |
| Counter addresses | `src/core/{counter.h,counter.c,counter_walk.c,demand.c}`, `tests/{civilian_wishes,demand,counter_save}_test.c` | Counters 11–15 belong to the third grill, shake bar, Bakery, Juice Bar and Ice Cream Shop, respectively. IDs 16–20, 21–25, 26–30, 31–35, 36–40, 41–45, 46–50, 51–55 and 56–60 follow the same order for locations four through twelve. All 60 can hold 240 servings in total. |

Buying any third location requires `BBCJ` (Wave 45). Confirming the first
fourth site requires `BBCK` (Wave 46). Both use the same 100-byte branch
records in purchase order with a unique number per chain. The builder flag
applies to one record. The paid pot count may be zero.
Counter records continue to identify permanent addresses. Existing towns
stay on the earliest format that represents their actual purchases.

`BranchSites` in `src/core/day.h` stores one bit per extra shop in 32-bit
words. `src/core/branches.{c,h}` rebuilds it from construction records
on load. The first bit always belongs to Grill 2, regardless of how many
pot lots precede the builder targets. `src/core/{work,day_save}.c` check
the assignment. `src/{game.h,restaurant.c,platform/loop.c}` compare the
before and after sets to queue opening notices. Neither set adds bytes
to the save. See `tests/{branches,station_audio,counter_save}_test.c`.

The thirteenth paid City plot requires `BBCL` (Wave 48), including in a
town still earning the last Story plots. The original layout flags keep
the low 32 plot bits. `BBCL` inserts the high 32 bits immediately after
the 16-byte layout prefix, before the home and branch counts. The mask
identifies an occupied plot at (-1,-1). Each garden record still has
signed x and y, crop and remaining ticks; restore the jobs by plot
ordinal to preserve the paid pot jobs between the two garden ranges.

The thirteenth tree of any one kind requires `BBCM` (Wave 49), even if
the whole orchard still fits in the original 24 tree records. Keep the
`BBCL` layout word even when no extra plots were bought. The rest of the
orchard uses the `BBCH` records through tree 96. The loaded population and
meal totals must support each kind's count before accepting a save.

The thirteenth flower pot requires `BBCN` (Wave 50). Keep the `BBCM`
layout, including the high garden mask and a possibly empty orchard.
The paid pot count now runs from seven to eighteen. Pots 13–24 have
one 20-byte record each, just like pots 7–12. Their presence identifies
(-1,-1) as an occupied cell in a signed town. Rebuild `pot_seams`
and `pot_flips` starting at bit zero for pot 7. In the stored 64-bit lot
mask bits 52–57 always belong to pots 7–12: `day_seam_word` writes them and
`day_decode_city` reads them. Homes added after the Jail take those lot
numbers only in memory and keep their own flags in `BBEE` and `BBEF`.
Paid pots have no construction timer.
`src/core/day.c` and `src/story.c` only use completion bits for lots
before `FIRST_CITY_POT`.

`BBCP` (Wave 54) starts with the first fifth site in any chain. It uses
the `BBCO` layout, including a 36-byte festival header, all zero when
there is no active festival or prize. `BBCO` still requires an active
round or an earned prize. Perfume Shop 5 uses construction bit 31.
Check both states of Patrick's builder assignment, concurrent sites,
all 25 stocked counters and active and completed festivals in
`tests/counter_save_test.c`.

`BBCQ` (Wave 55, HEX-593) keeps the `BBCP` record layout. Use it for
the 37th **paid City plot**, 25th tree of any one kind or 19th paid pot.
A fifth shop and the last Story plots are optional. Physical plot 60
uses bit 56 of `seam_plots`. Pot 30 uses bit 23 of the two
paid pot masks. The on-disk builder state stays with the shop's record:
rebuild its signed target after the last pot lot. Check the three
independent purchases, maximum mixed town, festival and counter service
in `tests/{shake_branch_save,counter_save}_test.c`.

`BBCR` (Wave 56, HEX-581) preserves a pending search for a diner. When a
portion is unclaimed and `counter_retry` is positive, `src/core/city_save.c`
writes the remaining live ticks as a little-endian 32-bit value after the
counter records, before the 36-byte festival header. This can happen as
early as five occupied homes. The header can be empty. A delay above
`SIM_HZ` is invalid. With every portion claimed, the timer has no effect:
return to the earlier format the town needs. Restocking or releasing a
claim resets the delay. Time away leaves it unchanged. See
`src/core/{city_internal.h,counter.c,counter_walk.c}` and `tests/counter_save_test.c`
for wish expiry, pending festivals and stale writes.

`BBCS` (Wave 57, HEX-594) starts with any sixth site. Keep the `BBCR`
layout, including the retry word (zero when idle) and the festival header.
Construction bits 32–39 belong to sixth sites. In `src/restaurant.c`, bind
Move, Send Patrick, Recall Patrick and Open to the selected address. Send
and Recall have opposite signs so repeated clicks cannot reverse a command.
Check both states of Patrick's assignment, two simultaneous sites, all 48
addresses and their 30 counters in `tests/{branches,city_menu,passport,counter_save}_test.c`.

`BBCT` (Wave 58, HEX-593) starts with the 49th **paid City plot**, 31st
tree of a kind or 25th paid pot (pot 31). No optional shop is required.
`src/core/{city_save.c,day_codec.h,day_save.c,day.c}` retain the two
plot words at layout offsets 8 and 16. A third little-endian 32-bit
word at offset 20 holds bits 64–68 for plots 68–72 at (−1,−1). Reject
bits beyond the purchased plots. Restore the last pot's facing and seam
from its record at bit 29 of the paid pot masks.
`src/core/plot_mask.h` handles the in-memory 64-bit words. The saved
plot positions exclude the three opening plots. The temporary planting
selection in `src/{game.h,story.c}` includes them: compare both words
before charging for a batch. Check moves, interrupted orders, stale
confirmations and earlier saves in `tests/{signed_day,shake_branch_save,counter_save,city_menu,passport}_test.c`.

`BBCU` (Wave 59, HEX-594) starts with any seventh site. `src/core/city_save.c`
keeps the `BBCT` layout, including the third plot word, counter delay and
festival header even when zero. Construction bits 40–47 cover seventh
sites. Check the two-worker limit, Patrick's destination, saved servings,
seventh-shop jobs and returns from Manage pots in
`tests/{branches,shake_branch_save,counter_save,city_menu,passport}_test.c`.

`BBCV` (Wave 60, HEX-593) starts with the 61st **paid City plot**, 37th
tree of a kind or 31st paid pot (pot 37). Any one of the three purchases
is enough, including in a town with only the original shops. Keep `BBCU`'s
record layout. Plots 73–84 use bits 69–80 of the plot mask. Pot 42 uses
bit 35 for both facing and placement at (−1,−1). `grower_limits` in
`src/core/city_save.c` supplies the count limits for reading and writing.
Check earlier jobs and addresses, active counter orders, the fourth garden
page and both pot pages in `tests/{counter_save,shake_branch_save,branches,city_menu,passport,pantry}_test.c`.

**Large towns (Wave 61, HEX-581, HEX-593, HEX-594):**
`src/core/{city.c,city_internal.h,city_route.c}` keeps a small parcel cache for
one search. Compare both signed coordinates on every lookup and read live
roads, occupancy and clearing jobs. A purchase can move the parcel array.
`tests/city_route_test.c` covers collisions in each axis. During restoration
and validation, `src/core/{housing,city_save}.c` computes the Story footprint
bounds once per unchanged layout. Still check ownership, roads, scenery and
other occupied cells outside those bounds. See `tests/housing_test.c`.
`src/core/counter_walk.c` sizes its queue from stocked dishes matching
active wishes. Hold the first step of each route as a cardinal offset.
Rank the complete set before moving any diner. If allocation fails, retry
with the same counter order and per-dish limit. Check priority, fenced
entrances and interrupted strides in `tests/civilian_wishes_test.c`.
`src/core/{day.h,day.c,day_save.c}` rebuilds both paid pot masks from the
same saved positions and facings. Unused bits remain invalid.
`src/{city_menu.c,city_menu.h,game.h,story.c,restaurant.c,ui/neighborhood.c}`
keeps Build → Gifts on one page through number 7. From the eighth visible
offer, page each column independently, keeping the original shop above
three numbered rows. Check both columns in `tests/city_menu_test.c`.

`BBCW` (Wave 62, HEX-586, HEX-594) starts when the first eighth shop is
purchased, including a site under construction. `src/core/city_save.c`
keeps the `BBCV` records and grower limits. The eighth sites occupy bits
48–55 in the construction and opening sets. Verify earlier slots, both
workers, all 40 counter addresses and 160 held portions in
`tests/{branches,shake_branch_save,counter_save,city_menu,camera_sim}_test.c`.

`BBCX` (Wave 63, HEX-593) starts with the 73rd **paid City plot**, 43rd
tree of a kind or 37th paid pot (pot 43). Each purchase qualifies on its
own. `src/core/city_save.c` keeps the `BBCW` record layout. Plots 85–96
use bits 81–92 of the plot mask. Pot 48 uses bit 41 for facing and for
placement at (−1,−1). Check both sides of bit 32, the last jobs, full
shops and earlier saves in `tests/{signed_day,shake_branch_save,counter_save,passport}_test.c`.

**Large towns (Wave 64, HEX-581):** `src/core/city_route.c` cycles through
eight priority buckets. A step raises the search priority by at most six.
Keep the original order within ties. Skip a known neighbor that cannot
improve only when the current cell has no street exits to count.
On plain Manhattan routes only one axis changes per hop. Reuse the current
priority modulo eight and keep the full estimate for sand and classic routes.
`src/core/{city.c,city_internal.h}` checks both signed coordinates in a
16×16 parcel cache per search. Local offsets use the owned parcel origin.
`src/story.c` stops scoring a standing spot once its distance or penalties
rule it out. Use `tests/{city_route,camera_sim}_test.c` to compare signed
crossings, a road edit and simultaneous wish expiry in all three views.
`place_cached` in `src/ui/pickups.c` changes placement work only.
Wave 64 keeps the earliest compatible save format, through `BBCX`.

`BBCY` (Wave 65, HEX-586, HEX-594) starts when any chain buys its ninth
location. `src/core/{city_save.c,day.h,counter.c}` keeps the `BBCX` record
layout and grower limits. The last eight sites use bits 56–63 in the
construction and opening sets. Verify both workers, the third Locations
page, all 45 counters and 180 held portions in
`tests/{branches,shake_branch_save,counter_save,city_menu,branch_render,camera_sim}_test.c`.

`BBCZ` (Wave 66, HEX-593) starts with the 85th **paid City plot**, 49th
tree of a kind or 43rd paid pot (pot 49). Each qualifies independently at
85 occupied civilian homes and 800 civilian meals. The ninth shops are optional.
`src/core/city_save.c` adds one little-endian 32-bit word at layout offset 24,
before the home count. It holds plot bits 96–127. Plots 97–108 span bits
93–104, crossing from the third word to the fourth at plot 100. Pot 54 uses
bit 47 in each paid pot mask. Rebuild branch targets from the same shop
records after the 100 lots. Verify the last two words, unowned bits, migration,
all 180 counter portions, simultaneous work and collection after reload in
`tests/{signed_day,shake_branch_save,counter_save,branches,pantry}_test.c`.

`BBCa` (Wave 67, HEX-586, HEX-594) starts with the first tenth site in any
chain. The lowercase `a` is distinct from `BBCA`; reject punctuation and
unknown versions. Keep the `BBCZ` grower limits, 28-byte layout and 100-byte
branch records. Rebuild construction bits 64–71 from the new addresses.
Check both crews, signed coordinates, two-digit signs, counters 46–50,
200 held portions and the 95/900 gate in `src/core/{city_save.c,day.h,counter.c}`
and `tests/{branches,shake_branch_save,counter_save,expansion,city_menu,branch_render,camera_sim}_test.c`.
`src/ui/production.c` uses compact ranges on three-tab planting menus,
singular labels for one pot or plot and extra space for three-digit numbers.

`BBCb` (Wave 68, HEX-593) starts with the 97th **paid City plot**, 55th
tree of a kind or 49th paid pot (pot 55). Each is available independently
at 95 occupied civilian homes and 900 civilian meals, even without a tenth
shop. `src/core/city_save.c` keeps the 28-byte layout. Plots 109–120 use
bits 105–116 in the fourth plot word. Pots 55–60 use paid pot bits 48–53.
Rebuild branch targets after 106 lots: ninth sites use 163–170 and tenth
sites use 171–178. The serialized shop records and counter IDs stay fixed.
Check both sides of each gate, all 234 jobs, signed moves, version selection,
construction, 200 held portions and once-only harvests in
`tests/{expansion,shake_branch_save,counter_save,branches,city_menu,pantry,signed_day}_test.c`.

`BBCc` (Wave 70, HEX-586, HEX-594) starts with the first eleventh site
in any chain at 105 occupied civilian homes and 1,000 civilian meals.
`src/core/{city_save.c,day.h,counter.c}` keeps the `BBCb` grower limits,
28-byte layout and 100-byte branch records. Rebuild construction bits 72–79
and builder targets (179–186 in Wave 70) from the address records. Check signed moves,
both crews, counters 51–55, 220 held portions, two-digit signs, the fourth
Gifts page and the stocked freezer move in
`tests/{branches,branch_jobs,shake_branch_save,counter_save,expansion,city_menu,branch_render,pantry,camera_sim}_test.c`.

`BBCd` (Wave 71, HEX-593) starts with the 109th **paid City plot**, tree 61
of one kind or pot 61 (55 paid). At 105 occupied civilian homes and 1,000
civilian meals all three allowances grow independently of shop purchases.
`src/core/{city_save.c,day_save.c,day_codec.h,plot_mask.h,day.c,day.h}` keeps
the earlier plot words in place and appends a fifth LE32 at layout offset 28.
Plots 121–132 use bits 117–128; reject bits 129–159. In `src/{game.h,story.c}`
compare all three 64-bit words of planting vacancies, including the three
opening plots. Pots 61–66 use paid pot bits 54–59. Eleventh shop targets
moved to 185–192; saved construction addresses stay the same.
`src/core/city.c` keeps tree IDs 768–1023 and lamp IDs 1024–1047, then
assigns trees 257–264 IDs 1056–1063. Town packs all trees before the lamps;
City indexes records in ID order. `src/core/{town.h,grid.c,save.c}` allows
535 Story objects while Sandbox still accepts 512. Check both ID ranges,
all 252 jobs, signed origins, changes across reload and stale planting in
`tests/{core,signed_day,expansion,city_menu,production,pantry,shake_branch_save}_test.c`.

**Large towns (Wave 72, HEX-581):** `src/core/city_route.{c,h}` uses a
176×176 index around the midpoint for weighted trips of at least 14 cells
whose start fits. Expanding a cell on its rim rebuilds the sparse index
in discovery order. Keep the same allocations, route queue and ties.
Only walkable stops belong to the visited set. `src/core/counter_walk.c`
shares step costs within one counter shortlist on an unchanged map. Cells
outside the 288×288 window use the live parcels. Discard the costs before
retrying or serving a winner. `tests/{city_route,branches,camera_sim}_test.c`
cover blocked streets, long detours, allocation failures, road edits and
simultaneous wish expiry. `src/ui/pickups.c` also speeds up sweeps after
the camera or a sign moves. Wave 72 keeps `BBCd`.

`BBCe` (Wave 73, HEX-586, HEX-594) starts with the first twelfth site at
115 occupied civilian homes and 1,100 civilian meals. `src/core/{city_save.c,day.h,counter.c}`
keeps the `BBCd` supplier limits, 32-byte layout and 100-byte branch records.
Rebuild construction bits 80–87 and builder targets (193–200 in Wave 73) from the sites.
Check signed placement, both crews, the last five counters, held servings,
the fourth Gifts page and all 900 rewards before and after reload in
`tests/{branches,shake_branch_save,counter_save,expansion,city_menu,branch_render,pantry,camera_sim}_test.c`.

`BBCf` (Wave 74, HEX-593) starts with the 121st **paid City plot**, tree 67
of one kind or pot 67 (61 paid). At 115 occupied civilian homes and 1,100
civilian meals all three allowances grow, even without a twelfth shop.
`src/core/city_save.c` keeps the 32-byte layout. Plots 133–144 use bits
129–140 in the fifth plot word; reject bits 141–159. Pots 67–72 use paid
pot bits 60–65. Trees 265–288 use City IDs 1064–1087. Rebuild builder
targets after 123 lots: twelfth shops now use 204–211. `src/core/town.h`
allows 896 Story objects (838 in use, 256 of them prizes) while Sandbox
still accepts 512.
Check both sides of each gate, all 270 jobs, signed moves, both purchase
orders against a twelfth shop and once-only harvests in
`tests/{branches,shake_branch_save,counter_save,expansion,city_menu,production,pantry,signed_day,day,camera_sim}_test.c`.

**Boardwalk (HEX-283):** Every City has a strip of six sections from the
start, bought or not. Each is one 9×9 parcel in the same column C, at rows
−1 to 4, numbered 1 to 6 from the north. Column C+1 at rows −2 to 5 and
the parcels (C,−2) and (C,5) are water and shore and are never sold. C is
the first column from 4 on where the town owns none of these 16 parcels.
It is computed when a town is created, imported or loaded, and nothing
the player can buy moves it. Sand that an older version sold there can,
at the next load. The first section stores C in the save for good.

A section needs an earlier land purchase and shares an edge with the
town's land or another section. It costs what the next parcel of sand
would and counts as a purchase. The Land panel calls it “Boardwalk 3 of 6”
and says why a parcel has no price. Planks walk like a road. They take no
asphalt, garden plots or fruit trees (`PLACE_PLANKS`). Everything else
that fits may stand on them, or half on sand. A new section comes with
the supplied debris instead of wild plants. Clear it with the usual jobs,
brush or cake.

Streets run up to the planks of an owned section and end before a locked
one. Locked planks and their debris stay dim at night. Wild plants lie below
everything else, but debris is solid: it stands among buildings and people
in depth order. Nothing grows in the water or on its bank. Farther out, the
water parcels show wild plants that nobody can pick or clear.

| What to find | Path | Context |
|---|---|---|
| Strip, ground and land for sale | `src/core/{boardwalk.h,boardwalk.c,city.h,city.c,city_internal.h,city_route.c,town.h}`, `src/{story.c,render/walk.c,render/encounters.c}` | `city_boardwalk` returns the column, one bit per owned section and their count. `city_ground` is the one source for sand, planks, locked planks and water at a cell; `CityParcel.planks` caches it for `step_cost`. Residents ask `city_street` for asphalt or planks, civilians follow the step cost. `city_quote` prices sand and sections alike. `CityQuote.section` tells them apart and `city_land_status` says why a parcel has no price. |
| Debris | `src/catalog.{h,c}` (`DECK_BUCKET` to `DECK_STACK`, `deck_debris`), `src/core/{boardwalk.c,day.c}`, `src/render/landscape.c`, `tools/boardwalk_layout.py`, `assets/moves-in/shared/frames/debrisdeco/valentines_debris{01..10}.png`, `docs/runtime-assets.tsv` | `Debris.csv` DIDs 2300–2309 and the 118 pieces on `DebrisPlacement.csv` slot DIDs 42–47. `city_root_kind` gives the piece at a cell, on locked sections too, and `city_base_kind` ignores clearing. Run `python3 -I tools/boardwalk_layout.py` with the full local import to check the six maps against the spreadsheets. The maps and the ten kind numbers are part of `BBCg`. `tests/boardwalk_test.c` pins both: update `FIRST_DEBRIS` when a kind goes in front of them, but never after a release with `BBCg`. |
| Panels, placement and roads | `src/ui/{neighborhood,menus}.c`, `src/{editor.c,render/town.c}`, `packaging/controls.txt`, `docs/progression.html` | `boardwalk_section` gives the number in the title. The placement bar names crates or plants in the way. The Roads tool marks planks as blocked and says why. |
| Planks, water and street ends | `src/render/{boardwalk.h,boardwalk.c,ground.h,landscape.c,art.h,sprites.c}`, `src/platform/loop.c`, `assets/moves-in/shared/frames/terrainsheet/boardwalk_{sand,sand2,interior,interior2,water}{,_dark}.png`, `assets/moves-in/shared/frames/terrainsheet/boardwalk_edge_{corner,plain,post,post_sand}.png`, `CMakeLists.txt`, `docs/runtime-assets.tsv` | `boardwalk_state` turns the City's strip into cells. Planks and water draw between the landscape and its scenery. Geometry is built once per parcel column. Every motion of the water turns a whole number of times per hour, where its clock wraps. The supplied shore tiles start with sand, so `draw_street_ends` carries each street across it. |
| Debris among buildings and people | `src/render/{scenery.h,landscape.c,town.c,lighting.c}`, `src/ui/wishes.c` | `boardwalk_clutter` lists the pieces in view from back to front. `draw_town` merges them with lots, homes and walkers. At a tie they come after walkers and before lots. `pick_clutter` and the light masks follow the same order, so a click reaches whatever is drawn in front. |
| Checks | `tests/{boardwalk,boardwalk_play,boardwalk_render}_test.c`, `CMakeLists.txt` | Rules: both purchase orders, sand from older versions, buildings across the shore, each kind of debris once with a reload in between, residents and civilians on planks, `BBCg` and damaged files. Play: buying, clearing and building through clicks and keys, and panel text at four window shapes. Render: pictures from a hidden window. Without a display CTest reports the last two as skipped. Review with `boardwalk_render_test --pictures FOLDER`, `--clip FOLDER`, `--measure` or `--time WIDTH HEIGHT`. |

`BBCg` (HEX-283) starts with the first boardwalk section, with or without
civilian homes. `src/core/city_save.c` keeps the `BBCf` layout and limits
and inserts the column C as LE32 at layout offset 32, between the fifth
plot word and the home count. It writes every count from the homes on,
even when zero. Sections are ordinary parcel records at rows −1 to 4 of
column C and keep their place in the purchase order. On load, the first one
must find the strip at C given only the sand before it, and no sand may
follow it onto the strip. Reject a file without any section, one that isn't
connected, asphalt, plots or trees on planks and debris the section never
had. Towns without a section keep writing `BBC2` to `BBCf` unchanged. A later
version that they can reach should store 0 for the column.

**Neighborhood Food Festival (HEX-588, HEX-585):** At 15 occupied civilian
homes and 100 civilian meals, open City → Projects. A round costs nothing
and has no deadline. The menu freezes at acceptance. Serve 12 qualifying
wishes from at least six different fish using three dishes. If only two
staples are reachable, the dish goal is two. The dish marked Suggested is optional.
The Projects tab names the first available festival. A waiting prize adds
an exclamation mark to City in Build and to Projects in City.
After meal twelve, only a new diner or dish needed for a remaining goal
extends the log. The first 12 meals plus five new diners and two more
dishes bound it at 19 entries. Normal meal rewards and city expansion
continue through cancellation, completion and later rounds.

| What | Paths | Checks |
|---|---|---|
| Rules, preferences and payouts | `src/core/{festival.c,festival.h,civilian_wishes.c,city_internal.h}`, `tests/festival_test.c` | Only a successful hand delivery or a collected counter portion advances a goal. Check the two-staple roster, an unlocked recipe, a new household and rejected payments. |
| Projects and pickup notices | `src/{city_menu.c,city_menu.h,game.h,story.c,editor.c,restaurant.c,platform/loop.c,ui/city.c,ui/menus.c}`, `tests/city_menu_test.c`, `packaging/controls.txt`, `docs/progression.html` | Follow a civilian from a dish, review credited servings, cancel with confirmation, finish and claim once. |
| Festival Pennants | `assets/desktop/festival-pennants.{svg,png}`, `src/catalog.{c,h}`, `CMakeLists.txt` | Original bamboo posts and three pennants. References in the supplied library: `assets/moves-in/shared/{events/SBPartyBanner.png,decorations/icon_Spongebob_Flag.png,frames/debrisdeco/GarlandWrappedPole.png}`. The 264×330 export has its pivot at (132,264), midway along the back tile edge. Repeat by (192,96) or flip across the vertical axis. |
| Permanent prize and storage | `src/core/{pennants.c,pennants.h,city.c,housing.c,branches.c}`, `src/{pennants.c,editor.h,platform/input.c,ui/neighborhood.c,ui/decor.c,ui/widgets.h}`, `tests/pennants_test.c` | Claim into Build → Decor → Storage even on a full map. Use the one-based claim number in actions and the permanent 64-bit ID in the city. Place, move, flip and store for free. Keep house entrances and roads clear. |
| Drawing and picking | `src/render/{homes.c,homes.h,landscape.c,lighting.c,shadows.c,town.c}`, `tests/branch_render_test.c` | Place on signed cells and check transparent spaces, both back edges, repeated posts, a bend, foreground walkers, night lighting and previews. For a depth tie, draw rear posts behind the sign and front posts over the shop, regardless of purchase order. |

`BBCO` (Wave 52) stores an active festival or any earned lengths in
`src/core/city_save.c`. It accepts zero paid pots. After the counters,
write a 36-byte header with the starting meal total, eligible food mask,
special, dish goal, log length and pennant count. Each credited meal takes
20 bytes (fish ID, offer serial, food); each permanent length takes 24
(ID, signed coordinates, facing, placed). Check `tests/festival_save_test.c`
for a round at 11/12, interleaved household, shop and prize IDs, malformed
records and single claims. Canceling before the first prize lets the next
save use the earliest version that still represents the town.

`BBC1` is the isolated engineering format. Story rejects it and the
engineering writer refuses to replace Story files.

| What | Path | Linear |
|---|---|---|
| Sparse parcels and persistent IDs | `src/core/{city.h,city_internal.h,city.c}`, `tests/city_test.c` | HEX-573, HEX-577 · The owner of a `City` frees it once. Keep the existing `FirstDay`, `Town` and their snapshots free of owning pointers. |
| Story image and expanded save | `src/core/{day_codec.h,day_save.c,city_save.c,save.c,save_file.h}`, `src/platform/loop.c`, `tests/{city,day_save,save_recovery,live_land}_test.c` | HEX-577 · The session owns the city and lends it the active `Game.day`. The selector validates extended saves before offering Continue. |
| Signed Story placement, construction and storage | `src/core/{town.h,grid.c,day.h,day.c,orchard.c,finds.c,city.h,city_internal.h,city.c,day_codec.h,day_save.c,city_save.c}`, `src/{game.h,story.c,editor.c,ui/menus.c,ui/neighborhood.c}`, `tests/{signed_day,outer_save,outer_story}_test.c` | HEX-577, HEX-580, HEX-581 · `day_town` and `orchard_valid` each use a fresh `TownCoverage` bitmap. Repeated bits trigger exact overlap checks, including at distant signed coordinates. `city_check_story` checks the preview and confirmation against live ownership, roads and obstacles. `city_sync_story` publishes the rebuilt addresses after edits. Use `city_validate_layout` before saving. |
| Land quotes and purchases | `src/core/{city.h,city.c,day.c,day.h}`, `src/{story.c,dialogue_lines.c,game.h,editor.c,platform/input.c}`, `src/ui/{menus,neighborhood,level,passport,tasks}.c`, `tests/{city,live_land,land_panel,progression,dialogue,day,story}_test.c`, `docs/progression.html`, `packaging/controls.txt` | HEX-587 · Opening purchase before the Pineapple, one-time award, stale quotes, migration and the price ceiling. The Bakery still gates the original neighbors. |
| Versioned parcel terrain | `src/core/{terrain.h,terrain.c,city.c}`, `tests/{terrain,city}_test.c` | HEX-583 · Reserve space for a 3×5 or 5×3 shop and routes between the four edges. Sample from signed cells, version and town seed, then apply root edits. |
| Signed map and seams | `CMakeLists.txt`, `src/render/{view.h,projection.c,landscape.c,scenery.h,town.c,lighting.c,school.c}`, `tests/{projection,landscape_city,outer_render}_test.c`, `src/ui/title.c` | HEX-580, HEX-587 · Camera-relative terrain, ownership boundaries, road joins, depth ordering, lighting and input over signed cells. |
| Glove World rides | `src/core/rides.h`, `src/render/{rides.h,rides.c,rides_state.c,actors.c,rig_data.c,art.h,sprites.c,homes.h,homes.c,town.c,shadows.h,shadows.c,lighting.c}`, `assets/desktop/rigs/{ferris-wheel,rollercoaster}.rig`, `assets/moves-in/shared/obb/decorations/{FerrisWheel,Rollercoaster}_Bare.png`, `tools/rigs/export.py`, `tests/{rides_render,rig_data}_test.c`, `CMakeLists.txt`, `docs/runtime-assets.tsv` | HEX-301 · Not in the game yet: `rides_state.c` is a placeholder that reports no rides. Replace its two lookups with the City rules, then delete it. `rides.c` holds size, anchor, box and seats per ride. `pose_rides` draws each kind near the view once per frame into a sheet of its own, on the town's clock. The finished picture takes its place in the street like a house, and also makes the turning shadow and the cutout of lit windows behind it. The CTest compares pictures in a hidden window and is skipped without a display. Review with `rides_render_test --pictures FOLDER`, `--clip FOLDER KIND`, `--measure` or `--time WIDTH HEIGHT`. |
| Cross-boundary walking and camera follow | `src/render/{walk.h,walk.c,gary.c,bubble_ride.c,encounters.c}`, `src/{game.h,story.c,editor.h,editor.c,platform/input.c,platform/loop.c,ui/level.c,ui/story.c}`, `tests/{outer_walk,outer_companions,outer_story,camera_sim}_test.c`, `packaging/controls.txt` | HEX-580, HEX-581 · A long trip uses successive route segments and the current doorway. Only blocked time counts against the timeout. Camera tracking is independent of interaction focus. |
| Street search | `src/core/city_route.{c,h}`, `tests/city_route_test.c` | HEX-580, HEX-581 · Use a permanent building ID or an exact cell. Expanded trips use A* with a lower bound for unavoidable sand. Classic roads retain their original ordering. The caller releases the hop list with `city_route_free`. |
| Civilian House art and Sandbox | `assets/moves-in/shared/frames/building_accents/FishHouse3_LightBlue.png`, `assets/desktop/civilian-house-rear.{svg,png}`, `src/{catalog.h,catalog.c,ui/menus.c,render/sprites.c,render/lighting.c,render/walk.c}`, `src/core/city.c`, `tests/civilian_house_test.c`, `CMakeLists.txt`, `docs/runtime-assets.tsv` | HEX-574 · Use the complete supplied accent as the front. Export the rear SVG at 490×802 with rsvg-convert. The orange door sill is at (172,365) in the 245×401 front. |
| Additional house styles | `assets/moves-in/shared/frames/building_accents/FishHouse{1_Green,4_Orange,5_Purple,2_Red}.png`, `tools/civilian_rears.py` → `assets/desktop/civilian-{tower,bend,terrace,pier}-rear.png`, `src/core/housing.c`, `tests/{catalog,civilian_house,housing,house_render}_test.c` | HEX-574 · Run `python tools/civilian_rears.py` with Pillow and rsvg-convert to rebuild the four backs, plus Frank's, Martha's, Tommy's and Bill's below. Styles share a 2×2 lot. A Story address determines its style. Keep Sandbox kind IDs in save order. |
| Frank's house | `assets/moves-in/shared/frames/building_accents/FishHouse2_Purple.png`, `tools/civilian_rears.py` → `assets/desktop/frank-house-rear.png` | HEX-297 · `FRANK_HOME`. `python tools/civilian_rears.py frank` rebuilds the back alone. The front has the red pier house's exact outline, so its 2×2 lot, width, foot line, door and window positions apply. |
| Martha's house | `assets/moves-in/shared/frames/building_accents/FishHouse1_Mustard.png`, `tools/civilian_rears.py` → `assets/desktop/martha-house-rear.png` | HEX-297 · `MARTHA_HOME`. `python tools/civilian_rears.py martha` rebuilds the back alone. The front follows Judy's house to within one source pixel, so her 2×1 lot, width, foot line, door and window positions apply, not the green tower's 2×2 ones. |
| Tommy's house | `assets/moves-in/shared/frames/building_accents/FishHouse5_Yellow.png`, `tools/civilian_rears.py` → `assets/desktop/tommy-house-rear.png` | HEX-297 · `TOMMY_HOME`. `python tools/civilian_rears.py tommy` rebuilds the back alone. The front is the purple terrace in yellow, two source pixels wider, so its 2×2 lot, width, foot line and window positions apply. The door sill is at (238,491) in the 311×530 front. |
| Bill's house | `assets/moves-in/shared/frames/building_accents/FishHouse2_Green.png`, `tools/civilian_rears.py` → `assets/desktop/bill-house-rear.png` | HEX-290 · `BILL_HOME`. `python tools/civilian_rears.py bill` rebuilds the back alone. The front follows the red pier house to within one source pixel, so its 2×2 lot, width, foot line, door and window positions apply. The light-blue rings around his windows would glow with the glass at night, so his panes have a radius of 7, not the pier's 8. |
| Full house eligibility, purchase and address book | `src/core/level.{c,h}`, `src/{game.h,story.c,editor.h,editor.c,platform/input.c,ui/level.c,ui/menus.c,ui/neighborhood.c,ui/passport.c,ui/story.c,ui/housing.c,ui/widgets.h}`, `tests/passport_test.c`, `packaging/controls.txt` | HEX-575, HEX-582 · The claimed level 35 stamp requires 17 Story residents. Occupied civilian homes are counted separately. |
| Persistent households, rent and walking | `src/core/{housing.h,housing.c,house_walk.c,city.c,city_internal.h,city_route.c,city_save.c}`, `src/platform/loop.c`, `tests/{housing,house_walk,house_save,camera_sim}_test.c` | HEX-577, HEX-581, HEX-582 · One ID pair per address. The session owns the array; never retain an element pointer across purchases or slot changes. |
| Civilian fish and houses on the street | `assets/desktop/civilian-{fred,yellow,spotted,salmon}.{aseprite,png}`, `src/render/{art.h,sprites.c,civilian.h,civilian.c,homes.h,homes.c,town.c,lighting.c,shadows.c,walk.c,gary.c,bubble_ride.c,encounters.c}`, `tests/{civilian_art,house_render}_test.c`, `CMakeLists.txt` | HEX-578, HEX-582 · Look IDs 0–3 use individual sheets in the listed order. Export 18 columns of untrimmed 112×160 cells, tags Idle/Walk/Eat/Sip. Use the same cell for painting and alpha picking. `civilian_art_test --render` checks both directions in a hidden window. |
| Expanded civilian crowd | `assets/desktop/civilian-crowd-{0..9}.{aseprite,png}`, `tools/street/{design,surf,bathers,beach,neighbors,downtown,motion,bake}.py`, `tools/street/timeline.lua`, `src/render/{art.h,crowd.inc,civilian.h,civilian.c,sprites.c,homes.c}`, `src/platform/loop.c`, `src/ui/{housing,wishes}.c`, `src/core/{housing.h,housing.c,city_save.c}`, `tests/{house_save,civilian_save,civilian_art,civilian_meal}_test.c`, `CMakeLists.txt` | HEX-598 · Preserve the order of looks 4–52 and the named look table. Each design has 72 frames: Idle, Walk, Eat and Sip. Each PNG contains five designs stacked vertically, except the last with four. Load only sheets needed by this town and its current purchase preview. Keep one picking bit per source pixel at alpha ≥48. |
| Civilian wishes, food drops and meal counts | `src/core/{civilian_wishes.c,house_walk.c,housing.h,city_save.c,day.c,day.h}`, `src/{game.h,story.c,editor.h,platform/input.c,platform/loop.c,render/homes.c,ui/housing.c,ui/wishes.c}`, `tests/{civilian_wishes,civilian_save,civilian_meal,passport,camera_sim}_test.c` | HEX-584 · Capture fish IDs and offer serials at pickup. The pointer gesture owns the snapshot. `city_deliver` commits the stock, payout and count together. Use `civilian_meal_test --render` for the hidden bite and straw contact check. |
| Occupied land and clearing | `src/core/{day.h,day.c,finds.c}`, `src/{clearing.c,clear_brush.c,render/landscape.c,ui/finds.c}`, `tests/house_land_test.c` | HEX-580, HEX-582 · The city occupant index also covers the original portion of a civilian home. Check it before placing finds, clearing, painting roads or restoring a stroke. |
| Road strokes, clearing jobs and cakes | `src/core/{city_clear.h,city_stroke.c,city_stroke.h,day.c,city.c}`, `src/{clear_brush.h,clear_brush.c,clearing.c,editor.c,platform/input.c}`, `src/ui/{clearing.c,menus.c}`, `tests/{city_stroke,live_land,outer_clear,clear_brush,cake}_test.c` | HEX-580, HEX-583 · Shared costs and time rules on both sides of the old map edge. Ctrl+Z restores both parts of a road stroke. |
| Shared building and clearing limit | `src/core/{elapsed.h,elapsed.c,day.h,day.c,housing.h,housing.c,house_walk.c,work.c}`, `src/{game.h,story.c,clearing.c,clear_brush.h,clear_brush.c,platform/input.c,platform/loop.c,render/town.c}`, `src/ui/{menus,neighborhood,housing,clearing,construction,pickups}.c`, `tests/{day,elapsed,housing,house_walk,house_save,camera_sim,civilian_wishes,clear_brush,outer_clear}_test.c` | HEX-599 · Recheck `city_work_slots` on confirmation. Story uses `city_begin_build` with the attached city. `WorkQueue` assigns existing paid work to two available workers. For each interval advance homes before clearing, and clearing before Story construction, so each uses the original deadlines. |
| Story simulation baseline | `src/render/{walk.c,encounters.c,bubble_ride.c}`, `tests/{camera_sim,bubble_ride,good_deed}_test.c` | HEX-581 · `camera_sim_test` compares 18,000 ticks across three views at both speeds in three Story towns. Use `--repro` for the two-resident bubble case or `--benchmark` for timing. The full baseline has 25 Story residents and 16 parcels. The eight-parcel case follows Dave across zero while paving changes and a batch finishes. |
| Stocked counter routing | `src/core/{counter_walk.c,city_route.c,city_route.h}`, `tests/{branches,civilian_wishes,city_route}_test.c` | HEX-581 · Rank by wish age, earliest possible arrival, fish ID and counter order. Confirm every winning route before assigning portions. Check split entrances, reopening a fenced shop, detours, crossed queues and wish expiry mid-stride. |
| Camera replay | `tests/camera_sim_test.c` | HEX-581 · Run `camera_sim_test --city 64`, `--city 256` or `--city 1024` for ten minutes per view at each speed with 115, 500 or 2,000 civilian neighbors, 60 stocked counters and all 144 plots, 288 trees and 72 pots. Compare every tick across three views, including rent and wish expiry on tick 301, a road edit on tick 600 and periodic restocks. Measure simulation time separately from the equality checks with a monotonic clock. |

`src/core/counter_walk.c` groups portions by dish and address. The normal
queue reserves one winning trip per serving. If allocating the queue or
a path fails, discard tentative assignments and retry with a bounded scan.
Keep the 81-cell search from the shop doors. After an expanded route
exhausts a connected area without finding an entrance, `city_route_candidate`
lets that shop rule out other starts in the same area. Only query
`city_route_visited` during the callback. Skip the queue scan for tiny
isolated yards. A partial search cannot exclude diners. Use weighted
routes to decide the winners.

The original 4×4 mask produces one owned parcel per set bit. The central
four are free. All later parcels are 9×9, indexed by signed coordinates,
and must share a full edge with an earlier purchase. Floor division puts
cell `(-1,-1)` in parcel `(-1,-1)` at local cell `(8,8)`. A separate
placement state marks items in storage. The existing Story layout and
jobs remain authoritative in every parcel. The engineering example accepts
the Civilian House and the earlier Cone House placeholder as distinct kinds.

City formats store a 44-byte little-endian header: magic, Story byte count,
64-bit terrain seed, generation version, next 64-bit ID and two 64-bit
counts. `BBC3` retains the signed 32-bit Story coordinates and inserts 16 bytes
after the embedded image: a 64-bit lot mask and 32-bit extra plot mask for
items placed at exactly `(-1,-1)`, then a 32-bit flag distinguishing an
explicitly placed outer school course from a compact legacy school. The
rest follows `BBC2`. Its 32-bit clearing mask uses bit 0 to
mark any cleared outer root; bits 1–16 identify clearing jobs stored
with signed x, y, kind and ticks. The extra parcels follow in purchase order
(two signed coordinates and 81 edit bytes each), then dynamic buildings,
civilians and production orders in increasing ID order, then FNV-1a.
Each cell stores road and two clearing flags. Rebuild occupancy from
validated footprints. Derived Story IDs below 4096 refer to their source
slots; a new record takes the next ID, even after deleting the last one.
Each civilian refers to a home and each order to a kitchen and local slot.
Loading builds a replacement city before releasing the live one.

`BBC4` stores the same placement masks (zero when no exterior land exists),
then an unsigned 64-bit household count before the clearing mask. Each 84-byte
home after the dynamic records stores the address and fish IDs, position,
facing, construction, rent, appearance, random state, name, favorite, walk
phase, both ends of a stride, elapsed ticks, rest and facing direction.
`BBC5` appends one 44-byte wish record per home in the same order, before
the checksum. It stores the offer serial, random state, current, fallback,
excluded and previous dish, offer age, fullness, serving count and meal
animation time. At least one record has a nonzero offer serial. Unopened
houses have all-zero records. A stale save cannot roll back a delivery.
`BBC6` includes the full wish array even if every house is under construction.
One byte per address follows it, in the same order, specifying the permanent
look. Use `CityHome.look` for the portrait, street art, foot and mouth.
`appearance` still offsets idle motion and supplies the legacy low two bits
when loading `BBC4` and `BBC5`. Use the oldest format that preserves all
households. Loading alone never replaces an old fish.
Verify every occupant and reference before replacing the current save.

**Crowd artwork:** the supplied `assets/moves-in/shared/video/1_intro.m4v`
at 00:39 shows all four designs outside the Krusty Krab. Additional views
under `assets/moves-in/characters/` are `spongebob/video/7_spongebob.m4v`
at 00:29 and 00:34, `plankton/video/3_plankton.m4v` at 00:19 and
`sandy/video/2_sandy.m4v` at 00:08.5 and 00:16. The desktop poses are
new adaptations of these frames. The [incidental list](https://spongebob.fandom.com/wiki/List_of_incidental_characters)
identifies Fred (001), the yellow fish in blue shorts (041) and the spotted
blue fish (067). The salmon fish resembles 002 but wears teal trousers in
the supplied footage. Check the actual shirt, fin and face in the shorts
when editing. The 49 additional looks come from the player's eleven supplied
screenshots of the list. Morty (37B) appears twice, 067 is already in the
original set, and Steve (107/107A) has one shared reference row. The new
artwork uses drawn silhouettes, clothing, articulated limbs, eyes and mouths.
No screenshots are needed for drawing, building or playing.

**Crowd animation export:** From the repository root, with Pillow,
`rsvg-convert` and Aseprite 1.3, use a fresh working directory:

```sh
python tools/street/bake.py build/fish
aseprite -b --script build/fish/timeline.lua
```

The Python pass draws the layered cells and writes contact points in
`src/render/crowd.inc` and `docs/fish-poses.js`. The Lua pass assembles
nine layers and 18-frame animation tags in Aseprite, then exports each
composited PNG. The rebuild replaces the Aseprite files. To keep manual cel
edits, run the generated script with `--script-param export=1` before
`--script`, and adjust contact data if the feet or mouth moved. Use
`--script-param pack=3` to export just the fourth group. Keep 112×160 cells,
18 columns, no gutters. The renderer crops to (3,2,106,156). The ground is
the bottom of that crop. Hold durations sum to 3 s, 600 ms, 1667 ms and
1667 ms respectively.

### Ticki Tacka Town assets

| What | Path | Linear |
|---|---|---|
| Sign, channel and painted dance mat | `assets/desktop/{ticki-sign,ticki-shore,music-grove}.{svg,png}` · Render each SVG at intrinsic size with rsvg-convert. Use `assets/fonts/lilita-one.ttf` for the sign. `src/render/{destination_land.c,projection.c,view.h}`, `src/destination.c` and `src/ui/{destination,tiki_cast}.c` project the banks, current and four build areas without changing stored cells. | HEX-432–433, HEX-436, HEX-527 |
| Fourteen singers | `tools/tiki_cast.py` → `assets/desktop/tikis.png` (Python, Pillow, rsvg-convert). Rows follow the designs recorded from the three supplied *Enchanted Tiki Dreams* stills in ticket order, 144×216 cells, rest/blink/short/long vowel across. Hidden details are desktop interpretations. | HEX-431, HEX-439–452 |
| Squidward's canoe | `assets/desktop/{ticki-canoe,ticki-paddler}.svg` → matching PNGs (rsvg-convert, intrinsic size). Hull and rim enclose the seated island guest. Adapted from `assets/moves-in/characters/squidward/obb/portraits/Squidward_Content.png` with floral shirt, lei, sunglasses and sun hat from the player-linked scene. `src/ui/{tiki,tiki_cast}.c` share the portrait and draw the stroke, wake and turns. `src/game.h` and `src/destination.c` keep the course on active time, independent of the chorus clock. G shows the selectable building tiles over the performers. | HEX-526–528 |
| Squidward’s Tiki Land | `tools/ticki.py` → `assets/desktop/ticki.ogg` (FFmpeg). The [music-only cut](https://youtu.be/nIzVLmjDs0A?si=g3aBLzmOTx4pRGao) at 0.113 s matches the [scene cue at 1:40](https://youtu.be/HHC5LIbhiSQ?si=zFazTKGCIlLyXVA8&t=100). 96-second stereo loop. `src/platform/mixer.{c,h}` handles fades, sync and music controls. | HEX-434 |

### Orchard and Juice Bar assets

| Supplied art | Linear |
|---|---|
| `assets/moves-in/shared/frames/debrisdeco/OrangeTree{_Unfruited,}.png` | HEX-510 |
| `assets/moves-in/shared/frames/debrisdeco/AppleTree{_Unfruited,}.png` | HEX-504 |
| `assets/moves-in/shared/frames/debrisdeco/LemonTree{_Unfruited,}.png` | HEX-502 |
| `assets/moves-in/shared/frames/debrisdeco/LimeTree{_Unfruited,}.png` | HEX-508 |
| `assets/moves-in/shared/frames/debrisdeco/Lemon.png` | HEX-507 |
| `assets/moves-in/shared/frames/debrisdeco/Lime.png` | HEX-506 |
| `assets/moves-in/shared/frames/debrisdeco/Lemonade.png` | HEX-501 |
| `assets/moves-in/shared/frames/debrisdeco/Limeade.png` | HEX-509 |
| `assets/moves-in/shared/frames/debrisdeco/OrangeNutSmoothie.png` | HEX-503 |
| `assets/moves-in/shared/frames/debrisdeco/CitrusSlurveySmoothie.png` | HEX-505 |

### KelpShake assets and sources

Under `assets/moves-in/source/obb/assets/Spreadsheets/export/`, `Recipes.csv`
DID 1004 prices a batch at 12 units of resource 3 (coins) and yields two of
product 14. `Resources.csv` lists kelp as non-consumable with Reward Gold 38.
`Dialogs.csv` DID 242 mentions the restaurant. Its price, the shake recipe
(desktop DID 900001), wish payout and resale values are desktop choices.

| Art | Path | Linear |
|---|---|---|
| Supplied crop stages and harvested item | `assets/moves-in/shared/frames/debrisdeco/Kelp_{Seeded,HalfGrown,FullGrown}.png`, `assets/moves-in/shared/frames/debrisdeco/kelp.png` | HEX-455 |
| Bottle restaurant source, front and rear | `assets/desktop/{kelpshake.svg,kelpshake.png,kelpshake-rear.png}` · Two 400×688 elevations adapted from the player’s two stills. Render the SVG with rsvg-convert, split at x=400. `src/render/{signage,lighting,walk}.c` maps the red lettering, glass and door. | HEX-456 |
| Drink source and sprite | `assets/desktop/{kelp-shake.svg,kelp-shake.png}` | HEX-457 |

### Systems and tests

| What to find | Path | Linear |
|---|---|---|
| Toy Factory kitchen, harvests, holiday service and discoveries | `src/core/toy_kitchen.{h,c}`, `tests/toy_kitchen_test.c`, `CMakeLists.txt` | HEX-791 · [Story interface and evidence](#toy-factory-kitchen--isolated-model-hex-791). Isolated from the calendar and saves. |
| Toy Factory quest controller, dialogue and endings | `src/core/toy_quests.{h,c}`, `tests/toy_quests_test.c`, `CMakeLists.txt` | HEX-791 · [Trial, inputs, measurements and integration](#toy-factory-quests--isolated-trial-hex-791). Core only. |
| Toy Factory conversations, portrait roles and objectives | `src/toy_lines.{h,c}`, `src/ui/toy_dialogue.{h,c}`, `tests/toy_lines_test.c`, `CMakeLists.txt` | HEX-791 · [Script, controls, checks and portrait wiring](#toy-factory-conversations--hidden-trial-hex-791). Hidden trial only. |
| Holiday kitchen, quick steps and pointer replay | `src/ui/toy_menu.{h,c}`, `tests/toy_menu_test.c`, `CMakeLists.txt` | HEX-791 · [Isolated menu and repeat measurements](#holiday-kitchen-menu--isolated-trial-hex-791). |
| Toy Factory panel input | `src/ui/toy_panels.{h,c}`, `tests/toy_panels_test.c`, `CMakeLists.txt` | HEX-791 · [Combined trial](#toy-factory-panels--combined-trial-hex-791). Hidden tests only. |
| Prizes: the list, storage, placing and `PRIZ` | `src/core/{prizes.h,prizes.c,prize_kinds.c,day.h,day.c,day_parts.c,city.c,city_save.c,town.h}`, `src/{story.c,pennants.c,city_menu.c,game.h}`, `src/render/town.c`, `src/ui/{neighborhood,decor,menus,city}.c`, `tests/{prizes,prizes_play,prizes_render,catalog}_test.c`, `CMakeLists.txt`, `packaging/controls.txt`, `docs/progression.html` | HEX-285, HEX-324 · In a Town, placed prizes stand between the trees and the lights. `prize_index` and `prize_slot` convert between the list and the Town. Placed ones have City IDs 3840–4095, a fixed range that doesn't follow `PRIZE_LIMIT`. No file holds these IDs yet. Actions name a prize by `PRIZE_OFFER` plus its slot. Rules: a full list, outer land, planks, doorsteps, reloads and damaged files. Play: storage pages, placing and the panel at four window shapes, clearing, roads and walkers. Render: a hidden window. Without a display CTest reports the last two as skipped. Review with `prizes_render_test --pictures FOLDER` or `--time WIDTH HEIGHT`. |
| Events of a season: calendar, goals, jobs, counter, rewards and `SEAS` | `src/core/{season.h,season.c,season_table.c,day.h,day.c,day_parts.c,elapsed.h,elapsed.c,work.c,finds.c,branch_jobs.c,city.c,city_save.c}`, `tests/season_test.c`, `CMakeLists.txt` | HEX-285, HEX-305 · For the next event append a `SeasonId`, its row in `season_defs`, scenes in `season_scene` (`src/dialogue_lines.c`) and pictures in `looks` (`src/ui/season.c`). Check the table limits in `season_table.c`. Each opening date must be later than the previous one. `season_away` clamps real ticks to local midnight. `day_checkpoint` remembers a later event timestamp across rewinds. `day_job()` returns a resident's job by value, including the critic's inspection. `errand()` checks the event before the tuxedo and ordinary work slots. In a Town the building stands between the trees and the prizes, with City ID `SEASON_ID`. Test two visits per day, consecutive full stores, late outfits, full wallets and altered saves. |
| Winter event in the running town: start, end, Stan, scenes, panel and button | `src/{story_season.c,story.c,editor.c,editor.h,game.h,dialogue.h,dialogue_lines.c,pickups.h}`, `src/ui/{season,menus,dialogue,pickups,activities,wishes,work,construction,fields,fishing,leash,museum,outings,school,tiki}.c`, `src/ui/widgets.h`, `src/render/{winter.h,winter.c,walk.c,town.c,actors.c,art.h,sprites.c,lighting.c,jellies.c,encounters.c,bubble_ride.c}`, `src/platform/{loop,input,mixer}.c`, `tests/{season_play,pantry}_test.c`, `CMakeLists.txt`, `packaging/controls.txt`, `docs/{runtime-assets.tsv,progression.html}`. Sources under "Winter event" below. | HEX-285, HEX-305 · `season_opened` runs when a town opens, `season_live` before `animate_steps`. `season_close` stops production before input; layout changes wait for a clear panel, tool, drag and arrivals. The player is paid on the click; `Winter.due` holds bottles still to fly. Stan looks for an open post up to five cells from the shooter. Only an indoor worker on the way home (`heading_home`) takes the event entrance; a pending pickup lets rent visits finish. The hidden-window play test clicks the menus, tries on all three outfits and reads every panel state. It skips without a display. Review with `season_play_test --pictures FOLDER` or `--clip FOLDER`. The pantry test clicks all 948 pickups of the fullest City during the event. |
| Winter event in the street: decorations, Stan, bottle shooter and snow | `src/render/{winter.h,winter.c,actors.c,art.h,sprites.c,town.c,shadows.c,lighting.c,signage.c}`, `src/{catalog.h,catalog.c,game.h,editor.c}`, `src/ui/menus.c`, `assets/desktop/{bottle-shooter.png,rigs/stan.rig,rigs/bottle-shooter.rig}`, `tools/{bottle_shooter.py,rigs/export.py}`, `tests/{winter_render,catalog,decor}_test.c`, `CMakeLists.txt`, `docs/runtime-assets.tsv`. Sources under "Winter decorations" below. | HEX-305 · Kinds `WINTER_PLANT_2` to `BOTTLE_SHOOTER`. `Game.winter` holds what shows. The rules set `snow`, `loading` and `due` and send Stan to his post with `stan_send`; `animate_steps` runs `winter_step` once a tick. All zero is a town without the event, and none of it is saved. Stan and the shooter are posed once per frame in sheets of their own. The shooter's sheet takes the place of its still picture, so picking, shadow and outline need nothing extra. Its bottle is drawn separately and leaves every view. `draw_snow` works out each flake from its place in town and the clock and stores nothing. `Definition.foot` says how far a piece stands from the middle of its picture; `foot_across` turns it with the facing. A `Pane` with a color is a small light of its own. `season_pages` in `src/catalog.c` holds one list of kinds per season for the Sandbox tab. The CTest compares pictures in a hidden window and is skipped without a display. Review with `winter_render_test --pictures FOLDER` or `--clip FOLDER`. |
| Outfits: names, owners, earned and worn, and the optional save parts (BBF1) | `src/core/{outfits.h,outfits.c,day_parts.c,day_codec.h,day_save.c,day.h,day.c}`, `tests/outfits_test.c`, `CMakeLists.txt` | HEX-279 · Outfit numbers are saved as bits, so append new ones. The two hero costumes aren't in the list. Grant an outfit with `outfit_earn()`; `story_outfits()` announces it. `Costumes.csv` 4 and 9 show while locked, the other nine once they're owned. Names from `!!COSTUME_*` in `assets/moves-in/data/localization-data/EN_Sheet1.xml`. |
| Wardrobe panel, outfit portraits and the board for a new outfit | `src/ui/{wardrobe.c,widgets.h,activities.c,menus.c}`, `src/{game.h,editor.h,story.c}`, `src/platform/{input,loop}.c`, `src/render/{art.h,sprites.c}`, `tests/{wardrobe,outfits,camera_sim}_test.c`, `docs/{runtime-assets.tsv,progression.html}`, `packaging/controls.txt`, `CMakeLists.txt`. Portraits come from `outfit_picture()` in `src/render/outfit_art.h`, read the first time something shows them. | HEX-279, HEX-300 · Abrasive needs level 8 and Squidward's house. The supplied quest "Strut, Briefly" is left out because it needs the underpants costume. "Outfits" is the last row of the action menu. It fills SpongeBob's menu at ten rows. |
| Squidward's tuxedo search and `TUXE` | `src/core/{day.h,work.c,day_parts.c}`, `src/{game.h,story.c}`, `src/platform/{input,loop}.c`, `src/render/{walk,encounters,bubble_ride}.c`, `src/ui/{work,activities,wardrobe,school,tiki}.c`, `tests/{outfits,wardrobe,commute}_test.c`. Source `assets/moves-in/source/obb/assets/Spreadsheets/export/Tasks.csv` 222, "Look for Old Tuxedo": 65 coins, 14 XP. | HEX-300 · Four supplied hours take one hour, like Gene's job. The search has its own record; `day_job()` returns it like any other job. |
| Outfits on the residents: skins, hats and other parts, moods, portraits and shapes | `src/render/{outfit_art.h,outfit_art.c,actors.c,art.h,sprites.c,town.c,encounters.c,meal.c,hunt.h,hunt.c,net.h,net.c,routines.c,school.c,lighting.c,jellies.c,bubble_ride.c}`, `src/ui/{widgets.h,widgets.c,activities.c,city.c,destination.c,dialogue.c,fields.c,fishing.c,lagoon.c,level.c,outings.c,passport.c,production.c,school.c,tasks.c,tiki_cast.c,title.c,wishes.c,work.c}`, `src/{game.h,platform/loop.c}`, `assets/desktop/rigs/{krabs,spongebob,patrick,squidward}-outfits.rig`, `tools/rigs/{export,model}.py`, `tests/outfit_render_test.c`, `docs/runtime-assets.tsv`, `CMakeLists.txt`. Sources: `Costumes.csv`, the prefabs `SpongeBob_S_{XmasSuit,Cupid,Anchor}`, `Patrick_XmassTree_S` and `Squidward_S_Santa` in `catalog/unity-objects.tsv`, and the true portrait sizes in `data/atlas-data/portraits.json`. | HEX-279, HEX-300 · Each outfit is a row of `looks[]` in `outfit_art.c`. `outfit_art_sync()` reads its files while somebody wears it, and a town without outfits reads none. `resident_dress()` tells what to draw. `resident_box()` stays the body, `resident_shape()` is the box around hat and wings too, and `resident_hit()` tests a point. Show a resident's portrait with `ui_person()`, `ui_figure()` or `resident_picture()`, and an outfit in the wardrobe with `outfit_picture()`. Pajamas, the karate head guard and mitts, the builder's hard hat, Squidward's canoe clothes and film posters go before an outfit. Review with `outfit_render_test --sheets`, `--panels`, `--pictures`, `--film` or `--measure`. |
| Seasonal event rules, turns, prerequisites, jobs, rides, gifts, rent and `CARN` | `src/core/{season.h,season.c,season_table.c,gifts.c,day.h,day_parts.c}`, `tests/{season,season_frame}_test.c`, `CMakeLists.txt` | HEX-285, HEX-307 · `season.h` defines the tables. New fields default to zero. Rows without a name are inactive. Events with the same window can take turns: a turn counts when the building stands, or at the start if the event has no building. A goal requires its `cast`, its jobs’ locations and optionally `building` (Lot + 1, e.g. `MARKET_LOT+1` even without a job there). Only open buildings count. A missing prerequisite skips the goal permanently unless `waits` is set. While waiting, `season_goal` returns NULL, the panel can show `aim` and earlier repeatable jobs keep running. Use `season_earn` for currency earned outside the tables. A won ride stays in `season_kept.rides` until built. City integration still needs to set `rides_built` before `season_date` runs. `season_frame` supplies test events and checks all 32 combinations of five lots. `season` plays winter with the real table. |
| Frank, Martha and Tommy: homes, wishes, rent, jobs and BBEE | `src/core/{day.h,day.c,day_codec.h,day_save.c,city_save.c,preferences.c,gifts.c,work.c}`, `src/{catalog.h,catalog.c,game.h,story.c}`, `src/render/{actors,destination_land,encounters,lighting,meal,mood,rig_mood,sprites,town,walk}.c`, `src/ui/{activities,dialogue,level,museum,neighborhood,passport,pickups,school,tasks,title,work}.c`, `tests/{households,progression,pantry,signed_day}_test.c`, `tests/pots.h`, `CMakeLists.txt`, `docs/{runtime-assets.tsv,progression.html}`, `packaging/controls.txt`. Source `assets/moves-in/source/obb/assets/Spreadsheets/export/{CharacterBuildings,Units,Wishtables,Tasks}.csv`: buildings 9009, 9006 and 9000, units 3033, 3032 and 3030, tables 26, 25 and 23, tasks 56, 62 and 74. Story-only kinds, lots 52–54. `is_household` covers all three. Only the Krabby Patty of Martha's table exists here, so `preferences.c` names four stand-ins. `households_test` also saves older towns and compares every byte with the build before the homes. | HEX-297 |
| The critic's inspection of the Krusty Krab, saved part `CRIT` | `src/core/{day.h,day.c,day_parts.c,elapsed.c,work.c}`, `src/{game.h,story.c}`, `src/platform/{input,loop}.c`, `src/render/{walk,actors,rig_mood,routines,mood,encounters,bubble_ride}.c`, `src/ui/{work,activities,cinema}.c`, `tests/{critic,critic_walk}_test.c`, `CMakeLists.txt`, `docs/progression.html`, `packaging/controls.txt`. Source: `assets/moves-in/source/obb/assets/Spreadsheets/export/Tasks.csv` 48, a quick meal at building 1018. Its hour takes 30 minutes on desktop. The verdicts are his lines in `assets/moves-in/data/localization-data/EN_Sheet1.xml`: `!!AUTOQUEST_{HEARTATTACK_GENE_INTRO,7ADAY_GENE_INTRO,FASTFOOD_GENE_OUTRO,7ADAY_GENE_OUTRO}`. `CRIT` holds four LE32 in the order of `CriticVisit`: phase, ticks, done and cooldown. It's written from the first inspection on. This job has its own record, so read `day_job(day,who)` instead of `day->work[who]` wherever any job counts. His spot isn't saved. `spot_cost` in `walk.c` finds it again. | HEX-600 |
| Critic's clipboard | `assets/moves-in/shared/frames/debrisdeco/Icon_ClipBoard.png`, `src/render/{art.h,sprites.c,routines.c}`, `docs/runtime-assets.tsv`. The files have no pencil, so `held_clipboard` draws one. | HEX-600 |
| Bill and Squilliam: homes, conversations, wishes, rent, jobs and BBEF | `src/core/{day.h,day.c,day_save.c,preferences.c,quests.h,work.c}`, `src/{catalog.h,catalog.c,dialogue.h,dialogue_lines.c,editor.c,game.h,story.c}`, `src/render/{actors,encounters,lighting,meal,mood,rig_mood,school,sprites,town,walk}.c`, `src/ui/{activities,dialogue,lagoon,neighborhood,passport,pickups,school,tasks,title,work}.c`, `tests/{newcomers,households,dialogue,pantry}_test.c`, `CMakeLists.txt`, `docs/{runtime-assets.tsv,progression.html}`, `packaging/controls.txt`. Source `assets/moves-in/source/obb/assets/Spreadsheets/export/{CharacterBuildings,Units,Wishtables,Tasks}.csv`: buildings 1031 and 1025, units 3034 and 3017, tables 9 and 7, tasks 27 and 126; dialogues 40036 and 2702 in `assets/moves-in/data/localization-data/EN_Sheet1.xml`. Lots 55–56. From Frank on, `day_tenant` and `day_home_lot` pair homes and residents by order, so append the next resident and home to both enums. `newcomer_line` and `TALK_BILL` onward follow the same order. `TOWER_HOME` is also a Sandbox building; `BILL_HOME` is Story-only. `newcomers_test` loads seven files written by the build before the two. | HEX-290, HEX-292 |
| The critic (Gene Scallops), shared Reef Cinema, Brainstorm puns and BBEC | `src/core/{day.h,day.c,day_save.c,work.c,preferences.c}`, `src/{game.h,story.c,platform/input.c}`, `src/render/{town.c,walk.c}`, `src/ui/{cinema.c,widgets.h,activities.c,level.c,menus.c,neighborhood.c,passport.c,pickups.c,title.c,wishes.c,work.c}`, `tests/{gene,gene_walk,cinema,outings,day_save,preferences,requests,story,police,lagoon_guest}_test.c`, `CMakeLists.txt`, `docs/progression.html`, `packaging/controls.txt`. Source `assets/moves-in/source/obb/assets/Spreadsheets/export/{CharacterBuildings,Units,Wishtables,Tasks}.csv`, building 1007, unit 3011, table 5, task 50. The four-hour source job takes one hour on desktop. | [HEX-291](https://linear.app/hexdigest/issue/HEX-291) |
| Allowance conversation, gestures and register | `src/ui/allowance.c`, `src/render/{actors.c,art.h,rig_mood.c}`, `src/{audio.h,game.h,story.c}`, `src/platform/{loop.c,mixer.c,mixer.h}`, `tests/{allowance_story,mood,station_audio}_test.c`, `docs/runtime-assets.tsv`. Supplied `assets/moves-in/characters/mr-krabs/voice/en/Krabs_Laugh.wav` for his counteroffer, `assets/moves-in/characters/pearl/voice/en/PK_43_EN.wav` for her “Hey!” and `assets/moves-in/audio/effects/coin_big.wav` for the register. | [HEX-323](https://linear.app/hexdigest/issue/HEX-323) |
| Shorter resident assignments, saved progress and time at 20× | `src/core/{day.h,work.c,day_save.c}`, `src/ui/{widgets.h,activities.c,work.c,beach.c,fields.c,fishing.c,museum.c,school.c}`, `tests/{activities,allowance,cinema,day_save,drumming,larry,museum,outings,school,workshop}_test.c`, `docs/progression.html`, `packaging/controls.txt` | [HEX-572](https://linear.app/hexdigest/issue/HEX-572) |
| Silent rocket with continuous exhaust and beacon | `src/render/{town,lighting}.c`, `src/core/work.c`, `src/platform/{input.c,loop.c,mixer.c,mixer.h}`, `tests/{outings,rocket_audio}_test.c`, `CMakeLists.txt` | [HEX-344](https://linear.app/hexdigest/issue/HEX-344) |
| Weekly allowance, Krusty Krab meetings and BBEB | `src/core/{day.h,work.c,day_save.c}`, `src/{game.h,story.c,editor.c}`, `src/platform/{input,loop}.c`, `src/render/walk.c`, `src/ui/{allowance.c,activities.c,production.c,menus.c,widgets.h,work.c}`, `tests/{allowance,allowance_story,day_save,pearl,lagoon_guest}_test.c`, `CMakeLists.txt`, `docs/progression.html`, `packaging/controls.txt`. Adapted from `assets/moves-in/source/obb/assets/Spreadsheets/export/Tasks.csv` DIDs 54 and 22, both at building 1018. | [HEX-323](https://linear.app/hexdigest/issue/HEX-323) |
| Pearl Krabs · supplied model, skin, portrait and clips | `assets/desktop/rigs/pearl.rig`, `tools/rigs/export.py`, `assets/moves-in/characters/pearl/{obb/parts/PearlKrabs_S.png,obb/portraits/Portrait_PearlKrabs.png,frames/building/MrKrabsHouse.png,animations/}`, `src/render/{art.h,actors.c,sprites.c,meal.c,rig_mood.c,mood.c}`, `src/ui/widgets.c`, `tests/{rig_data,mood}_test.c`, `docs/runtime-assets.tsv`, `CMakeLists.txt`. Use the full figure with the ponytail and sneakers for scale. | [HEX-39](https://linear.app/hexdigest/issue/HEX-39), HEX-277 |
| Pearl’s Anchor House, introduction, meals, visits and BBEA | `src/core/{day.h,day.c,day_save.c,preferences.c,work.c}`, `src/{game.h,story.c,editor.c,dialogue.h,dialogue_lines.c}`, `src/render/{town.c,walk.h,walk.c}`, `src/ui/{dialogue,level,neighborhood,activities,lagoon,pickups,title,wishes,recipes,passport}.c`, `tests/{pearl,pearl_story,preferences,day_save,requests,lagoon_guest}_test.c`, `docs/progression.html`, `packaging/controls.txt`, `CMakeLists.txt`. Original building 1013 and unit 3004 in `assets/moves-in/source/obb/assets/Spreadsheets/export/{CharacterBuildings,ItemIdentities,Units,Wishtables}.csv`. Desktop adaptation of 72 premium jelly and 12 hours to 720 coins and five minutes. | [HEX-277](https://linear.app/hexdigest/issue/HEX-277) |
| Production sounds, fallback effects and voice priority | `assets/moves-in/audio/effects/PirateTheme.wav`, `src/{audio.h,story.c}`, `src/platform/mixer.{c,h}`, `tests/station_audio_test.c`, `CMakeLists.txt`, `docs/runtime-assets.tsv`. `assets/moves-in/source/obb/assets/Spreadsheets/export/{Shops,Recipes,Resources,Sound}.csv`: 1018 → KK_Select → PirateTheme (294, 688). | [HEX-308](https://linear.app/hexdigest/issue/HEX-308) |
| Exploding cake impact audio | `src/{audio.h,game.h}`, `src/platform/{loop.c,mixer.c,mixer.h}`, `tests/station_audio_test.c` · `CUE_CAKE_BOOM` plays on landing. A generated 24 kHz mono effect combines a descending thump, low rumble and crumbling bits. | HEX-571 |
| Exploding cake, target preview and burst | `src/core/day.{c,h}`, `src/{game.h,clearing.c,editor.c,editor.h}`, `src/platform/{input,loop}.c`, `src/render/{town.c,scenery.h,landscape.c}`, `src/ui/{clearing.c,cake.c,menus.c,widgets.h}`, `tests/cake_test.c`, `CMakeLists.txt`, `packaging/controls.txt`. Draws a fuse on `assets/moves-in/shared/frames/debrisdeco/SpongeCakeSquareBake.png` and reuses the clearing bits for each piece. The 25-jelly price and 5×5 area are desktop rules. | [HEX-571](https://linear.app/hexdigest/issue/HEX-571) |
| Settings, F11, native fullscreen and movie controls | `src/{game.h,editor.c}`, `src/platform/{loop,intro}.c`, `src/ui/{title,menus}.c`, `tests/editor_test.c`, `packaging/controls.txt`. Uses raylib's borderless windowed mode. | [HEX-569](https://linear.app/hexdigest/issue/HEX-569) |
| WQHD, 4K, expanded map and HUD | `src/render/{view.h,projection.c,sprites.c,landscape.c,destination_land.c,town.c,lighting.c,shadows.c,school.c,encounters.c,bubble_ride.c,walk.c,jellies.c}`, `src/platform/loop.c`, `src/game.h`, `src/ui/{widgets.h,widgets.c,title.c,menus.c,story.c,decor.c,tasks.c,finds.c,clearing.c,pickups.c,activities.c,wishes.c,destination.c,fields.c,lagoon.c,tiki.c}`, `packaging/windows/game.manifest`, `tests/{projection,editor,story,activities,gifts,juice}_test.c` | [HEX-570](https://linear.app/hexdigest/issue/HEX-570) |
| Town Passport, milestone shortcuts and BBE9 | `src/core/{level.c,level.h,day.c,day.h,day_save.c}`, `src/{game.h,story.c,editor.c}`, `src/ui/{passport.c,level.c,menus.c,widgets.h,recipes.c,story.c,pickups.c}`, `tests/{passport,day_save}_test.c`, `CMakeLists.txt`, `docs/progression.html`, `packaging/controls.txt`. Uses the existing cast, lot, food, tree and tick art. Source gates in `assets/moves-in/source/obb/assets/Spreadsheets/export/{Leveling,Trees,CharacterBuildings,Recipes,Shops}.csv`. | HEX-254, HEX-256 |
| Fry Cook Museum dashboard, Judy’s visit, Neptune’s welcome, rent, paired grill contest and BBE8 | `src/core/{day.h,day.c,day_save.c,preferences.c,work.c}`, `src/{game.h,story.c,editor.c}`, `src/platform/loop.c`, `src/render/{walk.h,walk.c,town.c,party.h,art.h,actors.c,mood.c,rig_mood.c,meal.c,encounters.c,sprites.c}`, `src/ui/{museum.c,widgets.h,activities.c,lagoon.c,level.c,menus.c,neighborhood.c,production.c,school.c,wishes.c,work.c}`, `tests/{museum,day_save,leash_story,rig_data,icecream,story,mood,lagoon_guest}_test.c`, `tools/rigs/export.py`, `CMakeLists.txt`, `docs/{runtime-assets.tsv,progression.html}`, `packaging/controls.txt`. Building 1006, unit 3001, wish table 12, tasks 33 and 154 under `assets/moves-in/source/obb/assets/Spreadsheets/export/`. | HEX-46, HEX-275, HEX-294, HEX-330 |
| Articulated gift reactions | `assets/desktop/held-{bouquet,perfume}.{svg,png}` (192×192, `rsvg-convert`), `src/{game.h,story.c}`, `src/render/{art.h,actors.c,rig_mood.c,walk.c,meal.c,town.c,encounters.c,bubble_ride.c,sprites.c}`, `src/ui/{wishes,activities,fields,fishing,leash,outings,school,tiki,work}.c`, `src/platform/mixer.{c,h}`, `tests/gifts_test.c`, `CMakeLists.txt`. Uses the town rigs: SpongeBob’s right palm, Mrs. Puff’s right fin and Dave and Judy’s near fins. The original item icons stay in the tray. | HEX-273, HEX-276 |
| Flower Shop, individual pots and Friendly Flower Bouquet | `assets/desktop/flower-pot.{svg,png}`, `assets/moves-in/shared/frames/building/FlowerShop.png`, `assets/moves-in/shared/frames/debrisdeco/{Flower,CupCoralFlower,FriendlyFlowerBouquet}.png`, `assets/moves-in/audio/effects/Flowers.wav`, `src/render/{town,sprites}.c`, `src/ui/{level,production,neighborhood,pickups,activities}.c`. Sources under `assets/moves-in/source/obb/assets/Spreadsheets/export/`: `Leveling.csv` (13), `Annexes.csv` (1104), `Shops.csv` (1055), `ProductionSlots.csv`, `CraftBuildings.csv`, `Recipes.csv` (60002, 60001, 60014). | HEX-273 |
| Perfume Shop and Capsize For Her | `assets/moves-in/shared/frames/building/PerfumeShop.png`, `assets/moves-in/shared/frames/debrisdeco/Perfume2.png`, `assets/moves-in/audio/effects/Spritz.wav`, `src/render/{sprites,signage,lighting}.c`. Sources: `assets/moves-in/source/obb/assets/Spreadsheets/export/{Shops,ItemIdentities,ProductionSlots,Recipes,Resources,Wishtables}.csv` (1057, 70001, tables 8 and 20). | HEX-276 |
| Gift production, delivery, staging and BBE7 | `src/{catalog.h,catalog.c,game.h,audio.h,story.c}`, `src/core/{gifts.c,day.c,day.h,day_save.c,level.c,production.c,production.h,selling.c}`, `src/platform/{input,loop,mixer}.c`, `src/render/actors.c`, `src/ui/{wishes,recipes,production,neighborhood,pickups,activities}.c`, `tests/{gifts,pantry,production}_test.c`, `docs/{runtime-assets.tsv,progression.html}`, `packaging/controls.txt`, `CMakeLists.txt`. Story-only pot and perfume kinds 97–98, lots 42–49. | HEX-273, HEX-276 |
| Lunch for Two repeatable requests and BBE6 | `src/core/{day.h,day.c,day_save.c,quests.h,quests.c}`, `src/{game.h,story.c}`, `src/ui/{tasks,wishes}.c`, `tests/requests_test.c`, `CMakeLists.txt`, `docs/progression.html`, `packaging/controls.txt`. Adapted from `assets/moves-in/source/obb/assets/Spreadsheets/export/{AutoQuest,AutoQuestCategories,AutoQuestDialog}.csv` (Fast Food 8: two servings, guest pool and 1.1× coins; desktop pairs actual wishes and gives 10 bonus XP). | HEX-259 |
| Potato, Kelp Fries and the Bakery dessert chain | `assets/moves-in/shared/frames/debrisdeco/{potato,Potato_Seeded,Potato_HalfGrown,Potato_FullGrown,KelpFries,SpongeCakeSquareBake,BananaBananaBread}.png`, `src/core/{production.h,production.c,preferences.c,selling.c,day.h,day.c,day_save.c}`, `src/render/sprites.c`, `src/ui/{production.c,recipes.c,story.c,tasks.c,widgets.h,wishes.c}`, `tests/{requests,production,preferences,pantry}_test.c`, `docs/{runtime-assets.tsv,progression.html}`, `packaging/controls.txt`. Source: `assets/moves-in/source/obb/assets/Spreadsheets/export/{Recipes,Resources,Wishtables}.csv` (recipes 1002, 18, 80015, 80000; tables 14, 1, 2, 19). | HEX-264 |
| Town treasure chest | `assets/moves-in/shared/frames/debrisdeco/TreasureChest_Closed.png`, `src/render/{art.h,sprites.c}`, `docs/runtime-assets.tsv` | HEX-282 |
| Loose driftwood, resource 9004 | `assets/moves-in/shared/frames/debrisdeco/Driftwood.png`, `src/render/{art.h,sprites.c}`, `docs/runtime-assets.tsv` | HEX-306 |
| Town finds, ground pickup rules, Pantry and BBE3 | `src/core/{finds.c,day.c,day.h,day_save.c,scenery.h}`, `src/render/landscape.c`, `src/{catalog.c,game.h,story.c,editor.c,editor.h}`, `src/platform/{input,loop}.c`, `src/ui/{finds.c,story.c,menus.c,pickups.c,widgets.h}`, `CMakeLists.txt`, `tests/{finds,day_save}_test.c`, `packaging/controls.txt`, `docs/progression.html`. Sources: `assets/moves-in/source/obb/assets/Spreadsheets/export/{Treasure,TreasureSpawn,Resources}.csv` DIDs 20000, 26666/26667, 9004 and `assets/moves-in/source/obb/assets/Quests/{q_3,q_2}.json` 40032, 2530. | HEX-282, HEX-306 |
| Ice Cream Shop, banana orders and BBE4 | `assets/moves-in/shared/frames/building/IceCreamStore.png`, `assets/moves-in/shared/frames/debrisdeco/{SeaSaltIceCream,Banana,BananaIceCream,SaltyBananaMilkshake}.png`, `src/core/{production.h,production.c,day.h,day.c,day_save.c,preferences.c,selling.c}`, `src/{game.h,story.c,render/sprites.c,render/meal.c}`, `src/ui/{neighborhood,production,pickups,activities,story,tasks,recipes,wishes,level}.c`, `tests/{production,pantry,icecream}_test.c`, `CMakeLists.txt`, `docs/{runtime-assets.tsv,progression.html}`, `packaging/controls.txt`. Source: `assets/moves-in/source/obb/assets/Spreadsheets/export/{Shops,ItemIdentities,ProductionSlots,Recipes,Resources,Wishtables}.csv` (1056, recipes 107/101/114, wish tables 1 and 2). | HEX-272 |
| Patrick's secret stash | `src/core/{work.c,day.c,day.h,day_save.c}`, `src/{game.h,story.c,render/walk.c,render/town.c,ui/work.c,ui/activities.c}`, `tests/icecream_test.c`. Source: `assets/moves-in/source/obb/assets/Spreadsheets/export/Tasks.csv` 874. The desktop assignment uses his own rock in place of building 23000 and adds one scoop to the original payout. | HEX-325 |
| Startup, desktop frame loop, letterboxing, focus and pause | `CMakeLists.txt`, `src/main.c`, `src/platform/loop.c`, `src/game.h` | HEX-2 |
| Ticki Tacka Town, sign and island editor | `src/{catalog.c,catalog.h,destination.c,game.h,story.c}`, `src/core/{town.h,day.h,day.c,destinations.c}`, `src/platform/input.c`, `src/ui/{destination,neighborhood,activities}.c`, `src/render/{art.h,sprites.c,signage.c,destination_land.c,lighting.c,lighting.h}` | [HEX-430](https://linear.app/hexdigest/issue/HEX-430), HEX-432–433 |
| Music Grove visits, greetings, timing, BBDW | `src/core/{day.c,work.c,day_save.c}`, `src/ui/{tiki,tiki_cast,fields,fishing,school,work}.c`, `src/ui/widgets.h`, `src/render/actors.c`, `src/platform/loop.c`, `tests/{ticki,day_save,activities,catalog}_test.c` | HEX-431, HEX-435–438 |
| Squidward visitor selection, concurrency and BBDY | `src/{game.h,story.c,destination.c}`, `src/core/{day.h,day.c,work.c,day_save.c}`, `src/ui/{tiki,tiki_cast,activities}.c`, `src/render/actors.c`, `tests/{ticki,tiki_guest,day_save}_test.c` | HEX-526 |
| Longer neighborhood walks | `src/render/walk.{c,h}`, `tests/{walk,traffic}_test.c` | HEX-523, HEX-536 |
| Jellyfish Fields · rolling meadow, schools, pickable chases | `src/core/{day.h,destinations.c}`, `src/{game.h,destination.c}`, `src/ui/{fields,destination,activities}.c`, `src/ui/widgets.h`, `src/platform/input.c`, `src/render/destination_land.c`, `tests/{fields,destinations,day_save}_test.c` | HEX-523, HEX-537 |
| Live swimmer pursuit, capture, escape and BBE0 | `src/core/{day.h,day.c,day_save.c,fishing.c}`, `src/{game.h,story.c,destination.c}`, `src/render/{hunt.h,hunt.c,actors.c,rig_mood.c}`, `src/ui/{fields.c,destination.c,widgets.h}`, `src/platform/{input,loop}.c`, `tests/{fields,fishing,day_save}_test.c`. | HEX-540, HEX-555–556 |
| Shared jellyfishing net | `src/render/{net.h,net.c,town.c,hunt.c}`, `src/ui/fields.c`, `CMakeLists.txt`. Projected hoop, wrapped cane, gripped handle, layered diamond mesh and pocket. | HEX-545 |
| Spontaneous beach visits, meals and BBDZ | `src/core/{day.h,day.c,work.c,day_save.c}`, `src/{game.h,story.c,destination.c}`, `src/ui/{activities,destination,lagoon,tiki,school,fishing,work,wishes,menus}.c`, `src/ui/widgets.h`, `src/render/{town,actors,walk,meal}.c`, `src/platform/{input,loop}.c`, `tests/{lagoon_guest,fields,day_save,walk}_test.c`, `CMakeLists.txt` | HEX-523, HEX-538, HEX-543 |
| Goo Lagoon sign walks and shoreline entrance | `src/{game.h,destination.c}`, `src/core/{day.h,day.c,work.c,elapsed.c}`, `src/render/{walk.h,walk.c,town.c,actors.c}`, `src/ui/{activities,lagoon,beach,destination,tasks,school,work}.c`, `src/platform/loop.c`, `tests/{walk,fields,commute,larry,day_save}_test.c`. | HEX-538, HEX-552–554 |
| Wish granted · independent celebrations | `src/{game.h,story.c,destination.c}`, `src/render/{actors,meal,town,walk,routines,encounters,sprites}.c`, `src/render/art.h`, `src/platform/{loop.c,mixer.c,mixer.h}`, `src/ui/{activities,beach,fields,fishing,lab,leash,school,tiki,work}.c`, `tests/{story,visits,rig_data}_test.c`. Only a successful drop arms a reaction. Use the same delivery path for future cast additions. | [HEX-522](https://linear.app/hexdigest/issue/HEX-522), HEX-529–535 |
| Gary at the Pineapple, click and walks | `src/render/{gary.c,walk.c,walk.h,actors.c,art.h,sprites.c,town.c,lighting.c,encounters.c,encounters.h}`, `src/{game.h,editor.c,story.c,audio.h}`, `src/ui/{wishes,story,leash}.c`, `src/platform/{input,mixer}.c`, `tests/{gary,encounters,outer_companions,leash_story}_test.c`, `docs/progression.html`. Supplied `assets/moves-in/characters/gary/{portraits/Gary_Portrait.png,voice/en/GA006_rev1.wav,animations/Gary_S_Idle.json,animations/Gary_S_Walk.json}`. | HEX-41, HEX-274, HEX-331, HEX-524 |
| Companion walks, release, cooldown and BBDX | `src/core/{day.h,work.c,day_save.c}`, `src/render/{companions,walk,gary,meal,town}.c`, `src/ui/{activities,leash,menus}.c`, `src/ui/widgets.h`, `src/{game.h,story.c}`, `src/platform/{input,loop}.c`, `tests/{leash,leash_story,gary,day_save}_test.c`. | HEX-114, HEX-340, HEX-342, HEX-525 |
| Orchard placement, growth, harvest and relocation | `src/catalog.{c,h}`, `src/{game.h,story.c}`, `src/core/{orchard.c,day.c,day.h}`, `src/ui/{menus,neighborhood,pickups}.c`, `src/render/{art.h,sprites.c,town.c,lighting.c}`, `tests/{orchard,orchard_story}_test.c`. Source `assets/moves-in/source/obb/assets/Spreadsheets/export/{Trees,ItemIdentities}.csv`. | HEX-261 |
| 28 products, drink gates, sales, preferences, fullness and slurp | `src/core/{production,day,preferences}.{c,h}`, `src/core/selling.c`, `src/ui/{production,story,recipes,wishes}.c`, `src/render/{sprites,meal}.c`, `src/platform/mixer.c`, `tests/{drinks,preferences,production,pantry,juice}_test.c`. Source `assets/moves-in/source/obb/assets/Spreadsheets/export/{Recipes,Resources,Units,Wishtables}.csv`. | HEX-266, HEX-260, HEX-455, HEX-458–459 |
| Kelp crop, four-way restaurant and blender queue | `src/catalog.{c,h}`, `src/story.c`, `src/core/{day,production}.{c,h}`, `src/ui/{neighborhood,activities,level,production,pickups}.c`, `src/render/{sprites,town,signage,lighting,walk}.c`, `tests/{production,kelp_story}_test.c` | [HEX-453](https://linear.app/hexdigest/issue/HEX-453), HEX-455–456, HEX-458 |
| Shake wishes, active timers and Best Frenemies | `src/{game.h,editor.c,story.c}`, `src/core/{day.h,day.c,preferences.c,selling.c}`, `src/ui/{tasks,wishes}.c`, `tests/{kelp,kelp_story,kelp_quest}_test.c` | HEX-459–461 |
| Sip and custom green fur shader | `src/game.h`, `src/render/{fur.c,actors.c,art.h,meal.c,town.c}` | HEX-454, HEX-457 |
| BBDV round trips, legacy bounds and invalid states | `src/core/{day.h,day.c,day_save.c}`, `tests/day_save_test.c` (`check_kelp`), `tests/kelp_quest_test.c` | HEX-462 |
| BBDT orchard, stock, per-town checkpoint and speed | `src/core/{day.h,day_save.c}`, `src/platform/loop.c`, `tests/day_save_test.c` | HEX-261, HEX-266, HEX-511, HEX-512 |
| Story catch-up, boost expiry, fixed travel and arrivals | `src/core/elapsed.{c,h}`, `src/core/{day,work,fishing,destinations}.c`, `src/platform/loop.c`, `src/story.c`, `tests/elapsed_test.c` | HEX-511, HEX-513 |
| Sharp wooden panel and button edges | `src/ui/widgets.c` (`wood_bar`) | HEX-500 |
| Karen’s Mini robot preview uses the red RobotMinion rig independently of Workshop residents | `assets/desktop/rigs/toasterbot.rig`, `assets/moves-in/shared/obb/shared-models/RobotMinion.png`, `src/ui/lab.c`, `src/render/{actors,sprites}.c`, `tests/{rig_data,chum,workshop}_test.c` | HEX-514 |
| Museum group entry, reload and four-way exit | `src/render/walk.{c,h}`, `src/render/town.c`, `tests/school_test.c` (`museum_doors`) | HEX-515 |
| Continuous up/down Wishes chevrons | `src/ui/wishes.c` (`scroll_arrow`) | HEX-516 |
| Police Station, residents and First shift | `assets/moves-in/characters/police-fish/frames/building/PoliceStation.png`, `src/core/{day.h,day.c,day_save.c,work.c,preferences.c}`, `src/{game.h,story.c,editor.c}`, `src/platform/{input,loop}.c`, `src/ui/{lab,menus,activities,pickups,level,work,neighborhood,title}.c`, `src/ui/widgets.h`, `tests/{police,day_save}_test.c`. Source `assets/moves-in/source/obb/assets/Spreadsheets/export/{CharacterBuildings,ItemIdentities,Tasks,Units,Wishtables}.csv` (1004, 35, 3003). | HEX-289, HEX-517–520 |
| Officers, expressions and street encounter | `assets/desktop/officer-{sage,coral}.{svg,png}` (rasterize at 1024×640 with `rsvg-convert`), `assets/desktop/officer-{sage,coral}-portrait.png` (idle cast cells), `src/render/{art.h,actors.c,sprites.c,meal.c,mood.c,town.c,walk.c,encounters.c}`, `tools/rigs/export.py`, `tests/{rig_data,visits,encounters}_test.c`. Top row: normal, happy, curious and impatient. Bottom: blink, bite and two local gaze directions. | HEX-49, HEX-485–489 |
| Workshop, bot households, work and BBDR | `assets/moves-in/shared/frames/debrisdeco/PlanktonsWorkshop.png`, `assets/desktop/rear-views.png` (cell 30), `src/{catalog,game}.h`, `src/{catalog,story,editor}.c`, `src/core/{day.h,day.c,day_save.c,work.c,preferences.c}`, `src/platform/input.c`, `src/ui/{lab,activities,menus,work,neighborhood,level,production,pickups,wishes}.c`, `src/ui/widgets.h`, `src/render/{actors,walk,meal,mood,rig_mood,town,routines,sprites,lighting,shadows}.c`, `src/render/art.h`, `tests/{workshop,day_save,preferences,chum,activities,walk,visits,rig_data}_test.c` | HEX-281, HEX-471–480 |
| Street pursuit by the Krusty Krab | `src/render/{encounters.h,encounters.c,walk.c}`, `tests/encounters_test.c` | HEX-335, HEX-481–482 |
| Man Ray’s awkward good deed | `src/render/{encounters.h,encounters.c,rig_mood.c}`, `tests/{good_deed,encounters}_test.c`, `docs/progression.html`, `CMakeLists.txt`. Uses the existing coin artwork. | [HEX-333](https://linear.app/hexdigest/issue/HEX-333) |
| Jail, Visiting hours, Man Ray’s routine and BBED | `assets/moves-in/characters/man-ray/frames/building/Jail.png`, `src/core/{day.h,day.c,day_save.c,preferences.c,work.c}`, `src/{game.h,story.c,platform/input.c}`, `src/render/{walk,town}.c`, `src/ui/{jail.c,widgets.h,activities.c,lagoon.c,level.c,menus.c,neighborhood.c,passport.c,pickups.c,title.c,wishes.c,work.c}`, `tests/{manray,manray_walk,jail,preferences,day_save,gene}_test.c`, `CMakeLists.txt`, `docs/progression.html`, `packaging/controls.txt`. Source `assets/moves-in/source/obb/assets/Spreadsheets/export/{CharacterBuildings,ItemIdentities,Units,Wishtables,Tasks}.csv`, building 1002, unit 3010, table 17, task 120. Desktop: require an open Bakery, shorten the original day of construction to ten minutes and the six-hour visit to one hour. | [HEX-298](https://linear.app/hexdigest/issue/HEX-298) |
| Full quarter turns, rear art and entrances | `assets/desktop/rear-views.png` · 6×6 cells, longest side 512 px, top-left aligned, adapted from the front sprites in `src/catalog.c` and desktop destination art. Order: `load_rear_views` in `src/render/sprites.c`; the tower is shared. Every cell except 33, the Jellyfish Trap, is drawn or retouched by `tools/rear_repairs.py` (next row): change it there, not in the PNG. `src/{game.h,catalog.h,editor.c,story.c,destination.c,platform/input.c}`, `src/core/{grid.c,save.c,town.h,day.c,day.h,day_save.c,streets.c,streets.h,destinations.c}`, `src/render/{art.h,town.c,walk.c,routines.c,encounters.c,school.c,lighting.c,lighting.h,shadows.c,shadows.h}`, `src/ui/{menus,widgets,decor,destination}.c`, `src/ui/widgets.h`, `tests/{core,editor,day,day_save,fields,destinations,lighting,picking,plankton,streets,commute,school}_test.c`. | HEX-422–429 |
| Redrawn rear cells | `tools/rear_repairs.py` → `assets/desktop/rear-views.png`. `BUILDINGS` in the script names the cell and the front of all 35. 29 are redrawn. In 1 Easter Island Head, 2 Patrick's Rock, 3 Treedome, 24 Bubble Stand, 29 Wishing Well and 31 Lifeguard Tower only the spot in `SPOTS` is replaced. | HEX-424 · Run `python tools/rear_repairs.py` with Pillow and rsvg-convert to rebuild all of them, or add names such as `gym "seed shop"` to rebuild only those. Each back is its front with the entrance cut out and the wall behind it drawn in the front's pixel coordinates. A second run changes no pixel. After moving a window, adjust `rear_panes` in `src/render/lighting.c`. Glass is told apart by its light blue, so keep an entry off light blue frames and pipes. |
| Chum production, wishes, lab and BBDN | `src/{catalog,game}.h`, `src/{catalog,editor,story}.c`, `src/core/{production,day}.{c,h}`, `src/core/{day_save,selling,preferences,work}.c`, `src/ui/{lab,production,neighborhood,activities,pickups,recipes,story,wishes,menus}.c`, `src/ui/widgets.h`, `src/render/{sprites,shadows}.c`, `src/platform/{input,loop}.c`, `tests/{chum,plankton,production,day_save,pantry}_test.c`. Supplied `assets/moves-in/shared/obb/decorations/Chuminator.png` (loose corner parts excluded on load), `assets/moves-in/shared/frames/debrisdeco/{ChumChunks,ChumPatty,ChumBurger}.png`. | HEX-270, HEX-321, HEX-411–415 |
| School campus, driving, impact and seated rigs | `src/core/{town.h,grid.c,day.c,day.h}`, `src/{game.h,story.c,editor.c}`, `src/render/{town,school,actors,lighting,landscape,walk}.c`, `src/render/art.h`, `src/ui/{school,activities,neighborhood,story,pickups,wishes}.c`, `src/platform/{loop.c,mixer.c,mixer.h}`, `tests/{school,day_save}_test.c`. `SCHOOL_DRIVER` and `SCHOOL_TEACHER` use the supplied rigs with seat-local arm targets. `assets/moves-in/audio/effects/{ItemDropBounce,Bwoop}.wav` | HEX-113, HEX-406, HEX-410, HEX-416, HEX-419–420 |
| Building, sign, light and destination facings, BBDO/P | `src/{catalog,editor,story,destination}.c`, `src/platform/input.c`, `src/core/{day.h,day.c,day_save.c,destinations.c,save.c}`, `src/render/{signage,lighting}.{c,h}`, `src/render/{art.h,sprites.c}`, `src/ui/{menus,neighborhood,decor,destination,widgets}.c`, `src/ui/widgets.h`, `tests/{core,catalog,decor,editor,day_save,fields,destinations}_test.c`. | HEX-215, HEX-218, HEX-418 |
| Per-task cooldowns, live countdowns, BBDD | `src/core/{day.h,day.c,work.c,fishing.c,day_save.c}`, `src/ui/{activities,work,widgets,fishing,fields}.c`, `tests/{activities,work,fishing,fields,destinations,day_save}_test.c` | HEX-286–288 |
| Pineapple growth and pickups | `src/core/{day.c,production.c,production.h}`, `src/ui/{production,pickups,level}.c`, `tests/{jelly_food,production,day_save}_test.c` | HEX-312–313 |
| Editable destination maps, sites, cameras and BBDE | `src/core/{destinations.c,day.h,day.c,day_save.c}`, `src/destination.c`, `src/ui/{destination,fields,menus,neighborhood,pickups}.c`, `src/render/{destination_land.c,sprites.c,art.h}`, `src/platform/{input,loop}.c`, `tests/{destinations,fields,day_save}_test.c` | HEX-313–315, HEX-319 |
| Story-only sign picking and travel | `src/render/town.c`, `src/story.c`, `tests/fields_test.c`. The picker accepts Story lot kinds independently of the Sandbox catalog. Tests pick lettering through the actual alpha masks of both travel signs. | HEX-319–320 |
| Continuous beach, animated northern shoreline, pier and camera | `src/render/destination_land.c`, `src/destination.c`, `tests/fields_test.c` | HEX-319 |
| Fields and beach artwork | `assets/desktop/{jelly-trap,sand-stadium,sand-castle}.aseprite` → corresponding PNGs. `assets/moves-in/shared/frames/debrisdeco/GooLagoonSign.png`, `src/catalog.{c,h}` (ID 88) | HEX-316–318, HEX-320 |
| Once-only level rewards | `src/core/level.{h,c}`, `src/core/{day,work,fishing,quests,destinations}.c`, `src/{story.c,game.h}`, `src/ui/{menus,level}.c`, `src/platform/loop.c`, `tests/level_test.c` | HEX-248 |
| Croutons (product 93) | `assets/moves-in/shared/frames/debrisdeco/Crutons.png`, `src/render/sprites.c` | HEX-347 |
| Sea Sir Salad (product 31) | `assets/moves-in/shared/frames/debrisdeco/CaesarSalad.png`, `src/render/sprites.c` | HEX-346 |
| Compound quest goals, discovery and timed recipes | `src/core/{quests,production,day}.{c,h}`, `src/core/day_save.c`, `src/{story.c,game.h}`, `src/platform/loop.c`, `src/ui/{menus,tasks,production,wishes,story}.c`, `tests/{quests,discovery,day_save,production,jelly_food}_test.c`. Source `assets/moves-in/source/obb/assets/Quests/q_3.json` 40080–40089, `Spreadsheets/export/{Recipes,Resources}.csv`. | HEX-250–251, HEX-265 |
| Default resident preferences and compatibility | `src/core/preferences.{c,h}`, `src/core/day.c`, `tests/{preferences,day,jelly_food,juice}_test.c`. `assets/moves-in/source/obb/assets/Spreadsheets/export/{Units,Wishtables,Resources}.csv` | HEX-260 |
| Five opening conversations | `src/{dialogue.h,dialogue_lines.c,game.h,story.c,editor.c}`, `src/ui/{dialogue,menus}.c`, `src/platform/{loop,input}.c`, `tests/dialogue_test.c`. Source `assets/moves-in/source/obb/assets/Spreadsheets/export/Dialogs.csv`, `assets/moves-in/data/localization-data/EN_Sheet1.xml` | HEX-252 |
| SpongeBob greetings and completion | `src/{audio.h,game.h,story.c}`, `src/platform/{loop.c,mixer.c,mixer.h}`, `assets/moves-in/characters/spongebob/voice/en/{SB554,SB722,SB293}_EN.wav` | HEX-268, HEX-348 |
| Man Ray voice and Jail latch | `src/{audio.h,story.c,render/walk.c}`, `src/platform/{mixer.c,mixer.h}`, `tests/{manray_audio,manray_walk,jail}_test.c`, `CMakeLists.txt`, `docs/runtime-assets.tsv`, `packaging/controls.txt`, `assets/moves-in/characters/man-ray/voice/en/MR_{4,43,44,46,50,97,366}_EN.wav`, `assets/moves-in/audio/effects/SB_JAIL_CLOSE_FX.wav` | HEX-268, [HEX-597](https://linear.app/hexdigest/issue/HEX-597) · Jail welcome 4, touch 44/46/50, task 120 start 43. Desktop choices: JailClose on entry, 366 after the meal and 97 on collection. See `assets/moves-in/catalog/sound-events.tsv` and `assets/moves-in/source/obb/assets/Spreadsheets/export/{CharacterBuildings,Tasks,Sound}.csv`. |
| Reef Cinema, alternate Dave assignment | `src/core/{day.h,day.c,day_save.c,work.c}`, `src/{story.c,game.h}`, `src/render/walk.{c,h}`, `src/ui/{neighborhood,activities,work}.c`, `tests/{cinema,day_save}_test.c`. Source `assets/moves-in/characters/gene/frames/building/ReefCinema.png`, `Tasks.csv` DID 24. | HEX-249 |
| Movie night, imaginary Mars trip and BBE2 | `CMakeLists.txt`, `src/core/{day.h,day.c,work.c,day_save.c}`, `src/{game.h,story.c}`, `src/platform/{input,loop}.c`, `src/render/{walk.h,walk.c,town.c}`, `src/ui/{outings,activities,work,decor,neighborhood,menus,fishing,fields,school,tiki}.c`, `src/ui/widgets.h`, `tests/{outings,day_save}_test.c`, `docs/progression.html`. Uses Reef Cinema above and `assets/moves-in/shared/frames/obj_portraits/Rocket.png`. Source `assets/moves-in/source/obb/assets/Quests/q_0.json` 3306, 3726, 3728 and `Spreadsheets/export/Tasks.csv` DIDs 213/203, 607/608. | [HEX-108](https://linear.app/hexdigest/issue/HEX-108), HEX-343–344 |
| Plankton's move-in and original movie | `src/core/{day.h,day.c,day_save.c,preferences.c}`, `src/{story.c,game.h}`, `src/platform/{loop.c,intro.c,intro.h}`, `src/ui/{neighborhood,level,title}.c`, `tests/{plankton,day_save}_test.c`. `assets/moves-in/characters/plankton/{frames/building/ChumBucket.png,video/3_plankton.m4v,obb/portraits/}`. | HEX-144, HEX-349 |
| Padded karate headguard, arm reach and depth | `assets/desktop/karate-headguard.aseprite` → `assets/desktop/karate-headguard.png`. `src/render/{actors.c,sprites.c,art.h}`. | HEX-245, HEX-350 |
| Recipe book and sales | `src/core/selling.{c,h}`, `src/ui/{story,recipes,menus}.c`, `src/{story,editor}.c`, `tests/{selling,pantry}_test.c` | HEX-253, HEX-263 |
| Recipe book and Pantry/Sell overflow | `src/{game.h,story.c}`, `src/ui/{widgets.h,recipes.c,story.c}`, `tests/pantry_test.c`. Above 26 recipes or 28 visible stacks, the respective panel shows 24 per page. Back retraces ingredient links. | HEX-521 |
| Expansion and rivalry conversations | `src/{dialogue_lines.c,dialogue.h,story.c,editor.c}`, `src/platform/loop.c`, `src/ui/{activities,dialogue}.c`, `src/core/day_save.c`, `tests/{plankton,dialogue}_test.c`. `assets/moves-in/characters/karen/obb/portraits/Portrait_Karen.png` | HEX-267, HEX-278, HEX-351 |
| Plankton's drum, two mallets and parade | `tools/rigs/export.py`, `src/core/{day.h,work.c,day_save.c}`, `src/render/{walk,actors,routines,sprites}.c`, `src/ui/{activities,work}.c`, `src/platform/{loop.c,mixer.c,mixer.h}`, `tests/{drumming,rig_data,day_save}_test.c`. `assets/moves-in/characters/plankton/obb/props/Plankton_props.png`, `assets/moves-in/characters/plankton/animations/Plankton_S_{WalkDrum,DrumWalk}.json`. Synthesized hits follow frames 0, 8, 20, 30, 41 and 50; the first of four bars is accented. | HEX-110, HEX-336, HEX-352 |
| Active grill and alternate facing | `assets/moves-in/characters/mr-krabs/frames/building/KrustyKrab{,_producing}.png`, `src/render/{art.h,sprites.c,town.c,signage.c}`, `tests/picking_test.c`. Four frames at 3 fps. Source stride 686×568, visible 682×546, width 244, anchor .72, 3×5 footprint. | HEX-16 |
| Garden states at the Seed Shop | `assets/moves-in/shared/frames/debrisdeco/GardenPlot_{PreOpen,Blank}.png`, `{Lettuce,Tomato,Onion}_{Seeded,HalfGrown,FullGrown}.png` in the same folder. `src/render/{art.h,sprites.c,town.c}`, `tests/picking_test.c`. Before Pineapple placement show the closed sign. All stages share a 64-wide base, anchor .50 and one cell. | HEX-19 |
| Film Collection, unlocks, playback and media staging | `src/ui/{films,menus}.c`, `src/ui/widgets.h`, `src/{game.h,story.c,editor.c}`, `src/platform/{input.c,loop.c,mixer.c,intro.h,intro.c}`, `CMakeLists.txt`, `tests/films_test.c`. Source `assets/moves-in/characters/{mr-krabs/video/5_krabs,spongebob/video/7_spongebob,plankton/video/3_plankton}.m4v` | HEX-269, HEX-353–355 |
| Larry, welcome quest, Gym, solo workout, Lagoon and BBDL | `src/core/{day.h,day.c,day_save.c,preferences.c,work.c}`, `src/{game.h,story.c,destination.c}`, `src/ui/{tasks,widgets,level,neighborhood,activities,work,pickups,beach,destination}.c`, `src/render/{town,walk,lighting,meal,mood,rig_mood,actors,sprites}.c`, `tests/{larry,commute,day_save,plankton,mood,rig_data}_test.c`. Supplied `assets/moves-in/characters/larry/{frames/building/Gym.png,obb/portraits/Portrait_Larry.png,animations/}`. CharacterBuildings 1009, unit 3013, wish table 19; Tasks 100, 102 and 87. The two barbells use the original shoulder and elbow chains. | HEX-42, HEX-111, HEX-143, HEX-327, HEX-341, HEX-345, HEX-403–404 |
| Larry's rescue ring | `src/render/{actors.c,art.h,life_ring.c}`, `src/ui/beach.c`, `CMakeLists.txt`. The raised right claw holds the top grab loop, suspending the shaded 3D float and red bindings underneath. Inspired by `assets/moves-in/shared/frames/debrisdeco/LifePreserver.png`. | HEX-539 |
| Lagoon surf | `src/render/{art.h,sprites.c,destination_land.c}`, `src/destination.c`. Three background swimmers reuse `assets/moves-in/characters/{sophie,tyler,martha}/portraits/Portrait_{Sophie,Tyler,Martha}.png` respectively. Martha leaves the water once she lives in town. | HEX-541, HEX-297 |
| Mrs. Puff, Boating School, Fry Cook Museum, home visits, lessons and BBDM | `src/core/{day.h,day.c,day_save.c,preferences.c,work.c}`, `src/{game.h,story.c}`, `src/platform/{loop,input}.c`, `src/ui/{school,neighborhood,activities,work,menus,level,pickups}.c`, `src/ui/widgets.h`, `src/render/{art.h,school.c,town.c,walk.c,lighting.c,signage.c,actors.c,meal.c,mood.c,rig_mood.c,sprites.c}`, `tests/{school,commute,mood,rig_data,day_save}_test.c`. Supplied `assets/moves-in/shared/frames/{building/BoatingSchool.png,debrisdeco/Boat1.png}`, `assets/moves-in/characters/{mrs-puff/frames/building/MrsPuffsHouse.png,king-neptune/frames/building/FryCookMuseum.png}`, `assets/moves-in/characters/mrs-puff/obb/portraits/Portrait_MrsPuff{,_Puffed}.png`. | HEX-38, HEX-112–113, HEX-148, HEX-328, HEX-405–410 |
| Outdoor assignments, cooldowns and collections | `src/core/{day.h,work.c,fishing.c}`, `src/{game.h,story.c}`, `src/ui/{activities,work,wishes,fields,fishing,pickups}.c`, `src/platform/{loop,input}.c`, `tests/{activities,work,commute}_test.c` | HEX-196, HEX-213–214, HEX-221, HEX-225 |
| Outdoor performance drawing and walking | `src/render/{town,routines,walk}.c`, `src/render/walk.h`. Patrick uses `assets/moves-in/characters/patrick/{frames/building/PatricksRock.png,obb/portraits/Portrait_Patrick.png}`. Solo references: `assets/moves-in/source/obb/assets/Spreadsheets/export/Tasks.csv` DIDs 25, 41, 86, 31, 104. | HEX-110 (Squidward), HEX-222–224, HEX-226 |
| Dave's camera and Judy's bun | `assets/desktop/{sightseeing-camera,fresh-bun}.svg` → matching PNGs (rsvg-convert), `CMakeLists.txt`, `src/{game.h,render/art.h,render/sprites.c,render/actors.c,render/routines.c,ui/activities.c}`. In each cast cell the near fin overlaps the prop. Dave's straps run to the collar. Judy's fin curves under the roll; the inventory keeps `shared/frames/debrisdeco/Bun.png`. Flash and steam follow the same grip in town and the job preview. | HEX-542, HEX-546, HEX-544 |
| Goo Lagoon contest bars | `assets/desktop/contest-barbell.svg` → `assets/desktop/contest-barbell.png` (rsvg-convert), `CMakeLists.txt`, `src/{render/art.h,render/sprites.c,render/actors.c,ui/beach.c}`. The top row passes behind Larry's pincer openings. Sandy uses the center span behind her helmet and the second row in front of her sleeves and tail. Glove reference: `assets/moves-in/characters/sandy/props/Sandy_Prop.png`. | HEX-542, HEX-421 |
| Patrick's airborne rock and stationary sand | `assets/desktop/patrick-rock-lift.aseprite` → `assets/desktop/{patrick-rock-lift,patrick-rock-sand}.png`. Original dome and aerial plus a rounded underside; the separate sand rim stays at the footprint. `src/render/{actors,town,routines,sprites,lighting}.c`, `src/render/art.h`, `src/ui/{activities,work}.c` | HEX-222, HEX-246 |
| Stationary activity popup | `src/game.h`, `src/story.c`, `src/ui/activities.c`, `tests/activities_test.c`. `pin_activity_popup` chooses its bounds once on selection. | HEX-213 |
| SpongeBob's articulated meal | `assets/desktop/rigs/spongebob.rig`, `tools/rigs/export.py`, `src/{game.h,render/actors.c,render/art.h,render/meal.c,render/companions.c,render/sprites.c}`, `tests/rig_data_test.c`, `docs/runtime-assets.tsv`. Clip 4 uses the 50 supplied Eating frames. Retarget `BN_MOUTH_OPENMOUTH` and `BN_MOUTH_SMILEOPEN` to the town skin; mouth vertices 8–11 provide a separate food socket. | HEX-311 |
| Independent drink and solid meal playback | `assets/moves-in/audio/effects/{Drink,Eat}.wav`, `src/audio.h`, `src/platform/mixer.{h,c}`, `src/core/production.{c,h}`, `src/render/meal.c`, `src/story.c`, `tests/juice_test.c`. | HEX-92, HEX-247 |
| Clarinet, moving model arms and musical phrases | `assets/desktop/clarinet.wav` (3 s mono 48 kHz), `assets/moves-in/shared/frames/debrisdeco/Icon_Clarinet.png` (menu), `src/render/{sprites.c,art.h,town.c,walk.c,actors.c}`, `src/platform/{loop,mixer}.c`, `tests/encounters_test.c`. Former portrait prototype `assets/desktop/clarinet-player.{aseprite,png}` is reference only. The playing model uses the original body, both wrist/finger chains, blowing mouth and hand-mounted instrument. | HEX-191–192, HEX-195, HEX-223, HEX-232 |
| Squilliam's hand mirror | `assets/moves-in/characters/squilliam/obb/props/Squilliam_T.png`, `tools/rigs/export.py` → `assets/desktop/rigs/squilliam.rig`. He grooms his unibrow with a gold mirror; the supplied data has no comb. The mirror stays in his right hand in clips 2 (walking) and 3 (standing), and his left hand strokes the brow while he stands. The supplied art has no icon for it, so `sprites.c` cuts one from the prop for his work menu. | HEX-292, HEX-43 |
| Skeletal models, animation sampling and rendering | `tools/rigs/{model,curves,export}.py`, `assets/desktop/rigs/`, `src/render/{rig_data.h,rig_data.c,rig_mood.c,actors.c,art.h,sprites.c,town.c,routines.c,walk.c,meal.c}`, `src/game.h`, `src/platform/loop.c`, `src/ui/{fields,work}.c`, `tests/rig_data_test.c`. See **Character models** below. | HEX-73, HEX-227–232 |
| Karate travel, concurrency, rewards and menus | `src/core/{day.h,work.c,day_save.c}`, `src/render/{walk.h,walk.c,actors.c,routines.c,landscape.c}`, `src/{game.h,story.c}`, `src/ui/{work,activities,fields,fishing,wishes}.c`, `tests/{activities,work,commute,day_save}_test.c` | HEX-117, HEX-241–245 |
| Directional shadows, shaded swimmers and sign | `src/render/{shadows.c,shadows.h,lighting.c,encounters.c,jellies.c,jelly_art.c,town.c}`, `tests/lighting_test.c` | HEX-193–194, HEX-197 |
| Series decorations, stable IDs 75–87 | `src/catalog.{c,h}`, `src/ui/{decor,menus,neighborhood}.c`, `src/render/{town,lighting}.c`, `tests/decor_test.c`. Source paths below. | HEX-198–212 |
| Story decoration storage and BBE5 | `src/core/{day.h,day.c,quests.c,work.c,day_save.c}`, `src/{game.h,story.c,editor.c}`, `src/ui/{activities,decor,menus,neighborhood,outings,widgets}.c`, `src/ui/widgets.h`, `tests/{decor,outings}_test.c`, `docs/progression.html`, `packaging/controls.txt`. Desktop eligibility uses the single-copy Decor collection, not the sale column in `assets/moves-in/source/obb/assets/Spreadsheets/export/ItemIdentities.csv` or the building flags in `RentOnlyBuildings.csv`. | HEX-257 |
| Sand export and diamond alignment | `assets/moves-in/shared/frames/terrainsheet/sand.png`, `assets/moves-in/data/atlas-data/terrainsheet.json`, `src/render/{sprites,landscape,projection}.c`, `src/editor.c`, `tests/projection_test.c`. Supplied 128×128 crop at (2,399) of a 1024×1024 atlas; untrimmed, unrotated, zero offset. Center anchor (64,64) maps to the 64×32 diamond center at 100%. Shared edges select the higher coordinate. Native and in-town 3×3 examples on the ticket. | HEX-14, HEX-84 |
| Turn buildings and preserve shop lettering | `src/render/{signage.c,signage.h,town.c,walk.c,lighting.c}`, `src/core/{town.h,grid.c,day.c,save.c,streets.c}`, `src/{editor,story}.c`, `src/ui/menus.c`, `src/platform/input.c`, `tests/{core,editor,picking,commute}_test.c`. | HEX-215–218 |
| Story paving, connected strokes, projected routes and road-only undo | `src/{game.h,editor.c,story.c,editor.h}`, `src/platform/input.c`, `src/ui/{menus,neighborhood}.c`, `src/render/{town,landscape,walk}.c`, `src/core/{day,streets}.c`, `tests/{editor,day,streets,picking,commute,visits}_test.c` | HEX-219–220 |
| BBD8, BBD9, BBDA and BBDB save extensions | `src/core/{day.h,day_save.c}`, `tests/day_save_test.c` | HEX-198, HEX-218, HEX-220–221 |
| Time of day, window stencils, per-lamp diffuse light and preview | `src/core/day.h`, `src/platform/loop.c`, `src/render/{lighting.h,lighting.c,art.h,sprites.c,town.c}`, `src/ui/decor.c`, `tests/lighting_test.c` | HEX-179, HEX-181, HEX-187, HEX-190 |
| Light from windows and lamps onto sand and paths | `src/render/{lighting.h,lighting.c,town.c}`, `src/ui/decor.c`, `tests/lighting_test.c`. Draw the broad pool behind the silhouettes, then the pane or dome interior, then a soft wash from the source to the ground. The lamp preview uses the same shade positions and falloff. Colored bulbs keep to a small halo and share one warm pool. | [HEX-483](https://linear.app/hexdigest/issue/HEX-483), [HEX-490](https://linear.app/hexdigest/issue/HEX-490), HEX-305 |
| Treedome interior after dark | `src/render/{lighting.h,lighting.c,town.c,actors.c,school.c,shadows.c}`, `src/game.h`, `tests/lighting_test.c`. Full-color light textures are made at load from the supplied Treedome and the rear atlas. The depth-only cutout pass protects moving silhouettes in front of the garden. | [HEX-483](https://linear.app/hexdigest/issue/HEX-483) |
| Patrick’s street nap lighting | `src/render/{town.c,encounters.c,encounters.h,lighting.c}`. Finish the street before the sky pass, then light Patrick’s sideways pose on the same pass as pedestrians. His floating Zs use the foreground tint. | [HEX-484](https://linear.app/hexdigest/issue/HEX-484) |
| Giant bubble, wish and rent lighting | `src/render/{lighting.h,lighting.c,bubble_ride.c}`, `src/ui/{wishes,pickups}.c`. `bubble_tint()` follows the sky across dawn, noon, dusk and night. | HEX-547 |
| Night lighting across town and destinations | `src/game.h`, `src/render/{town.c,lighting.c,lighting.h,actors.c,art.h,fur.c,encounters.c,encounters.h,walk.c}`, `src/ui/{finds,pickups,activities,destination,leash,outings}.c`, `src/ui/widgets.h`, `tests/lighting_test.c`. Draw physical poses and finds before the sky. Replay their silhouettes with the cutout shader for ground light, glass and the Treedome. Keep emitting bulbs, previews and sky-tinted bubbles above the street. | [HEX-568](https://linear.app/hexdigest/issue/HEX-568), HEX-282, HEX-306 |
| Bubble passenger and Patrick’s net mishap | `src/{game.h,story.c}`, `src/render/{encounters.h,encounters.c,bubble_ride.c,walk.c,actors.c,rig_mood.c,lighting.c,net.h,net.c,town.c}`, `tests/{bubble_ride,encounters,retreat}_test.c`, `CMakeLists.txt`. Reuses SpongeBob’s `SpongeBob_S_IdleBubble` wand clip, the cast rigs and net, with `assets/moves-in/audio/effects/{BubbleWoosh,SB_NET_FX,Pop}.wav`. | HEX-326, HEX-338, HEX-560 |
| Random city events and animation | `src/render/{encounters.h,encounters.c,walk.h,walk.c,gary.c,actors.c,rig_mood.c,town.c}`, `src/game.h`, `tests/{encounters,walk,gary}_test.c`. Shared clock, encounter eligibility, facing, raised fins, stumble and two-step. | HEX-116, HEX-334, HEX-337, HEX-548–549, HEX-551 |
| Citizen stumble voice | `src/audio.h`, `src/platform/mixer.c`, `assets/moves-in/characters/bottomite/voice/en/Bottomite1_17_EN.wav` (`Citizen_Ouch` in `assets/moves-in/catalog/sound-events.tsv`). Effects volume and mute apply to the yelp. | HEX-550 |
| Street sounds and wordless stumble | `src/audio.h`, `src/render/encounters.{c,h}`, `src/platform/mixer.{c,h}`, `tests/encounters_test.c`. The mixer plays each beat once, independently of player actions. Greeting chirps and snoring are generated in the mixer. Supplied `assets/moves-in/audio/effects/{SB_BANJO_FX,BubbleWoosh,Pop}.wav`, `assets/moves-in/characters/mr-krabs/voice/en/MrKrabs_44_EN.wav`. | HEX-557–558 |
| Mr. Krabs’ coin dash voice | `assets/desktop/krabs-money.wav` · Consecutive “Money, money, money!” calls from `assets/moves-in/characters/mr-krabs/voice/en/MrKrabs_161_EN.wav` (`MK_MoneyGonnaMakeMoney`), samples `[42777,78849)` at 44.1 kHz mono PCM16, 10 ms sine-squared fade in and 60 ms cosine-squared fade out. `CMakeLists.txt`, `src/platform/mixer.c`. | HEX-559 |
| Decor, lights, moves, refunds, Sandbox undo and saves | `src/catalog.{c,h}`, `src/core/{day.c,grid.c,town.h,save.c}`, `src/{editor,story}.c`, `src/ui/{menus,neighborhood,decor}.c`, `tests/{decor,core}_test.c` | HEX-167, HEX-179–189 |
| Player's Hall Monitor screenshot adaptation | `assets/desktop/wanted-poster.aseprite` → `assets/desktop/wanted-poster.png` · post, paper, lettering, yellow sketch | HEX-168, HEX-186 |
| Streetlamp variants and supplied lighting | `assets/desktop/{twin-light,sunset-light}.aseprite` → matching PNGs. Source `assets/moves-in/shared/frames/debrisdeco/{StreetLight,Lantern,SpookyGasLamp,JackOLantern,TikiTorch_dual}.png` | HEX-180, HEX-182–185, HEX-188–189 |
| Planner, character chains and rewards | `src/ui/{tasks,level,neighborhood}.c`, `src/core/quests.{h,c}`, `src/story.c`, `tests/quests_test.c` | HEX-141, HEX-177 |
| Residents and homes | `src/core/day.c`, `src/ui/title.c`, `src/render/{walk,mood,town,meal,sprites}.c`, `assets/moves-in/characters/{sandy,judy,harry}/obb/portraits/`, `assets/moves-in/shared/frames/building_accents/{FishHouse1_Rust,FishHouse4_Green}.png`, `assets/moves-in/characters/sandy/frames/building/Treedome.png`, `assets/moves-in/characters/sandy/video/2_sandy.m4v`, `src/platform/intro.{h,c}` | HEX-145, HEX-147, HEX-170, HEX-173 |
| Fruit, drinks, pantry, Wishes and two new stations | `src/core/production.{c,h}`, `src/core/day.c`, `src/ui/{production,story,pickups,wishes}.c`, `tests/juice_test.c`, `assets/moves-in/shared/frames/debrisdeco/{Apple,Orange,AppleJuice,OrangeJuice}.png`, `assets/moves-in/shared/frames/building/{BargNMart,JuiceBar}.png` | HEX-166, HEX-169, HEX-171, HEX-176, HEX-178 |
| Fields travel, selection, catches, net animation and sign | `src/core/fishing.c`, `src/ui/{fields,fishing}.c`, `src/story.c`, `tests/fields_test.c`. `assets/desktop/fields-sign.aseprite` → `assets/desktop/fields-sign.png` uses `assets/moves-in/shared/frames/debrisdeco/JellyfishFieldSign.png` with an arrow instead of the original “Coming Soon”. | HEX-107, HEX-174 |
| Indoor work, commutes, pointer capture | `src/core/work.c`, `src/ui/work.c`, `src/platform/{input,loop}.c`, `src/render/walk.{c,h}`, `src/story.c`, `tests/{commute,work,walk,fish_walk,visits}_test.c` | HEX-105, HEX-162–165 |
| Pineapple party | `src/render/party.{c,h}`, `src/platform/mixer.{c,h}`, `assets/desktop/stadium-rave.ogg`. Player-selected [Stadium Rave recording](https://youtu.be/HsSHdHjHtOY), 48 kHz stereo. Removed the quiet lead-in; 92.16 s loop (192 beats). | HEX-115, HEX-175 |
| Spontaneous town reactions | `src/render/encounters.{c,h}`, `src/render/town.c`, `tests/encounters_test.c` | HEX-109, HEX-116, HEX-161 |
| BBD7 migration, validation and round trips | `src/core/day_save.c`, `tests/day_save_test.c` | HEX-164, HEX-172 |
| Named save cards and new / continue / delete flow | `src/ui/title.c`, `src/platform/loop.c`, `src/editor.c`, `src/platform/input.c` | HEX-70 |
| Community beta notice and contact hook | `src/ui/title.c`, `src/game.h`, `src/editor.c`, `src/platform/loop.c`. The selector alone handles `ACT_CONTACT` on a matching press and release. | [HEX-499](https://linear.app/hexdigest/issue/HEX-499) |
| Skippable intro with video and sound | `src/platform/intro.h`, `src/platform/intro.c` | HEX-72 |
| First opening movies | `src/platform/loop.c`, `src/platform/intro.c`, `src/story.c`, `assets/moves-in/characters/patrick/video/4_patrick.m4v`, `assets/moves-in/characters/squidward/video/6_squidward.m4v` | HEX-121 |
| Patrick and Squidward move-ins | `src/core/day.h`, `src/core/day.c`, `src/story.c`, `src/ui/neighborhood.c`, `src/ui/tasks.c`, `src/ui/title.c`. Coin costs and rents: `assets/moves-in/source/obb/assets/Spreadsheets/export/{ItemIdentities,CharacterBuildings}.csv`, DIDs 1017 and 1016. | HEX-106, HEX-118–119, HEX-122–123 |
| Independent moves, extra plots and save migration | `src/core/day_save.c`, `tests/day_save_test.c`, `tests/day_test.c` | HEX-124, HEX-127 |
| Expanded station slots, per-plot jobs and order milestones | `src/core/production.h`, `src/core/production.c`, `src/core/day.c`, `src/ui/{neighborhood,tasks,production,pickups}.c`, `src/render/town.c`, `src/story.c`, `tests/{production,story}_test.c` | HEX-125–129 |
| Town level, population and progress panel | `src/core/level.h`, `src/core/level.c`, `src/ui/level.c`, `src/ui/story.c`, `tests/level_test.c`, `assets/moves-in/source/obb/assets/Spreadsheets/export/Leveling.csv` | HEX-141–142 |
| Daily reward card and BBE1 | `src/core/{daily.h,daily.c,day.h,day.c,day_save.c}`, `src/{game.h,story.c,editor.c}`, `src/platform/{loop,mixer}.c`, `src/ui/{story.c,level.c,menus.c,widgets.h}`, `CMakeLists.txt`, `tests/{daily,day_save,story}_test.c`. See the level table above and `assets/moves-in/data/localization-data/EN_Sheet1.xml`. | HEX-284, HEX-561–563 |
| Daily bonus · Today panel | `assets/moves-in/shared/frames/SpongebobUI/DailyBonus_TodayPanel.png` at the supplied 178:200 aspect, `src/render/{art.h,sprites.c}`. | HEX-564 |
| Level 6–10 job bonuses | `src/core/{level.h,level.c,day.c,production.h,production.c,day_save.c}`, `src/ui/{level,production,tasks}.c`, `src/{game.h,story.c,platform/loop.c,render/town.c}`, `tests/{level,production,chum,juice,story,day_save}_test.c` | [HEX-255](https://linear.app/hexdigest/issue/HEX-255) |
| Barg'N-Mart ingredient specials and BBDS | `src/core/{market.c,day.h,day.c,day_save.c,branch_jobs.c}`, `src/game.h`, `src/story.c`, `src/ui/{production,neighborhood}.c`, `tests/{market,day_save,juice,pantry,passport}_test.c`, `assets/moves-in/source/obb/assets/Spreadsheets/export/{Vendors,VendingStock}.csv` | [HEX-271](https://linear.app/hexdigest/issue/HEX-271) · `city_market_buy` checks the same shared capacity as the Buy button. |
| Click-away selection and resident hints | `src/editor.c`, `src/platform/input.c`, `src/story.c`, `src/clearing.c`, `tests/editor_test.c` | HEX-120 |
| Expressions and patience | `src/render/{mood.h,mood.c,rig_mood.c,actors.c,sprites.c,town.c}`, `tests/mood_test.c`. `assets/desktop/moods.aseprite` → `assets/desktop/moods.png`. Columns in resident order, rows happy, curious and impatient, 128×256 with 8 px gutters. Squidward has separate weights and smile timing. His default panel and gallery portrait is `assets/moves-in/characters/squidward/obb/portraits/Squidward_Annoyed.png`. The original `Portrait_Squidward.png` remains a source reference. | HEX-132–138 |
| Patrick and Squidward meal faces | `assets/desktop/neighbor-meals.aseprite` → `assets/desktop/neighbor-meals.png`, `src/render/meal.c`. Patrick then Squidward, open bite above chew. | HEX-118–119 |
| Wild jellyfish motion and palettes | `src/game.h`, `src/core/city.{c,h}`, `src/render/{jellies.h,jellies.c,jelly_art.c,town.c,companions.c}`, `tests/{jellies,camera_sim}_test.c`. Three city swimmers at most. Local fishing targets and the leash take priority over ambient swimmers. No click capture. | HEX-139–140 |
| Net Store, planning and fishing controls | `src/catalog.h`, `src/catalog.c`, `src/core/day.c`, `src/story.c`, `src/ui/{neighborhood,tasks,level,fishing,story,menus}.c`, `src/platform/input.c`, `src/game.h` | HEX-101–103 |
| Net Store and menu icon | `assets/desktop/net-store.aseprite` → `assets/desktop/net-store.png`. Adapted from `assets/moves-in/shared/frames/building/BubbleStand.png`, `assets/moves-in/shared/frames/debrisdeco/Icon_JellyFishNet.png`. Sound `assets/moves-in/audio/effects/SB_NET_FX.wav`, `src/platform/mixer.c`. | HEX-153 |
| Shared rarity weights, two-minute trips, claims and persistence | `src/core/fishing.c`, `src/core/day.h`, `src/core/day_save.c`, `src/platform/loop.c`, `tests/{fishing,fishing_story,day_save,jellies}_test.c` | HEX-149–151 |
| Group pursuit, target, net swings and queued home routes | `src/render/{walk.h,walk.c,town.c}`, `tests/fish_walk_test.c` | HEX-152 |
| Jelly recipes, diet rules and kitchen interaction | `src/core/{day.c,production.c,production.h}`, `src/ui/{wishes,production,story,pickups}.c`, `src/story.c`, `src/render/meal.c`, `tests/{day,production,jelly_food}_test.c`. See `assets/moves-in/source/obb/assets/Spreadsheets/export/{Recipes,Resources,Units,Wishtables}.csv` (92, 96, 32; units 3016, 3052). | HEX-104, HEX-155–157 |
| Toast, Jellied Toast and Jelly Patty | `assets/moves-in/shared/frames/debrisdeco/{Toast,Toast_Jam,JellyPatty}.png`, `src/render/sprites.c` | HEX-154, HEX-158–159 |
| Home door transfers and passing | `src/render/walk.c`, `src/render/town.c`, `tests/traffic_test.c`, `tests/visits_test.c` | HEX-130–131 |
| Winter audio and gift descriptions | `src/{audio.h,story_season.c,ui/decor.c}`, `src/platform/mixer.{h,c}`, `tests/{season_audio,season_play}_test.c`, `docs/runtime-assets.tsv`, `CMakeLists.txt`, `packaging/controls.txt` | HEX-285, HEX-305 · `assets/moves-in/data/localization-data/EN_Sheet1.xml` supplies all 14 `!!BLDG_NAME_*_DESC` entries. Audio sources and assignments below. |
| Mixer, loop transitions, effect paths and preferences | `src/audio.h`, `src/platform/mixer.h`, `src/platform/mixer.c`, `src/platform/loop.c` | HEX-77, HEX-78 |
| Settings audio levels and mute controls | `src/ui/menus.c`, `src/ui/title.c`, `src/platform/input.c`, `src/editor.c`, `src/story.c` | HEX-76, HEX-78, HEX-569 |
| First neighborhood, prerequisites, milestones, rewards and repeat wishes | `src/core/day.h`, `src/core/day.c`, `src/story.c` | HEX-8, HEX-9, HEX-61 |
| Inventory and timed recipes | `src/core/production.h`, `src/core/production.c` | HEX-5 |
| Versioned, checksummed town slots | `src/core/day_save.c` | HEX-74, HEX-10 |
| Building-specific production, pantry, location hints, balances | `src/ui/production.c`, `src/ui/story.c`, `src/ui/tasks.c`, `src/story.c` | HEX-66, HEX-85 |
| Single-column Wishes tray, scroll, moving targets, drag capture and payout | `src/ui/wishes.c`, `src/ui/widgets.h`, `src/platform/input.c`, `src/story.c`, `src/ui/pickups.c`, `tests/juice_test.c` | HEX-61, HEX-87, HEX-356 |
| HUD rail, payout endpoints and fixed journal tabs | `src/ui/{menus,story,decor,pickups,widgets,tasks}.c` | HEX-357–358 |
| High-resolution Move, Pantry and Build buttons | `assets/desktop/hud-{move,pantry,build}.{aseprite,png}`, `src/render/sprites.c`, `CMakeLists.txt`, `docs/runtime-assets.tsv` | HEX-357 · Export each 512×512 RGBA frame without trimming. Keep the labels and hit areas in `src/ui/{story,widgets}.c`. The wood comes from `assets/moves-in/shared/frames/SpongebobUI/MenuButton_blank.png`, the house from `assets/moves-in/characters/spongebob/frames/building/PineappleHouse.png`. The original `EditToggle_Building.png`, `InventoryIcon_Big.png` and `StoreIcon_Big.png` remain in the local import as references. |
| Seeded meal demand, expiry, no-penalty refresh and lesson retries | `src/core/{day.c,day.h,preferences.c}`, `src/platform/loop.c`, `src/ui/wishes.c`, `tests/{preferences,day,jelly_food}_test.c` | HEX-359–360 |
| Story construction, dynamic striped sign, earned jelly skips and save extension | `src/core/{day.h,day.c,day_save.c}`, `src/{story,editor}.c`, `src/platform/loop.c`, `src/render/{town,lighting}.c`, `src/ui/{construction,level,tasks,neighborhood,fishing,menus}.c`, `tests/{day,story,day_save,dialogue,plankton}_test.c` | HEX-258, HEX-362–363, HEX-365 |
| Permanent station efficiency and Shift-click batches | `src/core/day.c`, `src/{game.h,story.c,editor.c}`, `src/ui/{production,recipes}.c`, `src/platform/input.c`, `tests/{juice,pantry}_test.c` | HEX-364, HEX-385 |
| Temporary production boosts, unscaled timers and BBDK | `src/core/{day.h,day.c,day_save.c}`, `src/{game.h,story.c}`, `src/platform/loop.c`, `src/ui/{production,recipes,tasks}.c`, `tests/{pantry,day_save}_test.c` | HEX-364, HEX-400–401 |
| Per-item limits, growth by station, blocked pickup and discard | `src/core/{production.h,production.c,day.h,day.c}`, `src/{editor.c,game.h,story.c}`, `src/ui/{menus,production,story,widgets,pickups,recipes,neighborhood}.c`, `src/ui/widgets.h`, `tests/{production,day_save,pantry}_test.c` | HEX-402 |
| Patrick's construction route, assignment and hammering | `src/core/{work,day}.c`, `src/{game.h,restaurant.c}`, `src/render/{walk.h,walk.c,homes.h,town.c,lighting.c,art.h,sprites.c}`, `src/ui/{activities,fields,fishing,construction,city,neighborhood,tasks,beach,level,production,recipes,school}.c`, `tests/{commute,branch_render}_test.c`, `assets/desktop/patrick-builder.aseprite` → `assets/desktop/patrick-builder.png` (12 poses, 384×416 cells, four columns, 40 active ticks). Only failed street approaches count toward a builder's bubble transfer in a City. `site_eta` and `lot_eta` convert remaining work to active ticks for display. | HEX-366–367 |
| Eating, chewing, celebrations and meal rewards | `src/render/meal.c`, `src/render/town.c`, `src/render/walk.c`, `src/game.h`, `src/story.c`, `src/ui/pickups.c`, `src/platform/mixer.c` | HEX-92 |
| Editable expression sheet and runtime export | `assets/desktop/meal-faces.aseprite`, `assets/desktop/meal-faces.png`. Columns: Mr. Krabs, SpongeBob, Dave. Rows: open mouth, happy chew. 128×256 portraits with 8 px padding on every side. | HEX-92 |
| Overlapping meals and interrupted walks | `tests/story_test.c`, `tests/walk_test.c`, `tests/visits_test.c` | HEX-92 |
| Scenery selection, Locate, confirmation and timer bubbles | `src/render/scenery.h`, `src/render/landscape.c`, `src/render/town.c`, `src/platform/input.c`, `src/clearing.c`, `src/ui/clearing.c`, `src/ui/tasks.c`, `src/ui/pickups.c`, `tests/picking_test.c` | HEX-88, HEX-97 |
| Clearing cost, rewards, individual main/companion bits and jobs | `src/core/day.h`, `src/core/day.c`, `src/core/day_save.c`, `tests/day_test.c`, `tests/day_save_test.c`. Source data: `assets/moves-in/source/obb/assets/Blueprints/bp_1.json`, `assets/moves-in/source/obb/assets/Quests/q_2.json` (40040). Decorative variants use comparable debris offers. | HEX-98, HEX-99 |
| Clearing end-to-end checks | `tests/story_test.c`. First expansion, Locate, first clear, paid 30-second job, resume and XP pickup. | HEX-88, HEX-97–99 |
| Residents, crop stages, poses and depth order | `src/render/{town,sprites,actors}.c` | HEX-75, HEX-86, HEX-73 |
| Random outings, shoulder passing, door transitions, rent and saved visit counters | `src/render/walk.h`, `src/render/walk.c`, `src/game.h`, `src/platform/loop.c`, `src/core/day.c`, `src/core/day_save.c` | HEX-86, HEX-89, HEX-91 |
| Unit-cost Dijkstra, street approaches, nearest reachable endpoint | `src/core/streets.h`, `src/core/streets.c` | HEX-90 |
| Production isolation, wishes, routes, crowded streets, rent, timeout and migration tests | `tests/story_test.c`, `tests/walk_test.c`, `tests/streets_test.c`, `tests/visits_test.c`, `tests/day_test.c`, `tests/day_save_test.c` | HEX-85–87, HEX-89–91 |
| Resident task tracker, journal and parallel goals | `src/ui/tasks.c`, `src/ui/story.c`, `src/story.c` | HEX-79 |
| Parcel purchases, land chart, boundaries, camera and placement grid | `src/core/day.c`, `src/ui/neighborhood.c`, `src/render/landscape.c`, `src/platform/input.c`, `src/render/town.c` | HEX-80, HEX-9 |
| Story planning, relocation, resident positions and BBD1 migration | `src/ui/neighborhood.c`, `src/ui/menus.c`, `src/story.c`, `src/editor.c`, `src/core/day.h`, `src/core/day_save.c` | HEX-81, HEX-10 |
| Ready bubbles, pop and reward flights | `src/pickups.h`, `src/ui/pickups.c`, `src/ui/story.c`, `src/story.c` | HEX-82 |
| Headless Story interactions, parcel validation, migration and save checks | `tests/story_test.c`, `tests/day_test.c`, `tests/day_save_test.c` | HEX-79–82 |
| Dave’s house | `assets/desktop/daves-house.png` · blue adaptation of `assets/moves-in/shared/frames/building_accents/FishHouse1_Green.png` using the supplied Dave house portrait as a palette reference. Footprint 2×1. | HEX-64 |
| Production, first delivery, repeat orders and resume tests | `tests/production_test.c`, `tests/day_test.c`, `tests/day_save_test.c` | HEX-30 |
| Simulation and headless town model | `src/core/town.h`, `src/core/sim.c`, `src/core/grid.c` | HEX-2, HEX-59 |
| Layout format, validation, atomic replacement and writable directory | `src/core/save.c`, `src/platform/storage.c`, `src/platform/storage.h` | HEX-59 |
| Viewport, camera, projection and inverse grid coordinates | `src/render/view.h`, `src/render/projection.c` | HEX-6 |
| Vertex-tinted sand, grain, ripples, parcel edges, 16 street masks and stable reef clusters | `src/render/landscape.c`, `src/render/ground.h`, `src/catalog.h`, `src/catalog.c` | HEX-56, HEX-83, HEX-84 |
| Sprites, depth, contact shadows, alpha picking, bubbles, outlines and previews | `src/render/town.c` | HEX-29 |
| Stable kind IDs, eight Sandbox tabs, footprints, sprite anchors and initial lots | `src/catalog.h`, `src/catalog.c` | HEX-60, HEX-167, HEX-199, HEX-305 |
| Runtime image paths, GPU resources, CPU masks and fonts | `src/render/art.h`, `src/render/sprites.c` | HEX-60 |
| Desktop fonts | `assets/fonts/lilita-one.ttf`, `assets/fonts/nunito.ttf` · regular and weight 800 respectively, converted from the gallery WOFF2s. CMake stages both licenses from `assets/moves-in/browser/fonts/`. | HEX-60 |
| Mouse capture, shortcuts, editing, road strokes and undo | `src/platform/input.c`, `src/editor.h`, `src/editor.c` | HEX-7, HEX-58 |
| HUD, catalog, selection, placement, controls, pause and reset | `src/ui/menus.c`, `src/ui/widgets.h`, `src/ui/widgets.c` | HEX-4 |
| Headless checks | `tests/core_test.c`, `tests/catalog_test.c`, `tests/projection_test.c`, `tests/picking_test.c`, `tests/editor_test.c` | HEX-57 |

The sandbox’s editable 36×36 map starts with 40 objects and 133 street tiles. The first
32 catalog entries, the ninth Homes card and 21 additional entries on the
last three `catalog_item` pages are placeable, and so is every kind on a list
in `season_pages`. Scenery draws on unoccupied sand without
claiming a plot. Append stable IDs rather than reordering saved kinds. CMake
stages the PNG paths in the runtime tables plus `path0.png` through
`path15.png` and the 14 `boardwalk_*.png` tiles under `build/assets/`. Keep
these paths literal and relative to `assets/moves-in/`. CMake stages the 25
file-backed effects, including `desktop/krabs-money.wav`, the supplied loops
and voices, the Stadium Rave and Ticki tracks, and the clarinet phrase. The
`desktop/` prefix resolves under `assets/` instead. The mixer generates the
snore and two chirps. Run the catalog test from the build directory to verify
the staged files.

**Sandbox controls:** drag the map or use WASD/arrows, scroll to zoom, Home to recenter.
Click a building to move or remove it. B opens Build; click a plot to pin it,
then Confirm or Enter. F / Shift+F turn selected buildings right / left. F flips decor. R enables paths (left paint, right erase, middle pan).
G toggles the grid, Ctrl+Z undoes one edit or whole stroke, Esc backs out or
pauses. F3 toggles the simulation clock, frame rate and cursor cell.

## Character models

Twenty-five residents use twenty-one weighted rigs. Gary has a separate pet rig.
Martha shares Judy's rig with her own skin. The three Toasterbots share
one mesh and motion set but have separate materials and poses. The two
officers share a uniform and motions, with individual head drawings, body
proportions and stride lengths. The Glove World rides on the boardwalk use
the same format and exporter with a single clip, which loops. The four
residents with outfits have a second file each, read only when one is worn.
The export is offline: `python tools/rigs/export.py` (Python 3.11+, NumPy and UnityPy
1.25.4); append a slug to rebuild one actor or ride. The importer looks up
`assets/moves-in/catalog/unity-objects.tsv`, uses serialized mesh, transform
and skin data under `assets/moves-in/source/obb/assets/bin/Data/` and reads
the supplied motion JSON. CMake copies only `assets/desktop/rigs/*.rig`
and the referenced textures for the runtime. No Unity engine is required.

| Runtime file in `assets/desktop/rigs/` | Skeleton · walk/idle prefix | Body sheet under `assets/moves-in/` | Linear |
|---|---|---|---|
| `krabs.rig` | MrKrabs_S · MrKrabs_S, CountMoney | `characters/mr-krabs/obb/parts/MrKrabs_Body_S.png` | HEX-236, HEX-535 |
| `spongebob.rig` | SpongeBob_S · SpongeBob_S, WalkKite, IdleBubble and Eating | `characters/spongebob/obb/parts/SpongeBob_Body.png` | HEX-240, HEX-245, HEX-531, HEX-311 |
| `gary.rig` | Gary_S · 60 frames each, foot height normalized per frame | `characters/gary/obb/parts/Gary_Body.png` | HEX-524 |
| `stan.rig` | ChristmasStan · `Stan@{idle,walk,cheer,wish,eating,deny}`, in the order of `StanClip`. Scale 11.6, 44 frames of his walk per tile. | `characters/stan/obb/parts/ChristmasStan.png`, `characters/stan/obb/portraits/{StanPortrait,Stan_Dialog_Origin}.png` | HEX-305 |
| `manray.rig` | ManRay_S · `characters/man-ray/animations/ManRay_{Bare_Idle,Bare_Walk,S_Cheer,S_Eating}.json`. The Jail and work panel have a separate preview from the street figure. | `characters/man-ray/obb/parts/ManRay_Body.png`, `characters/man-ray/obb/portraits/Portrait_ManRay.png`. `tools/rigs/export.py`, `src/render/{art.h,actors.c,sprites.c,meal.c,mood.c}`, `tests/{rig_data,mood}_test.c`, `docs/runtime-assets.tsv`. | [HEX-51](https://linear.app/hexdigest/issue/HEX-51), HEX-298 |
| `dave.rig` | Green_Male_Average_Bare · Male_Average_Bare | `shared/obb/shared-models/Green_Male_Average.png` | HEX-234 |
| `patrick.rig` | Patrick_S · Patrick_Bare | `characters/patrick/obb/parts/Patrick_S.png` | HEX-238 |
| `squidward.rig` | Squidward_S · Squidward_Bare | `characters/squidward/obb/parts/Squidward_S.png` | HEX-237 |
| `squilliam.rig` | Squilliam_S · Squilliam_Bare, S_Groom_Walk, S_Groom_Idle, S_Eating, S_Cheer and S_Gimmie. Squidward's size, but his own vertex numbers. The exporter corrects his pupils, his closed lower lids and the timing of his bites. | `characters/squilliam/obb/parts/Squilliam_S.png` | HEX-292, HEX-43 |
| `sandy.rig` | Sandy_S · Sandy_Bare | `characters/sandy/parts/Sandy_S.png` | HEX-233, HEX-241 |
| `judy.rig` | Pink_Female_Average_Bare · Female_Average_Bare. Also Martha's model: her own export is byte-identical, so `actors.c` loads it a second time by name and she needs only her skin. | `shared/obb/shared-models/Pink_Female_Average.png`; for Martha `shared/obb/shared-models/Green_Female_Average.png` | HEX-239, HEX-297 |
| `harry.rig` | Blue_Male_Average_Bare · Male_Average_Bare | `shared/obb/shared-models/Blue_Male_Average.png` | HEX-235, HEX-227 |
| `frank.rig` | Blue_Male_Minnow_Bare · Male_Minnow_Bare. Same joints as Harry, but his own vertex numbers. | `shared/obb/shared-models/Blue_Male_Minnow.png` | HEX-297 |
| `tommy.rig` | Turquoise_Male_Average_Bare · Male_Average_Bare. Dave's body, motion and vertex numbers, but his own closed eyelids: `dave.rig` would draw them too large, over his mouth. | `shared/obb/shared-models/Turquoise_Male_Average.png` | HEX-297 |
| `bill.rig` | Orange_Male_Anchovy_Bare · Male_Anchovy_Bare. The joints of Harry and Frank in a taller body, with his own vertex numbers. | `shared/obb/shared-models/Orange_Male_Anchovy.png` | HEX-290 |
| `plankton.rig` | Plankton_S · Plankton_Bare | `characters/plankton/obb/parts/Plankton_S.png` | HEX-349 |
| `larry.rig` | LarrytheLobster_S · LarrytheLobster_Bare, S_Cheer and S_Eating | `characters/larry/obb/parts/LarrytheLobster_Body.png` | HEX-404 |
| `puff.rig` | MrsPuff_S · MrsPuff_Bare, S_Cheer and S_Eating | `characters/mrs-puff/obb/parts/MrsPuff_Body.png` | HEX-38, HEX-407 |
| `toasterbot.rig` | RobotMinion_S_R · RobotMinion_S, normal costumes 15–17. `shared/animations/RobotMinion_S_*.json`, `characters/toasterbot-{red,green,blue}/portraits/Portrait_RobotMinion_{Red,Green,Blue}.png` | `shared/obb/shared-models/RobotMinion.png`, `characters/plankton/obb/props/Plankton_props.png`. Original alpha-coloring materials affect the casing only. Clips 2–6: dance, short, fall, eat and cheer. Seasonal costumes 18–20 are separate. | HEX-471, HEX-473–474, HEX-479 |
| `officer.rig` | PoliceFish_S · PoliceFish_Bare. `characters/police-fish/animations/PoliceFish_{Bare_Idle,Bare_Walk,S_Cheer,S_Eating}.json` | `characters/police-fish/obb/parts/PoliceFish_S.png`. Retain the animated `BN_HEAD` joint for the two sets of desktop expressions. | HEX-49, HEX-485–488 |
| `neptune.rig` | KingNeptune_S · `characters/king-neptune/animations/KingNeptune_{Bare_Idle,Bare_Walk,S_Cheer,Eating}.json`. Export the cheer at ⅔ scale, restore at the feet in town. | `characters/king-neptune/obb/parts/KingNeptune_Body.png`, `characters/king-neptune/obb/portraits/Portrait_Neptune.png`. Mouth vertices 78–81, contest grip 64–67. | HEX-46, HEX-294, HEX-330 |
| `gene.rig` | GeneScallops_S · `characters/gene/animations/GeneScallops_{Bare_Idle,Bare_Walk,S_Cheer,S_Eating}.json`. The lobby and work panel use the separate activity preview. `rig_critic` bends the idle pose for the inspection. | `characters/gene/obb/parts/GeneScallops_Body.png`, `characters/gene/obb/portraits/{Portrait_GeneScallops,GeneScallops_Cross,GeneScallops_Jovial}.png`. `tools/rigs/export.py`, `src/render/{art.h,actors.c,sprites.c,meal.c,rig_mood.c,mood.c}`, `src/ui/{tasks,dialogue,activities}.c`, `tests/{rig_data,mood}_test.c`, `docs/runtime-assets.tsv`. | [HEX-48](https://linear.app/hexdigest/issue/HEX-48), HEX-291, HEX-600 |

| `spongebob-outfits.rig` | Same joints as `spongebob.rig`. Hat of SpongeBob_S_XmasSuit, wings of SpongeBob_S_Cupid, arms of SpongeBob_S_Anchor. No meal, that's in his own file. | `characters/spongebob/obb/costumes/SpongeBob_{SantaFull,S_Cupid,Costume_Anchor,Abrasive,Skeleton}.png`, parts on `characters/spongebob/obb/props/Spongebob_{T3,T4}.png` | HEX-279, HEX-300 |
| `patrick-outfits.rig` | Same joints as `patrick.rig`. Treetop with the star and skirt of Patrick_XmassTree_S, then a card behind the head: the Martian's skin cuts off the back of his helmet, and his portrait has it. Clip 0 is Patrick_S_Eating, because his usual meal is a set of drawings in his usual clothes. | `characters/patrick/obb/costumes/Patrick_{ChristmasTree,Mummy,Martian}.png`, parts on `characters/patrick/obb/props/Patrick_T3.png` and `portraits/Portrait_Patrick_Martian.png` | HEX-279, HEX-300 |
| `squidward-outfits.rig` | Same joints as `squidward.rig`. Coat and hat of Squidward_S_Santa. The beard is on the skin. Clip 0 is Squidward_S_Eating. | `characters/squidward/obb/costumes/Squidward_{Fancy,Santa}.png`, parts on `characters/squidward/obb/props/Squidward_T.png` | HEX-279, HEX-300 |
| `krabs-outfits.rig` | Same joints as `krabs.rig`. Only clip 0, MrKrabs_S_Eating. The mesh is a single empty triangle. | `characters/mr-krabs/obb/costumes/MrKrabs_Navy_Outfit.png` | HEX-279, HEX-300 |
| `ferris-wheel.rig` | FerrisWheel_Bare · `FerrisWheel@anim`, 120 frames. Turned round to match its icon and measured in town cells of 20 units. `TRIMS` pulls two corners of the rings back from the leg drawn beside them on the sheet. | `shared/obb/decorations/FerrisWheel_Bare.png`, which is the 512 px cell at (0,256) of the 2048 px building atlas the mesh was made for. The copy in `shared/decorations/` is blotchy. | HEX-301 |
| `rollercoaster.rig` | Rollercoaster_Bare · `Rollercoaster@anim`, 600 frames. Turned round like the wheel, so its sign can be read. The car returns to the start while it waits out of sight, since the renderer would blend the supplied jump at the end of the clip into view. `TRIMS` moves six corners that cut into a neighboring drawing or cut off an outline. | `shared/obb/decorations/Rollercoaster_Bare.png`, the cell at (1024,1024) of the same atlas. The copy in `shared/decorations/` is darker. | HEX-301 |
| `bottle-shooter.rig` | XmassListShooter · `XmassShooter_Anim@Take 001`, 170 frames: three pumps of 30, two harder ones, the shot at 150 and its recoil. The bottle's triangles come last and are drawn separately. | `shared/obb/events/XmasListShooter.png`, the 256 px cell at (1792,256) of the building atlas. `tools/bottle_shooter.py` draws the still picture `assets/desktop/bottle-shooter.png` from the rig's first frame. | HEX-305 |

`RIG1` holds named joints, texture coordinates, four preweighted bind-space
positions per vertex, triangle indices and 30 Hz world transforms for each
clip. Pose 0 is idle, 1 is walk; 2 and 3 are actor-specific performances.
`animate_steps` drives walk distance independently of the production clock;
`pose_actors` renders to a supersampled depth-tested sheet before the map.
Positive model Z faces the viewer. Keep the three separate prop bindings:
`assets/moves-in/characters/squidward/obb/props/Squidward_T.png` follows
`Squidward_S_WalkClarinet` + `Squidward_S_Clarinet@Walk`,
`assets/moves-in/characters/squilliam/obb/props/Squilliam_T.png` follows
`Squilliam_S_Groom_{Walk,Idle}` + `Squilliam_S_Groom_{Walk,Idle}@{Walk,Idle}`, while
`assets/moves-in/characters/sandy/props/Sandy_Prop.png` follows
`Sandy_S_{Walk,Idle}Karate` + `Sandy_S_Karate@{Walk,Idle}`. The second
pair of mitts uses the shorter SpongeBob arms with a soft two-link elbow
solve. Existing portraits remain in use for the HUD and meal illustrations.

`tools/rigs/{model,export}.py` bind two untextured accessory meshes by
name. `SpongeBob_S_Bubbles@Idle` uses `assets/moves-in/characters/spongebob/obb/props/Spongebob_T3.png`
in a separate triangle range after the mitts. `MrKrabs_S_CountMoney@Walk`
uses `assets/moves-in/characters/mr-krabs/obb/props/MrKrabs_Prop.png`.
Run the exporter with `spongebob krabs` to regenerate just these two rigs.
Larry's flex uses Cheer, Sandy uses IdleKarate, Patrick turns through the
open-arm part of Cheer, and Plankton uses WalkDrum. Mrs. Puff uses the
school's `assets/moves-in/characters/mrs-puff/obb/portraits/Portrait_MrsPuff_Puffed.png`.

## Local reference · source library and soundboard

The user supplied `spongebob_moves_in.zip` (SHA-256 recorded in `catalog/summary.json`).
The paths in this section are relative to **`assets/moves-in/`** unless stated otherwise.
The full catalog, raw data, source tables and soundboard are available only in the
original workspace. The rig exporter needs that library. The placement template and
retired clarinet portrait are local references as well.

To add a new imported file, include it in the runtime tables or `CMakeLists.txt`,
configure a fresh video-enabled build and check its staged path and hash against
`catalog/files.tsv`. Add the corresponding record to `docs/runtime-assets.tsv`
and use `git add -f -- assets/moves-in/<exact-path>` for that file only.

Run `python tools/serve-soundboard.py` from the repository root, then open
<http://127.0.0.1:4173/>. Pass a different port as the first argument if needed.
Only the review page and its media are served. The gallery and soundboard are
independent of the C game.

| What to find | Path or lookup |
|---|---|
| Browser, controls, styling | `index.html`, `browser/app.js`, `browser/style.css` · HEX-55 |
| Web media index | `browser/sounds.json` · 66 profiles, 1,827 original bonus WAVs, sampled waveforms and gallery paths. Labels derive from events, not transcripts. |
| Web artwork and fonts | `browser/` · presentation crops and scenery derived from the supplied images; `browser/fonts/` includes the font licenses |
| Complete source index | `catalog/files.tsv` · HEX-34. Indexed paths, origin, source key, category, character, byte count and SHA-256. Separate source files from derived exports when counting. |
| All character groups | `catalog/cast.tsv` · one row per folder including incidental and voice-only references. `characters/<slug>/index.json` lists files, rig links, unit IDs, task IDs and available tickets. |
| Resident definitions | `catalog/units.tsv` · 53 records: 40 enabled units, 11 disabled units, 1 worker and 1 wanderer. Multiple IDs can use the same art. |
| Visual index | `catalog/cast.png`, `catalog/residents.png`, `characters/<slug>/review.png` where present |
| Speaker clips | `characters/<slug>/voice/<locale>/` · bonus PCM WAVs. `obb/` underneath holds corresponding native encodings. |
| Shared audio | `audio/music/`, `audio/ambience/`, `audio/effects/`, `audio/unconfirmed-voice/<locale>/` |
| Desktop soundtrack | `audio/music/obb/MUSIC_InGame_MultiMix.mp3` (selector passage 80–150 s; in-town music starts at 9.5 s), `audio/music/MUSIC_Menu_AmbientOnly.wav`, `audio/ambience/underwater_loop.wav`. The selector pairs the ambient menu file with the musical passage. Menus lower the town music; 20× only affects simulation. |
| Winter town music | `audio/music/obb/MUSIC_InGame_Christmas.mp3` · Crossfade at entry and exit. Start the first pass at 20.8 s, just before the first loud passage. Gain .34 to match the normal mix (median difference 9.4 dB over musical passages). Keep the selector, destinations and party rules. |
| Holiday effects and speech | `audio/effects/{Holiday_simple_quest_start,Holiday_simple_quest_complete,Holiday_multiple_quest_start,Holiday_multiple_quest_complete,sfx_snowflake_collect}.wav`, `characters/spongebob/voice/en/{SB912,SB922}_EN.wav`. `source/obb/assets/Spreadsheets/export/{Sound,Resources,Dialogs}.csv`: 97 → bottle currency 56, once per pickup. Dialogs 28xx have no assigned effect or voiceover. Desktop uses 156–159 when goals open and finish (multi for paired jobs and the 2808–2816 treat quest line). Adapt the Snickerdoodle completions 2075 and 2083: `SB_HappyHolidays` at the first treat, `SB_MerryChristmas` at the fifth. The silent mixer test decodes all eight files offline. |
| Sound controls | `shared/frames/SpongebobUI/{MusicOnButton,MusicOffButton,SoundOnButton,SoundOffButton}.png` |
| Audio references | `catalog/audio.tsv` gives mappings and confidence, duration for WAVs and hashes. `catalog/sound-events.tsv` indexes the OBB event names. |
| Buildings, UI, items and tiles | `shared/frames/{building,SpongebobUI,debrisdeco,terrainsheet}/`, `characters/<slug>/frames/`. `data/atlas-data/` holds atlas metadata. |
| Wishes tray and reaction | `shared/frames/SpongebobUI/{FoodMenu,wishlisttab,wish_list_footer,wish_cloud_full}.png`. See `source/obb/assets/Quests/q_3.json` quest 40032 for Dave's inventory-to-resident gesture. |
| Bite expressions and finishes | Full figures below, with facial pieces adapted from `characters/mr-krabs/parts/MrKrabs_Swiss.png`, `characters/spongebob/parts/SpongeBob_Body.png` and `shared/obb/shared-models/Green_Male_Average_Swiss.png`. Finishes: `characters/mr-krabs/obb/portraits/Portrait_MrKrabs_CoveredInFood.png`, `shared/frames/SpongebobUI/valentine_heartIcon.png`. The earlier `characters/spongebob/obb/portraits/spongebob_excited.png` is source-only. |
| Eating timing references | `audio/effects/Eat.wav`, `characters/spongebob/animations/SpongeBob_S_Eating.json`, `characters/mr-krabs/animations/MrKrabs_S_Eating.json`, `shared/animations/Male_Average_Eating.json`. The desktop rig uses SpongeBob's actual clip; Mr. Krabs and Dave use timed portraits. |
| Added reef variants, IDs 49–63 | `shared/frames/debrisdeco/{SeaWeed_Medium_Blue,Seaweed_Medium_Teel,Kelp4_Medium,seaplanttall2,BumpyPlant1_Medium,Plant1_Medium,Plant5_Medium,WhiteFlower_Small,WeirdCactusFormation,CoralTreeMedium,KelpOnRock,LifeOnRock,LargeCoralFormationV1,GiantClam,DriftwoodBuried}.png`. ID 64 is the Net Store. |
| Landmarks (HEX-200, HEX-202, HEX-204, HEX-206–208, HEX-212) | `shared/frames/building/{WishingWell,GoldenSpatula}.png`, `shared/obb/object-icons/GloveWorldBalloon_Portrait.png`, `shared/frames/obj_portraits/{FlyingDutchmanStatue,Rocket}.png`, `shared/frames/debrisdeco/{SpongeBuckStatue,JellyHivePremium}.png` |
| Beach & fun (HEX-201, HEX-203, HEX-205, HEX-209–211) | `shared/frames/debrisdeco/{LifeGuardTower,BeachUmbrella,MusselBeachSign,MM_KrabbyPattyStatue,BB_KrabbyPattyStatue,Jukebox}.png` |
| Winter decorations (HEX-305) | `shared/frames/debrisdeco/{WintryPlantlife2,WintryPlantlife5,CandyCaneArch,StacksOfGifts2,SnowSnorkeler,GarlandWrappedPole,LawnReindeer,Nutcracker2,Nutcracker1,ChristmasTreeWithStarfish,StacksOfGifts3,LargeSnowGlobe,NutcrackerPlankton}.png`, `characters/patrick/frames/debrisdeco/PatricksSantaTrap.png`, `shared/effects/FX_snow_flake.png`. Sizes, click boxes and turning are in `Decorations.csv`, DIDs 20074–20114. |
| Winter event (HEX-305) | `shared/frames/SpongebobUI/{HolidayWishes_UI,MysteryItem,Xmas14_MenuButton3,Xmas_Lights_Snow_Header}.png`. `source/obb/assets/Spreadsheets/export/`: `Events.csv` 3, `EventItems.csv` rows of event 3, `Tasks.csv` 294–440, `Dialogs.csv` for quests 2800–2850. Texts `!!QUEST_ID28…`, `!!CONDITION_ID28…` and `!!EVENT_…XMAS_2014` in `data/localization-data/EN_Sheet1.xml`. |
| Atlas lookup | `catalog/frames.tsv` · 1,664 extracted frames; other rows link to standalone images or full sheets. Preserve trim offsets in atlas JSON. |
| Animation and Unity objects | `characters/<slug>/animations/`, `shared/animations/`, `catalog/unity-objects.tsv`. Native keys resolve in `source/obb/assets/bin/Data/`. Two decoration exports represent infinite tangent values as strings. |
| Game tables | `source/obb/assets/Spreadsheets/export/` · start with `Units.csv`, `Costumes.csv`, `CharacterBuildings.csv`, `Recipes.csv`, `Resources.csv`, `Sound.csv` |
| World, quests and language | `source/obb/assets/{Blueprints,Quests,Features,Sound}/`, `catalog/quests.tsv`, `data/localization-data/EN_Sheet1.xml` |
| Patchy saves | `source/patchy/Patchy JSONs/` · versions 1.02.00 and 4.37.00. The folder named “No Buildings” still contains building records. |
| Movies | `shared/video/1_intro.m4v` and `characters/<slug>/video/` for the six other shorts |
| Reference gaps | `catalog/checks.tsv`, `catalog/unresolved.tsv` · unmatched names can be aliases. Review before replacing assets. |

**Additional desktop faces:** see `characters/patrick/obb/portraits/Portrait_Patrick{,_Neutral,_Angry,_Confused}.png`,
`characters/squidward/obb/portraits/{Portrait_Squidward,Portrait_Squidward_Hopeful,Portrait_Squidward_Shocked,Squidward_Annoyed}.png`.
Homes reuse `characters/patrick/frames/building/PatricksRock.png` and
`characters/squidward/frames/building/EasterIslandHouse.png`. Other face sources:
`characters/spongebob/obb/portraits/{spongebob_happy,spongebob_quizzical,Portrait_Spongebob_Mad}.png`,
`characters/mr-krabs/obb/portraits/{mrkrabsportrait_moneygrubbing,mrkrabsportrait_stern}.png`,
`characters/dave/obb/portraits/Portrait_Dave_{Sad,Disappointed}.png`.

### Character lookup

`characters/<slug>/portraits/` is for faces and dialogue art. `parts/` contains
separate body pieces, not whole animation frames. `props/`, `costumes/`, `buildings/`
and `obb/` appear where available. Named townsfolk can share bodies under
`shared/shared-models/`. Use `index.json` → `shared_assets` for their actual paths.

| Character | Example source | Ticket |
|---|---|---|
| SpongeBob | `characters/spongebob/parts/SpongeBob_Body.png` | HEX-11 |
| Patrick | `characters/patrick/parts/Patrick_S.png` | HEX-12 |
| Sandy | `characters/sandy/parts/Sandy_S.png` | HEX-13 |
| Squidward | `characters/squidward/parts/Squidward_S.png` | HEX-36 |
| Mr. Krabs | `characters/mr-krabs/parts/MrKrabs_Body_S.png` | HEX-35 |
| Gary | `characters/gary/parts/Gary_Body.png` | HEX-41 |
| Plankton | `characters/plankton/parts/Plankton_S.png` | HEX-37 |
| Karen | `characters/karen/obb/portraits/Portrait_Karen.png`, restored to the 242:147 crop in `data/atlas-data/portraits.json` · no separate resident rig found | HEX-40, HEX-351 |
| Pearl | `characters/pearl/obb/{parts/PearlKrabs_S.png,portraits/Portrait_PearlKrabs.png}` and `characters/pearl/frames/building/MrKrabsHouse.png` | HEX-39, HEX-277 |
| Mrs. Puff | `characters/mrs-puff/parts/MrsPuff_Body.png` | HEX-38 |
| Dave | `characters/dave/index.json` → shared `Green_Male_Average` | HEX-54 |
| The critic (Gene Scallops) | `characters/gene/review.png` → supplied portrait, regular waistcoat and bow tie, model parts and Reef Cinema | HEX-48, HEX-291 |
| Man Ray | `characters/man-ray/review.png` → supplied helmet, shoulder, belt and boot references, body sheet and Jail | HEX-51, HEX-298 |
| Larry | `characters/larry/index.json` → Gym 1009, rig `LarrytheLobster_S` and ten clips | HEX-42, HEX-404 |
| Kevin the Sea Cucumber | `characters/kevin/index.json` · unit 3012, rig `KevinSeaCucumber_S`, `characters/kevin/frames/building/JellySpottersStand.png` | HEX-50 |

All other review tickets are linked in the corresponding per-character indexes.
The raw Unity files are preserved as data. `catalog/files.tsv` uses `file#object_id`
for decoded objects and appends the frame name for individual atlas crops.

## Planned · code

| Question | Location | Linear |
|---|---|---|
| Partner patrol at both hero introductions | Schedule after HEX-293 and HEX-296. MP4 review HEX-468 precedes gameplay integration. SpongeBob and Patrick meet the passing heroes and fully disappear in tornadoes before changing into the two supplied costumes (`assets/moves-in/characters/spongebob/obb/costumes/SpongeBob_MermaidMan.png`, `assets/moves-in/characters/patrick/obb/costumes/Patrick_Costume_BarnacleBoy.png`). Separate from the Boatmobile patrol. | [HEX-463](https://linear.app/hexdigest/issue/HEX-463), HEX-464–470 |
| Next citizens and their quests | Extend the Judy and Harry level/population rules. Major unlocks: Kevin via jellyfishing. Order open. See `src/core/level.h` and `assets/moves-in/catalog/units.tsv`. | HEX-141, HEX-146 |
| Further assignments and interactions | Extend the activity roster. See `assets/moves-in/source/obb/assets/Spreadsheets/export/Tasks.csv` for solo references. | [HEX-100](https://linear.app/hexdigest/issue/HEX-100) |
| Further food and drink choices | Beyond the 36 food products and four floral products, browse the original game’s 116 food/drink consumables in [Food of Bikini Bottom](food.html), starting with [those that need nothing new](food.html#show=ready). 94 are on enabled units’ default wish lists. Source: `assets/moves-in/source/obb/assets/Spreadsheets/export/Resources.csv`. | HEX-160 |
| Remaining player-approved activities and town events | See Linear for outstanding encounters and assignments such as the clarinet duel. Patrick’s street nap, Squidward’s sign, karate and the museum field trip are playable. Source: `assets/moves-in/source/obb/assets/Spreadsheets/export/Tasks.csv`. | [HEX-116](https://linear.app/hexdigest/issue/HEX-116), [HEX-117](https://linear.app/hexdigest/issue/HEX-117) |
| Far future: what arrives with Kevin the Sea Cucumber? | King Jellyfish roams above Bikini Bottom and randomly zaps outdoor residents. Plan a reusable flying-character system with air-to-ground targeting, a King Jellyfish model and zap animation, and individual zapped models that recover and resume their activities. | [HEX-93](https://linear.app/hexdigest/issue/HEX-93) · Kevin sources HEX-50, rigs HEX-73 |
| Far future: who else uses flight and targeting? | The Flying Dutchman and his ghost ship roam the sky and scare random residents. Plan scared models and recovery. Supplied references: `assets/moves-in/shared/frames/obj_portraits/{FlyingDutchmanStatue,GhostShip}.png` and the scared portraits under `assets/moves-in/characters/{spongebob,mr-krabs}/obb/portraits/`. | [HEX-94](https://linear.app/hexdigest/issue/HEX-94) |
| Far future: what do reactions drop? | One weighted roll per successful zap, scare or other eligible encounter. Gold coins, tomatoes, ketchup, salads and Krabby Patties drop at the resident’s feet. A Krabby Patty must be much rarer than a tomato. Use town balances and inventory in `src/core/day.c` and `src/core/production.h`, with `src/ui/pickups.c` for collection. | [HEX-95](https://linear.app/hexdigest/issue/HEX-95) |
| Later stage: seasonal events and special locations | Account for all 66 profiles in `assets/moves-in/catalog/cast.tsv`, including Halloween visitors, event-only stories and location-specific encounters. Stan and the winter event are playable. | [HEX-96](https://linear.app/hexdigest/issue/HEX-96) |
| Where do we verify a whole gameplay session? | `tests/` and desktop playtests | HEX-30, HEX-31 |
| Which hosted checks and policies remain? | Require the two platform checks and Verified downloads on protected `staging` and `main`. Stable releases also require HEX-31 and HEX-310. | HEX-492–493, HEX-495–496 |

## Planned · art review from supplied sources

Paths are relative to `assets/moves-in/`. Keep editable production art and its
runtime exports separate from this source library.

| What | Current source | Linear |
|---|---|---|
| Lettuce | `shared/frames/debrisdeco/Lettuce_Seeded.png` | HEX-15 |
| Krusty Krab | `characters/mr-krabs/frames/building/KrustyKrab.png` | HEX-16 |
| Pineapple | `characters/spongebob/frames/building/PineappleHouse.png` | HEX-17 |
| Seed shop | `shared/frames/building/SeedShop.png` | HEX-18 |
| Garden plot | `shared/frames/debrisdeco/GardenPlot_Blank.png` | HEX-19 |
| Tomato | `shared/frames/debrisdeco/Ready_Tomato.png` | HEX-20 |
| Krabby Patty | `shared/frames/debrisdeco/KrabbyPatty.png` | HEX-21 |
| Coins | `shared/frames/debrisdeco/IconMoney_1.png` | HEX-22 |
| Bun, XP, onion, salad, ketchup and grilled patty | `shared/frames/debrisdeco/{Bun,IconXP_1,onion,Salad,KetchupPacket,Patty}.png` | HEX-62, HEX-63, HEX-65, HEX-67, HEX-68, HEX-71 |
| Crop stages | `shared/frames/debrisdeco/{Lettuce,Tomato,Onion}_{Seeded,HalfGrown,FullGrown}.png` | HEX-15, HEX-20, HEX-65 |
| Town menu | `shared/interface/splash_bg.png` (top 2048×1152), `shared/frames/SaveGameUI/title.png` | HEX-70 |
| Wish bubble, timer and jelly | `shared/frames/SpongebobUI/{wish_cloud,TimerIcon,IconJellyfishJelly}.png` | HEX-69, HEX-66 · See HEX-357 for the Pantry case. |
| First residents | `characters/{spongebob,mr-krabs,dave}/obb/portraits/` → `Portrait_SpongeBob.png`, `Portrait_MrKrabs.png`, `Portrait_Dave.png` respectively | HEX-11, HEX-35, HEX-54 |

## Handoff rules

- **Simulation:** C11, 30 ticks per second. Keep raylib out of `src/core/`.
  Suspend live ticks on pause or focus loss. Apply Story clock catch-up on
  return from focus loss. Ordinary browsing does not stop timers.
  Read timers and starter balances from the supplied tables.
- **View:** `viewport_fit` sets the current `view_bounds()` around the 1280×720
  design area. Its center stays at (640,360); visible positions can have
  negative x on wide monitors or negative y on tall ones. At 100%, project
  square cell `(x,y)` to `origin + (32*(x-y), 16*(x+y))`. Zoom levels are
  62.5%, 80%, 100%, 125%, 150% and 200%. The 32×32 template is a reference;
  verify character scale against the part sheets and rig data.
- **Art:** reference links first, then Aseprite MCP. Inspect the silhouette,
  palette, shading and outline; check the pose at 1× and 4× against the scene.
  Record the user's feedback and selected version in the asset ticket.
- **Workflow:** use the existing Linear tickets and dependency links. Move
  the active ticket to In Progress. Split independent implementation and test
  work among subagents in each wave. Integrate their changes, run silent QA
  on disposable saves and post the example and results on the owning ticket.
  Move it to In Review. Use Claude Opus 5.6 (`claude-agent/opus#xhigh`) for
  independent review. Follow the player's current demo preference on HEX-573:
  use silent captures for changes within the established design. For new
  designs, get player feedback before proceeding. Keep one asset in
  production or review at a time. Routine functional checks such
  as buying a fourth shop can be verified automatically. Fix and retest
  findings before closing completed work. See HEX-573 for player decisions.
