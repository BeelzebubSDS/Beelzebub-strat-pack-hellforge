/* (1.13.1) Test build: why a support weapon thrown out of a broken hellpod sometimes cannot be picked up (only the
 * pack's and SoA's weapons; solo too; the model is there, no pickup prompt). Each support weapon, backpack and rack the
 * pack registers is compared with its vanilla base, component by component, once the entity data is in:
 *   - a component only one of them has;
 *   - the bytes that differ between our record and the base's (our own patches show up here too);
 *   - any place in our records that still names the base entity (a copy pointing back at the vanilla item).
 * Logged as "pickup diag: ..."; nothing is changed. */
#include <stdarg.h>
#include <string.h>
#include "beelzebub.h"

const char* const* LtAllComponents(void);   /* laser_tank.c */

#define DIAG_MAX 12
#define DIAG_BYTES 0x400u
#define DIAG_LINES 600
typedef struct { HfRef ours; uint64_t base; const char* label; } DiagPair;
static DiagPair g_pairs[DIAG_MAX];
static int g_npairs, g_lines;

static void Line(HfMod* mod, const char* fmt, ...)
{
    if (g_lines++ >= DIAG_LINES) return;
    char text[512];
    va_list a;
    va_start(a, fmt);
    vsnprintf(text, sizeof text, fmt, a);
    va_end(a);
    HF_API(mod)->log(mod, "pickup diag: %s", text);
}

static void Compare(HfMod* mod, const DiagPair* p)
{
    const HfApi* hf = HF_API(mod);
    const char* const* names = LtAllComponents();
    int own = 0, shared = 0, onlyOurs = 0, onlyBase = 0;
    Line(mod, "%s: ours %016llx, base %016llx", p->label, (unsigned long long)p->ours, (unsigned long long)p->base);
    for (int i = 0; names[i]; i++) {
        uint32_t so = 0, sb = 0;
        uintptr_t ro = hf->component_record(names[i], p->ours, &so);
        uintptr_t rb = hf->component_record(names[i], p->base, &sb);
        if (!ro && !rb) continue;
        if (!ro || !rb) {
            Line(mod, "%s: %s only on %s", p->label, names[i], ro ? "ours" : "the base");
            if (ro) onlyOurs++; else onlyBase++;
            continue;
        }
        if (ro == rb) { shared++; continue; }
        own++;
        uint32_t n = so < sb ? so : sb;
        if (so != sb) Line(mod, "%s: %s sizes differ: ours %u, base %u", p->label, names[i], so, sb);
        if (n > DIAG_BYTES) n = DIAG_BYTES;
        static uint8_t a[DIAG_BYTES], b[DIAG_BYTES];
        if (hf->read(ro, a, n) || hf->read(rb, b, n)) { Line(mod, "%s: %s not readable", p->label, names[i]); continue; }
        int diffs = 0;
        for (uint32_t o = 0; o < n; o += 4) {
            uint32_t x, y;
            memcpy(&x, a + o, 4), memcpy(&y, b + o, 4);
            if (x == y) continue;
            if (diffs++ < 16) Line(mod, "%s: %s +0x%03X ours %08x base %08x", p->label, names[i], o, x, y);
        }
        if (diffs > 16) Line(mod, "%s: %s ... %d words differ in all", p->label, names[i], diffs);
        for (uint32_t o = 0; o + 8 <= n; o += 4) {
            uint64_t v;
            memcpy(&v, a + o, 8);
            if (v == p->base) Line(mod, "%s: %s +0x%03X still names the base %016llx", p->label, names[i], o, (unsigned long long)p->base);
        }
    }
    Line(mod, "%s: %d records its own, %d shared with the base, %d only ours, %d only the base's", p->label, own, shared, onlyOurs, onlyBase);
}

static void Ready(HfMod* mod, HfEvent event, void* user)
{
    (void)event, (void)user;
    static int once;
    if (once++) return;
    for (int i = 0; i < g_npairs; i++) Compare(mod, &g_pairs[i]);
}

void PickupDiagNote(const HfApi* hf, HfMod* mod, HfRef ours, uint64_t base, const char* label)
{
    if (!ours || g_npairs >= DIAG_MAX) return;
    if (!g_npairs) hf->on(mod, HF_EVENT_ENTITIES_READY, Ready, NULL);
    g_pairs[g_npairs++] = (DiagPair){ours, base, label};
}
