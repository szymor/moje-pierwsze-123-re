#include "engine/video.h"

#include <SDL3/SDL.h>

#ifdef MP123_VIDEO
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>

struct Video {
    Uint8 *file;
    Avi avi;
    AVCodecContext *codec;
    AVPacket *packet;
    AVFrame *frame;
    struct SwsContext *to_rgb;
    Uint8 *rgb;     /* three bytes a pixel */
    Uint16 *pixels; /* what is shown */
    int next;       /* picture to decode */
};

static const struct {
    char name[5];
    enum AVCodecID id;
} CODECS[] = { { "CRAM", AV_CODEC_ID_MSVIDEO1 }, { "CVID", AV_CODEC_ID_CINEPAK }, { "IV32", AV_CODEC_ID_INDEO3 } };

static bool open_codec(Video *v)
{
    const AVCodec *codec = NULL;
    for (size_t i = 0; i < SDL_arraysize(CODECS); i++)
        if (SDL_strcasecmp(CODECS[i].name, v->avi.codec) == 0) codec = avcodec_find_decoder(CODECS[i].id);
    if (!codec) return SDL_SetError("no decoder for %s", v->avi.codec);
    v->codec = avcodec_alloc_context3(codec);
    v->packet = av_packet_alloc();
    v->frame = av_frame_alloc();
    if (!v->codec || !v->packet || !v->frame) return SDL_OutOfMemory();
    v->codec->width = v->avi.width;
    v->codec->height = v->avi.height;
    v->codec->bits_per_coded_sample = v->avi.bits;
    v->codec->thread_count = 1;
    if (avcodec_open2(v->codec, codec, NULL) < 0) return SDL_SetError("decoder does not start");
    return true;
}

Video *video_open(Vfs *vfs, const char *path)
{
    size_t size;
    Video *v = SDL_calloc(1, sizeof *v);
    if (!v) return NULL;
    v->file = vfs_read_game(vfs, path, &size);
    if (v->file && avi_load(&v->avi, v->file, size) && open_codec(v)) {
        size_t pixels = (size_t)v->avi.width * (size_t)v->avi.height;
        v->rgb = SDL_calloc(pixels, 3);
        v->pixels = SDL_calloc(pixels, sizeof *v->pixels);
        if (v->rgb && v->pixels) return v;
    }
    video_close(v);
    return NULL;
}

void video_close(Video *v)
{
    if (!v) return;
    sws_freeContext(v->to_rgb);
    av_frame_free(&v->frame);
    av_packet_free(&v->packet);
    avcodec_free_context(&v->codec);
    avi_free(&v->avi);
    SDL_free(v->rgb);
    SDL_free(v->pixels);
    SDL_free(v->file);
    SDL_free(v);
}

/* Pictures hold changes to the one before, so each must be decoded. */
static bool decode(Video *v, const AviPicture *p)
{
    if (!p->size || p->size > SDL_MAX_SINT32 / 2 || av_new_packet(v->packet, (int)p->size) < 0) return false;
    SDL_memcpy(v->packet->data, v->file + p->offset, p->size);
    bool ok = avcodec_send_packet(v->codec, v->packet) >= 0;
    av_packet_unref(v->packet);
    return ok && avcodec_receive_frame(v->codec, v->frame) >= 0;
}

static void convert(Video *v)
{
    int w = v->avi.width, h = v->avi.height;
    const AVFrame *f = v->frame;
    if (f->width != w || f->height != h) return;
    v->to_rgb = sws_getCachedContext(v->to_rgb, w, h, f->format, w, h, AV_PIX_FMT_RGB24,
                                     SWS_BILINEAR | SWS_ACCURATE_RND | SWS_BITEXACT, NULL, NULL, NULL);
    Uint8 *out[4] = { v->rgb };
    int pitch[4] = { 3 * w };
    if (!v->to_rgb || sws_scale(v->to_rgb, (const Uint8 *const *)f->data, f->linesize, 0, h, out, pitch) != h) return;
    for (size_t i = 0; i < (size_t)w * (size_t)h; i++) {
        const Uint8 *c = v->rgb + 3 * i;
        v->pixels[i] = (Uint16)(c[0] >> 3 << 11 | c[1] >> 2 << 5 | c[2] >> 3);
    }
}

void video_seek(Video *v, int picture)
{
    bool changed = false;
    while (v->next <= picture && v->next < v->avi.count)
        if (decode(v, &v->avi.pictures[v->next++])) changed = true;
    if (changed) convert(v);
}

const Avi *video_avi(const Video *v) { return &v->avi; }

void video_draw(const Video *v, Uint16 *out, int w, int h, int x, int y)
{
    int width = SDL_min(v->avi.width, w - x);
    for (int row = 0; row < v->avi.height && y + row < h && width > 0; row++)
        SDL_memcpy(out + (y + row) * w + x, v->pixels + row * v->avi.width, (size_t)width * sizeof *out);
}

#else

Video *video_open(Vfs *vfs, const char *path)
{
    (void)vfs, (void)path;
    SDL_SetError("built without FFmpeg");
    return NULL;
}

void video_close(Video *v) { (void)v; }
const Avi *video_avi(const Video *v) { return (void)v, NULL; }
void video_seek(Video *v, int picture) { (void)v, (void)picture; }
void video_draw(const Video *v, Uint16 *out, int w, int h, int x, int y)
{
    (void)v, (void)out, (void)w, (void)h, (void)x, (void)y;
}

#endif
