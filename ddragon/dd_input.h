/*
 * The controllers onto the cabinet, shared by the board (main.cpp) and the
 * host harness, so that both behave the same.
 *
 * The game reads the face buttons by role (dd_pads_roles()), named here as a
 * pad with four face buttons has them in the SNES button layout:
 *
 *   d-pad        joystick (8-way)
 *   Y            Double Dragon: button 3, punch;
 *                Double Dragon II: button 1, attack left
 *   B            button 2, jump
 *   A            Double Dragon: button 1, kick;
 *                Double Dragon II: button 3, attack right
 *   X            as Y
 *
 * A pad with two face buttons (NES) or a keyboard plays Y on its B and B on
 * its A, so that B attacks and A jumps; so does a pad with four in the NES
 * button layout (the Button Layout setting, NES by default), which plays A on
 * its Y. Double Dragon II's attack buttons hit to the left (button 1) and to
 * the right (button 3) whichever way the fighter faces, so there the button
 * on the left of the pad attacks to the left (dd_pads_t.directional).
 *
 * The rest goes by the pad's own buttons:
 *   SELECT       coin, when released, unless another button was pressed
 *                while it was held (SELECT + START opens the settings menu)
 *   START        1 player start; START on the second controller: 2 players
 *   START + A    shows or hides the frame rate; while START is held, the
 *                face buttons do not play
 *
 * The second controller plays player 2; its SELECT inserts a coin in the
 * second slot, the same way. Rapid fire, when set (Rapid Fire on B, named
 * for a NES pad), applies to Y: 4 frames pressed, 4 released.
 */
#ifndef DD_INPUT_H
#define DD_INPUT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Pad buttons: those of io::GamePadState mapped by the board, the host's
 * keyboard (host_sdl.h uses the same bits). */
#define DD_PAD_A 0x001
#define DD_PAD_B 0x002
#define DD_PAD_X 0x004
#define DD_PAD_Y 0x008
#define DD_PAD_SELECT 0x010
#define DD_PAD_START 0x020
#define DD_PAD_UP 0x040
#define DD_PAD_DOWN 0x080
#define DD_PAD_LEFT 0x100
#define DD_PAD_RIGHT 0x200
#define DD_PAD_COIN 0x400   /* a coin key of its own (host: 5) */
#define DD_PAD_START2 0x800 /* a 2 player start key (host: 2) */

typedef struct
{
    uint32_t prev, prev2;
    int select_used, select2_used;
    int coin, coin2;
    int wait_release;
    uint32_t frame;
    int directional; /* Double Dragon II: A attacks right, X/Y left */
} dd_pads_t;

/* Clears the state (but for `directional`); buttons held now count only once
 * released (after the settings menu, which returns with buttons still down). */
void dd_pads_reset(dd_pads_t *s);

/* A pad's buttons by role (see above): as they are for a pad with four face
 * buttons in the SNES button layout (snes_layout), else B plays Y, A plays B
 * and Y plays A. */
uint32_t dd_pads_roles(uint32_t pad, int snes_layout);

/* One frame: the two controllers to DD_IN_* bits. p1 and p2 are the pads'
 * own buttons (coin, start, the menu), g1 and g2 the same by role
 * (dd_pads_roles(), for each pad), which the game plays. *settings is set
 * when SELECT + START was pressed, *fps when START + A was. */
uint32_t dd_pads_map(dd_pads_t *s, uint32_t p1, uint32_t p2, uint32_t g1, uint32_t g2, int rapid, int *settings,
                     int *fps);

#ifdef __cplusplus
}
#endif

#endif
