/*
 * Double Dragon (Technos, 1987) and Double Dragon II: The Revenge (1988), the
 * emulated boards, for the Frens family of RP2350 emulators.
 *
 * C and C++ with no Pico dependencies: the same sources build for the board
 * and for the host harness in hosttest/. One set runs at a time.
 *
 * The boards, after MAME's technos/ddragon.cpp and ddragon_v.cpp (license
 * BSD-3-Clause; Philip Bennett, Carlos A. Lozano, Rob Rosenbrock, Phil
 * Stroffolino, Ernesto Corvi, David Haywood, R. Belmont):
 *   - an HD6309 at 3 MHz, with banked program ROM, two tile layers (a
 *     scrolling 512x512 background of 16x16 tiles and an 8x8 text layer on
 *     top), sprites of 16x16 to 32x32 between them, and 384 colours;
 *   - a sprite CPU sharing 512 bytes (1 KB) with it: an HD63701Y0
 *     microcontroller in Double Dragon, a Z80 at 4 MHz in Double Dragon II;
 *   - a sound board fed by a latch: Double Dragon's 6809 at 1.5 MHz with a
 *     YM2151 and two MSM5205 ADPCM chips playing 64 KB of samples each,
 *     Double Dragon II's Z80 at 3.58 MHz with a YM2151 and an OKI MSM6295.
 * The raster is 256x240 at 57.44 Hz, horizontal (ROT0).
 *
 * Speed. One frame of the board runs per frame of the display (60 Hz), as in
 * the family's other arcade games: the game runs 4.5% faster than the
 * arcade. The sound chips are rendered at the output rate, so the music keeps
 * its pitch and tempo.
 *
 * Video. The picture is drawn in bands of rows into the canvas of the
 * framework (dd_render_rows), from the machine's RAM as it is, right after a
 * frame of the main CPU (dd_run_frame), which ends at the start of vblank.
 *
 * Sound. The main CPU only ever reaches the sound board through the latch,
 * so the sound board runs a frame after the main CPU, from the frame's list
 * of timestamped latch writes (dd_sound.cpp). On the board that is on core1.
 */
#ifndef DD_CORE_H
#define DD_CORE_H

#include <stdint.h>

#include "flashstore_core.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The picture. */
#define DD_W 256
#define DD_H 240

/* The games. */
typedef enum
{
    DD_SET_DDRAGON = 0,
    DD_SET_DDRAGON2,
    DD_SET_COUNT
} dd_set_id_t;

/* Pixel format of the canvas: RGB555 on HSTX, RGB565 on the host. */
typedef enum
{
    DD_FMT_RGB555 = 0,
    DD_FMT_RGB444,
    DD_FMT_RGB565
} dd_fmt_t;

/* Inputs, active high. */
#define DD_IN_RIGHT 0x01 /* P1 in bits 0..6, P2 the same in bits 8..14 */
#define DD_IN_LEFT 0x02
#define DD_IN_UP 0x04
#define DD_IN_DOWN 0x08
#define DD_IN_B1 0x10
#define DD_IN_B2 0x20
#define DD_IN_B3 0x40
#define DD_IN_P2(b) ((uint32_t)(b) << 8)
#define DD_IN_START1 0x10000u
#define DD_IN_START2 0x20000u
#define DD_IN_COIN1 0x40000u
#define DD_IN_COIN2 0x80000u
#define DD_IN_SERVICE 0x100000u

/* --- File access, implemented by the board (FatFs) and the host (stdio) --- */

typedef void (*dd_dir_cb)(void *arg, const char *name, uint32_t size, int is_dir);

typedef struct
{
    void *ctx;
    /* Calls cb for every entry of dir; returns 0 when dir cannot be opened. */
    int (*list_dir)(void *ctx, const char *dir, dd_dir_cb cb, void *arg);
    void *(*open)(void *ctx, const char *path);
    uint32_t (*size)(void *ctx, void *file);
    /* Returns the number of bytes read, or -1. */
    int (*read_at)(void *ctx, void *file, uint32_t offset, void *buf, uint32_t len);
    void (*close)(void *ctx, void *file);
    /* The loader's scratch memory, all freed before it returns: the list of a
     * folder's files, a 4 KB read buffer and the inflate state (about 8 KB).
     * NULL for malloc and free. */
    void *(*alloc)(void *ctx, uint32_t size);
    void (*free)(void *ctx, void *p);
    /* Told of each file loaded, by its size: for a progress bar. NULL: nobody. */
    void (*loaded)(void *ctx, uint32_t size);
} dd_io_t;

/* --- The ROM sets ----------------------------------------------------------- */

/* The regions the files are loaded into, as MAME's (the OKI's samples of
 * Double Dragon II go to DD_R_ADPCM1). */
typedef enum
{
    DD_R_MAIN = 0, /* the main CPU's ROM: 8000-ffff at 0x8000, the banks from 0x10000 */
    DD_R_SUB,      /* the sprite CPU's ROM */
    DD_R_SOUND,    /* the sound CPU's ROM */
    DD_R_CHARS,    /* the text layer's 8x8 tiles */
    DD_R_SPRITES,  /* the 16x16 sprites */
    DD_R_TILES,    /* the background's 16x16 tiles */
    DD_R_ADPCM1,   /* the samples */
    DD_R_ADPCM2,
    DD_R_COUNT
} dd_region_t;

typedef struct
{
    const char *name; /* MAME's name, for messages */
    uint32_t crc;
    uint32_t size;
    uint8_t region; /* dd_region_t */
    uint8_t skip;   /* 1: contiguous */
    uint32_t offset; /* in the region */
    /* 0: every variant of the set needs the file; else the variants (bit v)
     * whose own file it is */
    uint8_t variants;
} dd_romfile_t;

#define DD_MAX_VARIANTS 8

/* The DIP switches, as rows of a menu. */
typedef enum
{
    DD_DIP_DSW0 = 0,
    DD_DIP_DSW1,
    DD_DIP_PORTS
} dd_dip_port_t;

typedef struct
{
    const char *label;        /* "Lives" */
    const char *help;         /* at most 40 characters */
    uint8_t port;             /* dd_dip_port_t */
    uint8_t mask;             /* its bits in that port */
    uint8_t count;            /* its choices */
    const char *const *names; /* what each choice is shown as */
    const uint8_t *values;    /* the bits of each choice */
} dd_dip_t;

typedef struct
{
    const char *title;   /* "Double Dragon" */
    const char *folder;  /* below /roms/arcade: "DDRAGON" */
    const char *mameset; /* "ddragon": the zip the set is usually found in */
    /* The variants in order of preference: MAME's set names ("ddragonu"),
     * and what is shown for each ("US set 1"). */
    const char *variant_set[DD_MAX_VARIANTS];
    const char *variant_name[DD_MAX_VARIANTS];
    uint8_t nvariants;
    const dd_romfile_t *files;
    uint8_t nfiles;
    uint32_t region_size[DD_R_COUNT];
    /* MAME's defaults of the DIP switches */
    uint8_t dsw0, dsw1;
    /* The switches a menu offers */
    const dd_dip_t *dips;
    uint8_t ndips;
} dd_set_info_t;

extern const dd_set_info_t dd_sets[DD_SET_COUNT];

/* The ports (DD_DIP_PORTS bytes) a variant starts with: MAME's defaults. */
void dd_dip_defaults(dd_set_id_t set, int variant, uint8_t *ports);

/* The choice these ports hold for a switch, or -1 if they hold none of them. */
int dd_dip_choice(const dd_dip_t *d, const uint8_t *ports);

/* Puts a choice of a switch into the ports. */
void dd_dip_select(const dd_dip_t *d, uint8_t *ports, int choice);

/* A mask of a set's files: bit i = files[i]. */
typedef uint64_t dd_files_t;

/* The files of the set's variant v. */
dd_files_t dd_variant_files(dd_set_id_t set, int v);

/* The first variant (in order of preference) whose files are all in found, or
 * -1. */
int dd_variant_found(dd_set_id_t set, dd_files_t found);

/* The variant closest to complete: for listing the missing files. */
int dd_variant_nearest(dd_set_id_t set, dd_files_t found);

/* The mask of the set's files present in dir (and dir/<mameset>, and
 * dir/<variant set> for an unzipped merged set), from the zip directories and
 * the CRCs of loose files, without loading anything. */
dd_files_t dd_probe(dd_set_id_t set, const dd_io_t *io, const char *dir);

/* The ROM loader: loads the files in `want` from dir, each to dest(arg, i)
 * (i = its index in the set's files), which may return NULL to skip one.
 * Returns the mask of the wanted files found. */
dd_files_t dd_load_files(dd_set_id_t set, dd_files_t want, const dd_io_t *io, const char *dir,
                         uint8_t *(*dest)(void *arg, int i), void *arg);

/* --- The machine's data ---------------------------------------------------
 * What the machine runs from, built from the ROMs in memory from alloc (PSRAM
 * on the board): the programs as they are, the graphics as 4-bit pixels (two
 * a byte, the left one in the low nibble), the samples as they are. */
typedef enum
{
    DD_P_MAIN = 0, /* the main CPU's ROM region */
    DD_P_SUB,
    DD_P_SOUND,
    DD_P_CHARS,   /* 8x8 pixels per tile, 32 bytes */
    DD_P_SPRITES, /* 16x16 pixels per tile, 128 bytes */
    DD_P_TILES,   /* 16x16 pixels per tile, 128 bytes */
    DD_P_ADPCM1,
    DD_P_ADPCM2,
    DD_P_COUNT
} dd_part_t;

/* Loads the set's variant v from dir into memory from alloc (about 1.2 MB for
 * Double Dragon, 1.5 MB for Double Dragon II, plus the largest graphics
 * region again while loading). Fills parts[] (and their sizes) and returns
 * the mask of files found; the parts are complete only when the variant's
 * files are all in it. */
dd_files_t dd_load(dd_set_id_t set, int v, const dd_io_t *io, const char *dir, void *(*alloc)(uint32_t),
                   void (*free_fn)(void *), const uint8_t **parts, uint32_t *part_sizes);

/* --- The flash store (boards without PSRAM; pico_shared's flashstore_core.h)
 * Finds the files in `want` as dd_probe does and notes in locs where each is,
 * so that the store can stream them again without a scan of the folders.
 * Returns the mask of the wanted files found. */
dd_files_t dd_locate(dd_set_id_t set, dd_files_t want, const dd_io_t *io, const char *dir, fs_locs_t *locs);

/* Each part's size in the flash store for the variant (0: none there). */
void dd_part_sizes(dd_set_id_t set, int v, uint32_t *sizes);

/* A window of a part, ofs..ofs+size-1, built in buf from the files
 * dd_locate found (rd reads them): the same bytes as dd_load makes.
 * Returns 1 when done. */
int dd_load_window(dd_set_id_t set, int v, const fs_reader_t *rd, const fs_locs_t *locs, fs_stream_t *st,
                   const uint8_t *extra, int part, uint32_t ofs, uint32_t size, uint8_t *buf);

/* The store's description of a version (dd_flash.c): its parts, and how to
 * build them, from dir through io. ctx must stay while s is used. */
typedef struct
{
    dd_set_id_t set;
    int variant;
    const dd_io_t *io;
    const char *dir;
    fs_reader_t rd;
} dd_flash_ctx_t;
void dd_flash_set(fs_set_t *s, dd_flash_ctx_t *ctx, dd_set_id_t set, int v, const dd_io_t *io,
                  const char *dir);

/* --- Life cycle ------------------------------------------------------------ */

/* Once, before anything else. */
void dd_init(dd_fmt_t fmt, int samplerate);

/* Memory the core keeps for good in SRAM (for the program ROM read most),
 * or NULL when it cannot be had. */
typedef void *(*dd_alloc_fn)(uint32_t size);

/* Starts the machine on the parts (which must stay where they are). Returns
 * 0 when the set is not valid. */
int dd_start(dd_set_id_t set, int variant, const uint8_t *const *parts, const uint32_t *part_sizes,
             dd_alloc_fn fast);

/* The running set, or -1. */
int dd_running(void);

/* Power-on reset. */
void dd_reset(void);

/* The DIP switches (DD_DIP_PORTS bytes), seen the next time the game reads
 * them. dd_start sets the defaults. */
void dd_set_dips(const uint8_t *ports);

/* --- Running ---------------------------------------------------------------
 * A frame is the main CPU's dd_run_frame, then the sound board's frame from
 * the latch writes it made: dd_sound_frame on the same core, or the same
 * function on another core with the events of dd_take_events. */

/* The main CPU's cycles in a frame: 272 lines of 192. */
#define DD_MAIN_PER_FRAME 52224

/* Runs a frame of the main and sprite CPUs with these inputs (DD_IN_*): from
 * the start of vblank to the start of the next. */
void dd_run_frame(uint32_t inputs);

/* Something the main CPU did to the sound board, at its cycle in the frame. */
typedef struct
{
    uint32_t cycle;
    uint8_t kind; /* DD_EV_* */
    uint8_t value;
} dd_event_t;

#define DD_EV_LATCH 0 /* the sound latch written */
#define DD_MAX_EVENTS 64

/* The events of the frame just run; they stay valid until the next
 * dd_run_frame. */
int dd_take_events(const dd_event_t **events);

/* The sound board: a frame from those events, n stereo samples (left and
 * right interleaved) at the rate given to dd_init. */
void dd_sound_frame(const dd_event_t *events, int nevents, int16_t *audio, int n);

/* The sound board's own reset (with dd_reset when it runs elsewhere). */
void dd_sound_reset(void);

/* --- Video ------------------------------------------------------------------ */

/* Once per frame, before its bands: the sprite list and the colours. */
void dd_render_begin(void);

/* Draws rows y0..y1-1 of the picture; `fb` is the canvas pixel of the
 * picture's (0, y0), `stride` the canvas width in pixels. */
void dd_render_rows(uint16_t *fb, int stride, int y0, int y1);

/* --- Diagnostics ------------------------------------------------------------ */

typedef struct
{
    uint32_t main_pc, sub_pc, sound_pc;
    uint32_t latch_writes;
    uint32_t sprites_drawn; /* last frame */
    uint32_t palette_rebuilds;
    uint32_t sub_nmis;
    uint32_t ym_keyons; /* the YM2151's key-on writes */
    uint32_t ym_irqs;   /* the YM2151's interrupts taken to the sound CPU */
} dd_stats_t;

const dd_stats_t *dd_stats(void);

/* The core's SRAM use: the bytes from `fast` at the last dd_start. */
uint32_t dd_fast_bytes(void);

#ifdef __cplusplus
}
#endif

#endif
