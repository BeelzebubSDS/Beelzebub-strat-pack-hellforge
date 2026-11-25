/* A/FLK-28 Flak Sentry (HellForge SDK 8): the A/MG-43 Machine Gun Sentry firing the EXO-55 Breakthrough's flak round.
 * Every shot bursts into a dense cone of 40 flak pellets, two shots a second, only at enemies within 20 m.
 *
 * A port of the HD2Runtime mod (FlakSentry 2.1.7). There, the sentry was a vanilla Machine Gun Sentry configured once it
 * landed, its pellets were found in flight every frame (by who fired them, or where they started) and pointed at the
 * game's damage row nearest 20 / 10, its rate was held down by rewriting the weapon's cooldown after every shot, and
 * its range was switched on the shared Machine Gun Sentry record while a call landed. Here every one of those is game
 * data of the Flak Sentry's own, set once when the game loads its data:
 *
 *   damage    a copy of the Breakthrough pellet's DamageInfo (188): 20 standard, 10 durable, AP 5 on the direct, slight
 *             and large angles, stagger 30. Its own row, so no other weapon's pellets change.
 *   round     a copy of the Breakthrough's flak round (ProjectileType 68: 40 pellets, its look, trails and flight) dealing
 *             the damage above. A Breakthrough exosuit in the same mission keeps its own flak.
 *   sentry    a copy of the A/MG-43 sentry with a record of its own in every component (own_all): it fires the round at
 *             120 rpm (its own rate, so nothing has to hold it down), 50 rounds (the magazine's pattern names the round
 *             in every slot: a sentry's magazine picks each shot's round), 250 mrad of spread, a 20 m targeting range, the
 *             Breakthrough's flak cannon sound, and a sand body (hellforge-data.json). A vanilla Machine Gun Sentry in
 *             the same mission is untouched: no range or turn speed is switched on a shared record any more.
 *   stratagem a copy of the A/MG-43's (its hellpod, beacon and defensive slot) delivering the new sentry, with the pack's
 *             code, cooldown, traits and icon.
 *
 * Tuning: the FLAK_* values below. HellForge builds the sources itself at the next session. */
#include <stdio.h>
#include "beelzebub.h"

#define FLAK_RPM 120.0f           /* shots a minute (the Machine Gun Sentry: 630) */
#define FLAK_AMMO 50u             /* rounds (at most 2047, the game's network limit for a turret) */
#define FLAK_RANGE 20.0f          /* metres: it engages only enemies this close (the Machine Gun Sentry: 75) */
#define FLAK_SPREAD 250.0f        /* mrad, full width (the Breakthrough: 200; the FLK-28 Flak Cannon: 400) */
#define FLAK_DAMAGE 20            /* per pellet, standard (the Breakthrough: 90) */
#define FLAK_DURABLE 10           /* per pellet, durable (the Breakthrough: 30) */
#define FLAK_AP 5u                /* direct, slight and large angle (the Breakthrough: 4) */
#define FLAK_STAGGER 30u          /* per pellet */
#define FLAK_SOUND 1              /* 1: the Breakthrough's flak cannon shot; 0: the Machine Gun Sentry's */
#define FLAK_COLOURED 1           /* 1: the sand body (hellforge-data.json); 0: the Machine Gun Sentry's colours */
#define FLAK_COOLDOWN 150.0f

#define BREAKTHROUGH_FLAK 68u                       /* the EXO-55 Breakthrough right gun's flak round */
#define BREAKTHROUGH_PELLET_DAMAGE 188u             /* its pellets' DamageInfo */
#define BREAKTHROUGH_GUN 0xDF51FE8D62F294BEull      /* the Breakthrough's right gun (its firing sounds) */
#define PACKAGE_BREAKTHROUGH 0x7DE417DB7552D9FCull  /* packages/generated/loadout/combat_walker_breacher */
#define NAME "giblett/flak_sentry/"

static const char kDescription[] = "An automated turret that fires flak shells. Each shot bursts into a dense cone of "
    "pellets that shreds anything within 20 meters. Users are advised not to stand in front of it.";

static const HfCopy sentryCopies[] = {
#if FLAK_SOUND
    HF_COPY_GROUP(BREAKTHROUGH_GUN, ProjectileWeapon, firing_sounds),
#endif
    {0}
};
static HfSet sentrySet[48];   /* filled once the round's type is known */
static HfEntityDef sentry = {
    .size = sizeof(HfEntityDef),
    .name = NAME "flak_sentry",
    .base = HF_ENTITY_AMG43_MACHINE_GUN_SENTRY,
#if FLAK_COLOURED
    .unit = NAME "models/body",
#endif
    .copy = sentryCopies,
    .set = sentrySet,
    .own_all = 1,
    .title = "Flak Sentry",
    .designation = "A/FLK-28",
    .description = kDescription,
};

static HfRef sentryRef;
static uint32_t roundType, damageId, stratagemType;
static int deployed;

/* The round and its damage are this mod's own rows: written directly once the lists exist. */
static void Rows(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    HfProjectileSettings* round = (HfProjectileSettings*)hf->projectile_row(roundType);
    HfDamageInfo* damage = (HfDamageInfo*)hf->damage_row(damageId);
    if (round == NULL || damage == NULL || round->type != roundType || damage->id != damageId)
    {
        hf->log(mod, "its round or damage row is not readable: the pellets keep the Breakthrough's damage");
        return;
    }
    damage->standard_damage = FLAK_DAMAGE;
    damage->durable_damage = FLAK_DURABLE;
    for (int lane = 0; lane < 3; lane++) damage->armor_penetration[lane] = FLAK_AP;
    damage->stagger = FLAK_STAGGER;
    hf->log(mod, "round %u: %u pellets of damage %u (%d standard, %d durable, AP %u/%u/%u/%u, stagger %u)", round->type,
        round->pellet_count, round->damage, damage->standard_damage, damage->durable_damage, damage->armor_penetration[0],
        damage->armor_penetration[1], damage->armor_penetration[2], damage->armor_penetration[3], damage->stagger);
}

static void MissionStart(HfMod* mod, const HfEventInfo* event, void* user)
{
    const HfApi* hf = HF_API(mod);
    const HfProjectileWeapon* pw = hf_record(mod, sentryRef, HfProjectileWeapon);
    const HfWeaponMagazine* mag = hf_record(mod, sentryRef, HfWeaponMagazine);
    const HfWeaponData* wd = hf_record(mod, sentryRef, HfWeaponData);
    const HfSensorEye* eye = hf_record(mod, sentryRef, HfSensorEye);
    deployed = 0;
    if (pw != NULL && mag != NULL && wd != NULL)
        hf->log(mod, "mission: the Flak Sentry fires round %u%s at %.0f rpm, %u rounds (first %u), spread %.0f mrad, range %.0f m, "
            "shot sound %08x", pw->projectile, pw->projectile == roundType ? " (the flak round)" : " (NOT the flak round yet)",
            (double)pw->fire_rate[1], mag->capacity, mag->first_projectile, (double)wd->horizontal_spread,
            eye != NULL ? (double)eye->range : -1.0, pw->fire_single_audio_event);
}

static void Spawned(HfMod* mod, const HfEventInfo* event, void* user)
{
    const HfSpawnEvent* spawn = (const HfSpawnEvent*)event;
    if (spawn->resource == sentryRef) HF_API(mod)->log(mod, "Flak Sentry %u is down (%d this mission)", spawn->entity, ++deployed);
}

int AddFlakSentry(const HfApi* hf, HfMod* mod)
{

    HfDamage damage = {sizeof damage};
    damage.base = BREAKTHROUGH_PELLET_DAMAGE;
    damage.name = NAME "flak_damage";
    damageId = hf->add_damage(mod, &damage);
    if (damageId == 0) return 1;
    HfProjectile round = {sizeof round};
    round.base = BREAKTHROUGH_FLAK;
    round.name = NAME "flak_round";
    round.damage = damageId;
    roundType = hf->add_projectile(mod, &round);
    if (roundType == 0) return 1;

    int n = 0;
    sentrySet[n++] = (HfSet){HF_FIELD(ProjectileWeapon, projectile), HF_U32(roundType)};
    for (int i = 0; i < 3; i++) sentrySet[n++] = (HfSet){HF_FIELD_AT(ProjectileWeapon, fire_rate, i), HF_F32(FLAK_RPM)};
    sentrySet[n++] = (HfSet){HF_FIELD(WeaponData, horizontal_spread), HF_F32(FLAK_SPREAD)};
    sentrySet[n++] = (HfSet){HF_FIELD(WeaponData, vertical_spread), HF_F32(FLAK_SPREAD)};
    sentrySet[n++] = (HfSet){HF_FIELD(SensorEye, range), HF_F32(FLAK_RANGE)};
    sentrySet[n++] = (HfSet){HF_FIELD(WeaponMagazine, capacity), HF_U32(FLAK_AMMO)};
    sentrySet[n++] = (HfSet){HF_FIELD(WeaponMagazine, first_projectile), HF_U32(roundType)};
    for (int i = 0; i < 32; i++) sentrySet[n++] = (HfSet){HF_FIELD_AT(WeaponMagazine, pattern, i), HF_U32(roundType)};
    sentrySet[n] = (HfSet){0};
    sentryRef = hf->register_entity(mod, &sentry);
    if (!sentryRef) return 1;

    static uint64_t payload[2];
    payload[0] = sentryRef;
    payload[1] = SUPPORT_HELLPOD;
    HfStratagem s = {sizeof s};
    s.base = HF_STRATAGEM_AMG43_MACHINE_GUN_SENTRY;
    s.name = NAME "flak_sentry";
    s.title = "Flak Sentry"; /* shown after its sentry's designation: A/FLK-28 Flak Sentry */
    s.description = kDescription;
    s.code = "DURDUD";
    s.icon = NAME "icons/flak_sentry";
    s.cooldown = FLAK_COOLDOWN;
    s.payload = payload;
    s.payload_count = 2;
    s.flags = HF_TRAIT_HELLPOD | HF_TRAIT_SENTRY | HF_TRAIT_ARMOR_PIERCING | HF_TRAIT_CROWD_CONTROL;
    stratagemType = AddPackStratagem(hf, mod, &s, 20);
    if (stratagemType == 0) return 1;

    HoldPackage(PACKAGE_BREAKTHROUGH); /* the pellets' effects and the flak sound's bank (beelzebub.c) */
    hf->on(mod, HF_EVENT_PROJECTILES_READY, Rows, NULL);
    hf->subscribe(mod, HF_ON_MISSION_START, MissionStart, NULL, 0);
    hf->subscribe(mod, HF_ON_SPAWN, Spawned, NULL, 0);
    hf->log(mod, "A/FLK-28 Flak Sentry 3.0.0: stratagem %u, round %u, damage %u", stratagemType, roundType, damageId);
    return 0;
}
