/* Which Tokyo Jungle release this build is for, and US -> EU guest addresses.
 *
 * Hand-written guest addresses in the port are the North American release's (NPUA80523 v1.00).
 * The European release (NPEA00275 v1.00) is the same program with parts of the code and
 * read-only data at shifted addresses; TJ_ADDR() gives the address in the release being built.
 * CMake defines TJ_REGION_EU for -DTJ_REGION=EU and force-includes this header everywhere.
 *
 * Same table as scripts/tj_region.py (keep them in step); scripts/region_map.py measures the
 * shifts and checks every TJ_ADDR() literal against both EBOOTs.
 */
#ifndef TJ_REGION_H
#define TJ_REGION_H

#include <stdint.h>
#include <stdlib.h>

#ifdef TJ_REGION_EU
#define TJ_TITLE_ID "NPEA00275"
/* PS3 system language when the launcher sets none: the European data has no lang/EN (US). */
#define TJ_DEFAULT_LANGUAGE 18 /* CELL_SYSUTIL_LANG_ENGLISH_GB */
#else
#define TJ_TITLE_ID "NPUA80523"
#define TJ_DEFAULT_LANGUAGE 1  /* CELL_SYSUTIL_LANG_ENGLISH_US */
#endif

static inline uint32_t tj_addr(uint32_t us)
{
#ifdef TJ_REGION_EU
    /* Inside func_001E7404, which EU rewrote: mapped one by one. */
    if (us == 0x001E9190u) return 0x001E9184u;
    if (us == 0x001E93E8u) return 0x001E9358u;
    static const struct { uint32_t lo, hi; int32_t delta; } shifts[] = {
        { 0x001A1FECu, 0x001CF384u, -0x20 },
        { 0x001CF384u, 0x001D3FE4u, -0x0C },
        { 0x001D3FE4u, 0x001ED6E0u, +0x08 },
        { 0x001ED6E0u, 0x001ED9C8u, -0x0C },
        { 0x001ED9C8u, 0x001F0848u, +0x60 },
        { 0x001F0848u, 0x0029CC60u, +0xD0 },
        /* 0x0029CC60..0x0029D810: a string pool whose entries move by different amounts. */
        { 0x0029D810u, 0x002A2878u, +0xD0 },
        { 0x002A2878u, 0x00336268u, +0x100 },
    };
    for (unsigned i = 0; i < sizeof shifts / sizeof shifts[0]; i++)
        if (us >= shifts[i].lo && us < shifts[i].hi)
            return (uint32_t)((int32_t)us + shifts[i].delta);
#endif
    return us;
}

#define TJ_ADDR(us) tj_addr(us)

/* The PS3 system language the game sees (CELL_SYSUTIL_SYSTEMPARAM_ID_LANG): TJ_SYSTEM_LANGUAGE
 * from the launcher (0-19, CELL_SYSUTIL_LANG_*), else TJ_DEFAULT_LANGUAGE. */
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"  /* getenv: read once, no reuse */
#endif
static inline int tj_system_language(void)
{
    const char* v = getenv("TJ_SYSTEM_LANGUAGE");
    if (v && *v >= '0' && *v <= '9') {
        int n = atoi(v);
        if (n >= 0 && n <= 19) return n;
    }
    return TJ_DEFAULT_LANGUAGE;
}
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#endif
