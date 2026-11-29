/*
 * Double Dragon and Double Dragon II: the main CPU, the sprite CPU, the frame
 * loop and the loading of the sets, after MAME's technos/ddragon.cpp (license
 * BSD-3-Clause; Philip Bennett, Carlos A. Lozano, Rob Rosenbrock, Phil
 * Stroffolino, Ernesto Corvi, David Haywood, R. Belmont).
 *
 * Main CPU (HD6309, 3 MHz):
 *   0000-0fff  RAM (DD II: 0000-17ff)
 *   1000-11ff  palette, low bytes; 1200-13ff high bytes (DD II: 3c00, 3e00)
 *   1800-1fff  text layer
 *   2000-21ff  RAM shared with the sprite CPU (mirrored to 27ff), reachable
 *              only while the sprite CPU is halted or held in reset
 *   2800-2fff  sprites
 *   3000-37ff  background
 *   3800-3804  P1, P2, extra inputs, DSW0, DSW1
 *   3808       bank, scroll bit 8, the sprite CPU's reset and halt lines
 *   3809/380a  scroll X/Y
 *   380b-380f  acknowledges of NMI, FIRQ, IRQ; the sound latch; the sprite
 *              CPU's interrupt (read or written)
 *   4000-7fff  ROM bank (8 x 16 KB)
 *   8000-ffff  ROM
 * Interrupts: NMI at the start of vblank, FIRQ every 16 lines, IRQ from the
 * sprite CPU when it is done.
 *
 * Sprite CPU, Double Dragon: an HD63701Y0 with its own 16 KB ROM and 256
 * bytes of RAM, the shared RAM at 8000-81ff, an NMI from the main CPU; port 6
 * bit 0 low clears the NMI, a rising bit 1 interrupts the main CPU.
 * Double Dragon II: a Z80 at 4 MHz, ROM at 0000-bfff, the shared RAM (1 KB)
 * at c000-c3ff; a write to d000 clears its NMI, one to e000 interrupts the
 * main CPU.
 *
 * MAME runs the two CPUs in steps of 1/60000 s to keep them in step; here
 * they take turns every 48 cycles of the main CPU (also 1/62500 s).
 */
#include "dd_internal.h"

#include "cpu/hd63701.h"
#include "cpu/m6809.h"
#include "z80.h"

dd_t m;

static hd6309_cpu maincpu;
static hd63701_cpu mcu; /* Double Dragon */
static z80_t subz80;    /* Double Dragon II */

static int main_slice_budget; /* the main CPU's icount when its slice started */

/* the main CPU's ROM region, and its fixed part (8000-ffff), copied to SRAM
 * when there is room */
static const uint8_t *main_rom;
static const uint8_t *main_fixed;

#if DD_FRAME_STATS
uint32_t dd_prof[DD_NPROF];
#endif

#if DD_HOST_PROFILE
/* host harness only: the main CPU's opcode (prefix and byte) and 256-byte
 * page at every slice boundary, a sample of where its time goes */
extern "C" uint32_t dd_prof_op[3][256], dd_prof_page[256];
uint32_t dd_prof_op[3][256], dd_prof_page[256];
static void sample_main(void)
{
    const uint16_t pc = maincpu.pc();
    const uint8_t *p = maincpu.mem.rd[pc >> 8];
    if (!p)
        return;
    uint8_t op = p[pc & 0xff];
    int pre = 0;
    if (op == 0x10 || op == 0x11)
    {
        pre = op == 0x10 ? 1 : 2;
        const uint16_t pc1 = (uint16_t)(pc + 1);
        const uint8_t *q = maincpu.mem.rd[pc1 >> 8];
        op = q ? q[pc1 & 0xff] : 0;
    }
    dd_prof_op[pre][op]++;
    dd_prof_page[pc >> 8]++;
}
#endif

/* ---------------------------------------------------------------------------
 * Helpers
 * ------------------------------------------------------------------------ */

static inline int is_dd2(void)
{
    return m.set == DD_SET_DDRAGON2;
}

/* MAME's subcpu_bus_free_r: the sprite CPU halted or held in reset */
static inline int sub_suspended(void)
{
    return m.sub_reset || m.sub_halt;
}

uint32_t DD_HOT(dd_main_cycle_now)(void)
{
    return (uint32_t)(m.frame_cycle + (main_slice_budget - maincpu.m_icount));
}

static void set_bank(uint8_t bank)
{
    m.bank = bank;
    const uint8_t *base = main_rom + 0x10000 + (uint32_t)bank * 0x4000;
    for (int p = 0; p < 0x40; p++)
        maincpu.mem.rd[0x40 + p] = base + p * 256;
}

static void sub_set_nmi(int state)
{
    if (is_dd2())
        z80_set_nmi_line(&subz80, state);
    else
        mcu.set_input(INPUT_LINE_NMI, state);
}

/* ---------------------------------------------------------------------------
 * Main CPU memory
 * ------------------------------------------------------------------------ */

static void bankswitch_w(uint8_t data)
{
    /*
        76543210
        .......x    X-scroll D9 (H9BT)
        ......x.    Y-scroll D9 (V9BT)
        .....x..    /Screen flip (*1P/2P)
        ....x...    /Sub CPU reset (*RESET)
        ...x....    /Sub CPU halt (*HALT)
        xxx.....    ROM bank (*BANK)
    */
    m.scrollx_hi = data & 0x01;
    m.scrolly_hi = (data & 0x02) >> 1;

    const uint8_t reset = (data & 0x08) ? 0 : 1;
    if (m.sub_reset && !reset)
    {
        /* coming out of reset: the CPU starts from its reset vector */
        if (is_dd2())
            z80_reset(&subz80);
        else
            mcu.reset();
    }
    m.sub_reset = reset;
    m.sub_halt = (data & 0x10) ? 1 : 0;
    set_bank((uint8_t)((data & 0xe0) >> 5));
}

static void interrupt_ack(int offset, uint8_t data)
{
    switch (offset)
    {
    case 0: /* 380b - NMI ack */
        maincpu.set_input(INPUT_LINE_NMI, CLEAR_LINE);
        break;
    case 1: /* 380c - FIRQ ack */
        maincpu.set_input(M6809_FIRQ_LINE, CLEAR_LINE);
        break;
    case 2: /* 380d - IRQ ack */
        maincpu.set_input(M6809_IRQ_LINE, CLEAR_LINE);
        break;
    case 3: /* 380e - SND IRQ and latch */
        maincpu.spin_break();
        if (m.nevents < DD_MAX_EVENTS)
        {
            dd_event_t *e = &m.events[m.nevents++];
            e->cycle = dd_main_cycle_now();
            e->kind = DD_EV_LATCH;
            e->value = data;
        }
        m.stats.latch_writes++;
        break;
    case 4: /* 380f - MCU IRQ */
        maincpu.spin_break();
        sub_set_nmi(ASSERT_LINE);
        m.stats.sub_nmis++;
        break;
    }
}

static uint8_t inputs_port(int n)
{
    const uint32_t in = m.inputs;
    switch (n)
    {
    case 0: /* P1 */
        return (uint8_t)~((in & 0x3f) | ((in & DD_IN_START1) ? 0x40 : 0) | ((in & DD_IN_START2) ? 0x80 : 0));
    case 1: /* P2 */
        return (uint8_t)~(((in >> 8) & 0x3f) | ((in & DD_IN_COIN1) ? 0x40 : 0) | ((in & DD_IN_COIN2) ? 0x80 : 0));
    case 2: /* EXTRA: service, button 3 of each player, vblank, the sprite CPU's bus */
    {
        uint8_t v = (uint8_t)(~(((in & DD_IN_SERVICE) ? 0x01 : 0) | ((in & DD_IN_B3) ? 0x02 : 0) |
                                ((in & DD_IN_P2(DD_IN_B3)) ? 0x04 : 0)) &
                              0x07);
        if (m.vblank)
            v |= 0x08;
        if (!sub_suspended())
            v |= 0x10; /* active low: 0 while the bus is free */
        return v;
    }
    case 3:
        return m.dsw0;
    case 4:
        return m.dsw1;
    }
    return 0;
}

static uint8_t DD_HOT(main_read)(void *ctx, uint16_t addr)
{
    (void)ctx;
    if ((addr & 0xf800) == 0x2000)
    {
        /* Access to shared RAM is prevented when the sub CPU is active */
        if (!sub_suspended())
            return 0xff;
        return m.comram[addr & 0x1ff];
    }
    if ((addr & 0xfc00) == 0x3800)
    {
        if (addr <= 0x3804)
            return inputs_port(addr - 0x3800);
        if (addr >= 0x380b && addr <= 0x380f)
        {
            interrupt_ack(addr - 0x380b, 0xff);
            return 0xff;
        }
        return 0;
    }
    return 0; /* unmapped */
}

static void DD_HOT(main_write)(void *ctx, uint16_t addr, uint8_t data)
{
    (void)ctx;
    if ((addr & 0xf800) == 0x2000)
    {
        if (sub_suspended())
            m.comram[addr & 0x1ff] = data;
        maincpu.spin_break();
        return;
    }
    const uint16_t pal = is_dd2() ? 0x3c00 : 0x1000;
    if ((addr & 0xfc00) == pal)
    {
        if (addr & 0x200)
            m.palette_ext[addr & 0x1ff] = data;
        else
            m.palette[addr & 0x1ff] = data;
        m.palette_dirty = 1;
        return;
    }
    if ((addr & 0xfc00) == 0x3800)
    {
        switch (addr)
        {
        case 0x3808:
            bankswitch_w(data);
            break;
        case 0x3809:
            m.scrollx_lo = data;
            break;
        case 0x380a:
            m.scrolly_lo = data;
            break;
        case 0x380b:
        case 0x380c:
        case 0x380d:
        case 0x380e:
        case 0x380f:
            interrupt_ack(addr - 0x380b, data);
            break;
        }
    }
}

static void map_main(void)
{
    m6809_mem *mem = &maincpu.mem;
    for (int p = 0; p < 256; p++)
    {
        mem->rd[p] = NULL;
        mem->wr[p] = NULL;
    }
    const int ram_pages = is_dd2() ? 0x18 : 0x10;
    for (int p = 0; p < ram_pages; p++)
        mem->rd[p] = mem->wr[p] = m.ram + p * 256;
    const int pal = is_dd2() ? 0x3c : 0x10;
    for (int p = 0; p < 2; p++)
    {
        mem->rd[pal + p] = m.palette + p * 256;
        mem->rd[pal + 2 + p] = m.palette_ext + p * 256;
    }
    for (int p = 0; p < 8; p++)
    {
        mem->rd[0x18 + p] = mem->wr[0x18 + p] = m.fgram + p * 256;
        mem->rd[0x28 + p] = mem->wr[0x28 + p] = m.spriteram + p * 256;
        mem->rd[0x30 + p] = mem->wr[0x30 + p] = m.bgram + p * 256;
    }
    for (int p = 0x80; p < 0x100; p++)
        mem->rd[p] = main_fixed + (p - 0x80) * 256;
    mem->read = main_read;
    mem->write = main_write;
    mem->ctx = NULL;
    mem->irq_ack = NULL;
}

/* ---------------------------------------------------------------------------
 * The sprite CPU
 * ------------------------------------------------------------------------ */

/* Double Dragon: the HD63701's port 6 (MAME's sub_port6_w) */
static void mcu_port_w(void *ctx, int port, uint8_t data)
{
    (void)ctx;
    if (port != 6)
        return;
    if ((data & 0x1) == 0)
        mcu.set_input(INPUT_LINE_NMI, CLEAR_LINE);

    if (!(m.sub_port & 0x2) && (data & 0x2))
        maincpu.set_input(M6809_IRQ_LINE, ASSERT_LINE);

    m.sub_port = data;
}

static uint8_t mcu_read(void *ctx, uint16_t addr)
{
    (void)ctx;
    (void)addr;
    return 0; /* unmapped */
}

static void mcu_write(void *ctx, uint16_t addr, uint8_t data)
{
    (void)ctx;
    (void)addr;
    (void)data;
}

static void map_mcu(void)
{
    for (int p = 0; p < 256; p++)
    {
        mcu.rd[p] = NULL;
        mcu.wr[p] = NULL;
    }
    mcu.rd[0x80] = mcu.wr[0x80] = m.comram;
    mcu.rd[0x81] = mcu.wr[0x81] = m.comram + 256;
    mcu.read = mcu_read;
    mcu.write = mcu_write;
    mcu.port_w = mcu_port_w;
    mcu.ctx = NULL;
    mcu.rom = m.part[DD_P_SUB];
}

/* Double Dragon II: the Z80 */
static uint8_t sub_read(z80_t *cpu, uint16_t addr)
{
    (void)cpu;
    (void)addr;
    return 0;
}

static void sub_write(z80_t *cpu, uint16_t addr, uint8_t data)
{
    (void)cpu;
    (void)data;
    if (addr == 0xd000) /* ddragon2_sub_irq_ack_w */
        z80_set_nmi_line(&subz80, CLEAR_LINE);
    else if (addr == 0xe000) /* ddragon2_sub_irq_w */
        maincpu.set_input(M6809_IRQ_LINE, ASSERT_LINE);
}

static uint8_t sub_in(z80_t *cpu, uint16_t port)
{
    (void)cpu;
    (void)port;
    return 0xff;
}

static void sub_out(z80_t *cpu, uint16_t port, uint8_t data)
{
    (void)cpu;
    (void)port;
    (void)data;
}

static void map_subz80(void)
{
    z80_t *cpu = &subz80;
    for (int p = 0; p < 256; p++)
    {
        cpu->rd_page[p] = NULL;
        cpu->wr_page[p] = NULL;
    }
    for (int p = 0; p < 0xc0; p++)
        cpu->rd_page[p] = m.part[DD_P_SUB] + p * 256;
    for (int p = 0; p < 4; p++)
        cpu->rd_page[0xc0 + p] = cpu->wr_page[0xc0 + p] = m.comram + p * 256;
    cpu->read = sub_read;
    cpu->write = sub_write;
    cpu->in = sub_in;
    cpu->out = sub_out;
}

/* ---------------------------------------------------------------------------
 * Life cycle
 * ------------------------------------------------------------------------ */

void dd_init(dd_fmt_t fmt, int samplerate)
{
    memset(&m, 0, sizeof(m));
    m.set = -1;
    m.fmt = fmt;
    m.samplerate = samplerate;
    dd_video_init();
}

int dd_running(void)
{
    return m.set;
}

const dd_stats_t *dd_stats(void)
{
    return &m.stats;
}

uint32_t dd_fast_bytes(void)
{
    return m.fast_bytes;
}

void dd_set_dips(const uint8_t *ports)
{
    m.dsw0 = ports[DD_DIP_DSW0];
    m.dsw1 = ports[DD_DIP_DSW1];
}

void dd_reset(void)
{
    if (m.set < 0)
        return;
    memset(m.ram, 0, sizeof(m.ram));
    memset(m.palette, 0, sizeof(m.palette));
    memset(m.palette_ext, 0, sizeof(m.palette_ext));
    memset(m.fgram, 0, sizeof(m.fgram));
    memset(m.spriteram, 0, sizeof(m.spriteram));
    memset(m.bgram, 0, sizeof(m.bgram));
    memset(m.comram, 0, sizeof(m.comram));
    m.scrollx_lo = m.scrolly_lo = m.scrollx_hi = m.scrolly_hi = 0;
    m.sub_reset = m.sub_halt = 0;
    m.sub_port = 0;
    m.vblank = 0;
    m.palette_dirty = 1;
    m.nevents = 0;

    map_main();
    set_bank(0);
    maincpu.start();
    maincpu.reset();
    if (is_dd2())
    {
        z80_init(&subz80);
        z80_reset(&subz80);
        map_subz80();
    }
    else
    {
        map_mcu();
        mcu.start();
        mcu.reset();
    }
    dd_video_reset();
}

int dd_start(dd_set_id_t set, int variant, const uint8_t *const *parts, const uint32_t *part_sizes,
             dd_alloc_fn fast)
{
    if ((int)set < 0 || set >= DD_SET_COUNT)
        return 0;
    m.set = set;
    m.variant = variant;
    m.fast_bytes = 0;
    for (int p = 0; p < DD_P_COUNT; p++)
    {
        m.part[p] = parts[p];
        m.part_size[p] = part_sizes[p];
    }
    m.nchars = m.part_size[DD_P_CHARS] / 32;
    m.nsprites = m.part_size[DD_P_SPRITES] / 128;
    m.ntiles = m.part_size[DD_P_TILES] / 128;
    main_rom = m.part[DD_P_MAIN];
    main_fixed = main_rom + 0x8000;

    /* The main CPU's fixed ROM, read most of all, in SRAM when there is room
     * (32 KB): 8000-ffff of the region. */
    uint8_t *f = fast ? (uint8_t *)fast(0x8000) : NULL;
    if (f)
    {
        for (uint32_t i = 0; i < 0x8000; i++)
            f[i] = main_rom[0x8000 + i];
        main_fixed = f;
        m.fast_bytes += 0x8000;
    }

    const uint8_t dips[DD_DIP_PORTS] = {dd_sets[set].dsw0, dd_sets[set].dsw1};
    dd_set_dips(dips);
    dd_reset();
    dd_sound_start();
    return 1;
}

/* ---------------------------------------------------------------------------
 * The frame
 * ------------------------------------------------------------------------ */

/* MAME's scanline_to_vcount: 08..ff, then e8..ff, 272 lines */
static inline int scanline_to_vcount(int scanline)
{
    int vcount = scanline + 8;
    if (vcount < 0x100)
        return vcount;
    else
        return (vcount - 0x18) | 0x100;
}

/* Double Dragon II's sprite Z80 waits for its NMI in a loop of NOP and
 * JP 0049. Before a slice, a Z80 in a loop of nothing but NOP, JP and JR (no
 * register but PC, R and WZ changes) with no interrupt to take spins until the
 * slice ends, as interrupts come between slices: the slice passes without
 * running the core, which lives in flash. What the CPU would have done is
 * worked out exactly: the whole turns of the loop that leave the budget above
 * 0, then the loop's instructions one at a time until it is 0 or below, each
 * a fetch that steps R; a JP or JR sets WZ to its target. */
#define LOOP_MAX 8
static int DD_HOT(z80_idle_loop)(z80_t *cpu)
{
    const uint16_t pc0 = cpu->pc.w;
    uint16_t pcs[LOOP_MAX], next[LOOP_MAX];
    uint8_t cyc[LOOP_MAX], jump[LOOP_MAX];
    uint16_t a = pc0;
    int n = 0;
    while (n < LOOP_MAX)
    {
        const uint8_t *p = cpu->rd_page[a >> 8];
        if (!p || (a & 0xff) > 0xfd)
            return 0;
        const uint8_t *op = p + (a & 0xff);
        pcs[n] = a;
        if (op[0] == 0x00) /* NOP */
        {
            next[n] = (uint16_t)(a + 1);
            cyc[n] = 4;
            jump[n] = 0;
        }
        else if (op[0] == 0xc3) /* JP nn */
        {
            next[n] = (uint16_t)(op[1] | (op[2] << 8));
            cyc[n] = 10;
            jump[n] = 1;
        }
        else if (op[0] == 0x18) /* JR e */
        {
            next[n] = (uint16_t)(a + 2 + (int8_t)op[1]);
            cyc[n] = 12;
            jump[n] = 1;
        }
        else
            return 0;
        a = next[n++];
        if (a == pc0)
            break;
    }
    if (a != pc0)
        return 0;
    int period = 0;
    for (int k = 0; k < n; k++)
        period += cyc[k];
    /* the whole turns that leave the budget above 0 */
    const int turns = (cpu->icount - 1) / period;
    cpu->icount -= turns * period;
    cpu->r = (uint8_t)(cpu->r + turns * n);
    /* then an instruction at a time */
    int k = 0;
    while (cpu->icount > 0)
    {
        cpu->icount -= cyc[k];
        cpu->r++;
        if (jump[k])
            cpu->wz.w = next[k];
        cpu->pc.w = next[k];
        k = (k + 1) % n;
    }
    (void)pcs;
    return 1;
}

static void DD_HOT(run_z80)(z80_t *cpu, int cycles)
{
    cpu->icount += cycles;
#if !DD_NO_SPIN
    if (cpu->icount > 0 && !cpu->service_attention && !cpu->halt && z80_idle_loop(cpu))
        return;
#endif
    z80_run(cpu, 0);
}

#define SLICES_PER_LINE 4
#define MAIN_PER_SLICE (DD_MAIN_PER_LINE / SLICES_PER_LINE) /* 48 */
#define MCU_PER_SLICE 24                                      /* 1.5 MHz */
#define Z80_PER_SLICE 64                                      /* 4 MHz */

void DD_HOT(dd_run_frame)(uint32_t inputs)
{
    if (m.set < 0)
        return;
    m.inputs = inputs;
    m.nevents = 0;
    m.frame_cycle = 0;
    const int dd2 = is_dd2();

    for (int i = 0; i < DD_LINES; i++)
    {
        const int line = (DD_VBLANK_LINE + i) % DD_LINES;
        const int vcount_old = scanline_to_vcount(line == 0 ? DD_LINES - 1 : line - 1);
        const int vcount = scanline_to_vcount(line);

        /* on the rising edge of VBLK (vcount == F8), signal an NMI */
        if (vcount == 0xf8)
            maincpu.set_input(INPUT_LINE_NMI, ASSERT_LINE);

        /* set 1ms signal on rising edge of vcount & 8 */
        if (!(vcount_old & 8) && (vcount & 8))
            maincpu.set_input(M6809_FIRQ_LINE, ASSERT_LINE);

        m.vblank = line >= DD_VBLANK_LINE;

        for (int s = 0; s < SLICES_PER_LINE; s++)
        {
            DD_PROF_START(t0);
            main_slice_budget = maincpu.m_icount + MAIN_PER_SLICE;
            maincpu.run(MAIN_PER_SLICE);
            m.frame_cycle += MAIN_PER_SLICE;
#if DD_HOST_PROFILE
            sample_main();
#endif
            DD_PROF_ADD(0, t0);
            DD_PROF_START(t1);
            if (!sub_suspended())
            {
                if (dd2)
                    run_z80(&subz80, Z80_PER_SLICE);
                else
                    mcu.run(MCU_PER_SLICE);
            }
            DD_PROF_ADD(7, t1);
        }
    }
    m.stats.main_pc = maincpu.pc();
    m.stats.sub_pc = dd2 ? subz80.pc.w : mcu.pc();
}

int dd_take_events(const dd_event_t **events)
{
    *events = m.events;
    return m.nevents;
}
