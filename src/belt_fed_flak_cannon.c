/* FLK-28 Belt-Fed Flak Cannon (HellForge SDK 8): the GL-28 Belt-Fed Grenade Launcher firing the EXO-55 Breakthrough's
 * own flak round, with fewer, lighter pellets. Every shot bursts into a wide cone of flak.
 *
 * A port of the HD2Runtime mod (BeltFedFlakCannon 1.6.0). There, the vanilla GL-28 was switched into the Flak Cannon
 * at run time while a player had it selected. Here it is game data of its own, so nothing is switched and the vanilla
 * GL-28 is never changed: both can be in the same loadout, the same lobby, the same mission.
 *
 *   damage    a copy of the GL-28 grenade's DamageInfo (30) dealing 40 standard / 20 durable per pellet, AP 5 on the
 *             direct, slight and large angles, demolition 10, stagger 30, push 8.
 *   round     a copy of the Breakthrough's flak round (ProjectileType 68: its pellets' look, trails, speed, flight and
 *             impacts; no grenade unit, blast or rubble) firing 10 pellets instead of 40 and dealing the damage above.
 *             Its effects and the flak cannon's sound bank load with the Breakthrough's package, held for the session.
 *   weapon    a copy of the GL-28 (own_all: it shares no record with it) firing the round with 400 mrad of spread
 *             (+-11.5 degrees; the GL-28 has 4), the Breakthrough's flak cannon shot (sound event 0x3B1A92BE at
 *             ProjectileWeapon +0x104), its own name and the yellow model (hellforge-data.json).
 *   backpack  a copy of the GL-28's backpack holding 200 rounds, delivered full, 100 per resupply (the GL-28: 120 / 60),
 *             in yellow, named "FLK-28 Belt-Fed Flak Cannon Backpack". It keeps the GL-28 backpack's linked-ammo tag,
 *             so the weapon copy feeds from it as the GL-28 feeds from its own.
 *   rack      a copy of the GL-28's hellpod rack (weapon_rack_belt_fed_grenade_launcher) with the weapon in slot 0 and
 *             the backpack in slot 1.
 *   stratagem a copy of the GL-28's (its beacon, hellpod, cooldown and supply slot) delivering the rack, with its own
 *             name, icon and code: down, left, up, left, up, down (the GL-28's with its last input flipped).
 *
 * Settings (1.5.0, flak_options.c): the model (yellow or the GL-28's own), armour penetration (AP 5 / AP 4), spread
 * (400 / 300 / 500 mrad) and damage (40 / 45 / 35 a pellet) are rows of Universal Mod Menu (ESC > OPTIONS > MODS >
 * Beelzebub's Strat Pack) and keys of mods\beelzebubs-strat-pack.ini, as the HD2Runtime mod's
 * mod manager options were. Damage and AP apply at once (the round's own damage row), spread to the next Flak Cannon
 * called in (its own WeaponData record), the model at the next game start (the unit records are set when registered).
 * 1.5.2: with the HellForge Editor installed only the model is a setting; the editor's FLK-28 page owns AP, spread and
 * damage (the file's values for them are not used).
 *
 * Tuning: the FLAK_* values below (the settings' defaults are the first of each). Rebuild happens by itself at the next
 * session (docs/mods.md "Source mods"). */
#include <stdio.h>
#include "beelzebub.h"

#define FLAK_PELLETS 10u          /* pellets per shot (the Breakthrough: 40) */
#define FLAK_DAMAGE 40            /* per pellet, standard damage (the Breakthrough: 90) */
#define FLAK_DURABLE 20           /* per pellet, durable damage (the Breakthrough: 30) */
#define FLAK_AP 5u                /* direct, slight and large angle (GL-28: 4; Maxigun: 3; anti-tank: 6) */
#define FLAK_DEMOLITION 10u
#define FLAK_STAGGER 30u          /* per pellet (the GL-28 grenade's own 30) */
#define FLAK_PUSH 8u
#define FLAK_SPREAD 400.0f        /* mrad, the cone's full width: +-11.5 degrees (the Breakthrough: 200; GL-28: 4) */
#define FLAK_SOUND 1              /* the Breakthrough's flak cannon shot (0: the GL-28's own) */
#define FLAK_CAPACITY 200u        /* rounds the backpack holds (the GL-28: 120; at most 1023, the network limit) */
#define FLAK_START 200            /* rounds it is delivered with (the GL-28: 120) */
#define FLAK_REFILL 100u          /* rounds a supply pickup gives (the GL-28: 60; an ammo box about half) */
#define FLAK_COOLDOWN 0.0f        /* seconds; 0 keeps the GL-28's */

/* Vanilla resources (build 25480438; HD2Runtime 0.40.1 research, carrier_pod_items / references). */
#define GL28_DAMAGE 30u                        /* the GL-28 grenade's direct-hit DamageInfo */
#define BREAKTHROUGH_FLAK 68u                  /* the EXO-55 Breakthrough right gun's flak round (no SDK constant yet) */
#define GL28_RACK 0xB7791DA91F13488Cull        /* weapon_rack_belt_fed_grenade_launcher: slot 0 weapon, slot 1 backpack */
#define PACKAGE_GL28 0xF24CFA612428175Bull     /* the GL-28's loadout package (its archive holds the yellow models) */
#define PACKAGE_BREAKTHROUGH 0x7DE417DB7552D9FCull /* packages/generated/loadout/combat_walker_breacher: flak effects, sound */
#define FLAK_SHOT_EVENT 0x3B1A92BEu            /* the Breakthrough flak cannon's shot (the GL-28's: 0x10F9FC50) */

#define NAME "giblett/belt_fed_flak_cannon/"

/* The settings' values, by choice (g_flak, flak_options.c): the first of each is the default (the 1.4.x values). */
static const uint32_t kAp[] = {5u, 4u};
static const float kSpread[] = {FLAK_SPREAD, 300.0f, 500.0f};
static const int32_t kDamage[][2] = {{FLAK_DAMAGE, FLAK_DURABLE}, {45, 23}, {35, 18}};

static const char kDescription[] = "A belt-fed cannon firing flak shells: each shot bursts into a cone of pellets that "
    "shreds infantry and cracks medium armour. Hazardous to Helldivers in front of the muzzle.";

static HfSet weaponSet[8];   /* filled once the round's type is known */
static HfEntityDef weapon = {
    .size = sizeof(HfEntityDef),
    .name = NAME "flak_cannon",
    .base = HF_ENTITY_GL28_BELTFED_GRENADE_LAUNCHER,
    /* .unit: NAME "models/flak_cannon" with the yellow model setting (set before it is registered) */
    .own_all = 1,
    .set = weaponSet,
    .title = "Belt-Fed Flak Cannon",
    .designation = "FLK-28",
    .description = kDescription,
};

static const HfSet backpackSet[] = {
    {HF_FIELD(Deposit, capacity), HF_U32(FLAK_CAPACITY)},
    {HF_FIELD(Deposit, start_amount), HF_I32(FLAK_START)},
    {HF_FIELD(Deposit, refill_amount), HF_U32(FLAK_REFILL)},
    {0}
};
static HfEntityDef backpack = {
    .size = sizeof(HfEntityDef),
    .name = NAME "flak_backpack",
    .base = HF_ENTITY_BELTFED_GRENADE_LAUNCHER_BACKPACK,
    /* .unit: NAME "models/flak_backpack" with the yellow model setting */
    .own_all = 1,
    .set = backpackSet,
    .title = "FLK-28 Belt-Fed Flak Cannon Backpack",
    .description = "Holds the belt of flak shells the FLK-28 Belt-Fed Flak Cannon fires.",
};

static HfSet rackSet[3];
static HfEntityDef rack = {
    .size = sizeof(HfEntityDef),
    .name = NAME "flak_rack",
    .base = GL28_RACK,
    .own_all = 1,
    .set = rackSet,
};

static HfRef weaponRef, backpackRef;
static uint32_t roundType, damageId, stratagemType;

/* The round and its damage are this mod's own rows (add_projectile / add_damage), so they are written directly once the
 * game's lists have loaded (docs/mods.md "Table rows"), as soon as they exist, rather than queued: 2.0.0 queued them and
 * they stayed "waiting for their tables". Only this mod's rows are written; no vanilla row is touched. */
static void Rows(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    HfProjectileSettings* round = (HfProjectileSettings*)hf->projectile_row(roundType);
    HfDamageInfo* damage = (HfDamageInfo*)hf->damage_row(damageId);
    if (round == NULL || damage == NULL || round->type != roundType || damage->id != damageId)
    {
        hf->log(mod, "FLK-28: its round or damage row is not readable: the round keeps the Breakthrough's values");
        return;
    }
    round->pellet_count = FLAK_PELLETS;
    damage->standard_damage = kDamage[g_flak.damage][0];
    damage->durable_damage = kDamage[g_flak.damage][1];
    for (int lane = 0; lane < 3; lane++) damage->armor_penetration[lane] = kAp[g_flak.ap];
    damage->demolition = FLAK_DEMOLITION;
    damage->stagger = FLAK_STAGGER;
    damage->push_force = FLAK_PUSH;
    hf->log(mod, "FLK-28 round %u: %u pellets of damage %u (%d standard, %d durable, AP %u/%u/%u/%u, stagger %u, push %u)",
        round->type, round->pellet_count, round->damage, damage->standard_damage, damage->durable_damage,
        damage->armor_penetration[0], damage->armor_penetration[1], damage->armor_penetration[2], damage->armor_penetration[3],
        damage->stagger, damage->push_force);
}

/* At each mission start: what the weapon and backpack actually hold (the round swap waits for the Breakthrough's
 * package, so the entity-data log is too early to show it). */
static void MissionStart(HfMod* mod, const HfEventInfo* event, void* user)
{
    const HfApi* hf = HF_API(mod);
    const HfProjectileWeapon* pw = hf_record(mod, weaponRef, HfProjectileWeapon);
    const HfWeaponData* wd = hf_record(mod, weaponRef, HfWeaponData);
    const HfDeposit* deposit = hf_record(mod, backpackRef, HfDeposit);
    const HfProjectileSettings* round = (const HfProjectileSettings*)hf->projectile_row(roundType);
    if (pw != NULL && wd != NULL)
        hf->log(mod, "mission: the FLK-28 fires round %u%s at %.0f rpm, spread %.0f mrad, shot sound %08x", pw->projectile,
            pw->projectile == roundType ? " (the flak round)" : " (NOT the flak round yet)", (double)pw->fire_rate[1],
            (double)wd->horizontal_spread, pw->fire_single_audio_event);
    if (round != NULL) hf->log(mod, "mission: the flak round has %u pellets", round->pellet_count);
    if (deposit != NULL)
        hf->log(mod, "mission: the backpack holds %u rounds, %d at call-in, %u per resupply", deposit->capacity,
            deposit->start_amount, deposit->refill_amount);
}

/* A setting changed in the menu (flak_options.c): applied to this mod's own records as far as the game allows now. */
void FlakSettingChanged(HfMod* mod, int row)
{
    const HfApi* hf = HF_API(mod);
    int r1 = 1, r2 = 1;
    switch (row)
    {
    case 0:
        hf->log(mod, "settings: the %s model from the next game start", g_flak.model ? "GL-28's own" : "yellow");
        break;
    case 1:
        for (int lane = 0; lane < 3; lane++)
            r1 &= hf_live_field_(mod, damageId, HF_LITERAL(HfField) HF_FIELD_AT(DamageInfo, armor_penetration, lane), HF_LITERAL(HfValue) HF_U32(kAp[g_flak.ap]), 0) != 0;
        hf->log(mod, "settings: AP %u%s", kAp[g_flak.ap], r1 ? " (the next hit)" : " refused now (the log above says why); from the next game start");
        break;
    case 2:
        r1 = hf_live(mod, weaponRef, WeaponData, horizontal_spread, HF_F32(kSpread[g_flak.spread]), 0) != 0;
        r2 = hf_live(mod, weaponRef, WeaponData, vertical_spread, HF_F32(kSpread[g_flak.spread]), 0) != 0;
        hf->log(mod, "settings: spread %.0f mrad%s", (double)kSpread[g_flak.spread],
            r1 && r2 ? " (the next Flak Cannon called in)" : " refused now (the log above says why); from the next game start");
        break;
    case 3:
        r1 = hf_live(mod, damageId, DamageInfo, standard_damage, HF_I32(kDamage[g_flak.damage][0]), 0) != 0;
        r2 = hf_live(mod, damageId, DamageInfo, durable_damage, HF_I32(kDamage[g_flak.damage][1]), 0) != 0;
        hf->log(mod, "settings: damage %d / %d a pellet%s", kDamage[g_flak.damage][0], kDamage[g_flak.damage][1],
            r1 && r2 ? " (the next hit)" : " refused now (the log above says why); from the next game start");
        break;
    case 4:
        PrismModeChanged(mod);   /* (1.8.6) the EXO-51P Prism's battery or heatsink mode */
        break;
    }
}

static void OptionsTick(HfMod* mod, float dt, void* user)
{
    (void)dt, (void)user;
    FlakOptionsStep(mod);
}

int AddBeltFedFlakCannon(const HfApi* hf, HfMod* mod)
{
    FlakOptionsLoad(hf, mod);   /* the settings first: the model is set when the weapon is registered */
    weapon.unit = g_flak.model ? NULL : NAME "models/flak_cannon";
    backpack.unit = g_flak.model ? NULL : NAME "models/flak_backpack";

    /* The pellets' damage: the GL-28 grenade's own row, as the HD2Runtime mod kept it, with the flak values. */
    HfDamage damage = {sizeof damage};
    damage.base = GL28_DAMAGE;
    damage.name = NAME "flak_damage";
    damageId = hf->add_damage(mod, &damage);
    if (damageId == 0) return 1;
    /* The round: the Breakthrough's flak, 10 pellets, the damage above. */
    HfProjectile round = {sizeof round};
    round.base = BREAKTHROUGH_FLAK;
    round.name = NAME "flak_round";
    round.damage = damageId;
    roundType = hf->add_projectile(mod, &round);
    if (roundType == 0) return 1;
    /* The weapon, its backpack and the rack delivering both. */
    int n = 0;
    weaponSet[n++] = (HfSet){HF_FIELD(ProjectileWeapon, projectile), HF_U32(roundType)};
    weaponSet[n++] = (HfSet){HF_FIELD(WeaponData, horizontal_spread), HF_F32(kSpread[g_flak.spread])};
    weaponSet[n++] = (HfSet){HF_FIELD(WeaponData, vertical_spread), HF_F32(kSpread[g_flak.spread])};
#if FLAK_SOUND
    weaponSet[n++] = (HfSet){HF_FIELD(ProjectileWeapon, fire_single_audio_event), HF_U32(FLAK_SHOT_EVENT)};
#endif
    weaponSet[n] = (HfSet){0};
    weaponRef = hf->register_entity(mod, &weapon);
    backpackRef = weaponRef ? hf->register_entity(mod, &backpack) : 0;
    if (!weaponRef || !backpackRef) return 1;
    rackSet[0] = (HfSet){HF_FIELD(HellpodRack, slot0_item), HF_U64(weaponRef)};
    rackSet[1] = (HfSet){HF_FIELD(HellpodRack, slot1_item), HF_U64(backpackRef)};
    rackSet[2] = (HfSet){0};
    HfRef rackRef = hf->register_entity(mod, &rack);
    if (!rackRef) return 1;
    PickupDiagNote(hf, mod, weaponRef, HF_ENTITY_GL28_BELTFED_GRENADE_LAUNCHER, "FLK-28 weapon");
    PickupDiagNote(hf, mod, backpackRef, HF_ENTITY_BELTFED_GRENADE_LAUNCHER_BACKPACK, "FLK-28 backpack");
    PickupDiagNote(hf, mod, rackRef, GL28_RACK, "FLK-28 rack");

    /* The stratagem. */
    static uint64_t payload[2];
    payload[0] = rackRef;
    payload[1] = SUPPORT_HELLPOD;
    static HfEditorEntity editor[4];
    editor[0] = (HfEditorEntity){weaponRef, HF_ENTITY_GL28_BELTFED_GRENADE_LAUNCHER};
    editor[1] = (HfEditorEntity){backpackRef, HF_ENTITY_BELTFED_GRENADE_LAUNCHER_BACKPACK};
    editor[2] = (HfEditorEntity){rackRef, GL28_RACK};
    editor[3] = (HfEditorEntity){0};
    HfStratagem s = {sizeof s};
    s.base = HF_STRATAGEM_GL28_BELTFED_GRENADE_LAUNCHER;
    s.name = NAME "flak_cannon";
    s.title = "Belt-Fed Flak Cannon"; /* shown after its weapon's designation: FLK-28 Belt-Fed Flak Cannon */
    s.description = kDescription;
    s.code = "DLULUD";
    s.icon = NAME "icons/flak_cannon";
    s.cooldown = FLAK_COOLDOWN;
    s.payload = payload;
    s.payload_count = 2;
    s.package = PACKAGE_GL28;  /* the GL-28's: its archive holds the yellow models */
    s.flags = HF_TRAIT_SUPPORT_WEAPON | HF_TRAIT_HELLPOD | HF_TRAIT_BACKPACK | HF_TRAIT_ARMOR_PIERCING | HF_TRAIT_CROWD_CONTROL;
    s.editor_entities = editor;
    stratagemType = AddPackStratagem(hf, mod, &s, 10);
    if (stratagemType == 0) return 1;

    HoldPackage(PACKAGE_BREAKTHROUGH); /* the pellets' effects and the flak sound's bank (beelzebub.c) */
    hf->on(mod, HF_EVENT_PROJECTILES_READY, Rows, NULL);
    hf->subscribe(mod, HF_ON_MISSION_START, MissionStart, NULL, 0);
    if (!PackFrame(hf, mod, OptionsTick, NULL)) hf->log(mod, "settings: no game-thread update: no menu rows (the .ini still works)");
    hf->log(mod, "FLK-28 Belt-Fed Flak Cannon 2.1.1: stratagem %u, round %u, damage %u", stratagemType, roundType, damageId);
    return 0;
}
