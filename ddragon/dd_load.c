/*
 * Loading a set: the ROM files into MAME's regions, then the graphics
 * regions decoded into 4-bit pixels (two a byte, the left one in the low
 * nibble), after MAME's gfx_layouts in technos/ddragon.cpp and its gfx
 * decoder (a plane's bit at planeoffset + xoffset[x] + yoffset[y] +
 * n * charincrement, bits counted from the most significant bit of each
 * byte, plane 0 the most significant bit of the pixel).
 */
#include "dd_internal.h"

#include <stdlib.h>
#include <string.h>

typedef struct
{
    int width, height;
    int frac_den; /* the region holds the planes in frac_den parts (RGN_FRAC(1, frac_den)) */
    uint32_t planeoffset[4]; /* in bits; a value >= 0x80000000 is RGN_FRAC(1,2) + (value & 0xff) */
    uint32_t xoffset[16];
    uint32_t yoffset[16];
    uint32_t charincrement;
} layout_t;

#define FRAC_HALF(n) (0x80000000u | (n))

/* char_layout: 8x8, RGN_FRAC(1,1), planes STEP4(0,2) */
static const layout_t char_layout = {
    8,
    8,
    1,
    {0, 2, 4, 6},
    {1, 0, 8 * 8 + 1, 8 * 8 + 0, 16 * 8 + 1, 16 * 8 + 0, 24 * 8 + 1, 24 * 8 + 0},
    {0 * 8, 1 * 8, 2 * 8, 3 * 8, 4 * 8, 5 * 8, 6 * 8, 7 * 8},
    32 * 8,
};

/* tile_layout: 16x16, RGN_FRAC(1,2), planes RGN_FRAC(1,2)+0, RGN_FRAC(1,2)+4, 0, 4 */
static const layout_t tile_layout = {
    16,
    16,
    2,
    {FRAC_HALF(0), FRAC_HALF(4), 0, 4},
    {3, 2, 1, 0, 16 * 8 + 3, 16 * 8 + 2, 16 * 8 + 1, 16 * 8 + 0, 32 * 8 + 3, 32 * 8 + 2, 32 * 8 + 1, 32 * 8 + 0,
     48 * 8 + 3, 48 * 8 + 2, 48 * 8 + 1, 48 * 8 + 0},
    {0 * 8, 1 * 8, 2 * 8, 3 * 8, 4 * 8, 5 * 8, 6 * 8, 7 * 8, 8 * 8, 9 * 8, 10 * 8, 11 * 8, 12 * 8, 13 * 8,
     14 * 8, 15 * 8},
    64 * 8,
};

static inline int readbit(const uint8_t *src, uint32_t bitnum)
{
    return (src[bitnum / 8] >> (7 - (bitnum % 8))) & 1;
}

/* Decodes a region (size bytes) into dst: count tiles of width x height
 * pixels; returns count. */
static uint32_t decode(const layout_t *l, const uint8_t *src, uint32_t size, uint8_t *dst)
{
    const uint32_t region_bits = size * 8;
    const uint32_t part_bits = region_bits / (uint32_t)l->frac_den;
    const uint32_t count = part_bits / l->charincrement;
    uint32_t plane[4];
    for (int p = 0; p < 4; p++)
        plane[p] = (l->planeoffset[p] & 0x80000000u) ? region_bits / 2 + (l->planeoffset[p] & 0xff)
                                                     : l->planeoffset[p];
    const uint32_t pixels = (uint32_t)(l->width * l->height);
    for (uint32_t n = 0; n < count; n++)
    {
        uint8_t *out = dst + n * pixels / 2;
        const uint32_t base = n * l->charincrement;
        for (int y = 0; y < l->height; y++)
        {
            for (int x = 0; x < l->width; x += 2)
            {
                uint8_t pair = 0;
                for (int k = 0; k < 2; k++)
                {
                    const uint32_t b = base + l->xoffset[x + k] + l->yoffset[y];
                    int pix = 0;
                    for (int p = 0; p < 4; p++)
                        if (readbit(src, plane[p] + b))
                            pix |= 1 << (3 - p);
                    pair |= (uint8_t)(pix << (4 * k));
                }
                out[(y * l->width + x) / 2] = pair;
            }
        }
    }
    return count;
}

typedef struct
{
    const dd_set_info_t *s;
    uint8_t *region[DD_R_COUNT];
} load_ctx_t;

static uint8_t *dest(void *arg, int i)
{
    load_ctx_t *c = (load_ctx_t *)arg;
    const dd_romfile_t *f = &c->s->files[i];
    if (!c->region[f->region])
        return NULL;
    return c->region[f->region] + f->offset;
}

dd_files_t dd_load(dd_set_id_t set, int v, const dd_io_t *io, const char *dir, void *(*alloc)(uint32_t),
                   void (*free_fn)(void *), const uint8_t **parts, uint32_t *part_sizes)
{
    const dd_set_info_t *s = &dd_sets[set];
    load_ctx_t c;
    c.s = s;
    for (int p = 0; p < DD_P_COUNT; p++)
    {
        parts[p] = NULL;
        part_sizes[p] = 0;
    }
    for (int r = 0; r < DD_R_COUNT; r++)
    {
        c.region[r] = NULL;
        if (!s->region_size[r])
            continue;
        c.region[r] = (uint8_t *)alloc(s->region_size[r]);
        if (!c.region[r])
            goto fail;
        memset(c.region[r], 0, s->region_size[r]);
    }

    const dd_files_t want = dd_variant_files(set, v);
    const dd_files_t got = dd_load_files(set, want, io, dir, dest, &c);
    if (got != want)
    {
        for (int r = 0; r < DD_R_COUNT; r++)
            if (c.region[r])
                free_fn(c.region[r]);
        return got;
    }

    /* the programs and the samples, as they are */
    static const struct
    {
        uint8_t part, region;
    } as_is[] = {
        {DD_P_MAIN, DD_R_MAIN},     {DD_P_SUB, DD_R_SUB},         {DD_P_SOUND, DD_R_SOUND},
        {DD_P_ADPCM1, DD_R_ADPCM1}, {DD_P_ADPCM2, DD_R_ADPCM2},
    };
    for (unsigned k = 0; k < sizeof(as_is) / sizeof(as_is[0]); k++)
    {
        parts[as_is[k].part] = c.region[as_is[k].region];
        part_sizes[as_is[k].part] = s->region_size[as_is[k].region];
        c.region[as_is[k].region] = NULL;
    }

    /* the graphics, decoded */
    static const struct
    {
        uint8_t part, region;
        const layout_t *layout;
    } gfx[] = {
        {DD_P_CHARS, DD_R_CHARS, &char_layout},
        {DD_P_SPRITES, DD_R_SPRITES, &tile_layout},
        {DD_P_TILES, DD_R_TILES, &tile_layout},
    };
    for (unsigned k = 0; k < sizeof(gfx) / sizeof(gfx[0]); k++)
    {
        const uint32_t size = s->region_size[gfx[k].region];
        uint8_t *out = (uint8_t *)alloc(size);
        if (!out)
            goto fail;
        const uint32_t count = decode(gfx[k].layout, c.region[gfx[k].region], size, out);
        parts[gfx[k].part] = out;
        part_sizes[gfx[k].part] = count * (uint32_t)(gfx[k].layout->width * gfx[k].layout->height) / 2;
        free_fn(c.region[gfx[k].region]);
        c.region[gfx[k].region] = NULL;
    }
    return got;

fail:
    for (int r = 0; r < DD_R_COUNT; r++)
        if (c.region[r])
            free_fn(c.region[r]);
    for (int p = 0; p < DD_P_COUNT; p++)
    {
        if (parts[p])
            free_fn((void *)parts[p]);
        parts[p] = NULL;
        part_sizes[p] = 0;
    }
    return 0;
}

/* ---------------------------------------------------------------------------
 * A window of a part at a time (the flash store, pico_shared's
 * flashstore_core.h), the same bytes as dd_load's: the regions are zero where
 * no file is; a char (32 bytes) comes from the 32 bytes at the same place of
 * its region, a 16x16 tile (128 bytes) from 64 bytes at the same place of
 * each half (RGN_FRAC(1,2)): the slices go after the window, the first half's
 * then the second's, and decode() takes them as the region.
 * ------------------------------------------------------------------------ */
void dd_part_sizes(dd_set_id_t set, int v, uint32_t *sizes)
{
    (void)v;
    const dd_set_info_t *s = &dd_sets[set];
    for (int p = 0; p < DD_P_COUNT; p++)
        sizes[p] = 0;
    sizes[DD_P_MAIN] = s->region_size[DD_R_MAIN];
    sizes[DD_P_SUB] = s->region_size[DD_R_SUB];
    sizes[DD_P_SOUND] = s->region_size[DD_R_SOUND];
    sizes[DD_P_ADPCM1] = s->region_size[DD_R_ADPCM1];
    sizes[DD_P_ADPCM2] = s->region_size[DD_R_ADPCM2];
    sizes[DD_P_CHARS] = s->region_size[DD_R_CHARS];
    sizes[DD_P_SPRITES] = s->region_size[DD_R_SPRITES];
    sizes[DD_P_TILES] = s->region_size[DD_R_TILES];
}

typedef struct
{
    const dd_set_info_t *s;
    dd_files_t want;
} files_ctx_t;

/* file i: its region (the key), in one run from its offset */
static int file_runs(void *ctx, int i, uint32_t *size, uint32_t *crc, fs_run_t *runs)
{
    const files_ctx_t *c = (const files_ctx_t *)ctx;
    if (!(c->want >> i & 1))
        return 0;
    const dd_romfile_t *f = &c->s->files[i];
    *size = f->size;
    *crc = f->crc;
    runs[0] = (fs_run_t){f->region, 0, f->size, f->offset};
    return 1;
}

int dd_load_window(dd_set_id_t set, int v, const fs_reader_t *rd, const fs_locs_t *locs, fs_stream_t *st,
                   const uint8_t *extra, int part, uint32_t ofs, uint32_t size, uint8_t *buf)
{
    (void)extra;
    const dd_set_info_t *s = &dd_sets[set];
    uint32_t sizes[DD_P_COUNT];
    dd_part_sizes(set, v, sizes);
    if (part < 0 || part >= DD_P_COUNT || !size || ofs + size > sizes[part])
        return 0;
    static const uint8_t region_of[DD_P_COUNT] = {
        [DD_P_MAIN] = DD_R_MAIN,       [DD_P_SUB] = DD_R_SUB,         [DD_P_SOUND] = DD_R_SOUND,
        [DD_P_CHARS] = DD_R_CHARS,     [DD_P_SPRITES] = DD_R_SPRITES, [DD_P_TILES] = DD_R_TILES,
        [DD_P_ADPCM1] = DD_R_ADPCM1,   [DD_P_ADPCM2] = DD_R_ADPCM2,
    };
    const int r = region_of[part];
    fs_window_t w;
    memset(&w, 0, sizeof(w));
    uint8_t *raw = NULL;
    const layout_t *layout = NULL;
    if (part == DD_P_CHARS)
    {
        if ((ofs | size) & 31)
            return 0;
        raw = buf + size;
        memset(raw, 0, size);
        w.want[0] = (fs_want_t){r, ofs, ofs + size, raw, 1, 0};
        w.nwant = 1;
        layout = &char_layout;
    }
    else if (part == DD_P_SPRITES || part == DD_P_TILES)
    {
        if ((ofs | size) & 127)
            return 0;
        const uint32_t half = s->region_size[r] / 2, n = size / 2;
        raw = buf + size;
        memset(raw, 0, size);
        w.want[0] = (fs_want_t){r, ofs / 2, ofs / 2 + n, raw, 1, 0};
        w.want[1] = (fs_want_t){r, half + ofs / 2, half + ofs / 2 + n, raw + n, 1, 0};
        w.nwant = 2;
        layout = &tile_layout;
    }
    else
    {
        memset(buf, 0, size);
        w.want[0] = (fs_want_t){r, ofs, ofs + size, buf, 1, 0};
        w.nwant = 1;
    }
    files_ctx_t c = {s, dd_variant_files(set, v)};
    w.file = file_runs;
    w.ctx = &c;
    w.nfiles = s->nfiles;
    if (!fs_window_fill(&w, rd, locs, st))
        return 0;
    if (layout)
        decode(layout, raw, size, buf);
    return 1;
}
