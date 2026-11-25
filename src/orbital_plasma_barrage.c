/* Orbital Plasma Barrage (HellForge SDK 8): a rapid-fire Orbital 120mm HE Barrage, every shell bursting as one PLAS-45
 * Epoch full-charge plasma blast. A sibling of the Orbital Arc Barrage and a sidegrade to the 120mm: about its damage a
 * second, spread evenly over the area, weaker per hit and at destruction.
 *
 * A port of the HD2Runtime mod (OrbitalPlasmaBarrage 0.3.2), working the same way:
 *
 *   shells    copies of the 120mm's shells (194, 137, 137) bursting as the Epoch's full-charge blast (explosion 407:
 *             3 / 4 / 5 m, demolition 30, stagger 35, push 30). The Epoch's package (its blast's effect) is held for the
 *             session, so nobody needs to bring an Epoch.
 *   barrage   a copy of the 120mm barrage's bombardment (0x2D3BD00B1ED411B1) with every record its own, firing the
 *             plasma shells in rapid fire: 6 salvos of 15 shells, 0.1 s apart (the 120mm: 5 of 3, 0.75 s): 90 blasts.
 *             Its own pattern, so the vanilla 120mm and the Orbital Arc Barrage never change (the HD2Runtime version
 *             had to switch the 120mm's own row around each call).
 *   damage    (1.9.0) with the Explosives Library: the blast is an explosion of the pack's own, a copy of the Epoch's
 *             (407) dealing a damage row of its own (900 / 900, AP 5, the rest the Epoch's), so a real Epoch is never
 *             changed. Its editor page is the Orbital 380mm HE Barrage's (the 120mm's is the Arc Barrage's): the blast
 *             stands for the 380mm's blast there (row 444), the shells' direct hit for its hit (263).
 *             Without the library (1.8.x): explosion 407's damage row (61) is the Epoch's own, so it is raised only while a
 *             barrage fires (from its call or spawn until PLASMA_WINDOW s after), then it goes back.
 *   stratagem a copy of the 120mm's (its beacon, ship and 5 s call-in) delivering the barrage: code RRDLRR, cooldown
 *             180 s. Its own beacon: it no longer shares one with the Arc Barrage, so both can be picked together.
 *
 * Tuning: the PLASMA_* values below. */
#include <stdio.h>
#include "beelzebub.h"
#include "private_rows.h"

#define PLASMA_SALVOS 6u
#define PLASMA_SHELLS_PER_SALVO 15u
#define PLASMA_SHELL_INTERVAL 0.1f   /* s between shells in a salvo */
#define PLASMA_DAMAGE 900            /* standard and durable, while a barrage fires (0: the Epoch's own 800) */
#define PLASMA_AP 5u
#define PLASMA_WINDOW 30.0f          /* s the blast stays raised after the last barrage spawned or call */
#define PLASMA_COOLDOWN 180.0f

#define BARRAGE_120MM 0x2D3BD00B1ED411B1ull
#define BARRAGE_380MM 0xEF66B417EDC3B1D6ull   /* (1.9.0) the 380mm's bombardment: the editor page's entity */
#define SHELL_120MM_A 194u
#define SHELL_120MM_B 137u
#define EPOCH_BLAST 407u             /* support_weapon/plas45_epoch/charge_2_expiry: the full-charge blast */
#define EPOCH_BLAST_DAMAGE 61u       /* its damage row */
#define PACKAGE_EPOCH 0xA7B23B55209766AEull   /* the PLAS-45 Epoch's call-in package: the blast's effect and sound */
#define NAME "giblett/orbital_plasma_barrage/"

static const char kDescription[] = "A rapid-fire barrage of superheated plasma charges fired from orbit. Every shell "
    "bursts in a searing plasma blast, blanketing the target area evenly.";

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
static int plasmaBlast;   /* (1.9.0) the pack's own Epoch blast (0 without the library) */

static void TuneBlast(HfDamageInfo* d)
{
    if (PLASMA_DAMAGE > 0) d->standard_damage = d->durable_damage = PLASMA_DAMAGE;
    for (int i = 0; i < 3; i++) d->armor_penetration[i] = PLASMA_AP;
}
static const PrDamageDef kBlastDamage = {NAME "plasma_blast_damage", 444u, .donor_damage = EPOCH_BLAST_DAMAGE, .tune = TuneBlast};
static const PrDamageDef kShellDamage = {NAME "shell_damage", 263u, .donor_projectile = SHELL_120MM_A};
static float now, until, lastCall = -100.0f;
static int active;

static uint32_t Shell(const HfApi* hf, HfMod* mod, uint32_t base, const char* name, uint32_t damage)
{
    HfProjectile p = {sizeof p};
    p.base = base;
    p.name = name;
    p.damage = damage;   /* (1.9.0) the pack's own direct hit */
    uint32_t type = hf->add_projectile(mod, &p);
    if (type && hf_set(mod, type, ProjectileSettings, impact_explosion, HF_U32(EPOCH_BLAST)) != 0) return 0;
    return type;
}

static void Blast(HfMod* mod, int on)
{
    const HfApi* hf = HF_API(mod);
    if (PLASMA_DAMAGE <= 0) return;
    static int shared;
    if (on && PrBlastId(plasmaBlast)) return;   /* its own blast: nothing shared to change */
    if (!on && !shared) return;
    shared = on;
    if (on)
    {
        int refused = 0;
        refused += !hf_live(mod, EPOCH_BLAST_DAMAGE, DamageInfo, standard_damage, HF_I32(PLASMA_DAMAGE), HF_LIVE_SHARED);
        refused += !hf_live(mod, EPOCH_BLAST_DAMAGE, DamageInfo, durable_damage, HF_I32(PLASMA_DAMAGE), HF_LIVE_SHARED);
        for (int i = 0; i < 3; i++)
            refused += !hf_live_field_(mod, EPOCH_BLAST_DAMAGE, HF_LITERAL(HfField) HF_FIELD_AT(DamageInfo, armor_penetration, i), HF_LITERAL(HfValue) HF_U32(PLASMA_AP), HF_LIVE_SHARED);
        hf->log(mod, "damage: the Epoch blast does %d / %d, AP %u while the barrage fires (%d refused)", PLASMA_DAMAGE,
            PLASMA_DAMAGE, PLASMA_AP, refused);
        return;
    }
    static const HfField fields[] = {HF_FIELD(DamageInfo, standard_damage), HF_FIELD(DamageInfo, durable_damage),
        HF_FIELD_AT(DamageInfo, armor_penetration, 0), HF_FIELD_AT(DamageInfo, armor_penetration, 1),
        HF_FIELD_AT(DamageInfo, armor_penetration, 2)};
    for (size_t i = 0; i < sizeof fields / sizeof fields[0]; i++) hf->set_live(mod, EPOCH_BLAST_DAMAGE, &fields[i], NULL, HF_LIVE_SHARED);
    hf->log(mod, "damage: the Epoch blast is its own again");
}

static void Start(HfMod* mod)
{
    until = now + PLASMA_WINDOW;
    if (!active) { active = 1; Blast(mod, 1); }
}

static void Tick(HfMod* mod, float dt, void* user)
{
    now += dt;
    if (active && now >= until) { active = 0; Blast(mod, 0); }
}

/* A barrage of this stratagem spawned on this machine: this player's call or a teammate's (the same entity everywhere). */
static void Spawned(HfMod* mod, const HfEventInfo* event, void* user)
{
    if (((const HfSpawnEvent*)event)->resource != barrageRef) return;
    if (now - lastCall > 15.0f) HF_API(mod)->log(mod, "a teammate's Orbital Plasma Barrage");
    Start(mod);
}

static void Called(HfMod* mod, const HfEventInfo* event, void* user)
{
    if (((const HfStratagemEvent*)event)->type != stratagemType) return;
    lastCall = now;
    until = now + 15.0f + PLASMA_WINDOW;   /* the beacon's flight and 5 s call-in, then the barrage */
    if (!active) { active = 1; Blast(mod, 1); }
}

static void MissionEnd(HfMod* mod, const HfEventInfo* event, void* user)
{
    if (active) { active = 0; Blast(mod, 0); }
}

int AddOrbitalPlasmaBarrage(const HfApi* hf, HfMod* mod)
{
    uint32_t shellDamage = PrDamage(hf, mod, &kShellDamage);
    uint32_t shellA = Shell(hf, mod, SHELL_120MM_A, NAME "plasma_shell", shellDamage);
    uint32_t shellB = Shell(hf, mod, SHELL_120MM_B, NAME "plasma_shell_b", shellDamage);
    if (!shellA || !shellB) return 1;
    plasmaBlast = PrBlast(NAME "plasma_blast", EPOCH_BLAST, PrDamage(hf, mod, &kBlastDamage), NULL);
    PrLinkProjectile(plasmaBlast, shellA, 0, EPOCH_BLAST);
    PrLinkProjectile(plasmaBlast, shellB, 0, EPOCH_BLAST);

    const uint32_t order[3] = {shellA, shellB, shellB};   /* the 120mm's 194, 137, 137 */
    int n = 0;
    for (int i = 0; i < 3; i++) barrageSet[n++] = (HfSet){HF_FIELD_AT(Bombardment, shells, i), HF_U32(order[i])};
    barrageSet[n++] = (HfSet){HF_FIELD(Bombardment, salvos), HF_U32(PLASMA_SALVOS)};
    barrageSet[n++] = (HfSet){HF_FIELD(Bombardment, shells_per_salvo), HF_U32(PLASMA_SHELLS_PER_SALVO)};
    barrageSet[n++] = (HfSet){HF_FIELD(Bombardment, shell_interval), HF_F32(PLASMA_SHELL_INTERVAL)};
    barrageSet[n] = (HfSet){0};
    barrageRef = hf->register_entity(mod, &barrage);
    if (!barrageRef) return 1;

    static uint64_t payload[1];
    payload[0] = barrageRef;
    HfStratagem s = {sizeof s};
    s.base = HF_STRATAGEM_ORBITAL_120MM_BARRAGE;
    s.name = NAME "orbital_plasma_barrage";
    s.title = "Orbital Plasma Barrage";
    s.description = kDescription;
    s.code = "RRDLRR";
    s.icon = NAME "icons/orbital_plasma_barrage";
    s.cooldown = PLASMA_COOLDOWN;
    s.payload = payload;
    s.payload_count = 1;
    s.flags = HF_TRAIT_ORBITAL | HF_TRAIT_EXPLOSIVE;
    /* (1.9.0) the 380mm's editor page: the 120mm's is the Arc Barrage's, and each page's rows can point at one stratagem's */
    static HfEditorEntity editor[2];
    editor[0] = (HfEditorEntity){barrageRef, BARRAGE_380MM};
    editor[1] = (HfEditorEntity){0};
    s.editor_like = HF_STRATAGEM_ORBITAL_380MM_BARRAGE;
    s.editor_entities = editor;
    stratagemType = AddPackStratagem(hf, mod, &s, 2);
    if (stratagemType == 0) return 1;

    if (!PackFrame(hf, mod, Tick, NULL)) hf->log(mod, "damage: no game-thread update: the blast keeps the Epoch's own damage");
    else
    {
        hf->subscribe(mod, HF_ON_SPAWN, Spawned, NULL, 0);
        hf->subscribe(mod, HF_ON_STRATAGEM, Called, NULL, 0);
        hf->subscribe(mod, HF_ON_MISSION_END, MissionEnd, NULL, 0);
    }
    HoldPackage(PACKAGE_EPOCH);
    hf->log(mod, "Orbital Plasma Barrage 1.1.0: stratagem %u, plasma shells %u %u, %u x %u shells, %.2f s apart", stratagemType,
        shellA, shellB, PLASMA_SALVOS, PLASMA_SHELLS_PER_SALVO, PLASMA_SHELL_INTERVAL);
    return 0;
}
