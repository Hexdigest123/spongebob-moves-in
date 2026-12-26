#include "platform/intro.h"

#include <stdio.h>

#if !TOWN_VIDEO

bool check_movies(void)
{
    puts("Smoke test: skipped movies (TOWN_VIDEO=OFF)");
    return true;
}

unsigned available_movies(void)
{
    return 0;
}

bool play_intro(AudioSettings *settings, Movie movie)
{
    (void)settings;
    (void)movie;
    return true;
}

#else

#include <math.h>
#include <stdlib.h>

#include <raylib.h>
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>

typedef struct {
    AVFormatContext *file;
    AVCodecContext *codec;
    AVStream *stream;
    AVPacket *packet;
    AVFrame *frame;
    int packet_limit; // Positive only when probing the start of a movie.
} Track;

static void close_track(Track *track)
{
    av_frame_free(&track->frame);
    av_packet_free(&track->packet);
    avcodec_free_context(&track->codec);
    avformat_close_input(&track->file);
}

static bool open_track(Track *track, const char *path, enum AVMediaType type)
{
    if (avformat_open_input(&track->file, path, NULL, NULL) < 0 ||
        avformat_find_stream_info(track->file, NULL) < 0) return false;
    const AVCodec *decoder = NULL;
    int index = av_find_best_stream(track->file, type, -1, -1, &decoder, 0);
    if (index < 0) return false;
    track->stream = track->file->streams[index];
    track->packet = av_packet_alloc();
    track->frame = av_frame_alloc();
    track->codec = avcodec_alloc_context3(decoder);
    return track->packet && track->frame && track->codec &&
           avcodec_parameters_to_context(track->codec, track->stream->codecpar) >= 0 &&
           avcodec_open2(track->codec, decoder, NULL) >= 0;
}

static bool next_frame(Track *track)
{
    for (;;) {
        int result = avcodec_receive_frame(track->codec, track->frame);
        if (result != AVERROR(EAGAIN)) return result == 0;
        if (track->packet_limit && --track->packet_limit == 0) return false;
        result = av_read_frame(track->file, track->packet);
        if (result == AVERROR_EOF) {
            result = avcodec_send_packet(track->codec, NULL);
        } else if (result >= 0) {
            if (track->packet->stream_index == track->stream->index)
                result = avcodec_send_packet(track->codec, track->packet);
            av_packet_unref(track->packet);
        }
        if (result < 0) return false;
    }
}

static double timestamp(const Track *track)
{
    return track->frame->best_effort_timestamp * av_q2d(track->stream->time_base);
}

// Each short fits in one sound. Use a separate forward pass so
// playback never waits for a free audio buffer or a running device clock.
// A null destination probes only the first converted samples.
static bool soundtrack(const char *path, double duration, Sound *sound)
{
    Track audio = {.packet_limit = sound ? 0 : 256};
    bool ok = false;
    SwrContext *converter = NULL;
    uint8_t *pcm = NULL;
    AVChannelLayout stereo = AV_CHANNEL_LAYOUT_STEREO;
    if (!open_track(&audio, path, AVMEDIA_TYPE_AUDIO)) goto done;
    int rate = audio.codec->sample_rate;
    if (rate <= 0 || rate > 96000 ||
        swr_alloc_set_opts2(&converter, &stereo, AV_SAMPLE_FMT_S16, rate,
                            &audio.codec->ch_layout, audio.codec->sample_fmt, rate,
                            0, NULL) < 0 || swr_init(converter) < 0) goto done;
    int count = (int)ceil(duration * rate);
    pcm = calloc(count, 4);
    if (!pcm) goto done;
    int end = 0;
    while (next_frame(&audio)) {
        double pts = timestamp(&audio);
        if (pts < 0 || pts >= duration) continue;
        int offset = (int)round(pts * rate);
        uint8_t *output = pcm + 4 * offset;
        int n = swr_convert(converter, &output, count - offset,
                            (const uint8_t **)audio.frame->extended_data, audio.frame->nb_samples);
        if (n < 0) goto done;
        if (!sound && n > 0) {
            ok = true;
            break;
        }
        end = offset + n;
    }
    if (sound && end > 0) {
        *sound = LoadSoundFromWave((Wave){end, rate, 16, 2, pcm});
        ok = IsSoundValid(*sound);
    }
done:
    free(pcm);
    swr_free(&converter);
    close_track(&audio);
    return ok;
}

static bool draw_intro(Texture2D picture, float aspect, bool muted)
{
    float width = GetScreenWidth(), height = GetScreenHeight();
    float w = fminf(width, height * aspect), h = w / aspect;
    float scale = fmaxf(1, fminf(width / 1280, height / 720));
    Rectangle skip = {width - 116*scale, height - 58*scale, 96*scale, 38*scale};
    bool hover = CheckCollisionPointRec(GetMousePosition(), skip);
    BeginDrawing();
    ClearBackground(BLACK);
    DrawTexturePro(picture, (Rectangle){0, 0, picture.width, picture.height},
                   (Rectangle){(width - w)/2, (height - h)/2, w, h}, (Vector2){0}, 0, WHITE);
    DrawRectangleRounded(skip, 1, 12, hover ? SKYBLUE : (Color){10, 52, 72, 220});
    int size = (int)roundf(20*scale);
    DrawText("Skip", (int)(skip.x + (skip.width - MeasureText("Skip", size))/2),
             (int)(skip.y + 9*scale), size, hover ? BLACK : WHITE);
    if (muted) DrawText("M: Unmute", (int)(22*scale), (int)(height - 48*scale), size, WHITE);
    EndDrawing();
    return IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_ESCAPE) ||
           (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), skip));
}

static bool movie_path(Movie movie, char *path, size_t capacity)
{
    static const char *const files[MOVIE_COUNT] = {
        [MOVIE_INTRO] = "moves-in/shared/video/1_intro.m4v",
        [MOVIE_PATRICK] = "moves-in/characters/patrick/video/4_patrick.m4v",
        [MOVIE_SQUIDWARD] = "moves-in/characters/squidward/video/6_squidward.m4v",
        [MOVIE_SANDY] = "moves-in/characters/sandy/video/2_sandy.m4v",
        [MOVIE_PLANKTON] = "moves-in/characters/plankton/video/3_plankton.m4v",
        [MOVIE_KRABS] = "moves-in/characters/mr-krabs/video/5_krabs.m4v",
        [MOVIE_SPONGEBOB] = "moves-in/characters/spongebob/video/7_spongebob.m4v"
    };
    if ((unsigned)movie >= MOVIE_COUNT || !files[movie]) return false;
    int len = snprintf(path, capacity, "%sassets/%s", GetApplicationDirectory(), files[movie]);
    return len >= 0 && (size_t)len < capacity && FileExists(path);
}

unsigned available_movies(void)
{
    unsigned mask = 0;
    char path[4096];
    for (unsigned i = 0; i < MOVIE_COUNT; ++i)
        if (movie_path(i, path, sizeof path)) mask |= 1u << i;
    return mask;
}

static bool convert_frame(struct SwsContext *scale, AVFrame *frame, Image pixels)
{
    uint8_t *out[4] = {pixels.data};
    int stride[4] = {4 * pixels.width};
    return frame->width == pixels.width && frame->height == pixels.height &&
           sws_scale(scale, (const uint8_t *const *)frame->data, frame->linesize,
                     0, pixels.height, out, stride) == pixels.height;
}

static bool run_movie(AudioSettings *settings, const char *path)
{
    bool probe = !settings;
    Track video = {.packet_limit = probe ? 256 : 0};
    struct SwsContext *scale = NULL;
    Texture2D picture = {0};
    Image pixels = {0};
    Sound sound = {0};
    bool proceed = !probe;
    if (!open_track(&video, path, AVMEDIA_TYPE_VIDEO) || !next_frame(&video)) goto done;
    double duration = video.file->duration / (double)AV_TIME_BASE;
    if (duration <= 0 || duration > 60) goto done;
    AVFrame *frame = video.frame;
    int w = frame->width, h = frame->height;
    AVRational sar = av_guess_sample_aspect_ratio(video.file, video.stream, frame);
    float aspect = (float)w / h * (sar.num > 0 ? av_q2d(sar) : 1);
    scale = sws_getContext(w, h, frame->format, w, h, AV_PIX_FMT_RGBA,
                           SWS_BILINEAR, NULL, NULL, NULL);
    if (!scale) goto done;
    pixels = GenImageColor(w, h, BLACK);
    if (!pixels.data) goto done;
    if (probe) {
        proceed = convert_frame(scale, frame, pixels) && soundtrack(path, duration, NULL);
        goto done;
    }
    picture = LoadTextureFromImage(pixels);
    if (!IsTextureValid(picture)) goto done;
    SetTextureFilter(picture, TEXTURE_FILTER_BILINEAR);
    // The application owns the audio device. Keep playback synchronized even
    // while muted, so unmuting never restarts the dialogue.
    if (IsAudioDeviceReady()) soundtrack(path, duration, &sound);
    float volume = settings->level[MIX_MOVIE] * .008f;
    if (IsSoundValid(sound)) SetSoundVolume(sound, settings->muted ? 0 : volume);

    bool pending = true, playing = false, started = false;
    double elapsed = 0, last = GetTime();
    for (;;) {
        if (WindowShouldClose()) {
            proceed = false;
            break;
        }
        double now = GetTime();
        bool focused = IsWindowFocused() && !IsWindowMinimized();
        // The first input sample still belongs to the triggering game frame.
        if (started && focused && IsKeyPressed(KEY_F11)) ToggleBorderlessWindowed();
        if (started && focused && IsKeyPressed(KEY_M)) {
            settings->muted = !settings->muted;
            if (IsSoundValid(sound)) SetSoundVolume(sound, settings->muted ? 0 : volume);
        }
        if (playing) elapsed += now - last;
        last = now;
        if (elapsed >= duration) break;
        if (focused != playing && IsSoundValid(sound)) {
            if (!focused) PauseSound(sound);
            else if (started) ResumeSound(sound);
            else PlaySound(sound);
        }
        playing = focused;
        started |= playing;
        while (pending && timestamp(&video) <= elapsed) {
            if (!convert_frame(scale, frame, pixels)) goto done;
            UpdateTexture(picture, pixels.data);
            pending = next_frame(&video);
            if (!pending && elapsed + 0.25 < duration) goto done;
        }
        if (draw_intro(picture, aspect, settings->muted) && focused) {
            proceed = !WindowShouldClose();
            break;
        }
    }
done:
    if (IsSoundValid(sound)) UnloadSound(sound);
    if (picture.id) UnloadTexture(picture);
    if (pixels.data) UnloadImage(pixels);
    sws_freeContext(scale);
    close_track(&video);
    return proceed;
}

bool play_intro(AudioSettings *settings, Movie movie)
{
    char path[4096];
    return !movie_path(movie, path, sizeof path) || run_movie(settings, path);
}

bool check_movies(void)
{
    av_log_set_level(AV_LOG_ERROR);
    for (int i = 0; i < MOVIE_COUNT; ++i) {
        char path[4096] = {0};
        if (!movie_path(i, path, sizeof path) || !run_movie(NULL, path)) {
            fprintf(stderr, "Smoke test: cannot decode audio/video: %s\n", path);
            return false;
        }
    }
    printf("Smoke test: decoded video and audio from %d movies\n", MOVIE_COUNT);
    return true;
}

#endif
