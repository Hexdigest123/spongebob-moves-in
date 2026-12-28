#include "platform/mixer.h"
#include "core/save_file.h"
#include "render/party.h"

#include <errno.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// The supplied menu file contains just the ambient layer. Pair it with a
// musical passage from the long mix, starting the town at a different song.
static const char *const tracks[TRACK_COUNT] = {
    [TITLE_THEME] = "audio/music/obb/MUSIC_InGame_MultiMix.mp3",
    [TOWN_THEME]  = "audio/music/obb/MUSIC_InGame_MultiMix.mp3",
    [WINTER_THEME] = "audio/music/obb/MUSIC_InGame_Christmas.mp3",
    [TICKI_THEME] = "desktop/ticki.ogg",
    [MENU_BED]    = "audio/music/MUSIC_Menu_AmbientOnly.wav",
    [WATER_BED]   = "audio/ambience/underwater_loop.wav",
};

// Sound.csv touch variants, the Jail's welcome and task 120's start line.
// The quieter "quite nice" and "transformed" clips double as desktop
// reactions to having a wish fulfilled and collecting the visit reward.
static const struct { const char *file; float trim; } lines[LINE_COUNT] = {
    [SB_GREETING]     = {"characters/spongebob/voice/en/SB554_EN.wav", 1},
    [SB_LAUGH]        = {"characters/spongebob/voice/en/SB722_EN.wav", 1},
    [SB_FINISHED]     = {"characters/spongebob/voice/en/SB293_EN.wav", 1},
    [SB_HAPPY_HOLIDAYS] = {"characters/spongebob/voice/en/SB912_EN.wav", .86f},
    [SB_MERRY_CHRISTMAS] = {"characters/spongebob/voice/en/SB922_EN.wav", 1},
    [RAY_HEY]         = {"characters/man-ray/voice/en/MR_44_EN.wav", 1},
    [RAY_WATCH]       = {"characters/man-ray/voice/en/MR_46_EN.wav", .79f},
    [RAY_TICKLES]     = {"characters/man-ray/voice/en/MR_50_EN.wav", 1},
    [RAY_MOVE_IN]     = {"characters/man-ray/voice/en/MR_4_EN.wav", 1.15f},
    [RAY_EVIL]        = {"characters/man-ray/voice/en/MR_43_EN.wav", .82f},
    [RAY_TRANSFORMED] = {"characters/man-ray/voice/en/MR_97_EN.wav", 1.08f},
    [RAY_QUITE_NICE]  = {"characters/man-ray/voice/en/MR_366_EN.wav", 1.28f},
};

// Relative trims keep the short, louder interface clips below the dialogue.
static const struct { const char *file; float trim; } effects[CUE_COUNT] = {
    [CUE_OPEN]    = {"audio/effects/GenericOpenWindow.wav", .30f},
    [CUE_KK_SELECT] = {"audio/effects/PirateTheme.wav", .21f}, // KK_Select → PirateTheme
    [CUE_CLOSE]   = {"audio/effects/GenericCloseWindow.wav", .16f},
    [CUE_TAP]     = {"audio/effects/tap_screen.wav", .45f},
    [CUE_PLACE]   = {"audio/effects/BuildingPlacement.wav", .43f},
    [CUE_PATH]    = {"audio/effects/RoadPlacement.wav", .36f},
    [CUE_STASH]   = {"audio/effects/Stash.wav", .30f},
    [CUE_PLANT]   = {"audio/effects/Bwoop.wav", .23f},
    [CUE_GRILL]   = {"audio/effects/SFX_Grill_EN.wav", .18f},
    [CUE_BAKE]    = {"audio/effects/bake_button.wav", .45f},
    [CUE_HARVEST] = {"audio/effects/collect_ingredients.wav", .40f},
    [CUE_COLLECT] = {"audio/effects/collect_finished_food.wav", .45f},
    [CUE_READY]   = {"audio/effects/SB_ORDER_UP_BELL.wav", .22f},
    [CUE_FEED]    = {"audio/effects/Eat.wav", .55f},
    [CUE_DRINK]   = {"audio/effects/Drink.wav", .20f},
    [CUE_MEOW]    = {"characters/gary/voice/en/GA006_rev1.wav", .68f},
    [CUE_OUCH]    = {"characters/bottomite/voice/en/Bottomite1_17_EN.wav", 1.0f},
    [CUE_MONEY]   = {"desktop/krabs-money.wav", .80f},
    [CUE_CHASE]   = {"characters/mr-krabs/voice/en/MrKrabs_44_EN.wav", .60f},
    [CUE_INFLATE] = {"audio/effects/BubbleWoosh.wav", .54f},
    [CUE_POP]     = {"audio/effects/Pop.wav", .62f},
    [CUE_JIG]     = {"audio/effects/SB_BANJO_FX.wav", .36f},
    [CUE_SNORE]   = {NULL, .60f},
    [CUE_HELLO]   = {NULL, .40f},
    [CUE_REPLY]   = {NULL, .40f},
    [CUE_COINS]   = {"audio/effects/coin_big.wav", .34f},
    [CUE_NET]     = {"audio/effects/SB_NET_FX.wav", .48f},
    [CUE_FLOWERS] = {"audio/effects/Flowers.wav", .38f},
    [CUE_SPRITZ]  = {"audio/effects/Spritz.wav", .34f},
    [CUE_CAKE_BOOM] = {NULL, .48f},
    [CUE_KRABS_LAUGH] = {"characters/mr-krabs/voice/en/Krabs_Laugh.wav", .55f},
    [CUE_PEARL_HEY] = {"characters/pearl/voice/en/PK_43_EN.wav", .29f},
    [CUE_JAIL_CLOSE] = {"audio/effects/SB_JAIL_CLOSE_FX.wav", .48f},
    [CUE_BOTTLES] = {"audio/effects/sfx_snowflake_collect.wav", .45f},
    [CUE_HOLIDAY_START] = {"audio/effects/Holiday_simple_quest_start.wav", .20f},
    [CUE_HOLIDAY_DONE] = {"audio/effects/Holiday_simple_quest_complete.wav", .16f},
    [CUE_HOLIDAY_MULTI_START] = {"audio/effects/Holiday_multiple_quest_start.wav", .18f},
    [CUE_HOLIDAY_MULTI_DONE] = {"audio/effects/Holiday_multiple_quest_complete.wav", .15f},
};

static const AudioSettings defaults = {.level = {70, 50, 70, 70}};

static bool read_preferences(const char *path, AudioSettings *settings)
{
    FILE *f = fopen(path, "rb");
    if (!f) {
        if (errno != ENOENT) return false;
        *settings = defaults;
        return true;
    }
    unsigned char b[4 + MIX_COUNT + 1];
    bool valid = fread(b, 1, sizeof b, f) == sizeof b && fgetc(f) == EOF && !ferror(f);
    if (fclose(f) != 0 || !valid || memcmp(b, "MIX1", 4) || b[4 + MIX_COUNT] > 1) return false;
    AudioSettings next = {.muted = b[4 + MIX_COUNT]};
    for (int i = 0; i < MIX_COUNT; i++) {
        if (b[4 + i] > 100) return false;
        next.level[i] = b[4 + i];
    }
    *settings = next;
    return true;
}

static AudioSettings preferences(const char *path)
{
    AudioSettings settings;
    return *path && read_preferences(path,&settings) ? settings : defaults;
}

enum { MUTE_BIT = 1u << MIX_COUNT };

static AudioSettings merge_preferences(AudioSettings current, const AudioSettings *local, unsigned fields)
{
    for (int i = 0; i < MIX_COUNT; ++i)
        if (fields & (1u << i)) current.level[i] = local->level[i];
    if (fields & MUTE_BIT) current.muted = local->muted;
    return current;
}

// Hold the same lock from the read through replacement. Another window
// may have saved a different channel since our last edit or failed write.
static bool write_preferences_locked(const Mixer *mixer)
{
    AudioSettings current;
    if (!read_preferences(mixer->settings_path,&current)) return false;
    current = merge_preferences(current,&mixer->saved,mixer->unsaved);
    unsigned char b[4 + MIX_COUNT + 1] = "MIX1";
    for (int i = 0; i < MIX_COUNT; i++) b[4 + i] = (unsigned char)current.level[i];
    b[4 + MIX_COUNT] = current.muted;
    char tmp[sizeof mixer->settings_path + 4];
    snprintf(tmp, sizeof tmp, "%s.tmp", mixer->settings_path);
    FILE *f = fopen(tmp, "wb");
    return f && save_finish(f, fwrite(b, 1, sizeof b, f) == sizeof b, tmp, mixer->settings_path);
}

static unsigned edits(const Mixer *mixer, const AudioSettings *settings)
{
    unsigned changed = mixer->saved.muted != settings->muted ? MUTE_BIT : 0;
    for (int i = 0; i < MIX_COUNT; ++i)
        if (mixer->saved.level[i] != settings->level[i]) changed |= 1u << i;
    return changed;
}

static void save_preferences(Mixer *mixer, const AudioSettings *settings, bool retry)
{
    unsigned changed = edits(mixer,settings);
    if (!changed && !(retry && mixer->unsaved)) return;
    mixer->saved = *settings;
    mixer->unsaved |= changed;
    SaveLock lock;
    if (save_lock(&lock,mixer->settings_path) == SAVE_LOCKED) {
        if (write_preferences_locked(mixer)) mixer->unsaved = 0;
        save_unlock(&lock);
    }
    mixer->retry_in = mixer->unsaved ? 5 : 0;
    if (mixer->unsaved) TraceLog(LOG_WARNING, "Could not save audio settings");
}

static bool media_path(char *out, size_t capacity, const char *file)
{
    const char *root = strncmp(file,"desktop/",8) ? "assets/moves-in/" : "assets/";
    int n = snprintf(out, capacity, "%s%s%s", GetApplicationDirectory(), root, file);
    if (n > 0 && (size_t)n < capacity && FileExists(out)) return true;
    TraceLog(LOG_WARNING, "Missing audio: %s", file);
    return false;
}

// A falling drumhead tone with a short, filtered brush of noise for the snares.
static Sound drum_tap(bool snare)
{
    enum { RATE = 24000, FRAMES = RATE / 6 };
    float samples[FRAMES];
    float phase = 0, brush = 0;
    uint32_t seed = 336;
    for (int i = 0; i < FRAMES; ++i) {
        float t = (float)i / RATE;
        float hz = (snare ? 225 : 145) + 85 * expf(-95*t);
        phase += 2*PI*hz / RATE;
        seed = 1664525u*seed + 1013904223u;
        brush += .5f * ((seed >> 16)/32768.f - 1 - brush);
        float attack = fminf(1, t*700);
        float body = (snare ? .38f : .65f) * sinf(phase) * expf(-40*t);
        float noise = (snare ? .60f : .14f) * brush * expf(-55*t);
        samples[i] = attack * (body + noise);
    }
    return LoadSoundFromWave((Wave){FRAMES, RATE, 32, 1, samples});
}

// A pair of syllables with opposite inflections, usable by any two walkers.
static Sound chirp(bool reply)
{
    enum { RATE = 24000, FRAMES = RATE/3 };
    float samples[FRAMES], phase = 0;
    for (int i = 0; i < FRAMES; ++i) {
        float u = (float)i / (FRAMES/2);
        float note = u >= 1 ? u-1 : u;
        float hz = reply ? 880-185*u : 580+210*u;
        phase += 2*PI*(hz+60*sinf(PI*note))/RATE;
        float env = sinf(PI*note);
        samples[i] = env*env*(.30f*sinf(phase)+.05f*sinf(2*phase));
    }
    return LoadSoundFromWave((Wave){FRAMES, RATE, 32, 1, samples});
}

// One fluttering intake of breath, then a soft descending nose whistle.
static Sound snore(void)
{
    enum { RATE = 24000, FRAMES = RATE*3/2 };
    float samples[FRAMES], phase = 0;
    for (int i = 0; i < FRAMES; ++i) {
        float t = (float)i/RATE;
        if (t < .85f) {
            float env = sinf(PI*t/.85f);
            phase += 2*PI*(95+45*env+7*sinf(2*PI*19*t))/RATE;
            float flutter = .7f+.3f*sinf(2*PI*22*t);
            samples[i] = env*flutter*(.38f*sinf(phase)+.19f*sinf(2*phase)+.12f*sinf(3*phase));
        } else {
            float u = (t-.85f)/.65f;
            phase += 2*PI*(470+410*(1-u)*(1-u))/RATE;
            samples[i] = .16f*sinf(PI*u)*sinf(phase);
        }
    }
    return LoadSoundFromWave((Wave){FRAMES, RATE, 32, 1, samples});
}

// A fast pitch drop gives the blast weight; its octave carries on small speakers.
static Sound cake_boom(void)
{
    enum { RATE = 24000, FRAMES = RATE*3/4 };
    float samples[FRAMES], phase = 0, air = 0, low = 0, sub = 0, crumbs = 0;
    uint32_t seed = 571;
    for (int i = 0; i < FRAMES; ++i) {
        float t = (float)i/RATE;
        phase += 2*PI*(54+136*expf(-33*t))/RATE;
        float thump = (.72f*sinf(phase)+.24f*sinf(2*phase))*expf(-11*t);

        // Split the burst into a low roar and a brighter spray of crumbling bits.
        seed = 1664525u*seed + 1013904223u;
        air += .45f*((seed >> 16)/32768.f-1-air);
        low += .09f*(air-low);
        sub += .012f*(low-sub);
        float roar = 2*(low-sub)*expf(-6*t);
        if (t > .08f && ((seed >> 12) & 1023) == 0) crumbs = .8f;
        crumbs *= .994f;
        float fizz = (air-low)*(.7f*expf(-45*t)+(.25f+crumbs)*expf(-5*t));
        float env = fminf(1,t*650)*fminf(1,(FRAMES-1-i)/(.09f*RATE));
        samples[i] = env*.9f*tanhf(thump+roar+fizz);
    }
    return LoadSoundFromWave((Wave){FRAMES,RATE,32,1,samples});
}

void mixer_restore_path(Mixer *mixer, AudioSettings *settings, const char *layout)
{
    if (*mixer->settings_path || !*layout) return;
    int n = snprintf(mixer->settings_path, sizeof mixer->settings_path, "%s.audio", layout);
    if (n < 0 || (size_t)n >= sizeof mixer->settings_path) {
        mixer->settings_path[0] = 0;
        return;
    }
    // Load untouched fields for playback, preserving even an edit made
    // earlier this frame. The writer will read again under the lock.
    mixer->unsaved |= edits(mixer,settings);
    AudioSettings disk = preferences(mixer->settings_path);
    *settings = mixer->saved = merge_preferences(disk,settings,mixer->unsaved);
    mixer->retry_in = 0;
}

void mixer_open(Mixer *mixer, AudioSettings *settings, const char *layout)
{
    *mixer = (Mixer){.last_drum_tick = -1};
    *settings = mixer->saved = defaults;
    mixer_restore_path(mixer,settings,layout);
    InitAudioDevice();
    mixer->ready = IsAudioDeviceReady();
    if (!mixer->ready) return;
    mixer->drums[0] = drum_tap(false);
    mixer->drums[1] = drum_tap(true);
    char path[4096];
    if (media_path(path,sizeof path,"audio/effects/ItemDropBounce.wav"))
        mixer->bump.sound = LoadSound(path);
    if (media_path(path,sizeof path,"audio/effects/Bwoop.wav"))
        mixer->inflate.sound = LoadSound(path);
    if (media_path(path, sizeof path, "desktop/clarinet.wav"))
        mixer->clarinet.sound = LoadSound(path);
    if (media_path(path,sizeof path,"desktop/stadium-rave.ogg")) {
        mixer->dance = LoadMusicStream(path);
        mixer->dance.looping = true;
    }
    for (int i = 0; i < TRACK_COUNT; i++) {
        if (!media_path(path, sizeof path, tracks[i])) continue;
        Music music = LoadMusicStream(path);
        if (!IsMusicValid(music)) continue;
        music.looping = true;
        SetMusicVolume(music, 0);
        mixer->tracks[i].music = music;
    }
    for (int i = 1; i < CUE_COUNT; i++) {
        if (effects[i].file && media_path(path, sizeof path, effects[i].file))
            mixer->effects[i] = LoadSound(path);
    }
    mixer->effects[CUE_HELLO] = chirp(false);
    mixer->effects[CUE_REPLY] = chirp(true);
    mixer->effects[CUE_SNORE] = snore();
    mixer->effects[CUE_CAKE_BOOM] = cake_boom();
    for (int i = 0; i < LINE_COUNT; ++i)
        if (media_path(path, sizeof path, lines[i].file)) mixer->speech.lines[i] = LoadSound(path);
    // Independent playback cursors share one copy of each recording.
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (IsSoundValid(mixer->effects[CUE_FEED]))
            mixer->meals[i].sound = LoadSoundAlias(mixer->effects[CUE_FEED]);
        if (IsSoundValid(mixer->effects[CUE_DRINK]))
            mixer->drinks[i].sound = LoadSoundAlias(mixer->effects[CUE_DRINK]);
        for (int j = 0; j < 2; ++j) {
            Sound sound = mixer->effects[j ? CUE_SPRITZ : CUE_FLOWERS];
            if (gift_accepts(i,BOUQUET+j) && IsSoundValid(sound))
                mixer->gifts[i][j].sound = LoadSoundAlias(sound);
        }
    }
}

static void pause_track(LoopTrack *track)
{
    if (track->fade > 0) {
        PauseMusicStream(track->music);
        track->fade = 0;
    }
}

static void stop_dance(Mixer *mixer)
{
    if (mixer->dance_gain > 0) StopMusicStream(mixer->dance);
    mixer->dance_gain = 0;
}

static void stop_speech(Speech *speech)
{
    if (speech->current.active) StopSound(speech->current.sound);
    speech->current = (TimedVoice){0};
    speech->quiet_left = 0;
    speech->pending_count = 0;
}

static void stop_drums(Mixer *mixer)
{
    for (int i = 0; i < 2; ++i)
        if (IsSoundValid(mixer->drums[i]) && IsSoundPlaying(mixer->drums[i]))
            StopSound(mixer->drums[i]);
}

static void suspend_background(Mixer *mixer)
{
    if (IsSoundValid(mixer->bump.sound)) StopSound(mixer->bump.sound);
    if (IsSoundValid(mixer->inflate.sound)) StopSound(mixer->inflate.sound);
    stop_drums(mixer);
    stop_dance(mixer);
    for (int i = 0; i < TRACK_COUNT; ++i) pause_track(&mixer->tracks[i]);
    for (int i = 1; i < CUE_COUNT; ++i)
        if (IsSoundValid(mixer->effects[i]) && IsSoundPlaying(mixer->effects[i]))
            StopSound(mixer->effects[i]);
}

void mixer_suspend(Mixer *mixer)
{
    if (!mixer->ready) return;
    stop_speech(&mixer->speech);
    suspend_background(mixer);
}

static void stream(LoopTrack *track, TrackId id, float target, float level, float dt,
                   float phase)
{
    Music music = track->music;
    if (!IsMusicValid(music)) return;
    if (level <= 0) {
        pause_track(track);
        return;
    }
    float step = fminf(dt, .1f) * 1.8f;
    float fade = track->fade + fminf(step, fmaxf(-step, target - track->fade));
    if (fade <= 0) {
        pause_track(track);
        return;
    }
    bool starting = !track->fade;
    if (starting) {
        SetMusicVolume(music, 0);
        if (!track->started) {
            PlayMusicStream(music);
            if (id == TITLE_THEME) SeekMusicStream(music, 80.0f);
            if (id == TOWN_THEME) SeekMusicStream(music, 9.5f);
            if (id == WINTER_THEME) SeekMusicStream(music, 20.8f);
            track->started = true;
        } else ResumeMusicStream(music);
    }
    track->fade = fade;
    if (id == TICKI_THEME) {
        // Let Vorbis loop naturally. Seek only after entry, time away or a stall.
        float drift = fabsf(remainderf(GetMusicTimePlayed(music) - phase, TIKI_LOOP_SECONDS));
        if (target > 0 && drift > (starting ? .035f : .16f)) SeekMusicStream(music, phase);
        UpdateMusicStream(music);
        SetMusicVolume(music, level * fade);
        return;
    }
    UpdateMusicStream(music);
    float pos = GetMusicTimePlayed(music);
    float end = id == TITLE_THEME ? 150.0f : GetMusicTimeLength(music);
    // Keep the title silent as the old seek buffer drains. The two ambient
    // loops need just a short taper to avoid clicking at their sample ends.
    float start = id == TITLE_THEME ? 80.0f : 0;
    float edge = fminf(pos - start, end - pos);
    float taper = id == MENU_BED || id == WATER_BED ? .025f : .1f;
    SetMusicVolume(music, level * fade * fmaxf(0, fminf(1, edge / taper)));
    if (id == TITLE_THEME && pos >= end) SeekMusicStream(music, 80.0f);
}

static bool playback_paused(const Game *game)
{
    return game->panel == PAUSE_PANEL || game->panel == SOUND_PANEL || game->panel == SAVE_ERROR_PANEL ||
           game->panel == HELP_PANEL || game->panel == RESET_PANEL || game->panel == FILMS_PANEL;
}

static bool on_current_map(const Game *g, int who)
{
    if (lagoon_busy(&g->day,who))
        return g->panel == DESTINATION_PANEL && g->destination.map == LAGOON;
    return g->panel != DESTINATION_PANEL;
}

static void drum_mix(Mixer *m, const Game *g, float volume)
{
    // Alternate strong beats with quieter backing bars. Contacts are the
    // local minima of each mallet relative to the moving drum head.
    static const float dynamics[] = {1, .32f, .45f, .26f};
    bool flourish = g->celebration_left[PLANKTON] > 0;
    int tick = flourish ? CELEBRATION_TICKS-g->celebration_left[PLANKTON] : g->drum_ticks;
    int previous = m->last_drum_tick;
    bool active = g->mode == STORY && (flourish || g->day.work[PLANKTON].phase == WORK_OUTSIDE);
    // Play the flourish's first strike, but never replay the earlier
    // contacts of a march when its paused drum clock takes over again.
    if (flourish != m->drum_flourish) previous = flourish ? -1 : tick;
    m->drum_flourish = flourish;
    m->last_drum_tick = active ? tick : -1; // Consume muted and off-map contacts too.
    if (!volume || !active || g->meals[PLANKTON].left) {
        stop_drums(m);
        return;
    }
    if (tick/DRUM_CYCLE != previous/DRUM_CYCLE) previous = -1;
    else if (previous >= 0) previous %= DRUM_CYCLE;
    for (size_t i = 0; i < sizeof drum_contact_ticks / sizeof *drum_contact_ticks; ++i) {
        if (drum_contact_ticks[i] <= previous || drum_contact_ticks[i] > tick%DRUM_CYCLE) continue;
        Sound tap = m->drums[i % 2];
        if (!IsSoundValid(tap)) continue;
        Vector2 p = g->walkers[PLANKTON].position;
        Vector2 at = project(p.x,p.y);
        float x = at.x-g->camera.center.x, y = at.y-g->camera.center.y;
        float distance = lagoon_busy(&g->day,PLANKTON) ? 0 : (x*x+y*y)/(295*295);
        SetSoundVolume(tap, .17f * dynamics[tick/DRUM_CYCLE] * volume / (1 + distance));
        PlaySound(tap);
    }
}

static void dance_mix(Mixer *m, const Game *g, float level, float dt)
{
    if (!IsMusicValid(m->dance)) return;
    if (!level || playback_paused(g) || g->panel == DESTINATION_PANEL || !party_active(g)) {
        stop_dance(m);
        return;
    }
    Cell lot = g->day.lots[PINEAPPLE_LOT];
    Vector2 home = project(lot.x+.5f,lot.y+.5f);
    float dx = home.x-g->camera.center.x, dy = home.y-g->camera.center.y;
    float zoom = zoom_scale(g->camera.zoom);
    float target = fminf(1,.78f*sqrtf(zoom)) / (1 + (dx*dx+dy*dy)/(330*330));

    // Production speed affects the final fade only, never the sample rate.
    float left = g->day.work[SPONGEBOB].ticks/(float)(g->fast ? 20 : 1);
    float gain = m->dance_gain + (target-m->dance_gain)*(1-expf(-10*dt));
    gain = fminf(gain, target * left / (.3f*SIM_HZ));
    if (gain < .002f) {
        stop_dance(m);
        return;
    }
    SetMusicVolume(m->dance,level*gain*.73f);
    float position = party_seconds(g);
    if (!m->dance_gain) PlayMusicStream(m->dance);
    float drift = fabsf(GetMusicTimePlayed(m->dance)-position);
    if ((!m->dance_gain && position > .06f) || (drift > .125f && drift < PARTY_LOOP-.125f))
        SeekMusicStream(m->dance,position);
    UpdateMusicStream(m->dance);
    m->dance_gain = gain;
}

// Mute keeps the cursor moving with the animation; pause freezes both.
static void timed_sound(TimedVoice *v, bool active, bool paused, float volume)
{
    if (!IsSoundValid(v->sound)) return;
    if (!active) {
        if (v->active) StopSound(v->sound);
        v->active = v->paused = false;
    } else if (paused) {
        if (IsSoundPlaying(v->sound)) {
            PauseSound(v->sound);
            v->paused = true;
        }
    } else {
        SetSoundVolume(v->sound, volume);
        if (!v->active) PlaySound(v->sound);
        else if (v->paused) ResumeSound(v->sound);
        v->active = true;
        v->paused = false;
    }
}

static void queue_line(Speech *speech, VoiceLine line)
{
    for (int i = 0; i < speech->pending_count; ++i)
        if (speech->pending[i] == line) return;
    speech->pending[speech->pending_count++] = line;
}

static void speech_mix(Speech *speech, int event, bool paused, bool busy, float volume, float dt)
{
    TimedVoice *voice = &speech->current;
    float gain = volume * lines[speech->playing].trim;
    if (paused) {
        if (voice->active) timed_sound(voice, true, true, gain);
        return;
    }

    speech->quiet_left = fmaxf(0, speech->quiet_left - dt);
    if (event & SPEECH_FINISH) queue_line(speech,SB_FINISHED);
    if (event & SPEECH_HAPPY_HOLIDAYS) queue_line(speech,SB_HAPPY_HOLIDAYS);
    if (event & SPEECH_MERRY_CHRISTMAS) queue_line(speech,SB_MERRY_CHRISTMAS);
    if (event & SPEECH_RAY_FINISH) queue_line(speech,RAY_TRANSFORMED);
    if (event & SPEECH_RAY_WELCOME) queue_line(speech,RAY_MOVE_IN);
    if (event & SPEECH_RAY_FED) queue_line(speech,RAY_QUITE_NICE);
    if (event & SPEECH_RAY_ENTER) {
        // The loudest part of the closing latch is at 0.6–0.8 seconds.
        // Leave that clear before the first word of the visit line.
        speech->quiet_left = .9f;
        queue_line(speech,RAY_EVIL);
    }
    if (voice->active) {
        if (voice->paused || IsSoundPlaying(voice->sound)) {
            timed_sound(voice, true, false, gain);
            return;
        }
        voice->active = false;
        speech->quiet_left = fmaxf(speech->quiet_left,.4f);
    }
    if (busy || speech->quiet_left > 0) return;
    VoiceLine line;
    if (speech->pending_count) {
        line = speech->pending[0];
        --speech->pending_count;
        memmove(speech->pending,speech->pending+1,speech->pending_count*sizeof line);
    } else if (event == SPEECH_SELECT) {
        line = speech->next_touch;
        speech->next_touch = line == SB_GREETING ? SB_LAUGH : SB_GREETING;
    } else if (event == SPEECH_RAY_SELECT) {
        static const VoiceLine taps[] = {RAY_HEY, RAY_WATCH, RAY_TICKLES};
        line = taps[speech->ray_touch];
        speech->ray_touch = (speech->ray_touch+1) % (sizeof taps/sizeof *taps);
    } else return;
    speech->playing = line;
    voice->sound = speech->lines[line];
    timed_sound(voice, true, false, volume * lines[line].trim);
}

static void school_mix(Mixer *m, const Game *g, bool paused, float volume)
{
    float t = -1;
    if (g->mode == STORY && g->day.school.kind == DRIVING && g->day.school.ticks) {
        int i = day_lot_index(&g->day,SCHOOL_LOT);
        if (i >= 0 && i < g->town.count) {
            Vector2 base = school_base(g,g->town.objects[i],town_footprint(&g->town,footprints,i).w,
                                       g->town.flipped[i]);
            t = lesson_pose(g).impact;
            if (!in_view(base) || i == g->moving || g->panel != NO_PANEL) volume = 0;
        }
    }
    timed_sound(&m->bump,t >= 0 && t < .3f,paused,volume*.65f);
    bool puff = g->celebration_left[PUFF] && celebration_frame(g,PUFF) >= 5;
    if (puff && !on_current_map(g,PUFF)) volume = 0;
    timed_sound(&m->inflate,puff || (t >= .13f && t < 1.5f),paused,volume*.32f);
}

// Watch the same progress for a click in town, a Shift pickup and a City bakery.
// The first frame of a saved goal only sets the baseline. Its scene opens the
// goal once; looking at the panel again doesn't play another fanfare.
static AudioCue holiday_mix(Mixer *m, const FirstDay *day, bool audible, int *speech)
{
    const SeasonGoal *old = m->holiday.goal, *goal = season_goal(day);
    if (day && audible && old) {
        bool multi = old->tasks[1] || old->type == GOAL_TREATS; // Quest line 2808–2816
        if (goal != old)
            m->holiday.pending = multi ? CUE_HOLIDAY_MULTI_DONE : CUE_HOLIDAY_DONE;
        else if (!m->holiday.told && day->season.told)
            m->holiday.pending = multi ? CUE_HOLIDAY_MULTI_START : CUE_HOLIDAY_START;
        // Dialogs.csv 2075 and 2083: one and five servings of Snickerdoodles.
        if (old->type == GOAL_TREATS) {
            int now = goal == old ? day->season.done : old->amount;
            if (!m->holiday.done && now) *speech |= SPEECH_HAPPY_HOLIDAYS;
            if (m->holiday.done < 5 && now >= 5) *speech |= SPEECH_MERRY_CHRISTMAS;
        }
    }
    m->holiday.goal = goal;
    m->holiday.told = goal && day->season.told;
    m->holiday.done = goal ? day->season.done : 0;
    // Let the previous phrase finish even when the next scene was skipped.
    if (!day || !audible) m->holiday.pending = CUE_NONE;
    for (int i = CUE_HOLIDAY_START; i <= CUE_HOLIDAY_MULTI_DONE; ++i) {
        Sound clip = m->effects[i];
        if (!IsSoundValid(clip) || !IsSoundPlaying(clip)) continue;
        if (day && audible) return CUE_NONE;
        StopSound(clip);
    }
    AudioCue cue = m->holiday.pending;
    m->holiday.pending = CUE_NONE;
    return cue;
}

void mixer_update(Mixer *mixer, const Game *game, bool focused, float dt)
{
    const AudioSettings *s = &game->sound;
    if (focused && mixer->unsaved) mixer->retry_in -= dt;
    save_preferences(mixer, s, game->retry_sound || mixer->retry_in <= 0);
    if (!mixer->ready) return;
    Panel panel = game->panel == SOUND_PANEL ? game->sound_return : game->panel;
    bool title = panel == TITLE_PANEL || panel == NAME_PANEL || panel == DELETE_PANEL;
    bool paused = !focused || playback_paused(game);
    float volume = mixer_effect_level(s, CUE_NONE, false);
    // Consume a beat even when hidden or muted. Don't replay it on refocus,
    // or let it occupy the player's single action/production cue slot.
    AudioCue beat = game->mode == STORY && !game->encounters.cue_offscreen ?
                    game->encounters.cue : CUE_NONE;
    AudioCue street = beat != mixer->street_beat && game->panel == NO_PANEL &&
                      game->tool == BROWSE && game->drag_food < 0 ? beat : CUE_NONE;
    mixer->street_beat = beat;
    school_mix(mixer,game,paused,volume);
    drum_mix(mixer, game, title || paused || !on_current_map(game,PLANKTON) ? 0 : volume);
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        const Meal *meal = &game->meals[i];
        bool active = !title && meal->left > 0;
        bool drinking = recipe_drink(meal->food);
        float gain = on_current_map(game,i) ? volume : 0;
        timed_sound(&mixer->meals[i],active && !drinking,paused,
                    effects[CUE_FEED].trim * gain);
        timed_sound(&mixer->drinks[i],active && drinking && meal_frame(game,i) >= SIP_TICK,paused,
                    effects[CUE_DRINK].trim * gain);
        // A cooldown can finish offline while the previous recipient's
        // pose is paused. Each handoff keeps its own playback cursor.
        const GiftReaction *gift = &game->receiving[i];
        for (int j = 0; j < 2; ++j) {
            bool playing = !title && gift->left && gift->food == BOUQUET+j &&
                           gift_frame(game,i) >= (j ? SPRITZ_TICK : GIFT_CATCH);
            timed_sound(&mixer->gifts[i][j],playing,paused,
                        effects[j ? CUE_SPRITZ : CUE_FLOWERS].trim * gain);
        }
    }
    bool parade = parading(game,SQUIDWARD) &&
                  !game->meals[SQUIDWARD].left && game->parade_ticks < CLARINET_TICKS;
    float wind = .32f * volume;
    if (parade && !game->clarinet_left) {
        Vector2 p = game->walkers[SQUIDWARD].position;
        Vector2 at = project(p.x,p.y);
        float x = at.x-game->camera.center.x, y = at.y-game->camera.center.y;
        wind *= .74f / (1 + (x*x+y*y)/(295*295));
    }
    timed_sound(&mixer->clarinet, !title && (game->clarinet_left > 0 || parade), paused,
                on_current_map(game,SQUIDWARD) ? wind : 0);
    // Speech and the recorded street / allowance reactions share the floor.
    static const AudioCue voices[] = {CUE_OUCH, CUE_MONEY, CUE_CHASE, CUE_KRABS_LAUGH, CUE_PEARL_HEY};
    bool speaking = false;
    AudioCue action = mixer_action_sound(game->cue, true);
    if (action && !IsSoundValid(mixer->effects[action]))
        action = mixer_action_sound(game->cue, false);
    for (size_t i = 0; i < sizeof voices / sizeof *voices; ++i) {
        AudioCue cue = voices[i];
        if (mixer->speech.current.active) {
            if (street == cue) street = CUE_NONE;
            if (action == cue) action = CUE_TAP;
        }
        Sound clip = mixer->effects[cue];
        if (IsSoundValid(clip) && (cue == street || cue == action || IsSoundPlaying(clip)))
            speaking = true;
    }
    int event = game->speech;
    bool winter = !title && game->mode == STORY && game->day.season.id == SEASON_WINTER &&
                  season_running(&game->day);
    AudioCue holiday = holiday_mix(mixer,winter ? &game->day : NULL,focused && volume > 0,&event);
    if (game->panel == DESTINATION_PANEL) event &= ~(SPEECH_RAY_ENTER | SPEECH_RAY_WELCOME);
    if (!on_current_map(game,MAN_RAY)) event &= ~SPEECH_RAY_FED;
    bool jail = (event & SPEECH_RAY_ENTER) && game->mode == STORY && !title && !paused;
    if (title || game->mode != STORY || !volume) stop_speech(&mixer->speech);
    else speech_mix(&mixer->speech, event, paused, speaking, volume, dt);
    if (!focused || s->muted) {
        suspend_background(mixer);
        return;
    }

    bool menu = title || panel == PRODUCTION_PANEL || panel == BUILD_PANEL ||
                panel == LIST_PANEL || panel == LAND_PANEL || panel == TASK_PANEL ||
                panel == LEVEL_PANEL || panel == DAILY_PANEL || panel == FISH_PANEL;
    float town_gain = panel == NO_PANEL ? 1 : .55f;
    float music = s->level[MIX_MUSIC] * .01f;
    float ambience = s->level[MIX_AMBIENCE] * .01f;
    dance_mix(mixer, game, title ? 0 : music*town_gain, dt);
    town_gain *= 1 - fminf(.97f, 1.5f*mixer->dance_gain);
    if (!paused || title)
        mixer->on_island = game->panel == DESTINATION_PANEL && game->destination.map == TICKI &&
                           IsMusicValid(mixer->tracks[TICKI_THEME].music);
    stream(&mixer->tracks[TITLE_THEME], TITLE_THEME, title ? .85f : 0, music, dt, 0);
    bool christmas = winter && panel != DESTINATION_PANEL && IsMusicValid(mixer->tracks[WINTER_THEME].music);
    float town_level = mixer->on_island && paused ? 0 : music;
    if (title || mixer->on_island) town_gain = 0;
    stream(&mixer->tracks[TOWN_THEME], TOWN_THEME, christmas ? 0 : town_gain, town_level, dt, 0);
    // The musical passages of the Christmas mix are about 9 dB louder.
    stream(&mixer->tracks[WINTER_THEME], WINTER_THEME, christmas ? town_gain : 0, town_level*.34f, dt, 0);
    stream(&mixer->tracks[TICKI_THEME], TICKI_THEME, mixer->on_island ? 1 : 0,
            paused ? 0 : music * .82f, dt, tiki_seconds(game));
    stream(&mixer->tracks[MENU_BED], MENU_BED, menu ? 1 : 0, ambience, dt, 0);
    stream(&mixer->tracks[WATER_BED], WATER_BED, menu ? 0 : 1, ambience, dt, 0);

    // A quick Next or Close ends the previous speaker's reaction.
    AudioCue current = panel == ALLOWANCE_PANEL ? allowance_reaction(game->allowance_line) : CUE_NONE;
    static const AudioCue reactions[] = {CUE_KRABS_LAUGH, CUE_PEARL_HEY};
    for (size_t i = 0; i < sizeof reactions / sizeof *reactions; ++i) {
        Sound clip = mixer->effects[reactions[i]];
        if (current != reactions[i] && IsSoundValid(clip) && IsSoundPlaying(clip)) StopSound(clip);
    }
    // Keep an ongoing line clear even when an effect started first.
    speaking |= mixer->speech.current.active;
    for (int i = 1; i < CUE_COUNT; ++i) {
        if (i == CUE_FEED || i == CUE_DRINK || i == CUE_FLOWERS || i == CUE_SPRITZ) continue;
        Sound sound = mixer->effects[i];
        if (!IsSoundValid(sound)) continue;
        bool play = (int)action == i || (int)street == i || (int)holiday == i || (i == CUE_JAIL_CLOSE && jail) ||
                    (i == CUE_CAKE_BOOM && game->cake.impact && game->panel != DESTINATION_PANEL);
        if (play || IsSoundPlaying(sound))
            SetSoundVolume(sound, effects[i].trim * mixer_effect_level(s,i,speaking));
        if (play && volume) PlaySound(sound);
    }
}

bool mixer_close(Mixer *mixer, const AudioSettings *settings)
{
    save_preferences(mixer, settings, true);
    if (!mixer->ready) return !mixer->unsaved;
    if (IsMusicValid(mixer->dance)) UnloadMusicStream(mixer->dance);
    if (IsSoundValid(mixer->clarinet.sound)) UnloadSound(mixer->clarinet.sound);
    if (IsSoundValid(mixer->bump.sound)) UnloadSound(mixer->bump.sound);
    if (IsSoundValid(mixer->inflate.sound)) UnloadSound(mixer->inflate.sound);
    for (int i = 0; i < 2; ++i)
        if (IsSoundValid(mixer->drums[i])) UnloadSound(mixer->drums[i]);
    for (int i = 0; i < LINE_COUNT; ++i)
        if (IsSoundValid(mixer->speech.lines[i])) UnloadSound(mixer->speech.lines[i]);
    for (int i = 0; i < TRACK_COUNT; ++i)
        if (IsMusicValid(mixer->tracks[i].music)) UnloadMusicStream(mixer->tracks[i].music);
    for (int i = 0; i < RESIDENT_COUNT; ++i) {
        if (IsSoundValid(mixer->meals[i].sound)) UnloadSoundAlias(mixer->meals[i].sound);
        if (IsSoundValid(mixer->drinks[i].sound)) UnloadSoundAlias(mixer->drinks[i].sound);
        for (int j = 0; j < 2; ++j)
            if (IsSoundValid(mixer->gifts[i][j].sound)) UnloadSoundAlias(mixer->gifts[i][j].sound);
    }
    for (int i = 1; i < CUE_COUNT; ++i)
        if (IsSoundValid(mixer->effects[i])) UnloadSound(mixer->effects[i]);
    CloseAudioDevice();
    mixer->ready = false;
    return !mixer->unsaved;
}
