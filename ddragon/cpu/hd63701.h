// license:BSD-3-Clause
// copyright-holders:Aaron Giles
/*
 * Hitachi HD63701Y0, after MAME's src/devices/cpu/m6800 (m6800.cpp,
 * m6801.cpp, 6800ops.hxx; license BSD-3-Clause, copyright-holders Aaron
 * Giles), outside MAME's device framework.
 *
 * The instructions are MAME's 6800ops.hxx, unchanged, with the HD63701's
 * opcode and cycle tables (hd63701_tables.h). Of the chip's peripherals only
 * what Double Dragon's sprite MCU uses is here: the 256 bytes of internal RAM
 * (0040-013f), the data direction and data registers of the ports, with port
 * 6 driving a callback, and the NMI. The timers and the serial interface are
 * not emulated: the MCU's program masks IRQ1 and points every other vector
 * at an RTI. The 16 KB internal ROM sits at c000-ffff.
 *
 * An instruction that jumps to itself (the MCU's idle loop) spins until the
 * end of the slice, as the board changes the interrupt lines only between
 * slices: its whole turns pass at once (see execute_one).
 */
#ifndef DD_HD63701_H
#define DD_HD63701_H

#include <stdint.h>

#ifndef CLEAR_LINE
#define CLEAR_LINE 0
#define ASSERT_LINE 1
#endif
#ifndef INPUT_LINE_NMI
#define INPUT_LINE_NMI 32
#endif

class hd63701_cpu
{
public:
    // MAME's PAIR, little-endian host
    union PAIR
    {
        struct
        {
            uint8_t l, h, h2, h3;
        } b;
        struct
        {
            uint16_t l, h;
        } w;
        uint32_t d;
    };

    // Memory outside the chip: 256-byte pages read and written straight, or
    // through the callbacks. The chip's own RAM, registers and ROM come first.
    const uint8_t *rd[256];
    uint8_t *wr[256];
    uint8_t (*read)(void *ctx, uint16_t addr);
    void (*write)(void *ctx, uint16_t addr, uint8_t data);
    // a write to port n (1..7): the pins (inputs high)
    void (*port_w)(void *ctx, int port, uint8_t data);
    void *ctx;
    const uint8_t *rom; // the 16 KB internal ROM

    int m_icount = 0;

    void start();
    void reset();
    void set_input(int irqline, int state);
    void run(int cycles);
    uint16_t pc() const { return m_pc.w.l; }

private:
    typedef void (hd63701_cpu::*op_func)();

    enum
    {
        M6800_WAI = 8,   // set when WAI is waiting for an interrupt
        M6800_SLP = 0x10 // HD63701 only
    };

    PAIR m_ppc; // Previous program counter
    PAIR m_pc;  // Program counter
    PAIR m_s;   // Stack pointer
    PAIR m_x;   // Index register
    PAIR m_d;   // Accumulators
    PAIR m_ea;  // effective address (temporary variable)
    uint8_t m_cc;          // Condition codes
    uint8_t m_wai_state;   // WAI opcode state (or sleep opcode state)
    uint8_t m_nmi_state;   // NMI line state
    uint8_t m_nmi_pending; // NMI pending
    uint8_t m_irq_state;   // IRQ1 line state

    uint8_t m_iram[0x200]; // 0000-01ff: the RAM at 0040-013f, the rest unused
    uint8_t m_port_ddr[8], m_port_data[8];

    static const uint8_t flags8i[256];
    static const uint8_t flags8d[256];
    static const uint8_t cycles_63701[256];
    static const op_func hd63701_insn[256];

    uint8_t RM(uint32_t addr);
    void WM(uint32_t addr, uint8_t value);
    uint8_t io_r(uint16_t reg);
    void io_w(uint16_t reg, uint8_t data);
    uint32_t RM16(uint32_t Addr);
    void WM16(uint32_t Addr, PAIR *p);
    void enter_interrupt(const char *message, uint16_t irq_vector);
    void check_irq_lines();
    void increment_counter(int amount) { m_icount -= amount; }
    void eat_cycles()
    {
        if (m_icount > 0)
            increment_counter(m_icount);
    }
    void take_trap() { enter_interrupt("TRAP", 0xffee); }
    void logerror(...) {}
    void execute_one();

    void aba();
    void abx();
    void adca_di();
    void adca_ex();
    void adca_im();
    void adca_ix();
    void adcb_di();
    void adcb_ex();
    void adcb_im();
    void adcb_ix();
    void adcx_im();
    void adda_di();
    void adda_ex();
    void adda_im();
    void adda_ix();
    void addb_di();
    void addb_ex();
    void addb_im();
    void addb_ix();
    void addd_di();
    void addd_ex();
    void addd_im();
    void addd_ix();
    void addx_ex();
    void aim_di();
    void aim_ix();
    void anda_di();
    void anda_ex();
    void anda_im();
    void anda_ix();
    void andb_di();
    void andb_ex();
    void andb_im();
    void andb_ix();
    void asl_ex();
    void asl_ix();
    void asla();
    void aslb();
    void asld();
    void asr_ex();
    void asr_ix();
    void asra();
    void asrb();
    void bcc();
    void bcs();
    void beq();
    void bge();
    void bgt();
    void bhi();
    void bita_di();
    void bita_ex();
    void bita_im();
    void bita_ix();
    void bitb_di();
    void bitb_ex();
    void bitb_im();
    void bitb_ix();
    void ble();
    void bls();
    void blt();
    void bmi();
    void bne();
    void bpl();
    void bra();
    void brn();
    void bsr();
    void btst_ix();
    void bvc();
    void bvs();
    void cba();
    void clc();
    void cli();
    void clr_ex();
    void clr_ix();
    void clra();
    void clrb();
    void clv();
    void cmpa_di();
    void cmpa_ex();
    void cmpa_im();
    void cmpa_ix();
    void cmpb_di();
    void cmpb_ex();
    void cmpb_im();
    void cmpb_ix();
    void cmpx_di();
    void cmpx_ex();
    void cmpx_im();
    void cmpx_ix();
    void com_ex();
    void com_ix();
    void coma();
    void comb();
    void cpx_di();
    void cpx_ex();
    void cpx_im();
    void cpx_ix();
    void daa();
    void dec_ex();
    void dec_ix();
    void deca();
    void decb();
    void des();
    void dex();
    void eim_di();
    void eim_ix();
    void eora_di();
    void eora_ex();
    void eora_im();
    void eora_ix();
    void eorb_di();
    void eorb_ex();
    void eorb_im();
    void eorb_ix();
    void illegl1();
    void illegl2();
    void illegl3();
    void inc_ex();
    void inc_ix();
    void inca();
    void incb();
    void ins();
    void inx();
    void jmp_ex();
    void jmp_ix();
    void jsr_di();
    void jsr_ex();
    void jsr_ix();
    void lda_di();
    void lda_ex();
    void lda_im();
    void lda_ix();
    void ldb_di();
    void ldb_ex();
    void ldb_im();
    void ldb_ix();
    void ldd_di();
    void ldd_ex();
    void ldd_im();
    void ldd_ix();
    void lds_di();
    void lds_ex();
    void lds_im();
    void lds_ix();
    void ldx_di();
    void ldx_ex();
    void ldx_im();
    void ldx_ix();
    void lsr_ex();
    void lsr_ix();
    void lsra();
    void lsrb();
    void lsrd();
    void mul();
    void neg_ex();
    void neg_ix();
    void nega();
    void negb();
    void nop();
    void oim_di();
    void oim_ix();
    void ora_di();
    void ora_ex();
    void ora_im();
    void ora_ix();
    void orb_di();
    void orb_ex();
    void orb_im();
    void orb_ix();
    void psha();
    void pshb();
    void pshx();
    void pula();
    void pulb();
    void pulx();
    void rol_ex();
    void rol_ix();
    void rola();
    void rolb();
    void ror_ex();
    void ror_ix();
    void rora();
    void rorb();
    void rti();
    void rts();
    void sba();
    void sbca_di();
    void sbca_ex();
    void sbca_im();
    void sbca_ix();
    void sbcb_di();
    void sbcb_ex();
    void sbcb_im();
    void sbcb_ix();
    void sec();
    void sei();
    void sev();
    void slp();
    void sta_di();
    void sta_ex();
    void sta_im();
    void sta_ix();
    void stb_di();
    void stb_ex();
    void stb_im();
    void stb_ix();
    void std_di();
    void std_ex();
    void std_im();
    void std_ix();
    void sts_di();
    void sts_ex();
    void sts_im();
    void sts_ix();
    void stx_di();
    void stx_ex();
    void stx_im();
    void stx_ix();
    void stx_nsc();
    void suba_di();
    void suba_ex();
    void suba_im();
    void suba_ix();
    void subb_di();
    void subb_ex();
    void subb_im();
    void subb_ix();
    void subd_di();
    void subd_ex();
    void subd_im();
    void subd_ix();
    void swi();
    void tab();
    void tap();
    void tba();
    void tim_di();
    void tim_ix();
    void tpa();
    void trap();
    void tst_ex();
    void tst_ix();
    void tsta();
    void tstb();
    void tsx();
    void txs();
    void undoc1();
    void undoc2();
    void wai();
    void xgdx();
};

#endif
