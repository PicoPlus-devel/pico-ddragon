/*
 * A set's version for the flash store (pico_shared's flashstore_core.h): its
 * parts, and how to build a window of each from the ROM files. The board's
 * main.cpp and the host harness use it alike.
 */
#include <stdio.h>
#include <string.h>

#include "dd.h"

#define LAYOUT 1 /* the parts' format (dd_load.c); a change invalidates every copy */

static void *rd_open(void *ctx, const char *path)
{
    const dd_io_t *io = (const dd_io_t *)ctx;
    return io->open(io->ctx, path);
}

static int rd_read_at(void *ctx, void *file, uint32_t ofs, void *buf, uint32_t len)
{
    const dd_io_t *io = (const dd_io_t *)ctx;
    return io->read_at(io->ctx, file, ofs, buf, len);
}

static void rd_close(void *ctx, void *file)
{
    const dd_io_t *io = (const dd_io_t *)ctx;
    io->close(io->ctx, file);
}

/* the version's files found */
static int prepare(fs_set_t *s)
{
    const dd_flash_ctx_t *c = (const dd_flash_ctx_t *)s->ctx;
    const dd_files_t want = dd_variant_files(c->set, c->variant);
    return dd_locate(c->set, want, c->io, c->dir, s->work->locs) == want;
}

static int window(fs_set_t *s, int p, uint32_t ofs, uint32_t size, uint8_t *buf)
{
    const dd_flash_ctx_t *c = (const dd_flash_ctx_t *)s->ctx;
    return dd_load_window(c->set, c->variant, &c->rd, s->work->locs, &s->work->stream, s->work->extra, p, ofs, size,
                          buf);
}

void dd_flash_set(fs_set_t *s, dd_flash_ctx_t *ctx, dd_set_id_t set, int v, const dd_io_t *io,
                   const char *dir)
{
    const dd_set_info_t *si = &dd_sets[set];
    memset(ctx, 0, sizeof(*ctx));
    ctx->set = set;
    ctx->variant = v;
    ctx->io = io;
    ctx->dir = dir;
    ctx->rd.ctx = (void *)io;
    ctx->rd.open = rd_open;
    ctx->rd.read_at = rd_read_at;
    ctx->rd.close = rd_close;

    memset(s, 0, sizeof(*s));
    snprintf(s->owner, sizeof(s->owner), "picoDDragon %s %s", si->folder, si->variant_set[v]);
    s->layout = LAYOUT;
    const dd_files_t want = dd_variant_files(set, v);
    for (int i = 0; i < si->nfiles; i++)
        if (want >> i & 1)
            s->files_crc = fs_crc_add(s->files_crc, si->files[i].crc);
    s->nparts = DD_P_COUNT;
    dd_part_sizes(set, v, s->part_size);
    /* the graphics: the window, then as much again of the region's slices */
    s->part_buf_q8[DD_P_CHARS] = 512;
    s->part_buf_q8[DD_P_SPRITES] = 512;
    s->part_buf_q8[DD_P_TILES] = 512;
    s->prepare = prepare;
    s->window = window;
    s->ctx = ctx;
}
