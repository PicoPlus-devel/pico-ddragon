/*
 * Double Dragon and Double Dragon II: the picture, after MAME's
 * technos/ddragon_v.cpp (license BSD-3-Clause; Philip Bennett, Carlos A.
 * Lozano, Rob Rosenbrock, Phil Stroffolino, Ernesto Corvi, David Haywood,
 * R. Belmont).
 *
 * Three layers, back to front:
 *   - the background: 512x512 pixels of 16x16 tiles (32x32 of them, in four
 *     16x16 quarters), scrolled by 9-bit X and Y; colours 256-383;
 *   - the sprites: 5 bytes each in sprite RAM, 16x16, 16x32, 32x16 or 32x32
 *     pixels, later ones on top; pen 0 is transparent; colours 128-255;
 *   - the text layer: 32x32 tiles of 8x8, fixed; pen 0 transparent;
 *     colours 0-127.
 * Both tile layers are shown 8 lines down (MAME's scrolldy of -8): the
 * picture's line 0 is line 8 of the layer.
 *
 * The palette is xBGR444, the low bytes (green, red) at 1000-11ff and the
 * high ones (blue) at 1200-13ff; it is turned into the canvas's format once
 * per frame when it has changed.
 *
 * Drawn in bands of rows (dd_render_rows): each band complete, background,
 * sprites and text, before the next. The graphics are 4-bit pixels in memory
 * (dd_load.c), read a row of a tile at a time.
 */
#include "dd_internal.h"

/* The palette in the canvas's format. */
static uint16_t DD_RAM_DATA pal16[384];

/* The sprites of the frame, as 16x16 tiles on the screen. */
typedef struct
{
    int16_t x, y;
    uint16_t code;
    uint8_t color, flip; /* flip: bit 0 X, bit 1 Y */
} spr_tile_t;

#define MAX_SPR_TILES 512
static spr_tile_t DD_RAM_DATA spr[MAX_SPR_TILES];
static int nspr;

void dd_video_init(void)
{
    nspr = 0;
}

void dd_video_reset(void)
{
    nspr = 0;
    m.palette_dirty = 1;
}

static inline uint16_t to_canvas(int r4, int g4, int b4)
{
    const int r5 = (r4 << 1) | (r4 >> 3), g5 = (g4 << 1) | (g4 >> 3), b5 = (b4 << 1) | (b4 >> 3);
    switch (m.fmt)
    {
    case DD_FMT_RGB444:
        return (uint16_t)((r4 << 8) | (g4 << 4) | b4);
    case DD_FMT_RGB565:
        return (uint16_t)((r5 << 11) | (((g4 << 2) | (g4 >> 2)) << 5) | b5);
    case DD_FMT_RGB555:
    default:
        return (uint16_t)((r5 << 10) | (g5 << 5) | b5);
    }
}

static void rebuild_palette(void)
{
    for (int i = 0; i < 384; i++)
    {
        /* xBGR_444: the low byte GGGGRRRR, the high byte ----BBBB */
        const uint8_t lo = m.palette[i], hi = m.palette_ext[i];
        pal16[i] = to_canvas(lo & 0x0f, lo >> 4, hi & 0x0f);
    }
    m.palette_dirty = 0;
    m.stats.palette_rebuilds++;
}

static inline void add_tile(int code, int color, int flipx, int flipy, int sx, int sy)
{
    /* off the picture: nothing to draw */
    if (sx <= -16 || sx >= DD_W || sy <= -16 || sy >= DD_H)
        return;
    if (nspr >= MAX_SPR_TILES)
        return;
    spr_tile_t *t = &spr[nspr++];
    t->x = (int16_t)sx;
    t->y = (int16_t)sy;
    t->code = (uint16_t)(code % (int)m.nsprites);
    t->color = (uint8_t)color;
    t->flip = (uint8_t)((flipx ? 1 : 0) | (flipy ? 2 : 0));
}

/* MAME's draw_sprites, into the frame's list (flip screen is not emulated) */
void DD_HOT(dd_render_begin)(void)
{
    if (m.set < 0)
        return;
    if (m.palette_dirty)
        rebuild_palette();

    nspr = 0;
    const uint8_t *src = m.spriteram;
    const int dd2 = (m.set == DD_SET_DDRAGON2);
    for (uint32_t i = 0; i + 5 <= sizeof(m.spriteram); i += 5)
    {
        int attr = src[i + 1];
        if (!(attr & 0x80)) /* visible */
            continue;
        int sx = 240 - src[i + 4] + ((attr & 2) << 7);
        int sy = 232 - src[i + 0] + ((attr & 1) << 8);
        int size = (attr & 0x30) >> 4;
        int flipx = attr & 8;
        int flipy = attr & 4;
        int dx = -16, dy = -16;
        int which, color;

        if (dd2) /* Double Dragon 2 */
        {
            color = src[i + 2] >> 5;
            which = src[i + 3] | ((src[i + 2] & 0x1f) << 8);
        }
        else
        {
            color = src[i + 2] >> 4;
            which = src[i + 3] | ((src[i + 2] & 0x0f) << 8);
        }

        which &= ~size;

        switch (size)
        {
        case 0: /* normal */
            add_tile(which + 0, color, flipx, flipy, sx, sy);
            break;
        case 1: /* double y */
            add_tile(which + 0, color, flipx, flipy, sx, sy + dy);
            add_tile(which + 1, color, flipx, flipy, sx, sy);
            break;
        case 2: /* double x */
            add_tile(which + 0, color, flipx, flipy, sx + dx, sy);
            add_tile(which + 2, color, flipx, flipy, sx, sy);
            break;
        case 3:
            add_tile(which + 0, color, flipx, flipy, sx + dx, sy + dy);
            add_tile(which + 1, color, flipx, flipy, sx + dx, sy);
            add_tile(which + 2, color, flipx, flipy, sx, sy + dy);
            add_tile(which + 3, color, flipx, flipy, sx, sy);
            break;
        }
    }
    m.stats.sprites_drawn = (uint32_t)nspr;
}

/* One row of a 16-pixel tile (8 bytes, two pixels a byte, the left one in
 * the low nibble), pixels `from`..`to`-1 of it, to dst. */
static inline void DD_HOT(bg_span)(uint16_t *dst, const uint8_t *line, const uint16_t *pal, int from, int to,
                                   int flipx)
{
    if (!flipx)
    {
        int c = from;
        if (c & 1)
        {
            *dst++ = pal[line[c >> 1] >> 4];
            c++;
        }
        for (; c + 1 < to; c += 2)
        {
            const uint8_t b = line[c >> 1];
            dst[0] = pal[b & 15];
            dst[1] = pal[b >> 4];
            dst += 2;
        }
        if (c < to)
            *dst = pal[line[c >> 1] & 15];
    }
    else
    {
        /* pixel c of the flipped row is pixel 15 - c of the tile */
        for (int c = from; c < to; c++)
        {
            const int t = 15 - c;
            *dst++ = pal[(line[t >> 1] >> ((t & 1) * 4)) & 15];
        }
    }
}

/* The background, rows y0..y1-1. */
static void DD_HOT(draw_bg)(uint16_t *fb, int stride, int y0, int y1)
{
    const int scrollx = (m.scrollx_hi << 8) | m.scrollx_lo;
    const int scrolly = (m.scrolly_hi << 8) | m.scrolly_lo;
    const uint8_t *gfx = m.part[DD_P_TILES];
    const uint32_t tile_mask = m.ntiles - 1; /* a power of two: 2048 */
    for (int y = y0; y < y1; y++)
    {
        uint16_t *dst = fb + (y - y0) * stride;
        const int py = (y + 8 + scrolly) & 511;
        const int row = py >> 4, ty = py & 15;
        /* background_scan: the memory offset of (col, row) */
        const int rowbits = ((row & 0x0f) << 4) | ((row & 0x10) << 5);
        int px = scrollx & 511;
        int x = 0;
        while (x < DD_W)
        {
            const int col = px >> 4, tx = px & 15;
            const int idx = (col & 0x0f) | ((col & 0x10) << 4) | rowbits;
            const uint8_t attr = m.bgram[idx * 2];
            const uint32_t code = (m.bgram[idx * 2 + 1] | ((attr & 0x07) << 8)) & tile_mask;
            const uint16_t *pal = pal16 + 256 + ((attr >> 3) & 0x07) * 16;
            const int r = (attr & 0x80) ? 15 - ty : ty;
            int n = 16 - tx;
            if (n > DD_W - x)
                n = DD_W - x;
            bg_span(dst + x, gfx + code * 128 + r * 8, pal, tx, tx + n, attr & 0x40);
            x += n;
            px = (px + n) & 511;
        }
    }
}

/* The sprites' rows y0..y1-1. */
static void DD_HOT(draw_sprites)(uint16_t *fb, int stride, int y0, int y1)
{
    const uint8_t *gfx = m.part[DD_P_SPRITES];
    for (int i = 0; i < nspr; i++)
    {
        const spr_tile_t *t = &spr[i];
        int ya = t->y > y0 ? t->y : y0;
        int yb = t->y + 16 < y1 ? t->y + 16 : y1;
        if (ya >= yb)
            continue;
        const uint16_t *pal = pal16 + 128 + t->color * 16;
        const uint8_t *tile = gfx + (uint32_t)t->code * 128;
        int xa = t->x < 0 ? -t->x : 0;
        int xb = t->x + 16 > DD_W ? DD_W - t->x : 16;
        for (int y = ya; y < yb; y++)
        {
            const int r = (t->flip & 2) ? 15 - (y - t->y) : (y - t->y);
            const uint8_t *line = tile + r * 8;
            uint16_t *dst = fb + (y - y0) * stride + t->x;
            for (int k = xa; k < xb; k++)
            {
                const int c = (t->flip & 1) ? 15 - k : k;
                const int pen = (line[c >> 1] >> ((c & 1) * 4)) & 15;
                if (pen)
                    dst[k] = pal[pen];
            }
        }
    }
}

/* The text layer's rows y0..y1-1. */
static void DD_HOT(draw_fg)(uint16_t *fb, int stride, int y0, int y1)
{
    const uint8_t *gfx = m.part[DD_P_CHARS];
    const int nchars = (int)m.nchars;
    for (int y = y0; y < y1; y++)
    {
        uint16_t *dst = fb + (y - y0) * stride;
        const int py = (y + 8) & 255;
        const int row = py >> 3, ty = py & 7;
        for (int col = 0; col < 32; col++)
        {
            const int idx = row * 32 + col;
            const uint8_t attr = m.fgram[idx * 2];
            const int code = (m.fgram[idx * 2 + 1] | ((attr & 0x07) << 8)) % nchars;
            const uint8_t *line = gfx + (uint32_t)code * 32 + ty * 4;
            const uint32_t pixels = (uint32_t)line[0] | ((uint32_t)line[1] << 8) | ((uint32_t)line[2] << 16) |
                                    ((uint32_t)line[3] << 24);
            if (!pixels)
                continue;
            const uint16_t *pal = pal16 + (attr >> 5) * 16;
            uint16_t *d = dst + col * 8;
            for (int k = 0; k < 8; k++)
            {
                const int pen = (pixels >> (4 * k)) & 15;
                if (pen)
                    d[k] = pal[pen];
            }
        }
    }
}

void DD_HOT(dd_render_rows)(uint16_t *fb, int stride, int y0, int y1)
{
    if (m.set < 0)
        return;
    if (y1 > DD_H)
        y1 = DD_H;
    if (y0 >= y1)
        return;
    DD_PROF_START(t0);
    draw_bg(fb, stride, y0, y1);
    DD_PROF_ADD(5, t0);
    DD_PROF_START(t1);
    draw_sprites(fb, stride, y0, y1);
    DD_PROF_ADD(6, t1);
    draw_fg(fb, stride, y0, y1);
    DD_PROF_ADD(4, t0);
}
