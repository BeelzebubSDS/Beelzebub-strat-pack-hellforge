/* ARC-11 Pylon Launcher (HellForge SDK 8, explosion event SDK 11): the S-11 Speargun firing a spear that stays lodged in
 * its target and turns it into an arc pylon: instead of bursting into gas, it discharges like a G-31 Arc grenade over and
 * over, with an Urchin's stun pulse every time, strong enough to stagger a Bile Titan, following the target as it moves.
 *
 *   damage    a copy of the spear's own hit (DamageInfo 65) dealing PYLON_HIT / PYLON_HIT_DURABLE (655 / 277: the
 *             speargun's 650 / 275, set a hair apart so the hit is known by its amount; no other damage row deals
 *             either), AP 5, demolition 30, stagger 80, push 35, its two gas statuses replaced by the large stun
 *             (status 39, the G-109 Urchin's, strength 10).
 *   spear     a copy of the speargun's spear (ProjectileType 125: its look, flight and lodging) dealing that damage. It
 *             lodges where it hits and PYLON_FUSE s after it was fired (the speargun: 1.7 s) bursts as the G-109 Urchin's
 *             stun pulse (explosion 369) instead of the speargun's gas burst (97). Its model is a copy of the speargun
 *             spear's (unit F21E8DD5E27FEF7C) with its own colour table: its projectile row names the copy (Rows).
 *   pylon     the spear's burst starts it, hit or miss (1.5.0): the burst is named after the weapon that fired it
 *             (HF_ON_EXPLOSION's source, an ARC-11 this machine saw spawn), on every machine. PYLON_PULSES discharges
 *             PYLON_INTERVAL s apart, the first at the burst. Each is the G-109 Urchin's pulse (explosion 369: stagger,
 *             the large stun, and PYLON_PULSE_DAMAGE / PYLON_PULSE_DURABLE while pylons pulse; the first is the spear's own),
 *             the G-31's arc blast (157) and PYLON_DEESCALATORS GL-52
 *             De-Escalator arc blasts (41), through the game's own explosion request (explosion_request.c, as the
 *             Orbital Arc Barrage's arcs), credited to the shooter (its peer) and naming no source entity, so their arcs
 *             start at the pylon (naming the weapon drew them from the player; the spear's own burst names it, which is
 *             why it is the Urchin pulse, which draws no arcs, and not a G-31 blast).
 *   following the game cannot say where an enemy (or a lodged spear) is. A projectile hit this machine applied within
 *             PYLON_NEAR m of the burst, just before it, is the enemy the spear is in, and the pylon follows its hits:
 *             every damage it takes (the pylon's own discharges, a teammate's bullets) says where it was hit, and the
 *             next discharge goes there (a jump of more than PYLON_FOLLOW m is not taken). Hits are known on the machine
 *             that applies them (the target's owner: for enemies the host; solo, this machine); on the others, and for
 *             a spear in the ground, the pylon pulses where the spear burst.
 *   stagger   the Urchin pulse's damage row (280: stagger 50, the large stun) is the Urchin's own, so, as the Arc
 *             Barrage's field, its stagger is raised to PYLON_STAGGER only while a pylon pulses (a Bile Titan's stagger
 *             threshold is 50; helldivers.wiki.gg), then put back. A real Urchin in that window staggers as hard.
 *   weapon    a copy of the S-11 (own_all) firing the spear, named "ARC-11 Pylon Launcher"; the speargun's magazine,
 *             reload and model, the model with colour tables of its own (hellforge-data.json: its body's m_weapon and
 *             the loaded spear's m_projectile): the body's tan zones and the spear's yellow-khaki a dark blue, the body's yellow-khaki light blue.
 *   rack      a copy of the speargun's hellpod rack (weapon_rack_harpoon_gun) holding the weapon.
 *   stratagem a copy of the S-11's (its hellpod, cooldown and package) delivering the rack: code down, left, down,
 *             right, up, right (the speargun's with its second and fourth inputs swapped).
 *
 *   rows      (1.9.0) with the Explosives Library the pulse, the G-31 blast and the De-Escalator blasts are explosions of the
 *             pack's own, each dealing a damage row of its own: the pulse's values are the PYLON_PULSE_* / PYLON_STAGGER
 *             ones from the spear's own burst on, and it stands for the speargun's burst on the editor page (row 66), so
 *             the stun, stagger and damage are all editable there; the arc blasts are in the editor's own list. The G-109,
 *             G-31 and GL-52 are then never changed. Without the library: the stagger toggle above (1.7.x).
 *
 * The vanilla S-11 Speargun, G-31 Arc, GL-52 and G-109 are never changed, except (without the Explosives Library) the
 * Urchin pulse's stagger above.
 *
 * Tuning: the PYLON_* values below. */
#include <stdio.h>
#include <string.h>
#include "beelzebub.h"
#include "explosion_request.h"
#include "private_rows.h"

#define PYLON_PULSES 5             /* discharges a pylon makes, the first at the spear's burst (1.6.0: 8) */
#define PYLON_SPEARS 10u           /* spare spears at the start and at most (the S-11's data: 12 / 12; resupply 6) */
#define PYLON_INTERVAL 1.0f        /* s between discharges */
#define PYLON_FUSE 1.0f            /* s from firing to the spear's own arc burst, hit or miss (the speargun's gas: 1.7 s) */
#define PYLON_DEESCALATORS 0       /* GL-52 arc blasts layered on each discharge (0-4; 1.5.0: 2) */
/* Balance (1.6.0): impact + 7 discharges should kill a Charger. Measured in 1.5.0 (3 arc sources a discharge): a Spore
 * Charger died on the 3rd discharge after the impact, so a discharge did ~700-1000 to it. One arc source (the G-31 only)
 * is about a third of that; the stun pulse adds a little, aiming each discharge at ~300-340. */
#define PYLON_PULSE_DAMAGE 15      /* the stun pulse's damage while pylons pulse (the Urchin's own: 0) */
#define PYLON_PULSE_DURABLE 35     /* its durable damage (~30 through a Charger's torso armour) */
#define PYLON_PULSE_AP 5u          /* its armour penetration (the Urchin's own: 6 direct, 0 angled); 5 beats Heavy (AV 4) */
#define PYLON_STAGGER 75u          /* the Urchin pulse's stagger while pylons pulse (0: its own 50) */
#define PYLON_FOLLOW 15.0f         /* m: the most a pylon moves to its target's latest hit (a Bile Titan is ~10 m) */
#define PYLON_HIT 655              /* the spear hit's standard damage (the speargun: 650) */
#define PYLON_HIT_DURABLE 277      /* its durable damage (the speargun: 275) */
#define PYLON_STUN_STRENGTH 10.0f  /* the spear hit's large stun (the Urchin pulse's own strength) */
#define PYLON_COOLDOWN 0.0f        /* s; 0 keeps the S-11's */
#define PYLON_MAX 16               /* pylons pulsing at once on one machine (a new one replaces the first) */
#define PYLON_REQUESTS 24          /* explosion requests a game update at most, all pylons together */
#define PYLON_NEAR 4.0f            /* m: a projectile hit this near a spear's burst, just before it, is the spear's target */
#define PYLON_ARC_SOURCE 0u        /* the source entity the blasts name: none, so their arcs start at the pylon (1.6.4) */

/* Vanilla resources (build 25480438; HD2Runtime 0.40.1 research: explosion_catalogue, carrier_pod_items) */
#define SPEAR_DAMAGE 65u           /* the S-11 spear's hit */
#define SPEAR_UNIT 0xF21E8DD5E27FEF7Cull      /* the fired spear's model (the loaded spear's material, m_projectile) */
#define PROJECTILE_ROW 272                    /* a ProjectileSettings row's size */
#define SPEARGUN_RACK 0x5CAF553BA7EA1429ull   /* weapon_rack_harpoon_gun: slot 0 the weapon (slot 1 a second, for show) */
#define PACKAGE_SPEARGUN 0x70D708E5FD627493ull /* packages/generated/loadout/harpoon_gun */
#define G31_BLAST 157u             /* throwable/g31_arc/detonation: the arc blast */
#define DE_ESCALATOR_BLAST 41u     /* support_weapon/gl52_deescalator/impact */
#define URCHIN_PULSE 369u          /* throwable/g109_urchin/detonation: the stun pulse (no effect of its own) */
#define URCHIN_DAMAGE 280u         /* its damage: stagger 50, status 39 (stun large) 10 */
#define STATUS_STUN_LARGE 39u
#define PACKAGE_G31 0xDDCEA5FDD4071767ull     /* packages/generated/loadout/arc_grenade */
#define PACKAGE_GL52 0x4FEE9CC13C0B4CECull    /* packages/generated/loadout/grenade_launcher_tactical */
#define PACKAGE_URCHIN 0x2CB3F69AB9BC1297ull  /* packages/generated/loadout/sticky_stun_grenade */
#define DAMAGE_PROJECTILE 0u       /* HfDamageEvent.kind */
#define DAMAGE_IMPACT 5u

#define NAME "giblett/pylon_launcher/"

static const char kDescription[] = "Fires a conductive spear that lodges in its target and becomes an arc pylon, "
    "discharging over and over as it moves: each discharge arcs into everything nearby and staggers even the largest "
    "targets. Arcs do not tell friend from foe.";

static HfSet weaponSet[4];
static HfEntityDef weapon = {
    .size = sizeof(HfEntityDef),
    .name = NAME "pylon_launcher",
    .base = HF_ENTITY_S11_SPEARGUN,
    .unit = NAME "models/pylon_launcher",   /* hellforge-data.json: the S-11's model with its own colour tables */
    .own_all = 1,
    .set = weaponSet,
    .title = "Pylon Launcher",
    .designation = "ARC-11",
    .description = kDescription,
};

static HfSet rackSet[3];
static HfEntityDef rack = {
    .size = sizeof(HfEntityDef),
    .name = NAME "pylon_rack",
    .base = SPEARGUN_RACK,
    .own_all = 1,
    .set = rackSet,
};

static HfRef weaponRef;
static uint32_t spearType, damageId, stratagemType;
static int pulseBlast, g31Blast, arcBlast;   /* (1.9.0) the pack's own explosions (0 without the library) */

static void TunePulse(HfDamageInfo* d)
{
    if (PYLON_STAGGER) d->stagger = PYLON_STAGGER;
    d->standard_damage = PYLON_PULSE_DAMAGE;
    d->durable_damage = PYLON_PULSE_DURABLE;
    for (int lane = 0; lane < 3; lane++) d->armor_penetration[lane] = PYLON_PULSE_AP;
}
static const PrDamageDef kPulseDamage = {NAME "pulse_damage", 66u, .donor_damage = URCHIN_DAMAGE, .tune = TunePulse};
static const PrDamageDef kG31Damage = {NAME "g31_blast_damage", 364u, .donor_explosion = G31_BLAST};
static const PrDamageDef kArcDamage = {NAME "arc_blast_damage", 364u, .donor_explosion = DE_ESCALATOR_BLAST};

/* ---- the spear's damage: this mod's own row, written once the game's lists have loaded (as the FLK-28's) ------------ */
static void Rows(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    HfDamageInfo* damage = (HfDamageInfo*)hf->damage_row(damageId);
    if (damage == NULL || damage->id != damageId)
    {
        hf->log(mod, "ARC-11: its spear's damage row is not readable: the hit keeps the speargun's gas");
        return;
    }
    damage->standard_damage = PYLON_HIT;
    damage->durable_damage = PYLON_HIT_DURABLE;
    damage->status_1_type = STATUS_STUN_LARGE;
    damage->status_1_strength = PYLON_STUN_STRENGTH;
    damage->status_2_type = 0;
    damage->status_2_strength = 0.0f;
    hf->log(mod, "ARC-11 spear %u: damage %u (%d / %d, AP %u, stagger %u), status %u at %.0f", spearType, damageId,
        damage->standard_damage, damage->durable_damage, damage->armor_penetration[0], damage->stagger,
        damage->status_1_type, (double)damage->status_1_strength);
    /* the fired spear's model: the speargun spear's (unit F21E8DD5E27FEF7C, the loaded spear's material) is named in its
     * projectile row; this spear's own row names the copy with its own colour table instead (hellforge-data.json) */
    uint8_t* row = (uint8_t*)hf->projectile_row(spearType);
    int swapped = 0;
    for (int at = 8; row != NULL && at + 8 <= PROJECTILE_ROW; at++)
    {
        uint64_t v;
        memcpy(&v, row + at, 8);
        if (v != SPEAR_UNIT) continue;
        uint64_t mine = hf->resource_hash(NAME "models/pylon_spear");
        memcpy(row + at, &mine, 8);
        hf->log(mod, "ARC-11 spear %u: its model at row +0x%X is its own (%016llx, was the speargun's)", spearType, at,
            (unsigned long long)mine);
        swapped = 1;
    }
    if (!swapped)
        hf->log(mod, "ARC-11 spear %u: its row does not name the speargun spear's model: the fired spear keeps its colours", spearType);
}

/* ---- the weapons: every ARC-11 this machine's world has (its own and teammates'), by entity ------------------------ */
#define ENTITY_INDEX(e) ((e) & 0x3FFFFFu)   /* events' entity ids: the low 22 bits are the instance */
#define NO_NETWORK 0x7FFFu                  /* a network id of none (weapons have none: 1.6.4 dropped them by it) */
static uint32_t weapons[32];
static int weaponCount;

static int WeaponByEntity(uint32_t entity)
{
    for (int i = 0; entity && i < weaponCount; i++) if (ENTITY_INDEX(weapons[i]) == ENTITY_INDEX(entity)) return i;
    return -1;
}

static void Spawned(HfMod* mod, const HfEventInfo* event, void* user)
{
    const HfSpawnEvent* spawn = (const HfSpawnEvent*)event;
    int i = WeaponByEntity(spawn->entity);
    if (spawn->resource != weaponRef)
    {
        if (i >= 0) weapons[i] = weapons[--weaponCount];   /* something else in a weapon's old place: that one is gone */
        return;
    }
    if (i >= 0) return;
    if (weaponCount == 32) memmove(weapons, weapons + 1, 31 * sizeof weapons[0]), weaponCount = 31;
    weapons[weaponCount++] = spawn->entity;
    HF_API(mod)->log(mod, "ARC-11: a Pylon Launcher spawned (entity %u, %s)", spawn->entity,
        spawn->authority ? "this machine's" : "a teammate's");
}

/* ---- the pylons -------------------------------------------------------------------------------------------------- */
typedef struct Pylon
{
    float at[3];      /* where it discharges: the spear's burst, then its target's latest hit */
    uint32_t target;  /* the entity the spear is lodged in (0: the ground, or not known on this machine) */
    uint32_t source;  /* the weapon's entity, for the log only: the blasts name no source (see Request) */
    uint64_t peer;    /* the shooter, credited with the discharges */
    int pulse;        /* the next discharge (0: the spear's own burst, which was the stun pulse already) */
    float next;       /* when it is due */
    int moves;        /* times it followed its target */
} Pylon;
static Pylon pylons[PYLON_MAX];
static int pylonCount;
static Pylon pending[PYLON_MAX];          /* started by bursts since the last update (added there, not while it iterates) */
static int pendingCount;
static float now, staggerUntil;
static int staggerRaised, started, inTargets, pulses, follows, logged, hitsLogged;

/* projectile hits this machine applied lately: the target a spear's burst is in */
static struct { uint32_t target; float at[3]; float when; int spear; } hits[32];
static int hitAt;

/* The Urchin pulse's damage row (280) is the G-109's own: while pylons pulse it staggers harder and deals the pylon's
 * damage, then it is put back. Every field is this mod's live edit, undone together. */
static const HfField kPulseFields[] = {HF_FIELD(DamageInfo, stagger), HF_FIELD(DamageInfo, standard_damage),
    HF_FIELD(DamageInfo, durable_damage), HF_FIELD_AT(DamageInfo, armor_penetration, 0),
    HF_FIELD_AT(DamageInfo, armor_penetration, 1), HF_FIELD_AT(DamageInfo, armor_penetration, 2)};
static void Stagger(HfMod* mod, int raise)
{
    const HfApi* hf = HF_API(mod);
    if (raise == staggerRaised) return;
    if (raise && PrBlastId(pulseBlast)) return;   /* (1.9.0) the pulse is the pack's own: nothing shared to raise */
    if (raise)
    {
        int refused = 0;
        if (PYLON_STAGGER) refused += !hf_live(mod, URCHIN_DAMAGE, DamageInfo, stagger, HF_U32(PYLON_STAGGER), HF_LIVE_SHARED);
        refused += !hf_live(mod, URCHIN_DAMAGE, DamageInfo, standard_damage, HF_I32(PYLON_PULSE_DAMAGE), HF_LIVE_SHARED);
        refused += !hf_live(mod, URCHIN_DAMAGE, DamageInfo, durable_damage, HF_I32(PYLON_PULSE_DURABLE), HF_LIVE_SHARED);
        for (int lane = 0; lane < 3; lane++)
            refused += !hf_live_field_(mod, URCHIN_DAMAGE, HF_LITERAL(HfField) HF_FIELD_AT(DamageInfo, armor_penetration, lane),
                HF_LITERAL(HfValue) HF_U32(PYLON_PULSE_AP), HF_LIVE_SHARED);
        staggerRaised = 1;
        if (logged < 8)
            logged++, hf->log(mod, "ARC-11: the Urchin pulse does %d / %d, AP %u, stagger %u while pylons pulse (%d refused%s)",
                PYLON_PULSE_DAMAGE, PYLON_PULSE_DURABLE, PYLON_PULSE_AP, PYLON_STAGGER ? PYLON_STAGGER : 50u, refused,
                refused ? ": " : "", refused ? hf->last_log(mod) : "");
        return;
    }
    for (size_t i = 0; i < sizeof kPulseFields / sizeof kPulseFields[0]; i++)
        hf->set_live(mod, URCHIN_DAMAGE, &kPulseFields[i], NULL, HF_LIVE_SHARED);
    staggerRaised = 0;
}

static float Distance2(const float a[3], const float b[3])
{
    float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return x * x + y * y + z * z;
}

/* Damage this machine applies: projectile hits are remembered (a spear's burst looks for its target among them), and
 * any hit on a pylon's target moves that pylon there. */
static void Damaged(HfMod* mod, const HfEventInfo* event, void* user)
{
    const HfDamageEvent* hit = (const HfDamageEvent*)event;
    if (!hit->target) return;
    if (hit->kind == DAMAGE_PROJECTILE || hit->kind == DAMAGE_IMPACT)
    {
        int spear = hit->amount == PYLON_HIT || hit->amount == PYLON_HIT_DURABLE;
        hits[hitAt].target = hit->target;
        memcpy(hits[hitAt].at, hit->position, sizeof hits[hitAt].at);
        hits[hitAt].when = now;
        hits[hitAt].spear = spear;
        hitAt = (hitAt + 1) % 32;
        if (spear && hitsLogged < 3)
            hitsLogged++, HF_API(mod)->log(mod, "ARC-11: a spear hit entity %u for %d at %.1f %.1f %.1f", hit->target, hit->amount,
                hit->position[0], hit->position[1], hit->position[2]);
    }
    for (int i = 0; i < pylonCount; i++)
    {
        Pylon* p = &pylons[i];
        if (!p->target || ENTITY_INDEX(p->target) != ENTITY_INDEX(hit->target)) continue;
        float d = Distance2(p->at, hit->position);
        if (d < 0.0001f || d > PYLON_FOLLOW * PYLON_FOLLOW) continue;
        memcpy(p->at, hit->position, sizeof p->at);
        p->moves++;
        follows++;
    }
}

/* A spear's burst: its expiry, the Urchin pulse, named after the weapon that fired it (on every machine, as the spear
 * flies on every machine). A pylon starts there: in the enemy this machine saw a spear hit near it just before (it
 * follows that enemy), or else where the spear is (the ground, or an enemy another machine applies the hits to). */
static void Exploded(HfMod* mod, const HfEventInfo* event, void* user)
{
    const HfExplosionEvent* blast = (const HfExplosionEvent*)event;
    if (!PrBlastIs(pulseBlast, blast->type, URCHIN_PULSE) || WeaponByEntity(blast->source) < 0 || pendingCount >= PYLON_MAX) return;
    int best = -1;
    float bestD = PYLON_NEAR * PYLON_NEAR;
    for (int i = 0; i < 32; i++)
    {
        if (!hits[i].target || now - hits[i].when > PYLON_FUSE + 0.6f) continue;
        float d = Distance2(hits[i].at, blast->position);
        if (hits[i].spear) d *= 0.25f;   /* the spear's own hit first */
        if (d <= bestD) bestD = d, best = i;
    }
    Pylon* p = &pending[pendingCount++];
    memcpy(p->at, blast->position, sizeof p->at);
    p->target = best >= 0 ? hits[best].target : 0;
    p->source = blast->source;
    p->peer = blast->creditor;
    p->pulse = 0;
    p->next = now;
    p->moves = 0;
}

/* A blast of a pylon. It names no source entity and no owner, only the shooter as its creditor: an arc is drawn from its
 * blast's source, and the weapon (the source a spear's own burst names) is in the shooter's hands, so naming it drew every
 * arc from the player (1.6.3). With no source the game draws the arcs from the blast itself, at the pylon. */
static int Request(HfMod* mod, const Pylon* p, uint32_t type, int* budget)
{
    if (*budget <= 0 || !XqRequest(mod, type, p->at, PYLON_ARC_SOURCE, 0, p->peer)) return 0;
    (*budget)--;
    return 1;
}

static void Tick(HfMod* mod, float dt, void* user)
{
    const HfApi* hf = HF_API(mod);
    now += dt;
    for (int k = 0; k < pendingCount; k++)
    {
        if (pylonCount == PYLON_MAX)   /* full: the first in the list goes */
            memmove(pylons, pylons + 1, (PYLON_MAX - 1) * sizeof pylons[0]), pylonCount--;
        Pylon* p = &pylons[pylonCount++];
        *p = pending[k];
        p->next = now;
        staggerUntil = now + PYLON_PULSES * PYLON_INTERVAL + 2.0f;
        started++;
        if (p->target) inTargets++;
        if (started <= 5)
            hf->log(mod, "ARC-11: a pylon at %.1f %.1f %.1f (weapon %u), %s: %d discharges, %.1f s apart", p->at[0], p->at[1],
                p->at[2], p->source, p->target ? "following the enemy the spear hit" : "in place (no hit near it on this machine)",
                PYLON_PULSES, (double)PYLON_INTERVAL);
    }
    pendingCount = 0;
    if (staggerRaised && pylonCount == 0 && now >= staggerUntil) Stagger(mod, 0);
    if (pylonCount == 0) return;
    if (!XqOpen(mod))
    {
        hf->log(mod, "ARC-11: %s: the spears do not pulse (they burst once)", XqWhy());
        pylonCount = 0;
        return;
    }
    Stagger(mod, 1);
    int budget = PYLON_REQUESTS;
    for (int i = 0; i < pylonCount && budget > 0;)
    {
        Pylon* p = &pylons[i];
        if (now < p->next) { i++; continue; }
        /* the stun first (the first discharge's was the spear's own burst), then the arcs */
        uint32_t pulse = PrBlastOr(pulseBlast, URCHIN_PULSE), g31 = PrBlastOr(g31Blast, G31_BLAST);
        if (!Request(mod, p, p->pulse ? pulse : g31, &budget)) break;   /* the queue is full: next update */
        if (p->pulse) Request(mod, p, g31, &budget);
        for (int k = 0; k < PYLON_DEESCALATORS; k++) Request(mod, p, PrBlastOr(arcBlast, DE_ESCALATOR_BLAST), &budget);
        pulses++;
        if (++p->pulse >= PYLON_PULSES)
        {
            if (started <= 5 && p->target)
                hf->log(mod, "ARC-11: the pylon in entity %u ended; it followed its target %d times", p->target, p->moves);
            pylons[i] = pylons[--pylonCount];
            continue;
        }
        p->next += PYLON_INTERVAL;
        i++;
    }
}

static void MissionEnd(HfMod* mod, const HfEventInfo* event, void* user)
{
    if (started) HF_API(mod)->log(mod, "ARC-11: this mission: %d pylons (%d in an enemy), %d discharges, followed their "
        "targets %d times", started, inTargets, pulses, follows);
    pylonCount = pendingCount = weaponCount = started = inTargets = pulses = follows = hitsLogged = 0;
    memset(hits, 0, sizeof hits);
    Stagger(mod, 0);
}

static void MissionStart(HfMod* mod, const HfEventInfo* event, void* user)
{
    const HfApi* hf = HF_API(mod);
    const HfProjectileWeapon* pw = hf_record(mod, weaponRef, HfProjectileWeapon);
    const HfProjectileSettings* spear = (const HfProjectileSettings*)hf->projectile_row(spearType);
    if (pw != NULL)
        hf->log(mod, "mission: the ARC-11 fires %u%s", pw->projectile, pw->projectile == spearType ? " (the pylon spear)" : " (NOT the pylon spear)");
    if (spear != NULL)
        hf->log(mod, "mission: the pylon spear deals damage %u, bursts as explosion %u %.1f s after it is fired", spear->damage,
            spear->expiry_explosion, (double)spear->lifetime);
    if (!XqOpen(mod)) hf->log(mod, "mission: %s: the spears will not pulse", XqWhy());
}

int AddPylonLauncher(const HfApi* hf, HfMod* mod)
{
    if (hf->version < 7 || hf->size < offsetof(HfApi, subscribe) + sizeof hf->subscribe)
    {
        hf->log(mod, "ARC-11: this HellForge has no damage event (SDK 7): the Pylon Launcher is not added");
        return 1;
    }
    /* the spear's hit: the speargun's own, its gas statuses swapped for the stun once the rows load (Rows) */
    HfDamage damage = {sizeof damage};
    damage.base = SPEAR_DAMAGE;
    damage.name = NAME "spear_damage";
    damageId = hf->add_damage(mod, &damage);
    if (damageId == 0) return 1;
    /* the spear: the speargun's, lodged for the pylon's life, then bursting as the G-31's blast */
    HfProjectile spear = {sizeof spear};
    spear.base = HF_PROJECTILE_S11_SPEARGUN;
    spear.name = NAME "pylon_spear";
    spear.damage = damageId;
    spearType = hf->add_projectile(mod, &spear);
    if (spearType == 0) return 1;
    if (hf_set(mod, spearType, ProjectileSettings, expiry_explosion, HF_U32(URCHIN_PULSE)) != 0) return 1;
    if (hf_set(mod, spearType, ProjectileSettings, lifetime, HF_F32(PYLON_FUSE)) != 0) return 1;
    /* (1.9.0) the pack's own pulse and arc blasts, once the library has registered them (private_rows.h) */
    pulseBlast = PrBlast(NAME "pulse", URCHIN_PULSE, PrDamage(hf, mod, &kPulseDamage), NULL);
    PrLinkProjectile(pulseBlast, spearType, 1, URCHIN_PULSE);
    g31Blast = PrBlast(NAME "g31_blast", G31_BLAST, PrDamage(hf, mod, &kG31Damage), NULL);
    if (PYLON_DEESCALATORS) arcBlast = PrBlast(NAME "arc_blast", DE_ESCALATOR_BLAST, PrDamage(hf, mod, &kArcDamage), NULL);

    weaponSet[0] = (HfSet){HF_FIELD(ProjectileWeapon, projectile), HF_U32(spearType)};
    weaponSet[1] = (HfSet){HF_FIELD(WeaponMagazine, starting_magazines), HF_U32(PYLON_SPEARS)};
    weaponSet[2] = (HfSet){HF_FIELD(WeaponMagazine, max_magazines), HF_U32(PYLON_SPEARS)};
    weaponSet[3] = (HfSet){0};
    weaponRef = hf->register_entity(mod, &weapon);
    if (!weaponRef) return 1;
    rackSet[0] = (HfSet){HF_FIELD(HellpodRack, slot0_item), HF_U64(weaponRef)};
    rackSet[1] = (HfSet){HF_FIELD(HellpodRack, slot1_item), HF_U64(weaponRef)};
    rackSet[2] = (HfSet){0};
    HfRef rackRef = hf->register_entity(mod, &rack);
    PickupDiagNote(hf, mod, weaponRef, HF_ENTITY_S11_SPEARGUN, "ARC-11 weapon");
    PickupDiagNote(hf, mod, rackRef, SPEARGUN_RACK, "ARC-11 rack");
    if (!rackRef) return 1;

    static uint64_t payload[2];
    payload[0] = rackRef;
    payload[1] = SUPPORT_HELLPOD;
    static HfEditorEntity editor[3];
    editor[0] = (HfEditorEntity){weaponRef, HF_ENTITY_S11_SPEARGUN};
    editor[1] = (HfEditorEntity){rackRef, SPEARGUN_RACK};
    editor[2] = (HfEditorEntity){0};
    HfStratagem s = {sizeof s};
    s.base = HF_STRATAGEM_S11_SPEARGUN;
    s.name = NAME "pylon_launcher";
    s.title = "Pylon Launcher"; /* shown after its weapon's designation: ARC-11 Pylon Launcher */
    s.description = kDescription;
    s.code = "DLDRUR";
    s.icon = NAME "icons/pylon_launcher";
    s.cooldown = PYLON_COOLDOWN;
    s.payload = payload;
    s.payload_count = 2;
    s.package = PACKAGE_SPEARGUN;
    s.flags = HF_TRAIT_SUPPORT_WEAPON | HF_TRAIT_HELLPOD | HF_TRAIT_ARC | HF_TRAIT_STUN;
    s.editor_entities = editor;
    stratagemType = AddPackStratagem(hf, mod, &s, 11);
    if (stratagemType == 0) return 1;

    HoldPackage(PACKAGE_G31);
    HoldPackage(PACKAGE_GL52);
    HoldPackage(PACKAGE_URCHIN);
    hf->on(mod, HF_EVENT_PROJECTILES_READY, Rows, NULL);
    hf->subscribe(mod, HF_ON_MISSION_START, MissionStart, NULL, 0);
    if (!PackFrame(hf, mod, Tick, NULL))
        hf->log(mod, "ARC-11: no game-thread update: the spears do not pulse (they burst once, at the end)");
    else
    {
        hf->subscribe(mod, HF_ON_SPAWN, Spawned, NULL, 0);
        hf->subscribe(mod, HF_ON_DAMAGE, Damaged, NULL, 0);
        hf->subscribe(mod, HF_ON_EXPLOSION, Exploded, NULL, 0);
        hf->subscribe(mod, HF_ON_MISSION_END, MissionEnd, NULL, 0);
    }
    hf->log(mod, "ARC-11 Pylon Launcher 1.8.0: stratagem %u, spear %u, damage %u; %d discharges %.1f s apart, following "
        "the target", stratagemType, spearType, damageId, PYLON_PULSES, (double)PYLON_INTERVAL);
    return 0;
}
