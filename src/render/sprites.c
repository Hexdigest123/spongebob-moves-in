/* Runtime art loading (HEX-60, HEX-29).
 *
 * Every file resolves against GetApplicationDirectory(), never the working
 * directory, so the game launches correctly from a shortcut or another folder.
 * Images become RGBA8; transparent texels receive the colour of their nearest
 * opaque neighbour before upload so bilinear and mipmap filtering never pull
 * dark fringes into sprite or tile edges. Textures are mipmapped, trilinear,
 * clamped and given a small negative LOD bias so minified art stays crisp.
 * Terrain also gets anisotropic filtering for the 2:1 diamond squash. */
#include "render/art.h"
#include "render/civilian.h"
#include "render/lighting.h"
#include "render/shadows.h"
#include "render/signage.h"

#include <raylib.h>
#include <rlgl.h>

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ART_ROOT "assets/moves-in/"
#define FONT_DIR "assets/fonts/"

enum {
    PATH_MAX_LEN = 1024,
    // Rasterize near the on-screen sizes of the 4K HUD. The mip chain
    // supplies smaller glyphs in windowed mode.
    TITLE_SIZE = 108,
    BODY_SIZE = 90,
    LOD_BIAS_PERCENT = -50, /* -0.5 mip level: sharper minification. */
    TERRAIN_ANISOTROPY = 4
};

/* Paths are relative to assets/moves-in/ and confirmed in catalog/files.tsv. */
static const char *const ui_paths[UI_COUNT] = {
    [UI_OPTIONS] = "shared/frames/SpongebobUI/OptionsIcon_Big.png",
    [UI_BUILD] = "desktop/hud-build.png",
    [UI_PATH] = "shared/frames/SpongebobUI/EditToggle_Path.png",
    [UI_HOME] = "shared/frames/SpongebobUI/GoHomeMenuButton.png",
    [UI_BOAT] = "shared/frames/debrisdeco/Boat1.png",
    [UI_TODAY] = "shared/frames/SpongebobUI/DailyBonus_TodayPanel.png",
    [UI_TREASURE] = "shared/frames/debrisdeco/TreasureChest_Closed.png",
    [UI_DRIFTWOOD] = "shared/frames/debrisdeco/Driftwood.png",
    [UI_CLIPBOARD] = "shared/frames/debrisdeco/Icon_ClipBoard.png",
    [UI_TICK] = "shared/frames/SpongebobUI/AcceptCircleBtn.png",
    [UI_CANCEL] = "shared/frames/SpongebobUI/CancelCircleBtn.png",
    [UI_ROUND] = "shared/frames/SpongebobUI/MenuButton_blank.png",
    [UI_MOVE] = "desktop/hud-move.png",
    [UI_REMOVE] = "shared/frames/SpongebobUI/ActionStrip_Stash.png",
    [UI_BUBBLE] = "shared/frames/debrisdeco/Bubble.png",
    [UI_FLOWER] = "shared/frames/SpongebobUI/LoadingScreen_Flower.png",
    /* Not present under SpongebobUI or debrisdeco; files.tsv lists the
     * 512x512 standalone copy here. */
    [UI_WOOD] = "shared/interface/GenericScreenBackground4.png",
    [UI_PLANK] = "shared/frames/SpongebobUI/ButtonPlacard.png",
    [UI_BLUE] = "shared/frames/SpongebobUI/GenericButton.png",
    [UI_GREEN] = "shared/frames/SpongebobUI/Button_Green.png",
    [UI_RED] = "shared/frames/SpongebobUI/Button_Red.png",
    [UI_COINS] = "shared/frames/debrisdeco/IconMoney_1.png",
    [UI_XP] = "shared/frames/debrisdeco/IconXP_1.png",
    [UI_JELLY] = "shared/frames/SpongebobUI/IconJellyfishJelly.png",
    [UI_NET] = "shared/frames/debrisdeco/Icon_JellyFishNet.png",
    [UI_CLARINET] = "shared/frames/debrisdeco/Icon_Clarinet.png",
    [UI_TRAP] = "desktop/jelly-trap.png",
    [UI_CASTLE] = "desktop/sand-castle.png",
    [UI_STADIUM] = "desktop/sand-stadium.png",
    [UI_KAREN] = "characters/karen/obb/portraits/Portrait_Karen.png",
    [UI_FORTUNE_TELLER] = "shared/frames/obj_portraits/FortuneTellersTent_Portrait.png",
    [UI_JENKINS] = "characters/hillbilly-fish/obb/portraits/Portrait_HillBilly.png",
    [UI_JENKINS_HAPPY] = "characters/hillbilly-fish/obb/portraits/Portrait_HillBilly_Excited.png",
    [UI_ANGLER] = "characters/angler-fish/obb/portraits/Portrait_AnglerFish.png",
    [UI_SLASHER] = "characters/slasher-mcgee/obb/portraits/PortraitSlasherMcGee.png",
    [UI_RUSTY_ON_RYE] = "shared/frames/debrisdeco/RustyOnRye.png",
    [UI_SACRED_TEXT] = "characters/spongebob/obb/portraits/Portrait_SpongeBob_SacredText.png",
    [UI_KRABS_MONEYGRUBBING] = "characters/mr-krabs/obb/portraits/mrkrabsportrait_moneygrubbing.png",
    [UI_TIMER] = "shared/frames/SpongebobUI/TimerIcon.png",
    [UI_INVENTORY] = "desktop/hud-pantry.png",
    [UI_WISH] = "shared/frames/SpongebobUI/wish_cloud.png",
    [UI_SPLASH] = "shared/interface/splash_bg.png",
    [UI_CHOOSE] = "shared/frames/SaveGameUI/title.png",
    [UI_SOUND_ON] = "shared/frames/SpongebobUI/SoundOnButton.png",
    [UI_SOUND_OFF] = "shared/frames/SpongebobUI/SoundOffButton.png",
    [UI_FOOD_MENU] = "shared/frames/SpongebobUI/FoodMenu.png",
    [UI_WISH_FOOTER] = "shared/frames/SpongebobUI/wish_list_footer.png",
    [UI_WISH_TAB] = "shared/frames/SpongebobUI/wishlisttab.png",
    [UI_WISH_FULL] = "shared/frames/SpongebobUI/wish_cloud_full.png",
    [UI_HEART] = "shared/frames/SpongebobUI/valentine_heartIcon.png",
    [UI_MEAL_FACES] = "desktop/meal-faces.png",
    [UI_NEIGHBOR_MEALS] = "desktop/neighbor-meals.png",
    [UI_PATRICK_CHEER] = "characters/patrick/obb/portraits/Portrait_Patrick.png",
    [UI_KRABS_FEAST] = "characters/mr-krabs/obb/portraits/Portrait_MrKrabs_CoveredInFood.png",
    [UI_MUSIC_ON] = "shared/frames/SpongebobUI/MusicOnButton.png",
    [UI_MUSIC_OFF] = "shared/frames/SpongebobUI/MusicOffButton.png",
    [UI_PUFFED] = "characters/mrs-puff/obb/portraits/Portrait_MrsPuff_Puffed.png",
};

static const char *const food_paths[FOOD_COUNT] = {
    [LETTUCE] = "shared/frames/debrisdeco/Ready_Lettuce.png",
    [TOMATO] = "shared/frames/debrisdeco/Ready_Tomato.png",
    [ONION] = "shared/frames/debrisdeco/onion.png",
    [PATTY] = "shared/frames/debrisdeco/Patty.png",
    [KETCHUP] = "shared/frames/debrisdeco/KetchupPacket.png",
    [BURGER] = "shared/frames/debrisdeco/KrabbyPatty.png",
    [SALAD] = "shared/frames/debrisdeco/Salad.png",
    [BUN] = "shared/frames/debrisdeco/Bun.png",
    [TOAST] = "shared/frames/debrisdeco/Toast.png",
    [JELLIED_TOAST] = "shared/frames/debrisdeco/Toast_Jam.png",
    [JELLY_PATTY] = "shared/frames/debrisdeco/JellyPatty.png",
    [APPLE] = "shared/frames/debrisdeco/Apple.png",
    [FOOD_ORANGE] = "shared/frames/debrisdeco/Orange.png",
    [APPLE_JUICE] = "shared/frames/debrisdeco/AppleJuice.png",
    [ORANGE_JUICE] = "shared/frames/debrisdeco/OrangeJuice.png",
    [CROUTONS] = "shared/frames/debrisdeco/Crutons.png",
    [SEA_SIR_SALAD] = "shared/frames/debrisdeco/CaesarSalad.png",
    [CHUM_CHUNKS] = "shared/frames/debrisdeco/ChumChunks.png",
    [CHUM_PATTY] = "shared/frames/debrisdeco/ChumPatty.png",
    [CHUM_BURGER] = "shared/frames/debrisdeco/ChumBurger.png",
    [LEMON] = "shared/frames/debrisdeco/Lemon.png",
    [FOOD_LIME] = "shared/frames/debrisdeco/Lime.png",
    [LEMONADE] = "shared/frames/debrisdeco/Lemonade.png",
    [LIMEADE] = "shared/frames/debrisdeco/Limeade.png",
    [ORANGE_NUT] = "shared/frames/debrisdeco/OrangeNutSmoothie.png",
    [CITRUS_SLURVEY] = "shared/frames/debrisdeco/CitrusSlurveySmoothie.png",
    [FOOD_KELP] = "shared/frames/debrisdeco/kelp.png",
    [KELP_SHAKE] = "desktop/kelp-shake.png",
    [SEA_SALT] = "shared/frames/debrisdeco/SeaSaltIceCream.png",
    [BANANA] = "shared/frames/debrisdeco/Banana.png",
    [BANANA_ICE] = "shared/frames/debrisdeco/BananaIceCream.png",
    [SALTY_BANANA] = "shared/frames/debrisdeco/SaltyBananaMilkshake.png",
    [POTATO] = "shared/frames/debrisdeco/potato.png",
    [KELP_FRIES] = "shared/frames/debrisdeco/KelpFries.png",
    [SPONGE_CAKE] = "shared/frames/debrisdeco/SpongeCakeSquareBake.png",
    [BANANA_BREAD] = "shared/frames/debrisdeco/BananaBananaBread.png",
    [SEA_FLOWER] = "shared/frames/debrisdeco/Flower.png",
    [CUP_CORAL] = "shared/frames/debrisdeco/CupCoralFlower.png",
    [BOUQUET] = "shared/frames/debrisdeco/FriendlyFlowerBouquet.png",
    [CAPSIZE] = "shared/frames/debrisdeco/Perfume2.png",
};

static const char *const crop_paths[FOOD_COUNT][3] = {
    [LETTUCE] = {"shared/frames/debrisdeco/Lettuce_Seeded.png", "shared/frames/debrisdeco/Lettuce_HalfGrown.png", "shared/frames/debrisdeco/Lettuce_FullGrown.png"},
    [TOMATO] = {"shared/frames/debrisdeco/Tomato_Seeded.png", "shared/frames/debrisdeco/Tomato_HalfGrown.png", "shared/frames/debrisdeco/Tomato_FullGrown.png"},
    [ONION] = {"shared/frames/debrisdeco/Onion_Seeded.png", "shared/frames/debrisdeco/Onion_HalfGrown.png", "shared/frames/debrisdeco/Onion_FullGrown.png"},
    [FOOD_KELP] = {"shared/frames/debrisdeco/Kelp_Seeded.png", "shared/frames/debrisdeco/Kelp_HalfGrown.png", "shared/frames/debrisdeco/Kelp_FullGrown.png"},
    [POTATO] = {"shared/frames/debrisdeco/Potato_Seeded.png", "shared/frames/debrisdeco/Potato_HalfGrown.png", "shared/frames/debrisdeco/Potato_FullGrown.png"},
};

static const char *const people_paths[RESIDENT_COUNT] = {
    [KRABS] = "characters/mr-krabs/obb/portraits/Portrait_MrKrabs.png",
    [SPONGEBOB] = "characters/spongebob/obb/portraits/Portrait_SpongeBob.png",
    [DAVE] = "characters/dave/obb/portraits/Portrait_Dave.png",
    [PATRICK] = "characters/patrick/obb/portraits/Portrait_Patrick_Neutral.png",
    [SQUIDWARD] = "characters/squidward/obb/portraits/Squidward_Annoyed.png",
    [SANDY] = "characters/sandy/obb/portraits/Portrait_Sandy.png",
    [JUDY] = "characters/judy/obb/portraits/Portrait_Judy.png",
    [HARRY] = "characters/harry/obb/portraits/Portrait_Harry.png",
    [PLANKTON] = "characters/plankton/obb/portraits/Portrait_Plankton_Neutral.png",
    [LARRY] = "characters/larry/obb/portraits/Portrait_Larry.png",
    [PUFF] = "characters/mrs-puff/obb/portraits/Portrait_MrsPuff.png",
    [BOT_RED] = "characters/toasterbot-red/portraits/Portrait_RobotMinion_Red.png",
    [BOT_GREEN] = "characters/toasterbot-green/portraits/Portrait_RobotMinion_Green.png",
    [BOT_BLUE] = "characters/toasterbot-blue/portraits/Portrait_RobotMinion_Blue.png",
    [OFFICER_TALL] = "desktop/officer-sage-portrait.png",
    [OFFICER_SHORT] = "desktop/officer-coral-portrait.png",
    [NEPTUNE] = "characters/king-neptune/obb/portraits/Portrait_Neptune.png",
    [PEARL] = "characters/pearl/obb/portraits/Portrait_PearlKrabs.png",
    [GENE] = "characters/gene/obb/portraits/Portrait_GeneScallops.png",
    [MAN_RAY] = "characters/man-ray/obb/portraits/Portrait_ManRay.png",
    [FRANK] = "characters/frank/obb/portraits/Portrait_Frank.png",
    [MARTHA] = "characters/martha/obb/portraits/Portrait_Martha.png",
    [TOMMY] = "characters/tommy/obb/portraits/Portrait_Tommy.png",
    [BILL] = "characters/bill/obb/portraits/Portrait_Bill.png",
    [SQUILLIAM] = "characters/squilliam/obb/portraits/Portrait_Squilliam.png"
};

enum { SHEET_COLUMNS = SQUIDWARD + 1 };
static const char *const face_paths[RESIDENT_COUNT][FACE_COUNT-1] = {
    [SANDY] = {
        [FACE_HAPPY-1] = "characters/sandy/obb/portraits/Portrait_Sandy_Happy.png",
        [FACE_CURIOUS-1] = "characters/sandy/obb/portraits/Portrait_Sandy_Determined.png",
        [FACE_ANNOYED-1] = "characters/sandy/obb/portraits/Portrait_Sandy_Angry.png",
    },
    [JUDY] = {
        [FACE_HAPPY-1] = "characters/judy/obb/portraits/Portrait_Judy_VeryHappy.png",
        [FACE_CURIOUS-1] = "characters/judy/obb/portraits/Portrait_Judy_Sad.png",
        [FACE_ANNOYED-1] = "characters/judy/obb/portraits/Portrait_Judy_Mad.png",
    },
    [PLANKTON] = {
        [FACE_HAPPY-1] = "characters/plankton/obb/portraits/Portrait_Plankton_Energized.png",
        [FACE_CURIOUS-1] = "characters/plankton/obb/portraits/Portrait_Plankton_Baffled.png",
        [FACE_ANNOYED-1] = "characters/plankton/obb/portraits/Portrait_Plankton_Angry.png",
    },
    [GENE] = {
        [FACE_HAPPY-1] = "characters/gene/obb/portraits/GeneScallops_Jovial.png",
        [FACE_ANNOYED-1] = "characters/gene/obb/portraits/GeneScallops_Cross.png",
    },
    [BILL] = {
        [FACE_HAPPY-1] = "characters/bill/obb/portraits/Portrait_Bill_VeryHappy.png",
        [FACE_ANNOYED-1] = "characters/bill/obb/portraits/Portrait_Bill_Mad.png",
    },
    [SQUILLIAM] = {
        [FACE_HAPPY-1] = "characters/squilliam/obb/portraits/Portrait_Squilliam_Smug.png",
        [FACE_CURIOUS-1] = "characters/squilliam/obb/portraits/Portrait_Squilliam_Concerned.png",
        [FACE_ANNOYED-1] = "characters/squilliam/obb/portraits/Portrait_Squilliam_Concerned.png",
    },
};

typedef struct {
    int uploaded;
    int missing; /* Files absent or undecodable. */
    int failed;  /* Bad paths or GPU/CPU allocation failures. */
} LoadReport;

/* Rejects absent, absolute or parent-relative paths from data tables. */
static bool safe_relative(const char *rel)
{
    if (rel == NULL || rel[0] == '\0' || rel[0] == '/' || rel[0] == '\\') return false;
    if (strchr(rel, ':') != NULL) return false; /* Windows drive or stream. */
    for (const char *p = rel; *p != '\0';) {
        size_t n = strcspn(p, "/\\");
        if (n == 2 && p[0] == '.' && p[1] == '.') return false;
        p += n;
        if (*p != '\0') p++;
    }
    return true;
}

static bool build_path(char *out, const char *prefix, const char *rel)
{
    const char *base = GetApplicationDirectory();
    if (base == NULL) base = "";
    int n = snprintf(out, PATH_MAX_LEN, "%s%s%s", base, prefix, rel);
    return n > 0 && n < PATH_MAX_LEN;
}

/* Fills RGB of fully transparent texels from the nearest opaque texel
 * (multi-source BFS, 4-connected). Alpha is untouched, so masks stay exact. */
static bool bleed_alpha(Image *img)
{
    int w = img->width, h = img->height;
    size_t count = (size_t)w * (size_t)h;
    unsigned char *px = img->data;
    int *queue = malloc(count * sizeof *queue);
    unsigned char *known = calloc(count, 1);
    if (queue == NULL || known == NULL) {
        free(queue);
        free(known);
        return false;
    }
    size_t head = 0, tail = 0;
    for (size_t i = 0; i < count; i++) {
        if (px[i * 4 + 3] != 0) {
            known[i] = 1;
            queue[tail++] = (int)i;
        }
    }
    if (tail == 0 || tail == count) {
        free(queue);
        free(known);
        return true;
    }
    while (head < tail) {
        int i = queue[head++];
        int x = i % w, y = i / w;
        const int nx[4] = { x - 1, x + 1, x, x };
        const int ny[4] = { y, y, y - 1, y + 1 };
        for (int k = 0; k < 4; k++) {
            if (nx[k] < 0 || ny[k] < 0 || nx[k] >= w || ny[k] >= h) continue;
            int j = ny[k] * w + nx[k];
            if (known[j]) continue;
            known[j] = 1;
            memcpy(&px[(size_t)j * 4], &px[(size_t)i * 4], 3);
            queue[tail++] = j;
        }
    }
    free(queue);
    free(known);
    return true;
}

/* Loads one PNG as a prepared RGBA8 image. Returns a zeroed Image on failure. */
static Image load_image(const char *rel, LoadReport *report)
{
    Image none = { 0 };
    char path[PATH_MAX_LEN];
    if (!safe_relative(rel) || !build_path(path, strncmp(rel, "desktop/", 8) ? ART_ROOT : "assets/", rel)) {
        TraceLog(LOG_WARNING, "ART: Invalid resource path: %s", rel ? rel : "(null)");
        report->failed++;
        return none;
    }
    if (!FileExists(path)) {
        TraceLog(LOG_WARNING, "ART: Missing resource: %s", path);
        report->missing++;
        return none;
    }
    Image img = LoadImage(path);
    if (!IsImageValid(img)) {
        TraceLog(LOG_WARNING, "ART: Unreadable image: %s", path);
        UnloadImage(img);
        report->missing++;
        return none;
    }
    // Discard four stray columns from the adjacent atlas frame, trimming
    // both sides evenly so the packet stays centered.
    if (strcmp(rel, food_paths[KETCHUP]) == 0 && img.width == 128 && img.height == 128)
        ImageCrop(&img, (Rectangle){4,0,120,128});
    ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    // The decoration sheet packs two loose pipe parts in the empty
    // corners of the mill. Keep only the assembled machine on the map.
    if (rel == catalog[CHUMINATOR].path && img.width == 256 && img.height == 256 && img.data) {
        Color *pixels = img.data;
        for (int y = 0; y < 56; ++y)
            for (int x = 0; x < 71; ++x) pixels[y*256+x] = BLANK;
        for (int y = 210; y < 256; ++y)
            for (int x = 209; x < 256; ++x) pixels[y*256+x] = BLANK;
        ImageCrop(&img,(Rectangle){0,19,256,223});
    }
    // Match the boots and helmet to Sandy's wider, outstretched poses.
    if (rel == people_paths[SANDY]) ImageResizeCanvas(&img,192,256,16,0,BLANK);
    if (rel == face_paths[SANDY][FACE_ANNOYED-1]) ImageResizeCanvas(&img,144,256,0,0,BLANK);
    if (img.format != PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 || img.data == NULL ||
        !bleed_alpha(&img)) {
        TraceLog(LOG_WARNING, "ART: Could not prepare RGBA8 image: %s", path);
        UnloadImage(img);
        report->failed++;
        return none;
    }
    return img;
}

static bool upload(Texture2D *out, const Image *img, bool terrain, const char *rel,
                   LoadReport *report)
{
    Texture2D tex = LoadTextureFromImage(*img);
    if (!IsTextureValid(tex)) {
        TraceLog(LOG_WARNING, "ART: GPU upload failed: %s", rel);
        report->failed++;
        return false;
    }
    GenTextureMipmaps(&tex);
    SetTextureFilter(tex, tex.mipmaps > 1 ? TEXTURE_FILTER_TRILINEAR : TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(tex, TEXTURE_WRAP_CLAMP);
    if (tex.mipmaps > 1) {
        rlTextureParameters(tex.id, RL_TEXTURE_MIPMAP_BIAS_RATIO, LOD_BIAS_PERCENT);
        if (terrain)
            rlTextureParameters(tex.id, RL_TEXTURE_FILTER_ANISOTROPIC, TERRAIN_ANISOTROPY);
    }
    *out = tex;
    report->uploaded++;
    return true;
}

/* Loads a texture; the CPU copy is released unless mask is non-NULL. */
static void load_texture(Texture2D *out, Image *mask, const char *rel, bool terrain,
                         LoadReport *report)
{
    Image img = load_image(rel, report);
    if (img.data == NULL) return;
    if (!upload(out, &img, terrain, rel, report) || mask == NULL) {
        UnloadImage(img);
        return;
    }
    *mask = img;
}

// Rear elevations occupy 512px cells, fitted to the same proportions as
// the corresponding front frames. Cut them apart before generating mipmaps.
static void load_rear_views(Art *art, LoadReport *report)
{
    const char *path = "desktop/rear-views.png";
    Image sheet = load_image(path,report);
    if (!sheet.data) return;
    enum { SIDE = 512, COLUMNS = 6 };
    if (sheet.width != COLUMNS*SIDE || sheet.height != 6*SIDE) {
        TraceLog(LOG_WARNING,"ART: Unexpected rear elevation sheet dimensions");
        ++report->failed;
        UnloadImage(sheet);
        return;
    }
    static const int buildings[] = {
        PINEAPPLE, MOAI, ROCK_HOME, TREEDOME, ANCHOR_HOME, PUFF_HOME,
        CONE_HOME, TOWER_HOME, KRUSTY_KRAB, SEED_SHOP, BAKERY, CHUM_BUCKET,
        FLOWER_SHOP, JUICE_BAR, ICE_CREAM, MARKET, BOATING_SCHOOL, LIGHTHOUSE,
        HOSPITAL, POLICE_STATION, GYM, CINEMA, JAIL, MUSEUM,
        BUBBLE_STAND, DAVE_HOME, NET_STORE, JUDY_HOME, HARRY_HOME, WISHING_WELL,
        WORKSHOP, LIFEGUARD_TOWER, CHUMINATOR
    };
    static const int sites[] = {SITE_TRAP,SITE_CASTLE,SITE_STADIUM};
    enum { TOWN_FRAMES = sizeof buildings / sizeof *buildings };
    _Static_assert(TOWN_FRAMES + sizeof sites / sizeof *sites == 36, "Check rear elevation atlas");
    // The original atlas is full. Later buildings supply a matching rear file.
    static const struct { int kind; const char *path; } extra[] = {
        {JENKINS_HOME,"desktop/jenkins-house-rear.png"},
        {ANGLER_HOME,"desktop/angler-house-rear.png"},
        {SLASHER_HOME,"desktop/slasher-house-rear.png"},
        {FORTUNE_TENT,"desktop/fortune-tent-rear.png"},
        {CLOCK_TOWER,"desktop/clock-tower-rear.png"},
        {KELPSHAKE,"desktop/kelpshake-rear.png"},
        {CIVILIAN_HOME,"desktop/civilian-house-rear.png"},
        {CIVILIAN_TOWER,"desktop/civilian-tower-rear.png"},
        {CIVILIAN_BEND,"desktop/civilian-bend-rear.png"},
        {CIVILIAN_TERRACE,"desktop/civilian-terrace-rear.png"},
        {CIVILIAN_PIER,"desktop/civilian-pier-rear.png"},
        {FRANK_HOME,"desktop/frank-house-rear.png"},
        {MARTHA_HOME,"desktop/martha-house-rear.png"},
        {TOMMY_HOME,"desktop/tommy-house-rear.png"},
        {BILL_HOME,"desktop/bill-house-rear.png"},
        {RIB_EYE,"desktop/rib-eye-rear.png"},
        {HAUNTED_HOUSE,"desktop/haunted-house-rear.png"},
        {SPOOKY_HOUSE,"desktop/spooky-fish-house-rear.png"},
        {HAUNTED_FISH_HOUSE,"desktop/haunted-fish-house-rear.png"},
        {HAUNTED_OUTHOUSE,"desktop/haunted-outhouse-rear.png"}
    };
    for (int i = 0; i < 36+(int)(sizeof extra/sizeof *extra); ++i) {
        bool separate = i >= 36;
        bool site = !separate && i >= TOWN_FRAMES;
        int k = separate ? extra[i-36].kind : site ? sites[i-TOWN_FRAMES] : buildings[i];
        Texture2D front = site ? art->ui[UI_TRAP+i-TOWN_FRAMES] : art->objects[k];
        int span = front.width > front.height ? front.width : front.height;
        if (!span) continue; // Missing front already reported.
        Rectangle box = {(i%COLUMNS)*SIDE,(i/COLUMNS)*SIDE,
                         (SIDE*front.width+span/2)/span,(SIDE*front.height+span/2)/span};
        const char *source = separate ? extra[i-36].path : path;
        Image frame = separate ? load_image(source,report) : ImageFromImage(sheet,box);
        if (!frame.data) {
            ++report->failed;
            continue;
        }
        if (site) {
            art->site_rear_masks[k] = frame;
            upload(&art->site_rear[k],&frame,false,path,report);
            continue;
        }
        art->rear_masks[k] = frame;
        upload(&art->rear[k],&frame,false,source,report);
        if (k == CLOCK_TOWER) {
            Image reverse = facing_image(k,frame);
            if (reverse.data) upload(&art->tower_rear_reverse,&reverse,false,source,report);
            else ++report->failed;
            UnloadImage(reverse);
        }
        if (k == ROCK_HOME && art->lifted_rock_mask.data) {
            // Both elevations share the dome outline below the weather vane.
            // Keep the new vane and markings, but use the rounded underside
            // instead of lifting a second copy of the scalloped sand rim.
            Image lift = ImageCopy(art->lifted_rock_mask);
            if (!lift.data) { ++report->failed; continue; }
            ImageResize(&lift,frame.width,frame.height);
            if (!lift.data) { ++report->failed; continue; }
            memcpy(lift.data,frame.data,(size_t)frame.width*(frame.height*2/3)*sizeof(Color));
            art->lifted_rear_mask = lift;
            upload(&art->lifted_rear,&lift,false,path,report);
        }
        Image cast = shadow_mask(k,k == ROCK_HOME ? art->lifted_rear_mask : frame);
        if (cast.data) {
            upload(&art->rear_shadow[k],&cast,false,source,report);
            UnloadImage(cast);
        }
        Image glass = rear_light_mask(k,frame);
        if (glass.data) {
            upload(&art->rear_glass[k],&glass,false,source,report);
            UnloadImage(glass);
        }
    }
    UnloadImage(sheet);
}

static void load_grill(Art *art, LoadReport *report)
{
    const char *path = "characters/mr-krabs/frames/building/KrustyKrab_producing.png";
    Image sheet = load_image(path,report);
    if (!sheet.data) return;
    if (sheet.width != 1368 || sheet.height != 1114) {
        TraceLog(LOG_WARNING,"ART: Unexpected production sheet size: %s",path);
        ++report->failed;
        UnloadImage(sheet);
        return;
    }
    // building.json: half the untrimmed sourceSize gives the stride.
    // The supplied trimmed sheet starts at the idle silhouette on both axes.
    for (int i = 0; i < 4; ++i) {
        Rectangle box = {(i%2)*686,(i/2)*568,682,546};
        Image frame = ImageFromImage(sheet,box);
        Image reverse = facing_image(KRUSTY_KRAB,frame);
        if (frame.data && reverse.data) {
            upload(&art->grill[i][0],&frame,false,path,report);
            upload(&art->grill[i][1],&reverse,false,path,report);
        } else ++report->failed;
        UnloadImage(reverse);
        UnloadImage(frame);
    }
    UnloadImage(sheet);
}

// Separate the padded columns once so all expressions use the walker's same
// normalized mesh, without mipmaps picking up the next pose.
static void load_expressions(Art *art, LoadReport *report)
{
    const char *path = "desktop/moods.png";
    Image sheet = load_image(path,report);
    if (!sheet.data) return;
    if (sheet.width != SHEET_COLUMNS * 144 || sheet.height != (FACE_COUNT-1)*272) {
        TraceLog(LOG_WARNING,"ART: Unexpected expression sheet dimensions");
        report->failed++;
    } else {
        for (int i = 0; i < SHEET_COLUMNS; ++i) {
            for (int j = 0; j < FACE_COUNT-1; ++j) {
                Image face = ImageFromImage(sheet,(Rectangle){8+144*i,8+272*j,128,256});
                if (!face.data) report->failed++;
                else upload(&art->expressions[i][j],&face,false,path,report);
                UnloadImage(face);
            }
        }
    }
    UnloadImage(sheet);
    for (int i = SHEET_COLUMNS; i < RESIDENT_COUNT; ++i) {
        for (int j = 0; j < FACE_COUNT-1; ++j) {
            const char *face = face_paths[i][j];
            if (face) load_texture(&art->expressions[i][j],NULL,face,false,report);
            else art->expressions[i][j] = art->people[i]; // Harry, for one, has a single full figure.
        }
    }
}

static void free_texture(Texture2D *tex)
{
    if (tex->id != 0) UnloadTexture(*tex);
    *tex = (Texture2D){ 0 };
}

// The supplied RobotMinion materials use Custom/AlphaColoring: only the
// casing is marked with alpha < .95. The chassis and magnet retain their
// painted colors. Bake the three materials once, before mip generation.
static void load_bot_skins(Cast *cast, LoadReport *report)
{
    const char *path = "shared/obb/shared-models/RobotMinion.png";
    static const Color paint[] = {{255,0,0,255},{0,255,33,255},{0,128,255,255}};
    Image sheet = load_image(path,report);
    if (!sheet.data) return;
    for (int who = BOT_RED; who <= BOT_BLUE; ++who) {
        Image skin = ImageCopy(sheet);
        if (!skin.data) { ++report->failed; break; }
        Color *pixels = skin.data;
        for (int i = 0; i < skin.width*skin.height; ++i) {
            Color c = pixels[i];
            if (c.a < 3 || c.a >= 243) continue;
            c.a = (unsigned char)((c.a*100+47)/95);
            pixels[i] = ColorTint(c,paint[who-BOT_RED]);
        }
        upload(&cast->skin[who],&skin,false,path,report);
        UnloadImage(skin);
    }
    UnloadImage(sheet);
}

static void load_officers(Cast *cast, LoadReport *report)
{
    const char *path = "characters/police-fish/obb/parts/PoliceFish_S.png";
    Image sheet = load_image(path,report);
    if (!sheet.data) return;
    for (int who = OFFICER_TALL; who <= OFFICER_SHORT; ++who) {
        Image skin = ImageCopy(sheet);
        if (!skin.data) { ++report->failed; break; }
        Color *pixels = skin.data;
        for (int i = 0; i < skin.width*skin.height; ++i) {
            Color c = pixels[i];
            // Only the olive arms and fins; retain the shirt, badge and boots.
            if (c.g < c.r*.92f || c.b > c.g*.86f || c.r < c.g*.72f) continue;
            pixels[i] = who == OFFICER_TALL ? (Color){c.g*.72f,c.g*.91f,c.g*.73f,c.a} :
                                              (Color){c.g,c.g*.56f,c.g*.29f,c.a};
        }
        upload(&cast->skin[who],&skin,false,path,report);
        UnloadImage(skin);
        const char *heads = who == OFFICER_TALL ? "desktop/officer-sage.png" : "desktop/officer-coral.png";
        load_texture(&cast->officer_heads[who-OFFICER_TALL],NULL,heads,false,report);
    }
    UnloadImage(sheet);
}

static void load_cast(Art *art, LoadReport *report)
{
    static const char *const skins[RESIDENT_COUNT] = {
        [KRABS] = "characters/mr-krabs/obb/parts/MrKrabs_Body_S.png",
        [SPONGEBOB] = "characters/spongebob/obb/parts/SpongeBob_Body.png",
        [PATRICK] = "characters/patrick/obb/parts/Patrick_S.png",
        [SQUIDWARD] = "characters/squidward/obb/parts/Squidward_S.png",
        [SANDY] = "characters/sandy/parts/Sandy_S.png",
        [DAVE] = "shared/obb/shared-models/Green_Male_Average.png",
        [JUDY] = "shared/obb/shared-models/Pink_Female_Average.png",
        [HARRY] = "shared/obb/shared-models/Blue_Male_Average.png",
        [PLANKTON] = "characters/plankton/obb/parts/Plankton_S.png",
        [LARRY] = "characters/larry/obb/parts/LarrytheLobster_Body.png",
        [PUFF] = "characters/mrs-puff/obb/parts/MrsPuff_Body.png",
        [NEPTUNE] = "characters/king-neptune/obb/parts/KingNeptune_Body.png",
        [PEARL] = "characters/pearl/obb/parts/PearlKrabs_S.png",
        [GENE] = "characters/gene/obb/parts/GeneScallops_Body.png",
        [MAN_RAY] = "characters/man-ray/obb/parts/ManRay_Body.png",
        [FRANK] = "shared/obb/shared-models/Blue_Male_Minnow.png",
        [MARTHA] = "shared/obb/shared-models/Green_Female_Average.png",
        [TOMMY] = "shared/obb/shared-models/Turquoise_Male_Average.png",
        [BILL] = "shared/obb/shared-models/Orange_Male_Anchovy.png",
        [SQUILLIAM] = "characters/squilliam/obb/parts/Squilliam_S.png"
    };
    Cast *cast = art->cast = calloc(1,sizeof *cast);
    if (!cast || !cast_init(cast)) {
        ++report->failed;
        return;
    }
    Image pearl = {0};
    for (int i = 0; i < RESIDENT_COUNT; ++i)
        if (!is_bot(i) && !is_officer(i))
            load_texture(&cast->skin[i],i == PEARL ? &pearl : NULL,skins[i],false,report);
    if (pearl.data && pearl.width == 256 && pearl.height == 256) {
        // The mesh reverses the P. Reflect just the initial, narrowing the
        // last four rows to stay inside the curved edge of the waistband.
        for (int y = 220; y < 244; ++y) {
            Color *row = (Color *)pearl.data + y*pearl.width;
            for (int x = y < 240 ? 54 : 58; x < 62; ++x) {
                Color swap = row[x];
                row[x] = row[123-x];
                row[123-x] = swap;
            }
        }
        upload(&cast->pearl_reverse,&pearl,false,skins[PEARL],report);
    } else if (pearl.data) ++report->failed;
    UnloadImage(pearl);
    load_bot_skins(cast,report);
    load_officers(cast,report);
    load_texture(&cast->gary_skin,NULL,"characters/gary/obb/parts/Gary_Body.png",false,report);
    load_texture(&art->gary_portrait,NULL,"characters/gary/portraits/Gary_Portrait.png",false,report);
    load_texture(&cast->stan_skin,NULL,"characters/stan/obb/parts/ChristmasStan.png",false,report);
    load_texture(&art->stan_portrait,NULL,"characters/stan/obb/portraits/StanPortrait.png",false,report);
    load_texture(&art->stan_figure,NULL,"characters/stan/obb/portraits/Stan_Dialog_Origin.png",false,report);
    load_texture(&art->flake,NULL,"shared/effects/FX_snow_flake.png",false,report);
    load_texture(&cast->shooter_skin,NULL,"shared/obb/events/XmasListShooter.png",false,report);
    // The posed shooter is the picture of its kind from here on. The cast owns it.
    free_texture(&art->objects[BOTTLE_SHOOTER]);
    art->objects[BOTTLE_SHOOTER] = cast->shooter_sheet.texture;
    load_texture(&cast->gloves,NULL,"characters/sandy/props/Sandy_Prop.png",false,report);
    load_texture(&cast->wand,NULL,"characters/spongebob/obb/props/Spongebob_T3.png",false,report);
    load_texture(&cast->money,NULL,"characters/mr-krabs/obb/props/MrKrabs_Prop.png",false,report);
    load_texture(&cast->camera,NULL,"desktop/sightseeing-camera.png",false,report);
    load_texture(&cast->bun,NULL,"desktop/fresh-bun.png",false,report);
    load_texture(&cast->presents[0],NULL,"desktop/held-bouquet.png",false,report);
    load_texture(&cast->presents[1],NULL,"desktop/held-perfume.png",false,report);
    load_texture(&cast->headguard,NULL,"desktop/karate-headguard.png",false,report);
    load_texture(&cast->clarinet,NULL,"characters/squidward/obb/props/Squidward_T.png",false,report);
    load_texture(&cast->ride_skin[FERRIS_WHEEL],NULL,"shared/obb/decorations/FerrisWheel_Bare.png",false,report);
    load_texture(&cast->ride_skin[ROLLERCOASTER],NULL,"shared/obb/decorations/Rollercoaster_Bare.png",false,report);
    // The library has no icon of Squilliam's mirror. Cut one from the prop.
    const char *glass = "characters/squilliam/obb/props/Squilliam_T.png";
    Image mirror = load_image(glass,report);
    if (mirror.data && mirror.width == 256 && mirror.height == 256) {
        upload(&cast->mirror,&mirror,false,glass,report);
        ImageCrop(&mirror,(Rectangle){134,8,110,110});
        upload(&art->mirror,&mirror,false,glass,report);
    } else if (mirror.data) ++report->failed;
    UnloadImage(mirror);
    static const char *const guests[H_GUESTS] = {
        [HAUNT_RUSTY] = "characters/rusty-rickets/parts/RustyRickets_Bare.png",
        [HAUNT_CASPER] = "characters/evil-casper-ghost/parts/EvilCasperGhost_Bare.png",
        [HAUNT_CYCLOPS] = "characters/cyclops-ghost/parts/CyclopsGhost_Bare.png",
        [HAUNT_GARGOYLE] = "characters/gargoyle-ghost/parts/GargoyleGhost_Bare.png",
        [HAUNT_GODZILLA] = "characters/godzilla-ghost/parts/GodzillaGhost_Bare.png",
        [HAUNT_GOOBER] = "characters/goober-ghost/parts/GooberGhost_Bare.png",
        [H_JENKINS_GUEST] = "characters/hillbilly-fish/parts/HillBilly_Bare.png",
        [H_ANGLER_GUEST] = "characters/angler-fish/parts/AnglerFish_Bare.png",
        [H_SLASHER_GUEST] = "characters/slasher-mcgee/parts/SlasherMcGee_Bare.png"
    };
    for (int i = 0; i < H_GUESTS; ++i) {
        Image img = {0};
        load_texture(&cast->haunt_skin[i],&img,guests[i],false,report);
        if (!img.data) continue;
        size_t count = (size_t)img.width*img.height;
        const Color *pixels = img.data;
        unsigned char *bits = cast->haunt_mask[i] = calloc((count+7)/8,1);
        if (!bits) ++report->failed;
        else for (size_t j = 0; j < count; ++j)
            if (pixels[j].a >= 118) bits[j/8] |= 1u << (j%8); // Same .46 cutoff as the rig shader.
        UnloadImage(img);
    }
    // The catalog has no Portrait_EvilCasperGhost_Angry. Keep his expression
    // independent of whether the street is visible during the scene.
    cast->casper_portrait = LoadRenderTexture(384,384);
    if (IsRenderTextureValid(cast->casper_portrait) && cast->haunt_skin[HAUNT_CASPER].id) {
        RigMatrix pose[48];
        const RigData *ghost = &cast->haunts[HAUNT_CASPER];
        rig_sample(ghost,2,0,pose);
        pose_sheet(ghost,pose,cast->haunt_skin[HAUNT_CASPER],cast->cutout,cast->casper_portrait,
                   (Vector2){192,360},(Vector2){50,-50});
        SetTextureFilter(cast->casper_portrait.texture,TEXTURE_FILTER_BILINEAR);
    } else ++report->failed;
    load_texture(&art->rusty_portrait,NULL,"characters/rusty-rickets/obb/portraits/Portrait_RustyRickets.png",false,report);
    const char *prop = "characters/plankton/obb/props/Plankton_props.png";
    Image drum = load_image(prop,report);
    if (drum.data && drum.width == 256 && drum.height == 256) {
        upload(&cast->drum,&drum,false,prop,report);
        // The original prop faces left. Reflect just the painted CB badge
        // for its counterpart; keep the rim, strap and sticks on their UVs.
        Color *pixels = drum.data;
        for (int y = 179; y < 220; ++y) {
            Color *row = pixels + y*drum.width;
            for (int x = 6; x < 36; ++x) {
                int other = 71-x;
                if (row[x].r <= row[x].b && row[other].r <= row[other].b) continue;
                Color swap = row[x];
                row[x] = row[other];
                row[other] = swap;
            }
        }
        upload(&cast->drum_reverse,&drum,false,prop,report);
    } else if (drum.data) ++report->failed;
    UnloadImage(drum);
}

static bool font_loaded(Font font)
{
    return font.texture.id != 0 && font.texture.id != GetFontDefault().texture.id;
}

static void load_font(Font *out, const char *file, int size, LoadReport *report)
{
    // English interface plus punctuation. Lilita One's vertical bar extends
    // beyond the glyph atlas at this size and isn't used in the menus.
    int codepoints[128];
    int n = 0;
    for (int c = 32; c <= 126; c++)
        if (c != '|') codepoints[n++] = c;
    codepoints[n++] = 0x00d7;
    codepoints[n++] = 0x00b0;
    codepoints[n++] = 0x00e9;
    codepoints[n++] = 0x2013;
    codepoints[n++] = 0x2014;
    codepoints[n++] = 0x2019;
    codepoints[n++] = 0x201c;
    codepoints[n++] = 0x201d;
    codepoints[n++] = 0x2026;

    char path[PATH_MAX_LEN];
    if (!build_path(path, FONT_DIR, file)) {
        TraceLog(LOG_WARNING, "ART: Invalid font path: %s", file);
        report->failed++;
        return;
    }
    if (!FileExists(path)) {
        TraceLog(LOG_WARNING, "ART: Missing font: %s", path);
        report->missing++;
        return;
    }
    Font font = LoadFontEx(path, size, codepoints, n);
    if (!IsFontValid(font) || !font_loaded(font)) {
        TraceLog(LOG_WARNING, "ART: Unreadable font: %s", path);
        if (font_loaded(font)) UnloadFont(font);
        report->missing++;
        return;
    }
    GenTextureMipmaps(&font.texture);
    SetTextureFilter(font.texture,
                     font.texture.mipmaps > 1 ? TEXTURE_FILTER_TRILINEAR : TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(font.texture, TEXTURE_WRAP_CLAMP);
    *out = font;
}

bool art_load(Art *art)
{
    if (art == NULL) return false;
    memset(art, 0, sizeof *art);
    if (!IsWindowReady()) {
        TraceLog(LOG_WARNING, "ART: art_load needs an open window and GL context");
        return false;
    }

    LoadReport report = { 0 };
    char rel[64];

    Image icon = load_image("desktop/bikini-bottom.png", &report);
    if (icon.data) {
        SetWindowIcon(icon);
        UnloadImage(icon);
    }

    load_texture(&art->sand, NULL, "shared/frames/terrainsheet/sand.png", true, &report);
    load_texture(&art->outskirts, NULL, "shared/frames/terrainsheet/disabled_terrainXX.png", true, &report);
    load_texture(&art->edge, NULL, "shared/frames/terrainsheet/disabled_terrainXL.png", true, &report);
    load_texture(&art->corner, NULL, "shared/frames/terrainsheet/disabled_terrainUL.png", true, &report);
    for (int i = 0; i < 16; i++) {
        snprintf(rel, sizeof rel, "shared/frames/terrainsheet/path%d.png", i);
        load_texture(&art->path[i], NULL, rel, true, &report);
    }
    static const char *const planks[BOARDWALK_TILES] = {
        "sand", "sand2", "interior", "interior2", "water",
        "sand_dark", "sand2_dark", "interior_dark", "interior2_dark", "water_dark",
        "edge_corner", "edge_plain", "edge_post", "edge_post_sand"
    };
    for (int i = 0; i < BOARDWALK_TILES; ++i) {
        snprintf(rel, sizeof rel, "shared/frames/terrainsheet/boardwalk_%s.png", planks[i]);
        load_texture(&art->boardwalk[i], NULL, rel, true, &report);
    }
    Image spill = spill_gradient();
    if (spill.data) {
        upload(&art->spill,&spill,false,"ambient falloff",&report);
        UnloadImage(spill);
    } else ++report.failed;
    load_texture(&art->lifted_rock,&art->lifted_rock_mask,"desktop/patrick-rock-lift.png",false,&report);
    load_texture(&art->rock_sand,NULL,"desktop/patrick-rock-sand.png",false,&report);
    load_texture(&art->builder,NULL,"desktop/patrick-builder.png",false,&report);
    load_texture(&art->barbell,NULL,"desktop/contest-barbell.png",false,&report);
    load_texture(&art->bathers[0],NULL,"characters/sophie/portraits/Portrait_Sophie.png",false,&report);
    load_texture(&art->bathers[1],NULL,"characters/tyler/portraits/Portrait_Tyler.png",false,&report);
    load_texture(&art->bathers[2],NULL,"characters/martha/portraits/Portrait_Martha.png",false,&report);
    load_texture(&art->ticki_shore,NULL,"desktop/ticki-shore.png",true,&report);
    load_texture(&art->grove,NULL,"desktop/music-grove.png",false,&report);
    load_texture(&art->tikis,&art->tiki_masks,"desktop/tikis.png",false,&report);
    load_texture(&art->canoe,NULL,"desktop/ticki-canoe.png",false,&report);
    load_texture(&art->paddler,NULL,"desktop/ticki-paddler.png",false,&report);
    load_grill(art,&report);
    load_texture(&art->marquee,&art->marquee_mask,"desktop/grill-marquee.png",false,&report);
    if (art->marquee.width != 1364 || art->marquee.height != 1092) ++report.failed;
    load_texture(&art->garden_closed,NULL,"shared/frames/debrisdeco/GardenPlot_PreOpen.png",false,&report);
    static const char *const growing[TREE_TYPES] = {
        "shared/frames/debrisdeco/AppleTree_Unfruited.png",
        "shared/frames/debrisdeco/OrangeTree_Unfruited.png",
        "shared/frames/debrisdeco/LemonTree_Unfruited.png",
        "shared/frames/debrisdeco/LimeTree_Unfruited.png"
    };
    for (int i = 0; i < TREE_TYPES; ++i)
        load_texture(&art->growing[i],&art->growing_masks[i],growing[i],false,&report);
    for (int k = 0; k < KIND_COUNT; k++) {
        load_texture(&art->objects[k], &art->masks[k], catalog[k].path, false, &report);
        if (catalog_flippable(k) && art->masks[k].data) {
            Image reverse = facing_image(k,art->masks[k]);
            if (reverse.data) {
                upload(&art->reverse[k],&reverse,false,catalog[k].path,&report);
                UnloadImage(reverse);
            }
        }
        Image cast = shadow_mask(k,k == ROCK_HOME ? art->lifted_rock_mask : art->masks[k]);
        if (cast.data) {
            upload(&art->shadow[k],&cast,false,catalog[k].path,&report);
            UnloadImage(cast);
        }
        Image glass = light_mask(k,art->masks[k]);
        if (glass.data) {
            upload(&art->glass[k],&glass,false,catalog[k].path,&report);
            UnloadImage(glass);
        }
    }
    for (int i = 0; i < UI_COUNT; i++) {
        Image *mask = i >= UI_TRAP && i <= UI_STADIUM ? &art->venue_masks[i-UI_TRAP] : NULL;
        load_texture(&art->ui[i], mask, ui_paths[i], false, &report);
        if (i == UI_STADIUM && mask->data) {
            Image reverse = facing_image(SIGNAGE_STADIUM,*mask);
            if (reverse.data) {
                upload(&art->stadium_reverse,&reverse,false,ui_paths[i],&report);
                UnloadImage(reverse);
            } else ++report.failed;
        }
    }
    load_rear_views(art,&report);
    for (int i = 0; i < FOOD_COUNT; ++i)
        load_texture(&art->food[i], NULL, food_paths[i], false, &report);
    for (int i = 0; i < RESIDENT_COUNT; ++i)
        load_texture(&art->people[i], NULL, people_paths[i], false, &report);
    load_expressions(art,&report);
    load_cast(art,&report);
    for (int i = 0; i < FOOD_COUNT; ++i) {
        if (recipes[i].station != FARM) continue;
        for (int j = 0; j < 3; ++j)
            load_texture(&art->crops[i][j], NULL, crop_paths[i][j], false, &report);
    }

    load_font(&art->title, "lilita-one.ttf", TITLE_SIZE, &report);
    load_font(&art->body, "nunito.ttf", BODY_SIZE, &report);

    if (report.missing > 0 || report.failed > 0) {
        TraceLog(LOG_WARNING, "ART: Load failed: %d missing, %d other errors (base %s)",
                 report.missing, report.failed, GetApplicationDirectory());
        art_unload(art);
        return false;
    }
    TraceLog(LOG_INFO, "ART: Loaded %d textures and 2 fonts", report.uploaded);
    return true;
}

bool art_sync_civilians(Art *art, const City *city, bool preview)
{
    bool needed[STREET_SHEET_COUNT] = {false};
    for (size_t i = 0; i < city_home_count(city); ++i)
        needed[civilian_sheet(city_home(city,i)->look)] = true;
    if (city && preview) needed[civilian_sheet(city_next_fish_look(city))] = true;
    for (int i = 0; i < STREET_SHEET_COUNT; ++i) {
        if (needed[i]) continue;
        free_texture(&art->civilians[i]);
        free(art->civilian_masks[i]);
        art->civilian_masks[i] = NULL;
    }

    LoadReport report = {0};
    for (int i = 0; i < STREET_SHEET_COUNT; ++i) {
        if (!needed[i] || art->civilians[i].id) continue;
        const char *path = civilian_sheets[i];
        Image image = load_image(path,&report);
        if (!image.data) return false;
        unsigned char *mask = civilian_mask(i,image);
        bool loaded = mask && upload(&art->civilians[i],&image,false,path,&report);
        UnloadImage(image);
        if (!loaded) {
            TraceLog(LOG_WARNING,"ART: Could not prepare civilian sheet %s",path);
            free(mask);
            return false;
        }
        art->civilian_masks[i] = mask;
    }
    return true;
}

static void free_font(Font *font)
{
    if (font_loaded(*font)) UnloadFont(*font);
    *font = (Font){ 0 };
}

/* Safe on a partially loaded or zeroed Art, and safe to call twice. */
void art_unload(Art *art)
{
    if (art == NULL) return;
    free_texture(&art->sand);
    free_texture(&art->outskirts);
    free_texture(&art->edge);
    free_texture(&art->corner);
    free_texture(&art->spill);
    free_texture(&art->lifted_rock);
    free_texture(&art->mirror);
    free_texture(&art->barbell);
    free_texture(&art->lifted_rear);
    if (art->lifted_rear_mask.data) UnloadImage(art->lifted_rear_mask);
    art->lifted_rear_mask = (Image){0};
    free_texture(&art->garden_closed);
    art_sync_civilians(art,NULL,false);
    for (int i = 0; i < TREE_TYPES; ++i) {
        free_texture(&art->growing[i]);
        if (art->growing_masks[i].data) UnloadImage(art->growing_masks[i]);
        art->growing_masks[i] = (Image){0};
    }
    free_texture(&art->stadium_reverse);
    for (int i = 0; i < 3; ++i) free_texture(&art->bathers[i]);
    free_texture(&art->ticki_shore);
    free_texture(&art->grove);
    free_texture(&art->tikis);
    free_texture(&art->canoe);
    free_texture(&art->paddler);
    if (art->tiki_masks.data) UnloadImage(art->tiki_masks);
    art->tiki_masks = (Image){0};
    free_texture(&art->rock_sand);
    free_texture(&art->builder);
    free_texture(&art->marquee);
    if (art->marquee_mask.data) UnloadImage(art->marquee_mask);
    art->marquee_mask = (Image){0};
    for (int i = 0; i < 4; ++i) {
        free_texture(&art->grill[i][0]);
        free_texture(&art->grill[i][1]);
    }
    if (art->lifted_rock_mask.data) UnloadImage(art->lifted_rock_mask);
    art->lifted_rock_mask = (Image){0};
    for (int i = 0; i < 3; ++i) {
        if (art->venue_masks[i].data) UnloadImage(art->venue_masks[i]);
        art->venue_masks[i] = (Image){0};
    }
    for (int i = 0; i < SITE_COUNT; ++i) {
        free_texture(&art->site_rear[i]);
        if (art->site_rear_masks[i].data) UnloadImage(art->site_rear_masks[i]);
        art->site_rear_masks[i] = (Image){0};
    }
    free_texture(&art->gary_portrait);
    free_texture(&art->stan_portrait);
    free_texture(&art->stan_figure);
    free_texture(&art->flake);
    free_texture(&art->rusty_portrait);
    free_texture(&art->tower_rear_reverse);
    if (art->cast) {
        if (art->objects[BOTTLE_SHOOTER].id == art->cast->shooter_sheet.texture.id)
            art->objects[BOTTLE_SHOOTER] = (Texture2D){0};
        cast_free(art->cast);
        free(art->cast);
        art->cast = NULL;
    }
    for (int i = 0; i < 16; i++) free_texture(&art->path[i]);
    for (int i = 0; i < BOARDWALK_TILES; ++i) free_texture(&art->boardwalk[i]);
    for (int k = 0; k < KIND_COUNT; k++) {
        free_texture(&art->objects[k]);
        free_texture(&art->reverse[k]);
        free_texture(&art->rear[k]);
        free_texture(&art->rear_shadow[k]);
        free_texture(&art->rear_glass[k]);
        if (art->rear_masks[k].data) UnloadImage(art->rear_masks[k]);
        art->rear_masks[k] = (Image){0};
        free_texture(&art->glass[k]);
        free_texture(&art->shadow[k]);
        if (art->masks[k].data != NULL) UnloadImage(art->masks[k]);
        art->masks[k] = (Image){ 0 };
    }
    for (int i = 0; i < UI_COUNT; i++) free_texture(&art->ui[i]);
    for (int i = 0; i < FOOD_COUNT; ++i) free_texture(&art->food[i]);
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        for (int j = 0; j < FACE_COUNT-1; ++j) {
            Texture2D *face = &art->expressions[i][j];
            if (face->id == art->people[i].id) *face = (Texture2D){0};
            else free_texture(face);
        }
        free_texture(&art->people[i]);
    }
    for (int i = 0; i < FOOD_COUNT; ++i)
        for (int j = 0; j < 3; ++j) free_texture(&art->crops[i][j]);
    free_font(&art->title);
    free_font(&art->body);
}
