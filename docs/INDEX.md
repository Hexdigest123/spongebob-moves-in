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
| Scope, review and decisions | [HEX-1](https://linear.app/hexdigest/issue/HEX-1) | [Project P-HEX-10](https://linear.app/hexdigest/project/spongebob-my-bikini-bottom-2a611fe033d7) |
| Playable and planned progression | [Offline dependency tree](progression.html) · `docs/progression.html` | HEX-417 · Inline JSON `#data` holds the entries and `#art` the thumbnails. `needs` requires all parents, `any` one alternative, `planned` marks proposals and `unconfirmed` an unknown gate. Use Connections, Unlock path or Whole tree. The snapshot is independent of town saves. |
| Local 32×32 placement template | `assets/templates/placement.aseprite`, `assets/templates/placement.png` | [HEX-33](https://linear.app/hexdigest/issue/HEX-33) · Alignment test for HEX-29. Hide `Marker`, use `Artwork` and align the `placement` slice pivot `(16,28)` to the cell center. Keep guides hidden on export. |
| Git checkout and runtime sources | `.gitattributes`, `.gitignore`, `CMakeLists.txt`, `docs/runtime-assets.tsv` | [HEX-492](https://linear.app/hexdigest/issue/HEX-492) · Source keys and SHA-256 for the shipped subset of the local import catalog. Paths in the table are relative to `assets/moves-in/`. |
| Desktop CI and paired downloads | [Build, verify and publish](RELEASE.md) · `docs/RELEASE.md`, `.github/workflows/{ci,release}.yml`, `packaging/{build.sh,check.sh,deps.sh,mingw.cmake,package.py,release.py,controls.txt,credits.txt}`, `CMakeLists.txt` | HEX-32, HEX-491–493, HEX-496 · `dist/` contains the installer, AppImage, Play and Source ZIPs and SHA256SUMS. Hosted checks and repository rules are managed on GitHub. |
| Windows wizard, upgrades and backups | `packaging/windows/{build.ps1,setup.iss,game.rc.in,game.manifest,verify.ps1,profile.c}`, `src/main.c`, `src/platform/{storage.c,mixer.c,wall_clock.h,loop.c}`, `src/render/jellies.c` | HEX-494–495, HEX-567 · A stable per-user app ID remembers the previous directory. Setup snapshots the five save files before copying program files. |
| Game icon and Windows panels | `packaging/bikini-bottom.{png,ico}`, `packaging/windows/welcome.png`, `src/render/sprites.c` | HEX-565–566 · Adapted from `assets/moves-in/shared/interface/splash_bg.png`. Icon crop `(469,309)`–`(1009,849)`, rounded rim, ten ICO sizes 16–256. The 410×785 welcome and finish panel uses the town scene with extended sky and sand. |
| Linux x86_64 AppImage | `packaging/linux/{build,verify}.sh`, `packaging/bikini-bottom.png` | HEX-498 · AppRun launches `usr/bikini-bottom` with the supplied libraries in `usr/lib/`. |
| Offline package smoke mode | `src/main.c`, `src/platform/{smoke,intro}.{c,h}` | HEX-495 · `--smoke-test` requires a fresh disposable `TOWN_SAVE_PATH`. It decodes samples and frames without opening a display or audio device. |

## Present · desktop game and sandbox

Install Git LFS and run `git lfs install` before cloning. In an existing
clone, run `git lfs pull` before configuring CMake. The checkout contains the
game's media, fonts and licenses, editable production art and prebuilt rigs.
The original ZIP and complete asset library are local development references.
Building and playing require neither of them.

From the project root, with CMake 3.20+, a C11 compiler, pkg-config, raylib
6.x (tested with 6.2.0 on Linux) and FFmpeg 6+ development libraries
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

**Sound:** open Sound at the bottom left of the selector or on the pause
panel. The four levels control music, ambient loops, action effects and the
intro soundtrack. M toggles mute, including during the movie; when entering
a name it types normally. The `MIX1` settings file adds `.audio` to the
sandbox filename, shared across slots. Losing focus suspends playback.
The application owns the audio device from startup to shutdown; the intro
uses it exclusively while the mixer is suspended.
Directly selecting SpongeBob alternates a greeting and a brief laugh. A completed
activity plays a separate line on collection. The effects slider controls
speech; the mixer drops repeat taps and defers completion until the voice is free.
Each of the eight street events has its own sound on the effects slider.
Street cues play alongside player actions, once at each animation beat.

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
live play. While focused, Pause, Help, Reset, Sound and the film gallery
stop both clocks; time away from the window still counts for production.

**Batch production:** hold either Shift key and click a recipe to fill every
free slot at that station, up to available ingredients, coins and jelly.
Shift-click a finished item on the map or in production to collect every
ready job at that station, including different recipes. A single garden
plot also reaches the entire garden with Shift. Ordinary clicks affect one slot.
Running jobs and uncollected items occupy their slots.

**Efficiency:** click Upgrade & boost in production to review and buy permanent
10%, 20% and 30% reductions from the base recipe duration. Successive tiers
cost 50, 100 and 150 earned jelly. Existing tiers are kept. Each station upgrades separately;
the Seed Shop covers all garden plots. Active batches keep their completed
fraction. The recipe book and production panels show the adjusted times.
Temporary boosts cost 10 jelly for five minutes or 20 for ten. They
double production for running and new batches at that station, including
at maximum tier. At 20× town speed production runs at 40× but the boost
counts down at 1× even when idle or away. Only the part of an absence
covered by the boost gets double speed. One saved boost per station at a time.

**Stack limits:** start at 40 for crops and fruit, 20 for prepared ingredients
(including plain Toast) and 10 for finished meals and drinks. Each additional
placed garden plot adds 10 per crop; a third fruit slot adds 10 per fruit.
Each extra kitchen slot adds 5 per
prepared ingredient or meal at that station. The minimum covers one full
run of every usable slot and the largest ingredient requirement, rounded up
to whole batches. Capacity is derived from the town, not stored separately.

| Item | Starting capacity | Fully expanded |
|---|---:|---:|
| Tomatoes, lettuce, onions and kelp | 40 (3 plots) | 130 (12 plots) |
| Krabby Patty, Salad, Sea Sir Salad and Jelly Patty | 10 (2 grills) | 35 (7 grills) |
| Patty and ketchup | 20 | 45 |
| Bun and plain Toast | 20 | 40 |
| Croutons | 24 (3 batches) | 56 (7 batches) |
| Jellied Toast | 10 (1 kitchen slot) | 35 (6 slots) |
| Each of four fruits / each of six Juice Bar drinks | 40 / 10 | 50 / 15 |
| Kelp Shake | 10 (2 blenders) | 10 |
| Chum Chunks / Patty / Burger | 21 / 20 / 10 | 21 / 25 / 15 |

Currency is separate. Older over-limit stock remains
usable and sellable. The limit applies on collection, not on starting a job.
If the whole batch cannot fit, the orange pickup with an exclamation mark
and the station's Full button offer Wait, Pantry or Discard batch. Waiting
keeps the goods at the station until collected. Discard frees only that
slot, without XP, progress or changes to existing stock. Shift-collect
skips blocked batches while collecting those that fit.

**Pantry:** I → Recipe book shows all 28 recipes on two pages (24 + 4),
with missing stock, unlock conditions, quantities and times. Select an
ingredient to follow its recipe; Back retraces links across pages. Locate
centers the actual station. Pantry and Sell use a single page through 28
visible stacks and two pages only above 28. After Dave’s first delivery,
I → Sell marks eligible goods with coins. Choose a stack, change the amount
with − / + or Max and review the return before confirming. Jelly stays in
the wallet. Desktop prices are based on one fifth of the wish coin reward,
rounded down and capped by production cost (one coin minimum).

**Day and night:** town, Fields and Lagoon lighting follow the local system clock.
Every quarter-hour begins with ten minutes of day followed by five of night
(`:10–:15`, `:25–:30`, `:40–:45`, `:55–:00`). Dawn and dusk blend around
the boundary. The sun/moon badge counts down to the next change. Opening a
save, changing towns or resuming uses the current phase. Sky phase is not saved.
SpongeBob's giant street bubble, its burst, wish clouds and rent pickups
take on the colors of the sky, with a brighter minimum for the small icons.

**Decor and lights:** once the Pineapple opens, B → Decor → Classics has
the Hall Monitor poster, Bubble Stand, Town Sign and Palm Hammock. Click the
poster in town to turn it upside down. Landmarks and Beach & fun add 13
pieces, from the Wishing Well to the jukebox. Each Story piece has its own
lot. The Glove World balloon bobs; the Dutchman’s eyes and jukebox light up.
B → Lights offers seven kinds, up to
24 total lights per Story town. Click one to preview night colors (original,
amber, aqua, rose, violet), set Off / Dim / Bright, move or return it for its
price. In Sandbox use B → After dark, or Decor for the original streetlight;
select a lamp and click Lighting. Window masks preserve the illustrated
frames. Each lit pane or shade casts a soft wash down to a wider pool on
the sand and paths. Adjacent bulbs share one pool. Buildings
cast soft shadows away from the sun and the two strongest local sources.
Ambient and chased jellyfish and Squidward's wooden sign take local shade.
Sandy’s completed Treedome lights the tree, lawn and furniture behind the
glass and casts light beyond the rim in all four facings.
Patrick’s street nap uses the same sky and nearby
lamps as his walk, including when he passes the last building on the street.

**Wishes:** drag a matching meal from the left tray onto a hungry
resident or their white wish cloud. Click a resident for a brief hint; click
elsewhere to release them immediately. Holding the mouse, dragging meals and
panning leave walkers and nets moving. Clicks follow the pressed resident;
where targets overlap the nearest matching meal recipient wins. O or
the Wishes header finds the next hungry resident. A wrong meal, an
empty drop, Esc or focus loss costs nothing. Food counts come from the same
stock as the pantry. Rewards are committed on drop, before the flight.
Up to six full-width rows are visible. Scroll with the wheel over the tray
or use the footer arrows. Selecting a hungry resident reveals their row.

Each ordinary offer lasts five active minutes, independent of production
speed. The cloud bar shows time left; hover, select, or wait for the last
30 seconds for a countdown. Unavailable residents inside or away suspend
their timers. Dave's required first lunch is exempt. Expiry replaces the
requested dish and forfeits the old offer without changing earned currency,
stock, deliveries or quest progress. A missed Toast lesson can return.
New towns roll a seed once and save the evolving stream. The ordinary menu
respects unlocks, diets and individual preferences. Common meals get more
weight than drinks, jelly recipes and Sea Sir Salad. Across current and
queued requests, new rolls allow one drink across all seven recipes, two jelly meals
and one Sea Sir Salad. Rare families do not repeat back-to-back. Requests
from older saves remain valid until served or refreshed.
Each meal lasts 50 active ticks. Solid food uses two bites and a chew;
all seven drinks use the supplied LiquidSlurp at straw contact (tick 5).
After a successful delivery, SpongeBob blows bubbles, Mr. Krabs counts
bills, Sandy does karate, Mrs. Puff inflates, Larry flexes, Plankton drums
and Patrick cartwheels. Each gets 54 active ticks after eating. Squidward
plays his three-second clarinet flourish. Other residents keep their usual
reactions. Meals can overlap; a pending home visit resumes after the last
pose. Celebrations pay no extra reward and do not replay on reload.
Expressions change independently. Outdoor waits trigger a look of impatience
after 25 seconds for Squidward, 35 for Mr. Krabs, 45 for Dave, 52 for Patrick
and 60 for SpongeBob. No penalty. A meal resets the wait and gives a smile.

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
drift over the town with their own random stream, one per owned parcel.
Each visitor fades out after 50–110 active seconds. New arrivals are 95%
pink, 3% blue, 1.5% lilac and 0.5% gold. There are no guaranteed rare spawns.

**Town planning:** B opens Build. Pick a building, move the preview over
your land, click to pin (click again to change spots), then confirm with
Enter or the checkmark. Esc cancels. E or Move lets you choose any existing
building or plot on the map or from a list. Moving is free, keeps production
and rent, and lets walkers replan from their current positions. Hover a
building and press F to turn right or Shift+F to turn left. Each press turns
90°; keep going through 0°, 90°, 180°, 270° and back to 0°. Turn left and
Turn right also work in the placement preview. A gold chevron marks the
entrance side. Sandbox uses the selected item. Signs, lamps and ordinary
props still have two facings (F or Flip). Garden plots have no alternate facing.
Confirm a turn in place or pin a new location if a rectangular footprint
needs more space. Lettering, lights, picking and doorways follow the facing.

**Construction:** in Story, confirming a new home or business pays once and
reserves its footprint. The striped sign shows production time left. Open it
to wait, spend one jelly per 30 seconds remaining (rounded up), or send
Patrick after his Rock opens. He walks to one site and builds at double speed
on arrival. Click the sign to call him back. Moving an unfinished site keeps
progress and sends him to the new location. Finishing automatically opens
the building, grants its rewards and triggers any first arrival. Old buildings,
travel signs, plots, decorations, lights and Sandbox have no construction delay.

| Building | Base time at 1× |
|---|---:|
| Pineapple / Dave's house / Bakery | 0:30 / 0:45 / 1:00 |
| Net Store, Judy's house, Barg'N-Mart | 2:00 |
| Harry's house | 3:00 |
| Patrick's Rock, Squidward's house, Juice Bar, Chum Bucket, Chuminator, Police Station, KelpShake | 5:00 |
| Treedome, Reef Cinema, Gym, Boating School, Mrs. Puff's house, Fry Cook Museum, Plankton's Workshop | 10:00 |

**Asphalt:** once the Pineapple opens press R or click Build → Asphalt.
Left drag paints, right drag erases, middle drag pans. The Erase toggle also
works with the left button. Ctrl+Z undoes a whole stroke without undoing
production, purchases or other progress. R, Esc or Done returns to town.
Paving is free on owned, unoccupied tiles outside active clearing roots.
Routes replan after a stroke or undo. If no street is reachable, walkers
can cross open sand to a reachable doorstep. Disconnected street networks
still use the closest reachable street end for transfers.

**Land:** L, Build → Land or clicking unowned sand opens the parcel map.
Choose an owned diamond to visit or a neighboring + to see the price and
confirm a purchase. The central 18×18 is four 9×9 parcels. After building
the bakery, extend it by up to 12 more, to 36×36. The desktop price curve
is 10, 50, 160, 240, 400, 700, then 1,200 coins each, adapted from
`assets/moves-in/source/obb/assets/Spreadsheets/export/{Terrain,TerrainSlots,InitialUnlocks}.csv`.
The original `Quests/q_2.json` quest 40039 requires both the bakery and
a later fish house and points at a specific sector. This slice uses the
bakery and any adjacent parcel, with the supplied first reward of 10 coins
and 25 XP.

**Clearing:** after the first expansion, click an individual piece on owned
land, review its price, time and reward, then confirm Clear. The journal's
Locate button highlights an example. The first chosen piece adapts quest
40040 and tutorial debris 4095: 5 coins, instant, +5 XP and 1–2 jelly,
plus 25 coins and 25 XP once. Other pieces show timer bubbles; pop the XP
star to collect. Up to 16 jobs run at production speed. A job reserves its
root until collection. Other scenery remains decorative during placement.

**New neighbors:** after expanding and clearing one piece, Q or B offers both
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
25, 50, 75, 100, 150, 200, 250, 300, 400. Kitchen slots unlock automatically.
Use `job_slot` for a station and its zero-based position. Use `day_lot_index`
for compact live town indices.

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
swimmers above the original 14×14 grid. Place the Sand Castle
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
Click him to hear the supplied meow and see a heart. After at least 30
active seconds, a random street event can start a 15-second search when
he's out wandering.
Click Gary to find him or let him go home. Searches wait at least two
minutes before repeating and cannot take him from a leash walk. On a
new walk, a bubble brings Gary over if needed. SpongeBob waits for the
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

| Resident | Action | Production time | Claim |
|---|---|---|---|
| Mr. Krabs | Count money at the Krusty Krab (after Pineapple placement) | 5 min | 5 XP, 11 coins |
| SpongeBob | Jellyfish Dance at home (after opening the Net Store) | 2 min | 15 XP, 1 jelly |
| SpongeBob | Walk Gary (after Pineapple; follows at snail pace and waits at turns) | 5 min | 5 XP, 25 coins |
| SpongeBob | Walk a jellyfish (after Net Store; releases it without a catch) | 5 min | 5 XP, 25 coins |
| Dave | Sightseeing with a camera | 3 min | 5 XP |
| Dave | Popcorn outing at the Reef Cinema | 2 hours | 11 XP, 50 coins |
| Plankton | Drum up business outside the Chum Bucket | 4 hours | 14 XP, 65 coins |
| Red T119C / Green T119A / Blue T119B | Breakdance / Short-Circuit / Malfunction | 4 hours each | 14 XP, 65 coins each |
| Larry | Pump iron at the Gym | 4 hours | 14 XP, 65 coins |
| Larry | Lifeguard shift at Goo Lagoon | 2 hours | 11 XP, 50 coins |
| Larry + Sandy | Weightlifting contest | 1 hour | 29 XP, 125 coins, 1 jelly together |
| Mrs. Puff | Chat with lamp at home | 5 min | 5 XP, 11 coins |
| Mrs. Puff + SpongeBob | Driving lesson at school | 1 hour | 10 XP, 40 coins |
| Mrs. Puff + Squidward | Compare notes at home | 4 hours | 14 XP, 65 coins |
| Mrs. Puff + 1–3 pupils | Museum field trip | 1 hour | 10 XP + 5 XP per pupil, 40 coins |
| Patrick | Lift my rock | 2 min | 5 XP |
| Squidward | Clarinet parade | 5 min | 5 XP, 11 coins |
| Sandy | Karate practice | 5 min | 5 XP, 11 coins |
| Sandy + SpongeBob | Spar by the Treedome | 5 min | 12 XP, 22 coins together |
| Judy | Sniff fresh buns | 5 min | 5 XP, 11 coins |
| Harry | Practice scowling | 5 min | 5 XP, 11 coins |

Outdoor jobs unlock when that resident moves in. Patrick walks to his actual
rock before beginning his reps. The other five performers roam the streets.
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
- Dave, Judy or Harry stumbles and yelps at impact. Up to two free
  neighbors stop to check on them. The stumble has no speech balloons.
- Mr. Krabs cries “Money, money, money!” and sprints to scoop up a loose coin. The coin is part of the
  animation and does not change the player's balance.
- Plankton sneaks up to the Krusty Krab and Mr. Krabs shouts as he gives chase.
- Gary meows as he wanders off for a short search.
- Patrick snores on a street or SpongeBob blows an enormous bubble that
  whooshes and pops. A nearby idle neighbor can ride inside the bubble,
  then land back on the same stretch of street. The rider's wish stays
  available in midair; a meal can start during the ride. A passenger adds
  no second pickup. Selecting the rider keeps them airborne. Due rent
  waits until landing. The bubble
  waits 90–150 seconds before becoming eligible and has a random
  4–7 minute cooldown after each appearance. Each of these two moments earns 1 XP
  and a 10% chance of 1 jelly. One pickup per actor can wait.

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
10/15/25 XP, plus 1 jelly on the third step. B → Places adds Sandy after two expansions and the Net Store,
Judy after level 4 and five residents, Harry after level 5 and six. All
three require the store, grant 10 XP, and leave the delivery milestones
for plots 6–12 intact. Their homes cost 1,500/250/600 coins. The Treedome
pays 100 coins and 18 XP per six production hours; the other two homes
each pay 40 coins and 3 XP every three hours.

**Reef Cinema:** level 5 and a Bakery unlock the 1,600-coin theater in
B → Places. Click the theater or Dave → Popcorn outing. The screening
starts when he enters (six minutes at 20×). His reward and two-minute
cooldown are independent of sightseeing. The two jobs share Dave's time.

**Chum Bucket:** collect a Krabby Patty at the grill and open the Net Store
to unlock the 500-coin restaurant under B → Places. On first opening
Plankton arrives in his original skippable short. He roams and asks for
plain Toast, switching to Salad if missed. Like Mr. Krabs, he works from a business without home rent.
Click Plankton → Drum up business for a march around the entrance. The
timer starts on arrival. The 56-frame mallet pattern and drum sound run
in real time even at 20× (12 minutes for the job).

Click the Chum Bucket or choose B → Services to place the Chuminator
(500 coins). The mill and the Bucket start with two independent slots
each, with separate upgrades and boosts. Grind 60 coins into three Chum
Chunks in 30 minutes at the mill. At the Bucket, grill one chunk into a Chum
Patty in 1 hour, then combine one patty and one bun into a Chum Burger in
2 hours. Pantry sales pay 4, 6 and 10 coins respectively. Keep a burger
in stock for Plankton’s next eligible wish. Drag it from the Wishes tray
for 50 coins and 1 XP plus the ordinary bonus. The Toasterbots can request it
after they move in. New requests account for burgers already spoken for.

**KelpShake:** opening the Net Store unlocks kelp at the Seed Shop and
Q → Best Frenemies. Plant for 12 coins per plot. Collect two kelp and 2 XP
after ten production minutes. One collected harvest and an open Chum Bucket
unlock the 3×3 restaurant in B → Services or the journal. Pay 1,000 coins;
it opens after five production minutes for 10 XP. Click the restaurant to
blend two kelp into one Kelp Shake in three production minutes for 12 XP.
Both slots share their own upgrades and boost, independent of the Juice Bar.
Pantry sales pay 5 coins per kelp and 11 per shake.

**Best Frenemies:** follow Mr. Krabs and Plankton from rivalry to truce in
the journal. Collect two shakes. Dave has priority for the next drink when
available and hungry or between tastes. Existing orders stay in place.
Serve his current wish, then
give him two requested shakes within 20 active minutes, with a normal meal
between them. Each shake pays 55 coins and 1 XP plus the usual bonus and
gives 240 seconds of fullness. Dave grows green fur on the second shake.
After he recovers, claim the partners’ gift once: 100 coins, 25 XP and 1 jelly.

From Dave’s first transformation, SpongeBob and Patrick can also request
stocked shakes. Each drinker has a separate 20-minute window and 90-second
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
Plankton can run a 30-minute experiment while the kitchens work. Claim 20
coins, 8 XP and one robot part. The lab has its own two-minute cooldown.
Store up to 20 parts. Click their pantry tile to find the Bucket; trade
them at the lab for 10 coins each.

**Plankton’s Workshop:** B → Services lists the requirements. Open the Chum
Bucket and Chuminator, deliver a Chum Burger to Plankton, claim one experiment
and claim Drum up business. Sold robot parts still count. The 2×2 Workshop
costs 500 coins and takes ten production minutes. Opening pays 10 XP, adds
three residents and introduces the trio through the Workshop panel. Click
the Workshop to assign several jobs in succession or a robot to follow a
single job. Each takes 12 minutes at 20×. Each robot has a separate cooldown
and asks for Toast or an available Chum Burger. Red represents the household
for one rent visit and one 100-coin, 18-XP payment every six production hours.

**Orchard:** the Net Store unlocks Barg'N-Mart (350 coins). Open it to
use B → Orchard. Plant one 1×1 tree of each kind at its unlock level, then
one more of that kind every two levels, up to six each (24 total).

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
| Apple Juice | None | 4 apples | 2 min | 360 s | Judy, Harry, Sage, Coral |
| Orange Juice | None | 4 oranges | 1 min | 420 s | Patrick, Harry |
| Orange Nut | Level 8 and an Orange Tree | 4 oranges, 1 Orange Juice | 5 min | 600 s | Patrick |
| Lemonade | Lemon Tree | 4 lemons | 4 min | 480 s | Sandy |
| Limeade | Lime Tree | 4 limes | 8 min | 864 s | Squidward, Harry |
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
ticks waits for collection. The walk timers advance offline. Routes and
the ambient Gary search are transient. BBDY (5,795 bytes) stores an active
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
Destination slots are stable; removing a lamp compacts its facing bit with
its color and brightness. An unplaced item cannot have a facing bit set.
The writer selects the earliest compatible format from
BBD3 onward; a stamped Story town uses at least BBDT. Sandbox BBTOWN 2 adds per-object light mode and BBTOWN 3 adds
facing; version 4 uses the same columns and permits rear facings 2 and 3
on buildings. Default layouts still use version 1. BBD1 and BBD2 upgrade on the next save;
BBD1 starts with the original six positions and four parcels. Unreadable
slots are not offered as empty.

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
| Gary at the Pineapple, click and search | `src/render/{gary.c,walk.c,walk.h,actors.c,art.h,sprites.c,town.c,lighting.c}`, `src/{game.h,editor.c,audio.h}`, `src/ui/{wishes,story}.c`, `src/platform/{input,mixer}.c`, `tests/gary_test.c`. Supplied `assets/moves-in/characters/gary/{portraits/Gary_Portrait.png,voice/en/GA006_rev1.wav,animations/Gary_S_Idle.json,animations/Gary_S_Walk.json}`. | HEX-41, HEX-274, HEX-331, HEX-524 |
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
| Full quarter turns, rear art and entrances | `assets/desktop/rear-views.png` · 6×6 cells, longest side 512 px, top-left aligned, adapted from the front sprites in `src/catalog.c` and desktop destination art. Order: `load_rear_views` in `src/render/sprites.c`; the tower is shared. `src/{game.h,catalog.h,editor.c,story.c,destination.c,platform/input.c}`, `src/core/{grid.c,save.c,town.h,day.c,day.h,day_save.c,streets.c,streets.h,destinations.c}`, `src/render/{art.h,town.c,walk.c,routines.c,encounters.c,school.c,lighting.c,lighting.h,shadows.c,shadows.h}`, `src/ui/{menus,widgets,decor,destination}.c`, `src/ui/widgets.h`, `tests/{core,editor,day,day_save,fields,destinations,lighting,picking,plankton,streets,commute,school}_test.c`. | HEX-422–429 |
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
| Reef Cinema, alternate Dave assignment | `src/core/{day.h,day.c,day_save.c,work.c}`, `src/{story.c,game.h}`, `src/render/walk.{c,h}`, `src/ui/{neighborhood,activities,work}.c`, `tests/{cinema,day_save}_test.c`. Source `assets/moves-in/characters/gene/frames/building/ReefCinema.png`, `Tasks.csv` DID 24. | HEX-249 |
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
| Lagoon surf | `src/render/{art.h,sprites.c,destination_land.c}`, `src/destination.c`. Three background swimmers reuse `assets/moves-in/characters/{sophie,tyler,martha}/portraits/Portrait_{Sophie,Tyler,Martha}.png` respectively. | HEX-541 |
| Mrs. Puff, Boating School, Fry Cook Museum, home visits, lessons and BBDM | `src/core/{day.h,day.c,day_save.c,preferences.c,work.c}`, `src/{game.h,story.c}`, `src/platform/{loop,input}.c`, `src/ui/{school,neighborhood,activities,work,menus,level,pickups}.c`, `src/ui/widgets.h`, `src/render/{art.h,school.c,town.c,walk.c,lighting.c,signage.c,actors.c,meal.c,mood.c,rig_mood.c,sprites.c}`, `tests/{school,commute,mood,rig_data,day_save}_test.c`. Supplied `assets/moves-in/shared/frames/{building/BoatingSchool.png,debrisdeco/Boat1.png}`, `assets/moves-in/characters/{mrs-puff/frames/building/MrsPuffsHouse.png,king-neptune/frames/building/FryCookMuseum.png}`, `assets/moves-in/characters/mrs-puff/obb/portraits/Portrait_MrsPuff{,_Puffed}.png`. | HEX-38, HEX-112–113, HEX-148, HEX-328, HEX-405–410 |
| Outdoor assignments, cooldowns and collections | `src/core/{day.h,work.c,fishing.c}`, `src/{game.h,story.c}`, `src/ui/{activities,work,wishes,fields,fishing,pickups}.c`, `src/platform/{loop,input}.c`, `tests/{activities,work,commute}_test.c` | HEX-196, HEX-213–214, HEX-221, HEX-225 |
| Outdoor performance drawing and walking | `src/render/{town,routines,walk}.c`, `src/render/walk.h`. Patrick uses `assets/moves-in/characters/patrick/{frames/building/PatricksRock.png,obb/portraits/Portrait_Patrick.png}`. Solo references: `assets/moves-in/source/obb/assets/Spreadsheets/export/Tasks.csv` DIDs 25, 41, 86, 31, 104. | HEX-110 (Squidward), HEX-222–224, HEX-226 |
| Patrick's airborne rock and stationary sand | `assets/desktop/patrick-rock-lift.aseprite` → `assets/desktop/{patrick-rock-lift,patrick-rock-sand}.png`. Original dome and aerial plus a rounded underside; the separate sand rim stays at the footprint. `src/render/{actors,town,routines,sprites,lighting}.c`, `src/render/art.h`, `src/ui/{activities,work}.c` | HEX-222, HEX-246 |
| Stationary activity popup | `src/game.h`, `src/story.c`, `src/ui/activities.c`, `tests/activities_test.c`. `pin_activity_popup` chooses its bounds once on selection. | HEX-213 |
| Independent drink and solid meal playback | `assets/moves-in/audio/effects/{Drink,Eat}.wav`, `src/audio.h`, `src/platform/mixer.{h,c}`, `src/core/production.{c,h}`, `src/render/meal.c`, `src/story.c`, `tests/juice_test.c`. | HEX-92, HEX-247 |
| Clarinet, moving model arms and musical phrases | `assets/desktop/clarinet.wav` (3 s mono 48 kHz), `assets/moves-in/shared/frames/debrisdeco/Icon_Clarinet.png` (menu), `src/render/{sprites.c,art.h,town.c,walk.c,actors.c}`, `src/platform/{loop,mixer}.c`, `tests/encounters_test.c`. Former portrait prototype `assets/desktop/clarinet-player.{aseprite,png}` is reference only. The playing model uses the original body, both wrist/finger chains, blowing mouth and hand-mounted instrument. | HEX-191–192, HEX-195, HEX-223, HEX-232 |
| Skeletal models, animation sampling and rendering | `tools/rigs/{model,curves,export}.py`, `assets/desktop/rigs/`, `src/render/{rig_data.h,rig_data.c,rig_mood.c,actors.c,art.h,sprites.c,town.c,routines.c,walk.c,meal.c}`, `src/game.h`, `src/platform/loop.c`, `src/ui/{fields,work}.c`, `tests/rig_data_test.c`. See **Character models** below. | HEX-73, HEX-227–232 |
| Karate travel, concurrency, rewards and menus | `src/core/{day.h,work.c,day_save.c}`, `src/render/{walk.h,walk.c,actors.c,routines.c,landscape.c}`, `src/{game.h,story.c}`, `src/ui/{work,activities,fields,fishing,wishes}.c`, `tests/{activities,work,commute,day_save}_test.c` | HEX-117, HEX-241–245 |
| Directional shadows, shaded swimmers and sign | `src/render/{shadows.c,shadows.h,lighting.c,encounters.c,jellies.c,jelly_art.c,town.c}`, `tests/lighting_test.c` | HEX-193–194, HEX-197 |
| Series decorations, stable IDs 75–87 | `src/catalog.{c,h}`, `src/ui/{decor,menus,neighborhood}.c`, `src/render/{town,lighting}.c`, `tests/decor_test.c`. Source paths below. | HEX-198–212 |
| Turn buildings and preserve shop lettering | `src/render/{signage.c,signage.h,town.c,walk.c,lighting.c}`, `src/core/{town.h,grid.c,day.c,save.c,streets.c}`, `src/{editor,story}.c`, `src/ui/menus.c`, `src/platform/input.c`, `tests/{core,editor,picking,commute}_test.c`. | HEX-215–218 |
| Story paving, connected strokes, projected routes and road-only undo | `src/{game.h,editor.c,story.c,editor.h}`, `src/platform/input.c`, `src/ui/{menus,neighborhood}.c`, `src/render/{town,landscape,walk}.c`, `src/core/{day,streets}.c`, `tests/{editor,day,streets,picking,commute,visits}_test.c` | HEX-219–220 |
| BBD8, BBD9, BBDA and BBDB save extensions | `src/core/{day.h,day_save.c}`, `tests/day_save_test.c` | HEX-198, HEX-218, HEX-220–221 |
| Time of day, window stencils, per-lamp diffuse light and preview | `src/core/day.h`, `src/platform/loop.c`, `src/render/{lighting.h,lighting.c,art.h,sprites.c,town.c}`, `src/ui/decor.c`, `tests/lighting_test.c` | HEX-179, HEX-181, HEX-187, HEX-190 |
| Light from windows and lamps onto sand and paths | `src/render/{lighting.h,lighting.c,town.c}`, `src/ui/decor.c`, `tests/lighting_test.c`. Draw the broad pool behind the silhouettes, then the pane or dome interior, then a soft wash from the source to the ground. The lamp preview uses the same shade positions and falloff. | [HEX-483](https://linear.app/hexdigest/issue/HEX-483), [HEX-490](https://linear.app/hexdigest/issue/HEX-490) |
| Treedome interior after dark | `src/render/{lighting.h,lighting.c,town.c,actors.c,school.c,shadows.c}`, `src/game.h`, `tests/lighting_test.c`. Full-color light textures are made at load from the supplied Treedome and the rear atlas. The depth-only cutout pass protects moving silhouettes in front of the garden. | [HEX-483](https://linear.app/hexdigest/issue/HEX-483) |
| Patrick’s street nap lighting | `src/render/{town.c,encounters.c,encounters.h,lighting.c}`. Finish the street before the sky pass, then light Patrick’s sideways pose on the same pass as pedestrians. His floating Zs use the foreground tint. | [HEX-484](https://linear.app/hexdigest/issue/HEX-484) |
| Giant bubble, wish and rent lighting | `src/render/{lighting.h,lighting.c,bubble_ride.c}`, `src/ui/{wishes,pickups}.c`. `bubble_tint()` follows the sky across dawn, noon, dusk and night. | HEX-547 |
| Bubble passenger and Patrick’s net mishap | `src/{game.h,story.c}`, `src/render/{encounters.h,encounters.c,bubble_ride.c,walk.c,actors.c,rig_mood.c,lighting.c,net.h,net.c,town.c}`, `tests/{bubble_ride,encounters,retreat}_test.c`, `CMakeLists.txt`. Reuses SpongeBob’s `SpongeBob_S_IdleBubble` wand clip, the cast rigs and net, with `assets/moves-in/audio/effects/{BubbleWoosh,SB_NET_FX,Pop}.wav`. | HEX-326, HEX-338, HEX-560 |
| Random city events and animation | `src/render/{encounters.h,encounters.c,walk.h,walk.c,gary.c,actors.c,rig_mood.c,town.c}`, `src/game.h`, `tests/{encounters,walk,gary}_test.c`. Shared clock, encounter eligibility, facing, raised fins, stumble and two-step. | HEX-116, HEX-334, HEX-337, HEX-548–549, HEX-551 |
| Citizen stumble voice | `src/audio.h`, `src/platform/mixer.c`, `assets/moves-in/characters/bottomite/voice/en/Bottomite1_17_EN.wav` (`Citizen_Ouch` in `assets/moves-in/catalog/sound-events.tsv`). Effects volume and mute apply to the yelp. | HEX-550 |
| Street sounds and wordless stumble | `src/audio.h`, `src/render/encounters.{c,h}`, `src/platform/mixer.{c,h}`, `tests/encounters_test.c`. The mixer plays each beat once, independently of player actions. Greeting chirps and snoring are generated in the mixer. Supplied `assets/moves-in/audio/effects/{SB_BANJO_FX,BubbleWoosh,Pop}.wav`, `assets/moves-in/characters/mr-krabs/voice/en/MrKrabs_44_EN.wav` and Gary's meow. | HEX-557–558 |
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
| Barg'N-Mart ingredient specials and BBDS | `src/core/{market.c,day.h,day.c,day_save.c}`, `src/game.h`, `src/story.c`, `src/ui/{production,neighborhood}.c`, `tests/{market,day_save,juice,pantry}_test.c`, `assets/moves-in/source/obb/assets/Spreadsheets/export/{Vendors,VendingStock}.csv` | [HEX-271](https://linear.app/hexdigest/issue/HEX-271) |
| Click-away selection and resident hints | `src/editor.c`, `src/platform/input.c`, `src/story.c`, `src/clearing.c`, `tests/editor_test.c` | HEX-120 |
| Expressions and patience | `src/render/mood.h`, `src/render/mood.c`, `src/render/sprites.c`, `src/render/town.c`, `tests/mood_test.c`. `assets/desktop/moods.aseprite` → `assets/desktop/moods.png`. Columns in resident order, rows happy, curious and impatient, 128×256 with 8 px gutters. | HEX-132–138 |
| Patrick and Squidward meal faces | `assets/desktop/neighbor-meals.aseprite` → `assets/desktop/neighbor-meals.png`, `src/render/meal.c`. Patrick then Squidward, open bite above chew. | HEX-118–119 |
| Wild jellyfish motion and palettes | `src/render/jellies.h`, `src/render/jellies.c`, `src/render/jelly_art.c`, `tests/jellies_test.c`. World-space motion, procedurally drawn bells and tendrils, no click capture. | HEX-139–140 |
| Net Store, planning and fishing controls | `src/catalog.h`, `src/catalog.c`, `src/core/day.c`, `src/story.c`, `src/ui/{neighborhood,tasks,level,fishing,story,menus}.c`, `src/platform/input.c`, `src/game.h` | HEX-101–103 |
| Net Store and menu icon | `assets/desktop/net-store.aseprite` → `assets/desktop/net-store.png`. Adapted from `assets/moves-in/shared/frames/building/BubbleStand.png`, `assets/moves-in/shared/frames/debrisdeco/Icon_JellyFishNet.png`. Sound `assets/moves-in/audio/effects/SB_NET_FX.wav`, `src/platform/mixer.c`. | HEX-153 |
| Shared rarity weights, two-minute trips, claims and persistence | `src/core/fishing.c`, `src/core/day.h`, `src/core/day_save.c`, `src/platform/loop.c`, `tests/{fishing,fishing_story,day_save,jellies}_test.c` | HEX-149–151 |
| Group pursuit, target, net swings and queued home routes | `src/render/{walk.h,walk.c,town.c}`, `tests/fish_walk_test.c` | HEX-152 |
| Jelly recipes, diet rules and kitchen interaction | `src/core/{day.c,production.c,production.h}`, `src/ui/{wishes,production,story,pickups}.c`, `src/story.c`, `src/render/meal.c`, `tests/{day,production,jelly_food}_test.c`. See `assets/moves-in/source/obb/assets/Spreadsheets/export/{Recipes,Resources,Units,Wishtables}.csv` (92, 96, 32; units 3016, 3052). | HEX-104, HEX-155–157 |
| Toast, Jellied Toast and Jelly Patty | `assets/moves-in/shared/frames/debrisdeco/{Toast,Toast_Jam,JellyPatty}.png`, `src/render/sprites.c` | HEX-154, HEX-158–159 |
| Home door transfers and passing | `src/render/walk.c`, `src/render/town.c`, `tests/traffic_test.c`, `tests/visits_test.c` | HEX-130–131 |
| Mixer, loop transitions, effect paths and preferences | `src/audio.h`, `src/platform/mixer.h`, `src/platform/mixer.c`, `src/platform/loop.c` | HEX-77, HEX-78 |
| Sound panel and mute controls | `src/ui/menus.c`, `src/ui/title.c`, `src/platform/input.c`, `src/editor.c`, `src/story.c` | HEX-76, HEX-78 |
| First neighborhood, prerequisites, milestones, rewards and repeat wishes | `src/core/day.h`, `src/core/day.c`, `src/story.c` | HEX-8, HEX-9, HEX-61 |
| Inventory and timed recipes | `src/core/production.h`, `src/core/production.c` | HEX-5 |
| Versioned, checksummed town slots | `src/core/day_save.c` | HEX-74, HEX-10 |
| Building-specific production, pantry, location hints, balances | `src/ui/production.c`, `src/ui/story.c`, `src/ui/tasks.c`, `src/story.c` | HEX-66, HEX-85 |
| Single-column Wishes tray, scroll, moving targets, drag capture and payout | `src/ui/wishes.c`, `src/ui/widgets.h`, `src/platform/input.c`, `src/story.c`, `src/ui/pickups.c`, `tests/juice_test.c` | HEX-61, HEX-87, HEX-356 |
| HUD rail, payout endpoints and fixed journal tabs | `src/ui/{menus,story,decor,pickups,widgets,tasks}.c` | HEX-357–358 |
| Seeded meal demand, expiry, no-penalty refresh and lesson retries | `src/core/{day.c,day.h,preferences.c}`, `src/platform/loop.c`, `src/ui/wishes.c`, `tests/{preferences,day,jelly_food}_test.c` | HEX-359–360 |
| Story construction, dynamic striped sign, earned jelly skips and save extension | `src/core/{day.h,day.c,day_save.c}`, `src/{story,editor}.c`, `src/platform/loop.c`, `src/render/{town,lighting}.c`, `src/ui/{construction,level,tasks,neighborhood,fishing,menus}.c`, `tests/{day,story,day_save,dialogue,plankton}_test.c` | HEX-258, HEX-362–363, HEX-365 |
| Permanent station efficiency and Shift-click batches | `src/core/day.c`, `src/{game.h,story.c,editor.c}`, `src/ui/{production,recipes}.c`, `src/platform/input.c`, `tests/{juice,pantry}_test.c` | HEX-364, HEX-385 |
| Temporary production boosts, unscaled timers and BBDK | `src/core/{day.h,day.c,day_save.c}`, `src/{game.h,story.c}`, `src/platform/loop.c`, `src/ui/{production,recipes,tasks}.c`, `tests/{pantry,day_save}_test.c` | HEX-364, HEX-400–401 |
| Per-item limits, growth by station, blocked pickup and discard | `src/core/{production.h,production.c,day.h,day.c}`, `src/{editor.c,game.h,story.c}`, `src/ui/{menus,production,story,widgets,pickups,recipes,neighborhood}.c`, `src/ui/widgets.h`, `tests/{production,day_save,pantry}_test.c` | HEX-402 |
| Patrick's construction route, assignment and hammering | `src/core/{work,day}.c`, `src/render/{walk.h,walk.c,town.c,art.h,sprites.c}`, `src/ui/{activities,fields,fishing,construction}.c`, `tests/commute_test.c`, `assets/desktop/patrick-builder.aseprite` → `assets/desktop/patrick-builder.png` (12 poses, 384×416 cells, four columns, 40 active ticks). | HEX-366–367 |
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
| Vertex-tinted sand, grain, ripples, parcel edges, 16 street masks and stable reef clusters | `src/render/landscape.c`, `src/catalog.h`, `src/catalog.c` | HEX-56, HEX-83, HEX-84 |
| Sprites, depth, contact shadows, alpha picking, bubbles, outlines and previews | `src/render/town.c` | HEX-29 |
| Stable kind IDs, seven Sandbox tabs, footprints, sprite anchors and initial lots | `src/catalog.h`, `src/catalog.c` | HEX-60, HEX-167, HEX-199 |
| Runtime image paths, GPU resources, CPU masks and fonts | `src/render/art.h`, `src/render/sprites.c` | HEX-60 |
| Desktop fonts | `assets/fonts/lilita-one.ttf`, `assets/fonts/nunito.ttf` · regular and weight 800 respectively, converted from the gallery WOFF2s. CMake stages both licenses from `assets/moves-in/browser/fonts/`. | HEX-60 |
| Mouse capture, shortcuts, editing, road strokes and undo | `src/platform/input.c`, `src/editor.h`, `src/editor.c` | HEX-7, HEX-58 |
| HUD, catalog, selection, placement, controls, pause and reset | `src/ui/menus.c`, `src/ui/widgets.h`, `src/ui/widgets.c` | HEX-4 |
| Headless checks | `tests/core_test.c`, `tests/catalog_test.c`, `tests/projection_test.c`, `tests/picking_test.c`, `tests/editor_test.c` | HEX-57 |

The sandbox’s editable 36×36 map starts with 40 objects and 133 street tiles. The first
32 catalog entries and 21 additional entries on the last three `catalog_item`
pages are placeable. Scenery draws on unoccupied sand without
claiming a plot. Append stable IDs rather than reordering saved kinds. CMake
stages the PNG paths in the runtime tables plus `path0.png` through
`path15.png` under `build/assets/`. Keep these paths literal and relative to
`assets/moves-in/`. CMake stages the 23 file-backed effects, including
`desktop/krabs-money.wav`, the supplied loops and voices, the Stadium Rave
and Ticki tracks, and the clarinet phrase. The `desktop/` prefix resolves
under `assets/` instead. The mixer generates the snore and two chirps.
Run the catalog test from the build directory to verify
the staged files.

**Sandbox controls:** drag the map or use WASD/arrows, scroll to zoom, Home to recenter.
Click a building to move or remove it. B opens Build; click a plot to pin it,
then Confirm or Enter. F / Shift+F turn selected buildings right / left. F flips decor. R enables paths (left paint, right erase, middle pan).
G toggles the grid, Ctrl+Z undoes one edit or whole stroke, Esc backs out or
pauses. F3 toggles the simulation clock, frame rate and cursor cell.

## Character models

Sixteen residents use thirteen weighted rigs. Gary has a separate pet rig.
The three Toasterbots share
one mesh and motion set but have separate materials and poses. The two
officers share a uniform and motions, with individual head drawings, body
proportions and stride lengths. The export is
offline: `python tools/rigs/export.py` (Python 3.11+, NumPy and UnityPy
1.25.4); append a slug to rebuild one actor. The importer looks up
`assets/moves-in/catalog/unity-objects.tsv`, uses serialized mesh, transform
and skin data under `assets/moves-in/source/obb/assets/bin/Data/` and reads
the supplied motion JSON. CMake copies only `assets/desktop/rigs/*.rig`
and the referenced textures for the runtime. No Unity engine is required.

| Runtime file in `assets/desktop/rigs/` | Skeleton · walk/idle prefix | Body sheet under `assets/moves-in/` | Linear |
|---|---|---|---|
| `krabs.rig` | MrKrabs_S · MrKrabs_S, CountMoney | `characters/mr-krabs/obb/parts/MrKrabs_Body_S.png` | HEX-236, HEX-535 |
| `spongebob.rig` | SpongeBob_S · SpongeBob_S, WalkKite and IdleBubble | `characters/spongebob/obb/parts/SpongeBob_Body.png` | HEX-240, HEX-245, HEX-531 |
| `gary.rig` | Gary_S · 60 frames each, foot height normalized per frame | `characters/gary/obb/parts/Gary_Body.png` | HEX-524 |
| `dave.rig` | Green_Male_Average_Bare · Male_Average_Bare | `shared/obb/shared-models/Green_Male_Average.png` | HEX-234 |
| `patrick.rig` | Patrick_S · Patrick_Bare | `characters/patrick/obb/parts/Patrick_S.png` | HEX-238 |
| `squidward.rig` | Squidward_S · Squidward_Bare | `characters/squidward/obb/parts/Squidward_S.png` | HEX-237 |
| `sandy.rig` | Sandy_S · Sandy_Bare | `characters/sandy/parts/Sandy_S.png` | HEX-233, HEX-241 |
| `judy.rig` | Pink_Female_Average_Bare · Female_Average_Bare | `shared/obb/shared-models/Pink_Female_Average.png` | HEX-239 |
| `harry.rig` | Blue_Male_Average_Bare · Male_Average_Bare | `shared/obb/shared-models/Blue_Male_Average.png` | HEX-235, HEX-227 |
| `plankton.rig` | Plankton_S · Plankton_Bare | `characters/plankton/obb/parts/Plankton_S.png` | HEX-349 |
| `larry.rig` | LarrytheLobster_S · LarrytheLobster_Bare, S_Cheer and S_Eating | `characters/larry/obb/parts/LarrytheLobster_Body.png` | HEX-404 |
| `puff.rig` | MrsPuff_S · MrsPuff_Bare, S_Cheer and S_Eating | `characters/mrs-puff/obb/parts/MrsPuff_Body.png` | HEX-38, HEX-407 |
| `toasterbot.rig` | RobotMinion_S_R · RobotMinion_S, normal costumes 15–17. `shared/animations/RobotMinion_S_*.json`, `characters/toasterbot-{red,green,blue}/portraits/Portrait_RobotMinion_{Red,Green,Blue}.png` | `shared/obb/shared-models/RobotMinion.png`, `characters/plankton/obb/props/Plankton_props.png`. Original alpha-coloring materials affect the casing only. Clips 2–6: dance, short, fall, eat and cheer. Seasonal costumes 18–20 are separate. | HEX-471, HEX-473–474, HEX-479 |
| `officer.rig` | PoliceFish_S · PoliceFish_Bare. `characters/police-fish/animations/PoliceFish_{Bare_Idle,Bare_Walk,S_Cheer,S_Eating}.json` | `characters/police-fish/obb/parts/PoliceFish_S.png`. Retain the animated `BN_HEAD` joint for the two sets of desktop expressions. | HEX-49, HEX-485–488 |

`RIG1` holds named joints, texture coordinates, four preweighted bind-space
positions per vertex, triangle indices and 30 Hz world transforms for each
clip. Pose 0 is idle, 1 is walk; 2 and 3 are actor-specific performances.
`animate_steps` drives walk distance independently of the production clock;
`pose_actors` renders to a supersampled depth-tested sheet before the map.
Positive model Z faces the viewer. Keep the two separate prop bindings:
`assets/moves-in/characters/squidward/obb/props/Squidward_T.png` follows
`Squidward_S_WalkClarinet` + `Squidward_S_Clarinet@Walk`, while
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
| Sound controls | `shared/frames/SpongebobUI/{MusicOnButton,MusicOffButton,SoundOnButton,SoundOffButton}.png` |
| Audio references | `catalog/audio.tsv` gives mappings and confidence, duration for WAVs and hashes. `catalog/sound-events.tsv` indexes the OBB event names. |
| Buildings, UI, items and tiles | `shared/frames/{building,SpongebobUI,debrisdeco,terrainsheet}/`, `characters/<slug>/frames/`. `data/atlas-data/` holds atlas metadata. |
| Wishes tray and reaction | `shared/frames/SpongebobUI/{FoodMenu,wishlisttab,wish_list_footer,wish_cloud_full}.png`. See `source/obb/assets/Quests/q_3.json` quest 40032 for Dave's inventory-to-resident gesture. |
| Bite expressions and finishes | Full figures below, with facial pieces adapted from `characters/mr-krabs/parts/MrKrabs_Swiss.png`, `characters/spongebob/parts/SpongeBob_Body.png` and `shared/obb/shared-models/Green_Male_Average_Swiss.png`. Finishes: `characters/spongebob/obb/portraits/spongebob_excited.png`, `characters/mr-krabs/obb/portraits/Portrait_MrKrabs_CoveredInFood.png`, `shared/frames/SpongebobUI/valentine_heartIcon.png`. |
| Eating timing references | `audio/effects/Eat.wav`, `characters/spongebob/animations/SpongeBob_S_Eating.json`, `characters/mr-krabs/animations/MrKrabs_S_Eating.json`, `shared/animations/Male_Average_Eating.json`. The desktop renderer adapts their timing to the portraits. |
| Added reef variants, IDs 49–63 | `shared/frames/debrisdeco/{SeaWeed_Medium_Blue,Seaweed_Medium_Teel,Kelp4_Medium,seaplanttall2,BumpyPlant1_Medium,Plant1_Medium,Plant5_Medium,WhiteFlower_Small,WeirdCactusFormation,CoralTreeMedium,KelpOnRock,LifeOnRock,LargeCoralFormationV1,GiantClam,DriftwoodBuried}.png`. ID 64 is the Net Store. |
| Landmarks (HEX-200, HEX-202, HEX-204, HEX-206–208, HEX-212) | `shared/frames/building/{WishingWell,GoldenSpatula}.png`, `shared/obb/object-icons/GloveWorldBalloon_Portrait.png`, `shared/frames/obj_portraits/{FlyingDutchmanStatue,Rocket}.png`, `shared/frames/debrisdeco/{SpongeBuckStatue,JellyHivePremium}.png` |
| Beach & fun (HEX-201, HEX-203, HEX-205, HEX-209–211) | `shared/frames/debrisdeco/{LifeGuardTower,BeachUmbrella,MusselBeachSign,MM_KrabbyPattyStatue,BB_KrabbyPattyStatue,Jukebox}.png` |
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
| Pearl | `characters/pearl/parts/PearlKrabs_S.png` | HEX-39 |
| Mrs. Puff | `characters/mrs-puff/parts/MrsPuff_Body.png` | HEX-38 |
| Dave | `characters/dave/index.json` → shared `Green_Male_Average` | HEX-54 |
| Larry | `characters/larry/index.json` → Gym 1009, rig `LarrytheLobster_S` and ten clips | HEX-42, HEX-404 |
| Kevin the Sea Cucumber | `characters/kevin/index.json` · unit 3012, rig `KevinSeaCucumber_S`, `characters/kevin/frames/building/JellySpottersStand.png` | HEX-50 |

All other review tickets are linked in the corresponding per-character indexes.
The raw Unity files are preserved as data. `catalog/files.tsv` uses `file#object_id`
for decoded objects and appends the frame name for individual atlas crops.

## Planned · code

| Question | Location | Linear |
|---|---|---|
| Held prop follow-ups | See `src/render/routines.c` and `src/render/actors.c` for Judy's bun and Dave's camera. The beach weights remain a separate polish pass. | HEX-542, HEX-544, HEX-546, HEX-421 |
| Partner patrol at both hero introductions | Schedule after HEX-293 and HEX-296. MP4 review HEX-468 precedes gameplay integration. SpongeBob and Patrick meet the passing heroes and fully disappear in tornadoes before changing into the two supplied costumes (`assets/moves-in/characters/spongebob/obb/costumes/SpongeBob_MermaidMan.png`, `assets/moves-in/characters/patrick/obb/costumes/Patrick_Costume_BarnacleBoy.png`). Separate from the Boatmobile patrol. | [HEX-463](https://linear.app/hexdigest/issue/HEX-463), HEX-464–470 |
| Next citizens and their quests | Extend the Judy and Harry level/population rules. Major unlocks: Kevin via jellyfishing. Order open. See `src/core/level.h` and `assets/moves-in/catalog/units.tsv`. | HEX-141, HEX-146 |
| Further assignments and interactions | Extend the activity roster. See `assets/moves-in/source/obb/assets/Spreadsheets/export/Tasks.csv` for solo references. | [HEX-100](https://linear.app/hexdigest/issue/HEX-100) |
| Further food and drink choices | Beyond the 28 current products, consult `assets/moves-in/source/obb/assets/Spreadsheets/export/Resources.csv`: 116 food/drink consumables, including 94 on enabled units’ default wish lists. | HEX-160 |
| Additional activities | Paired movie night and pretend Mars trip. | HEX-108 |
| Remaining player-approved activities and town events | See Linear for outstanding encounters and assignments such as the clarinet duel. Patrick’s street nap, Squidward’s sign, karate and the museum field trip are playable. Source: `assets/moves-in/source/obb/assets/Spreadsheets/export/Tasks.csv`. | [HEX-116](https://linear.app/hexdigest/issue/HEX-116), [HEX-117](https://linear.app/hexdigest/issue/HEX-117) |
| Far future: what arrives with Kevin the Sea Cucumber? | King Jellyfish roams above Bikini Bottom and randomly zaps outdoor residents. Plan a reusable flying-character system with air-to-ground targeting, a King Jellyfish model and zap animation, and individual zapped models that recover and resume their activities. | [HEX-93](https://linear.app/hexdigest/issue/HEX-93) · Kevin sources HEX-50, rigs HEX-73 |
| Far future: who else uses flight and targeting? | The Flying Dutchman and his ghost ship roam the sky and scare random residents. Plan scared models and recovery. Supplied references: `assets/moves-in/shared/frames/obj_portraits/{FlyingDutchmanStatue,GhostShip}.png` and the scared portraits under `assets/moves-in/characters/{spongebob,mr-krabs}/obb/portraits/`. | [HEX-94](https://linear.app/hexdigest/issue/HEX-94) |
| Far future: what do reactions drop? | One weighted roll per successful zap, scare or other eligible encounter. Gold coins, tomatoes, ketchup, salads and Krabby Patties drop at the resident’s feet. A Krabby Patty must be much rarer than a tomato. Use town balances and inventory in `src/core/day.c` and `src/core/production.h`, with `src/ui/pickups.c` for collection. | [HEX-95](https://linear.app/hexdigest/issue/HEX-95) |
| Later stage: seasonal events and special locations | Account for all 66 profiles in `assets/moves-in/catalog/cast.tsv`, including Halloween and holiday visitors, event-only stories and location-specific encounters. | [HEX-96](https://linear.app/hexdigest/issue/HEX-96) |
| Where do we verify a whole gameplay session? | `tests/` and desktop playtests | HEX-30, HEX-31 |
| Which hosted checks and policies remain? | Require the two platform checks and Verified downloads on protected `staging` and `main`. Verify the first hosted preview. Stable releases also require HEX-31 and HEX-310. | HEX-492–493, HEX-495–496 |

## Planned · art review from supplied sources

Paths are relative to `assets/moves-in/`. Keep editable production art and its
runtime exports separate from this source library.

| What | Current source | Linear |
|---|---|---|
| Sand | `shared/frames/terrainsheet/sand.png` | HEX-14 |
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
| Wish bubble, timer, bag and jelly | `shared/frames/SpongebobUI/{wish_cloud,TimerIcon,InventoryIcon_Big,IconJellyfishJelly}.png` | HEX-69, HEX-66 |
| First residents | `characters/{spongebob,mr-krabs,dave}/obb/portraits/` → `Portrait_SpongeBob.png`, `Portrait_MrKrabs.png`, `Portrait_Dave.png` respectively | HEX-11, HEX-35, HEX-54 |

## Handoff rules

- **Simulation:** C11, 30 ticks per second. Keep raylib out of `src/core/`.
  Suspend live ticks on pause or focus loss. Apply Story clock catch-up on
  return from focus loss. Ordinary browsing does not stop timers.
  Read timers and starter balances from the supplied tables.
- **View:** 1280×720 design units (640×360 logical canvas). At 100%, project
  square cell `(x,y)` to `origin + (32*(x-y), 16*(x+y))`. Zoom levels are
  62.5%, 80%, 100%, 125%, 150% and 200%. The 32×32 template is a reference;
  verify character scale against the part sheets and rig data.
- **Art:** reference links first, then Aseprite MCP. Inspect the silhouette,
  palette, shading and outline; check the pose at 1× and 4× against the scene.
  Record the user's feedback and selected version in the asset ticket.
- **Workflow:** move the active ticket to In Progress, post the example and mark
  In Review, then close after verification and feedback. Keep only one asset in
  production or review. Use the existing dependency links for handoff.
