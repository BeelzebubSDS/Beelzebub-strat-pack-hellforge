/* private_rows.c (1.9.0): the pack's own damage rows and its own explosions (private_rows.h). 1.11.2: on a HellForge with
 * add_explosion (SDK 17) each blast is HellForge's own explosion type, registered at start-up; the Explosives Library is
 * then not needed. On an older HellForge the library still registers them, as since 1.9.0. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include <stdio.h>
#include "beelzebub.h"
#include "private_rows.h"
#include "third/explosives_library.h"

#define PR_DAMAGES 40
#define PR_BLASTS 24
#define PR_LINKS 32
#define PR_LIBRARY_WAIT 120.0f   /* s after the lists load: no library by then, and the 1.8.x behaviour stays */

static const HfApi* g_hf;
static HfMod* g_mod;

typedef struct { const PrDamageDef* def; uint32_t id; int copied; } Damage;
static Damage g_damages[PR_DAMAGES];
static int g_damageCount;

typedef struct
{
    char name[128];
    uint32_t explosion, damage, id;
    int radii, tries;
    int native;              /* 1.11.2: HellForge's add_explosion made it (SDK 17) */
    float r[3];
} Blast;
static Blast g_blasts[PR_BLASTS];
static int g_blastCount;

typedef struct { int blast; uint32_t type; int expiry; uint32_t expect; HfRef entity; int written; } Link;
static Link g_links[PR_LINKS];
static int g_linkCount;

static int g_ready;            /* the game's lists are in (HF_EVENT_PROJECTILES_READY) */
static int g_library;          /* 1 found, 0 looking, -1 not there */
static float g_waited, g_retry;
static const ElApi* g_el;
static int g_native;           /* 1.11.2: blasts HellForge's add_explosion made */

#if HF_MOD_SDK_VERSION >= 17
#define PR_NATIVE 1   /* built with an SDK that has add_explosion; still checked at run time (hf->size) */
static int HasAddExplosion(void)
{
    return g_hf && g_hf->size >= offsetof(HfApi, explosion_row) + sizeof g_hf->explosion_row && g_hf->add_explosion && g_hf->explosion_row;
}
#else
#define PR_NATIVE 0   /* an SDK before 17 (HellForge 0.4): the Explosives Library only */
#endif

/* ---- reading vanilla rows (get_live: the rows every editor reads) ------------------------------------------------- */
static int HasGetLive(void)
{
    return g_hf->size >= offsetof(HfApi, get_live) + sizeof g_hf->get_live && g_hf->get_live != NULL;
}

static int ReadU32(const char* table, uint64_t row, uint16_t offset, uint32_t type, double* out)
{
    if (!HasGetLive()) return 0;
    HfField f = {table, 25480438u, offset, 4, type, __LINE__};
    HfLiveValue v;
    if (!g_hf->get_live(g_mod, row, &f, &v)) return 0;
    *out = v.now.number;
    return 1;
}

/* the damage row a vanilla explosion deals, or a vanilla projectile's direct hit (0: not readable) */
static uint32_t ExplosionDamage(uint32_t explosion)
{
    double v;
    return ReadU32("ExplosionSettings", explosion, 0x04, HF_TYPE_U32, &v) ? (uint32_t)v : 0;
}
static uint32_t ProjectileDamage(uint32_t type)
{
    double v;
    return ReadU32("ProjectileSettings", type, 0x3C, HF_TYPE_U32, &v) ? (uint32_t)v : 0;
}

/* A vanilla damage row's values into one of the pack's own: damage, AP, forces, the unnamed word at +0x28 and the four
 * status slots. 1 when every named value was read (the unnamed one is kept from the base when it cannot be). */
static int CopyDamage(uint32_t from, HfDamageInfo* to)
{
    static const struct { uint16_t offset; uint32_t type; } kWords[] = {
        {0x04, HF_TYPE_I32}, {0x08, HF_TYPE_I32}, {0x0C, HF_TYPE_U32}, {0x10, HF_TYPE_U32}, {0x14, HF_TYPE_U32},
        {0x18, HF_TYPE_U32}, {0x1C, HF_TYPE_U32}, {0x20, HF_TYPE_U32}, {0x24, HF_TYPE_U32}, {0x2C, HF_TYPE_U32},
        {0x30, HF_TYPE_F32}, {0x34, HF_TYPE_U32}, {0x38, HF_TYPE_F32}, {0x3C, HF_TYPE_U32}, {0x40, HF_TYPE_F32},
        {0x44, HF_TYPE_U32}, {0x48, HF_TYPE_F32},
    };
    uint8_t row[sizeof(HfDamageInfo)];
    memcpy(row, to, sizeof row);
    for (size_t i = 0; i < sizeof kWords / sizeof kWords[0]; i++)
    {
        double v;
        if (!ReadU32("DamageInfo", from, kWords[i].offset, kWords[i].type, &v)) return 0;
        uint32_t bits;
        if (kWords[i].type == HF_TYPE_F32) { float f = (float)v; memcpy(&bits, &f, 4); }
        else if (kWords[i].type == HF_TYPE_I32) { int32_t s = (int32_t)v; memcpy(&bits, &s, 4); }
        else bits = (uint32_t)v;
        memcpy(row + kWords[i].offset, &bits, 4);
    }
    double unnamed;
    if (ReadU32("DamageInfo", from, 0x28, HF_TYPE_U32, &unnamed)) { uint32_t bits = (uint32_t)unnamed; memcpy(row + 0x28, &bits, 4); }
    memcpy((uint8_t*)to + 4, row + 4, sizeof row - 4);   /* never its id */
    return 1;
}

/* ---- damage ------------------------------------------------------------------------------------------------------ */
uint32_t PrDamage(const HfApi* hf, HfMod* mod, const PrDamageDef* def)
{
    g_hf = hf, g_mod = mod;
    if (g_damageCount == PR_DAMAGES) { hf->log(mod, "private rows: no room for damage %s", def->name); return 0; }
    HfDamage d = {sizeof d};
    d.base = def->base;
    d.name = def->name;
    uint32_t id = hf->add_damage(mod, &d);
    if (!id) { hf->log(mod, "private rows: damage %s was refused (%s)", def->name, hf->last_log(mod)); return 0; }
    g_damages[g_damageCount++] = (Damage){def, id, 0};
    return id;
}

static void Damages(void)
{
    for (int i = 0; i < g_damageCount; i++)
    {
        Damage* d = &g_damages[i];
        HfDamageInfo* row = (HfDamageInfo*)g_hf->damage_row(d->id);
        if (row == NULL || row->id != d->id) { g_hf->log(g_mod, "private rows: damage %s (%u) is not readable", d->def->name, d->id); continue; }
        uint32_t donor = d->def->donor_damage;
        if (!donor && d->def->donor_explosion) donor = ExplosionDamage(d->def->donor_explosion);
        if (!donor && d->def->donor_projectile) donor = ProjectileDamage(d->def->donor_projectile);
        const char* from = "its base's";
        char what[48];
        if (donor && donor != d->def->base)
        {
            if (CopyDamage(donor, row)) { snprintf(what, sizeof what, "row %u's", donor); from = what; }
            else from = "its base's (the donor's could not be read)";
        }
        if (d->def->tune) d->def->tune(row);
        d->copied = 1;
        g_hf->log(g_mod, "private rows: damage %u %s (page row %u, %s values%s): %d / %d, AP %u/%u/%u/%u, demolition %u, stagger %u, "
            "push %u, status %u", d->id, d->def->name, d->def->base, from, d->def->tune ? " + the pack's" : "", row->standard_damage,
            row->durable_damage, row->armor_penetration[0], row->armor_penetration[1], row->armor_penetration[2],
            row->armor_penetration[3], row->demolition, row->stagger, row->push_force, row->status_1_type);
    }
}

/* ---- blasts and links -------------------------------------------------------------------------------------------- */
int PrBlast(const char* name, uint32_t explosion, uint32_t damage, const float* radii)
{
    if (!damage || g_blastCount == PR_BLASTS) return 0;
    Blast* b = &g_blasts[g_blastCount];
    memset(b, 0, sizeof *b);
    snprintf(b->name, sizeof b->name, "%s", name);
    b->explosion = explosion;
    b->damage = damage;
    if (radii) { b->radii = 1; memcpy(b->r, radii, sizeof b->r); }
    /* 1.11.2: HellForge's own explosion copy (SDK 17), registered now, in hellforge_mod_init as add_explosion asks. Its
     * radii as the library took them: outer at least inner; a shockwave below the outer radius is raised in Ready (a
     * shockwave of 0 keeps the base's, which is known only once the lists load). */
#if PR_NATIVE
    if (HasAddExplosion())
    {
        HfExplosion x = {sizeof x};
        x.base = explosion;
        x.name = b->name;
        x.damage = damage;
        if (radii)
        {
            x.inner_radius = radii[0];
            x.outer_radius = radii[1] < radii[0] ? radii[0] : radii[1];
            x.shockwave_radius = radii[2] > 0.0f && radii[2] < x.outer_radius ? x.outer_radius : radii[2];
        }
        b->id = g_hf->add_explosion(g_mod, &x);
        if (b->id)
        {
            b->native = 1;
            g_native++;
            g_hf->log(g_mod, "private rows: explosion %u %s: HellForge's copy of %u dealing damage %u%s", b->id, b->name, explosion,
                damage, radii ? " (its own radii)" : "");
        }
        else g_hf->log(g_mod, "private rows: HellForge refused explosion %s (%s): the Explosives Library is tried for it", b->name,
            g_hf->last_log(g_mod));
    }
#endif
    return ++g_blastCount;
}

uint32_t PrBlastId(int blast) { return blast > 0 && blast <= g_blastCount ? g_blasts[blast - 1].id : 0; }
int PrLibrary(void) { return g_library; }

void PrLinkProjectile(int blast, uint32_t type, int expiry, uint32_t expect)
{
    if (blast && type && g_linkCount < PR_LINKS) g_links[g_linkCount++] = (Link){blast, type, expiry, expect, 0, 0};
}

void PrLinkExplosive(int blast, HfRef entity)
{
    if (blast && entity && g_linkCount < PR_LINKS) g_links[g_linkCount++] = (Link){blast, 0, 0, 0, entity, 0};
}

static int Damaged(uint32_t id)
{
    for (int i = 0; i < g_damageCount; i++) if (g_damages[i].id == id) return g_damages[i].copied;
    return 0;
}

static void Register(Blast* b)
{
    if (b->id || !Damaged(b->damage)) return;
    ElExplosion e = {sizeof e};
    e.base = b->explosion;
    e.damage = b->damage;
    e.name = b->name;
    e.package = 0;   /* HellForge or the stratagem holds it (the explosion's reference, or HoldPackage) */
    if (b->radii)
    {
        float r[3] = {b->r[0], b->r[1], b->r[2]};
        double v;
        if (r[2] <= 0.0f && ReadU32("ExplosionSettings", b->explosion, 0x18, HF_TYPE_F32, &v)) r[2] = (float)v;
        if (r[1] < r[0]) r[1] = r[0];
        if (r[2] < r[1]) r[2] = r[1];
        e.flags = EL_RADII;
        e.inner_radius = r[0], e.outer_radius = r[1], e.shockwave_radius = r[2];
    }
    b->id = g_el->register_explosion(&e);
    b->tries++;
    if (b->id)
        g_hf->log(g_mod, "private rows: explosion %u %s: a copy of %u dealing damage %u%s", b->id, b->name, b->explosion,
            b->damage, b->radii ? " (its own radii)" : "");
    else if (b->tries == 30)
        g_hf->log(g_mod, "private rows: explosion %s is still refused after 30 tries (library: %s): its stratagem keeps the "
            "vanilla explosion %u", b->name, g_el->status ? g_el->status() : "?", b->explosion);
}

static void Links(void)
{
    for (int i = 0; i < g_linkCount; i++)
    {
        Link* l = &g_links[i];
        uint32_t id = PrBlastId(l->blast);
        if (!id) continue;
        if (l->entity)
        {
            HfExplosive* x = hf_record(g_mod, l->entity, HfExplosive);
            if (x == NULL) continue;
            if (x->explosion != id)
            {
                uint32_t was = x->explosion;
                x->explosion = id;
                if (!l->written++) g_hf->log(g_mod, "private rows: entity %016llx explodes as %u (was %u)", (unsigned long long)l->entity, id, was);
            }
            continue;
        }
        HfProjectileSettings* row = (HfProjectileSettings*)g_hf->projectile_row(l->type);
        if (row == NULL || row->type != l->type) continue;
        uint32_t* field = l->expiry ? &row->expiry_explosion : &row->impact_explosion;
        if (*field == id || (l->expect && *field != l->expect)) continue;   /* done, or HellForge has not written it yet */
        uint32_t was = *field;
        *field = id;
        if (l->written++ < 3)
            g_hf->log(g_mod, "private rows: projectile %u %s explosion %u (was %u)", l->type, l->expiry ? "expiry" : "impact", id, was);
    }
}

/* 1.11.2: a native blast's shockwave below its outer radius is raised to it, as the library did */
static void NativeRadii(void)
{
#if PR_NATIVE
    for (int i = 0; i < g_blastCount; i++)
    {
        Blast* b = &g_blasts[i];
        if (!b->native || !b->radii) continue;
        HfExplosionSettings* row = (HfExplosionSettings*)g_hf->explosion_row(b->id);
        if (row == NULL || *(const uint32_t*)row != b->id) { g_hf->log(g_mod, "private rows: explosion %u %s is not readable", b->id, b->name); continue; }
        if (row->shockwave_radius < row->outer_radius) row->shockwave_radius = row->outer_radius;
    }
#endif
}

static void Ready(HfMod* mod, HfEvent event, void* user)
{
    (void)event, (void)user;
    g_mod = mod;
    Damages();
    if (g_native) NativeRadii();
    g_ready = 1;
}

static void Tick(HfMod* mod, float dt, void* user)
{
    (void)user;
    if (!g_ready || g_library < 0) return;
    g_retry -= dt;
    if (g_retry > 0.0f) return;
    g_retry = 1.0f;
    if (g_native == g_blastCount) { g_library = 1; Links(); return; }   /* 1.11.2: every blast HellForge's own */
    if (!g_el)
    {
        g_waited += 1.0f;
        g_el = ElFind();
        if (!g_el)
        {
            if (g_waited >= PR_LIBRARY_WAIT)
            {
                g_library = -1;
                g_hf->log(mod, "private rows: no Explosives Library (hade.explosives-library 0.3.0+): the blasts are the vanilla "
                    "explosions, as in 1.8.x (their damage still the pack's own rows where a projectile deals it)");
            }
            return;
        }
        g_library = 1;
        g_hf->log(mod, "private rows: Explosives Library found (%s): registering %d explosion(s)", g_el->status ? g_el->status() : "?",
            g_blastCount);
    }
    for (int i = 0; i < g_blastCount; i++) if (!g_blasts[i].native) Register(&g_blasts[i]);
    Links();
}

void PrStart(const HfApi* hf, HfMod* mod)
{
    g_hf = hf, g_mod = mod;
    hf->on(mod, HF_EVENT_PROJECTILES_READY, Ready, NULL);
    if (g_blastCount && !PackFrame(hf, mod, Tick, NULL))
    {
        g_library = -1;
        hf->log(mod, "private rows: no game-thread update: the blasts are the vanilla explosions");
    }
    hf->log(mod, "private rows: %d damage row(s) of the pack's own, %d explosion(s) (%d HellForge's own, %d through the Explosives "
        "Library), %d link(s)", g_damageCount, g_blastCount, g_native, g_blastCount - g_native, g_linkCount);
}
