/* Orbital Arc Barrage (HellForge SDK 8): the Orbital 120mm HE Barrage, every shell bursting into the A/M-23 EMS Mortar
 * Sentry's static field (made to kill, not stun, while it fires), with three GL-52 De-Escalator arc blasts and a G-31
 * Arc grenade blast layered on every field. A sidegrade to the 120mm: better against groups, much worse at destruction.
 *
 * A port of the HD2Runtime mod (OrbitalArcBarrage 0.3.6), working the same way:
 *
 *   shells    copies of the 120mm's shells (194, 137, 137) bursting as the EMS Mortar's field (explosion 180). HellForge
 *             loads the field's package itself.
 *   barrage   a copy of the 120mm barrage's bombardment (0x2D3BD00B1ED411B1) with every record its own: its 5 salvos of
 *             3 shells and 27 m scatter, firing the field shells.
 *   arcs      at each field of a barrage of this stratagem, every machine requests the De-Escalator's blast (explosion
 *             41) at its centre and on a 6 m ring around it (ARC_PER_FIELD in all) and the G-31's (157), through the
 *             game's own explosion request (RequestExplosion, HD2Runtime's research), credited to the field's own source,
 *             owner and creditor, as the game requests an explosive's blast: an arc starts at its source. Their vanilla
 *             explosions: the grenades are never changed. The field requests are read from the game's explosion queue
 *             before each game update (a shell's impact is queued after that frame's kick, so it waits there). Every
 *             pinned instruction is checked first; on another game build there are no arcs and the log says why.
 *   field     (1.9.0) with the Explosives Library: an explosion of the pack's own, a copy of the EMS field (180) dealing a
 *             damage row of its own (600 / 450, AP 5, demolition 5, stagger 40, push 10, no stun) with radii 4 / 14 / 16 m.
 *             Its damage stands for the 120mm's blast on the editor page (row 445), the shells' direct hit for its hit
 *             (262), and the layered De-Escalator and G-31 blasts are copies of their own too, so every number is in the
 *             editor and the Orbital EMS Strike, the EMS Mortar, the GL-52 and the G-31 are never touched.
 *             Without the library (1.8.x): the EMS field's shared damage row (451) and radii are changed only while a
 *             barrage fires (from its call or spawn until ARC_WINDOW s after), then put back.
 *             Either way the field's 7 s volume (template 15) loses its stun while a barrage fires, written only over its
 *             exact vanilla bytes, then put back.
 *   stratagem a copy of the 120mm's (its beacon, ship and call-in) delivering the barrage: code RRDLRL, cooldown 180 s.
 *
 * Tuning: the ARC_* values below. */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "beelzebub.h"
#include "explosion_request.h"
#include "private_rows.h"

#define ARC_PER_FIELD 3          /* De-Escalator blasts a field: its centre, the rest on a ring (1-8) */
#define ARC_RING 6.0f             /* m */
#define ARC_G31 1                 /* 1: a G-31 blast on every field */
#define ARC_BURST 14.0f           /* layered blasts at once, then ARC_RATE a second (per machine) */
#define ARC_RATE 4.0f
#define ARC_WINDOW 25.0f          /* s the field stays changed after the last barrage spawned */
#define ARC_QUIET_VOLUME 1        /* 1: the field's 7 s volume does not stun while a barrage fires */
#define ARC_COOLDOWN 180.0f

#define BARRAGE_120MM 0x2D3BD00B1ED411B1ull
#define SHELL_120MM_A 194u
#define SHELL_120MM_B 137u
#define EMS_FIELD 180u            /* the A/M-23 EMS Mortar Sentry's static field */
#define EMS_FIELD_DAMAGE 451u
#define DE_ESCALATOR_BLAST 41u    /* the GL-52 De-Escalator's arc blast */
#define PACKAGE_GL52 0x4FEE9CC13C0B4CECull   /* grenade_launcher_tactical: the arc's effects and sounds */
#define PACKAGE_G31 0xDDCEA5FDD4071767ull    /* arc_grenade */
#define G31_BLAST 157u            /* the G-31 Arc grenade's */
#define NAME "giblett/orbital_arc_barrage/"

/* volume template 15 (the field's 7 s StaticField, Stun 38 at +4), build F5FEE03DCFDB */
#define GAME_IMAGE 74727424u
#define TEMPLATES 0x37C5E90u
#define TEMPLATE_FIELD 15u
static const uint8_t kTemplate15[40] = {0x0f, 0, 0, 0, 0x26, 0, 0, 0, 0, 0, 0xa0, 0x40, 0, 0, 0, 0, 0, 0, 0x80, 0x3f, 0, 0, 0, 0,
    0, 0, 0x80, 0x3f, 0, 0, 0, 0, 0, 0, 0x80, 0x3f, 0, 0, 0, 0};

static const char kDescription[] = "A barrage of arc charges fired from orbit. Each shell bursts into a high-voltage "
    "discharge that chains between targets, tearing through anything caught in the zone.";

static HfSet barrageSet[8];
static HfEntityDef barrage = {
    .size = sizeof(HfEntityDef),
    .name = NAME "bombardment",
    .base = BARRAGE_120MM,
    .own_all = 1,
    .set = barrageSet,
};
static HfRef barrageRef;
static uint32_t stratagemType;
static int fieldBlast, arcBlast, g31Blast;   /* (1.9.0) the pack's own explosions (0 without the library) */

/* (1.9.0) the field's, the layered blasts' and the shells' damage: the pack's own rows, the field's values as 1.8.x set them */
static void TuneField(HfDamageInfo* d)
{
    d->standard_damage = 600;
    d->durable_damage = 450;
    for (int i = 0; i < 3; i++) d->armor_penetration[i] = 5;
    d->demolition = 5;
    d->stagger = 40;
    d->push_force = 10;
    d->status_1_type = 0, d->status_1_strength = 0.0f;   /* no stun: the field kills */
}
static const PrDamageDef kFieldDamage = {NAME "field_damage", 445u, .donor_explosion = EMS_FIELD, .tune = TuneField};
static const PrDamageDef kShellDamage = {NAME "shell_damage", 262u, .donor_projectile = SHELL_120MM_A};
static const PrDamageDef kArcDamage = {NAME "arc_blast_damage", 364u, .donor_explosion = DE_ESCALATOR_BLAST};
static const PrDamageDef kG31Damage = {NAME "g31_blast_damage", 364u, .donor_explosion = G31_BLAST};
static float now, until;
static int active, volumeHeld;
static uintptr_t volumeAt;

static uint32_t Shell(const HfApi* hf, HfMod* mod, uint32_t base, const char* name, uint32_t explosion, uint32_t damage)
{
    HfProjectile p = {sizeof p};
    p.base = base;
    p.name = name;
    p.damage = damage;   /* (1.9.0) the pack's own direct hit (0: the 120mm's) */
    uint32_t type = hf->add_projectile(mod, &p);
    if (type && hf_set(mod, type, ProjectileSettings, impact_explosion, HF_U32(explosion)) != 0) return 0;
    return type;
}

static void Volume(HfMod* mod, int quiet)
{
    const HfApi* hf = HF_API(mod);
    if (!ARC_QUIET_VOLUME) return;
    if (!quiet)
    {
        if (volumeHeld && hf->write(volumeAt, kTemplate15, sizeof kTemplate15) == 0) volumeHeld = 0;
        return;
    }
    size_t size = 0;
    uintptr_t game = hf->module_base("game.dll", &size);
    uint64_t row = 0;
    uint8_t now40[40];
    if (!game || size != GAME_IMAGE || hf->read(game + TEMPLATES + TEMPLATE_FIELD * 8, &row, 8) != 0 || row < 0x10000
        || hf->read(row, now40, sizeof now40) != 0 || memcmp(now40, kTemplate15, sizeof now40) != 0)
    {
        hf->log(mod, "field: volume template 15 is not the vanilla one (another build or mod): it stuns as usual");
        return;
    }
    uint32_t none = 0;
    if (hf->write(row + 4, &none, 4) == 0) { volumeAt = (uintptr_t)row; volumeHeld = 1; }
}

static void Field(HfMod* mod, int on)
{
    const HfApi* hf = HF_API(mod);
    int refused = 0;
    static int shared;   /* the shared rows were changed (no explosion of the pack's own when the barrage started) */
    if (on && PrBlastId(fieldBlast))
    {
        Volume(mod, 1);
        hf->log(mod, "field: the barrage's own field explosion %u%s", PrBlastId(fieldBlast), volumeHeld ? ", volume quiet" : "");
        return;
    }
    if (!on && !shared)
    {
        Volume(mod, 0);
        return;
    }
    shared = on;
    if (on)
    {
        refused += !hf_live(mod, EMS_FIELD_DAMAGE, DamageInfo, standard_damage, HF_I32(600), HF_LIVE_SHARED);
        refused += !hf_live(mod, EMS_FIELD_DAMAGE, DamageInfo, durable_damage, HF_I32(450), HF_LIVE_SHARED);
        for (int i = 0; i < 3; i++)
            refused += !hf_live_field_(mod, EMS_FIELD_DAMAGE, HF_LITERAL(HfField) HF_FIELD_AT(DamageInfo, armor_penetration, i), HF_LITERAL(HfValue) HF_U32(5), HF_LIVE_SHARED);
        refused += !hf_live(mod, EMS_FIELD_DAMAGE, DamageInfo, demolition, HF_U32(5), HF_LIVE_SHARED);
        refused += !hf_live(mod, EMS_FIELD_DAMAGE, DamageInfo, stagger, HF_U32(40), HF_LIVE_SHARED);
        refused += !hf_live(mod, EMS_FIELD_DAMAGE, DamageInfo, push_force, HF_U32(10), HF_LIVE_SHARED);
        refused += !hf_live(mod, EMS_FIELD_DAMAGE, DamageInfo, status_1_type, HF_U32(0), HF_LIVE_SHARED);
        refused += !hf_live(mod, EMS_FIELD_DAMAGE, DamageInfo, status_1_strength, HF_F32(0.0f), HF_LIVE_SHARED);
        refused += !hf_live(mod, EMS_FIELD, ExplosionSettings, inner_radius, HF_F32(4.0f), HF_LIVE_SHARED);
        refused += !hf_live(mod, EMS_FIELD, ExplosionSettings, outer_radius, HF_F32(14.0f), HF_LIVE_SHARED);
        refused += !hf_live(mod, EMS_FIELD, ExplosionSettings, shockwave_radius, HF_F32(16.0f), HF_LIVE_SHARED);
        Volume(mod, 1);
        hf->log(mod, "field: the EMS field kills while the barrage fires (600 / 450, AP 5, no stun, 4 / 14 / 16 m; %d refused%s)",
            refused, volumeHeld ? ", volume quiet" : "");
        return;
    }
    static const HfField fields[] = {HF_FIELD(DamageInfo, standard_damage), HF_FIELD(DamageInfo, durable_damage),
        HF_FIELD_AT(DamageInfo, armor_penetration, 0), HF_FIELD_AT(DamageInfo, armor_penetration, 1),
        HF_FIELD_AT(DamageInfo, armor_penetration, 2), HF_FIELD(DamageInfo, demolition), HF_FIELD(DamageInfo, stagger),
        HF_FIELD(DamageInfo, push_force), HF_FIELD(DamageInfo, status_1_type), HF_FIELD(DamageInfo, status_1_strength)};
    static const HfField radii[] = {HF_FIELD(ExplosionSettings, inner_radius), HF_FIELD(ExplosionSettings, outer_radius),
        HF_FIELD(ExplosionSettings, shockwave_radius)};
    for (size_t i = 0; i < sizeof fields / sizeof fields[0]; i++) hf->set_live(mod, EMS_FIELD_DAMAGE, &fields[i], NULL, HF_LIVE_SHARED);
    for (size_t i = 0; i < sizeof radii / sizeof radii[0]; i++) hf->set_live(mod, EMS_FIELD, &radii[i], NULL, HF_LIVE_SHARED);
    Volume(mod, 0);
    hf->log(mod, "field: the EMS field is vanilla again");
}

/* ---- the layered arcs ------------------------------------------------------------------------------------------- */
/* The game's explosion request and queue: explosion_request.c (shared with the Pylon Launcher since 1.6.0). */
static int arcsState;             /* 0 not checked, 1 ready, -1 off */
static float tokens = ARC_BURST;
static struct { float x, y, z, until; } beacons[8];   /* this machine's own calls: their beacons */
static float anyUntil;            /* a barrage seen without a call of this machine's (a teammate's): every field counts */
static int fields, spawned, skipped;
static struct { float x, y, z; uint32_t source; } seen[64];
static int seenAt;

static void Layer(HfMod* mod, uint32_t type, const float* at, uint32_t source, uint32_t owner, uint64_t peer)
{
    if (tokens < 1.0f || !XqRequest(mod, type, at, source, owner, peer)) { skipped++; return; }
    tokens -= 1.0f;
    spawned++;
}

/* Every field request queued since the last update: the layered blasts, at most once per request. */
static void Arcs(HfMod* mod, float dt)
{
    const HfApi* hf = HF_API(mod);
    tokens += dt * ARC_RATE;
    if (tokens > ARC_BURST) tokens = ARC_BURST;
    if (arcsState == 0)
    {
        arcsState = XqOpen(mod) ? 1 : -1;
        if (arcsState < 0) hf->log(mod, "arcs: %s: no layered arcs (the fields still kill)", XqWhy());
    }
    if (arcsState < 0) return;
    uint32_t count = 0;
    uintptr_t queue = XqQueue(mod, &count);
    if (!queue || count == 0) return;
    uint32_t n = count;
    for (uint32_t i = 0; i < n; i++)
    {
        XqEntry e;
        if (!XqRead(mod, queue, i, &e)) return;
        uint32_t type = e.type, source = e.source, owner = e.owner;
        const float* at = e.position;
        uint64_t peer = e.peer;
        if (!PrBlastIs(fieldBlast, type, EMS_FIELD) || !source || !owner) continue;
        /* a field of this stratagem's barrage: within 80 m of one of this machine's own beacons, or any while a
         * teammate's barrage is in its window (its beacon is not seen here), as 0.3.6 did */
        int mine = now < anyUntil, done = 0;
        for (int k = 0; k < 8 && !mine; k++)
        {
            float dx = beacons[k].x - at[0], dy = beacons[k].y - at[1], dz = beacons[k].z - at[2];
            if (now < beacons[k].until && dx * dx + dy * dy + dz * dz <= 80.0f * 80.0f) mine = 1;
        }
        for (int k = 0; k < 64; k++)
            if (seen[k].source == source && seen[k].x == at[0] && seen[k].y == at[1] && seen[k].z == at[2]) done = 1;
        if (done) continue;
        seen[seenAt].x = at[0]; seen[seenAt].y = at[1]; seen[seenAt].z = at[2]; seen[seenAt].source = source;
        seenAt = (seenAt + 1) % 64;
        if (fields < 3 || !mine)
            if (fields < 6) hf->log(mod, "arcs: a field at %.1f %.1f %.1f from entity %u (owner %u)%s", at[0], at[1], at[2], source, owner,
                mine ? "" : ": not near this barrage's beacon, skipped");
        if (!mine) continue;
        fields++;
        Layer(mod, PrBlastOr(arcBlast, DE_ESCALATOR_BLAST), at, source, owner, peer);
        for (int k = 1; k < ARC_PER_FIELD; k++)
        {
            float a = fields * 0.9f + (k - 1) * 6.2831853f / (ARC_PER_FIELD - 1), p[3] = {at[0], at[1], at[2]};
            /* the ring in the ground plane: the game's world is z-up (HD2Runtime's x, y ring) */
            p[0] += ARC_RING * cosf(a);
            p[1] += ARC_RING * sinf(a);
            Layer(mod, PrBlastOr(arcBlast, DE_ESCALATOR_BLAST), p, source, owner, peer);
        }
        if (ARC_G31) Layer(mod, PrBlastOr(g31Blast, G31_BLAST), at, source, owner, peer);
    }
}

static void Start(HfMod* mod)
{
    until = now + ARC_WINDOW;
    if (!active) { active = 1; Field(mod, 1); }
}

static void Tick(HfMod* mod, float dt, void* user)
{
    now += dt;
    if (active) Arcs(mod, dt);
    if (active && now >= until) { active = 0; Field(mod, 0); }
}

static float lastCall = -100.0f;

static void Spawned(HfMod* mod, const HfEventInfo* event, void* user)
{
    if (((const HfSpawnEvent*)event)->resource != barrageRef) return;
    if (now - lastCall > 15.0f) anyUntil = now + ARC_WINDOW;   /* not a call of this machine's: a teammate's */
    Start(mod);
}

static void Called(HfMod* mod, const HfEventInfo* event, void* user)
{
    const HfStratagemEvent* call = (const HfStratagemEvent*)event;
    if (call->type != stratagemType) return;
    lastCall = now;
    int k = 0;
    for (int i = 1; i < 8; i++) if (beacons[i].until < beacons[k].until) k = i;
    beacons[k].x = call->position[0]; beacons[k].y = call->position[1]; beacons[k].z = call->position[2];
    beacons[k].until = now + 15.0f + ARC_WINDOW;
    Start(mod);
}

static void MissionEnd(HfMod* mod, const HfEventInfo* event, void* user)
{
    if (active) { active = 0; Field(mod, 0); }
    if (fields) HF_API(mod)->log(mod, "arcs: this mission: %d fields, %d layered blasts, %d skipped", fields, spawned, skipped);
    fields = spawned = skipped = 0;
    anyUntil = 0;
    for (int k = 0; k < 8; k++) beacons[k].until = 0;
}

int AddOrbitalArcBarrage(const HfApi* hf, HfMod* mod)
{
    /* (1.9.0) the rows of its own: the field, the shells' hit and the layered blasts (private_rows.h) */
    uint32_t shellDamage = PrDamage(hf, mod, &kShellDamage);
    uint32_t fieldA = Shell(hf, mod, SHELL_120MM_A, NAME "field_shell", EMS_FIELD, shellDamage);
    uint32_t fieldB = Shell(hf, mod, SHELL_120MM_B, NAME "field_shell_b", EMS_FIELD, shellDamage);
    if (!fieldA || !fieldB) return 1;
    static const float kFieldRadii[3] = {4.0f, 14.0f, 16.0f};
    fieldBlast = PrBlast(NAME "field", EMS_FIELD, PrDamage(hf, mod, &kFieldDamage), kFieldRadii);
    PrLinkProjectile(fieldBlast, fieldA, 0, EMS_FIELD);
    PrLinkProjectile(fieldBlast, fieldB, 0, EMS_FIELD);
    arcBlast = PrBlast(NAME "arc_blast", DE_ESCALATOR_BLAST, PrDamage(hf, mod, &kArcDamage), NULL);
    if (ARC_G31) g31Blast = PrBlast(NAME "g31_blast", G31_BLAST, PrDamage(hf, mod, &kG31Damage), NULL);

    const uint32_t order[3] = {fieldA, fieldB, fieldB};   /* the 120mm's 194, 137, 137 */
    int n = 0;
    for (int i = 0; i < 3; i++) barrageSet[n++] = (HfSet){HF_FIELD_AT(Bombardment, shells, i), HF_U32(order[i])};
    barrageSet[n] = (HfSet){0};
    barrageRef = hf->register_entity(mod, &barrage);
    if (!barrageRef) return 1;

    static uint64_t payload[1];
    payload[0] = barrageRef;
    HfStratagem s = {sizeof s};
    s.base = HF_STRATAGEM_ORBITAL_120MM_BARRAGE;
    s.name = NAME "orbital_arc_barrage";
    s.title = "Orbital Arc Barrage";
    s.description = kDescription;
    s.code = "RRDLRL";
    s.icon = NAME "icons/orbital_arc_barrage";
    s.cooldown = ARC_COOLDOWN;
    s.payload = payload;
    s.payload_count = 1;
    s.flags = HF_TRAIT_ORBITAL | HF_TRAIT_ARC;
    stratagemType = AddPackStratagem(hf, mod, &s, 1);
    if (stratagemType == 0) return 1;

    if (!PackFrame(hf, mod, Tick, NULL)) hf->log(mod, "field: no game-thread update: the EMS field is never changed");
    else
    {
        hf->subscribe(mod, HF_ON_SPAWN, Spawned, NULL, 0);
        hf->subscribe(mod, HF_ON_STRATAGEM, Called, NULL, 0);
        hf->subscribe(mod, HF_ON_MISSION_END, MissionEnd, NULL, 0);
    }
    HoldPackage(PACKAGE_GL52);
    HoldPackage(PACKAGE_G31);
    hf->log(mod, "Orbital Arc Barrage 1.2.0: stratagem %u, field shells %u %u", stratagemType, fieldA, fieldB);
    return 0;
}
