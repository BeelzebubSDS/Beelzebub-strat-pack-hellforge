/* Orbital Incendiary Gatling Barrage (HellForge SDK 8): the Orbital Gatling Barrage firing the game's own incendiary
 * Gatling rounds. Every fourth round bursts into burning ground: 60 fires a call.
 *
 * A port of the HD2Runtime mod (IncendiaryGatlingBarrage 2.0.11). There, the beacon called the vanilla Gatling Barrage
 * and the mod wrote the incendiary rounds into the vanilla Gatling's bombardment row from the call until 16 s after it
 * activated, so a vanilla Gatling Barrage called in that window fired incendiary rounds too, and the row had to be put
 * back after every call. Here the barrage is an entity of its own:
 *
 *   barrage   a copy of the Orbital Gatling Barrage's bombardment entity (0x2F257B91037AC421) with every record its own
 *             (own_all), whose shell list (BombardmentComponentData +0x40, the rounds fired in turn) is the game's unused
 *             incendiary set: round 72 (the same direct hit, bursting into a medium ground fire, ExplosionType 108) and
 *             three rounds 254 (the same bullet). Its pattern (4 salvos of 60 rounds, 0.045 s apart, 7 m scatter) is the
 *             Gatling's own. A vanilla Gatling Barrage in the same mission keeps 77, 42, 42, 42; nothing is switched.
 *   effects   the ground fire's effects (24 particles, materials and sound banks, the list Reckoning Gatling found for the
 *             Gatling's call-in package) are added to the Gatling package's archive by hellforge-data.json, built from
 *             your own game files, so they load with the barrage.
 *   rows      (1.9.0) the rounds are the pack's own copies of 72 and 254, so their numbers are on the editor page: the
 *             bullets' hit stands for the Gatling's hit (row 218), and with the Explosives Library the ground fire is an
 *             explosion of the pack's own (a copy of 108) whose damage stands for the Gatling's blast (row 367). Their
 *             values start as the game's own. Without the library the fire is the game's explosion 108.
 *   stratagem a copy of the Orbital Gatling Barrage's (its beacon, the orbital ship, its 2 s call-in) whose payload is the
 *             new barrage, with the pack's code, cooldown and icon.
 *
 * Credit: the incendiary round sequence (72, 254, 254, 254) and the call-in package list were found by Reckoning Gatling
 * (v0.1.1, mods/reckoning_gatling). */
#include <stdio.h>
#include "beelzebub.h"
#include "private_rows.h"

#define BARRAGE_COOLDOWN 90.0f
#define GATLING_BOMBARDMENT 0x2F257B91037AC421ull  /* the Orbital Gatling Barrage's payload */
#define ROUND_INCENDIARY 72u      /* the incendiary round: ground fire (explosion 108) where it lands */
#define ROUND_BULLET 254u         /* the incendiary set's bullet */
#define GROUND_FIRE 108u          /* the incendiary round's medium ground fire */
#define NAME "giblett/incendiary_gatling_barrage/"

static const char kDescription[] = "A high-speed barrage of incendiary rounds. Every fourth round bursts into burning "
    "ground; anything caught in the fire zone burns.";

static HfSet barrageSet[] = {   /* (1.9.0) filled with the pack's own copies of the rounds */
    {HF_FIELD_AT(Bombardment, shells, 0), HF_U32(ROUND_INCENDIARY)},
    {HF_FIELD_AT(Bombardment, shells, 1), HF_U32(ROUND_BULLET)},
    {HF_FIELD_AT(Bombardment, shells, 2), HF_U32(ROUND_BULLET)},
    {HF_FIELD_AT(Bombardment, shells, 3), HF_U32(ROUND_BULLET)},
    {0}
};
static const PrDamageDef kBulletDamage = {NAME "bullet_damage", 218u, .donor_projectile = ROUND_BULLET};
static const PrDamageDef kFireRoundDamage = {NAME "incendiary_round_damage", 364u, .donor_projectile = ROUND_INCENDIARY};
static const PrDamageDef kFireDamage = {NAME "ground_fire_damage", 367u, .donor_explosion = GROUND_FIRE};

static uint32_t Round(const HfApi* hf, HfMod* mod, uint32_t base, const char* name, uint32_t damage)
{
    HfProjectile p = {sizeof p};
    p.base = base;
    p.name = name;
    p.damage = damage;
    uint32_t type = hf->add_projectile(mod, &p);
    return type ? type : base;   /* refused: the game's own round, as 3.0.0 fired */
}

static const HfEntityDef barrage = {
    .size = sizeof(HfEntityDef),
    .name = NAME "bombardment",
    .base = GATLING_BOMBARDMENT,
    .own_all = 1,
    .set = barrageSet,
};

static HfRef barrageRef;
static uint32_t stratagemType;

static void Called(HfMod* mod, const HfEventInfo* event, void* user)
{
    const HfStratagemEvent* called = (const HfStratagemEvent*)event;
    if (called->type != stratagemType) return;
    const HfBombardment* b = hf_record(mod, barrageRef, HfBombardment);
    if (b != NULL)
        HF_API(mod)->log(mod, "barrage called: rounds %u %u %u %u, %u salvos of %u", b->shells[0], b->shells[1], b->shells[2],
            b->shells[3], b->salvos, b->shells_per_salvo);
}

int AddIncendiaryGatlingBarrage(const HfApi* hf, HfMod* mod)
{
    uint32_t fire = Round(hf, mod, ROUND_INCENDIARY, NAME "incendiary_round", PrDamage(hf, mod, &kFireRoundDamage));
    uint32_t bullet = Round(hf, mod, ROUND_BULLET, NAME "bullet", PrDamage(hf, mod, &kBulletDamage));
    barrageSet[0].value = (HfValue)HF_U32(fire);
    for (int i = 1; i < 4; i++) barrageSet[i].value = (HfValue)HF_U32(bullet);
    if (fire != ROUND_INCENDIARY)
        PrLinkProjectile(PrBlast(NAME "ground_fire", GROUND_FIRE, PrDamage(hf, mod, &kFireDamage), NULL), fire, 0, GROUND_FIRE);
    barrageRef = hf->register_entity(mod, &barrage);
    if (!barrageRef) return 1;

    static uint64_t payload[1];
    payload[0] = barrageRef;
    HfStratagem s = {sizeof s};
    s.base = HF_STRATAGEM_ORBITAL_GATLING_BARRAGE;
    s.name = NAME "incendiary_gatling_barrage";
    s.title = "Orbital Incendiary Gatling Barrage";
    s.description = kDescription;
    s.code = "RDLDD";
    s.icon = NAME "icons/incendiary_gatling_barrage";
    s.cooldown = BARRAGE_COOLDOWN;
    s.payload = payload;
    s.payload_count = 1;
    stratagemType = AddPackStratagem(hf, mod, &s, 0);
    if (stratagemType == 0) return 1;

    hf->subscribe(mod, HF_ON_STRATAGEM, Called, NULL, 0);
    hf->log(mod, "Orbital Incendiary Gatling Barrage 3.1.0: stratagem %u, bombardment %016llx", stratagemType,
        (unsigned long long)barrageRef);
    return 0;
}
