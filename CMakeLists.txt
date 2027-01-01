cmake_minimum_required(VERSION 3.20)
project(bikini_bottom VERSION 0.1.0 LANGUAGES C)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
    message(FATAL_ERROR "Use a separate build directory: cmake -S . -B build")
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
option(TOWN_SANITIZERS "Enable address and undefined behavior checks" OFF)
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra -Wpedantic)
    if(TOWN_SANITIZERS)
        add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
        add_link_options(-fsanitize=address,undefined)
    endif()
endif()

find_package(PkgConfig REQUIRED)
# 6.2 includes the ComputeSHA256 correctness fix (raylib #6144).
pkg_check_modules(RAYLIB REQUIRED IMPORTED_TARGET raylib>=6.2)

add_library(town_core src/core/grid.c src/core/save.c src/core/sim.c src/catalog.c
    src/core/day.c src/core/day_save.c src/core/production.c src/core/streets.c src/core/level.c
    src/core/fishing.c src/core/work.c src/core/quests.c src/core/destinations.c src/core/preferences.c
    src/core/gifts.c
    src/core/selling.c src/core/market.c src/core/orchard.c src/core/elapsed.c src/core/daily.c
    src/core/finds.c src/core/city.c src/core/city_save.c src/core/terrain.c src/core/city_route.c
    src/core/boardwalk.c src/core/day_parts.c src/core/outfits.c src/core/prizes.c src/core/prize_kinds.c
    src/core/season.c src/core/season_table.c
    src/core/city_stroke.c src/core/housing.c src/core/house_walk.c src/core/civilian_wishes.c
    src/core/expansion.c src/core/demand.c src/core/branches.c src/core/branch_jobs.c
    src/core/counter.c src/core/counter_walk.c src/core/pennants.c src/core/festival.c)
target_include_directories(town_core PUBLIC src)
if(NOT MSVC)
    target_link_libraries(town_core PUBLIC m)
endif()

add_library(town_view src/render/projection.c src/render/town.c src/render/walk.c src/render/meal.c src/render/mood.c
    src/render/landscape.c src/render/boardwalk.c src/render/destination_land.c src/render/sprites.c src/render/jellies.c src/render/jelly_art.c
    src/render/lighting.c src/render/shadows.c src/render/party.c src/render/encounters.c src/render/signage.c
    src/render/routines.c src/render/rig_data.c src/render/rig_mood.c src/render/actors.c src/render/school.c
    src/render/fur.c src/render/companions.c src/render/gary.c src/render/life_ring.c
    src/render/hunt.c src/render/net.c src/render/bubble_ride.c src/render/civilian.c src/render/homes.c
    src/render/rides.c src/render/rides_state.c src/render/outfit_art.c src/render/winter.c src/render/impostor.c
    src/render/fran.c src/render/elf_worker.c)
target_link_libraries(town_view PUBLIC town_core PkgConfig::RAYLIB)
add_library(town_play src/editor.c src/story.c src/clearing.c src/clear_brush.c src/ui/clearing.c src/ui/cake.c src/ui/menus.c src/ui/widgets.c
    src/ui/production.c src/ui/story.c src/ui/title.c src/ui/pickups.c
    src/ui/tasks.c src/ui/neighborhood.c src/ui/wishes.c src/ui/level.c src/ui/fishing.c
    src/ui/work.c src/ui/fields.c src/ui/decor.c src/ui/activities.c src/destination.c src/ui/destination.c
    src/dialogue_lines.c src/ui/dialogue.c src/ui/recipes.c src/ui/construction.c
    src/ui/beach.c src/ui/films.c src/ui/school.c src/ui/lab.c src/ui/tiki.c src/ui/tiki_cast.c
    src/ui/leash.c src/ui/wardrobe.c src/ui/lagoon.c src/ui/outings.c src/ui/finds.c src/ui/museum.c src/ui/passport.c
    src/ui/allowance.c src/ui/cinema.c src/ui/jail.c src/ui/housing.c src/city_menu.c src/ui/city.c
    src/restaurant.c src/ui/counter.c src/pennants.c src/story_season.c src/ui/season.c)
target_link_libraries(town_play PUBLIC town_view)
add_executable(bikini-bottom src/main.c src/platform/smoke.c src/platform/loop.c src/platform/storage.c src/platform/mixer.c
    src/platform/input.c src/platform/intro.c)
target_link_libraries(bikini-bottom PRIVATE town_play)
if(WIN32)
    enable_language(RC)
    configure_file(packaging/windows/game.rc.in game.rc @ONLY)
    set_property(SOURCE "${CMAKE_CURRENT_BINARY_DIR}/game.rc" PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/packaging/bikini-bottom.ico;${CMAKE_CURRENT_SOURCE_DIR}/packaging/windows/game.manifest")
    target_sources(bikini-bottom PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/game.rc")
    set_target_properties(bikini-bottom PROPERTIES WIN32_EXECUTABLE TRUE)
elseif(UNIX AND NOT APPLE)
    set_target_properties(bikini-bottom PROPERTIES INSTALL_RPATH "$ORIGIN/lib")
endif()
install(TARGETS bikini-bottom RUNTIME DESTINATION .)
install(FILES packaging/credits.txt packaging/controls.txt DESTINATION .)

# Use one list for the development build, install tree and release integrity check.
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/town-media.txt" "")
function(town_asset source)
    set(dest "${source}")
    if(ARGC GREATER 1)
        set(dest "${ARGV1}")
    endif()
    file(STRINGS "${source}" pointer LIMIT_INPUT 45 LIMIT_COUNT 1 REGEX "^version https://git-lfs")
    if(pointer)
        message(FATAL_ERROR "${source} is an LFS pointer. Run git lfs pull before configuring.")
    endif()
    configure_file("${source}" "${dest}" COPYONLY)
    get_filename_component(folder "${dest}" DIRECTORY)
    install(FILES "${source}" DESTINATION "${folder}")
    file(APPEND "${CMAKE_CURRENT_BINARY_DIR}/town-media.txt" "${dest}\n")

    file(SIZE "${CMAKE_CURRENT_SOURCE_DIR}/${source}" bytes)
    if(bytes LESS 1 OR bytes GREATER 2147483647)
        message(FATAL_ERROR "${source} is empty or too large for raylib's file API")
    endif()
    file(SHA256 "${CMAKE_CURRENT_SOURCE_DIR}/${source}" digest)
    # ComputeSHA256 returns eight numeric words, in digest order on either endian.
    string(REGEX REPLACE "(........)" "0x\\1u," words "${digest}")
    set_property(DIRECTORY APPEND_STRING PROPERTY TOWN_MEDIA_ROWS
        "    {\"${dest}\", ${bytes}, {${words}}},\n")
endfunction()

option(TOWN_VIDEO "Play the supplied intro and move-in shorts with FFmpeg" ON)
if(TOWN_VIDEO)
    pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET
        libavcodec>=60 libavformat libswscale libavutil libswresample)
    target_compile_definitions(bikini-bottom PRIVATE TOWN_VIDEO=1)
    target_link_libraries(bikini-bottom PRIVATE PkgConfig::FFMPEG)
    foreach(clip shared/video/1_intro.m4v characters/patrick/video/4_patrick.m4v
                 characters/squidward/video/6_squidward.m4v characters/sandy/video/2_sandy.m4v
                 characters/plankton/video/3_plankton.m4v characters/mr-krabs/video/5_krabs.m4v
                 characters/spongebob/video/7_spongebob.m4v)
        town_asset("assets/moves-in/${clip}")
    endforeach()
endif()

# Stage just the media named in the runtime tables. The archive, raw Unity
# content, gallery and other exports never go in the desktop build.
set(asset_tables src/catalog.c src/render/sprites.c src/render/outfit_art.c src/render/impostor.c
    src/render/fran.c src/render/elf_worker.c src/platform/mixer.c)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${asset_tables})
set(media)
foreach(table IN LISTS asset_tables)
    file(READ "${table}" contents)
    string(REGEX MATCHALL "(characters|shared|audio)/[A-Za-z0-9_/&-]+\\.(png|wav|mp3)" paths "${contents}")
    list(APPEND media ${paths})
endforeach()
foreach(i RANGE 0 15)
    list(APPEND media "shared/frames/terrainsheet/path${i}.png")
endforeach()
foreach(tile sand sand2 interior interior2 water sand_dark sand2_dark interior_dark interior2_dark water_dark
             edge_corner edge_plain edge_post edge_post_sand)
    list(APPEND media "shared/frames/terrainsheet/boardwalk_${tile}.png")
endforeach()
list(REMOVE_DUPLICATES media)
foreach(asset IN LISTS media)
    town_asset("assets/moves-in/${asset}")
endforeach()
town_asset("packaging/bikini-bottom.png" "assets/desktop/bikini-bottom.png")
foreach(sprite daves-house meal-faces neighbor-meals moods net-store wanted-poster fields-sign twin-light sunset-light
               grill-marquee hud-move hud-pantry hud-build festival-pennants
               patrick-rock-lift patrick-rock-sand patrick-builder jelly-trap sand-castle sand-stadium karate-headguard
               sightseeing-camera fresh-bun contest-barbell flower-pot held-bouquet held-perfume
               rear-views civilian-house-rear civilian-fred civilian-yellow civilian-spotted civilian-salmon
               civilian-tower-rear civilian-bend-rear civilian-terrace-rear civilian-pier-rear
               frank-house-rear martha-house-rear tommy-house-rear bill-house-rear
               officer-sage officer-sage-portrait officer-coral officer-coral-portrait
               kelpshake kelpshake-rear kelp-shake ticki-sign ticki-shore music-grove tikis ticki-canoe ticki-paddler
               bottle-shooter elf-apartments-rear)
    town_asset("assets/desktop/${sprite}.png")
endforeach()
foreach(i RANGE 0 9)
    town_asset("assets/desktop/civilian-crowd-${i}.png")
endforeach()
foreach(actor krabs spongebob dave patrick squidward sandy judy harry plankton larry puff toasterbot officer neptune pearl gene manray
              frank tommy bill squilliam gary ferris-wheel rollercoaster stan bottle-shooter mecha-spongebob fran fran-jerk
              elf-worker elf-worker-jerk elf-worker-female elf-worker-female-jerk
              krabs-outfits spongebob-outfits patrick-outfits squidward-outfits)
    town_asset("assets/desktop/rigs/${actor}.rig")
endforeach()
foreach(sound stadium-rave.ogg ticki.ogg clarinet.wav krabs-money.wav)
    town_asset("assets/desktop/${sound}")
endforeach()
foreach(font lilita-one nunito)
    town_asset("assets/fonts/${font}.ttf")
    town_asset("assets/moves-in/browser/fonts/${font}-LICENSE.txt" "assets/fonts/${font}-LICENSE.txt")
endforeach()

get_property(media_rows DIRECTORY PROPERTY TOWN_MEDIA_ROWS)
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/town-media.inc" CONTENT "${media_rows}")
target_include_directories(bikini-bottom PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")

include(CTest)
if(BUILD_TESTING)
    # Keep the Toy Factory trial out of Story and installed binaries.
    add_library(toy_trial STATIC src/core/toy_kitchen.c src/core/toy_quests.c)
    target_link_libraries(toy_trial PUBLIC town_core)
    if(WIN32)
        # Installer QA only. Never installed into the player payload.
        add_executable(package-profile packaging/windows/profile.c)
        target_link_libraries(package-profile PRIVATE town_core)
    endif()
    foreach(test core catalog projection picking editor production day day_save story walk streets visits traffic
                 mood jellies level fishing fish_walk fishing_story jelly_food lighting
                 commute work fields encounters juice quests decor activities destinations rig_data discovery
                 preferences dialogue cinema plankton selling pantry drumming larry films school chum workshop market
                  orchard orchard_story drinks elapsed police kelp kelp_quest kelp_story ticki leash gary leash_story tiki_guest
                  lagoon_guest bubble_ride retreat daily outings finds icecream requests gifts museum passport cake station_audio
                  pearl pearl_story allowance allowance_story rocket_audio gene gene_walk critic critic_walk manray manray_walk jail good_deed
                  households newcomers progression save_recovery save_race manray_audio season_audio city terrain city_route camera_sim city_stroke live_land
                  land_panel landscape_city outer_clear clear_brush outer_story signed_day outer_save outer_companions
                  outer_render outer_walk civilian_house housing house_walk house_save house_land house_render civilian_art
                  civilian_save civilian_wishes civilian_meal expansion demand city_menu
                  branches branch_jobs branch_save shake_branch_save counter_save counter_mapping branch_render
                  pennants festival festival_save boardwalk boardwalk_play boardwalk_render rides_render outfits
                  prizes prizes_play prizes_render wardrobe outfit_render winter_render impostor_render fran_render
                  elf_worker_render elf_crew_render elf_apartments_render toy_factory_render toy_cafe_render toy_dock_render
                  season season_play season_debt toy_kitchen toy_quests toy_lines)
        add_executable(${test}_test tests/${test}_test.c)
        if(test STREQUAL "toy_lines")
            target_sources(toy_lines_test PRIVATE src/toy_lines.c src/ui/toy_dialogue.c
                src/toy_cast.c tests/toy_cast_street.c)
            target_link_libraries(toy_lines_test PRIVATE toy_trial town_play)
        elseif(test MATCHES "^toy_(kitchen|quests)$")
            target_link_libraries(${test}_test PRIVATE toy_trial)
        elseif(test MATCHES "^(save_race|housing|house_walk|house_save|civilian_save|civilian_wishes|expansion|demand|branches|branch_jobs|branch_save|shake_branch_save|counter_save|counter_mapping|pennants|festival|festival_save|outfits|prizes|season|season_debt)$")
            target_link_libraries(${test}_test PRIVATE town_core)
        elseif(test MATCHES "^(households|newcomers|house_land|house_render|civilian_meal|city_menu|branch_render|boardwalk|impostor_render|fran_render|elf_worker_render|elf_crew_render|elf_apartments_render|toy_factory_render|toy_cafe_render|toy_dock_render)$")
            target_link_libraries(${test}_test PRIVATE town_play)
        elseif(test MATCHES "^(core|catalog|production|day|day_save|streets|level|fishing|quests|destinations|preferences|selling|workshop|market|orchard|drinks|elapsed|police|kelp|ticki|leash|daily|pearl|allowance|gene|critic|manray|progression|save_recovery|city|terrain|city_route|city_stroke|signed_day|outer_save)$")
            target_link_libraries(${test}_test PRIVATE town_core)
        elseif(test MATCHES "^(editor|story|walk|visits|traffic|mood|jellies|fish_walk|fishing_story|jelly_food|commute|work|fields|encounters|juice|decor|activities|discovery|dialogue|cinema|plankton|pantry|drumming|larry|films|school|chum|orchard_story|kelp_quest|kelp_story|gary|leash_story|tiki_guest|lagoon_guest|bubble_ride|retreat|outings|finds|icecream|requests|gifts|museum|passport|cake|station_audio|pearl_story|allowance_story|critic_walk|jail|good_deed|camera_sim|live_land|land_panel|landscape_city|outer_clear|clear_brush|outer_story|outer_companions|outer_render|outer_walk|civilian_house|boardwalk_play|boardwalk_render|rides_render|prizes_play|prizes_render|wardrobe|outfit_render|winter_render|season_play)$")
            target_link_libraries(${test}_test PRIVATE town_play)
        else()
            target_link_libraries(${test}_test PRIVATE town_view)
        endif()
        # Relative paths let the Windows runner execute the same CTest list
        # after a cross-build on Linux.
        add_test(NAME ${test} COMMAND "./${test}_test${CMAKE_EXECUTABLE_SUFFIX}")
    endforeach()
    add_test(NAME toy_cast_render COMMAND "./toy_lines_test${CMAKE_EXECUTABLE_SUFFIX}" --street)
    set_tests_properties(save_race PROPERTIES TIMEOUT 60)
    # These open a hidden window. A runner without a display skips that part.
    set_tests_properties(boardwalk_play boardwalk_render rides_render prizes_play prizes_render outfit_render
        winter_render impostor_render fran_render elf_worker_render elf_crew_render elf_apartments_render
        toy_factory_render toy_cafe_render toy_dock_render season_play toy_lines toy_cast_render
        PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 300)
endif()
