/*
 * The ROM sets, from MAME's technos/ddragon.cpp. The files are found by size
 * and CRC32 (romload.c), so their names are only for messages.
 *
 * Double Dragon: MAME's ddragon (World set 1) with its clones ddragonu,
 * ddragonua, ddragonub (US), ddragona (World set 2), ddragonj and ddragonja
 * (Japan), which differ in the four program ROMs of the main CPU; the sprite
 * MCU, the sound program, the graphics and the samples are the same in all
 * of them. Double Dragon II: MAME's ddragon2 (World) with ddragon2u (US) and
 * ddragon2j (Japan). A file that versions share is listed once, for all of
 * them: the loader matches by CRC and would otherwise find the same file
 * twice. MAME's merged zips hold every version (the clones in subfolders); a
 * split or non-merged set holds one. The bootlegs are not offered. The colour
 * and timing PROMs are not loaded: the emulation does not use them.
 *
 * The DIP switches start at MAME's defaults. A menu offers all of them but
 * the cabinet and flip screen switches (the flipped picture is not
 * emulated).
 */
#include "dd.h"

#define N(a) (uint8_t)(sizeof(a) / sizeof((a)[0]))

#define V0 0x01
#define V1 0x02
#define V2 0x04
#define V3 0x08
#define V4 0x10
#define V5 0x20
#define V6 0x40

/* Double Dragon: ddragon, ddragonu, ddragonua, ddragonub, ddragona, ddragonj,
 * ddragonja (V0..V6). Double Dragon II: ddragon2, ddragon2u, ddragon2j
 * (V0..V2). Generated from MAME's ROM_START blocks. */
static const dd_romfile_t files_ddragon[] = {
    {"21j-1.26", 0xae714964, 0x8000, DD_R_MAIN, 1, 0x08000, V0},
    {"21j-2-3.25", 0x5779705e, 0x8000, DD_R_MAIN, 1, 0x10000, V0 | V1 | V5},
    {"21a-3.24", 0xdbf24897, 0x8000, DD_R_MAIN, 1, 0x18000, V0 | V1 | V2 | V3 | V4},
    {"21j-4.23", 0x6c9f46fa, 0x8000, DD_R_MAIN, 1, 0x20000, V0},
    {"21jm-0.ic55", 0xf5232d03, 0x4000, DD_R_SUB, 1, 0x00000, 0},
    {"21j-0-1", 0x9efa95bb, 0x8000, DD_R_SOUND, 1, 0x08000, 0},
    {"21j-5", 0x7a8b8db4, 0x8000, DD_R_CHARS, 1, 0x00000, 0},
    {"21j-a", 0x574face3, 0x10000, DD_R_SPRITES, 1, 0x00000, 0},
    {"21j-b", 0x40507a76, 0x10000, DD_R_SPRITES, 1, 0x10000, 0},
    {"21j-c", 0xbb0bc76f, 0x10000, DD_R_SPRITES, 1, 0x20000, 0},
    {"21j-d", 0xcb4f231b, 0x10000, DD_R_SPRITES, 1, 0x30000, 0},
    {"21j-e", 0xa0a0c261, 0x10000, DD_R_SPRITES, 1, 0x40000, 0},
    {"21j-f", 0x6ba152f6, 0x10000, DD_R_SPRITES, 1, 0x50000, 0},
    {"21j-g", 0x3220a0b6, 0x10000, DD_R_SPRITES, 1, 0x60000, 0},
    {"21j-h", 0x65c7517d, 0x10000, DD_R_SPRITES, 1, 0x70000, 0},
    {"21j-8", 0x7c435887, 0x10000, DD_R_TILES, 1, 0x00000, 0},
    {"21j-9", 0xc6640aed, 0x10000, DD_R_TILES, 1, 0x10000, 0},
    {"21j-i", 0x5effb0a0, 0x10000, DD_R_TILES, 1, 0x20000, 0},
    {"21j-j", 0x5fb42e7c, 0x10000, DD_R_TILES, 1, 0x30000, 0},
    {"21j-6", 0x34755de3, 0x10000, DD_R_ADPCM1, 1, 0x00000, 0},
    {"21j-7", 0x904de6f8, 0x10000, DD_R_ADPCM2, 1, 0x00000, 0},
    {"21a-1-5.26", 0xe24a6e11, 0x8000, DD_R_MAIN, 1, 0x08000, V1},
    {"21a-4.23", 0x6ea16072, 0x8000, DD_R_MAIN, 1, 0x20000, V1},
    {"21a-1", 0x1d625008, 0x8000, DD_R_MAIN, 1, 0x08000, V2},
    {"21a-2_4", 0x5cd67657, 0x8000, DD_R_MAIN, 1, 0x10000, V2 | V3 | V4 | V6},
    {"21a-4_2", 0x9b019598, 0x8000, DD_R_MAIN, 1, 0x20000, V2 | V3},
    {"21a-1_6.bin", 0xf354b0e1, 0x8000, DD_R_MAIN, 1, 0x08000, V3},
    {"e1-1.26", 0x4b951643, 0x8000, DD_R_MAIN, 1, 0x08000, V4},
    {"e4-1.23", 0xb1e26935, 0x8000, DD_R_MAIN, 1, 0x20000, V4},
    {"21j-1-5.26", 0x42045dfd, 0x8000, DD_R_MAIN, 1, 0x08000, V5},
    {"21j-3.24", 0x3bdea613, 0x8000, DD_R_MAIN, 1, 0x18000, V5 | V6},
    {"21j-4-1.23", 0x728f87b9, 0x8000, DD_R_MAIN, 1, 0x20000, V5},
    {"21j-1-8.26", 0x54c1ef98, 0x8000, DD_R_MAIN, 1, 0x08000, V6},
    {"21j-4-2.23", 0x6312767d, 0x8000, DD_R_MAIN, 1, 0x20000, V6},
}; /* 34 files */

static const dd_romfile_t files_ddragon2[] = {
    {"26a9-04.bin", 0xf2cfc649, 0x8000, DD_R_MAIN, 1, 0x08000, V0 | V1},
    {"26aa-03.bin", 0x44dd5d4b, 0x8000, DD_R_MAIN, 1, 0x10000, V0 | V1},
    {"26ab-0.bin", 0x49ddddcd, 0x8000, DD_R_MAIN, 1, 0x18000, 0},
    {"26ac-0e.63", 0x57acad2c, 0x8000, DD_R_MAIN, 1, 0x20000, V0},
    {"26ae-0.bin", 0xea437867, 0x10000, DD_R_SUB, 1, 0x00000, 0},
    {"26ad-0.bin", 0x75e36cd6, 0x8000, DD_R_SOUND, 1, 0x00000, V0 | V1},
    {"26a8-0e.19", 0x4e80cd36, 0x10000, DD_R_CHARS, 1, 0x00000, V0 | V2},
    {"26j0-0.bin", 0xdb309c84, 0x20000, DD_R_SPRITES, 1, 0x00000, 0},
    {"26j1-0.bin", 0xc3081e0c, 0x20000, DD_R_SPRITES, 1, 0x20000, 0},
    {"26af-0.bin", 0x3a615aad, 0x20000, DD_R_SPRITES, 1, 0x40000, 0},
    {"26j2-0.bin", 0x589564ae, 0x20000, DD_R_SPRITES, 1, 0x60000, 0},
    {"26j3-0.bin", 0xdaf040d6, 0x20000, DD_R_SPRITES, 1, 0x80000, 0},
    {"26a10-0.bin", 0x6d16d889, 0x20000, DD_R_SPRITES, 1, 0xa0000, 0},
    {"26j4-0.bin", 0xa8c93e76, 0x20000, DD_R_TILES, 1, 0x00000, 0},
    {"26j5-0.bin", 0xee555237, 0x20000, DD_R_TILES, 1, 0x20000, 0},
    {"26j6-0.bin", 0xa84b2a29, 0x20000, DD_R_ADPCM1, 1, 0x00000, 0},
    {"26j7-0.bin", 0xbc6a48d5, 0x20000, DD_R_ADPCM1, 1, 0x20000, 0},
    {"26ac-02.bin", 0x097eaf26, 0x8000, DD_R_MAIN, 1, 0x20000, V1},
    {"26a8-0.bin", 0x3ad1049c, 0x10000, DD_R_CHARS, 1, 0x00000, V1},
    {"26a9-0_j.ic38", 0x5e4fcdff, 0x8000, DD_R_MAIN, 1, 0x08000, V2},
    {"26aa-0_j.ic52", 0xbfb4ee04, 0x8000, DD_R_MAIN, 1, 0x10000, V2},
    {"26ac-0_j.ic63", 0x165858c7, 0x8000, DD_R_MAIN, 1, 0x20000, V2},
    {"26ad-0.ic41", 0x3788af3b, 0x8000, DD_R_SOUND, 1, 0x00000, V2},
}; /* 23 files */


#define DIP_HELP(text) text ". Saving restarts game"
#define DIP(label, text, port, mask, names, values) {label, DIP_HELP(text), port, mask, N(values), names, values}

static const char *const coin_names[] = {
    "4 coins, 1 credit", "3 coins, 1 credit", "2 coins, 1 credit", "1 coin, 1 credit",
    "1 coin, 2 credits", "1 coin, 3 credits", "1 coin, 4 credits", "1 coin, 5 credits",
};
static const uint8_t coin_a[] = {0x00, 0x01, 0x02, 0x07, 0x06, 0x05, 0x04, 0x03};
static const uint8_t coin_b[] = {0x00, 0x08, 0x10, 0x38, 0x30, 0x28, 0x20, 0x18};

static const char *const difficulty_names[] = {"Easy", "Medium", "Hard", "Hardest"};
static const uint8_t difficulty_values[] = {0x01, 0x03, 0x02, 0x00};

static const char *const off_on_names[] = {"OFF", "ON"};
static const uint8_t demo_values[] = {0x00, 0x04};

static const char *const dd_bonus_names[] = {"20k", "40k", "30k, every 60k", "40k, every 80k"};
static const uint8_t dd_bonus_values[] = {0x10, 0x00, 0x30, 0x20};

static const char *const dd_lives_names[] = {"2", "3", "4", "Infinite (cheat)"};
static const uint8_t lives_values[] = {0xc0, 0x80, 0x40, 0x00};

static const dd_dip_t dips_ddragon[] = {
    DIP("Coin A", "Coin slot 1", DD_DIP_DSW0, 0x07, coin_names, coin_a),
    DIP("Coin B", "Coin slot 2", DD_DIP_DSW0, 0x38, coin_names, coin_b),
    DIP("Difficulty", "Game difficulty", DD_DIP_DSW1, 0x03, difficulty_names, difficulty_values),
    DIP("Demo sounds", "Sound in attract", DD_DIP_DSW1, 0x04, off_on_names, demo_values),
    DIP("Bonus life", "Extra lives", DD_DIP_DSW1, 0x30, dd_bonus_names, dd_bonus_values),
    DIP("Lives", "Lives at start", DD_DIP_DSW1, 0xc0, dd_lives_names, lives_values),
};

static const char *const kick_names[] = {"Easy", "Normal"};
static const uint8_t kick_values[] = {0x00, 0x08};

static const char *const timer_names[] = {"Very fast", "Fast", "Normal", "Slow"};
static const uint8_t timer_values[] = {0x00, 0x10, 0x30, 0x20};

static const char *const dd2_lives_names[] = {"1", "2", "3", "4"};

static const dd_dip_t dips_ddragon2[] = {
    DIP("Coin A", "Coin slot 1", DD_DIP_DSW0, 0x07, coin_names, coin_a),
    DIP("Coin B", "Coin slot 2", DD_DIP_DSW0, 0x38, coin_names, coin_b),
    DIP("Difficulty", "Game difficulty", DD_DIP_DSW1, 0x03, difficulty_names, difficulty_values),
    DIP("Demo sounds", "Sound in attract", DD_DIP_DSW1, 0x04, off_on_names, demo_values),
    DIP("Hurricane kick", "Easy or hard to do", DD_DIP_DSW1, 0x08, kick_names, kick_values),
    DIP("Timer", "Stage timer speed", DD_DIP_DSW1, 0x30, timer_names, timer_values),
    DIP("Lives", "Lives at start", DD_DIP_DSW1, 0xc0, dd2_lives_names, lives_values),
};

const dd_set_info_t dd_sets[DD_SET_COUNT] = {
    [DD_SET_DDRAGON] =
        {
            .title = "Double Dragon",
            .folder = "DDRAGON",
            .mameset = "ddragon",
            .variant_set = {"ddragon", "ddragonu", "ddragonua", "ddragonub", "ddragona", "ddragonj", "ddragonja"},
            .variant_name = {"World set 1", "US set 1", "US set 2", "US set 3", "World set 2", "Japan set 1",
                             "Japan set 2"},
            .nvariants = 7,
            .files = files_ddragon,
            .nfiles = N(files_ddragon),
            .region_size =
                {
                    [DD_R_MAIN] = 0x30000,
                    [DD_R_SUB] = 0x4000,
                    [DD_R_SOUND] = 0x10000,
                    [DD_R_CHARS] = 0x8000,
                    [DD_R_SPRITES] = 0x80000,
                    [DD_R_TILES] = 0x40000,
                    [DD_R_ADPCM1] = 0x10000,
                    [DD_R_ADPCM2] = 0x10000,
                },
            /* 1 coin 1 credit, upright, flip off; medium, demo sounds,
             * 30k and every 60k, 2 lives */
            .dsw0 = 0xff,
            .dsw1 = 0xff,
            .dips = dips_ddragon,
            .ndips = N(dips_ddragon),
        },
    [DD_SET_DDRAGON2] =
        {
            .title = "Double Dragon II",
            .folder = "DDRAGON2",
            .mameset = "ddragon2",
            .variant_set = {"ddragon2", "ddragon2u", "ddragon2j"},
            .variant_name = {"World", "US", "Japan"},
            .nvariants = 3,
            .files = files_ddragon2,
            .nfiles = N(files_ddragon2),
            .region_size =
                {
                    [DD_R_MAIN] = 0x30000,
                    [DD_R_SUB] = 0x10000,
                    [DD_R_SOUND] = 0x10000,
                    [DD_R_CHARS] = 0x10000,
                    [DD_R_SPRITES] = 0xc0000,
                    [DD_R_TILES] = 0x40000,
                    [DD_R_ADPCM1] = 0x40000,
                    [DD_R_ADPCM2] = 0,
                },
            /* 1 coin 1 credit, upright, flip off; hard, demo sounds, easy
             * hurricane kick, fast timer, 2 lives */
            .dsw0 = 0xff,
            .dsw1 = 0x96,
            .dips = dips_ddragon2,
            .ndips = N(dips_ddragon2),
        },
};

void dd_dip_defaults(dd_set_id_t set, int variant, uint8_t *ports)
{
    (void)variant;
    ports[DD_DIP_DSW0] = dd_sets[set].dsw0;
    ports[DD_DIP_DSW1] = dd_sets[set].dsw1;
}

int dd_dip_choice(const dd_dip_t *d, const uint8_t *ports)
{
    for (int c = 0; c < d->count; c++)
        if ((ports[d->port] & d->mask) == d->values[c])
            return c;
    return -1;
}

void dd_dip_select(const dd_dip_t *d, uint8_t *ports, int choice)
{
    ports[d->port] = (uint8_t)((ports[d->port] & ~d->mask) | d->values[choice]);
}

dd_files_t dd_variant_files(dd_set_id_t set, int v)
{
    const dd_set_info_t *s = &dd_sets[set];
    dd_files_t m = 0;
    for (int i = 0; i < s->nfiles; i++)
        if (!s->files[i].variants || (s->files[i].variants & (1u << v)))
            m |= (dd_files_t)1 << i;
    return m;
}

int dd_variant_found(dd_set_id_t set, dd_files_t found)
{
    for (int v = 0; v < dd_sets[set].nvariants; v++)
    {
        const dd_files_t need = dd_variant_files(set, v);
        if ((found & need) == need)
            return v;
    }
    return -1;
}

int dd_variant_nearest(dd_set_id_t set, dd_files_t found)
{
    int best = 0, best_missing = 1000;
    for (int v = 0; v < dd_sets[set].nvariants; v++)
    {
        const dd_files_t missing = dd_variant_files(set, v) & ~found;
        const int n = __builtin_popcountll(missing);
        if (n < best_missing)
        {
            best_missing = n;
            best = v;
        }
    }
    return best;
}
