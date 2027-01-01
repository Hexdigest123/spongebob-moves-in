#include "core/day_codec.h"
#include "core/save_file.h"

#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* Little-endian 32-bit fields, PRNG, fixed-width name, then FNV-1a.
 * BBD2 inserts opening coordinates and ownership before the BBD1 PRNG.
 * BBD3 adds Dave's rent and visits in resident order before the PRNG.
 * BBD4 appends two bits per root after the name. If any clearing is
 * pending, all slots follow: x, y, part, kind (one byte each), LE32 ticks.
 * BBD5 always includes all clearing slots, then Patrick and Squidward's
 * lots, wishes, rents and visits, extra plot origins, jobs 8..23 and
 * the number of growth orders fulfilled since the second move-in.
 * BBD6 appends the Net Store origin, fishing seed, two trips (members,
 * ticks, color, caught), stocks 8..10, job 24 and the jellied toast flag.
 * BBD7 includes every preceding section even before clearing or building
 * the homes/store. Then come new lots, residents, stocks 11..14, jobs
 * 25..28, trip destinations, fishing count, indoor work, quest bits,
 * and all 24 lights (kind, x, y, mode).
 * BBD8 appends 13 optional decor origins (x, y) after the lights,
 * followed by the pending ambient rewards and jelly bonus mask.
 * BBD9 appends opening and lot facing masks, in stable slot order.
 * BBDA appends road changes relative to the starter layout.
 * BBDB appends phase, ticks and completed count for Dave through Harry.
 * BBDC keeps that size and adds the three team phases in Sandy's slot.
 * BBDD appends remaining ticks for each activity in cooldown slot order.
 * BBDE appends the Lagoon sign, jobs 29..33 and both destination grids
 * in stable slot order (kind, x, y, ticks, cooldown), including empty sites.
 * BBDF appends extra quest bits, learned product DIDs (93, 31), batch
 * counts and stocks 15..16. It also permits plain Toast wishes and
 * production before the Net Store, using the existing food ID and slots.
 * BBDG appends Cinema and Chum Bucket origins, Plankton's wish and
 * Dave's movie flag, completions and cooldown. His job stays in BBDB.
 * BBDH appends the pending one-based Chum Bucket conversation line.
 * BBDI appends Plankton's job phase, timer, completion count and cooldown.
 * BBDJ (3691 bytes) appends 9 wish ages in resident order at byte 3495,
 * 32 construction countdowns in lot order at 3531 and 6 permanent upgrade
 * tiers in station order at 3659. Signed builder at 3683: 0 free, -(lot+1)
 * walking, lot+1 on site. FNV-1a follows at 3687. Earlier versions start
 * with fresh wishes, finished lots, no upgrades and a free builder.
 * BBDK (3715 bytes) appends 6 remaining boost durations in active ticks
 * in station order at byte 3687. FNV-1a follows at 3711.
 * BBDL (3807 bytes) appends Larry's meeting, reward and rent at 3711;
 * Gym x, y, facing and construction at 3723; wish, age and visit at 3739;
 * work and cooldown at 3759; beach job and both histories at 3775.
 * BBD9 retains the low 32 facing bits. FNV-1a follows at 3803.
 * BBDM (3939 bytes) appends school, house and museum (x, y, facing,
 * construction) at 3803; Mrs. Puff's rent, wish, age and visit at 3851;
 * work, cooldown and welcome reward at 3875; class kind, members, travel,
 * ticks, three counts and three cooldowns at 3895. FNV-1a follows at 3935.
 * BBDN (4039 bytes) appends Chuminator x, y, facing and construction at
 * 3935; stocks 17..19 at 3951; jobs 34..37 at 3963; two tiers at 3995
 * and two boosts at 4003; lab ticks, completions, cooldown, robot parts
 * and both chum flags at 4011. FNV-1a follows at 4035.
 * BBDO (4043 bytes) appends the light facing mask at 4035. FNV-1a follows at 4039.
 * BBDP (4051 bytes) appends Meadow and Lagoon facing masks at 4039 and 4043.
 * FNV-1a follows at 4047.
 * BBDQ (4071 bytes) appends rear masks: opening at 4047, lots (64 bits)
 * at 4051, Meadow at 4059 and Lagoon at 4063. FNV-1a follows at 4067.
 * BBDR (4203 bytes) appends shared workshop rent at 4067, x, y, low
 * facing bit and construction at 4071, then Red, Green and Blue at 4087
 * (wish, wait, served, age, visit, work phase, ticks, claims, cooldown).
 * The pending introduction is at 4195. FNV-1a follows at 4199.
 * BBDS (4263 bytes) appends market round, elapsed ticks and three sold
 * counts at 4199, then jobs 38..42 (food, ticks) at 4219 in oven, fruit,
 * juicer, chum grill and grill order. FNV-1a follows at 4259.
 * BBDT (4783 bytes) appends stocks 20..25 at 4259, 24 trees (kind, x, y,
 * ticks, yield) at 4283, unsigned tree seed at 4763, UTC ticks (LE64) at
 * 4767 and fast speed flag at 4775. FNV-1a follows at 4779.
 * BBDU (4887 bytes) appends Police Station x, y, low facing bit and
 * construction at 4779; Tall and Short at 4795 and 4835 (rent then the
 * nine BBDR resident fields); welcome and reward at 4875 and 4879.
 * FNV-1a follows at 4883.
 * BBDV (5087 bytes) appends KelpShake x, y, low facing bit and construction
 * at 4883; stocks 26..27 at 4899; jobs 43..44 at 4907; tier and boost at
 * 4923; harvest, made and served counts at 4931; Dave's fur, recovery and
 * reward flags at 4943; resident windows at 4955 and fur timers at 5019.
 * FNV-1a follows at 5083.
 * BBDW (5767 bytes) appends Ticki sign x, y and low facing bit at 5083;
 * trip phase, ticks, cooldown, met mask and done at 5095; 32 BBDE-style
 * sites at 5115; flip and rear masks at 5755 and 5759. FNV-1a follows at 5763.
 * BBDX (5791 bytes) appends leash kind and ticks at 5763, Gary and jellyfish
 * claim counts at 5771 and cooldowns at 5779. FNV-1a follows at 5787.
 * BBDY (5795 bytes) appends the Ticki visitor at 5787 only for Squidward.
 * W and X imply SpongeBob on any trip. FNV-1a follows at 5791 in Y.
 * BBDZ (5811 bytes) keeps the explicit Ticki visitor (zero at home) and
 * appends Lagoon phase, ticks, visitor and early departure time at 5791
 * only while a guest is away. FNV-1a follows at 5807.
 * BBE0 (5827 bytes) permits an idle Lagoon and appends one-based active
 * Fields targets at 5807 and 5811, then locked finale ticks + 1 at 5815
 * and 5819 (zero if unlocked). FNV-1a at 5823.
 * BBE1 (5839 bytes) permits untargeted trips and appends the last daily
 * claim's YYYYMMDD, step and level at 5823, 5827 and 5831. FNV-1a at 5835.
 * BBE2 (5867 bytes) permits an unclaimed daily card and adds outing kind,
 * arrivals, ticks, two claim counts and two cooldowns at 5835. FNV-1a at 5863.
 * BBE3 (5907 bytes) adds the finds seed, wood stock and two records (ticks,
 * tile, amount, XP) at 5863. FNV-1a at 5903. Outings may be idle.
 * BBE4 (6019 bytes) appends the Ice Cream Shop, stocks, freezer slots,
 * upgrades and Patrick's search at 5903. The finds clock may be unstarted.
 * BBE5 (6023 bytes) adds the stored decoration lot mask at 6015. Its
 * facing stays in the existing BBD9/BBDQ masks. The shop is optional.
 * BBE6 (6063 bytes) adds four stocks and two (resident, food, next
 * delivery number) lines at 6019. Banana orders no longer need a shop.
 * BBE7 (6399 bytes) adds the two gift shops and six pots at 6059,
 * followed by four stocks, twenty jobs, upgrades, boosts and two orders.
 * BBE8 (6455 bytes) appends Neptune's household, his contest record
 * and Judy's independent Museum activity at 6395.
 * BBE9 (6459 bytes) appends the 25 Town Passport claim bits at 6451.
 * BBEA (6519 bytes) appends Anchor House x, y, low facing bit and
 * construction at 6455 (rear in BBDQ), Pearl's rent at 6471, her nine
 * BBDR fields at 6475 and welcome line at 6511. FNV-1a follows at 6515.
 * BBEB keeps the BBEA layout and allows Weekly allowance in Pearl's
 * work fields at 6495. Mr. Krabs shares the walk and timer at 1257.
 * BBEC (6563 bytes) appends Gene's welcome flag at 6515, rent at 6519
 * and nine BBDR fields at 6523. His work uses live ticks. FNV-1a at 6559.
 * BBED (6619 bytes) appends Jail x, y, low facing bit and construction
 * at 6559 (rear in BBDQ), Man Ray's rent at 6575 and nine BBDR fields
 * at 6579. His work uses live ticks. FNV-1a follows at 6615.
 * BBEE (6791 bytes) starts with the first household after Harry. It
 * appends Frank, Martha and Tommy at 6615, 6671 and 6727: x, y, facing
 * (0-3, never in BBDQ), construction, rent and nine BBDR fields. Work
 * uses live ticks. An absent home has the origin (-1,-1), its first wish
 * and full rent. Bits 0-2 at 6783 mark homes that really stand at (-1,-1),
 * which only a City with signed land can have. FNV-1a follows at 6787.
 * BBEF (6915 bytes) starts with Bill's or Squilliam's home, or with a
 * conversation of theirs to remember. It appends Bill and Squilliam at
 * 6787 and 6843 like the BBEE homes, then one signed word each at 6899:
 * 0 unopened, 1-based open line, -1 once read or skipped. Bits 0-1 at
 * 6907 mark homes at (-1,-1). The BBEE homes can all be absent here.
 * FNV-1a follows at 6911.
 * This is the last image. Everyone from Kevin on is saved in the HOME part,
 * see day_parts.c, whatever the format of the image. Its older fields can
 * still name them: the builder their lot, the lagoon visitor and an order
 * their number. So the town is only checked once the parts are in, too.
 * Besides -1 sentinels, visits and the builder can be negative.
 * Embedded in BBC3, Story object origins are signed 32-bit cells. */
enum { LEGACY_FOODS = 8, LEGACY_JOBS = 24, BBD6_FOODS = 11, BBD6_JOBS = 25,
       BBD7_FOODS = 15, BBD7_JOBS = 29, BBD8_LOTS = 29,
       LEGACY_RESIDENTS = 8, BBDD_COOLDOWNS = 15, BBDE_JOBS = 34, BBDE_MAPS = 2,
       BBDF_FOODS = 17,
       BBDJ_RESIDENTS = 9, BBDJ_LOTS = 32, BBDJ_STATIONS = 6, BBDN_JOBS = 38,
       BBDN_FOODS = 20, BBDN_STATIONS = 8, BBDS_JOBS = 43, BBDT_FOODS = 26,
       BBDV_FOODS = 28, BBDV_JOBS = 45, BBE4_FOODS = 32, BBE4_JOBS = 52,
       BBE6_FOODS = 36, BBE7_LOTS = 8, BBDV_RESIDENTS = 16,
       IMAGE_RESIDENTS = SQUILLIAM+1, IMAGE_FOODS = 40 }; // Later ones use HOME, DISH and CHUM.
_Static_assert(TOAST == 8 && JELLIED_TOAST == 9 && JELLY_PATTY == 10 &&
               APPLE == 11 && FOOD_ORANGE == 12 && APPLE_JUICE == 13 && ORANGE_JUICE == 14 &&
               CROUTONS == 15 && SEA_SIR_SALAD == 16 && CHUM_CHUNKS == 17 &&
               CHUM_PATTY == 18 && CHUM_BURGER == 19 && LEMON == 20 && FOOD_LIME == 21 &&
               LEMONADE == 22 && LIMEADE == 23 && ORANGE_NUT == 24 && CITRUS_SLURVEY == 25 &&
               FOOD_KELP == 26 && KELP_SHAKE == 27 && SEA_SALT == 28 && BANANA == 29 &&
               BANANA_ICE == 30 && SALTY_BANANA == 31 && POTATO == 32 && KELP_FRIES == 33 &&
               SPONGE_CAKE == 34 && BANANA_BREAD == 35 && SEA_FLOWER == 36 && CUP_CORAL == 37 &&
               BOUQUET == 38 && CAPSIZE == 39 && IMAGE_FOODS == CAPSIZE+1 &&
               STORY_TREES == 24 && TREE_TYPES == 4 &&
               START_JOBS == 8 && STORY_JOBS == 72 && FREEZER_COUNT == 7 && SHAKE_COUNT == 2 && HOME_COUNT == 6 &&
               LEVEL_JOB_COUNT == 5 && MARKET_OFFERS == 3 &&
               PLOT_COUNT == 12 && GRILL_COUNT == 6 && OVEN_COUNT == 6 &&
               FRUIT_COUNT == 2 && JUICER_COUNT == 2 &&
               MILL_COUNT == 2 && CHUM_GRILL_COUNT == 2 &&
               FARM == 0 && GRILL == 1 && OVEN == 2 && HOME_KITCHEN == 3 &&
               FRUIT == 4 && JUICER == 5 && CHUM_MILL == 6 && CHUM_GRILL == 7 &&
               SHAKE_BAR == 8 && FREEZER == 9 && POTS == 10 && FLORIST == 11 && PERFUMERY == 12 &&
               STATION_COUNT == 13 && POT_COUNT == 6 && GIFT_SLOTS == 7 &&
               STORY_EXTRA_PLOTS == 9 &&
               PATRICK_LOT == 3 && SQUIDWARD_LOT == 4 && NET_LOT == 5 &&
               FIELDS_LOT == 6 && HAMMOCK_LOT == 15 && WISHING_LOT == 16 &&
               JUKEBOX_LOT == 28 && LAGOON_LOT == 29 &&
               CINEMA_LOT == 30 && CHUM_LOT == 31 && GYM_LOT == 32 &&
               SCHOOL_LOT == 33 && PUFF_LOT == 34 && MUSEUM_LOT == 35 &&
               CHUMINATOR_LOT == 36 && WORKSHOP_LOT == 37 && POLICE_LOT == 38 &&
               KELPSHAKE_LOT == 39 && TICKI_LOT == 40 && ICE_CREAM_LOT == 41 &&
               FLOWER_LOT == 42 && PERFUME_LOT == 43 && FIRST_POT == 44 && LAST_POT == 49 &&
               ANCHOR_LOT == 50 && JAIL_LOT == 51 &&
               FRANK_LOT == 52 && MARTHA_LOT == 53 && TOMMY_LOT == 54 &&
               BILL_LOT == 55 && SQUILLIAM_LOT == 56 && KEVIN_LOT == 57 && REG_LOT == 58 &&
               JOHN_LOT == 59 && SUSIE_LOT == 60 && TYLER_LOT == 61 &&
               SOPHIE_LOT == 62 && LENNY_LOT == 63 && BOB_LOT == 64 &&
               MEADOW == 0 && LAGOON == 1 && TICKI == 2 && DESTINATION_COUNT == 3 && DEST_LIMIT == 32 &&
               SITE_NONE == 0 && SITE_BUBBLES == 13 && SITE_COUNT == 19 &&
               TIKI_HOME == 0 && TIKI_RETURN == 5 && TIKI_COUNT == 14 &&
               LAGOON_HOME == 0 && LAGOON_ARRIVING == 1 && LAGOON_STROLL == 2 &&
               LAGOON_RETURN == 3 &&
               LEASH_NONE == 0 && LEASH_GARY == 1 && LEASH_JELLY == 2 && LEASH_COUNT == 3 &&
               OUTING_NONE == 0 && MOVIE_NIGHT == 1 && MARS_TRIP == 2 && OUTING_COUNT == 3 &&
               TRIP_COUNT == 2 && KRABS == 0 && SPONGEBOB == 1 && JELLY_COUNT == 4 &&
               PATRICK == 3 && SQUIDWARD == 4 && SANDY == 5 && JUDY == 6 && HARRY == 7 &&
               DAVE == 2 && PLANKTON == 8 && LARRY == 9 && PUFF == 10 &&
               BOT_RED == 11 && BOT_GREEN == 12 && BOT_BLUE == 13 &&
               OFFICER_TALL == 14 && OFFICER_SHORT == 15 && NEPTUNE == 16 && PEARL == 17 &&
               GENE == 18 && MAN_RAY == 19 &&
               FRANK == 20 && MARTHA == 21 && TOMMY == 22 &&
               BILL == 23 && SQUILLIAM == 24 && KEVIN == 25 && REG == 26 && NEWCOMERS == 2 &&
               JOHN == 27 && SUSIE == 28 && TYLER == 29 && SOPHIE == 30 && LENNY == 31 && BOB == 32 &&
               BEACH_NONE == 0 && LIFEGUARD == 1 && CONTEST == 2 &&
               CLASS_NONE == 0 && DRIVING == 1 && COMPLAINT == 2 && FIELD_TRIP == 3 && CLASS_COUNT == 4 &&
               COOLDOWN_FISH_SPONGEBOB == COOLDOWN_SPAR+1 &&
               COOLDOWN_FISH_PATRICK == COOLDOWN_SPAR+2 && COOLDOWN_FISH_PAIR == COOLDOWN_SPAR+3 &&
               COOLDOWN_FIELDS_SPONGEBOB == COOLDOWN_SPAR+4 && COOLDOWN_FIELDS_PATRICK == COOLDOWN_SPAR+5 &&
               COOLDOWN_FIELDS_PAIR == COOLDOWN_SPAR+6 && COOLDOWN_COUNT == COOLDOWN_SPAR+7 &&
               DAY_OPENING == 6 && NAME_SIZE == 25 && TOWN_SIZE == 36 &&
               LIGHT_LIMIT == 24 && CLEAR_JOB_COUNT == 16 && KIND_COUNT <= 256,
               "Update the day save version and field counts");
_Static_assert((int)SEAM_LOTS == JAIL_LOT+1 && (int)SEAM_LOTS == FRANK_LOT && (int)SEAM_POTS <= CITY_POTS,
               "Preserve the stored lot mask");
_Static_assert(UINT_MAX == UINT32_MAX, "Expected a 32-bit PRNG");
enum { BBD1_FIELDS = 2 + LEGACY_FOODS + 2 * START_JOBS + 2 * 3 + 3 * 3 + 3,
       BBD2_FIELDS = BBD1_FIELDS + 2 * DAY_OPENING + 1,
       BBD3_FIELDS = BBD2_FIELDS + 1 + 3,
       EXTRA_FIELDS = 2 * 7 + 2 * STORY_EXTRA_PLOTS + 2 * (LEGACY_JOBS - START_JOBS) + 1,
       STORE_FIELDS = 3 + 4 * TRIP_COUNT + (BBD6_FOODS - LEGACY_FOODS) + 2 + 1,
       BBD7_FIELDS = 2 * (WISHING_LOT - FIELDS_LOT) + 5 * (LEGACY_RESIDENTS - SANDY) +
                     (BBD7_FOODS - BBD6_FOODS) + 2 * (BBD7_JOBS - BBD6_JOBS) +
                     TRIP_COUNT + 1 + 3 * 2 + 1 + 4 * LIGHT_LIMIT,
       BBD8_FIELDS = 2 * (BBD8_LOTS - WISHING_LOT) + 1,
       BBDB_FIELDS = 3 * (LEGACY_RESIDENTS - DAVE),
       SITE_FIELDS = 5 * DEST_LIMIT,
       BBDE_FIELDS = 2 + 2 * (BBDE_JOBS - BBD7_JOBS) + BBDE_MAPS * SITE_FIELDS,
       BBDF_FIELDS = 1 + 2 + 2 + (BBDF_FOODS - BBD7_FOODS),
       BBDG_FIELDS = 2 * 2 + 3 + 3,
       BBDJ_FIELDS = BBDJ_RESIDENTS + BBDJ_LOTS + BBDJ_STATIONS + 1,
       BBDL_FIELDS = 3 + 4 + 5 + 4 + 7,
       BBDM_LOTS = MUSEUM_LOT - SCHOOL_LOT + 1,
       BBDM_FIELDS = 4 * BBDM_LOTS + 6 + 5 + 4 + 2 * (CLASS_COUNT - 1),
       BBDN_FIELDS = 4 + (BBDN_FOODS - BBDF_FOODS) + 2 * (BBDN_JOBS - BBDE_JOBS) +
                      2 * (BBDN_STATIONS - BBDJ_STATIONS) + 6,
       BBDR_FIELDS = 6 + RESIDENT_FIELDS * (BOT_BLUE - BOT_RED + 1),
       BBDS_FIELDS = 2 + MARKET_OFFERS + 2 * (BBDS_JOBS - BBDN_JOBS),
       BBDT_FIELDS = BBDT_FOODS - BBDN_FOODS + 5 * STORY_TREES,
       BBDU_FIELDS = 6 + (1 + RESIDENT_FIELDS) * (OFFICER_SHORT - OFFICER_TALL + 1),
       BBDV_FIELDS = 4 + (BBDV_FOODS - BBDT_FOODS) + 2 * (BBDV_JOBS - BBDS_JOBS) +
                     2 + 6 + 2 * BBDV_RESIDENTS,
       BBDW_FIELDS = 3 + 5 + SITE_FIELDS,
       BBDX_FIELDS = 2 + 2 * (LEASH_COUNT - 1),
       NAME_OFFSET = 4 + 4 * (BBD3_FIELDS + 1),
       CLEAR_OFFSET = NAME_OFFSET + NAME_SIZE,
       JOBS_OFFSET = CLEAR_OFFSET + DAY_CLEAR_BYTES, CLEAR_JOB_SIZE = 8,
       EXTRA_OFFSET = JOBS_OFFSET + CLEAR_JOB_COUNT * CLEAR_JOB_SIZE,
       STORE_OFFSET = EXTRA_OFFSET + 4 * EXTRA_FIELDS,
       BBD7_OFFSET = STORE_OFFSET + 4 * STORE_FIELDS,
       BBD8_OFFSET = BBD7_OFFSET + 4 * BBD7_FIELDS,
       BBD9_OFFSET = BBD8_OFFSET + 4 * BBD8_FIELDS,
       BBDA_OFFSET = BBD9_OFFSET + 8,
       BBDB_OFFSET = BBDA_OFFSET + ROAD_BYTES,
       BBDD_OFFSET = BBDB_OFFSET + 4 * BBDB_FIELDS,
       BBDE_OFFSET = BBDD_OFFSET + 4 * BBDD_COOLDOWNS,
       BBDF_OFFSET = BBDE_OFFSET + 4 * BBDE_FIELDS,
       BBDG_OFFSET = BBDF_OFFSET + 4 * BBDF_FIELDS,
       BBDH_OFFSET = BBDG_OFFSET + 4 * BBDG_FIELDS,
       BBDI_OFFSET = BBDH_OFFSET + 4,
       BBDJ_OFFSET = BBDI_OFFSET + 4 * 4,
       BBDK_OFFSET = BBDJ_OFFSET + 4 * BBDJ_FIELDS,
       BBDL_OFFSET = BBDK_OFFSET + 4 * BBDJ_STATIONS,
       BBDM_OFFSET = BBDL_OFFSET + 4 * BBDL_FIELDS,
       BBDN_OFFSET = BBDM_OFFSET + 4 * BBDM_FIELDS,
       BBDO_OFFSET = BBDN_OFFSET + 4 * BBDN_FIELDS,
       BBDP_OFFSET = BBDO_OFFSET + 4,
       BBDQ_OFFSET = BBDP_OFFSET + 4 * BBDE_MAPS,
       BBDR_OFFSET = BBDQ_OFFSET + 12 + 4 * BBDE_MAPS,
       BBDS_OFFSET = BBDR_OFFSET + 4 * BBDR_FIELDS,
       BBDT_OFFSET = BBDS_OFFSET + 4 * BBDS_FIELDS,
       TREE_SEED_OFFSET = BBDT_OFFSET + 4 * BBDT_FIELDS,
       SAVED_AT_OFFSET = TREE_SEED_OFFSET + 4,
       SAVED_FAST_OFFSET = SAVED_AT_OFFSET + 8,
       BBDU_OFFSET = SAVED_FAST_OFFSET + 4,
       BBDV_OFFSET = BBDU_OFFSET + 4 * BBDU_FIELDS,
       BBDW_OFFSET = BBDV_OFFSET + 4 * BBDV_FIELDS,
       TICKI_MASKS = BBDW_OFFSET + 4 * BBDW_FIELDS,
       BBDX_OFFSET = TICKI_MASKS + 8,
       BBDY_OFFSET = BBDX_OFFSET + 4 * BBDX_FIELDS,
       BBDZ_OFFSET = BBDY_OFFSET + 4,
       BBE0_OFFSET = BBDZ_OFFSET + 4 * 4,
       FINISH_OFFSET = BBE0_OFFSET + 4 * TRIP_COUNT,
       BBE1_OFFSET = FINISH_OFFSET + 4 * TRIP_COUNT,
       BBE2_OFFSET = BBE1_OFFSET + 3 * 4,
       BBE2_FIELDS = 3 + 2 * (OUTING_COUNT - 1),
       BBE3_OFFSET = BBE2_OFFSET + BBE2_FIELDS * 4,
       BBE3_FIELDS = 2 + 4 * FIND_COUNT,
       BBE4_OFFSET = BBE3_OFFSET + BBE3_FIELDS * 4,
       BBE4_FIELDS = 4 + (BBE4_FOODS - BBDV_FOODS) + 2 * (BBE4_JOBS - BBDV_JOBS) + 3 + 3,
       BBE5_OFFSET = BBE4_OFFSET + BBE4_FIELDS * 4,
       BBE6_OFFSET = BBE5_OFFSET + 4, BBE6_FIELDS = 4 + 2 * 3,
       BBE7_OFFSET = BBE6_OFFSET + BBE6_FIELDS * 4,
       BBE7_FIELDS = 3 * BBE7_LOTS + 2 + 4 + 2 * (STORY_JOBS - BBE4_JOBS) + 6 + 8,
       BBE8_OFFSET = BBE7_OFFSET + BBE7_FIELDS * 4,
       BBE8_FIELDS = RESIDENT_FIELDS + 5,
       BBE9_OFFSET = BBE8_OFFSET + BBE8_FIELDS * 4,
       BBEA_OFFSET = BBE9_OFFSET + 4,
       BBEA_FIELDS = 4 + 1 + RESIDENT_FIELDS + 1,
       BBEC_OFFSET = BBEA_OFFSET + BBEA_FIELDS * 4,
       BBEC_FIELDS = 2 + RESIDENT_FIELDS,
       BBED_OFFSET = BBEC_OFFSET + BBEC_FIELDS * 4,
       BBED_FIELDS = 4 + 1 + RESIDENT_FIELDS,
       BBEE_OFFSET = BBED_OFFSET + BBED_FIELDS * 4,
       BBEE_HOMES = TOMMY_LOT - FRANK_LOT + 1,
       HOME_FIELDS = 4 + 1 + RESIDENT_FIELDS,
       BBEE_FIELDS = BBEE_HOMES * HOME_FIELDS,
       BBEE_SEAMS = BBEE_OFFSET + BBEE_FIELDS * 4,
       BBEF_OFFSET = BBEE_SEAMS + 4,
       BBEF_HOMES = SQUILLIAM_LOT - BILL_LOT + 1,
       BBEF_FIELDS = BBEF_HOMES * (HOME_FIELDS + 1),
       BBEF_SEAMS = BBEF_OFFSET + BBEF_FIELDS * 4,
       SAVE_SIZE = BBEF_SEAMS + 4 + 4 };
_Static_assert(STORE_OFFSET + 4 == 993, "Preserve the BBD5 layout");
_Static_assert(BBD7_OFFSET + 4 == 1061, "Preserve the BBD6 layout");
_Static_assert(BBD8_OFFSET + 4 == 1673, "Preserve the BBD7 layout");
_Static_assert(BBD9_OFFSET + 4 == 1781, "Preserve the BBD8 layout");
_Static_assert(BBDA_OFFSET + 4 == 1789, "Preserve the BBD9 layout");
_Static_assert(BBDB_OFFSET + 4 == 1951, "Preserve the BBDA layout");
_Static_assert(BBDD_OFFSET + 4 == 2023, "Preserve the BBDB and BBDC layouts");
_Static_assert(BBDE_OFFSET + 4 == 2083, "Preserve the BBDD layout");
_Static_assert(BBDF_OFFSET + 4 == 3411, "Preserve the BBDE layout");
_Static_assert(BBDG_OFFSET + 4 == 3439, "Preserve the BBDF layout");
_Static_assert(BBDH_OFFSET + 4 == 3479, "Preserve the BBDG layout");
_Static_assert(BBDI_OFFSET + 4 == 3483, "Preserve the BBDH layout");
_Static_assert(BBDJ_OFFSET + 4 == 3499, "Preserve the BBDI layout");
_Static_assert(BBDK_OFFSET + 4 == 3691, "Preserve the BBDJ layout");
_Static_assert(BBDL_OFFSET + 4 == 3715, "Preserve the BBDK layout");
_Static_assert(BBDM_OFFSET + 4 == 3807, "Preserve the BBDL layout");
_Static_assert(BBDN_OFFSET + 4 == 3939, "Preserve the BBDM layout");
_Static_assert(BBDO_OFFSET + 4 == 4039, "Preserve the BBDN layout");
_Static_assert(BBDP_OFFSET + 4 == 4043, "Preserve the BBDO layout");
_Static_assert(BBDQ_OFFSET + 4 == 4051, "Preserve the BBDP layout");
_Static_assert(BBDR_OFFSET + 4 == 4071, "Preserve the BBDQ layout");
_Static_assert(BBDS_OFFSET + 4 == 4203, "Preserve the BBDR layout");
_Static_assert(BBDT_OFFSET + 4 == 4263, "Preserve the BBDS layout");
_Static_assert(BBDU_OFFSET + 4 == 4783, "Preserve the BBDT layout");
_Static_assert(BBDV_OFFSET + 4 == 4887, "Preserve the BBDU layout");
_Static_assert(BBDW_OFFSET + 4 == 5087, "Preserve the BBDV layout");
_Static_assert(BBDX_OFFSET + 4 == 5767, "Preserve the BBDW layout");
_Static_assert(BBDY_OFFSET + 4 == 5791, "Preserve the BBDX layout");
_Static_assert(BBDZ_OFFSET + 4 == 5795, "Preserve the BBDY layout");
_Static_assert(BBE0_OFFSET + 4 == 5811, "Preserve the BBDZ layout");
_Static_assert(BBE1_OFFSET + 4 == 5827 && FIELD_SWIMMERS == 10, "Preserve the BBE0 layout");
_Static_assert(BBE2_OFFSET + 4 == 5839, "Preserve the BBE1 layout");
_Static_assert(BBE3_OFFSET + 4 == 5867, "Preserve the BBE2 layout");
_Static_assert(BBE4_OFFSET + 4 == 5907 && FIND_CHEST == 0 && FIND_WOOD == 1, "Preserve the BBE3 layout");
_Static_assert(BBE5_OFFSET + 4 == 6019, "Preserve the BBE4 layout");
_Static_assert(BBE6_OFFSET + 4 == 6023 && POSTER_LOT == 12 && JUKEBOX_LOT == 28, "Preserve the BBE5 layout");
_Static_assert(BBE7_OFFSET + 4 == 6063, "Preserve the BBE6 layout");
_Static_assert(BBE8_OFFSET + 4 == 6399, "Preserve the BBE7 layout");
_Static_assert(BBE9_OFFSET + 4 == 6455, "Preserve the BBE8 layout");
_Static_assert(BBEA_OFFSET + 4 == 6459, "Preserve the BBE9 layout");
_Static_assert(BBEC_OFFSET + 4 == 6519, "Preserve the BBEA and BBEB layouts");
_Static_assert(BBED_OFFSET + 4 == 6563, "Preserve the BBEC layout");
_Static_assert(BBEE_OFFSET + 4 == 6619, "Preserve the BBED layout");
_Static_assert(BBEE_HOMES == 3 && BBEE_SEAMS == 6783, "Preserve the BBEE layout");
_Static_assert(BBEF_OFFSET + 4 == 6791, "Preserve the BBEE layout");
_Static_assert(BBEF_HOMES == 2 && BBEF_SEAMS == 6907, "Preserve the BBEF layout");
_Static_assert(SAVE_SIZE == 6915 && (int)SAVE_SIZE == DAY_IMAGE_BYTES, "Preserve the BBEF layout");
_Static_assert((int)TRIP_LIMIT >= LOT_COUNT, "read_fields must accept every walking builder");

static void fields(FirstDay *d, int **out)
{
    Kitchen *k = &d->kitchen;
    *out++ = &k->coins;
    *out++ = &k->xp;
    for (int i = 0; i < LEGACY_FOODS; i++)
        *out++ = &k->stock[i];
    for (int i = 0; i < START_JOBS; i++) {
        *out++ = &k->jobs[i].food;
        *out++ = &k->jobs[i].ticks;
    }
    for (int i = 0; i < PATRICK_LOT; i++) {
        *out++ = &d->lots[i].x;
        *out++ = &d->lots[i].y;
    }
    for (int i = 0; i < PATRICK; i++) {
        *out++ = &d->wishes[i].food;
        *out++ = &d->wishes[i].wait;
        *out++ = &d->wishes[i].served;
    }
    *out++ = &d->rent;
    *out++ = &d->jelly;
    *out++ = &d->harvests;
    for (int i = 0; i < DAY_OPENING; i++) {
        *out++ = &d->opening[i].x;
        *out++ = &d->opening[i].y;
    }
    *out++ = &d->sectors;
    *out++ = &d->dave_rent;
    for (int i = 0; i < PATRICK; i++)
        *out++ = &d->visits[i];
}

static void extra_fields(FirstDay *d, int **out)
{
    for (int i = PATRICK_LOT; i <= SQUIDWARD_LOT; i++) {
        *out++ = &d->lots[i].x;
        *out++ = &d->lots[i].y;
    }
    for (int i = PATRICK; i <= SQUIDWARD; i++) {
        *out++ = &d->wishes[i].food;
        *out++ = &d->wishes[i].wait;
        *out++ = &d->wishes[i].served;
    }
    *out++ = &d->patrick_rent;
    *out++ = &d->squidward_rent;
    *out++ = &d->visits[PATRICK];
    *out++ = &d->visits[SQUIDWARD];
    for (int i = 0; i < STORY_EXTRA_PLOTS; i++) {
        *out++ = &d->extra_plots[i].x;
        *out++ = &d->extra_plots[i].y;
    }
    for (int i = START_JOBS; i < LEGACY_JOBS; i++) {
        *out++ = &d->kitchen.jobs[i].food;
        *out++ = &d->kitchen.jobs[i].ticks;
    }
    *out++ = &d->growth_orders;
}

static void store_fields(FirstDay *d, int **out)
{
    *out++ = &d->lots[NET_LOT].x;
    *out++ = &d->lots[NET_LOT].y;
    *out++ = &d->fishing_seed;
    for (int i = 0; i < TRIP_COUNT; i++) {
        *out++ = &d->trips[i].members;
        *out++ = &d->trips[i].ticks;
        *out++ = &d->trips[i].color;
        *out++ = &d->trips[i].caught;
    }
    for (int i = LEGACY_FOODS; i < BBD6_FOODS; ++i)
        *out++ = &d->kitchen.stock[i];
    *out++ = &d->kitchen.jobs[LEGACY_JOBS].food;
    *out++ = &d->kitchen.jobs[LEGACY_JOBS].ticks;
    *out++ = &d->jelly_toast_made;
}

static void bbd7_fields(FirstDay *d, int **out)
{
    for (int i = FIELDS_LOT; i < WISHING_LOT; ++i) {
        *out++ = &d->lots[i].x;
        *out++ = &d->lots[i].y;
    }
    for (int i = SANDY; i < LEGACY_RESIDENTS; ++i) {
        *out++ = &d->wishes[i].food;
        *out++ = &d->wishes[i].wait;
        *out++ = &d->wishes[i].served;
        *out++ = &d->new_rent[i - SANDY];
        *out++ = &d->visits[i];
    }
    for (int i = BBD6_FOODS; i < BBD7_FOODS; ++i)
        *out++ = &d->kitchen.stock[i];
    for (int i = BBD6_JOBS; i < BBD7_JOBS; ++i) {
        *out++ = &d->kitchen.jobs[i].food;
        *out++ = &d->kitchen.jobs[i].ticks;
    }
    for (int i = 0; i < TRIP_COUNT; ++i)
        *out++ = &d->trips[i].fields;
    *out++ = &d->fishing_done;
    for (int i = 0; i < 2; ++i) {
        *out++ = &d->work[i].phase;
        *out++ = &d->work[i].ticks;
        *out++ = &d->work_done[i];
    }
    *out++ = &d->quests;
    for (int i = 0; i < LIGHT_LIMIT; ++i) {
        *out++ = &d->lights[i].kind;
        *out++ = &d->lights[i].x;
        *out++ = &d->lights[i].y;
        *out++ = &d->light_modes[i];
    }
}

static void bbd8_fields(FirstDay *d, int **out)
{
    for (int i = WISHING_LOT; i < BBD8_LOTS; ++i) {
        *out++ = &d->lots[i].x;
        *out++ = &d->lots[i].y;
    }
    *out++ = &d->moments;
}

static bool needs_bbd8(const FirstDay *d)
{
    if (d->moments) return true;
    for (int i = WISHING_LOT; i < BBD8_LOTS; ++i)
        if (day_built(d, i)) return true;
    return false;
}

// Earlier job and wish slots can also reference newly added foods.
static bool fits_menu(const FirstDay *d, int foods)
{
    bool store = day_built(d, NET_LOT);
    if (!store && d->kitchen.stock[TOAST]) return false;
    for (int i = 0; i < JOB_COUNT; ++i) {
        int food = d->kitchen.jobs[i].food;
        if (food >= foods || (!store && food == TOAST)) return false;
    }
    for (int i = 0; i < LEGACY_RESIDENTS; ++i)
        if (d->wishes[i].food >= foods || d->wishes[i].food == TOAST) return false;
    return true;
}

// Lots with a bit in the stored 64-bit masks.
static uint64_t stored_lots(LotMask lots)
{
    return (uint64_t)lots & ((UINT64_C(1) << SEAM_LOTS) - 1);
}

static bool needs_bbd7(const FirstDay *d, int **values)
{
    if (!fits_menu(d, day_built(d, NET_LOT) ? BBD6_FOODS : LEGACY_FOODS)) return true;
    // A placed decoration at (-1,-1) has the same origins as an empty slot.
    if (stored_lots(d->seam_lots) >> FIELDS_LOT) return true;
    // Compare with exactly what loading an older save would supply.
    FirstDay initial;
    day_init(&initial);
    int *defaults[BBD7_FIELDS];
    bbd7_fields(&initial, defaults);
    for (int i = 0; i < BBD7_FIELDS; ++i)
        if (*values[i] != *defaults[i]) return true;
    return false;
}

static bool needs_bbda(const FirstDay *d)
{
    for (int i = 0; i < ROAD_BYTES; ++i)
        if (d->paving[i]) return true;
    return false;
}

static void bbdb_fields(FirstDay *d, int **out)
{
    for (int i = DAVE; i < LEGACY_RESIDENTS; ++i) {
        *out++ = &d->work[i].phase;
        *out++ = &d->work[i].ticks;
        *out++ = &d->work_done[i];
    }
}

static bool needs_bbdb(const FirstDay *d)
{
    for (int i = DAVE; i < LEGACY_RESIDENTS; ++i)
        if (d->work[i].phase != WORK_IDLE || d->work_done[i]) return true;
    return false;
}

// Disk slot 8 is sparring. Later residents store cooldowns in their own extensions.
static int bbdd_slot(int i)
{
    return i < LEGACY_RESIDENTS ? i : COOLDOWN_SPAR + (i - LEGACY_RESIDENTS);
}

static void site_fields(Site *sites, int **out)
{
    for (int i = 0; i < DEST_LIMIT; ++i) {
        *out++ = &sites[i].kind;
        *out++ = &sites[i].x;
        *out++ = &sites[i].y;
        *out++ = &sites[i].ticks;
        *out++ = &sites[i].cooldown;
    }
}

static void bbde_fields(FirstDay *d, int **out)
{
    *out++ = &d->lots[LAGOON_LOT].x;
    *out++ = &d->lots[LAGOON_LOT].y;
    for (int i = BBD7_JOBS; i < BBDE_JOBS; ++i) {
        *out++ = &d->kitchen.jobs[i].food;
        *out++ = &d->kitchen.jobs[i].ticks;
    }
    for (int map = 0; map < BBDE_MAPS; ++map)
        site_fields(d->sites[map], out + map * SITE_FIELDS);
}

static bool needs_bbde(const FirstDay *d)
{
    if (day_built(d, LAGOON_LOT)) return true;
    for (int i = BBD7_JOBS; i < BBDE_JOBS; ++i)
        if (d->kitchen.jobs[i].food != -1) return true;
    for (int map = 0; map < BBDE_MAPS; ++map)
        for (int i = 0; i < DEST_LIMIT; ++i)
            if (d->sites[map][i].kind != SITE_NONE) return true;
    return false;
}

static void bbdf_fields(FirstDay *d, int **out)
{
    *out++ = &d->extra_quests;
    *out++ = &d->learned[0];
    *out++ = &d->learned[1];
    *out++ = &d->croutons_made;
    *out++ = &d->salads_made;
    for (int i = BBD7_FOODS; i < BBDF_FOODS; ++i)
        *out++ = &d->kitchen.stock[i];
}

static bool needs_bbdf(const FirstDay *d)
{
    return d->extra_quests || d->learned[0] || d->learned[1] ||
           d->croutons_made || d->salads_made ||
           d->kitchen.stock[CROUTONS] || d->kitchen.stock[SEA_SIR_SALAD] ||
           !fits_menu(d, BBD7_FOODS);
}

static void bbdg_fields(FirstDay *d, int **out)
{
    for (int i = CINEMA_LOT; i <= CHUM_LOT; ++i) {
        *out++ = &d->lots[i].x;
        *out++ = &d->lots[i].y;
    }
    *out++ = &d->wishes[PLANKTON].food;
    *out++ = &d->wishes[PLANKTON].wait;
    *out++ = &d->wishes[PLANKTON].served;
    *out++ = &d->movie;
    *out++ = &d->movie_done;
    *out++ = &d->movie_cooldown;
}

static bool needs_bbdg(const FirstDay *d)
{
    return day_built(d, CINEMA_LOT) || day_built(d, CHUM_LOT);
}

static void bbdj_fields(FirstDay *d, int **out)
{
    for (int i = 0; i < BBDJ_RESIDENTS; ++i)
        *out++ = &d->wish_age[i];
    for (int i = 0; i < BBDJ_LOTS; ++i)
        *out++ = &d->construction[i];
    for (int i = 0; i < BBDJ_STATIONS; ++i)
        *out++ = &d->upgrades[i];
    *out++ = &d->builder;
}

static bool needs_bbdj(const FirstDay *d)
{
    if (d->builder) return true;
    for (int i = 0; i < BBDJ_RESIDENTS; ++i)
        if (d->wish_age[i]) return true;
    for (int i = 0; i < BBDJ_LOTS; ++i)
        if (d->construction[i]) return true;
    for (int i = 0; i < BBDJ_STATIONS; ++i)
        if (d->upgrades[i]) return true;

    // At the exact refresh tick all clocks can be zero. Older readers
    // required the initial meal until first delivery except for the first two.
    FirstDay initial;
    day_init(&initial);
    for (int i = DAVE; i < BBDJ_RESIDENTS; ++i)
        if (!d->wishes[i].served && d->wishes[i].food != initial.wishes[i].food)
            return true;
    return false;
}

static bool needs_bbdk(const FirstDay *d)
{
    for (int i = 0; i < BBDJ_STATIONS; ++i)
        if (d->boost[i]) return true;
    return false;
}

static void bbdl_fields(FirstDay *d, int *gym_flip, int **out)
{
    *out++ = &d->larry_met;
    *out++ = &d->larry_reward;
    *out++ = &d->larry_rent;
    *out++ = &d->lots[GYM_LOT].x;
    *out++ = &d->lots[GYM_LOT].y;
    *out++ = gym_flip;
    *out++ = &d->construction[GYM_LOT];
    *out++ = &d->wishes[LARRY].food;
    *out++ = &d->wishes[LARRY].wait;
    *out++ = &d->wishes[LARRY].served;
    *out++ = &d->wish_age[LARRY];
    *out++ = &d->visits[LARRY];
    *out++ = &d->work[LARRY].phase;
    *out++ = &d->work[LARRY].ticks;
    *out++ = &d->work_done[LARRY];
    *out++ = &d->cooldown[LARRY];
    *out++ = &d->beach.kind;
    *out++ = &d->beach.travel;
    *out++ = &d->beach.ticks;
    for (int i = 0; i < 2; ++i)
        *out++ = &d->beach.done[i];
    for (int i = 0; i < 2; ++i)
        *out++ = &d->beach.cooldown[i];
}

static void bbdm_fields(FirstDay *d, int *flips, int *members, int **out)
{
    for (int lot = SCHOOL_LOT; lot <= MUSEUM_LOT; ++lot) {
        *out++ = &d->lots[lot].x;
        *out++ = &d->lots[lot].y;
        *out++ = &flips[lot - SCHOOL_LOT];
        *out++ = &d->construction[lot];
    }
    *out++ = &d->puff_rent;
    *out++ = &d->wishes[PUFF].food;
    *out++ = &d->wishes[PUFF].wait;
    *out++ = &d->wishes[PUFF].served;
    *out++ = &d->wish_age[PUFF];
    *out++ = &d->visits[PUFF];
    *out++ = &d->work[PUFF].phase;
    *out++ = &d->work[PUFF].ticks;
    *out++ = &d->work_done[PUFF];
    *out++ = &d->cooldown[PUFF];
    *out++ = &d->puff_reward;
    *out++ = &d->school.kind;
    *out++ = members;
    *out++ = &d->school.travel;
    *out++ = &d->school.ticks;
    for (int i = 0; i < CLASS_COUNT - 1; ++i)
        *out++ = &d->school.done[i];
    for (int i = 0; i < CLASS_COUNT - 1; ++i)
        *out++ = &d->school.cooldown[i];
}

static void bbdn_fields(FirstDay *d, int *mill_flip, int **out)
{
    *out++ = &d->lots[CHUMINATOR_LOT].x;
    *out++ = &d->lots[CHUMINATOR_LOT].y;
    *out++ = mill_flip;
    *out++ = &d->construction[CHUMINATOR_LOT];
    for (int i = BBDF_FOODS; i < BBDN_FOODS; ++i)
        *out++ = &d->kitchen.stock[i];
    for (int i = BBDE_JOBS; i < BBDN_JOBS; ++i) {
        *out++ = &d->kitchen.jobs[i].food;
        *out++ = &d->kitchen.jobs[i].ticks;
    }
    for (int i = BBDJ_STATIONS; i < BBDN_STATIONS; ++i)
        *out++ = &d->upgrades[i];
    for (int i = BBDJ_STATIONS; i < BBDN_STATIONS; ++i)
        *out++ = &d->boost[i];
    *out++ = &d->lab_ticks;
    *out++ = &d->lab_done;
    *out++ = &d->lab_cooldown;
    *out++ = &d->robot_parts;
    *out++ = &d->chum_made;
    *out++ = &d->chum_served;
}

static bool needs_bbdn(const FirstDay *d)
{
    if (day_placed(d, CHUMINATOR_LOT) || d->lab_ticks || d->lab_done || d->lab_cooldown ||
        d->robot_parts || d->chum_made || d->chum_served) return true;
    for (int i = BBDJ_STATIONS; i < BBDN_STATIONS; ++i)
        if (d->upgrades[i] || d->boost[i]) return true;
    for (int i = BBDF_FOODS; i < BBDN_FOODS; ++i)
        if (d->kitchen.stock[i]) return true;
    // Legacy jobs and wishes also carry food IDs, including the later residents.
    for (int i = 0; i < JOB_COUNT; ++i)
        if (d->kitchen.jobs[i].food >= BBDF_FOODS) return true;
    for (int i = 0; i <= PUFF; ++i)
        if (d->wishes[i].food >= BBDF_FOODS) return true;
    return false;
}

static int activity_version(const FirstDay *d)
{
    for (int i = 0; i < BBDD_COOLDOWNS; ++i)
        if (d->cooldown[bbdd_slot(i)]) return 13;
    if (day_sparring(d) || d->work[SANDY].phase == WORK_SPAR_READY) return 12;
    return needs_bbdb(d) ? 11 : 0;
}

static bool needs_bbdq(const FirstDay *d)
{
    return d->opening_backs || stored_lots(d->lot_backs) || d->site_backs[MEADOW] || d->site_backs[LAGOON];
}

int **day_resident_fields(FirstDay *d, int i, int **out)
{
    *out++ = &d->wishes[i].food;
    *out++ = &d->wishes[i].wait;
    *out++ = &d->wishes[i].served;
    *out++ = &d->wish_age[i];
    *out++ = &d->visits[i];
    *out++ = &d->work[i].phase;
    *out++ = &d->work[i].ticks;
    *out++ = &d->work_done[i];
    *out++ = &d->cooldown[i];
    return out;
}

static void bbdr_fields(FirstDay *d, int *workshop_flip, int **out)
{
    *out++ = &d->workshop_rent;
    *out++ = &d->lots[WORKSHOP_LOT].x;
    *out++ = &d->lots[WORKSHOP_LOT].y;
    *out++ = workshop_flip;
    *out++ = &d->construction[WORKSHOP_LOT];
    for (int i = BOT_RED; i <= BOT_BLUE; ++i)
        out = day_resident_fields(d, i, out);
    *out = &d->workshop_welcome;
}

static void bbds_fields(FirstDay *d, int **out)
{
    *out++ = &d->market.round;
    *out++ = &d->market.elapsed;
    for (int i = 0; i < MARKET_OFFERS; ++i)
        *out++ = &d->market.sold[i];
    for (int i = BBDN_JOBS; i < BBDS_JOBS; ++i) {
        *out++ = &d->kitchen.jobs[i].food;
        *out++ = &d->kitchen.jobs[i].ticks;
    }
}

static bool needs_bbds(const FirstDay *d)
{
    if (d->market.round || d->market.elapsed) return true;
    for (int i = 0; i < MARKET_OFFERS; ++i)
        if (d->market.sold[i]) return true;
    for (int i = BBDN_JOBS; i < BBDS_JOBS; ++i)
        if (d->kitchen.jobs[i].food != -1) return true;
    return false;
}

static void bbdt_fields(FirstDay *d, int **out)
{
    for (int i = BBDN_FOODS; i < BBDT_FOODS; ++i)
        *out++ = &d->kitchen.stock[i];
    for (int i = 0; i < STORY_TREES; ++i) {
        FruitTree *tree = &d->trees[i];
        *out++ = &tree->kind;
        *out++ = &tree->x;
        *out++ = &tree->y;
        *out++ = &tree->ticks;
        *out++ = &tree->yield;
    }
}

static bool needs_bbdt(const FirstDay *d)
{
    if (d->saved_at || d->tree_seed || day_trees(d, -1)) return true;
    for (int i = BBDN_FOODS; i < BBDT_FOODS; ++i)
        if (d->kitchen.stock[i]) return true;
    for (int i = 0; i < JOB_COUNT; ++i)
        if (d->kitchen.jobs[i].food >= BBDN_FOODS) return true;
    for (int i = 0; i < IMAGE_RESIDENTS; ++i)
        if (d->wishes[i].food >= BBDN_FOODS) return true;
    return false;
}

static void bbdu_fields(FirstDay *d, int *police_flip, int **out)
{
    *out++ = &d->lots[POLICE_LOT].x;
    *out++ = &d->lots[POLICE_LOT].y;
    *out++ = police_flip;
    *out++ = &d->construction[POLICE_LOT];
    for (int i = OFFICER_TALL; i <= OFFICER_SHORT; ++i) {
        *out++ = &d->police_rent[i - OFFICER_TALL];
        out = day_resident_fields(d, i, out);
    }
    *out++ = &d->police_welcome;
    *out = &d->police_reward;
}

static void bbdv_fields(FirstDay *d, int *shake_flip, int **out)
{
    *out++ = &d->lots[KELPSHAKE_LOT].x;
    *out++ = &d->lots[KELPSHAKE_LOT].y;
    *out++ = shake_flip;
    *out++ = &d->construction[KELPSHAKE_LOT];
    for (int i = BBDT_FOODS; i < BBDV_FOODS; ++i)
        *out++ = &d->kitchen.stock[i];
    for (int i = BBDS_JOBS; i < BBDV_JOBS; ++i) {
        *out++ = &d->kitchen.jobs[i].food;
        *out++ = &d->kitchen.jobs[i].ticks;
    }
    *out++ = &d->upgrades[SHAKE_BAR];
    *out++ = &d->boost[SHAKE_BAR];
    *out++ = &d->kelp_harvests;
    *out++ = &d->shakes_made;
    *out++ = &d->shakes_served;
    *out++ = &d->kelp_furry;
    *out++ = &d->kelp_recovered;
    *out++ = &d->kelp_reward;
    for (int i = 0; i < BBDV_RESIDENTS; ++i)
        *out++ = &d->shake_window[i];
    for (int i = 0; i < BBDV_RESIDENTS; ++i)
        *out++ = &d->fur_ticks[i];
}

static bool needs_bbdv(const FirstDay *d)
{
    if (day_placed(d, KELPSHAKE_LOT) || d->upgrades[SHAKE_BAR] || d->boost[SHAKE_BAR] ||
        d->kitchen.stock[FOOD_KELP] || d->kitchen.stock[KELP_SHAKE] ||
        d->kelp_harvests || d->shakes_made || d->shakes_served ||
        d->kelp_furry || d->kelp_recovered || d->kelp_reward) return true;
    // Kelp crops use existing farm slots, even before the bar is placed.
    for (int i = 0; i < JOB_COUNT; ++i)
        if (d->kitchen.jobs[i].food >= BBDT_FOODS) return true;
    for (int i = 0; i < IMAGE_RESIDENTS; ++i)
        if (d->wishes[i].food >= BBDT_FOODS || d->shake_window[i] || d->fur_ticks[i])
            return true;
    return false;
}

static void bbdw_fields(FirstDay *d, int *sign_flip, int **out)
{
    *out++ = &d->lots[TICKI_LOT].x;
    *out++ = &d->lots[TICKI_LOT].y;
    *out++ = sign_flip;
    *out++ = &d->tiki.phase;
    *out++ = &d->tiki.ticks;
    *out++ = &d->tiki.cooldown;
    *out++ = &d->tiki.met;
    *out++ = &d->tiki.done;
    site_fields(d->sites[TICKI], out);
}

static void bbdx_fields(FirstDay *d, int **out)
{
    *out++ = &d->leash.kind;
    *out++ = &d->leash.ticks;
    for (int i = 0; i < LEASH_COUNT - 1; ++i) *out++ = &d->leash.done[i];
    for (int i = 0; i < LEASH_COUNT - 1; ++i) *out++ = &d->leash.cooldown[i];
}

static bool needs_bbdx(const FirstDay *d)
{
    return d->leash.kind != LEASH_NONE || d->leash.done[0] || d->leash.done[1];
}

static void bbe2_fields(FirstDay *d, int **out)
{
    *out++ = &d->outing.kind;
    *out++ = &d->outing.inside;
    *out++ = &d->outing.ticks;
    for (int i = 0; i < OUTING_COUNT - 1; ++i) *out++ = &d->outing.done[i];
    for (int i = 0; i < OUTING_COUNT - 1; ++i) *out++ = &d->outing.cooldown[i];
}

static bool needs_bbe2(const FirstDay *d)
{
    return d->outing.kind || d->outing.done[0] || d->outing.done[1];
}

static void bbe3_fields(FirstDay *d, int **out)
{
    *out++ = &d->finds.seed;
    *out++ = &d->finds.driftwood;
    for (int i = 0; i < FIND_COUNT; ++i) {
        GroundFind *item = &d->finds.item[i];
        *out++ = &item->ticks;
        *out++ = &item->tile;
        *out++ = &item->amount;
        *out++ = &item->xp;
    }
}

static void bbe4_fields(FirstDay *d, int *flip, int **out)
{
    *out++ = &d->lots[ICE_CREAM_LOT].x;
    *out++ = &d->lots[ICE_CREAM_LOT].y;
    *out++ = flip;
    *out++ = &d->construction[ICE_CREAM_LOT];
    for (int i = BBDV_FOODS; i < BBE4_FOODS; ++i)
        *out++ = &d->kitchen.stock[i];
    for (int i = BBDV_JOBS; i < BBE4_JOBS; ++i) {
        *out++ = &d->kitchen.jobs[i].food;
        *out++ = &d->kitchen.jobs[i].ticks;
    }
    *out++ = &d->upgrades[FREEZER];
    *out++ = &d->boost[FREEZER];
    *out++ = &d->extra_freezers;
    *out++ = &d->stash;
    *out++ = &d->stash_done;
    *out = &d->stash_cooldown;
}

static void bbe6_fields(FirstDay *d, int **out)
{
    for (int i = BBE4_FOODS; i < BBE6_FOODS; ++i)
        *out++ = &d->kitchen.stock[i];
    for (int i = 0; i < 2; ++i) {
        *out++ = &d->request.line[i].who;
        *out++ = &d->request.line[i].food;
        *out++ = &d->request.line[i].target;
    }
}

static bool needs_bbe6(const FirstDay *d)
{
    bool early = !day_built(d,ICE_CREAM_LOT);
    if (d->request.line[0].target || (early && d->kitchen.stock[BANANA])) return true;
    for (int i = BBE4_FOODS; i < IMAGE_FOODS; ++i)
        if (d->kitchen.stock[i]) return true;
    for (int i = 0; i < JOB_COUNT; ++i) {
        int food = d->kitchen.jobs[i].food;
        if (food >= BBE4_FOODS || (early && food == BANANA)) return true;
    }
    // The last serving may be gone, but fries can keep Sandy full for
    // longer than any meal the old reader knows in this particular town.
    int max_wait = day_wish_wait_limit(d,BBE4_FOODS);
    for (int i = 0; i < IMAGE_RESIDENTS; ++i)
        if (d->wishes[i].food >= BBE4_FOODS || d->wishes[i].wait > max_wait) return true;
    return false;
}

static void bbe7_fields(FirstDay *d, int *flips, int **out)
{
    for (int i = 0; i < BBE7_LOTS; ++i) {
        int lot = FLOWER_LOT+i;
        *out++ = &d->lots[lot].x;
        *out++ = &d->lots[lot].y;
        *out++ = &flips[i];
        if (lot < FIRST_POT) *out++ = &d->construction[lot];
    }
    for (int i = BBE6_FOODS; i < IMAGE_FOODS; ++i) *out++ = &d->kitchen.stock[i];
    for (int i = BBE4_JOBS; i < STORY_JOBS; ++i) {
        *out++ = &d->kitchen.jobs[i].food;
        *out++ = &d->kitchen.jobs[i].ticks;
    }
    for (int i = POTS; i < STATION_COUNT; ++i) {
        *out++ = &d->upgrades[i];
        *out++ = &d->boost[i];
    }
    for (int i = 0; i < 2; ++i) {
        *out++ = &d->gifts[i].recipient;
        *out++ = &d->gifts[i].delivered;
        *out++ = &d->gifts[i].cooldown;
        *out++ = &d->gifts[i].extra_slots;
    }
}

static void bbe8_fields(FirstDay *d, int **out)
{
    *out++ = &d->neptune_joined;
    *out++ = &d->neptune_rent;
    out = day_resident_fields(d,NEPTUNE,out);
    *out++ = &d->museum_visit;
    *out++ = &d->museum_done;
    *out = &d->museum_cooldown;
}

static void bbea_fields(FirstDay *d, int *flip, int **out)
{
    *out++ = &d->lots[ANCHOR_LOT].x;
    *out++ = &d->lots[ANCHOR_LOT].y;
    *out++ = flip;
    *out++ = &d->construction[ANCHOR_LOT];
    *out++ = &d->pearl_rent;
    out = day_resident_fields(d, PEARL, out);
    *out = &d->pearl_line;
}

static bool needs_bbeb(const FirstDay *d)
{
    return d->work[PEARL].phase != WORK_IDLE || d->work_done[PEARL] != 0;
}

static void bbec_fields(FirstDay *d, int **out)
{
    *out++ = &d->gene_joined;
    *out++ = &d->gene_rent;
    day_resident_fields(d, GENE, out);
}

static void bbed_fields(FirstDay *d, int *flip, int **out)
{
    *out++ = &d->lots[JAIL_LOT].x;
    *out++ = &d->lots[JAIL_LOT].y;
    *out++ = flip;
    *out++ = &d->construction[JAIL_LOT];
    *out++ = &d->man_ray_rent;
    day_resident_fields(d, MAN_RAY, out);
}

// One home after Harry's, together with the resident who lives there.
static int **home_fields(FirstDay *d, int lot, int *facing, int **out)
{
    int who = day_tenant(lot);
    *out++ = &d->lots[lot].x;
    *out++ = &d->lots[lot].y;
    *out++ = facing;
    *out++ = &d->construction[lot];
    *out++ = &d->household_rent[who - FRANK];
    return day_resident_fields(d, who, out);
}

static void bbee_fields(FirstDay *d, int *facings, int **out)
{
    for (int i = 0; i < BBEE_HOMES; ++i)
        out = home_fields(d, FRANK_LOT + i, &facings[i], out);
}

static void bbef_fields(FirstDay *d, int *facings, int **out)
{
    for (int i = 0; i < BBEF_HOMES; ++i)
        out = home_fields(d, BILL_LOT + i, &facings[i], out);
    for (int i = 0; i < BBEF_HOMES; ++i)
        *out++ = &d->newcomer_line[i];
}

static bool needs_bbee(const FirstDay *d)
{
    for (int lot = FRANK_LOT; lot <= TOMMY_LOT; ++lot)
        if (day_placed(d, lot)) return true;
    return false;
}

static bool needs_bbef(const FirstDay *d)
{
    for (int i = 0; i < BBEF_HOMES; ++i)
        if (day_placed(d, BILL_LOT + i) || d->newcomer_line[i]) return true;
    return false;
}

// The oldest format that holds everything the image has to keep. Residents
// from Kevin on don't count: a wish of theirs is in the HOME part.
static int save_version(const FirstDay *d, int **extension)
{
    if (needs_bbef(d)) return 51;
    if (needs_bbee(d)) return 50;
    if (day_placed(d, JAIL_LOT)) return 49;
    if (d->gene_joined) return 48;
    if (needs_bbeb(d)) return 47;
    if (day_placed(d, ANCHOR_LOT)) return 46;
    if (d->stamps) return 45;
    if (d->neptune_joined || d->museum_visit || d->museum_done) return 44;
    if (day_placed(d,FLOWER_LOT)) return 43;
    if (needs_bbe6(d)) return 42;
    if (d->stored_decor) return 41;
    // Frozen products, extra slots and the stash require this permanent shop.
    if (day_placed(d, ICE_CREAM_LOT)) return 40;
    if (d->finds.seed) return 39;
    if (needs_bbe2(d)) return 38;
    if (d->daily.date) return 37;
    if (d->field_target[0] || d->field_target[1]) return 36;
    if (d->lagoon.phase != LAGOON_HOME) return 35;
    if (d->tiki.visitor == SQUIDWARD) return 34;
    if (needs_bbdx(d)) return 33;
    if (day_placed(d, TICKI_LOT)) return 32;
    if (needs_bbdv(d)) return 31;
    if (day_placed(d, POLICE_LOT)) return 30;
    if (needs_bbdt(d)) return 29;
    if (needs_bbds(d)) return 28;
    if (day_placed(d, WORKSHOP_LOT)) return 27;
    if (needs_bbdq(d)) return 26;
    if (d->site_flips[MEADOW] || d->site_flips[LAGOON]) return 25;
    if (d->light_flips) return 24;
    if (needs_bbdn(d)) return 23;
    if (day_placed(d, SCHOOL_LOT)) return 22;
    if (d->larry_met) return 21;
    if (needs_bbdk(d)) return 20;
    if (needs_bbdj(d)) return 19;
    if (d->work[PLANKTON].phase || d->work_done[PLANKTON]) return 18;
    if (d->karen_line) return 17;
    if (needs_bbdg(d)) return 16;
    if (needs_bbdf(d)) return 15;
    if (needs_bbde(d)) return 14;
    int activity = activity_version(d);
    if (activity) return activity;
    if (needs_bbda(d)) return 10;
    if (d->opening_flips || stored_lots(d->lot_flips)) return 9;
    if (needs_bbd8(d)) return 8;
    if (needs_bbd7(d, extension)) return 7;
    if (day_built(d, NET_LOT)) return 6;
    if (day_built(d, PATRICK_LOT) || day_built(d, SQUIDWARD_LOT)) return 5;
    return day_has_cleared(d) ? 4 : 3;
}

static void put32(uint8_t *p, uint32_t value)
{
    for (int i = 0; i < 4; i++)
        p[i] = (uint8_t)(value >> (8 * i));
}

static uint32_t get32(const uint8_t *p)
{
    uint32_t value = 0;
    for (int i = 0; i < 4; i++)
        value |= (uint32_t)p[i] << (8 * i);
    return value;
}

// These homes have no bit in the stored masks. BBEE and BBEF each keep the
// facings of their own homes, and the seams in one word.
static uint32_t home_seams(const FirstDay *day, int lot, int homes)
{
    return (uint32_t)(day->seam_lots >> lot) & ((1u << homes) - 1);
}

static bool read_homes(FirstDay *day, int lot, int homes, const int *facings, uint32_t seams)
{
    // Without signed land (-1,-1) always means that the home is absent.
    if (seams >> homes || (seams && !day->signed_layout)) return false;
    day->seam_lots |= (LotMask)seams << lot;
    for (int i = 0; i < homes; ++i) {
        if ((unsigned)facings[i] > 3) return false;
        day->lot_flips |= (LotMask)(facings[i] & 1) << (lot + i);
        day->lot_backs |= (LotMask)(facings[i] >> 1) << (lot + i);
    }
    return true;
}

uint64_t day_seam_word(const FirstDay *day)
{
    uint64_t word = stored_lots(day->seam_lots);
    for (int i = 0; i < SEAM_POTS; ++i)
        word |= (uint64_t)plot_mask_has(day->pot_seams, i) << (SEAM_LOTS + i);
    return word;
}

// Only the five groups of Story origins can exceed the old negative range.
// Check field identity on that uncommon path: these same blocks also store
// jobs, visits, inventory, and destination coordinates with their old limits.
static bool signed_coordinate(const FirstDay *day, const int *field)
{
    if (!day || !day->signed_layout) return false;
    for (int i = 0; i < DAY_OPENING; ++i)
        if (field == &day->opening[i].x || field == &day->opening[i].y) return true;
    for (int i = 0; i < LOT_COUNT; ++i)
        if (field == &day->lots[i].x || field == &day->lots[i].y) return true;
    for (int i = 0; i < EXTRA_PLOTS; ++i)
        if (field == &day->extra_plots[i].x || field == &day->extra_plots[i].y) return true;
    for (int i = 0; i < STORY_TREES; ++i)
        if (field == &day->trees[i].x || field == &day->trees[i].y) return true;
    for (int i = 0; i < LIGHT_LIMIT; ++i)
        if (field == &day->lights[i].x || field == &day->lights[i].y) return true;
    return false;
}

static bool read_layout_fields(const FirstDay *day, const uint8_t *data, int **values, int count)
{
    for (int i = 0; i < count; i++) {
        uint32_t v = get32(data + 4 * i);
        // day_valid checks the tighter bounds for each field.
        if (v > INT_MAX && v < UINT32_MAX - (TRIP_LIMIT - 1u) &&
            !signed_coordinate(day,values[i])) return false;
        *values[i] = v > INT_MAX ? -1 - (int)(UINT32_MAX - v) : (int)v;
    }
    return true;
}

static bool read_fields(const uint8_t *data, int **values, int count)
{
    return read_layout_fields(NULL,data,values,count);
}

static uint32_t checksum(const uint8_t *data, int length)
{
    uint32_t hash = 2166136261u;
    for (int i = 0; i < length; i++)
        hash = (hash ^ data[i]) * 16777619u;
    return hash;
}

// Keep the original job durations on disk in every layout. Rounding down
// on write and up on read preserves every tick of a shorter live timer.
typedef enum { READ_TIMERS, WRITE_TIMERS } TimerMode;

static bool convert_timer(TimerMode mode, int *ticks, int saved_seconds, int duration, bool waiting)
{
    if (*ticks <= 0) return true; // day_valid checks idle, pickup and lab's -1 sentinel.
    int saved = saved_seconds * SIM_HZ;
    if (duration <= 0 || duration > saved) return false;
    if (mode == READ_TIMERS) {
        // A partial timer must never round up to a valid waiting state.
        if (*ticks > saved || (waiting && *ticks != saved)) return false;
        *ticks = (int)(((int64_t)*ticks * duration + saved - 1) / saved);
    } else {
        *ticks = (int)((int64_t)*ticks * saved / duration);
    }
    return true;
}

static bool convert_work(TimerMode mode, IndoorJob *job, int saved_seconds, int duration, bool waiting)
{
    // WORK_GOING counts blocked walking ticks, independent of production.
    if (job->phase != WORK_INSIDE && job->phase != WORK_OUTSIDE) return true;
    return convert_timer(mode, &job->ticks, saved_seconds, duration, waiting);
}

static bool convert_pair(TimerMode mode, FirstDay *d, int lead, int partner)
{
    IndoorJob *a = &d->work[lead], *b = &d->work[partner];
    // Once the prize is ready, the partner may already be doing a solo job.
    if (a->phase != WORK_GOING && a->phase != WORK_INSIDE) return true;
    bool waiting = a->phase == WORK_GOING || b->phase == WORK_GOING;
    if (!waiting && a->ticks != b->ticks) return false; // Compare before rounding.
    int duration = work_duration(lead);
    return convert_work(mode, a, 14400, duration, waiting) &&
           convert_work(mode, b, 14400, duration, waiting);
}

static bool convert_job_timers(FirstDay *d, TimerMode mode)
{
    if (d->movie && !convert_work(mode, &d->work[DAVE], 7200, MOVIE_TICKS, false)) return false;
    if (d->stash && !convert_work(mode, &d->work[PATRICK], 3600, STASH_TICKS, false)) return false;
    if (d->museum_visit && !convert_work(mode, &d->work[JUDY], 36000, MUSEUM_TICKS, false)) return false;
    for (int who = 0; who < RESIDENT_COUNT; ++who) {
        if (who != PLANKTON && who != LARRY && !is_bot(who)) continue;
        if (!convert_work(mode, &d->work[who], 14400, work_duration(who), false)) return false;
    }

    if ((unsigned)d->outing.kind >= OUTING_COUNT) return false;
    bool guard = d->beach.kind == LIFEGUARD;
    return convert_pair(mode, d, NEPTUNE, SPONGEBOB) &&
           convert_pair(mode, d, PEARL, KRABS) &&
           convert_timer(mode, &d->lab_ticks, 1800, LAB_TICKS, false) &&
           convert_timer(mode, &d->beach.ticks, guard ? 7200 : 3600,
                         guard ? GUARD_TICKS : CONTEST_TICKS, d->beach.travel != 0) &&
           convert_timer(mode, &d->school.ticks, d->school.kind == COMPLAINT ? 14400 : 3600,
                         school_duration(d->school.kind), d->school.travel != 0) &&
           convert_timer(mode, &d->outing.ticks, d->outing.kind == MOVIE_NIGHT ? 7200 : 3600,
                         outing_defs[d->outing.kind].ticks, d->outing.inside != OUTING_PAIR);
}

// A newer food must never slip into an old job or wish, even with a valid checksum.
static bool fits_image(const FirstDay *day)
{
    for (int food = IMAGE_FOODS; food < FOOD_COUNT; ++food)
        if (day->kitchen.stock[food]) return false;
    for (int i = 0; i < STORY_JOBS; ++i)
        if (day->kitchen.jobs[i].food >= IMAGE_FOODS) return false;
    int limit = day_wish_wait_limit(day,PAPRIKA);
    for (int i = 0; i < RESIDENT_COUNT; ++i)
        if (day->wishes[i].food >= IMAGE_FOODS || day->wishes[i].wait > limit) return false;
    return true;
}

size_t day_encode_image(const FirstDay *day, uint8_t data[DAY_IMAGE_BYTES])
{
    // The image would drop a later dish without a word, so day_encode hides them first.
    if (!day || !data || day->saved_at < 0 || day->dishes ||
        (!day->saved_at && day->saved_fast) || !day_valid(day) || !fits_image(day))
        return 0;

    memset(data, 0, SAVE_SIZE);
    memcpy(data, "BBD", 3);
    FirstDay snapshot = *day;
    // The branch record carries Patrick's destination. Never write a
    // non-Story lot index into the standalone Story image.
    if (snapshot.builder < -LOT_COUNT || snapshot.builder > LOT_COUNT)
        snapshot.builder = 0;
    int *extension[BBD7_FIELDS];
    bbd7_fields(&snapshot, extension);
    int version = save_version(day, extension);
    if (!convert_job_timers(&snapshot, WRITE_TIMERS)) return 0;
    if (version == 51) memcpy(data, "BBEF", 4);
    else if (version == 50) memcpy(data, "BBEE", 4);
    else if (version == 49) memcpy(data, "BBED", 4);
    else if (version == 48) memcpy(data, "BBEC", 4);
    else if (version == 47) memcpy(data, "BBEB", 4);
    else if (version == 46) memcpy(data, "BBEA", 4);
    else if (version == 45) memcpy(data, "BBE9", 4);
    else if (version == 44) memcpy(data, "BBE8", 4);
    else if (version == 43) memcpy(data, "BBE7", 4);
    else if (version == 42) memcpy(data, "BBE6", 4);
    else if (version == 41) memcpy(data, "BBE5", 4);
    else if (version == 40) memcpy(data, "BBE4", 4);
    else if (version == 39) memcpy(data, "BBE3", 4);
    else if (version == 38) memcpy(data, "BBE2", 4);
    else if (version == 37) memcpy(data, "BBE1", 4);
    else if (version == 36) memcpy(data, "BBE0", 4);
    else data[3] = (uint8_t)(version >= 10 ? 'A' + version - 10 : '0' + version);
    int *values[BBD3_FIELDS];
    fields(&snapshot, values);
    for (int i = 0; i < BBD3_FIELDS; i++)
        put32(data + 4 + 4 * i, (uint32_t)*values[i]);
    put32(data + NAME_OFFSET - 4, day->random);
    memcpy(data + NAME_OFFSET, day->name, NAME_SIZE);
    int payload = CLEAR_OFFSET;
    if (version >= 4) {
        memcpy(data + CLEAR_OFFSET, day->cleared, DAY_CLEAR_BYTES);
        payload = JOBS_OFFSET;
        for (int i = 0; i < CLEAR_JOB_COUNT; i++) {
            const ClearingJob *job = &day->clearing[i];
            if (!job->kind) continue; // Empty slots stay zero; ready jobs have zero ticks.
            if (!town_inside(job->cell)) continue; // Signed coordinates follow the embedded image.
            uint8_t *p = data + JOBS_OFFSET + i * CLEAR_JOB_SIZE;
            p[0] = (uint8_t)job->cell.x;
            p[1] = (uint8_t)job->cell.y;
            p[2] = (uint8_t)job->part;
            p[3] = (uint8_t)job->kind;
            put32(p + 4, (uint32_t)job->ticks);
            payload = EXTRA_OFFSET;
        }
    }
    if (version >= 5) {
        int *extra[EXTRA_FIELDS];
        extra_fields(&snapshot, extra);
        for (int i = 0; i < EXTRA_FIELDS; i++)
            put32(data + EXTRA_OFFSET + 4 * i, (uint32_t)*extra[i]);
        payload = STORE_OFFSET;
    }
    if (version >= 6) {
        int *store[STORE_FIELDS];
        store_fields(&snapshot, store);
        for (int i = 0; i < STORE_FIELDS; i++)
            put32(data + STORE_OFFSET + 4 * i, (uint32_t)*store[i]);
        payload = BBD7_OFFSET;
    }
    if (version >= 7) {
        for (int i = 0; i < BBD7_FIELDS; ++i)
            put32(data + BBD7_OFFSET + 4 * i, (uint32_t)*extension[i]);
        payload = BBD8_OFFSET;
    }
    if (version >= 8) {
        int *decor[BBD8_FIELDS];
        bbd8_fields(&snapshot, decor);
        for (int i = 0; i < BBD8_FIELDS; ++i)
            put32(data + BBD8_OFFSET + 4 * i, (uint32_t)*decor[i]);
        payload = BBD9_OFFSET;
    }
    if (version >= 9) {
        put32(data + BBD9_OFFSET, (uint32_t)day->opening_flips);
        put32(data + BBD9_OFFSET + 4, (uint32_t)day->lot_flips);
        payload = BBDA_OFFSET;
    }
    if (version >= 10) {
        memcpy(data + BBDA_OFFSET, day->paving, ROAD_BYTES);
        payload = BBDB_OFFSET;
    }
    if (version >= 11) {
        int *jobs[BBDB_FIELDS];
        bbdb_fields(&snapshot, jobs);
        for (int i = 0; i < BBDB_FIELDS; ++i)
            put32(data + BBDB_OFFSET + 4 * i, (uint32_t)*jobs[i]);
        payload = BBDD_OFFSET;
    }
    if (version >= 13) {
        for (int i = 0; i < BBDD_COOLDOWNS; ++i)
            put32(data + BBDD_OFFSET + 4 * i, (uint32_t)day->cooldown[bbdd_slot(i)]);
        payload = BBDE_OFFSET;
    }
    if (version >= 14) {
        int *destinations[BBDE_FIELDS];
        bbde_fields(&snapshot, destinations);
        for (int i = 0; i < BBDE_FIELDS; ++i)
            put32(data + BBDE_OFFSET + 4 * i, (uint32_t)*destinations[i]);
        payload = BBDF_OFFSET;
    }
    if (version >= 15) {
        int *discoveries[BBDF_FIELDS];
        bbdf_fields(&snapshot, discoveries);
        for (int i = 0; i < BBDF_FIELDS; ++i)
            put32(data + BBDF_OFFSET + 4 * i, (uint32_t)*discoveries[i]);
        payload = BBDG_OFFSET;
    }
    if (version >= 16) {
        int *places[BBDG_FIELDS];
        bbdg_fields(&snapshot, places);
        for (int i = 0; i < BBDG_FIELDS; ++i)
            put32(data + BBDG_OFFSET + 4 * i, (uint32_t)*places[i]);
        payload = BBDH_OFFSET;
    }
    if (version >= 17) {
        put32(data + BBDH_OFFSET, (uint32_t)day->karen_line);
        payload = BBDI_OFFSET;
    }
    if (version >= 18) {
        put32(data + BBDI_OFFSET, (uint32_t)day->work[PLANKTON].phase);
        put32(data + BBDI_OFFSET + 4, (uint32_t)snapshot.work[PLANKTON].ticks);
        put32(data + BBDI_OFFSET + 8, (uint32_t)day->work_done[PLANKTON]);
        put32(data + BBDI_OFFSET + 12, (uint32_t)day->cooldown[PLANKTON]);
        payload = BBDJ_OFFSET;
    }
    if (version >= 19) {
        int *progress[BBDJ_FIELDS];
        bbdj_fields(&snapshot, progress);
        for (int i = 0; i < BBDJ_FIELDS; ++i)
            put32(data + BBDJ_OFFSET + 4 * i, (uint32_t)*progress[i]);
        payload = BBDK_OFFSET;
    }
    if (version >= 20) {
        for (int i = 0; i < BBDJ_STATIONS; ++i)
            put32(data + BBDK_OFFSET + 4 * i, (uint32_t)day->boost[i]);
        payload = BBDL_OFFSET;
    }
    if (version >= 21) {
        int gym_flip = (int)((day->lot_flips >> GYM_LOT) & 1u);
        int *larry[BBDL_FIELDS];
        bbdl_fields(&snapshot, &gym_flip, larry);
        for (int i = 0; i < BBDL_FIELDS; ++i)
            put32(data + BBDL_OFFSET + 4 * i, (uint32_t)*larry[i]);
        payload = BBDM_OFFSET;
    }
    if (version >= 22) {
        int flips[BBDM_LOTS], *puff[BBDM_FIELDS];
        // Classmates from Kevin on are marked in their own record.
        int members = (int)(day->school.members & (resident_bit(IMAGE_RESIDENTS) - 1));
        for (int i = 0; i < BBDM_LOTS; ++i)
            flips[i] = (int)((day->lot_flips >> (SCHOOL_LOT + i)) & 1u);
        bbdm_fields(&snapshot, flips, &members, puff);
        for (int i = 0; i < BBDM_FIELDS; ++i)
            put32(data + BBDM_OFFSET + 4 * i, (uint32_t)*puff[i]);
        payload = BBDN_OFFSET;
    }
    if (version >= 23) {
        int mill_flip = (int)((day->lot_flips >> CHUMINATOR_LOT) & 1u);
        int *chum[BBDN_FIELDS];
        bbdn_fields(&snapshot, &mill_flip, chum);
        for (int i = 0; i < BBDN_FIELDS; ++i)
            put32(data + BBDN_OFFSET + 4 * i, (uint32_t)*chum[i]);
        payload = BBDO_OFFSET;
    }
    if (version >= 24) {
        put32(data + BBDO_OFFSET, day->light_flips);
        payload = BBDP_OFFSET;
    }
    if (version >= 25) {
        for (int map = 0; map < BBDE_MAPS; ++map)
            put32(data + BBDP_OFFSET + 4 * map, day->site_flips[map]);
        payload = BBDQ_OFFSET;
    }
    if (version >= 26) {
        uint64_t backs = stored_lots(day->lot_backs);
        put32(data + BBDQ_OFFSET, day->opening_backs);
        put32(data + BBDQ_OFFSET + 4, (uint32_t)backs);
        put32(data + BBDQ_OFFSET + 8, (uint32_t)(backs >> 32));
        for (int map = 0; map < BBDE_MAPS; ++map)
            put32(data + BBDQ_OFFSET + 12 + 4 * map, day->site_backs[map]);
        payload = BBDR_OFFSET;
    }
    if (version >= 27) {
        int workshop_flip = (int)((day->lot_flips >> WORKSHOP_LOT) & 1u);
        int *bots[BBDR_FIELDS];
        bbdr_fields(&snapshot, &workshop_flip, bots);
        for (int i = 0; i < BBDR_FIELDS; ++i)
            put32(data + BBDR_OFFSET + 4 * i, (uint32_t)*bots[i]);
        payload = BBDS_OFFSET;
    }
    if (version >= 28) {
        int *market_jobs[BBDS_FIELDS];
        bbds_fields(&snapshot, market_jobs);
        for (int i = 0; i < BBDS_FIELDS; ++i)
            put32(data + BBDS_OFFSET + 4 * i, (uint32_t)*market_jobs[i]);
        payload = BBDT_OFFSET;
    }
    if (version >= 29) {
        int *orchard[BBDT_FIELDS];
        bbdt_fields(&snapshot, orchard);
        for (int i = 0; i < BBDT_FIELDS; ++i)
            put32(data + BBDT_OFFSET + 4 * i, (uint32_t)*orchard[i]);
        put32(data + TREE_SEED_OFFSET, day->tree_seed);
        put32(data + SAVED_AT_OFFSET, (uint32_t)day->saved_at);
        put32(data + SAVED_AT_OFFSET + 4, (uint32_t)(day->saved_at >> 32));
        put32(data + SAVED_FAST_OFFSET, day->saved_fast);
        payload = BBDU_OFFSET;
    }
    if (version >= 30) {
        int police_flip = (int)((day->lot_flips >> POLICE_LOT) & 1u);
        int *police[BBDU_FIELDS];
        bbdu_fields(&snapshot, &police_flip, police);
        for (int i = 0; i < BBDU_FIELDS; ++i)
            put32(data + BBDU_OFFSET + 4 * i, (uint32_t)*police[i]);
        payload = BBDV_OFFSET;
    }
    if (version >= 31) {
        int shake_flip = (int)((day->lot_flips >> KELPSHAKE_LOT) & 1u);
        int *kelp[BBDV_FIELDS];
        bbdv_fields(&snapshot, &shake_flip, kelp);
        for (int i = 0; i < BBDV_FIELDS; ++i)
            put32(data + BBDV_OFFSET + 4 * i, (uint32_t)*kelp[i]);
        payload = BBDW_OFFSET;
    }
    if (version >= 32) {
        int sign_flip = (int)((day->lot_flips >> TICKI_LOT) & 1u);
        int *ticki[BBDW_FIELDS];
        bbdw_fields(&snapshot, &sign_flip, ticki);
        for (int i = 0; i < BBDW_FIELDS; ++i)
            put32(data + BBDW_OFFSET + 4 * i, (uint32_t)*ticki[i]);
        put32(data + TICKI_MASKS, day->site_flips[TICKI]);
        put32(data + TICKI_MASKS + 4, day->site_backs[TICKI]);
        payload = BBDX_OFFSET;
    }
    if (version >= 33) {
        int *leash[BBDX_FIELDS];
        bbdx_fields(&snapshot, leash);
        for (int i = 0; i < BBDX_FIELDS; ++i)
            put32(data + BBDX_OFFSET + 4 * i, (uint32_t)*leash[i]);
        payload = BBDY_OFFSET;
    }
    if (version >= 34) {
        put32(data + BBDY_OFFSET, (uint32_t)day->tiki.visitor);
        payload = BBDZ_OFFSET;
    }
    if (version >= 35) {
        put32(data + BBDZ_OFFSET, (uint32_t)day->lagoon.phase);
        put32(data + BBDZ_OFFSET + 4, (uint32_t)day->lagoon.ticks);
        put32(data + BBDZ_OFFSET + 8, (uint32_t)day->lagoon.visitor);
        put32(data + BBDZ_OFFSET + 12, (uint32_t)day->lagoon.departure);
        payload = BBE0_OFFSET;
    }
    if (version >= 36) {
        for (int i = 0; i < TRIP_COUNT; ++i) {
            put32(data + BBE0_OFFSET + 4 * i, (uint32_t)day->field_target[i]);
            put32(data + FINISH_OFFSET + 4 * i, (uint32_t)day->field_finish[i]);
        }
        payload = BBE1_OFFSET;
    }
    if (version >= 37) {
        put32(data + BBE1_OFFSET, (uint32_t)day->daily.date);
        put32(data + BBE1_OFFSET + 4, (uint32_t)day->daily.step);
        put32(data + BBE1_OFFSET + 8, (uint32_t)day->daily.level);
        payload = BBE2_OFFSET;
    }
    if (version >= 38) {
        int *outing[BBE2_FIELDS];
        bbe2_fields(&snapshot, outing);
        for (int i = 0; i < BBE2_FIELDS; ++i)
            put32(data + BBE2_OFFSET + 4 * i, (uint32_t)*outing[i]);
        payload = BBE3_OFFSET;
    }
    if (version >= 39) {
        int *finds[BBE3_FIELDS];
        bbe3_fields(&snapshot, finds);
        for (int i = 0; i < BBE3_FIELDS; ++i)
            put32(data + BBE3_OFFSET + 4 * i, (uint32_t)*finds[i]);
        payload = BBE4_OFFSET;
    }
    if (version >= 40) {
        int flip = (int)((day->lot_flips >> ICE_CREAM_LOT) & 1u);
        int *ice[BBE4_FIELDS];
        bbe4_fields(&snapshot, &flip, ice);
        for (int i = 0; i < BBE4_FIELDS; ++i)
            put32(data + BBE4_OFFSET + 4 * i, (uint32_t)*ice[i]);
        payload = BBE5_OFFSET;
    }
    if (version >= 41) {
        put32(data + BBE5_OFFSET, day->stored_decor);
        payload = BBE6_OFFSET;
    }
    if (version >= 42) {
        int *orders[BBE6_FIELDS];
        bbe6_fields(&snapshot,orders);
        for (int i = 0; i < BBE6_FIELDS; ++i)
            put32(data + BBE6_OFFSET + 4 * i, (uint32_t)*orders[i]);
        payload = BBE7_OFFSET;
    }
    if (version >= 43) {
        int flips[BBE7_LOTS], *gifts[BBE7_FIELDS];
        for (int i = 0; i < BBE7_LOTS; ++i)
            flips[i] = (int)((day->lot_flips >> (FLOWER_LOT+i)) & 1u);
        bbe7_fields(&snapshot,flips,gifts);
        for (int i = 0; i < BBE7_FIELDS; ++i)
            put32(data + BBE7_OFFSET + 4 * i, (uint32_t)*gifts[i]);
        payload = BBE8_OFFSET;
    }
    if (version >= 44) {
        int *museum[BBE8_FIELDS];
        bbe8_fields(&snapshot,museum);
        for (int i = 0; i < BBE8_FIELDS; ++i)
            put32(data + BBE8_OFFSET + 4 * i, (uint32_t)*museum[i]);
        payload = BBE9_OFFSET;
    }
    if (version >= 45) {
        put32(data + BBE9_OFFSET,day->stamps);
        payload = BBEA_OFFSET;
    }
    if (version >= 46) {
        int flip = (int)((day->lot_flips >> ANCHOR_LOT) & 1u);
        int *pearl[BBEA_FIELDS];
        bbea_fields(&snapshot, &flip, pearl);
        for (int i = 0; i < BBEA_FIELDS; ++i)
            put32(data + BBEA_OFFSET + 4 * i, (uint32_t)*pearl[i]);
        payload = BBEC_OFFSET;
    }
    if (version >= 48) {
        int *gene[BBEC_FIELDS];
        bbec_fields(&snapshot, gene);
        for (int i = 0; i < BBEC_FIELDS; ++i)
            put32(data + BBEC_OFFSET + 4 * i, (uint32_t)*gene[i]);
        payload = BBED_OFFSET;
    }
    if (version >= 49) {
        int flip = (int)((day->lot_flips >> JAIL_LOT) & 1u);
        int *jail[BBED_FIELDS];
        bbed_fields(&snapshot, &flip, jail);
        for (int i = 0; i < BBED_FIELDS; ++i)
            put32(data + BBED_OFFSET + 4 * i, (uint32_t)*jail[i]);
        payload = BBEE_OFFSET;
    }
    if (version >= 50) {
        int facings[BBEE_HOMES], *homes[BBEE_FIELDS];
        for (int i = 0; i < BBEE_HOMES; ++i)
            facings[i] = day_lot_facing(day, FRANK_LOT + i);
        bbee_fields(&snapshot, facings, homes);
        for (int i = 0; i < BBEE_FIELDS; ++i)
            put32(data + BBEE_OFFSET + 4 * i, (uint32_t)*homes[i]);
        put32(data + BBEE_SEAMS, home_seams(day, FRANK_LOT, BBEE_HOMES));
        payload = BBEF_OFFSET;
    }
    if (version >= 51) {
        int facings[BBEF_HOMES], *homes[BBEF_FIELDS];
        for (int i = 0; i < BBEF_HOMES; ++i)
            facings[i] = day_lot_facing(day, BILL_LOT + i);
        bbef_fields(&snapshot, facings, homes);
        for (int i = 0; i < BBEF_FIELDS; ++i)
            put32(data + BBEF_OFFSET + 4 * i, (uint32_t)*homes[i]);
        put32(data + BBEF_SEAMS, home_seams(day, BILL_LOT, BBEF_HOMES));
        payload = SAVE_SIZE - 4;
    }
    put32(data + payload, checksum(data, payload));
    return (size_t)payload + 4;
}

bool day_write_locked(const FirstDay *day, const char *path, uint32_t *hash)
{
    if (!day || day->city_plots || branch_sites_any(day->branch_sites) ||
        city_orchard(day) || day_placed(day,FIRST_CITY_POT) ||
        plot_mask_any(day->pot_seams) || plot_mask_any(day->pot_flips) ||
        day->outer_parcels || day->outer_cleared ||
        day->signed_layout || day->outer_campus || day->seam_lots || plot_mask_any(day->seam_plots) ||
        !path || !*path)
        return false;
    char tmp[4096];
    int n = snprintf(tmp, sizeof tmp, "%s.tmp", path);
    if (n < 0 || (size_t)n >= sizeof tmp) return false;
    uint8_t data[DAY_SAVE_BYTES];
    size_t size = day_encode(day, data);
    if (!size) return false;
    FILE *f = fopen(tmp, "wb");
    if (!f)
        return false;
    if (!save_finish(f, fwrite(data, 1, size, f) == size, tmp, path)) return false;
    if (hash) *hash = get32(data + size - 4);
    return true;
}

bool day_save(const FirstDay *day, const char *path)
{
    SaveLock lock;
    if (!day || save_lock(&lock,path) != SAVE_LOCKED) return false;
    bool ok = day_write_locked(day,path,NULL);
    save_unlock(&lock);
    return ok;
}

StoryFileState day_read_file(FirstDay *day, const char *path)
{
    if (!day || !path || !*path) return STORY_UNREADABLE;
    FILE *f = fopen(path, "rb");
    if (!f) return errno == ENOENT ? STORY_ABSENT : STORY_UNREADABLE;
    uint8_t data[DAY_SAVE_BYTES + 1];
    size_t size = fread(data, 1, sizeof data, f);
    bool ok = !ferror(f);
    if (fclose(f) != 0 || !ok || !day_decode(day,data,size)) return STORY_UNREADABLE;
    return STORY_SAVED;
}

bool day_load(FirstDay *day, const char *path)
{
    return day_read_file(day,path) == STORY_SAVED;
}

bool day_save_slot(const FirstDay *day, const char *path, bool creating)
{
    SaveLock lock;
    if (!day || save_lock(&lock,path) != SAVE_LOCKED) return false;
    // A different build may have replaced the file since launch. Never
    // downgrade an expansion save during autosave, retry, switch or quit.
    FirstDay previous;
    StoryFileState state = day_read_file(&previous,path);
    bool ok = state != STORY_UNREADABLE && (!creating || state == STORY_ABSENT) &&
              day_write_locked(day,path,NULL);
    save_unlock(&lock);
    return ok;
}

bool day_read_image(FirstDay *day, const uint8_t *data, size_t size, int outer_parcels,
                    bool outer_cleared, const DayLayout *layout, int *image_version)
{
    if (size < 4 || size > SAVE_SIZE ||
        outer_parcels < 0 || outer_parcels > INT_MAX-12) return false;
    if (!outer_parcels) {
        if (outer_cleared) return false;
        if (layout && ((!layout->city_plots && !layout->orchard_count && !layout->city_pots) ||
            layout->seam_lots || plot_mask_any(layout->seam_plots) || layout->outer_campus))
            return false;
    }
    int paid_pots = layout ? layout->city_pots : 0;
    int orchard_count = layout ? layout->orchard_count : 0;
    if ((unsigned)paid_pots > CITY_POTS || (unsigned)orchard_count > TREE_LIMIT) return false;
    // Only the first six paid pots have bits in the original lot mask.
    int masked_pots = paid_pots < SEAM_POTS ? paid_pots : SEAM_POTS;
    if (layout && ((unsigned)layout->city_plots > CITY_PLOTS ||
                   layout->seam_lots >> (SEAM_LOTS+masked_pots) ||
                   !plot_mask_fits(layout->seam_plots,STORY_EXTRA_PLOTS+layout->city_plots))) return false;
    int version;
    if (!memcmp(data, "BBEF", 4)) version = 51;
    else if (!memcmp(data, "BBEE", 4)) version = 50;
    else if (!memcmp(data, "BBED", 4)) version = 49;
    else if (!memcmp(data, "BBEC", 4)) version = 48;
    else if (!memcmp(data, "BBEB", 4)) version = 47;
    else if (!memcmp(data, "BBEA", 4)) version = 46;
    else if (!memcmp(data, "BBE9", 4)) version = 45;
    else if (!memcmp(data, "BBE8", 4)) version = 44;
    else if (!memcmp(data, "BBE7", 4)) version = 43;
    else if (!memcmp(data, "BBE6", 4)) version = 42;
    else if (!memcmp(data, "BBE5", 4)) version = 41;
    else if (!memcmp(data, "BBE4", 4)) version = 40;
    else if (!memcmp(data, "BBE3", 4)) version = 39;
    else if (!memcmp(data, "BBE2", 4)) version = 38;
    else if (!memcmp(data, "BBE1", 4)) version = 37;
    else if (!memcmp(data, "BBE0", 4)) version = 36;
    else if (memcmp(data, "BBD", 3)) return false;
    else if (data[3] >= '1' && data[3] <= '9') version = data[3] - '0';
    else if (data[3] >= 'A' && data[3] <= 'Z') version = 10 + data[3] - 'A';
    else return false;
    int count = version == 1 ? BBD1_FIELDS : version == 2 ? BBD2_FIELDS : BBD3_FIELDS;
    int name = 4 + 4 * (count + 1);
    int payload = name + NAME_SIZE;
    if (version == 4) payload = size == EXTRA_OFFSET + 4 ? EXTRA_OFFSET : JOBS_OFFSET;
    if (version == 5) payload = STORE_OFFSET;
    if (version == 6) payload = BBD7_OFFSET;
    if (version == 7) payload = BBD8_OFFSET;
    if (version == 8) payload = BBD9_OFFSET;
    if (version == 9) payload = BBDA_OFFSET;
    if (version == 10) payload = BBDB_OFFSET;
    if (version == 11 || version == 12) payload = BBDD_OFFSET;
    if (version == 13) payload = BBDE_OFFSET;
    if (version == 14) payload = BBDF_OFFSET;
    if (version == 15) payload = BBDG_OFFSET;
    if (version == 16) payload = BBDH_OFFSET;
    if (version == 17) payload = BBDI_OFFSET;
    if (version == 18) payload = BBDJ_OFFSET;
    if (version == 19) payload = BBDK_OFFSET;
    if (version == 20) payload = BBDL_OFFSET;
    if (version == 21) payload = BBDM_OFFSET;
    if (version == 22) payload = BBDN_OFFSET;
    if (version == 23) payload = BBDO_OFFSET;
    if (version == 24) payload = BBDP_OFFSET;
    if (version == 25) payload = BBDQ_OFFSET;
    if (version == 26) payload = BBDR_OFFSET;
    if (version == 27) payload = BBDS_OFFSET;
    if (version == 28) payload = BBDT_OFFSET;
    if (version == 29) payload = BBDU_OFFSET;
    if (version == 30) payload = BBDV_OFFSET;
    if (version == 31) payload = BBDW_OFFSET;
    if (version == 32) payload = BBDX_OFFSET;
    if (version == 33) payload = BBDY_OFFSET;
    if (version == 34) payload = BBDZ_OFFSET;
    if (version == 35) payload = BBE0_OFFSET;
    if (version == 36) payload = BBE1_OFFSET;
    if (version == 37) payload = BBE2_OFFSET;
    if (version == 38) payload = BBE3_OFFSET;
    if (version == 39) payload = BBE4_OFFSET;
    if (version == 40) payload = BBE5_OFFSET;
    if (version == 41) payload = BBE6_OFFSET;
    if (version == 42) payload = BBE7_OFFSET;
    if (version == 43) payload = BBE8_OFFSET;
    if (version == 44) payload = BBE9_OFFSET;
    if (version == 45) payload = BBEA_OFFSET;
    if (version == 46 || version == 47) payload = BBEC_OFFSET;
    if (version == 48) payload = BBED_OFFSET;
    if (version == 49) payload = BBEE_OFFSET;
    if (version == 50) payload = BBEF_OFFSET;
    if (version == 51) payload = SAVE_SIZE - 4;
    if (size != (size_t)payload + 4 || get32(data + payload) != checksum(data, payload))
        return false;

    FirstDay next;
    day_init(&next); // BBD1 had fixed opening origins and only the center sectors.
    next.outer_parcels = outer_parcels;
    next.outer_cleared = outer_cleared;
    if (layout) {
        next.signed_layout = outer_parcels > 0;
        next.seam_lots = stored_lots(layout->seam_lots);
        next.seam_plots = layout->seam_plots;
        next.outer_campus = layout->outer_campus;
        next.city_plots = layout->city_plots;
        // Restore by plot ordinal to skip the interleaved paid pot jobs.
        for (int i = 0; i < next.city_plots; ++i) {
            next.extra_plots[STORY_EXTRA_PLOTS+i] = layout->tail_plots[i];
            next.kitchen.jobs[job_slot(FARM,PLOT_COUNT+i)] = layout->tail_jobs[i];
        }
        // Keep the first 24 slots for BBDT. Validate the entire continuation,
        // including the empty slots after the declared count, with the image.
        if (orchard_count)
            memcpy(next.trees+STORY_TREES,layout->tail_trees,sizeof layout->tail_trees);
    }
    int *values[BBD3_FIELDS];
    fields(&next, values);
    if (!read_layout_fields(&next, data + 4, values, count)) return false;
    next.random = get32(data + name - 4);
    memcpy(next.name, data + name, NAME_SIZE);
    if (version >= 4) memcpy(next.cleared, data + CLEAR_OFFSET, DAY_CLEAR_BYTES);
    if (payload >= EXTRA_OFFSET) {
        for (int i = 0; i < CLEAR_JOB_COUNT; i++) {
            const uint8_t *p = data + JOBS_OFFSET + i * CLEAR_JOB_SIZE;
            uint32_t ticks = get32(p + 4);
            if (ticks > INT_MAX || p[3] >= KIND_COUNT) return false;
            next.clearing[i] = (ClearingJob){{p[0], p[1]}, p[2], (Kind)p[3], (int)ticks};
            if (p[3] && !town_inside(next.clearing[i].cell)) return false;
        }
    }
    if (version >= 5) {
        int *extra[EXTRA_FIELDS];
        extra_fields(&next, extra);
        if (!read_layout_fields(&next, data + EXTRA_OFFSET, extra, EXTRA_FIELDS) ||
            (version < 7 && !day_built(&next, PATRICK_LOT) && !day_built(&next, SQUIDWARD_LOT)))
            return false;
    }
    if (version >= 6) {
        int *store[STORE_FIELDS];
        store_fields(&next, store);
        if (!read_layout_fields(&next, data + STORE_OFFSET, store, STORE_FIELDS) ||
            (version == 6 && !day_built(&next, NET_LOT)))
            return false;
    }
    if (version >= 7) {
        int *extension[BBD7_FIELDS];
        bbd7_fields(&next, extension);
        if (!read_layout_fields(&next, data + BBD7_OFFSET, extension, BBD7_FIELDS)) return false;
    } else {
        if (!fits_menu(&next, version == 6 ? BBD6_FOODS : LEGACY_FOODS)) return false;
        // BBD5 allowed a burger as Squidward's first or next wish.
        if (version == 5 && next.wishes[SQUIDWARD].food == BURGER)
            next.wishes[SQUIDWARD].food = SALAD;
    }
    if (version >= 8) {
        int *decor[BBD8_FIELDS];
        bbd8_fields(&next, decor);
        if (!read_layout_fields(&next, data + BBD8_OFFSET, decor, BBD8_FIELDS) ||
            (version == 8 && !needs_bbd8(&next)))
            return false;
    }
    if (version >= 9) {
        int *opening = &next.opening_flips;
        next.lot_flips = get32(data + BBD9_OFFSET + 4);
        if (!read_fields(data + BBD9_OFFSET, &opening, 1) ||
            (version == 9 && !next.opening_flips && !next.lot_flips))
            return false;
    }
    if (version >= 10) {
        memcpy(next.paving, data + BBDA_OFFSET, ROAD_BYTES);
        if (version == 10 && !needs_bbda(&next)) return false;
    }
    if (version >= 11) {
        int *jobs[BBDB_FIELDS];
        bbdb_fields(&next, jobs);
        if (!read_fields(data + BBDB_OFFSET, jobs, BBDB_FIELDS)) return false;
    }
    if (version >= 13) {
        for (int i = 0; i < BBDD_COOLDOWNS; ++i) {
            uint32_t ticks = get32(data + BBDD_OFFSET + 4 * i);
            if (ticks > INT_MAX) return false;
            next.cooldown[bbdd_slot(i)] = (int)ticks;
        }
    }
    if (version >= 14) {
        int *destinations[BBDE_FIELDS];
        bbde_fields(&next, destinations);
        if (!read_layout_fields(&next, data + BBDE_OFFSET, destinations, BBDE_FIELDS) ||
            (version == 14 && !needs_bbde(&next)))
            return false;
    } else if (version >= 11 && activity_version(&next) != version) return false;
    if (version >= 15) {
        int *discoveries[BBDF_FIELDS];
        bbdf_fields(&next, discoveries);
        if (!read_fields(data + BBDF_OFFSET, discoveries, BBDF_FIELDS) ||
            (version == 15 && !needs_bbdf(&next)))
            return false;
    } else if (version >= 7 && !fits_menu(&next, BBD7_FOODS)) return false;
    if (version >= 16) {
        int *places[BBDG_FIELDS];
        bbdg_fields(&next, places);
        if (!read_layout_fields(&next, data + BBDG_OFFSET, places, BBDG_FIELDS) ||
            (version < 19 && !needs_bbdg(&next)))
            return false;
    }
    if (version >= 17) {
        uint32_t line = get32(data + BBDH_OFFSET);
        if ((version == 17 && !line) || line > KAREN_LINES) return false;
        next.karen_line = (int)line;
    }
    if (version >= 18) {
        int *drum[] = {&next.work[PLANKTON].phase, &next.work[PLANKTON].ticks,
                       &next.work_done[PLANKTON], &next.cooldown[PLANKTON]};
        if (!read_fields(data + BBDI_OFFSET,drum,4) ||
            (version == 18 && !next.work[PLANKTON].phase && !next.work_done[PLANKTON])) return false;
    }
    if (version >= 19) {
        int *progress[BBDJ_FIELDS];
        bbdj_fields(&next, progress);
        if (!read_fields(data + BBDJ_OFFSET, progress, BBDJ_FIELDS)) return false;
    }
    if (version >= 20) {
        for (int i = 0; i < BBDJ_STATIONS; ++i) {
            uint32_t ticks = get32(data + BBDK_OFFSET + 4 * i);
            if (ticks > INT_MAX) return false;
            next.boost[i] = (int)ticks;
        }
        if (version == 20 && !needs_bbdk(&next)) return false;
    } else if ((version == 19) != needs_bbdj(&next)) return false;
    if (version >= 21) {
        int gym_flip;
        int *larry[BBDL_FIELDS];
        bbdl_fields(&next, &gym_flip, larry);
        if (!read_layout_fields(&next, data + BBDL_OFFSET, larry, BBDL_FIELDS) ||
            (version == 21 && next.larry_met != 1) || (unsigned)gym_flip > 1) return false;
        next.lot_flips |= (uint64_t)gym_flip << GYM_LOT;
    }
    if (version >= 22) {
        int flips[BBDM_LOTS], members, *puff[BBDM_FIELDS];
        bbdm_fields(&next, flips, &members, puff);
        if (!read_layout_fields(&next, data + BBDM_OFFSET, puff, BBDM_FIELDS) ||
            members < 0 || members >> IMAGE_RESIDENTS ||
            (version == 22 && !day_placed(&next, SCHOOL_LOT))) return false;
        next.school.members = (uint64_t)members;
        for (int i = 0; i < BBDM_LOTS; ++i) {
            if ((unsigned)flips[i] > 1) return false;
            next.lot_flips |= (uint64_t)flips[i] << (SCHOOL_LOT + i);
        }
    }
    if (version >= 23) {
        int mill_flip, *chum[BBDN_FIELDS];
        bbdn_fields(&next, &mill_flip, chum);
        if (!read_layout_fields(&next, data + BBDN_OFFSET, chum, BBDN_FIELDS) || (unsigned)mill_flip > 1)
            return false;
        next.lot_flips |= (uint64_t)mill_flip << CHUMINATOR_LOT;
    }
    if (version >= 24) {
        next.light_flips = get32(data + BBDO_OFFSET);
        if (version == 24 && !next.light_flips) return false;
    } else if ((version == 23) != needs_bbdn(&next)) return false;
    if (version >= 25) {
        for (int map = 0; map < BBDE_MAPS; ++map)
            next.site_flips[map] = get32(data + BBDP_OFFSET + 4 * map);
        if (version == 25 && !next.site_flips[MEADOW] && !next.site_flips[LAGOON]) return false;
    }
    if (version >= 26) {
        next.opening_backs = get32(data + BBDQ_OFFSET);
        next.lot_backs = get32(data + BBDQ_OFFSET + 4) |
                         ((uint64_t)get32(data + BBDQ_OFFSET + 8) << 32);
        for (int map = 0; map < BBDE_MAPS; ++map)
            next.site_backs[map] = get32(data + BBDQ_OFFSET + 12 + 4 * map);
        if (next.lot_backs != stored_lots(next.lot_backs) ||
            (version == 26 && !needs_bbdq(&next))) return false;
    }
    if (version >= 27) {
        int workshop_flip, *bots[BBDR_FIELDS];
        bbdr_fields(&next, &workshop_flip, bots);
        if (!read_layout_fields(&next, data + BBDR_OFFSET, bots, BBDR_FIELDS) ||
            (unsigned)workshop_flip > 1 || (version == 27 && !day_placed(&next, WORKSHOP_LOT)))
            return false;
        next.lot_flips |= (uint64_t)workshop_flip << WORKSHOP_LOT;
    }
    if (version >= 28) {
        int *market_jobs[BBDS_FIELDS];
        bbds_fields(&next, market_jobs);
        if (!read_fields(data + BBDS_OFFSET, market_jobs, BBDS_FIELDS) ||
            (version == 28 && !needs_bbds(&next)))
            return false;
    }
    if (version >= 29) {
        int *orchard[BBDT_FIELDS];
        bbdt_fields(&next, orchard);
        if (!read_layout_fields(&next, data + BBDT_OFFSET, orchard, BBDT_FIELDS)) return false;
        next.tree_seed = get32(data + TREE_SEED_OFFSET);
        uint64_t stamp = get32(data + SAVED_AT_OFFSET) |
                         ((uint64_t)get32(data + SAVED_AT_OFFSET + 4) << 32);
        uint32_t fast = get32(data + SAVED_FAST_OFFSET);
        if (stamp > INT64_MAX || fast > 1 || (!stamp && fast)) return false;
        next.saved_at = (int64_t)stamp;
        next.saved_fast = fast != 0;
    }
    if (version >= 30) {
        int police_flip, *police[BBDU_FIELDS];
        bbdu_fields(&next, &police_flip, police);
        if (!read_layout_fields(&next, data + BBDU_OFFSET, police, BBDU_FIELDS) ||
            (unsigned)police_flip > 1 || (version == 30 && !day_placed(&next, POLICE_LOT)))
            return false;
        next.lot_flips |= (uint64_t)police_flip << POLICE_LOT;
    } else if ((version == 29) != needs_bbdt(&next)) return false;
    if (version >= 31) {
        int shake_flip, *kelp[BBDV_FIELDS];
        bbdv_fields(&next, &shake_flip, kelp);
        if (!read_layout_fields(&next, data + BBDV_OFFSET, kelp, BBDV_FIELDS) || (unsigned)shake_flip > 1)
            return false;
        next.lot_flips |= (uint64_t)shake_flip << KELPSHAKE_LOT;
    }
    if (version >= 32) {
        int sign_flip, *ticki[BBDW_FIELDS];
        bbdw_fields(&next, &sign_flip, ticki);
        if (!read_layout_fields(&next, data + BBDW_OFFSET, ticki, BBDW_FIELDS) || (unsigned)sign_flip > 1 ||
            (version == 32 && !day_placed(&next, TICKI_LOT))) return false;
        next.lot_flips |= (uint64_t)sign_flip << TICKI_LOT;
        next.site_flips[TICKI] = get32(data + TICKI_MASKS);
        next.site_backs[TICKI] = get32(data + TICKI_MASKS + 4);
    } else if ((version == 31) != needs_bbdv(&next)) return false;
    if (version >= 33) {
        int *leash[BBDX_FIELDS];
        bbdx_fields(&next, leash);
        if (!read_fields(data + BBDX_OFFSET, leash, BBDX_FIELDS) ||
            (version == 33 && !needs_bbdx(&next)))
            return false;
    }
    if (version >= 34) {
        if (!read_fields(data + BBDY_OFFSET, (int *[]){&next.tiki.visitor}, 1) ||
            (version == 34 && next.tiki.visitor != SQUIDWARD)) return false;
    } else if (next.tiki.phase != TIKI_HOME) next.tiki.visitor = SPONGEBOB;
    if (version >= 35) {
        int *lagoon[] = {&next.lagoon.phase, &next.lagoon.ticks, &next.lagoon.visitor, &next.lagoon.departure};
        if (!read_fields(data + BBDZ_OFFSET, lagoon, 4) ||
            (version == 35 && next.lagoon.phase == LAGOON_HOME))
            return false;
    }
    if (version >= 36) {
        int *targets[] = {&next.field_target[0], &next.field_target[1]};
        int *finishes[] = {&next.field_finish[0], &next.field_finish[1]};
        if (!read_fields(data + BBE0_OFFSET, targets, TRIP_COUNT) ||
            !read_fields(data + FINISH_OFFSET, finishes, TRIP_COUNT) ||
            (version == 36 && !next.field_target[0] && !next.field_target[1])) return false;
    }
    if (version >= 37) {
        int *daily[] = {&next.daily.date, &next.daily.step, &next.daily.level};
        if (!read_fields(data + BBE1_OFFSET, daily, 3) || (version == 37 && !next.daily.date)) return false;
    }
    if (version >= 38) {
        int *outing[BBE2_FIELDS];
        bbe2_fields(&next, outing);
        if (!read_fields(data + BBE2_OFFSET, outing, BBE2_FIELDS) ||
            (version == 38 && !needs_bbe2(&next))) return false;
    }
    if (version >= 39) {
        int *finds[BBE3_FIELDS];
        bbe3_fields(&next, finds);
        if (!read_fields(data + BBE3_OFFSET, finds, BBE3_FIELDS) ||
            (version == 39 && !next.finds.seed)) return false;
    }
    if (version >= 40) {
        int flip, *ice[BBE4_FIELDS];
        bbe4_fields(&next, &flip, ice);
        if (!read_layout_fields(&next, data + BBE4_OFFSET, ice, BBE4_FIELDS) || (unsigned)flip > 1 ||
            (version == 40 && !day_placed(&next, ICE_CREAM_LOT))) return false;
        next.lot_flips |= (uint64_t)flip << ICE_CREAM_LOT;
    }
    if (version >= 41) {
        next.stored_decor = get32(data + BBE5_OFFSET);
        if (version == 41 && !next.stored_decor) return false;
    }
    if (version >= 42) {
        int *orders[BBE6_FIELDS];
        bbe6_fields(&next,orders);
        if (!read_fields(data + BBE6_OFFSET,orders,BBE6_FIELDS)) return false;
    }
    if (version >= 43) {
        int flips[BBE7_LOTS], *gifts[BBE7_FIELDS];
        bbe7_fields(&next,flips,gifts);
        if (!read_layout_fields(&next, data+BBE7_OFFSET,gifts,BBE7_FIELDS) ||
            (version == 43 && !day_placed(&next,FLOWER_LOT))) return false;
        for (int i = 0; i < BBE7_LOTS; ++i) {
            if ((unsigned)flips[i] > 1) return false;
            next.lot_flips |= (uint64_t)flips[i] << (FLOWER_LOT+i);
        }
    } else if ((version == 42) != needs_bbe6(&next)) return false;
    if (version >= 44) {
        int *museum[BBE8_FIELDS];
        bbe8_fields(&next,museum);
        if (!read_fields(data+BBE8_OFFSET,museum,BBE8_FIELDS) ||
            (version == 44 && !next.neptune_joined && !next.museum_visit && !next.museum_done)) return false;
    }
    if (version >= 45) {
        next.stamps = get32(data+BBE9_OFFSET);
        if (version == 45 && !next.stamps) return false;
    }
    if (version >= 46) {
        int flip, *pearl[BBEA_FIELDS];
        bbea_fields(&next, &flip, pearl);
        if (!read_layout_fields(&next, data + BBEA_OFFSET, pearl, BBEA_FIELDS) || (unsigned)flip > 1 ||
            (version == 46 && (!day_placed(&next, ANCHOR_LOT) || needs_bbeb(&next))) ||
            (version == 47 && !needs_bbeb(&next))) return false;
        next.lot_flips |= (uint64_t)flip << ANCHOR_LOT;
    }
    if (version >= 48) {
        int *gene[BBEC_FIELDS];
        bbec_fields(&next, gene);
        if (!read_fields(data + BBEC_OFFSET, gene, BBEC_FIELDS) ||
            (version == 48 && next.gene_joined != 1)) return false;
    }
    if (version >= 49) {
        int flip, *jail[BBED_FIELDS];
        bbed_fields(&next, &flip, jail);
        if (!read_layout_fields(&next, data + BBED_OFFSET, jail, BBED_FIELDS) || (unsigned)flip > 1 ||
            (version == 49 && !day_placed(&next, JAIL_LOT))) return false;
        next.lot_flips |= (uint64_t)flip << JAIL_LOT;
    }
    if (version >= 50) {
        int facings[BBEE_HOMES], *homes[BBEE_FIELDS];
        bbee_fields(&next, facings, homes);
        if (!read_layout_fields(&next, data + BBEE_OFFSET, homes, BBEE_FIELDS) ||
            !read_homes(&next, FRANK_LOT, BBEE_HOMES, facings, get32(data + BBEE_SEAMS)) ||
            (version == 50 && !needs_bbee(&next))) return false;
    }
    if (version >= 51) {
        int facings[BBEF_HOMES], *homes[BBEF_FIELDS];
        bbef_fields(&next, facings, homes);
        if (!read_layout_fields(&next, data + BBEF_OFFSET, homes, BBEF_FIELDS) ||
            !read_homes(&next, BILL_LOT, BBEF_HOMES, facings, get32(data + BBEF_SEAMS)) ||
            !needs_bbef(&next)) return false;
    }
    for (int i = 0; i < paid_pots; ++i) {
        int lot = FIRST_CITY_POT+i;
        int flip = layout->pots[i].flipped;
        if ((unsigned)flip > 1) return false;
        Cell at = layout->pots[i].at;
        next.lots[lot] = at;
        // BBCN onward stores one record per purchase. Its presence makes the
        // sentinel a real origin only in a town with signed land. The first
        // six pots are older than that and need their bit in the lot mask.
        bool seam = i < SEAM_POTS ? (layout->seam_lots >> (SEAM_LOTS+i)) & 1u : at.x == -1 && at.y == -1;
        if (seam && !next.signed_layout) return false;
        plot_mask_set(&next.pot_seams,i,seam);
        plot_mask_set(&next.pot_flips,i,flip != 0);
        if (!day_placed(&next,lot)) return false;
        next.kitchen.jobs[job_slot(POTS,POT_COUNT+i)] = layout->pots[i].job;
    }
    if (count < BBD3_FIELDS && next.rent == 0)
        next.visits[SPONGEBOB] = -1;
    // The later extensions identify jobs that share the early work slots.
    if (!convert_job_timers(&next, READ_TIMERS) || !fits_image(&next)) return false;
    *image_version = version;
    *day = next;
    return true;
}

bool day_loaded_valid(FirstDay *day, int image_version, const DayLayout *layout)
{
    if (!day_valid(day)) return false;
    // The per-kind limit can be exceeded before the Story array is full.
    // Standalone saves and earlier City formats must keep the original limit.
    int orchard_count = layout ? layout->orchard_count : 0;
    if (city_orchard(day) != (orchard_count > 0) ||
        (orchard_count && orchard_count != day_trees(day,-1))) return false;
    if (day->seam_lots || plot_mask_any(day->seam_plots) || plot_mask_any(day->pot_seams)) {
        // A mask cannot create a lot or plot missing from this image version.
        int *extension[BBD7_FIELDS];
        bbd7_fields(day,extension);
        if (save_version(day,extension) > image_version) return false;
    }
    return true;
}
