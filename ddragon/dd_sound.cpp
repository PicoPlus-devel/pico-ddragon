/*
 * Double Dragon and Double Dragon II: the sound boards, after MAME's
 * technos/ddragon.cpp (license BSD-3-Clause; Philip Bennett, Carlos A.
 * Lozano, Rob Rosenbrock, Phil Stroffolino, Ernesto Corvi, David Haywood,
 * R. Belmont).
 *
 * Double Dragon: a 6809 at 1.5 MHz.
 *   0000-0fff  RAM
 *   1000  (r)  the latch the main CPU writes (reading it clears its IRQ)
 *   1800  (r)  ADPCM status: bit 0/1 chip 1/2 idle
 *   2800-2801  YM2151
 *   3800-3807  ADPCM (w): offset bit 0 the chip; 0 start, 1 end address,
 *              2 start address (bits 9-15), 3 stop
 *   8000-ffff  ROM
 *   IRQ while the latch holds a byte not read yet, FIRQ from the YM2151.
 *   The two MSM5205s (375 kHz, 8 kHz) are fed by the board from their 64 KB
 *   ROMs, a byte (two samples) at a time, between the start and end
 *   addresses the CPU sets.
 * Double Dragon II: a Z80 at 3.579545 MHz.
 *   0000-7fff  ROM
 *   8000-87ff  RAM
 *   8800-8801  YM2151
 *   9800       OKI MSM6295 (1.056 MHz, pin 7 high)
 *   a000  (r)  the latch
 *   NMI when the latch is written, IRQ from the YM2151.
 *
 * The main CPU only ever reaches this board through the latch, so the board
 * runs a frame at a time after the main CPU, from that frame's writes,
 * timestamped in main CPU cycles (exact: what the sound CPU reads from the
 * latch at a given cycle is what the main CPU had last written by then). It
 * lets the board run on the same core after each frame, or on core1 a frame
 * behind.
 *
 * The chips are rendered up to the current cycle before each register write
 * and read, and after each slice of the CPU, which then sees the YM2151's
 * interrupt line as it is at that moment. MAME's mix, all into one speaker:
 * the YM2151's two outputs at 0.35 each, the MSM5205s at 1.0 (Double Dragon),
 * the OKI at 0.20 (Double Dragon II). MAME's levels leave much headroom, and
 * Double Dragon II comes out a quarter as loud as Double Dragon: each game's
 * mix is raised as a whole (MASTER_*), the chips kept in MAME's balance, to
 * peak near full scale in play (measured with the host harness: Double Dragon
 * 13000 -> 26000, Double Dragon II 4700 -> 28000).
 */
#include "dd_internal.h"

#include "cpu/m6809.h"
#include "msm5205.h"
#include "oki6295.h"
#include "ym2151.h"
#include "z80.h"

#define YM_CLOCK 3579545
#define MSM_CLOCK 375000 /* 12 MHz / 32 */
#define OKI_CLOCK 1056000

#define YM_GAIN_Q8 90   /* 0.35 */
#define OKI_GAIN_Q8 51  /* 0.20 */
#define MASTER_DD1 2    /* the whole mix of Double Dragon */
#define MASTER_DD2 6    /* of Double Dragon II */

#define MAX_CHUNK 64
/* Sound CPU cycles per slice: 0.26 ms of Double Dragon's 6809, 0.11 ms of
 * Double Dragon II's Z80. After each slice the chips are rendered up to then
 * and the YM2151's interrupt line is updated: its timer interrupts reach the
 * CPU within a slice of when they happen. Shorter slices render the chips in
 * smaller pieces, which costs more. */
#define SLICE 384

typedef struct
{
    uint8_t ym_reg; /* the YM2151 register selected, for the stats */
    m6809_cpu cpu6809; /* Double Dragon */
    z80_t z80;         /* Double Dragon II */
    uint8_t ram[0x1000];
    uint8_t latch, latch_pending;
    ym2151_t ym;
    msm5205_t msm[2];
    oki6295_t oki;

    /* the MSM5205s' feeding, MAME's ddragon_adpcm_w and ddragon_adpcm_int */
    uint32_t adpcm_pos[2], adpcm_end[2];
    uint8_t adpcm_idle[2];
    int adpcm_data[2];

    int dd2;
    int32_t per_frame; /* sound CPU cycles per frame */

    /* the frame being made */
    int16_t *out;        /* stereo, interleaved */
    int nout, pos;       /* samples in the frame, and made so far */
    int32_t frame_cycle; /* sound CPU cycles of the frame done by the current slice's start */
    int32_t slice_budget; /* the CPU's icount at the start of the slice */
} sound_t;

static sound_t snd;

/* The host harness's choice of what is heard (--only): bit 0 the YM2151,
 * bit 1 the ADPCM chips. */
extern "C" int dd_snd_mask;
int dd_snd_mask = 3;

/* ---------------------------------------------------------------------------
 * Audio
 * ------------------------------------------------------------------------ */

static inline int16_t DD_HOT(clamp16)(int32_t v)
{
    if (v > 32767)
        return 32767;
    if (v < -32768)
        return -32768;
    return (int16_t)v;
}

/* Renders the chips up to sample `upto` of the frame. */
static void DD_HOT(render_upto)(int upto)
{
    if (upto > snd.nout)
        upto = snd.nout;
    while (snd.pos < upto)
    {
        int n = upto - snd.pos;
        if (n > MAX_CHUNK)
            n = MAX_CHUNK;
        int32_t l[MAX_CHUNK], r[MAX_CHUNK], a[MAX_CHUNK];
        for (int i = 0; i < n; i++)
            l[i] = r[i] = a[i] = 0;
        DD_PROF_START(t0);
        ym2151_render(&snd.ym, l, r, n);
        DD_PROF_ADD(2, t0);
        DD_PROF_START(t1);
        if (snd.dd2)
            oki6295_render(&snd.oki, a, n);
        else
        {
            msm5205_render(&snd.msm[0], a, n);
            msm5205_render(&snd.msm[1], a, n);
        }
        DD_PROF_ADD(3, t1);
        const int master = snd.dd2 ? MASTER_DD2 : MASTER_DD1;
        const int gy = (dd_snd_mask & 1) ? YM_GAIN_Q8 * master : 0;
        const int ga = (dd_snd_mask & 2) ? (snd.dd2 ? OKI_GAIN_Q8 : 256) * master : 0;
        int16_t *out = snd.out + 2 * snd.pos;
        for (int i = 0; i < n; i++)
        {
            const int16_t v = clamp16(((l[i] + r[i]) * gy >> 8) + (a[i] * ga >> 8));
            out[2 * i] = v;
            out[2 * i + 1] = v;
        }
        snd.pos += n;
    }
}

static inline int32_t sound_icount(void)
{
    return snd.dd2 ? snd.z80.icount : snd.cpu6809.m_icount;
}

/* The sample of the frame the sound CPU is at now. */
static inline int DD_HOT(sample_now)(void)
{
    int32_t cycle = snd.frame_cycle + (snd.slice_budget - sound_icount());
    if (cycle < 0)
        cycle = 0;
    /* 62313 * 735 fits in 32 bits: no 64-bit division (in flash) */
    return (int)(((uint32_t)cycle * (uint32_t)snd.nout) / (uint32_t)snd.per_frame);
}

/* The YM2151's interrupt line to the CPU, as it is now. */
static void DD_HOT(update_ym_irq)(void)
{
    const int irq = ym2151_irq(&snd.ym);
    static int last;
    if (irq && !last)
        m.stats.ym_irqs++;
    last = irq;
    if (snd.dd2)
        z80_set_irq_line(&snd.z80, irq);
    else
        snd.cpu6809.set_input(M6809_FIRQ_LINE, irq ? ASSERT_LINE : CLEAR_LINE);
}

static void DD_HOT(ym_write)(int a0, uint8_t data)
{
    render_upto(sample_now());
    if (!a0)
        snd.ym_reg = data;
    else if (snd.ym_reg == 0x08 && (data & 0x78))
        m.stats.ym_keyons++;
    ym2151_write(&snd.ym, a0, data);
    update_ym_irq();
}

static void DD_HOT(set_latch_pending)(int pending)
{
    snd.latch_pending = (uint8_t)pending;
    if (snd.dd2)
        z80_set_nmi_line(&snd.z80, pending);
    else
        snd.cpu6809.set_input(M6809_IRQ_LINE, pending ? ASSERT_LINE : CLEAR_LINE);
}

/* ---------------------------------------------------------------------------
 * Double Dragon's ADPCM
 * ------------------------------------------------------------------------ */

static void DD_HOT(adpcm_int)(msm5205_t *chip, void *arg)
{
    const int which = (int)(intptr_t)arg;
    const uint32_t length = m.part_size[which ? DD_P_ADPCM2 : DD_P_ADPCM1];
    const uint8_t *rom = m.part[which ? DD_P_ADPCM2 : DD_P_ADPCM1];
    if (snd.adpcm_pos[which] >= snd.adpcm_end[which] || snd.adpcm_pos[which] >= length)
    {
        snd.adpcm_idle[which] = 1;
        msm5205_reset_w(chip, 1);
    }
    else if (snd.adpcm_data[which] != -1)
    {
        msm5205_data_w(chip, (uint8_t)(snd.adpcm_data[which] & 0x0f));
        snd.adpcm_data[which] = -1;
    }
    else
    {
        snd.adpcm_data[which] = rom[snd.adpcm_pos[which]++];
        msm5205_data_w(chip, (uint8_t)(snd.adpcm_data[which] >> 4));
    }
}

static void adpcm_w(int offset, uint8_t data)
{
    const int chip = offset & 1;

    switch (offset >> 1)
    {
    case 3:
        snd.adpcm_idle[chip] = 1;
        msm5205_reset_w(&snd.msm[chip], 1);
        break;

    case 2:
        snd.adpcm_pos[chip] = (uint32_t)(data & 0x7f) << 9;
        break;

    case 1:
        snd.adpcm_end[chip] = (uint32_t)(data & 0x7f) << 9;
        break;

    case 0:
        snd.adpcm_idle[chip] = 0;
        msm5205_reset_w(&snd.msm[chip], 0);
        break;
    }
}

/* ---------------------------------------------------------------------------
 * Double Dragon: the 6809's memory
 * ------------------------------------------------------------------------ */

static uint8_t DD_HOT(s6809_read)(void *ctx, uint16_t addr)
{
    (void)ctx;
    switch (addr & 0xf800)
    {
    case 0x1000:
        set_latch_pending(0);
        return snd.latch;
    case 0x1800:
        render_upto(sample_now());
        return (uint8_t)((snd.adpcm_idle[0] ? 1 : 0) | (snd.adpcm_idle[1] ? 2 : 0));
    case 0x2800:
        if (addr <= 0x2801)
        {
            render_upto(sample_now());
            const uint8_t v = ym2151_read(&snd.ym, addr & 1);
            update_ym_irq();
            return v;
        }
        break;
    }
    return 0;
}

static void DD_HOT(s6809_write)(void *ctx, uint16_t addr, uint8_t data)
{
    (void)ctx;
    snd.cpu6809.spin_break(); /* the chips' registers: not repeated stores */
    if (addr == 0x2800 || addr == 0x2801)
        ym_write(addr & 1, data);
    else if (addr >= 0x3800 && addr <= 0x3807)
    {
        render_upto(sample_now());
        adpcm_w(addr & 7, data);
    }
}

/* ---------------------------------------------------------------------------
 * Double Dragon II: the Z80's memory
 * ------------------------------------------------------------------------ */

static uint8_t DD_HOT(sz80_read)(z80_t *cpu, uint16_t addr)
{
    (void)cpu;
    if (addr == 0x8800 || addr == 0x8801)
    {
        render_upto(sample_now());
        const uint8_t v = ym2151_read(&snd.ym, addr & 1);
        update_ym_irq();
        return v;
    }
    if (addr == 0x9800)
    {
        render_upto(sample_now());
        return oki6295_read(&snd.oki);
    }
    if (addr == 0xa000)
    {
        set_latch_pending(0);
        return snd.latch;
    }
    return 0;
}

static void DD_HOT(sz80_write)(z80_t *cpu, uint16_t addr, uint8_t data)
{
    (void)cpu;
    if (addr == 0x8800 || addr == 0x8801)
        ym_write(addr & 1, data);
    else if (addr == 0x9800)
    {
        render_upto(sample_now());
        oki6295_write(&snd.oki, data);
    }
}

static uint8_t sz80_in(z80_t *cpu, uint16_t port)
{
    (void)cpu;
    (void)port;
    return 0xff;
}

static void sz80_out(z80_t *cpu, uint16_t port, uint8_t data)
{
    (void)cpu;
    (void)port;
    (void)data;
}

/* ---------------------------------------------------------------------------
 * Life cycle
 * ------------------------------------------------------------------------ */

void dd_sound_start(void)
{
    snd.dd2 = (m.set == DD_SET_DDRAGON2);
    snd.per_frame = snd.dd2 ? DD_SOUND_PER_FRAME_DD2 : DD_SOUND_PER_FRAME_DD1;
    ym2151_init(&snd.ym, YM_CLOCK, (uint32_t)m.samplerate);
    if (snd.dd2)
    {
        oki6295_init(&snd.oki, m.part[DD_P_ADPCM1], m.part_size[DD_P_ADPCM1], OKI_CLOCK, 1, (uint32_t)m.samplerate);
    }
    else
    {
        for (int c = 0; c < 2; c++)
        {
            msm5205_init(&snd.msm[c], MSM_CLOCK, 48, (uint32_t)m.samplerate);
            snd.msm[c].vck = adpcm_int;
            snd.msm[c].arg = (void *)(intptr_t)c;
        }
    }
    dd_sound_reset();
}

void dd_sound_reset(void)
{
    memset(snd.ram, 0, sizeof(snd.ram));
    snd.latch = 0;
    snd.latch_pending = 0;
    ym2151_reset(&snd.ym);
    if (snd.dd2)
    {
        z80_t *cpu = &snd.z80;
        z80_init(cpu);
        z80_reset(cpu);
        for (int p = 0; p < 256; p++)
        {
            cpu->rd_page[p] = NULL;
            cpu->wr_page[p] = NULL;
        }
        for (int p = 0; p < 0x80; p++)
            cpu->rd_page[p] = m.part[DD_P_SOUND] + p * 256;
        for (int p = 0; p < 8; p++)
            cpu->rd_page[0x80 + p] = cpu->wr_page[0x80 + p] = snd.ram + p * 256;
        cpu->read = sz80_read;
        cpu->write = sz80_write;
        cpu->in = sz80_in;
        cpu->out = sz80_out;
        oki6295_reset(&snd.oki);
    }
    else
    {
        m6809_mem *mem = &snd.cpu6809.mem;
        for (int p = 0; p < 256; p++)
        {
            mem->rd[p] = NULL;
            mem->wr[p] = NULL;
        }
        for (int p = 0; p < 0x10; p++)
            mem->rd[p] = mem->wr[p] = snd.ram + p * 256;
        for (int p = 0x80; p < 0x100; p++)
            mem->rd[p] = m.part[DD_P_SOUND] + p * 256;
        mem->read = s6809_read;
        mem->write = s6809_write;
        mem->ctx = NULL;
        mem->irq_ack = NULL;
        snd.cpu6809.start();
        snd.cpu6809.reset();
        for (int c = 0; c < 2; c++)
        {
            msm5205_reset(&snd.msm[c]);
            msm5205_reset_w(&snd.msm[c], 1);
            snd.adpcm_pos[c] = snd.adpcm_end[c] = 0;
            snd.adpcm_idle[c] = 1;
            snd.adpcm_data[c] = -1;
        }
    }
}

/* ---------------------------------------------------------------------------
 * A frame
 * ------------------------------------------------------------------------ */

/* Runs the sound CPU for `cycles`, a slice at a time; after each slice the
 * chips are brought up to then, for the YM2151's interrupt line. */
static void DD_HOT(run_sound)(int cycles)
{
    while (cycles > 0)
    {
        const int n = cycles < SLICE ? cycles : SLICE;
        if (snd.dd2)
        {
            snd.slice_budget = snd.z80.icount + n;
            z80_run(&snd.z80, n);
        }
        else
        {
            snd.slice_budget = snd.cpu6809.m_icount + n;
            snd.cpu6809.run(n);
        }
        snd.frame_cycle += n;
        cycles -= n;
        snd.slice_budget = sound_icount();
        render_upto(sample_now());
        update_ym_irq();
    }
}

/* A main CPU cycle of the frame as a sound CPU cycle. */
static inline int32_t DD_HOT(sound_cycle)(uint32_t main_cycle)
{
    return (int32_t)(((main_cycle >> 2) * (uint32_t)snd.per_frame) / (DD_MAIN_PER_FRAME / 4));
}

void DD_HOT(dd_sound_frame)(const dd_event_t *events, int nevents, int16_t *audio, int n)
{
    for (int i = 0; i < 2 * n; i++)
        audio[i] = 0;
    if (m.set < 0)
        return;
    snd.out = audio;
    snd.nout = n;
    snd.pos = 0;
    snd.frame_cycle = 0;
    snd.slice_budget = sound_icount();

    DD_PROF_START(t0);
    int ev = 0;
    int32_t t = 0;
    while (t < snd.per_frame)
    {
        int32_t until = snd.per_frame;
        if (ev < nevents && sound_cycle(events[ev].cycle) < until)
            until = sound_cycle(events[ev].cycle);
        run_sound(until - t);
        t = until;
        while (ev < nevents && sound_cycle(events[ev].cycle) <= t)
        {
            const dd_event_t *e = &events[ev++];
            if (e->kind == DD_EV_LATCH)
            {
                snd.latch = e->value;
                set_latch_pending(1);
            }
        }
    }
    render_upto(n);
    DD_PROF_ADD(1, t0); /* the whole board, the chips (2, 3) included */
    m.stats.sound_pc = snd.dd2 ? snd.z80.pc.w : snd.cpu6809.pc();
}
