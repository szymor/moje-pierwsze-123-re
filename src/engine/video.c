#include "engine/video.h"

#include <SDL3/SDL.h>

#ifdef MP123_VIDEO
#include <libavcodec/avcodec.h>

#include "util/bytes.h"

struct Video {
    Uint8 *file;
    Avi avi;
    AVCodecContext *codec;
    AVPacket *packet;
    AVFrame *frame;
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
        v->pixels = SDL_calloc(pixels, sizeof *v->pixels);
        if (v->pixels) return v;
    }
    video_close(v);
    return NULL;
}

void video_close(Video *v)
{
    if (!v) return;
    av_frame_free(&v->frame);
    av_packet_free(&v->packet);
    avcodec_free_context(&v->codec);
    avi_free(&v->avi);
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

static Uint16 rgb565(int r, int g, int b)
{
    return (Uint16)(SDL_clamp(r, 0, 255) >> 3 << 11 | SDL_clamp(g, 0, 255) >> 2 << 5 | SDL_clamp(b, 0, 255) >> 3);
}

/* One colour plane of Indeo 3 at a pixel, times 64. A sample covers 4 x 4 pixels; between their centres it is bilinear. */
static int colour_at(const AVFrame *f, int plane, int x, int y)
{
    int w = (f->width + 3) / 4, h = (f->height + 3) / 4, across = 2 * x + 5, down = 2 * y + 5; /* in eighths, + 1 */
    int x0 = SDL_clamp(across / 8 - 1, 0, w - 1), x1 = SDL_min(across / 8, w - 1), fx = across % 8;
    int y0 = SDL_clamp(down / 8 - 1, 0, h - 1), y1 = SDL_min(down / 8, h - 1), fy = down % 8;
    const Uint8 *a = f->data[plane] + y0 * f->linesize[plane], *b = f->data[plane] + y1 * f->linesize[plane];
    return (8 - fy) * ((8 - fx) * a[x0] + fx * a[x1]) + fy * ((8 - fx) * b[x0] + fx * b[x1]);
}

/* BT.601 with black at 16 and white at 235, as FFmpeg takes it. */
static Uint16 from_yuv(const AVFrame *f, int x, int y)
{
    int l = 298 * 64 * (f->data[0][y * f->linesize[0] + x] - 16) + (1 << 13);
    int u = colour_at(f, 1, x, y) - 128 * 64, v = colour_at(f, 2, x, y) - 128 * 64;
    return rgb565((l + 409 * v) / (1 << 14), (l - 100 * u - 208 * v) / (1 << 14), (l + 516 * u) / (1 << 14));
}

/* The decoders' three formats. Done here, so that every version of FFmpeg gives the same colours. */
static void convert(Video *v)
{
    const AVFrame *f = v->frame;
    int w = v->avi.width, h = v->avi.height;
    if (f->width != w || f->height != h) return;
    for (int y = 0; y < h; y++) {
        const Uint8 *row = f->data[0] + y * f->linesize[0];
        for (int x = 0; x < w; x++) {
            Uint16 *out = &v->pixels[y * w + x];
            if (f->format == AV_PIX_FMT_RGB24) {
                *out = rgb565(row[3 * x], row[3 * x + 1], row[3 * x + 2]);
            } else if (f->format == AV_PIX_FMT_RGB555LE) {
                unsigned c = rd16(row + 2 * x);
                *out = (Uint16)((c & 0x7FE0) << 1 | (c >> 4 & 0x20) | (c & 0x1F)); /* green's top bit again below it */
            } else if (f->format == AV_PIX_FMT_YUV410P) {
                *out = from_yuv(f, x, y);
            }
        }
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
