/* A/TX-40 Gas Sentry (HellForge SDK 8): the A/FLAM-40 Flame Sentry spraying the TX-41 Sterilizer's gas.
 *
 * A port of the HD2Runtime mod (GasSentry 0.9.1). There, the spray was one 224-byte record every Flame Sentry reads, so
 * from a Gas Sentry's landing until it was gone the mod gave that record the Sterilizer's spray, and with a vanilla
 * Flame Sentry out too it switched the record between the two sentries' bursts (0.6.0), sometimes the wrong way round.
 * The record is the Flame Sentry entity's SprayWeaponComponentData. In HellForge the Gas Sentry is an entity of its own
 * with a record of its own in every component, so it simply has the gas, permanently, and a Flame Sentry beside it
 * always sprays fire. Nothing is switched, matched or written while the game runs.
 *
 *   damage    a copy of the Sterilizer's DamageInfo (28): 15 per hit (the Sterilizer's 1), AP 5/5/5, its gas and gas
 *             confusion, and Acid Storm (status 55, the acid rain weather's: every armoured part of what it hits one armour
 *             level lower until about 1 s after the last hit). The row is this mod's own: the Sterilizer keeps its damage.
 *   sentry    a copy of the A/FLAM-40 with a record of its own in every component (own_all). Its spray record is the
 *             Sterilizer's (its gas particle, sounds and no ground fire), with the Flame Sentry's own nozzle node (+12) and
 *             the damage above (+200): written once per data load, only over the Flame Sentry's exact bytes. Its death
 *             blast is the G-4 Gas grenade's cloud (ExplosiveComponent +36 = explosion 177) instead of the fire blast (1.10.17: the
 *             blast named in its own records, DeathCloud; the Flame Sentry has no Explosive component). Its body zone 1 is the Gas Mortar's khaki green (hellforge-data.json).
 *   stratagem a copy of the A/FLAM-40's (its hellpod, beacon, cooldown and defensive slot) delivering the new sentry, loading
 *             the Sterilizer's package (its gas effect and sounds) for the mission.
 *
 * The fuel canister and the tube under the barrel take their colour from the game's shared decal sheet (texture
 * 0x7AC0A9CA7C966370, the warning-label atlas): their faces are squashed onto single points of two red WARNING banners.
 * The Gas Sentry's own copy of the body material names a copy of the sheet instead (images/gas_sentry_decals.png:
 * 0.9.1's recoloured sheet, those two banners the G-4 Gas grenade's yellow #AA9F32 and the flame warning triangles
 * removed). HellForge builds textures from PNGs at 256 x 256, so the labels on the Gas Sentry's body are softer than the
 * game's 2048 px sheet (0.9.1 used 1024); the frame's labels and every other sentry keep the game's sheet.
 *
 * Tuning: the GAS_* values below. */
#include <stdio.h>
#include <string.h>
#include "beelzebub.h"
#include "spray_records.h"

#define GAS_HIT 15                /* damage per spray hit, standard and durable (the Sterilizer's 1) */
#define GAS_ACID 1                /* 1: each hit also applies Acid Storm */
#define GAS_DEATH_CLOUD 1         /* 1: a G-4 gas cloud when the sentry is destroyed; 0: the Flame Sentry's fire blast */
#define GAS_COLOURED 1            /* 1: the khaki body (hellforge-data.json); 0: the Flame Sentry's colours */
#define GAS_COOLDOWN 100.0f

#define STERILIZER_DAMAGE 28u     /* the TX-41's spray DamageInfo: 1 damage, gas_2 0.5, gas_confusion_2 0.5 */
#define STATUS_GAS 43u
#define STATUS_GAS_CONFUSION 45u
#define STATUS_ACID_STORM 55u
#define G4_GAS_CLOUD 177u         /* throwable/g4_gas/detonation */
#define FLAME_SENTRY_DEATH 190u   /* the game's Turret_Destroyed_Flame: the A/FLAM-40's fiery end */
#define SPRAY_COMPONENT "SprayWeaponComponentData"
#define SPRAY_SIZE 224u
#define SPRAY_NODE 12u            /* the node the spray leaves from */
#define SPRAY_DAMAGE 200u         /* the DamageInfo its hits deal */
#define NAME "giblett/gas_sentry/"

static const char kDescription[] = "An automated turret that sprays a dense cloud of corrosive gas, poisoning and "
    "disorienting anything that comes near while eating away at its armor.";

static HfEntityDef sentry = {
    .size = sizeof(HfEntityDef),
    .name = NAME "gas_sentry",
    .base = HF_ENTITY_AFLAM40_FLAME_SENTRY,
#if GAS_COLOURED
    .unit = NAME "models/body",
#endif
    .own_all = 1,
    .title = "Gas Sentry",
    .designation = "A/TX-40",
    .description = kDescription,
};

static HfRef sentryRef;
const char* const* LtAllComponents(void);   /* laser_tank.c: every component's name, NULL-ended */
static void DeathCloud(HfMod* mod);
static uint32_t damageId, stratagemType;
static uint8_t gasSpray[SPRAY_SIZE];
static int deployed;

/* The Gas Sentry's own spray record: the Sterilizer's, with the Flame Sentry's nozzle node and this mod's damage. Written
 * only over the Flame Sentry's exact bytes (or ours already), and read back. Runs at every load of the entity data,
 * before any sentry exists. */
static void Ready(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    DeathCloud(mod);
    uint32_t stride = 0;
    uintptr_t at = hf->component_record(SPRAY_COMPONENT, sentryRef, &stride);
    if (at == 0 || stride != SPRAY_SIZE)
    {
        hf->log(mod, "spray: the Gas Sentry has no spray record of its own (%s, stride %u): it sprays fire", at ? "found" : "none", stride);
        return;
    }
    uint8_t now[SPRAY_SIZE];
    if (hf->read(at, now, sizeof now) != 0) { hf->log(mod, "spray: its record is unreadable: it sprays fire"); return; }
    if (memcmp(now, gasSpray, sizeof now) == 0) { hf->log(mod, "spray: already the gas"); return; }
    if (memcmp(now, kFlameSpray, sizeof now) != 0)
    {
        hf->log(mod, "spray: its record is not the Flame Sentry's as this build ships it (another mod, or a game update): "
            "nothing written, it sprays fire");
        return;
    }
    if (hf->write(at, gasSpray, sizeof gasSpray) != 0 || hf->read(at, now, sizeof now) != 0 || memcmp(now, gasSpray, sizeof now) != 0)
    {
        hf->log(mod, "spray: the write did not hold: it sprays fire");
        return;
    }
    hf->log(mod, "spray: the Gas Sentry sprays the Sterilizer's gas (damage %u); every Flame Sentry keeps its fire", damageId);
}

/* 1.10.17: the gas cloud on death. The Flame Sentry has no Explosive component (1.0.0's set of it never took: the log said
 * "could not give it its own record of component 255"), so it still ended in its fire blast. That blast is named in one of
 * its own records; the Gas Sentry has a copy of each (own_all), so each one naming Turret_Destroyed_Flame (explosion 190)
 * names the G-4 gas cloud instead. Only the Gas Sentry's records are written; the Flame Sentry keeps its fire. */
static void DeathCloud(HfMod* mod)
{
#if GAS_DEATH_CLOUD
    const HfApi* hf = HF_API(mod);
    const char* const* names = LtAllComponents();
    int found = 0, written = 0;
    for (int i = 0; names && names[i]; i++)
    {
        uint32_t stride = 0, baseStride = 0;
        uintptr_t own = hf->component_record(names[i], sentryRef, &stride);
        uintptr_t base = hf->component_record(names[i], HF_ENTITY_AFLAM40_FLAME_SENTRY, &baseStride);
        if (!own || !base || own == base || stride != baseStride || stride < 4 || stride > 65536) continue;
        for (uint32_t o = 0; o + 4 <= stride; o += 4)
        {
            uint32_t mine = 0, theirs = 0;
            if (hf->read(base + o, &theirs, 4) != 0 || theirs != FLAME_SENTRY_DEATH) continue;
            if (hf->read(own + o, &mine, 4) != 0) continue;
            found++;
            if (mine == G4_GAS_CLOUD) { written++; continue; }
            if (mine != FLAME_SENTRY_DEATH) continue;
            uint32_t cloud = G4_GAS_CLOUD;
            if (hf->write(own + o, &cloud, 4) == 0 && hf->read(own + o, &mine, 4) == 0 && mine == G4_GAS_CLOUD)
            {
                written++;
                hf->log(mod, "death: %s +0x%X named the Flame Sentry's fire blast (%u): now the G-4 gas cloud (%u)", names[i], o, FLAME_SENTRY_DEATH, G4_GAS_CLOUD);
            }
        }
    }
    if (!found) hf->log(mod, "death: no record of the Gas Sentry names the fire blast (%u): it ends as the Flame Sentry does", FLAME_SENTRY_DEATH);
    else if (written < found) hf->log(mod, "death: %d of %d places of the fire blast written", written, found);
#else
    (void)mod;
#endif
}

/* The damage row is this mod's own: written directly once the lists exist, from the vanilla Sterilizer's values. */
static void Rows(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    HfDamageInfo* d = (HfDamageInfo*)hf->damage_row(damageId);
    if (d == NULL || d->id != damageId) { hf->log(mod, "damage: row %u is not readable: the gas deals the Sterilizer's 1", damageId); return; }
    d->standard_damage = GAS_HIT;
    d->durable_damage = GAS_HIT;
    for (int lane = 0; lane < 3; lane++) d->armor_penetration[lane] = 5;
    d->armor_penetration[3] = 0;
    d->demolition = 5;
    d->stagger = 10;
    d->push_force = 5;
    if (d->status_1_type == STATUS_GAS && d->status_2_type == STATUS_GAS_CONFUSION)
    {
        d->status_1_strength = 0.5f;
        d->status_2_strength = 0.5f;
#if GAS_ACID
        if (d->status_3_type == 0) { d->status_3_type = STATUS_ACID_STORM; d->status_3_strength = 1.0f; }
#endif
    }
    else hf->log(mod, "damage: the Sterilizer's statuses are not gas and gas confusion (%u, %u): kept as they are, no Acid Storm",
        d->status_1_type, d->status_2_type);
    hf->log(mod, "damage %u: %d per hit (%d durable), AP %u/%u/%u/%u, statuses %u %.2f, %u %.2f, %u %.2f", d->id, d->standard_damage,
        d->durable_damage, d->armor_penetration[0], d->armor_penetration[1], d->armor_penetration[2], d->armor_penetration[3],
        d->status_1_type, (double)d->status_1_strength, d->status_2_type, (double)d->status_2_strength, d->status_3_type,
        (double)d->status_3_strength);
}

static void MissionStart(HfMod* mod, const HfEventInfo* event, void* user)
{
    const HfApi* hf = HF_API(mod);
    uint32_t stride = 0, damage = 0;
    uintptr_t at = hf->component_record(SPRAY_COMPONENT, sentryRef, &stride);
    uint8_t now[SPRAY_SIZE];
    deployed = 0;
    if (at != 0 && hf->read(at, now, sizeof now) == 0)
    {
        memcpy(&damage, now + SPRAY_DAMAGE, 4);
        hf->log(mod, "mission: the Gas Sentry sprays %s (damage %u)", memcmp(now, gasSpray, sizeof now) == 0 ? "gas" : "NOT gas", damage);
    }
}

static void Spawned(HfMod* mod, const HfEventInfo* event, void* user)
{
    const HfSpawnEvent* spawn = (const HfSpawnEvent*)event;
    if (spawn->resource == sentryRef) HF_API(mod)->log(mod, "Gas Sentry %u is down (%d this mission)", spawn->entity, ++deployed);
}

int AddGasSentry(const HfApi* hf, HfMod* mod)
{

    HfDamage damage = {sizeof damage};
    damage.base = STERILIZER_DAMAGE;
    damage.name = NAME "gas_damage";
    damageId = hf->add_damage(mod, &damage);
    if (damageId == 0) return 1;
    memcpy(gasSpray, kSterilizerSpray, SPRAY_SIZE);
    memcpy(gasSpray + SPRAY_NODE, kFlameSpray + SPRAY_NODE, 4);
    memcpy(gasSpray + SPRAY_DAMAGE, &damageId, 4);

    sentryRef = hf->register_entity(mod, &sentry);
    if (!sentryRef) return 1;

    static uint64_t payload[2];
    payload[0] = sentryRef;
    payload[1] = SUPPORT_HELLPOD;
    HfStratagem s = {sizeof s};
    s.base = HF_STRATAGEM_AFLAM40_FLAME_SENTRY;
    s.name = NAME "gas_sentry";
    s.title = "Gas Sentry"; /* shown after its sentry's designation: A/TX-40 Gas Sentry */
    s.description = kDescription;
    s.code = "DURDUL";
    s.icon = NAME "icons/gas_sentry";
    s.cooldown = GAS_COOLDOWN;
    s.payload = payload;
    s.payload_count = 2;
    s.loads_item = HF_ITEM_TX41_STERILIZER; /* the Sterilizer's package: its gas effect and sounds */
    s.flags = HF_TRAIT_HELLPOD | HF_TRAIT_SENTRY | HF_TRAIT_GAS;
    stratagemType = AddPackStratagem(hf, mod, &s, 21);
    if (stratagemType == 0) return 1;

    hf->on(mod, HF_EVENT_ENTITIES_READY, Ready, NULL);
    hf->on(mod, HF_EVENT_PROJECTILES_READY, Rows, NULL);
    hf->subscribe(mod, HF_ON_MISSION_START, MissionStart, NULL, 0);
    hf->subscribe(mod, HF_ON_SPAWN, Spawned, NULL, 0);
    hf->log(mod, "A/TX-40 Gas Sentry 1.1.0: stratagem %u, damage %u", stratagemType, damageId);
    return 0;
}
