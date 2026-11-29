// license:BSD-3-Clause
// copyright-holders:Aaron Giles
/*
 * Hitachi HD63701Y0, after MAME's src/devices/cpu/m6800; see hd63701.h. The
 * macros and functions below are MAME's (m6800.cpp, m6801.cpp) with the
 * device framework taken out.
 */
#include "hd63701.h"

/* On the board the sprite MCU's core runs from SRAM. */
#if defined(PICO_ON_DEVICE) && PICO_ON_DEVICE
#include "pico.h"
#ifndef HD63701_HOT
#define HD63701_HOT __not_in_flash("hd63701")
#endif
#endif
#ifndef HD63701_HOT
#define HD63701_HOT
#endif

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int8_t s8;
typedef int16_t s16;

#define pPPC m_ppc
#define pPC m_pc
#define pS m_s
#define pX m_x
#define pD m_d

#define PC m_pc.w.l
#define PCD m_pc.d
#define S m_s.w.l
#define SD m_s.d
#define X m_x.w.l
#define D m_d.w.l
#define A m_d.b.h
#define B m_d.b.l
#define CC m_cc

#define EAD m_ea.d
#define EA m_ea.w.l

/* memory interface */
#define M_RDOP(Addr) RM(Addr)
#define M_RDOP_ARG(Addr) RM(Addr)

/* macros to access memory */
#define IMMBYTE(b) \
    b = M_RDOP_ARG(PCD); \
    PC++
#define IMMWORD(w) \
    w.d = (M_RDOP_ARG(PCD) << 8) | M_RDOP_ARG((PCD + 1) & 0xffff); \
    PC += 2

#define PUSHBYTE(b) \
    WM(SD, b); \
    --S
#define PUSHWORD(w) \
    WM(SD, w.b.l); \
    --S; \
    WM(SD, w.b.h); \
    --S
#define PULLBYTE(b) \
    S++; \
    b = RM(SD)
#define PULLWORD(w) \
    S++; \
    w.d = RM(SD) << 8; \
    S++; \
    w.d |= RM(SD)

/* CC masks                       HI NZVC
                                7654 3210   */
#define CLR_HNZVC CC &= 0xd0
#define CLR_NZV CC &= 0xf1
#define CLR_HNZC CC &= 0xd2
#define CLR_NZVC CC &= 0xf0
#define CLR_Z CC &= 0xfb
#define CLR_ZC CC &= 0xfa
#define CLR_C CC &= 0xfe

/* macros for CC -- CC bits affected should be reset before calling */
#define SET_Z(a) \
    if (!(a))    \
    SEZ
#define SET_Z8(a) SET_Z(u8(a))
#define SET_Z16(a) SET_Z(u16(a))
#define SET_N8(a) CC |= (((a) & 0x80) >> 4)
#define SET_N16(a) CC |= (((a) & 0x8000) >> 12)
#define SET_H(a, b, r) CC |= ((((a) ^ (b) ^ (r)) & 0x10) << 1)
#define SET_C8(a) CC |= (((a) & 0x100) >> 8)
#define SET_C16(a) CC |= (((a) & 0x10000) >> 16)
#define SET_V8(a, b, r) CC |= ((((a) ^ (b) ^ (r) ^ ((r) >> 1)) & 0x80) >> 6)
#define SET_V16(a, b, r) CC |= ((((a) ^ (b) ^ (r) ^ ((r) >> 1)) & 0x8000) >> 14)

#define SET_FLAGS8I(a)               \
    {                                \
        CC |= flags8i[(a) & 0xff];   \
    }
#define SET_FLAGS8D(a)               \
    {                                \
        CC |= flags8d[(a) & 0xff];   \
    }

/* combos */
#define SET_NZ8(a) \
    {              \
        SET_N8(a); \
        SET_Z8(a); \
    }
#define SET_NZ16(a) \
    {               \
        SET_N16(a); \
        SET_Z16(a); \
    }
#define SET_FLAGS8(a, b, r) \
    {                       \
        SET_N8(r);          \
        SET_Z8(r);          \
        SET_V8(a, b, r);    \
        SET_C8(r);          \
    }
#define SET_FLAGS16(a, b, r) \
    {                        \
        SET_N16(r);          \
        SET_Z16(r);          \
        SET_V16(a, b, r);    \
        SET_C16(r);          \
    }

/* for treating an u8 as a signed s16 */
#define SIGNED(b) (s16(b & 0x80 ? b | 0xff00 : b))

/* Macros for addressing modes */
#define DIRECT IMMBYTE(EAD)
#define IMM8 EA = PC++
#define IMM16      \
    {              \
        EA = PC;   \
        PC += 2;   \
    }
#define EXTENDED IMMWORD(m_ea)
#define INDEXED                              \
    {                                        \
        EA = X + (u8)M_RDOP_ARG(PCD);        \
        PC++;                                \
    }

/* macros to set status flags */
#if defined(SEC)
#undef SEC
#endif
#define SEC CC |= 0x01
#define CLC CC &= 0xfe
#define SEZ CC |= 0x04
#define CLZ CC &= 0xfb
#define SEN CC |= 0x08
#define CLN CC &= 0xf7
#define SEV CC |= 0x02
#define CLV CC &= 0xfd
#define SEH CC |= 0x20
#define CLH CC &= 0xdf
#define SEI CC |= 0x10
#define CLI CC &= ~0x10

/* macros for convenience */
#define DIRBYTE(b)       \
    {                    \
        DIRECT;          \
        b = RM(EAD);     \
    }
#define DIRWORD(w)       \
    {                    \
        DIRECT;          \
        w.d = RM16(EAD); \
    }
#define EXTBYTE(b)       \
    {                    \
        EXTENDED;        \
        b = RM(EAD);     \
    }
#define EXTWORD(w)       \
    {                    \
        EXTENDED;        \
        w.d = RM16(EAD); \
    }

#define IDXBYTE(b)       \
    {                    \
        INDEXED;         \
        b = RM(EAD);     \
    }
#define IDXWORD(w)       \
    {                    \
        INDEXED;         \
        w.d = RM16(EAD); \
    }

/* Macros for branch instructions */
#define BRANCH(f)              \
    {                          \
        IMMBYTE(t);            \
        if (f)                 \
        {                      \
            PC += SIGNED(t);   \
        }                      \
    }
#define NXORV ((CC & 0x08) ^ ((CC & 0x02) << 2))
#define NXORC ((CC & 0x08) ^ ((CC & 0x01) << 3))

/* ---------------------------------------------------------------------------
 * Memory: the chip's own, then what the board puts outside it
 * ------------------------------------------------------------------------ */

inline uint8_t hd63701_cpu::RM(uint32_t addr)
{
    addr &= 0xffff;
    if (addr >= 0xc000)
        return rom[addr - 0xc000];
    if (addr < 0x0200)
    {
        if (addr >= 0x0040 && addr < 0x0140)
            return m_iram[addr];
        if (addr < 0x0028)
            return io_r((uint16_t)addr);
        return 0xff;
    }
    const uint8_t *p = rd[addr >> 8];
    return p ? p[addr & 0xff] : read(ctx, (uint16_t)addr);
}

inline void hd63701_cpu::WM(uint32_t addr, uint8_t value)
{
    addr &= 0xffff;
    if (addr >= 0xc000)
        return;
    if (addr < 0x0200)
    {
        if (addr >= 0x0040 && addr < 0x0140)
            m_iram[addr] = value;
        else if (addr < 0x0028)
            io_w((uint16_t)addr, value);
        return;
    }
    uint8_t *p = wr[addr >> 8];
    if (p)
        p[addr & 0xff] = value;
    else
        write(ctx, (uint16_t)addr, value);
}

// The ports' registers (hd6301y_io): DDR at 00/01/04/05/16/20, data at
// 02/03/06/07/15/17/18. A port's pins: the data where the DDR says output,
// high elsewhere (nothing drives the inputs here).
static int port_of_data(uint16_t reg)
{
    switch (reg)
    {
    case 0x02:
        return 1;
    case 0x03:
        return 2;
    case 0x06:
        return 3;
    case 0x07:
        return 4;
    case 0x15:
        return 5;
    case 0x17:
        return 6;
    case 0x18:
        return 7;
    }
    return 0;
}

static int port_of_ddr(uint16_t reg)
{
    switch (reg)
    {
    case 0x00:
        return 1;
    case 0x01:
        return 2;
    case 0x04:
        return 3;
    case 0x05:
        return 4;
    case 0x20:
        return 5;
    case 0x16:
        return 6;
    }
    return 0;
}

uint8_t hd63701_cpu::io_r(uint16_t reg)
{
    const int p = port_of_data(reg);
    if (p)
        return (uint8_t)((m_port_data[p] & m_port_ddr[p]) | (~m_port_ddr[p] & 0xff));
    return 0xff;
}

void hd63701_cpu::io_w(uint16_t reg, uint8_t data)
{
    int p = port_of_ddr(reg);
    if (p)
    {
        m_port_ddr[p] = data;
        if (port_w)
            port_w(ctx, p, (uint8_t)((m_port_data[p] & data) | (~data & 0xff)));
        return;
    }
    p = port_of_data(reg);
    if (p)
    {
        m_port_data[p] = data;
        if (port_w)
            port_w(ctx, p, (uint8_t)((data & m_port_ddr[p]) | (~m_port_ddr[p] & 0xff)));
    }
}

uint32_t hd63701_cpu::RM16(uint32_t Addr)
{
    uint32_t result = RM(Addr) << 8;
    return result | RM((Addr + 1) & 0xffff);
}

void hd63701_cpu::WM16(uint32_t Addr, PAIR *p)
{
    WM(Addr, p->b.h);
    WM((Addr + 1) & 0xffff, p->b.l);
}

/* IRQ enter */
void hd63701_cpu::enter_interrupt(const char *message, uint16_t irq_vector)
{
    (void)message;
    int cycles_to_eat = 0;

    if (m_wai_state & M6800_WAI)
    {
        cycles_to_eat = 4;
        m_wai_state &= ~M6800_WAI;
    }
    else
    {
        PUSHWORD(pPC);
        PUSHWORD(pX);
        PUSHBYTE(A);
        PUSHBYTE(B);
        PUSHBYTE(CC);
        cycles_to_eat = 12;
    }
    SEI;
    PCD = RM16(irq_vector);

    increment_counter(cycles_to_eat);
}

/* check the IRQ lines for pending interrupts */
void hd63701_cpu::check_irq_lines()
{
    if (m_nmi_pending)
    {
        m_wai_state &= ~M6800_SLP;
        m_nmi_pending = false;
        enter_interrupt("NMI", 0xfffc);
    }
    else if (m_irq_state != CLEAR_LINE)
    {
        /* standard IRQ */
        m_wai_state &= ~M6800_SLP;

        if (!(CC & 0x10))
            enter_interrupt("IRQ1", 0xfff8);
    }
}

/* include the opcode functions: 6800ops.hxx defines its handlers as members
 * of m6800_cpu_device */
#define m6800_cpu_device HD63701_HOT hd63701_cpu
#include "6800ops.hxx"
#undef m6800_cpu_device
#include "hd63701_tables.h"

/* ---------------------------------------------------------------------------
 * Life cycle
 * ------------------------------------------------------------------------ */

void hd63701_cpu::start()
{
    m_ppc.d = 0;
    m_pc.d = 0;
    m_s.d = 0;
    m_x.d = 0;
    m_d.d = 0;
    m_ea.d = 0;
    m_cc = 0;
    m_wai_state = 0;
    m_nmi_state = 0;
    m_nmi_pending = 0;
    m_irq_state = 0;
    m_icount = 0;
    for (int i = 0; i < (int)sizeof(m_iram); i++)
        m_iram[i] = 0;
}

void hd63701_cpu::reset()
{
    m_cc = 0xc0;
    SEI; /* IRQ disabled */
    PCD = RM16(0xfffe);

    m_wai_state = 0;
    m_nmi_state = 0;
    m_nmi_pending = 0;
    for (int p = 0; p < 8; p++)
        m_port_ddr[p] = m_port_data[p] = 0;
}

void hd63701_cpu::set_input(int irqline, int state)
{
    switch (irqline)
    {
    case INPUT_LINE_NMI:
        if (!m_nmi_state && state != CLEAR_LINE)
            m_nmi_pending = true;
        m_nmi_state = state;
        break;

    default:
        m_irq_state = state;
        break;
    }
}

void HD63701_HOT hd63701_cpu::execute_one()
{
    pPPC = pPC;
    uint8_t ireg = M_RDOP(PCD);
    PC++;
    (this->*hd63701_insn[ireg])();
    increment_counter(cycles_63701[ireg]);
    /* A jump or branch to itself waits for an interrupt (Double Dragon's
     * sprite MCU: JMP c02b), and interrupts reach the CPU only between
     * slices: the whole turns that still fit in the slice pass at once, and
     * the last one runs, so the slice ends at the cycle it would have. */
#if !DD_NO_SPIN
    if (m_pc.w.l == m_ppc.w.l)
    {
        const int period = cycles_63701[ireg];
        if (m_icount > period)
            m_icount -= ((m_icount - 1) / period) * period;
    }
#endif
}

void HD63701_HOT hd63701_cpu::run(int cycles)
{
    m_icount += cycles;
    check_irq_lines();
    while (m_icount > 0)
    {
        if (m_wai_state & (M6800_WAI | M6800_SLP))
            eat_cycles();
        else
            execute_one();
    }
}
