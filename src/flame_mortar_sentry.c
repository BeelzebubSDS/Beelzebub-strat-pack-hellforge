/* A/FM-17 Flame Mortar Sentry (HellForge SDK 8): the A/GM-17 Gas Mortar Sentry firing incendiary shells. Each shell
 * bursts as the G-13 Incendiary Impact's detonation, setting everything around it alight, instead of a gas cloud.
 *
 * A port of the HD2Runtime mod (FlameMortarSentry 1.3.1). There, every 0.1 s the mod found the gas mortar shells a Flame
 * Mortar had fired (by the entity that fired them, else by where they started) and changed each one's impact explosion,
 * so a vanilla Gas Mortar standing within a few metres could have its shells taken too, and the G-13's blast was set to
 * 100 for every G-13 while the stratagem was selected. Here the Flame Mortar fires a shell type of its own:
 *
 *   shell     a copy of the Gas Mortar's shell (ProjectileType 342: its flight, look and direct hit) whose impact
 *             explosion is the G-13 Incendiary Impact's detonation (explosion 69: a fire blast and burning). Set once as
 *             game data; HellForge loads the G-13's package for it. No shell is matched or changed in flight, so a
 *             vanilla Gas Mortar Sentry in the same mission always keeps its gas.
 *   sentry    a copy of the A/GM-17 with a record of its own in every component (own_all): it fires the shell (its
 *             magazine's pattern names it in every slot), 24 shells at 120 a minute, and a dark red and orange body
 *             (hellforge-data.json). A vanilla Gas Mortar keeps its green.
 *   stratagem a copy of the A/GM-17's (its hellpod, beacon, cooldown and defensive slot) delivering the new sentry.
 *
 * (1.9.0) With the Explosives Library the blast is an explosion of the pack's own, a copy of the G-13's detonation dealing
 * a damage row of its own (the G-13's values to start, so 150, not the HD2Runtime mod's 100: set it on the editor page,
 * where it stands for the Gas Mortar's blast, row 448), and the shell's direct hit is a row of its own too (row 32 on
 * the page). A thrown G-13 never changes. Without the library the blast is the G-13's own detonation; FLAME_SHARED_BLAST
 * 1 then restores the 1.x behaviour for the whole session: the G-13 grenade also does 100.
 *
 * The colour: the game puts the Gas Mortar's khaki on its model while it runs, over any model its entity names, so
 * as in 1.1.0-1.3.1 each Flame Mortar is repainted after it lands: its own dark red and orange copy of the khaki colour
 * table, bound to that sentry's materials only (flame_colour.c). A vanilla Gas Mortar keeps its khaki.
 *
 * Tuning: the FLAME_* values below. */
#include <stdio.h>
#include "beelzebub.h"
#include "private_rows.h"

#define FLAME_RPM 120.0f          /* shells a minute (the Gas Mortar: 80) */
#define FLAME_AMMO 24u            /* shells (the Gas Mortar: 16) */
#define FLAME_SHARED_BLAST 0      /* 1: the G-13 detonation's damage 100 for the session (every G-13 too); 0: its own 150 */
#define FLAME_BLAST 100
#define FLAME_COLOURED 1          /* 1: the dark red and orange body (hellforge-data.json; see "the colour" above); 0: the Gas Mortar's */
#define FLAME_COOLDOWN 180.0f

#define GAS_MORTAR_SHELL HF_PROJECTILE_AGM17_GAS_MORTAR_SENTRY  /* 342 */
#define G13_DETONATION 69u                         /* throwable/g13_incendiary_impact/detonation */
#define G13_DETONATION_DAMAGE 340u                 /* its DamageInfo (shared with every G-13) */
#define NAME "giblett/flame_mortar_sentry/"

static const char kDescription[] = "An automated turret that fires incendiary shells. Each round bursts into a blaze that "
    "spreads to anything nearby. Users are advised to keep a safe distance from the resulting conflagration.";

static HfSet sentrySet[40];
static HfEntityDef sentry = {
    .size = sizeof(HfEntityDef),
    .name = NAME "flame_mortar_sentry",
    .base = HF_ENTITY_AGM17_GAS_MORTAR_SENTRY,
    .set = sentrySet,
    .own_all = 1,
    .title = "Flame Mortar Sentry",
    .designation = "A/FM-17",
    .description = kDescription,
};

static HfRef sentryRef;
static uint32_t shellType, stratagemType;
static const PrDamageDef kShellDamage = {NAME "shell_damage", 32u, .donor_projectile = GAS_MORTAR_SHELL};
static const PrDamageDef kBlastDamage = {NAME "fire_blast_damage", 448u, .donor_explosion = G13_DETONATION};

#if FLAME_SHARED_BLAST
static void Rows(HfMod* mod, HfEvent event, void* user)
{
    HfLiveValue now;
    if (HF_API(mod)->get_live(mod, G13_DETONATION_DAMAGE, &HF_LITERAL(HfField) HF_FIELD(DamageInfo, standard_damage), &now) == 0) return;
    hf_live(mod, G13_DETONATION_DAMAGE, DamageInfo, standard_damage, HF_I32(FLAME_BLAST), HF_LIVE_SHARED);
    hf_live(mod, G13_DETONATION_DAMAGE, DamageInfo, durable_damage, HF_I32(FLAME_BLAST), HF_LIVE_SHARED);
    HF_API(mod)->log(mod, "the G-13 detonation deals %d (was %.0f) for this session: every G-13 too", FLAME_BLAST, now.now.number);
}
#endif



static void MissionStart(HfMod* mod, const HfEventInfo* event, void* user)
{
    const HfApi* hf = HF_API(mod);
    const HfProjectileWeapon* pw = hf_record(mod, sentryRef, HfProjectileWeapon);
    const HfWeaponMagazine* mag = hf_record(mod, sentryRef, HfWeaponMagazine);
    const HfProjectileSettings* shell = (const HfProjectileSettings*)hf->projectile_row(shellType);
    if (pw != NULL && mag != NULL)
        hf->log(mod, "mission: the Flame Mortar fires shell %u%s at %.0f a minute, %u shells (first %u)", pw->projectile,
            pw->projectile == shellType ? " (its fire shell)" : " (NOT its fire shell)", (double)pw->fire_rate[1], mag->capacity,
            mag->first_projectile);
    if (shell != NULL)
        hf->log(mod, "mission: shell %u bursts as explosion %u%s", shell->type, shell->impact_explosion,
            shell->impact_explosion == G13_DETONATION ? " (the G-13's fire)" : shell->impact_explosion > 422u ? " (its own copy of the G-13's fire)" : " (NOT the fire yet: its package is still loading)");
}

int AddFlameMortarSentry(const HfApi* hf, HfMod* mod)
{

    HfProjectile shell = {sizeof shell};
    shell.base = GAS_MORTAR_SHELL;
    shell.name = NAME "fire_shell";
    shell.damage = PrDamage(hf, mod, &kShellDamage);   /* (1.9.0) its own direct hit */
    shellType = hf->add_projectile(mod, &shell);
    if (shellType == 0) return 1;
    /* a reference: HellForge writes it once the G-13's package (its fire's effects) is loaded */
    if (hf_set(mod, shellType, ProjectileSettings, impact_explosion, HF_U32(G13_DETONATION)) != 0) return 1;
    /* (1.9.0) then the pack's own copy of it, once the library has registered it (private_rows.h) */
    PrLinkProjectile(PrBlast(NAME "fire_blast", G13_DETONATION, PrDamage(hf, mod, &kBlastDamage), NULL), shellType, 0, G13_DETONATION);

    int n = 0;
    sentrySet[n++] = (HfSet){HF_FIELD(ProjectileWeapon, projectile), HF_U32(shellType)};
    sentrySet[n++] = (HfSet){HF_FIELD_AT(ProjectileWeapon, fire_rate, 1), HF_F32(FLAME_RPM)};
    sentrySet[n++] = (HfSet){HF_FIELD(WeaponMagazine, capacity), HF_U32(FLAME_AMMO)};
    sentrySet[n++] = (HfSet){HF_FIELD(WeaponMagazine, first_projectile), HF_U32(shellType)};
    for (int i = 0; i < 32; i++) sentrySet[n++] = (HfSet){HF_FIELD_AT(WeaponMagazine, pattern, i), HF_U32(shellType)};
    sentrySet[n] = (HfSet){0};
    sentryRef = hf->register_entity(mod, &sentry);
    if (!sentryRef) return 1;

    static uint64_t payload[2];
    payload[0] = sentryRef;
    payload[1] = SUPPORT_HELLPOD;
    HfStratagem s = {sizeof s};
    s.base = HF_STRATAGEM_AGM17_GAS_MORTAR_SENTRY;
    s.name = NAME "flame_mortar_sentry";
    s.title = "Flame Mortar Sentry"; /* shown after its sentry's designation: A/FM-17 Flame Mortar Sentry */
    s.description = kDescription;
    s.code = "DURUU";
    s.icon = NAME "icons/flame_mortar_sentry";
    s.cooldown = FLAME_COOLDOWN;
    s.payload = payload;
    s.payload_count = 2;
    s.flags = HF_TRAIT_HELLPOD | HF_TRAIT_SENTRY | HF_TRAIT_EXPLOSIVE | HF_TRAIT_FIRE;
    stratagemType = AddPackStratagem(hf, mod, &s, 22);
    if (stratagemType == 0) return 1;

#if FLAME_SHARED_BLAST
    hf->on(mod, HF_EVENT_PROJECTILES_READY, Rows, NULL);
#endif
#if FLAME_COLOURED
    FlameColourInit(hf, mod, sentryRef, NAME "models/body/lut");
#endif
    hf->subscribe(mod, HF_ON_MISSION_START, MissionStart, NULL, 0);
    hf->log(mod, "A/FM-17 Flame Mortar Sentry 2.1.0: stratagem %u, shell %u", stratagemType, shellType);
    return 0;
}
