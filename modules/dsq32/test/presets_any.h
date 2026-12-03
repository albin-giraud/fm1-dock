/* SPDX-License-Identifier: GPL-3.0-only */
/* The tests' presets: NI's snapshots if dsq32_presets.h is there (it is private), this port's own if not. */
#include "../dsq_presets_own.h"
#if defined(__has_include)
#if __has_include("../dsq32_presets.h")
#include "../dsq32_presets.h"
#endif
#endif

static int preset_count(void)
{
#ifdef DSQ_HAVE_FACTORY
    return DSQ_NFACTORY;
#else
    return (int)DSQ_NOWN;
#endif
}

static const dsq_preset_t *preset_any(int k)
{
    static dsq_preset_t o;
#ifdef DSQ_HAVE_FACTORY
    return &DSQ_FACTORY[k % DSQ_NFACTORY];
#else
    const dsq_own_t *s = &DSQ_OWN[(uint32_t)k % DSQ_NOWN];
    uint8_t *z = (uint8_t *)&o;
    for (uint32_t i = 0; i < sizeof o; i++) z[i] = 0;
    for (uint32_t i = 0; i < NPARAM; i++) o.p[i] = PDESC[i].def;
    o.p[P_S_END] = (uint8_t)(s->end - 1u);
    for (uint32_t i = 0; i < 8; i++) o.grid[i] = s->grid[i];
    for (uint32_t i = 0; i < NSTEP; i++) o.morph[i] = s->morph[i];
    for (uint32_t i = 0; i < 15 && s->name[i]; i++) o.name[i] = s->name[i];
    return &o;
#endif
}
