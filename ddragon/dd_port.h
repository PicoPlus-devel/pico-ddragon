/*
 * Build glue shared by the Double Dragon core. The core has no Pico
 * dependencies, so the same sources build for the board and for the host
 * harness in hosttest/. On the board the hot paths go to SRAM.
 *
 * So do the tables they read: DD_RAM_DATA, the SDK's __not_in_flash (not
 * merely leaving out const: GCC puts a table that is never written in flash
 * all the same). Flash is read through the XIP cache, which the ROMs in PSRAM
 * and core1's sound code compete for; a table there misses all the time, and
 * each miss waits for the QSPI bus. The same goes for library calls (memset,
 * memcpy, 64-bit division), which live in flash: the hot paths use loops.
 *
 * From pico-salamander's sal_port.h.
 */
#ifndef DD_PORT_H
#define DD_PORT_H

#if defined(PICO_ON_DEVICE) && PICO_ON_DEVICE
#include "pico.h"
#define DD_HOT(f) __not_in_flash_func(f)
#define DD_RAM_DATA __not_in_flash("dd")
/* for const tables: a section of their own, as a read-only and a writable
 * object cannot share one */
#define DD_RAM_CONST __not_in_flash("ddro")
#else
#define DD_HOT(f) f
#define DD_RAM_DATA
#define DD_RAM_CONST
#endif

/* The Z80 core (z80.c, 80 KB of code) runs from flash unless the build asks
 * for SRAM. */
#if DD_Z80_IN_SRAM
#define DD_Z80_HOT(f) DD_HOT(f)
#else
#define DD_Z80_HOT(f) f
#endif

#endif
