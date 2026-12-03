/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
 * SHRUB V1.60 on the SMK-37 Elite: Flash address translation (layout unchanged since V1.59).
 * SHRUB keeps the FM-1 layout internally; its three Flash function pointers
 * (0x01C08014 erase, 0x01C08018 read, 0x01C0801C write) point here instead of
 * at the SRAM primitives. The Elite's factory sectors are never reachable:
 * USRTRIM 0xC1000 (key/pad/pedal calibration) and 0xFF000 (m-bootloader's
 * calibration copy, chip data). Nothing below 0xA8000 (boot, firmware, RES1,
 * format marker) can be erased or written by SHRUB.
 *
 *   SHRUB (FM-1)          Elite (physical)
 *   0x93000-0xAC000  ->  0xA8000-0xC1000   storage A
 *   0xAC000-0xE5000  ->  0xC2000-0xFB000   storage B
 *   0xE5000-0xE9000  ->  reads 0xFF, never written
 *   0xE9000-0xEA000  ->  0xFB000-0xFC000   SHRUB BTIF
 *   0xEA000-0xFC000  ->  0x95000-0xA7000   RES1 wavetables (XIP 0x02091000)
 *   0xFC000-0xFF000  ->  0xFC000-0xFF000   preset journal sectors 17-19 (new in V1.59)
 *   (0xA7000: SIR BROCCOLI format marker) */
#include <stdint.h>
#include <stddef.h>
#include "shrub.h"

void *memset(void *d, int c, size_t n);

enum { MAP_DIRECT, MAP_BLANK };
struct segment { uint32_t lo, hi; int32_t delta; uint8_t kind; };
static const struct segment segments[] = {
    {0x093000u, 0x0AC000u,  0x15000, MAP_DIRECT},
    {0x0AC000u, 0x0E5000u,  0x16000, MAP_DIRECT},
    {0x0E5000u, 0x0E9000u,  0,       MAP_BLANK},
    {0x0E9000u, 0x0EA000u,  0x12000, MAP_DIRECT},
    {0x0EA000u, 0x0FC000u, -0x55000, MAP_DIRECT},
    {0x0FC000u, 0x0FF000u,  0,       MAP_DIRECT},
};

static const struct segment *find(uint32_t a)
{
    for (unsigned i = 0; i < sizeof segments / sizeof segments[0]; ++i)
        if (a >= segments[i].lo && a < segments[i].hi) return &segments[i];
    return 0;
}

/* Physical sectors that may be erased or programmed. */
static int writable(uint32_t phys, uint32_t bytes)
{
    uint32_t end = phys + bytes;
    if (end < phys || phys < 0xA8000u || end > 0xFF000u) return 0;
    if (phys < 0xC2000u && end > 0xC1000u) return 0;
    return 1;
}

int elite_flash_read(uint32_t address, void *data, uint32_t bytes)
{
    uint8_t *out = data;
    while (bytes) {
        const struct segment *s = find(address);
        uint32_t n = bytes;
        if (!s) {
            /* Below SHRUB's storage: same address (firmware area); else refuse. */
            if (address + bytes > 0x93000u || address + bytes < address) return -1;
            return shrub_flash_read_raw(address, out, bytes);
        }
        if (n > s->hi - address) n = s->hi - address;
        if (s->kind == MAP_BLANK) memset(out, 0xff, n);
        else {
            uint32_t phys = (uint32_t)((int32_t)address + s->delta);
            if (phys < 0xC2000u && phys + n > 0xC1000u) return -1;
            if (phys + n > 0xFF000u) return -1;
            int r = shrub_flash_read_raw(phys, out, n);
            if (r) return r;
        }
        address += n; out += n; bytes -= n;
    }
    return 0;
}

int elite_flash_erase(uint32_t address)
{
    const struct segment *s = find(address);
    if (!s || s->kind != MAP_DIRECT || (address & 0xfffu)) return -1;
    uint32_t phys = (uint32_t)((int32_t)address + s->delta);
    if (!writable(phys, 0x1000u)) return -1;
    return shrub_flash_erase_raw(phys);
}

int elite_flash_write(uint32_t address, const void *data, uint32_t bytes)
{
    const uint8_t *in = data;
    while (bytes) {
        const struct segment *s = find(address);
        if (!s || s->kind != MAP_DIRECT) return -1;
        uint32_t n = bytes;
        if (n > s->hi - address) n = s->hi - address;
        uint32_t phys = (uint32_t)((int32_t)address + s->delta);
        if (!writable(phys, n)) return -1;
        int r = shrub_flash_write_raw(phys, in, n);
        if (r) return r;
        address += n; in += n; bytes -= n;
    }
    return 0;
}

/* First start after installation: SHRUB storage must not inherit another
 * firmware's data. Storage A, storage B, SHRUB's BTIF and the preset journal's
 * last three sectors (0xA8000-0xC1000, 0xC2000-0xFF000) are erased here once,
 * then a marker is written at 0xA7000 (outside every SHRUB area, just above the
 * package). Sectors that are already blank are skipped. Runs before any SHRUB
 * interrupt is attached; the SRAM primitives end with "sti", so interrupts are
 * masked again after each.
 *
 * Coming from a SHRUB V1.33 build (marker FMT1 at 0xFC000), the saves are kept:
 * both versions use the same "SHS1" journal sectors, as on an FM-1 updated from
 * V1.33 to V1.59, and V1.59 only adds three sectors where the old marker was. */
#define FORMAT_MARKER_PHYS 0xA7000u
#define OLD_MARKER_PHYS    0xFC000u
#define STORAGE_END        0xFF000u
#define XIP_OF(phys) ((const volatile uint32_t *)(uintptr_t)(0x02000000u + (phys) - 0x4000u))
static const char format_tag[16] __attribute__((aligned(4))) = "SHRUB-ELITE-FMT2";
static const char old_format_tag[16] __attribute__((aligned(4))) = "SHRUB-ELITE-FMT1";

static int phys_blank(uint32_t phys, uint32_t bytes)
{
    const volatile uint32_t *p = XIP_OF(phys);
    for (uint32_t i = 0; i < bytes / 4u; ++i) if (p[i] != 0xffffffffu) return 0;
    return 1;
}

static void xip_invalidate(uint32_t phys, uint32_t bytes)
{
    for (uint32_t a = 0x02000000u + phys - 0x4000u; a < 0x02000000u + phys - 0x4000u + bytes; a += 32u) {
        while (!(*(volatile uint32_t *)0x1eee008u & 0x4000u)) {}
        __asm__ volatile("flushinv [%0]" :: "r"(a) : "memory");
    }
    __asm__ volatile("csync" ::: "memory");
}

static int tag_at(uint32_t phys, const char *text)
{
    const volatile uint32_t *m = XIP_OF(phys);
    const uint32_t *tag = (const uint32_t *)text;
    return m[0] == tag[0] && m[1] == tag[1] && m[2] == tag[2] && m[3] == tag[3];
}

/* SHRUB's journal areas (presets: SHRUB 0x93000-0xA4000 and 0xFC000-0xFF000,
 * settings: 0xE0000-0xE5000) hold only "SHS1" sectors or blank ones. Anything
 * else there was written by another firmware since SHRUB last ran: format again.
 * The last range is skipped when migrating (it still holds the old marker). */
static int foreign_journal(unsigned ranges_to_check)
{
    static const uint32_t ranges[3][2] = {{0xA8000u, 0xB9000u}, {0xF6000u, 0xFB000u}, {0xFC000u, 0xFF000u}};
    for (unsigned r = 0; r < ranges_to_check; ++r)
        for (uint32_t s = ranges[r][0]; s < ranges[r][1]; s += 0x1000u)
            if (*XIP_OF(s) != 0x31534853u && !phys_blank(s, 0x1000u)) return 1;
    return 0;
}

static int erase_sector(uint32_t s)
{
    if (phys_blank(s, 0x1000u)) return 0;
    int r = shrub_flash_erase_raw(s);
    __asm__ volatile("cli" ::: "memory");
    if (r) return -1;
    xip_invalidate(s, 0x1000u);
    return 0;
}

static int write_marker(void)
{
    if (erase_sector(FORMAT_MARKER_PHYS)) return -1;
    uint8_t buffer[16] __attribute__((aligned(4)));
    for (unsigned i = 0; i < 16; ++i) buffer[i] = (uint8_t)format_tag[i];
    int r = shrub_flash_write_raw(FORMAT_MARKER_PHYS, buffer, sizeof buffer);
    __asm__ volatile("cli" ::: "memory");
    xip_invalidate(FORMAT_MARKER_PHYS, 32u);
    return r ? -1 : 0;
}

/* 0: storage kept, 1: formatted, 2: migrated from a V1.33 build, -1: Flash error. */
int elite_first_boot_format(void)
{
    if (tag_at(FORMAT_MARKER_PHYS, format_tag) && !foreign_journal(3)) return 0;
    /* New marker first, old one second: if power fails in between, the old
     * marker makes the journal look foreign and the next start lands here again. */
    if (tag_at(OLD_MARKER_PHYS, old_format_tag) && !foreign_journal(2)
        && phys_blank(OLD_MARKER_PHYS + 0x1000u, STORAGE_END - OLD_MARKER_PHYS - 0x1000u)) {
        if (write_marker()) return -1;
        return erase_sector(OLD_MARKER_PHYS) ? -1 : 2;
    }
    for (uint32_t s = 0xA8000u; s < STORAGE_END; s += 0x1000u) {
        if (s == 0xC1000u) continue;                    /* USRTRIM: never */
        if (erase_sector(s)) return -1;
    }
    return write_marker() ? -1 : 1;
}
