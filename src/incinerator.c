/* GL-I4 Incinerator (HellForge SDK 8): a GL-52 De-Escalator that lays MD-I4 incendiary mines where it is aimed, or, with
 * its ammunition switched (hold reload), fires incendiary impact grenades. Proven in the Mine Launcher test (0.3.0 to
 * 0.12.1, 30 Oct 2026):
 *
 *   shot      every shot spawns an entity (ProjectileWeapon.projectile_entity): a copy of the MD-I4's mine deployer that
 *             throws one salvo of one mine at once, the game's own way (a fired mine on its own is inert: nothing runs it
 *             unless a deployer throws it). The deployer copy:
 *               model     a copy of the deployer's (unit F00C349422E8E320; hellforge-data.json, built from the model as
 *                         HellForge reads it) with its animation link (+0x20) dropped and its front arm (node 108) turned
 *                         30 degrees anticlockwise: the first tube's mine leaves along the aim, up and down included. Its
 *                         root (node 9) and node 126 sit 500 m down, the head (node 10, all six arms) hung on node 8 in
 *                         the root's place; its physics, a second patch of the same package, has both collision shapes
 *                         500 m down too, so nothing is left to run into.
 *               thrower   one salvo of one mine; every delay 0.05 s (the 3.5 s landing wait, 0.7 / 2 / 1.5 / 2 / 1.5 s);
 *                         the 90-degree arc and both 45s 0; its two sound ids (+0x10, +0x1C) cleared: silent.
 *               unit      scale 0.001: nothing to see.
 *             The mine is the MD-I4's own (E49A5AE078AAD407): the deployer throws no copy (0.5.0).
 *   modes     the programmable-ammunition menu (hold reload; WeaponData weapon_function_left 8, as the GL-15 Evictor Ammo
 *             Swap's). Option 0 is the weapon's own round (ProjectileWeapon +0) and entity (+0x28); option 1 its function
 *             round (+0x240) and function entity (+0x248, the W.A.S.P.'s second missile). An empty +0x248 falls back to
 *             +0x28 (1.0.0: both options laid mines), so the fire round is option 0 and the mines option 1:
 *               option 0  "FLAMES": a GL-28 grenade copy bursting as the G-13 Incendiary Impact (explosion 69) on impact
 *                         and at the end of its flight, no entity
 *               option 1  "INCENDIARY": the mine deployer (+0x248, written at ENTITIES_READY: no named field), its round
 *                         an inert GL-28 grenade copy (+0x240) that only names the menu option
 *             Both show the flame icon (the Evictor mod's labels and icon; the game has no "MINE" ammunition text).
 *   look      the GL-52's model and sounds; no muzzle flash (the GL-52's is its arc), and no arc round (222) either way.
 *   stratagem a copy of the GL-52's (its hellpod and cooldown) delivering a copy of its rack: code down, left, right, up,
 *             left, down (the GL-52's with its last input changed).
 *
 *   rows      (1.9.0) the fire round's direct hit is a damage row of the pack's own (it stands for the GL-52's hit, row 32,
 *             on the editor page) and, with the Explosives Library, its fire and the mine's blast are explosions of the
 *             pack's own: a copy of the G-13's detonation (its damage standing for the GL-52's blast, row 366) and a copy
 *             of the MD-I4 mine's blast with the Incinerator's radii and damage below (its own entry in the editor), so
 *             the MD-I4 stratagem's mines are never buffed. Without the library: the G-13's own detonation, and the
 *             MD-I4 mine's shared blast raised while an Incinerator is in the mission (1.10.x).
 *
 * The vanilla GL-52, GL-28, MD-I4 and G-13 are never changed (with the Explosives Library, not even the mine blast). */
#include <stdio.h>
#include <string.h>
#include "beelzebub.h"
#include "private_rows.h"

#define INCINERATOR_FAST 0.05f       /* s: every deployer delay */
#define INCINERATOR_SHRINK 0.001f    /* the deployer's scale */
#define INCINERATOR_COOLDOWN 0.0f    /* s; 0 keeps the GL-52's */
#define INCINERATOR_MINE_SCALE 1.0f  /* the MD-I4 mine's model-record scale (1.7.2: 0.5 changed nothing a deployer throws) */
#define INCINERATOR_MINE_SPIN 0.0f   /* the mine's end-over-end spin in flight (Throwable spin X); 0 leaves the game's own. 1.7.16-1.7.17 tried 2.6 and 150: rotating abandoned */
/* The mine's blast: explosion 72 (stratagem/mdi4_incendiary_mines/mine) and its damage row 407, used by nothing else */
#define MINE_BLAST 72u
#define MINE_BLAST_DAMAGE 407u
#define INCINERATOR_MINE_INNER 2.5f    /* m of full damage (the MD-I4's 1.2) */
#define INCINERATOR_MINE_OUTER 6.0f    /* m where it fades out (4.0) */
#define INCINERATOR_MINE_DAMAGE 450    /* standard and durable (300 / 300) */
#define INCINERATOR_MINE_AP 4u         /* direct armour penetration (3) */
#define INCINERATOR_MINE_TRIGGER 0.5f /* test: Explosive +0x20, 0.5 in every anti-personnel mine */
#define INCINERATOR_TEST_GAS 0      /* test: throw the MD-8's gas mine instead (bring an MD-8 so its package loads) */
#define INCINERATOR_OWN_MINE 1      /* 1: the deployer throws giblett/incinerator/mine (half size, 1.5 m trigger), not the MD-I4's */
#define INCINERATOR_SMALL_MINES 0    /* 1: the MD-I4 mine takes models/mine, its meshes at quarter size (every MD-I4 mine's) */

#define DEPLOYER HF_ENTITY_MDI4_INCENDIARY_MINES   /* BF32E12923A9A252: its Thrower throws the mines */
#define GL52_RACK 0x2F67BF9C4F560C02ull           /* weapon_rack_grenade_launcher_tactical: slot 0 the weapon */
#define PACKAGE_INCENDIARY_MINES 0x335A97FA3774906Eull /* packages/generated/loadout/mine_launcher_incendiary: the mine, the deployer copy */
#define PACKAGE_GL28 0xF24CFA612428175Bull        /* the GL-28's: its grenade's effects */
#define G13_DETONATION 69u                        /* throwable/g13_incendiary_impact/detonation */
#define FUNCTION_PROGRAMMABLE_AMMO 8u             /* WeaponData weapon_function_left (the Evictor Ammo Swap's) */
/* Menu labels: text ids of the game's own words (a projectile row's short name, +0x0C), read from its weapon text table
 * (Text Dump tool, 30 Oct). The game has no "MINE"; other fits: CALTROPS 941553AA, PAYLOAD BB3A51A3, STICKY 5E5A0B19,
 * DETONATE 6C9D6C92; INCENDIARY 62400676 and FLAMES FA45CF10 were 1.7.1's. Labels past 9 letters are cut off. */
#define LABEL_IMPACT 0xFDC3AC23u                  /* "IMPACT": option 0, the fire round */
#define LABEL_DEPLOY 0x84DF8234u                  /* "DEPLOY": option 1, the mines */
#define FUNCTION_ENTITY 0x248u                    /* ProjectileWeapon: the entity option 1 spawns (the W.A.S.P.'s +584) */
#define ICON_FLAME 0xA7522D189E489FFDull          /* the flame icon (a projectile row's hud icon, +0x10) */
#define INCENDIARY_MINE 0xE49A5AE078AAD407ull     /* the MD-I4's mine (its deployer's Thrower +0x0) */
#define MINE_MODEL NAME "mine"            /* hellforge-data.json: the mine's model, nodes 3 and 8 (all 7 meshes) at 0.5, trigger sphere 1.5 m */
#define ICON_MINE NAME "icons/ammo_mine"          /* hellforge-data.json: the incendiary-mine symbol (option 1's icon) */

#define NAME "giblett/incinerator/"

static const char kDescription[] = "A grenade launcher loaded with incendiary payloads. Fires grenades that ignite on impact, "
    "or deploys incendiary mines at the point of aim.";

static HfSet deployerSet[] = {{HF_FIELD(Thrower, salvos), HF_U32(1)}, {HF_FIELD(Thrower, mines_per_salvo), HF_U32(1)}, {0}};
static HfEntityDef deployer = {
    .size = sizeof(HfEntityDef),
    .name = NAME "mine_deployer",
    .base = DEPLOYER,
    .unit = NAME "models/deployer",   /* hellforge-data.json: turned, unanimated, its collision moved away */
    .own_all = 1,
    .set = deployerSet,
};

/* The Incinerator's own mine: the MD-I4 mine with a model of its own (hellforge-data.json: models/mine, half size, its
 * trigger sphere 0.34 m -> 1.5 m in the copied physics). The MD-I4 stratagem keeps the game's mine. The deployer throws
 * it through hellforge-stats.json (Thrower +0x0, written while the entity data loads). */
static HfEntityDef mine = {
    .size = sizeof(HfEntityDef),
    .name = NAME "mine",
    .base = INCENDIARY_MINE,
    .unit = MINE_MODEL,
    .own_all = 1,
};
static HfRef mineRef, gasMineRef;

static HfSet weaponSet[8];
static HfEntityDef weapon = {
    .size = sizeof(HfEntityDef),
    .name = NAME "incinerator",
    .base = HF_ENTITY_GL52_DEESCALATOR,
    .unit = NAME "models/incinerator",   /* hellforge-data.json: blue-grey parts dark red, the near-white parts orange */
    .own_all = 1,
    .set = weaponSet,
    .title = "Incinerator",
    .designation = "GL-I4",
    .description = kDescription,
};

static HfSet rackSet[2];
static HfEntityDef rack = {
    .size = sizeof(HfEntityDef),
    .name = NAME "rack",
    .base = GL52_RACK,
    .own_all = 1,
    .set = rackSet,
};

static HfRef deployerRef, weaponRef;
static uint32_t fireType, quietType, stratagemType;
static int mineBlast;   /* (1.9.0) the Incinerator mine's own blast (0 without the library) */

static void TuneMine(HfDamageInfo* d)
{
    d->standard_damage = d->durable_damage = INCINERATOR_MINE_DAMAGE;
    d->armor_penetration[0] = INCINERATOR_MINE_AP;
}
static const PrDamageDef kRoundDamage = {NAME "fire_round_damage", 32u, .donor_projectile = HF_PROJECTILE_GL28_BELTFED_GRENADE_LAUNCHER};
static const PrDamageDef kFireDamage = {NAME "fire_blast_damage", 366u, .donor_explosion = G13_DETONATION};
static const PrDamageDef kMineDamage = {NAME "mine_blast_damage", MINE_BLAST_DAMAGE, .tune = TuneMine};

/* The deployer's own records, at ENTITIES_READY, each over the value the test found: {component, offset, was, now}. */

typedef struct Patch { const char* component; uint32_t offset; uint32_t was, now; } Patch;
#define F(x) (union { float f; uint32_t u; }){x}.u
static void Deployer(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    const Patch patches[] = {
        {"ThrowerComponentData", 0x08, F(0.7f), F(INCINERATOR_FAST)},          {"ThrowerComponentData", 0xF0, F(2.0f), F(INCINERATOR_FAST)},
        {"ThrowerComponentData", 0xF4, F(1.5f), F(INCINERATOR_FAST)},          {"ThrowerComponentData", 0xF8, F(2.0f), F(INCINERATOR_FAST)},
        {"ThrowerComponentData", 0x100, F(1.5f), F(INCINERATOR_FAST)},         {"HellpodPayloadComponentData", 0x00, F(3.5f), F(INCINERATOR_FAST)},
        {"ThrowerComponentData", 0x10C, F(90.0f), 0},                          {"ThrowerComponentData", 0x118, F(45.0f), 0},
        {"ThrowerComponentData", 0x290, F(45.0f), 0},
        {"ThrowerComponentData", 0x10, 0x560CEF13u, 0},                        {"ThrowerComponentData", 0x1C, 0x0DFA1835u, 0},
        {"UnitComponentData", 0x08, F(1.0f), F(INCINERATOR_SHRINK)},           {"UnitComponentData", 0x0C, F(1.0f), F(INCINERATOR_SHRINK)},
        {"UnitComponentData", 0x10, F(1.0f), F(INCINERATOR_SHRINK)},
    };
    int done = 0, count = (int)(sizeof patches / sizeof patches[0]);
    {
        uint32_t tst = 0;
        uint64_t thrown = 0;
        uintptr_t tr = hf->component_record("ThrowerComponentData", deployerRef, &tst);
        if (tr) hf->read(tr, &thrown, 8);
        /* HellForge's stats loader refuses the load-time write on a mod's entity ("ownership"): write it here instead */
        /* test 1.7.24: another game mine (the MD-8's gas mine, read from its deployer) in place of our copy: if gas mines
         * come out, a late write works and the copy is what the game cannot throw; if nothing does, the write is too late */
        uint64_t gasMine = 0;
        uint32_t gst = 0;
        uintptr_t gr = hf->component_record("ThrowerComponentData", HF_ENTITY_MD8_GAS_MINES, &gst);
        if (gr) hf->read(gr, &gasMine, 8);
        gasMineRef = gasMine;
        if (tr && thrown == INCENDIARY_MINE && INCINERATOR_OWN_MINE)
        {
            uint64_t own = INCINERATOR_TEST_GAS && gasMine ? gasMine : mineRef;
            hf->write(tr, &own, 8);
            hf->read(tr, &thrown, 8);
            hf->log(mod, "GL-I4: the deployer's Thrower +0x0 set to %016llx at ENTITIES_READY", (unsigned long long)own);
        }
        hf->log(mod, "GL-I4: the deployer throws %016llx (%s)", (unsigned long long)thrown,
            thrown == mineRef ? "the Incinerator's own small mine" : thrown == INCENDIARY_MINE ? "the MD-I4's mine: the stats write did not apply" : "unknown");
    }
    for (int i = 0; i < count; i++)
    {
        uint32_t stride = 0, now = 0;
        uintptr_t r = hf->component_record(patches[i].component, deployerRef, &stride);
        if (!r || patches[i].offset + 4 > stride || hf->read(r + patches[i].offset, &now, 4) != 0) continue;
        if (now == patches[i].was) { hf->write(r + patches[i].offset, &patches[i].now, 4); done++; }
        else if (now == patches[i].now) done++;
        else hf->log(mod, "GL-I4: the deployer's %s +0x%X holds %08x (expected %08x): left", patches[i].component,
            patches[i].offset, now, patches[i].was);
    }
    hf->log(mod, "GL-I4: its mine deployer: %d of %d settings in place (one mine at once, silent, out of sight)", done, count);

    /* option 0's loaded round: the game re-arms it from WeaponRounds (the Evictor mod's note; 1.7.1 fired the GL-52's) */
    const HfWeaponRounds* rounds = hf_record(mod, weaponRef, HfWeaponRounds);
    uint32_t st = 0;
    uintptr_t wr = hf->component_record("WeaponRoundsComponentData", weaponRef, &st);
    if (wr && rounds)
    {
        hf->log(mod, "GL-I4: its rounds were %u / %u: now the fire round %u", rounds->primary_projectile, rounds->alternate_projectile, fireType);
        hf->write(wr + offsetof(HfWeaponRounds, primary_projectile), &fireType, 4);
    }
    else hf->log(mod, "GL-I4: no WeaponRounds record of its own (option 0 fires its ProjectileWeapon round)");

    /* the mine's size: the MD-I4 mine's own model record (no copy: a deployer throws only the real mine) */
    uintptr_t mu = hf->component_record("UnitComponentData", INCENDIARY_MINE, &st);
    float scale[2] = {0, 0}, want[2] = {INCINERATOR_MINE_SCALE, INCINERATOR_MINE_SCALE};
    uint64_t mineUnit = 0;
    if (mu) hf->read(mu, &mineUnit, 8);
    hf->log(mod, "GL-I4: the mine's model is %016llx", (unsigned long long)mineUnit);
    /* the mine's spin in flight: its Throwable record, spin X (min and max), every MD-I4 mine's */
    uintptr_t tw = hf->component_record("ThrowableComponentData", INCENDIARY_MINE, &st);
    float spin[2] = {INCINERATOR_MINE_SPIN, INCINERATOR_MINE_SPIN}, wasSpin[2] = {0, 0};
    if (INCINERATOR_MINE_SPIN != 0.0f && tw && hf->read(tw + offsetof(HfThrowable, spin_min_x), &wasSpin[0], 4) == 0)
    {
        hf->write(tw + offsetof(HfThrowable, spin_min_x), &spin[0], 4);
        hf->write(tw + offsetof(HfThrowable, spin_max_x), &spin[1], 4);
        hf->log(mod, "GL-I4: the mine spins %.1f end over end in flight (was %.1f; every MD-I4 mine)", (double)INCINERATOR_MINE_SPIN, (double)wasSpin[0]);
    }
    else if (INCINERATOR_MINE_SPIN != 0.0f) hf->log(mod, "GL-I4: the mine's Throwable record is shared: no spin");
#if INCINERATOR_SMALL_MINES
    uint64_t small = hf->resource_hash(MINE_MODEL);
    if (mu && (mineUnit == INCENDIARY_MINE || mineUnit == small))
    {
        hf->write(mu, &small, 8);
        hf->log(mod, "GL-I4: the mine takes its quarter-size model %016llx (collision and trigger as they were; every MD-I4 mine)", (unsigned long long)small);
    }
    else hf->log(mod, "GL-I4: the mine's model is not the MD-I4's own: left (full size)");
#endif
    if (!mu || hf->read(mu + 0x08, scale, 8) != 0) hf->log(mod, "GL-I4: the mine's model record is shared: its size is left");
    else if (INCINERATOR_MINE_SCALE != 1.0f)
    {
        hf->write(mu + 0x08, want, 8);
        hf->log(mod, "GL-I4: the mine's size %.2f..%.2f -> %.2f (every MD-I4 mine)", (double)scale[0], (double)scale[1], (double)INCINERATOR_MINE_SCALE);
    }

    /* the mines are option 1: the weapon's own ProjectileWeapon record, +0x248 (spawned instead of option 1's round) */
    uint32_t stride = 0;
    uintptr_t pw = hf->component_record("ProjectileWeaponComponentData", weaponRef, &stride);
    uint64_t was = 0;
    if (!pw || stride < FUNCTION_ENTITY + 8 || hf->read(pw + FUNCTION_ENTITY, &was, 8) != 0)
        hf->log(mod, "GL-I4: its ProjectileWeapon record is not its own: no mines (both options fire the fire round)");
    else if (was != 0 && was != deployerRef)
        hf->log(mod, "GL-I4: its function entity holds %016llx, not empty: left (no mines)", (unsigned long long)was);
    else
    {
        hf->write(pw + FUNCTION_ENTITY, &deployerRef, 8);
        hf->log(mod, "GL-I4: option 1 (hold reload) lays mines: function entity %016llx", (unsigned long long)deployerRef);
    }
}

/* The mine's blast, bigger and harder, only in missions with an Incinerator: switched on when one (or its deployer)
 * spawns on this machine, off at mission end (set_live with no value puts the game's own back). The rows are the
 * MD-I4 mine's own, so while it is on, an MD-I4 stratagem's mines in the same mission are buffed too. */
static int mineBuff;
static void MineBuff(HfMod* mod, int on)
{
    const HfApi* hf = HF_API(mod);
    if (on == mineBuff) return;
    if (on && INCINERATOR_OWN_MINE && PrBlastId(mineBlast)) return;   /* (1.9.0) its mine has a blast of its own */
    const HfValue inner = HF_F32(INCINERATOR_MINE_INNER), outer = HF_F32(INCINERATOR_MINE_OUTER);
    const HfValue damage = HF_I32(INCINERATOR_MINE_DAMAGE), ap = HF_U32(INCINERATOR_MINE_AP);
    const HfField fInner = HF_FIELD(ExplosionSettings, inner_radius), fOuter = HF_FIELD(ExplosionSettings, outer_radius);
    const HfField fStd = HF_FIELD(DamageInfo, standard_damage), fDur = HF_FIELD(DamageInfo, durable_damage);
    const HfField fAp = HF_FIELD_AT(DamageInfo, armor_penetration, 0);
    int done = 0;
    done += hf->set_live(mod, MINE_BLAST, &fInner, on ? &inner : NULL, HF_LIVE_SHARED) != 0;
    done += hf->set_live(mod, MINE_BLAST, &fOuter, on ? &outer : NULL, HF_LIVE_SHARED) != 0;
    done += hf->set_live(mod, MINE_BLAST_DAMAGE, &fStd, on ? &damage : NULL, HF_LIVE_SHARED) != 0;
    done += hf->set_live(mod, MINE_BLAST_DAMAGE, &fDur, on ? &damage : NULL, HF_LIVE_SHARED) != 0;
    done += hf->set_live(mod, MINE_BLAST_DAMAGE, &fAp, on ? &ap : NULL, HF_LIVE_SHARED) != 0;
    /* test 1.7.31: Explosive +0x20 (0.5 in every anti-personnel mine; a trigger radius?) on the game's mine and ours */
    const HfRef mines[2] = {INCENDIARY_MINE, mineRef};
    for (int i = 0; i < 2 && INCINERATOR_MINE_TRIGGER != 0.5f; i++)
    {
        uint32_t est = 0;
        uintptr_t er = hf->component_record("ExplosiveComponentData", mines[i], &est);
        float was = 0, now = on ? INCINERATOR_MINE_TRIGGER : 0.5f;
        if (!er || hf->read(er + 0x20, &was, 4) != 0) { hf->log(mod, "GL-I4: mine %d: no Explosive record", i); continue; }
        if (was == 0.5f || was == INCINERATOR_MINE_TRIGGER) hf->write(er + 0x20, &now, 4);
        hf->log(mod, "GL-I4: %s mine's Explosive +0x20 %.2f -> %.2f", i ? "its own" : "the MD-I4's", (double)was, (double)now);
    }
    mineBuff = on;
    if (on) hf->log(mod, "GL-I4: an Incinerator is in the mission: the mine blast is %d / %d m, %d damage, AP %u (%d of 5 changes)",
        (int)INCINERATOR_MINE_INNER, (int)INCINERATOR_MINE_OUTER, INCINERATOR_MINE_DAMAGE, INCINERATOR_MINE_AP, done);
    else hf->log(mod, "GL-I4: mission over: the mine blast is the game's own again (%d of 5 restored)", done);
}

static void Spawned(HfMod* mod, const HfEventInfo* event, void* user)
{
    const HfSpawnEvent* sp = (const HfSpawnEvent*)event;
    if (sp->resource == weaponRef || sp->resource == deployerRef) MineBuff(mod, 1);
}

static void MissionEnd(HfMod* mod, const HfEventInfo* event, void* user) { MineBuff(mod, 0); }

/* The fire round's ammunition-menu label and icon, and its quiet twin's (rows of this mod's own: projectile_row). */
static void Rows(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    uint8_t* fire = (uint8_t*)hf->projectile_row(fireType);
    if (fire == NULL || ((HfProjectileSettings*)fire)->type != fireType)
    {
        hf->log(mod, "GL-I4: its fire round's row is not readable: the menu shows the GL-28's label");
        return;
    }
    uint32_t label = LABEL_IMPACT;
    uint64_t icon = ICON_FLAME;
    float noProximity = 0.0f;
    memcpy(fire + 0x0C, &label, 4);
    memcpy(fire + 0x10, &icon, 8);
    memcpy(fire + 0x94, &noProximity, 4);   /* impact fuse (as the Evictor mod's fire round) */
    uint8_t* mine = (uint8_t*)hf->projectile_row(quietType);
    if (mine == NULL || ((HfProjectileSettings*)mine)->type != quietType) return;
    label = LABEL_DEPLOY;
    icon = hf->resource_hash(ICON_MINE);
    memcpy(mine + 0x0C, &label, 4);
    memcpy(mine + 0x10, &icon, 8);
}

static void MissionStart(HfMod* mod, const HfEventInfo* event, void* user)
{
    const HfApi* hf = HF_API(mod);
    const HfProjectileWeapon* pw = hf_record(mod, weaponRef, HfProjectileWeapon);
    const HfWeaponData* wd = hf_record(mod, weaponRef, HfWeaponData);
    const HfProjectileSettings* fire = (const HfProjectileSettings*)hf->projectile_row(fireType);
    if (pw != NULL)
    {
        uint64_t mines = 0;
        memcpy(&mines, (const uint8_t*)pw + FUNCTION_ENTITY, 8);
        hf->log(mod, "mission: the GL-I4 fires %u%s; switched (option 1) it lays %016llx%s", pw->projectile,
            pw->projectile == fireType ? " (the fire round)" : " (NOT the fire round)", (unsigned long long)mines,
            mines == deployerRef ? " (its mine deployer)" : " (NOT its deployer)");
    }
    uintptr_t row = hf->stratagem_row(stratagemType);
    uint32_t text[3] = {0, 0, 0};
    if (!row) hf->log(mod, "mission: its stratagem row is not readable (%s)", hf->last_log(mod));
    else if (hf->read(row + 0x28, text, 12) != 0) hf->log(mod, "mission: its stratagem row at %p is not readable", (void*)row);
    else hf->log(mod, "mission: its stratagem's text ids: name %08x, cased %08x, description %08x", text[0], text[1], text[2]);
    if (wd != NULL) hf->log(mod, "mission: its ammunition menu (function %u)%s", wd->weapon_function_left,
        wd->weapon_function_left == FUNCTION_PROGRAMMABLE_AMMO ? "" : ": NOT programmable ammunition");
    if (fire != NULL)
        hf->log(mod, "mission: the fire round bursts as explosion %u%s", fire->impact_explosion,
            fire->impact_explosion == G13_DETONATION ? " (the G-13's fire)" : fire->impact_explosion > 422u ? " (its own copy of the G-13's fire)" : " (NOT the fire yet: its package is still loading)");
}

int AddIncinerator(const HfApi* hf, HfMod* mod)
{
    /* the fire round: the GL-28's grenade bursting as the G-13 Incendiary Impact, on impact and at the end of its flight */
    HfProjectile round = {sizeof round};
    round.base = HF_PROJECTILE_GL28_BELTFED_GRENADE_LAUNCHER;
    round.name = NAME "fire_round";
    round.damage = PrDamage(hf, mod, &kRoundDamage);   /* (1.9.0) its own direct hit */
    fireType = hf->add_projectile(mod, &round);
    if (fireType == 0) return 1;
    /* references: HellForge writes them once the G-13's package (its fire's effects) is loaded */
    if (hf_set(mod, fireType, ProjectileSettings, impact_explosion, HF_U32(G13_DETONATION)) != 0) return 1;
    if (hf_set(mod, fireType, ProjectileSettings, expiry_explosion, HF_U32(G13_DETONATION)) != 0) return 1;
    /* (1.9.0) then the pack's own copy of the fire, once the library has registered it (private_rows.h) */
    int fire = PrBlast(NAME "fire_blast", G13_DETONATION, PrDamage(hf, mod, &kFireDamage), NULL);
    PrLinkProjectile(fire, fireType, 0, G13_DETONATION);
    PrLinkProjectile(fire, fireType, 1, G13_DETONATION);
    /* option 0's round (the shot is the deployer): the GL-28's grenade with no burst, in place of the arc round */
    HfProjectile quiet = {sizeof quiet};
    quiet.base = HF_PROJECTILE_GL28_BELTFED_GRENADE_LAUNCHER;
    quiet.name = NAME "mine_round";
    quietType = hf->add_projectile(mod, &quiet);
    if (quietType == 0) return 1;
    if (hf_set(mod, quietType, ProjectileSettings, impact_explosion, HF_U32(0)) != 0) return 1;
    if (hf_set(mod, quietType, ProjectileSettings, expiry_explosion, HF_U32(0)) != 0) return 1;

    mineRef = hf->register_entity(mod, &mine);
    if (!mineRef) return 1;
    if (INCINERATOR_OWN_MINE)
    {
        static const float kMineRadii[3] = {INCINERATOR_MINE_INNER, INCINERATOR_MINE_OUTER, 0.0f};   /* 0: the MD-I4's shockwave */
        mineBlast = PrBlast(NAME "mine_blast", MINE_BLAST, PrDamage(hf, mod, &kMineDamage), kMineRadii);
        PrLinkExplosive(mineBlast, mineRef);
    }
    deployerRef = hf->register_entity(mod, &deployer);
    if (!deployerRef) return 1;
    int n = 0;
    weaponSet[n++] = (HfSet){HF_FIELD(ProjectileWeapon, projectile), HF_U32(fireType)};
    weaponSet[n++] = (HfSet){HF_FIELD(ProjectileWeapon, weapon_function_projectile_type), HF_U32(quietType)};
    weaponSet[n++] = (HfSet){HF_FIELD(ProjectileWeapon, muzzle_flash), HF_U64(0)};
    weaponSet[n++] = (HfSet){HF_FIELD(WeaponData, weapon_function_left), HF_U32(FUNCTION_PROGRAMMABLE_AMMO)};
    weaponSet[n++] = (HfSet){HF_FIELD(WeaponMagazine, first_projectile), HF_U32(fireType)};
    weaponSet[n] = (HfSet){0};
    weaponRef = hf->register_entity(mod, &weapon);
    if (!weaponRef) return 1;
    rackSet[0] = (HfSet){HF_FIELD(HellpodRack, slot0_item), HF_U64(weaponRef)};
    rackSet[1] = (HfSet){0};
    HfRef rackRef = hf->register_entity(mod, &rack);
    PickupDiagNote(hf, mod, weaponRef, HF_ENTITY_GL52_DEESCALATOR, "GL-I4 weapon");
    PickupDiagNote(hf, mod, rackRef, GL52_RACK, "GL-I4 rack");
    if (!rackRef) return 1;

    static uint64_t payload[2];
    payload[0] = rackRef;
    payload[1] = SUPPORT_HELLPOD;
    static HfEditorEntity editor[3];
    editor[0] = (HfEditorEntity){weaponRef, HF_ENTITY_GL52_DEESCALATOR};
    editor[1] = (HfEditorEntity){rackRef, GL52_RACK};
    editor[2] = (HfEditorEntity){0};
    HfStratagem s = {sizeof s};
    s.base = HF_STRATAGEM_GL52_DEESCALATOR;
    s.name = NAME "incinerator";
    s.title = "Incinerator"; /* shown after its weapon's designation: GL-I4 Incinerator */
    s.description = kDescription;
    s.code = "DLRULD";
    s.icon = NAME "icons/incinerator";
    s.cooldown = INCINERATOR_COOLDOWN;
    s.payload = payload;
    s.payload_count = 2;
    s.flags = HF_TRAIT_SUPPORT_WEAPON | HF_TRAIT_HELLPOD | HF_TRAIT_EXPLOSIVE | HF_TRAIT_FIRE;
    s.editor_entities = editor;
    stratagemType = AddPackStratagem(hf, mod, &s, 12);
    if (stratagemType == 0) return 1;

    HoldPackage(PACKAGE_INCENDIARY_MINES);
    HoldPackage(PACKAGE_GL28);
    hf->on(mod, HF_EVENT_ENTITIES_READY, Deployer, NULL);
    hf->on(mod, HF_EVENT_PROJECTILES_READY, Rows, NULL);
    hf->subscribe(mod, HF_ON_MISSION_START, MissionStart, NULL, 0);
    hf->subscribe(mod, HF_ON_SPAWN, Spawned, NULL, 0);
    hf->subscribe(mod, HF_ON_MISSION_END, MissionEnd, NULL, 0);
    hf->log(mod, "GL-I4 Incinerator 1.11.0: stratagem %u, fire round %u, mine round %u", stratagemType, fireType, quietType);
    return 0;
}
