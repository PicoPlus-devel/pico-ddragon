/*
 * Double Dragon core internals: the machine state shared by the core's files.
 *
 * One machine runs at a time; its state is a single struct, `m`, for the main
 * and sprite CPUs and the video, and `snd` (dd_sound.cpp) for the sound
 * board, which may run on another core.
 */
#ifndef DD_INTERNAL_H
#define DD_INTERNAL_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "dd.h"
#include "dd_port.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The board's timing: 384 x 272 pixels at 6 MHz (57.44 Hz). The main CPU at
 * 3 MHz runs 192 cycles a line; the sprite MCU (DD) and the sound 6809 (DD)
 * at 1.5 MHz 96; the sprite Z80 (DD II) at 4 MHz 256; the sound Z80 (DD II)
 * at 3.579545 MHz 62313 a frame. Lines 0..239 are the picture, vblank starts
 * at line 240. */
#define DD_LINES 272
#define DD_MAIN_PER_LINE 192
#define DD_VBLANK_LINE 240
#define DD_SOUND_PER_FRAME_DD1 26112
#define DD_SOUND_PER_FRAME_DD2 62313

typedef struct
{
    int set; /* dd_set_id_t, or -1 */
    int variant;
    dd_fmt_t fmt;
    int samplerate;

    /* the data, see dd_part_t */
    const uint8_t *part[DD_P_COUNT];
    uint32_t part_size[DD_P_COUNT];
    uint32_t nchars, nsprites, ntiles; /* tiles in each graphics part */

    /* the main CPU's RAM and the video RAM */
    uint8_t ram[0x1800];        /* DD: 0000-0fff; DD II: 0000-17ff */
    uint8_t palette[0x200];     /* xBGR444: the low byte (R, G) */
    uint8_t palette_ext[0x200]; /* the high byte (B) */
    uint8_t fgram[0x800];       /* 1800-1fff: the text layer */
    uint8_t spriteram[0x800];   /* 2800-2fff */
    uint8_t bgram[0x800];       /* 3000-37ff: the background */
    uint8_t comram[0x400];      /* shared with the sprite CPU */

    uint8_t scrollx_lo, scrolly_lo, scrollx_hi, scrolly_hi;
    uint8_t bank;
    uint8_t sub_reset, sub_halt; /* the sprite CPU's lines, from the bank latch */
    uint8_t sub_port;            /* the sprite CPU's last port 6 (DD) */
    uint8_t vblank;
    uint8_t dsw0, dsw1;
    uint32_t inputs;
    uint8_t palette_dirty;
    int32_t frame_cycle; /* main CPU cycles of the frame done at the start of the slice being run */

    dd_event_t events[DD_MAX_EVENTS];
    int nevents;

    dd_stats_t stats;
    uint32_t fast_bytes;
} dd_t;

extern dd_t m;

/* dd.cpp: the cycle of the frame the main CPU is at now */
uint32_t dd_main_cycle_now(void);

/* dd_video.c */
void dd_video_init(void);
void dd_video_reset(void);

/* dd_sound.cpp */
void dd_sound_start(void);

/* --- Profiling ---------------------------------------------------------------
 * In DD_FRAME_STATS builds: CPU cycles summed per part of the frame into
 * dd_prof[]: 0 the main CPU, 1 the sound board (2 and 3 included), 2 the
 * YM2151, 3 the ADPCM chips, 4 drawing (5 the background and 6 the sprites
 * included), 7 the sprite CPU. The board provides dd_cycles() and prints the
 * sums. */
#if DD_FRAME_STATS
#define DD_NPROF 8
extern uint32_t dd_prof[DD_NPROF];
uint32_t dd_cycles(void);
#define DD_PROF_START(t) const uint32_t t = dd_cycles()
#define DD_PROF_ADD(i, t) (dd_prof[i] += dd_cycles() - (t))
#else
#define DD_PROF_START(t) ((void)0)
#define DD_PROF_ADD(i, t) ((void)0)
#endif

#ifdef __cplusplus
}
#endif

#endif
