/* SPDX-License-Identifier: GPL-3.0-only */
/* Patterns of this port's own (the sounds are the parameters' defaults, see tools/params.py):
 * what the module plays when dsq32_presets.h (NI's snapshots, private) is not there.
 * Rows: BD SD CH OH T1 T2 CR ACC; bit s = step s (step 1 is bit 0). */
typedef struct { const char *name; uint32_t grid[8]; uint8_t morph[NSTEP]; uint8_t end; } dsq_own_t;

#define B(a, b, c, d) ((uint32_t)(a) | ((uint32_t)(b) << 8) | ((uint32_t)(c) << 16) | ((uint32_t)(d) << 24))
static const dsq_own_t DSQ_OWN[] = {
    {"init", {0}, {0}, 16},
    {"four floor",
     {B(0x11, 0x11, 0x11, 0x11), B(0x10, 0x10, 0x10, 0x10), B(0x44, 0x44, 0x44, 0x44), 0,
      0, 0, B(0x01, 0, 0, 0), B(0x11, 0x11, 0x11, 0x11)},
     {0}, 16},
    {"electro",
     {B(0x05, 0x0D, 0x05, 0x01), B(0x10, 0x10, 0x10, 0xD0), B(0x55, 0xD5, 0x55, 0xF5), B(0, 0x10, 0, 0),
      B(0x12, 0x04, 0, 0), B(0, 0, 0x01, 0x40), B(0x04, 0, 0x04, 0), B(0x01, 0x01, 0x01, 0x01)},
     {0, 48, 0, 37, 54, 0, 0, 62, 0, 0, 39, 66, 0, 51, 0, 0, 0, 0, 0, 0, 53, 0, 0, 0, 0, 0, 0, 0, 32, 0, 70, 23}, 32},
    {"broken",
     {B(0x21, 0x24, 0x21, 0x0A), B(0x88, 0x08, 0x88, 0x48), B(0xEE, 0xEE, 0xEE, 0xEF), B(0x10, 0, 0x10, 0x01),
      0, B(0, 0x80, 0, 0x20), 0, B(0x09, 0x08, 0x09, 0x08)},
     {10, 0, 30, 0, 60, 0, 20, 0, 10, 0, 30, 0, 80, 0, 20, 0, 10, 0, 30, 0, 60, 0, 20, 0, 10, 0, 30, 0, 90, 0, 40, 0}, 32},
};
#undef B
#define DSQ_NOWN ((uint32_t)(sizeof DSQ_OWN / sizeof DSQ_OWN[0]))
