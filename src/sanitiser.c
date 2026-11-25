/* B/TX-80 Sanitiser (HellForge SDK 8): the B/FLAM-80 Cremator spraying the TX-41 Sterilizer's gas, harder.
 *
 * A port of the HD2Runtime mod (Sanitiser 0.2.3). There, the vanilla Cremator was turned into the Sanitiser for the
 * mission while anyone had it selected (its spray record switched to the Sterilizer's, a spare damage row taken, Acid
 * Storm's duration raised, its unit records pointed at recoloured models), and the vanilla Cremator was blocked for the
 * lobby. Here it is game data of its own, so nothing of the Cremator's is switched: both can be in the same loadout,
 * lobby and mission.
 *
 *   damage    a copy of the Sterilizer's DamageInfo (28): 6 per hit, 6 durable (the Sterilizer's 1), AP 5/5/5/0,
 *             demolition 5, stagger 10, push 5, gas 0.75 and gas confusion 0.75 per hit (its 0.5), and Acid Storm
 *             (status 55, the acid rain weather's: every armoured part of what it hits one armour level lower). The row
 *             is this mod's own: the Sterilizer keeps its damage.
 *   weapon    a copy of the Cremator with a record of its own in every component (own_all). Its spray record is the
 *             Sterilizer's (its gas particle, sounds and no ground fire), with the Cremator's own nozzle node (+12) and
 *             the damage above (+200): written once per data load, only over the Cremator's exact bytes. Its colour
 *             table's zone 5 (the Cremator's red) is the Sterilizer's gas yellow #B9AE3F and zone 1 its dark green-grey
 *             #363834 (hellforge-data.json).
 *   backpack  a copy of the Cremator's backpack in the same colours, named "B/TX-80 Sanitiser Backpack". It keeps the
 *             Cremator backpack's linked-ammo tag, so the weapon copy feeds from it as the Cremator does from its own.
 *   rack      a copy of the Cremator's hellpod rack with the weapon in slot 0 and the backpack in slot 1.
 *   stratagem a copy of the Cremator's (its beacon, hellpod, cooldown and support slot) delivering the rack, with its own
 *             name, icon and code: down, down, right, down, up, down (the Cremator's with its last input flipped).
 *             It loads the Sterilizer's package (its gas effect and sounds) for the mission.
 *   acid      Acid Storm lasts 10 s after the last hit instead of the game's 1 s, from the moment a Sanitiser is down in a
 *             mission (yours or a teammate's: spawns on every machine count) until the mission ends. Its status row is
 *             the game's own, shared by every Acid Storm (the acid rain weather's, the Gas Sentry's): a live edit
 *             (set_live, HF_LIVE_SHARED), made only while the row still holds the game's 1 s, and undone at mission end.
 *
 * Tuning: the SAN_* values below. */
#include <stdio.h>
#include <string.h>
#include "beelzebub.h"
#include "spray_records.h"

#define SAN_HIT 6                 /* damage per spray hit, standard and durable (the Sterilizer's 1) */
#define SAN_GAS 0.75f             /* gas status strength per hit (the Sterilizer's 0.5): faster build-up */
#define SAN_CONFUSION 0.75f       /* gas confusion strength per hit (the Sterilizer's 0.5) */
#define SAN_ACID 1                /* 1: each hit also applies Acid Storm */
#define SAN_ACID_LINGER 10.0f     /* s Acid Storm lasts after the last hit while a Sanitiser is out (the game's 1); 0: off */
#define SAN_COLOURED 1            /* 1: the Sterilizer's yellow and green (hellforge-data.json); 0: the Cremator's colours */
#define SAN_COOLDOWN 0.0f         /* seconds; 0 keeps the Cremator's */

/* Vanilla resources (build 25480438; HD2Runtime 0.40.0 research). */
#define STERILIZER_DAMAGE 28u     /* the TX-41's spray DamageInfo: 1 damage, gas_2 0.5, gas_confusion_2 0.5 */
#define STATUS_GAS 43u
#define STATUS_GAS_CONFUSION 45u
#define STATUS_ACID_STORM 55u     /* also its StatusEffectSettings row id */
#define ACID_STORM_SECONDS 1.0f   /* its duration as the game ships it */
#define CREMATOR_RACK 0xCA4F3FC268F449D5ull     /* the Cremator's hellpod rack: slot 0 weapon, slot 1 backpack */
#define PACKAGE_CREMATOR 0xDF16F5C644EDC2B1ull  /* the Cremator's loadout package (its archive holds the models) */
#define SPRAY_COMPONENT "SprayWeaponComponentData"
#define SPRAY_SIZE 224u
#define SPRAY_NODE 12u            /* the node the spray leaves from */
#define SPRAY_DAMAGE 200u         /* the DamageInfo its hits deal */
#define NAME "giblett/sanitiser/"

static const char kDescription[] = "A backpack-fed heavy sprayer loaded with a caustic chemical agent. Its dense gas "
    "cloud chokes, confuses and dissolves the armour of anything caught in it. Keep your helmet sealed.";

static HfEntityDef weapon = {
    .size = sizeof(HfEntityDef),
    .name = NAME "sanitiser",
    .base = HF_ENTITY_BFLAM80_CREMATOR,
#if SAN_COLOURED
    .unit = NAME "models/sanitiser",
#endif
    .own_all = 1,
    .title = "Sanitiser",
    .designation = "B/TX-80",
    .description = kDescription,
};

static HfEntityDef backpack = {
    .size = sizeof(HfEntityDef),
    .name = NAME "sanitiser_backpack",
    .base = HF_ENTITY_CREMATOR_BACKPACK,
#if SAN_COLOURED
    .unit = NAME "models/sanitiser_backpack",
#endif
    .own_all = 1,
    .title = "B/TX-80 Sanitiser Backpack",
    .description = "Holds the caustic agent the B/TX-80 Sanitiser sprays.",
};

static HfSet rackSet[3];
static HfEntityDef rack = {
    .size = sizeof(HfEntityDef),
    .name = NAME "sanitiser_rack",
    .base = CREMATOR_RACK,
    .own_all = 1,
    .set = rackSet,
};

static HfRef weaponRef, backpackRef;
static uint32_t damageId, stratagemType;
static uint8_t gasSpray[SPRAY_SIZE];
static int acidHeld, deployed;

/* The Sanitiser's own spray record: the Sterilizer's, with the Cremator's nozzle node and this mod's damage. Written only
 * over the Cremator's exact bytes (or ours already), and read back. Runs at every load of the entity data, before any
 * Sanitiser exists. */
static void Ready(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    uint32_t stride = 0;
    uintptr_t at = hf->component_record(SPRAY_COMPONENT, weaponRef, &stride);
    if (at == 0 || stride != SPRAY_SIZE)
    {
        hf->log(mod, "B/TX-80 spray: the Sanitiser has no spray record of its own (%s, stride %u): it sprays fire", at ? "found" : "none", stride);
        return;
    }
    uint8_t now[SPRAY_SIZE];
    if (hf->read(at, now, sizeof now) != 0) { hf->log(mod, "B/TX-80 spray: its record is unreadable: it sprays fire"); return; }
    if (memcmp(now, gasSpray, sizeof now) == 0) { hf->log(mod, "B/TX-80 spray: already the gas"); return; }
    if (memcmp(now, kCrematorSpray, sizeof now) != 0)
    {
        hf->log(mod, "B/TX-80 spray: its record is not the Cremator's as this build ships it (another mod, or a game update): "
            "nothing written, it sprays fire");
        return;
    }
    if (hf->write(at, gasSpray, sizeof gasSpray) != 0 || hf->read(at, now, sizeof now) != 0 || memcmp(now, gasSpray, sizeof now) != 0)
    {
        hf->log(mod, "B/TX-80 spray: the write did not hold: it sprays fire");
        return;
    }
    hf->log(mod, "B/TX-80 spray: the Sanitiser sprays the Sterilizer's gas (damage %u); every Cremator keeps its fire", damageId);
}

/* The damage row is this mod's own: written directly once the lists exist, from the vanilla Sterilizer's values. */
static void Rows(HfMod* mod, HfEvent event, void* user)
{
    const HfApi* hf = HF_API(mod);
    HfDamageInfo* d = (HfDamageInfo*)hf->damage_row(damageId);
    if (d == NULL || d->id != damageId) { hf->log(mod, "B/TX-80 damage: row %u is not readable: the gas deals the Sterilizer's 1", damageId); return; }
    d->standard_damage = SAN_HIT;
    d->durable_damage = SAN_HIT;
    for (int lane = 0; lane < 3; lane++) d->armor_penetration[lane] = 5;
    d->armor_penetration[3] = 0;
    d->demolition = 5;
    d->stagger = 10;
    d->push_force = 5;
    if (d->status_1_type == STATUS_GAS && d->status_2_type == STATUS_GAS_CONFUSION)
    {
        d->status_1_strength = SAN_GAS;
        d->status_2_strength = SAN_CONFUSION;
#if SAN_ACID
        if (d->status_3_type == 0) { d->status_3_type = STATUS_ACID_STORM; d->status_3_strength = 1.0f; }
#endif
    }
    else hf->log(mod, "B/TX-80 damage: the Sterilizer's statuses are not gas and gas confusion (%u, %u): kept as they are, no Acid Storm",
        d->status_1_type, d->status_2_type);
    hf->log(mod, "B/TX-80 damage %u: %d per hit (%d durable), AP %u/%u/%u/%u, statuses %u %.2f, %u %.2f, %u %.2f", d->id,
        d->standard_damage, d->durable_damage, d->armor_penetration[0], d->armor_penetration[1], d->armor_penetration[2],
        d->armor_penetration[3], d->status_1_type, (double)d->status_1_strength, d->status_2_type, (double)d->status_2_strength,
        d->status_3_type, (double)d->status_3_strength);
}

/* Acid Storm's linger: on from the first Sanitiser down in a mission (any machine's), off at mission end. */
static void AcidLinger(HfMod* mod, int on)
{
#if SAN_ACID
    const HfApi* hf = HF_API(mod);
    if (SAN_ACID_LINGER <= 0.0f) return;
    HfField field = HF_FIELD(StatusEffectSettings, duration);
    if (on && !acidHeld)
    {
        HfLiveValue v;
        if (!hf->get_live(mod, STATUS_ACID_STORM, &field, &v)) { hf->log(mod, "B/TX-80 acid: Acid Storm's row is not readable: it keeps the game's 1 s"); return; }
        if (v.now.number != ACID_STORM_SECONDS)
        {
            hf->log(mod, "B/TX-80 acid: Acid Storm lasts %.2f s, not the game's 1 s (%s): left as it is", v.now.number, v.mod ? v.mod : "the game");
            return;
        }
        HfValue value = HF_F32(SAN_ACID_LINGER);
        if (!hf->set_live(mod, STATUS_ACID_STORM, &field, &value, HF_LIVE_SHARED)) { hf->log(mod, "B/TX-80 acid: the linger was refused: %s", hf->last_log(mod)); return; }
        acidHeld = 1;
        hf->log(mod, "B/TX-80 acid: Acid Storm lingers %.0f s after the last hit (every Acid Storm, for this mission)", (double)SAN_ACID_LINGER);
    }
    else if (!on && acidHeld)
    {
        acidHeld = 0;
        if (hf->set_live(mod, STATUS_ACID_STORM, &field, NULL, HF_LIVE_SHARED)) hf->log(mod, "B/TX-80 acid: Acid Storm lasts the game's 1 s again");
        else hf->log(mod, "B/TX-80 acid: the linger could not be undone: %s", hf->last_log(mod));
    }
#endif
}

static void MissionStart(HfMod* mod, const HfEventInfo* event, void* user)
{
    const HfApi* hf = HF_API(mod);
    uint32_t stride = 0, damage = 0;
    uintptr_t at = hf->component_record(SPRAY_COMPONENT, weaponRef, &stride);
    uint8_t now[SPRAY_SIZE];
    deployed = 0;
    if (at != 0 && hf->read(at, now, sizeof now) == 0)
    {
        memcpy(&damage, now + SPRAY_DAMAGE, 4);
        hf->log(mod, "mission: the B/TX-80 sprays %s (damage %u)", memcmp(now, gasSpray, sizeof now) == 0 ? "gas" : "NOT gas", damage);
    }
}

static void MissionEnd(HfMod* mod, const HfEventInfo* event, void* user)
{
    AcidLinger(mod, 0);
}

static void Spawned(HfMod* mod, const HfEventInfo* event, void* user)
{
    const HfSpawnEvent* spawn = (const HfSpawnEvent*)event;
    if (spawn->resource != weaponRef) return;
    HF_API(mod)->log(mod, "B/TX-80 Sanitiser %u is down (%d this mission)", spawn->entity, ++deployed);
    AcidLinger(mod, 1);
}

int AddSanitiser(const HfApi* hf, HfMod* mod)
{
    HfDamage damage = {sizeof damage};
    damage.base = STERILIZER_DAMAGE;
    damage.name = NAME "gas_damage";
    damageId = hf->add_damage(mod, &damage);
    if (damageId == 0) return 1;
    memcpy(gasSpray, kSterilizerSpray, SPRAY_SIZE);
    memcpy(gasSpray + SPRAY_NODE, kCrematorSpray + SPRAY_NODE, 4);
    memcpy(gasSpray + SPRAY_DAMAGE, &damageId, 4);

    weaponRef = hf->register_entity(mod, &weapon);
    backpackRef = weaponRef ? hf->register_entity(mod, &backpack) : 0;
    if (!weaponRef || !backpackRef) return 1;
    rackSet[0] = (HfSet){HF_FIELD(HellpodRack, slot0_item), HF_U64(weaponRef)};
    rackSet[1] = (HfSet){HF_FIELD(HellpodRack, slot1_item), HF_U64(backpackRef)};
    rackSet[2] = (HfSet){0};
    HfRef rackRef = hf->register_entity(mod, &rack);
    PickupDiagNote(hf, mod, weaponRef, HF_ENTITY_BFLAM80_CREMATOR, "B/TX-80 weapon");
    PickupDiagNote(hf, mod, backpackRef, HF_ENTITY_CREMATOR_BACKPACK, "B/TX-80 backpack");
    PickupDiagNote(hf, mod, rackRef, CREMATOR_RACK, "B/TX-80 rack");
    if (!rackRef) return 1;

    static uint64_t payload[2];
    payload[0] = rackRef;
    payload[1] = SUPPORT_HELLPOD;
    static HfEditorEntity editor[4];
    editor[0] = (HfEditorEntity){weaponRef, HF_ENTITY_BFLAM80_CREMATOR};
    editor[1] = (HfEditorEntity){backpackRef, HF_ENTITY_CREMATOR_BACKPACK};
    editor[2] = (HfEditorEntity){rackRef, CREMATOR_RACK};
    editor[3] = (HfEditorEntity){0};
    HfStratagem s = {sizeof s};
    s.base = HF_STRATAGEM_BFLAM80_CREMATOR;
    s.name = NAME "sanitiser";
    s.title = "Sanitiser"; /* shown after its weapon's designation: B/TX-80 Sanitiser */
    s.description = kDescription;
    s.code = "DDRDUD";
    s.icon = NAME "icons/sanitiser";
    s.cooldown = SAN_COOLDOWN;
    s.payload = payload;
    s.payload_count = 2;
    s.package = PACKAGE_CREMATOR;               /* the Cremator's: its archive holds the recoloured models */
    s.loads_item = HF_ITEM_TX41_STERILIZER;     /* the Sterilizer's package: its gas effect and sounds */
    s.flags = HF_TRAIT_SUPPORT_WEAPON | HF_TRAIT_HELLPOD | HF_TRAIT_BACKPACK | HF_TRAIT_GAS;
    s.editor_entities = editor;
    stratagemType = AddPackStratagem(hf, mod, &s, 11);
    if (stratagemType == 0) return 1;

    hf->on(mod, HF_EVENT_ENTITIES_READY, Ready, NULL);
    hf->on(mod, HF_EVENT_PROJECTILES_READY, Rows, NULL);
    hf->subscribe(mod, HF_ON_MISSION_START, MissionStart, NULL, 0);
    hf->subscribe(mod, HF_ON_MISSION_END, MissionEnd, NULL, 0);
    hf->subscribe(mod, HF_ON_SPAWN, Spawned, NULL, 0);
    hf->log(mod, "B/TX-80 Sanitiser 1.0.0: stratagem %u, damage %u", stratagemType, damageId);
    return 0;
}
