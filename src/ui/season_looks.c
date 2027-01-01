#include "ui/season.h"
#include "ui/games.h"
#include "core/games.h"
#include "core/outfits.h"

const SeasonLook season_looks[SEASON_COUNT] = {
    [SEASON_WINTER] = { .button=UI_HOLIDAYS, .unit=UI_BOTTLE, .header=UI_SNOW_LIGHTS, .label="Holidays" },
    [SEASON_GAMES] = {
        .button=UI_STADIUM, .unit=UI_TREASURE, .label="Games",
        .menu_label="Serve & standings", .menu=games_menu, .option=games_option,
        .sides=games_cards, .menu_ready=games_menu_ready, .enter=games_enter, .page=games_page,
        .outfit_key=GAMES_ARMS+1, .outfit=OUTFIT_ANCHOR, .claim_outfit=season_claim
    }
};
