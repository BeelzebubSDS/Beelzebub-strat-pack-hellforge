/* TD-330 Hyperion (1.8.6: in the pack; the standalone giblett.rail-tank 0.5.0 before). Its stratagem is under the
 * pack's heading (AddPackStratagem), its packages are held with the pack's (HoldPackage, loaded by beelzebub.c's Hold),
 * its records and HUD are set up by RailTankReady (from Hold, after the Prism's), the tank HUD's rounds question is
 * shared with the Prism's hook on the same function (RailTankRounds, from prism_exosuit.c), and it is in a player's
 * loadout only when their synced account owns the PLAS-39's warbond (hyperion_owner.c): its barrel is that rifle's model.
 *
 * Its history: a copy of the TD-220 Bastion whose tank gun (its mount slot 0, attach_tank_gun) wears giblett's new barrel model
 * (data/9ba626afa44a3aa3.patch_0: the Bastion gun's unit, its bones, state machine and three animations, renamed to
 * giblett/rail_tank/...). The gun is still the Bastion's cannon; the rail shot comes later. Nothing vanilla is
 * changed: every entity is a copy with records of its own (own_all). */
#include <string.h>
#include <windows.h>
#include "beelzebub.h"
#include "private_rows.h"

#define NAME "giblett/rail_tank/"

#define BASTION_GUN 0x1FA1F596769225C2ull          /* TD-220 Bastion / attach_tank_gun (mount slot 0); its unit has the same id */
#define BASTION_GUN_PACKAGE 0x4B0DBC466E9DBCA1ull  /* the gun's package (HD2Runtime package_residency) */
#define BASTION_PACKAGE 0x68EBDCE3F7498179ull      /* the Bastion's own (its LoadoutPackage record): the hull, tracks and gun materials */

static const char kDescription[] =
    "A heavy tank armed with a rapid-fire electromagnetic rail cannon and a coaxial plasma repeater.";
#define ICON_STRATAGEM NAME "icons/hyperion"   /* hellforge-data.json: images/hyperion.png */
#define ICON_RAIL NAME "icons/hud_rail"         /* the rail round's HUD icon (images/hud_rail.png) */
#define ICON_PLASMA NAME "icons/hud_plasma"     /* the plasma bolt's (images/hud_plasma.png) */

/* ---- 0.2.0: the rail shot -------------------------------------------------------------------------------------
 * Full auto at 90 RPM (1.5 a second), firing a round of the tank's own: a copy of the RS-422 Railgun's (its look and
 * its armour penetration, 5 on every armour class) with a damage row of its own set to 2000 / 467 durable a shot, so
 * 1.5 a second is the TD-110 Maelstrom gun's 3000 / 700 a second (150 / 35 a round at 1200 RPM). The magazine lasts as
 * long as the Maelstrom's (300 rounds at 1200 RPM: 15 s): 23 rounds, with its 6 spare magazines and the Bastion's 4 s
 * reload. The RS-422's firing sounds and muzzle flash. */
#define RAIL_RPM 90.0f
#define RAIL_DAMAGE 2000
#define RAIL_DURABLE 467
#define RAIL_MAGAZINE 23u
#define RAIL_SPARES 4u    /* 0.2.1: 115 rounds, 230,000 damage: between the Bastion (108,500) and the Maelstrom (about 315,000) */
#define RS422_ROUND 186u      /* the RS-422 Railgun's round (its ProjectileWeapon +0) */
#define RS422_DAMAGE 64u      /* its damage row: 600 / 225, AP 5 */
#define FIRE_AUTOMATIC 1u

static uint32_t g_round, g_damage;
static HfSet gunSet[] = {
    {HF_FIELD(ProjectileWeapon, projectile), HF_U32(RS422_ROUND)},          /* filled with the tank's own round */
    {HF_FIELD(ProjectileWeapon, weapon_function_projectile_type), HF_U32(RS422_ROUND)},
    {HF_FIELD(WeaponMagazine, first_projectile), HF_U32(RS422_ROUND)},
    {HF_FIELD_AT(ProjectileWeapon, fire_rate, 0), HF_F32(RAIL_RPM)},
    {HF_FIELD_AT(ProjectileWeapon, fire_rate, 1), HF_F32(RAIL_RPM)},
    {HF_FIELD_AT(ProjectileWeapon, fire_rate, 2), HF_F32(RAIL_RPM)},
    {HF_FIELD_AT(WeaponData, fire_modes, 0), HF_U32(FIRE_AUTOMATIC)},
    {HF_FIELD(WeaponMagazine, capacity), HF_U32(RAIL_MAGAZINE)},
    {HF_FIELD(WeaponMagazine, starting_magazines), HF_U32(RAIL_SPARES)},
    {HF_FIELD(WeaponMagazine, magazines_from_supply), HF_U32(RAIL_SPARES)},
    {HF_FIELD(WeaponMagazine, max_magazines), HF_U32(RAIL_SPARES)},
    {0}
};
static const HfCopy gunCopy[] = {   /* 0.5.0: the RS-422 Railgun's firing sounds again (the Orbital Railcannon's, 0.4.4-0.4.9, got quieter every shot) */
    HF_COPY_GROUP(HF_ENTITY_RS422_RAILGUN, ProjectileWeapon, firing_sounds),
    {HF_ENTITY_RS422_RAILGUN, HF_FIELD(ProjectileWeapon, muzzle_flash)},
    {0}
};

/* slot 0: the Bastion's cannon wearing the new barrel */
static const HfEntityDef gun = {
    .size = sizeof(HfEntityDef),
    .name = NAME "rail_gun",
    .base = BASTION_GUN,
    .unit = NAME "gun_unit",           /* data/9ba626afa44a3aa3.patch_0 */
    .copy = gunCopy,
    .set = gunSet,
    .own_all = 1,
};

/* ---- 0.3.0: the second gun fires Scorcher bolts ------------------------------------------------------------------
 * The Bastion's machine gun (mount slot 1): 150 / 35 a round, AP 4, at 600 RPM: 1500 / 350 a second, 2000 rounds.
 * Now a copy of its own firing PLAS-1 Scorcher bolts at 500 RPM, with the PLAS-1's sounds and muzzle flash. A bolt
 * keeps the Scorcher's impact blast (explosion 155: 100 / 100, AP 3, 1 - 2 m; shared with the PLAS-1, so it is not
 * changed), and its direct hit is set to 80 / 0 at AP 4: 180 a bolt on a direct hit, x 500 RPM = 1500 a second, the
 * machine gun's. 1667 bolts a belt: the machine gun's 200 s of fire.
 * (1.9.0) With the Explosives Library the bolt's impact blast is an explosion of the pack's own, a copy of the Scorcher's
 * (155) dealing a damage row of its own (the Scorcher's values to start), so it is editable and the PLAS-1 never changes. */
#define MG_GUN 0x439F9E65C18567DAull      /* TD-220 Bastion / its second gun (mount slot 1, on the cannon) */
#define SCORCHER_ROUND 142u                /* the PLAS-1's bolt (its ProjectileWeapon +0) */
#define SCORCHER_DAMAGE 56u                /* its direct hit: 100 / 50, AP 2 */
#define BOLT_RPM 500.0f
#define BOLT_DAMAGE 80
#define BOLT_DURABLE 0
#define BOLT_AP 4u
#define BOLT_BELT 1700u   /* 0.4.1: 1700 bolts (204 s of fire) */
#define SCORCHER_BLAST 155u                /* the PLAS-1 bolt's impact */
#define SCORCHER_BLAST_DAMAGE 306u
static const PrDamageDef kBoltBlastDamage = {NAME "plasma_bolt_blast_damage", SCORCHER_BLAST_DAMAGE, .donor_damage = SCORCHER_BLAST_DAMAGE};

static uint32_t g_bolt, g_boltDamage;
/* 1.8.17: the plasma gun is a copy of the Bastion's cannon, not its machine gun. Its unit (plasma_unit) is the cannon's
 * rig with the cannon's physics, so its hitbox is the cannon's, and a hit on it put it in the game's health update
 * (game.dll 0x12A6EF0), which reads the hit entity's Health settings: the machine gun copy has none, and the game crashed
 * reading them (game.dll+0x12A712E, 2026-11-03 20:57) whenever the tank was shot there. The cannon has Health, so its copy
 * does; everything a cannon fires differently is set here (auto fire, the belt, no shell casings or spare magazines). */
static HfSet mgSet[] = {
    {HF_FIELD(ProjectileWeapon, projectile), HF_U32(SCORCHER_ROUND)},     /* filled with the tank's own bolt */
    {HF_FIELD(ProjectileWeapon, weapon_function_projectile_type), HF_U32(SCORCHER_ROUND)},
    {HF_FIELD(WeaponMagazine, first_projectile), HF_U32(SCORCHER_ROUND)},
    {HF_FIELD_AT(WeaponData, fire_modes, 0), HF_U32(FIRE_AUTOMATIC)},
    {HF_FIELD(WeaponMagazine, starting_magazines), HF_U32(0)},
    {HF_FIELD(WeaponMagazine, magazines_from_supply), HF_U32(0)},
    {HF_FIELD(WeaponMagazine, max_magazines), HF_U32(0)},
    {HF_FIELD(ProjectileWeapon, ejection_effect), HF_U64(0)},
    {HF_FIELD(ProjectileWeapon, casing_effect), HF_U64(0)},
    {HF_FIELD(ProjectileWeapon, link_effect), HF_U64(0)},
    {HF_FIELD(ProjectileWeapon, casing_audio_event), HF_U32(0)},
    {HF_FIELD(ProjectileWeapon, casing_playbacks), HF_U32(0)},
    {HF_FIELD(ProjectileWeapon, projectile_entity), HF_U64(0)},
    {HF_FIELD_AT(ProjectileWeapon, fire_rate, 0), HF_F32(BOLT_RPM)},
    {HF_FIELD_AT(ProjectileWeapon, fire_rate, 1), HF_F32(BOLT_RPM)},
    {HF_FIELD_AT(ProjectileWeapon, fire_rate, 2), HF_F32(BOLT_RPM)},
    {HF_FIELD(WeaponMagazine, capacity), HF_U32(BOLT_BELT)},
    {HF_FIELD(ProjectileWeapon, fire_node), HF_U32(0x2c8ece2bu)},   /* "muzzle": the rail barrel's mouth (0.3.1) */
    {0}
};
static const HfCopy mgCopy[] = {
    HF_COPY_GROUP(HF_ENTITY_PLAS1_SCORCHER, ProjectileWeapon, firing_sounds),
    /* 1.8.18: as a cannon copy (1.8.17) it shook the screen like the main gun on every bolt: the machine gun's muzzle
     * shockwave, firing camera shake and recoil instead */
    {MG_GUN, HF_FIELD(ProjectileWeapon, shockwave_type)},
    {MG_GUN, HF_FIELD(ProjectileWeapon, use_faint_shockwave)},
    {MG_GUN, HF_FIELD(ProjectileWeapon, fire_loop_camera_shake)},
    {MG_GUN, HF_FIELD_AT(ProjectileWeapon, fire_loop_camera_shake_radius, 0)},
    {MG_GUN, HF_FIELD_AT(ProjectileWeapon, fire_loop_camera_shake_radius, 1)},
    HF_COPY_GROUP(MG_GUN, WeaponData, recoil),
    {MG_GUN, HF_FIELD(WeaponData, recoil_multiplier_horizontal)},
    {MG_GUN, HF_FIELD(WeaponData, recoil_multiplier_vertical)},
    {HF_ENTITY_PLAS39_ACCELERATOR_RIFLE, HF_FIELD(ProjectileWeapon, muzzle_flash)},   /* 0.3.3: the PLAS-39's bigger flash */
    {0}
};
static const HfEntityDef mg = {
    .size = sizeof(HfEntityDef),
    .name = NAME "plasma_gun",
    .base = BASTION_GUN,   /* 1.8.17: the cannon's copy (see mgSet), on the second mount slot */
    /* 0.3.1: the rail barrel's unit with nothing drawn (data/9ba626afa44a3aa3.patch_0: giblett/rail_tank/plasma_unit,
     * its meshes' index counts 0): its joints and muzzle sit exactly on the rail gun's, so the bolts leave the rail
     * barrel's mouth, and the machine gun's own model is gone */
    .unit = NAME "plasma_unit",
    .copy = mgCopy,
    .set = mgSet,
    .own_all = 1,
};
static HfRef g_mg;

static const HfMountDef tankMounts[] = {{.slot = 0, .entity = &gun}, {.slot = 1, .entity = &mg}, {0}};
/* 0.3.2: the plasma gun rides the cannon's mount node (e30c5711), not the machine gun's (b7e9b43d), so its invisible
 * rail barrel sits exactly on the visible one; it aims with the cannon's turret settings (MirrorSecond) */
#define NODE_CANNON_MOUNT 0xE30C5711u
static const HfSet tankSet[] = {{HF_FIELD(Mount, slot1_attach_node), HF_U32(NODE_CANNON_MOUNT)}, {0}};
static const HfEntityDef tank = {
    .size = sizeof(HfEntityDef),
    .name = NAME "tank",
    .base = HF_ENTITY_TD220_BASTION_MK_XVI,
    .mount = tankMounts,
    .set = tankSet,
    .own_all = 1,
    .designation = "TD-330",
    .title = "Hyperion",
    .description = kDescription,
};

static HfRef g_tank, g_gun;

static void HoldEntityPackage(HfMod* mod, const char* what, HfRef entity)
{
    const HfLoadoutPackage* lp = hf_record(mod, entity, HfLoadoutPackage);
    uint64_t package = lp ? lp->package : 0;
    if (package) HoldPackage(package);
    HF_API(mod)->log(mod, "hyperion: %s: package %016llx held", what, (unsigned long long)package);
}

/* 0.3.2: the plasma gun's WeaponData muzzle nodes (+0xCC, +0x12C: the machine gun's own, which the rail barrel's unit
 * does not have, so 0.3.1 fired nothing visible and showed no flash) and its ProjectileWeapon fire node -> "muzzle" */
#define NODE_MUZZLE 0x2c8ece2bu
static void PlasmaNodes(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    uint8_t* wd = hf->record(mod, g_mg, "WeaponDataComponentData", 25480438u, 1232);
    HfProjectileWeapon* pw = hf_record(mod, g_mg, HfProjectileWeapon);
    if (!wd || !pw) { hf->log(mod, "ERROR: the plasma gun has no records of its own"); return; }
    uint32_t a, b, n = NODE_MUZZLE;
    memcpy(&a, wd + 0xCC, 4); memcpy(&b, wd + 0x12C, 4);
    hf->log(mod, "plasma gun nodes were: WeaponData +0xCC %08x, +0x12C %08x, fire node %08x", a, b, pw->fire_node);
    if (a) memcpy(wd + 0xCC, &n, 4);
    if (b) memcpy(wd + 0x12C, &n, 4);
    pw->fire_node = NODE_MUZZLE;
    /* the rail gun's, for comparison */
    uint8_t* rw = hf->record(mod, g_gun, "WeaponDataComponentData", 25480438u, 1232);
    HfProjectileWeapon* rp = hf_record(mod, g_gun, HfProjectileWeapon);
    if (rw && rp) { memcpy(&a, rw + 0xCC, 4); memcpy(&b, rw + 0x12C, 4);
        hf->log(mod, "rail gun nodes: WeaponData +0xCC %08x, +0x12C %08x, fire node %08x", a, b, rp->fire_node); }
}

/* ---- 1.8.19: the plasma gun fires as the machine gun again ---------------------------------------------------------
 * 1.8.17 made it a cannon copy (for the cannon's Health, see mgSet) and 1.8.18 took the machine gun's named shake,
 * shockwave and recoil fields, but bolts still kicked and shook like the main gun: the cannon's firing behaviour lives
 * in fields nobody has named yet. So its ProjectileWeapon, WeaponData and Turret records become the machine gun's, byte
 * for byte, except the fields the plasma gun sets itself (as 1.8.16's machine gun copy fired, which never shook).
 * Health, physics and every other component stay the cannon's. The differences are logged for the record. */
static const char* const kAllComponents[] = {
    "AbilityComponentData",
    "AbilityWeaponComponentData",
    "AiCharacterComponentData",
    "AiCoverComponentData",
    "AiEnemyComponentData",
    "AiSpawnerComponentData",
    "AiSquadMemberComponentData",
    "AirborneNavigationComponentData",
    "AnimationComponentData",
    "ArcWeaponComponentData",
    "AttachableComponentData",
    "AttackPatternComponentData",
    "AvatarComponentData",
    "BackblastComponentData",
    "BackpackComponentData",
    "BeamWeaponComponentData",
    "BehaviorComponentData",
    "BoidsComponentData",
    "BombardmentComponentData",
    "BugholeComponentData",
    "BuoyancyComponentData",
    "BurrowerComponentData",
    "CarryEffectComponentData",
    "CharacterNameComponentData",
    "CharacterTemplateComponentData",
    "CharacterVoiceComponentData",
    "CollisionEventComponentData",
    "CommanderComponentData",
    "CorpseDecayerComponentData",
    "CurveNavigationComponentData",
    "DamagePropagatorComponentData",
    "DamageZoneShieldComponentData",
    "DangerWarningComponentData",
    "DecorationComponentData",
    "DepositComponentData",
    "DestructibleComponentData",
    "DetectorComponentData",
    "DisplacementComponentData",
    "DormancyComponentData",
    "DrownableComponentData",
    "DynamicLightComponentData",
    "EagleComponentData",
    "EffectReferenceComponentData",
    "EncyclopediaEntryComponentData",
    "EnemyPackageComponentData",
    "EntityBindComponentData",
    "EnvironmentalHazardComponentData",
    "EquipmentComponentData",
    "EquipmentShowcaseComponentData",
    "ExpandableCoverComponentData",
    "ExplorationRewardComponentData",
    "ExplosiveComponentData",
    "ExtractionZoneComponentData",
    "FactionComponentData",
    "FakeGravityMotionComponentData",
    "FakeTankVehicleComponentData",
    "FogMachineComponentData",
    "FoleySoundComponentData",
    "FootstepEventComponentData",
    "FriendlyNpcComponentData",
    "GameEventShipComponentData",
    "GameModeComponentData",
    "GameModeMissionComponentData",
    "GoreComponentData",
    "GroundCheckComponentData",
    "GuidanceTargetComponentData",
    "HealthComponentData",
    "HellpodComponentData",
    "HellpodPayloadComponentData",
    "HellpodRackComponentData",
    "HintTriggerComponentData",
    "HitEffectComponentData",
    "HitReactComponentData",
    "HiveLordComponentData",
    "HiveMindComponentData",
    "HoverComponentData",
    "IdleAbilityComponentData",
    "InteractableComponentData",
    "InteractableMenuScreenComponentData",
    "InteractableMinigameComponentData",
    "InteractableObjectiveTerminalComponentData",
    "InteractableStateSwitchComponentData",
    "InteractorComponentData",
    "InventoryComponentData",
    "JumppackComponentData",
    "KeypadCodeRevealComponentData",
    "LevitationAreaComponentData",
    "LoadoutEntryComponentData",
    "LoadoutPackageComponentData",
    "LocalUnitComponentData",
    "LocomotionComponentData",
    "LoopingSurfaceEffectsComponentData",
    "LootComponentData",
    "LootDropComponentData",
    "MaterialSwapComponentData",
    "MaterialVariablesComponentData",
    "MeleeAttackComponentData",
    "MeleeShieldComponentData",
    "MeleeWeaponComponentData",
    "MinefieldComponentData",
    "MinigameExternalSwitchesComponentData",
    "MinigameStratagemArcadeComponentData",
    "MinigameWaitComponentData",
    "MotionComponentData",
    "MountComponentData",
    "MultiTargetComponentData",
    "MusicIntensifierComponentData",
    "NavigationComponentData",
    "NetworkPhysicsComponentData",
    "NoiseComponentData",
    "NpcDialogueComponentData",
    "ObjectiveCarryComponentData",
    "ObjectiveCarryDeliveryComponentData",
    "ObjectiveCarryDeployAreaComponentData",
    "ObjectiveCollectResourcesComponentData",
    "ObjectiveComponentData",
    "ObjectiveConvoyComponentData",
    "ObjectiveDeliverableVehicleComponentData",
    "ObjectiveDynamicLinkComponentData",
    "ObjectiveEncounterTriggerComponentData",
    "ObjectiveOilRigComponentData",
    "ObjectivePreventInvasionComponentData",
    "ObjectiveRescuePointComponentData",
    "ObjectiveSecureAreaComponentData",
    "ObjectiveShellComponentData",
    "ObjectiveShellRackComponentData",
    "ObjectiveShuttleControllerComponentData",
    "ObjectiveVehicleDeliveryComponentData",
    "ObjectiveWidgetPriorityComponentData",
    "ObstacleComponentData",
    "OrbitalAbilityComponentData",
    "OrbitalTargetPriorityComponentData",
    "OverlapDamageComponentData",
    "PhysicsImpactEffectComponentData",
    "PowerGeneratorComponentData",
    "PowerSwitchComponentData",
    "PowerSwitchTargetComponentData",
    "PoweredDeathSequenceComponentData",
    "PrespawnLocationComponentData",
    "ProjectileWeaponComponentData",
    "RagdollSyncComponentData",
    "RandomSlotComponentData",
    "RaycastSchedulerComponentData",
    "RechargeComponentData",
    "RotationComponentData",
    "RotationSoundPlayerComponentData",
    "RouteNavigationComponentData",
    "SearchlightEnemyComponentData",
    "SeatCollectionComponentData",
    "SeekingMissileComponentData",
    "SensorDangerComponentData",
    "SensorEarComponentData",
    "SensorEyeComponentData",
    "SensorProximityComponentData",
    "ShieldComponentData",
    "ShieldControllerComponentData",
    "ShieldHitFilterComponentData",
    "ShipCustomizationTargetComponentData",
    "ShipMasterComponentData",
    "ShipPropVisibilityComponentData",
    "ShipTeleporterComponentData",
    "ShowOnMapComponentData",
    "SpawnLinkComponentData",
    "SpawnOnPlayersComponentData",
    "SpottableComponentData",
    "SprayWeaponComponentData",
    "SquadTransportComponentData",
    "SquadTransportFormationComponentData",
    "StanceComponentData",
    "StaticPositionComponentData",
    "StatusEffectReceiverComponentData",
    "StatusEffectVolumeComponentData",
    "StickyComponentData",
    "StoryInteractableComponentData",
    "StratagemBlockerComponentData",
    "StratagemScramblerComponentData",
    "TagComponentData",
    "TargetAimConstraintComponentData",
    "TargetableFleetShipComponentData",
    "TargetingComponentData",
    "ThrowableComponentData",
    "ThrowerComponentData",
    "ThrusterGroupComponentData",
    "TrampleComponentData",
    "TransportComponentData",
    "TriggerAreaLogicComponentData",
    "TruthTransmitterFactionComponentData",
    "TurretComponentData",
    "TutorialComponentData",
    "TutorialTargetRangeComponentData",
    "UnitComponentData",
    "UnitCustomizationComponentData",
    "UploadDiscoveryComponentData",
    "VehicleCollisionDamageComponentData",
    "VehicleCollisionInfoComponentData",
    "VehicleComponentData",
    "VehicleCrashComponentData",
    "VehicleElectricsComponentData",
    "VehicleLocomotionComponentData",
    "VehicleMotionComponentData",
    "VehicleShuttleComponentData",
    "VehicleStorageComponentData",
    "VehicleTracksComponentData",
    "VisibilityComponentData",
    "VisibilityMaskComponentData",
    "VistaShipPositionComponentData",
    "VoIntensityComponentData",
    "WarHologramComponentData",
    "WeaponChargeComponentData",
    "WeaponCustomizationComponentData",
    "WeaponDataComponentData",
    "WeaponHeatComponentData",
    "WeaponLaserComponentData",
    "WeaponLinkedAmmoComponentData",
    "WeaponLinkerComponentData",
    "WeaponMagazineComponentData",
    "WeaponReloadComponentData",
    "WeaponRoundsComponentData",
    "WeaponWielderComponentData",
    "WeaponWindUpComponentData",
    "WeatherControlComponentData",
    "WeatheringComponentData",
    "WieldableComponentData",
    "WorldLootManagerComponentData",
    "WoundableComponentData",
    NULL};

typedef struct { uint16_t at, len; } Keep;
static const Keep kKeepPw[] = {
    {0x00, 0x10},   /* projectile, fire rates */
    {0x24, 0x01},   /* infinite ammo */
    {0x28, 0x08},   /* projectile entity (0) */
    {0x34, 0x10},   /* heat */
    {0x7C, 0x04},   /* projectile speed */
    {0x90, 0x05},   /* spin-up, networked fire */
    {0xA0, 0x40},   /* ejection, casings, links, casing sounds (all off) */
    {0xE0, 0x08},   /* the PLAS-39's muzzle flash */
    {0xED, 0x2F},   /* firing sounds (the Scorcher's) */
    {0x210, 0x10},  /* silenced sounds, fire node */
    {0x22C, 0x01},  /* silenced */
    {0x240, 0x04},  /* programmable-ammunition projectile */
    {0, 0}};
static const Keep kKeepWd[] = {{0x90, 0x0C} /* fire modes */, {0, 0}};
static const Keep kKeepTurret[] = {{0x08, 0x1C} /* aim (MirrorSecond) */, {0, 0}};

static void LogDiff(HfMod* mod, const char* what, const uint8_t* a, const uint8_t* b, uint32_t n)
{
    char line[600];
    size_t k = 0;
    int runs = 0;
    for (uint32_t i = 0; i < n; ) {
        if (a[i] == b[i]) { i++; continue; }
        uint32_t j = i;
        while (j < n && (a[j] != b[j] || (j + 4 < n && memcmp(a + j, b + j, 4)))) j++;
        if (k + 24 < sizeof line) k += (size_t)snprintf(line + k, sizeof line - k, " +%X..%X", i, j - 1);
        runs++;
        i = j;
    }
    line[k] = 0;
    HF_API(mod)->log(mod, "plasma gun vs machine gun, %s: %d differing run(s):%s", what, runs, runs ? line : " none");
}

static void AsMachineGun(HfMod* mod, const char* component, uint32_t size, const Keep* keep)
{
    const HfApi* hf = HF_API(mod);
    uint32_t stride = 0;
    const uint8_t* from = (const uint8_t*)hf->component_record(component, MG_GUN, &stride);
    uint8_t* to = (uint8_t*)hf->record(mod, g_mg, component, 25480438u, size);
    if (!from || !to || stride != size) {
        hf->log(mod, "ERROR: %s: no machine gun record to copy (%p, %p, stride %u)", component, (const void*)from, (void*)to, stride);
        return;
    }
    uint8_t saved[1232];
    memcpy(saved, to, size);
    LogDiff(mod, component, to, from, size);
    memcpy(to, from, size);
    for (const Keep* k = keep; k->len; k++) memcpy(to + k->at, saved + k->at, k->len);
}

/* which components the cannon has and the machine gun does not, and the other way round (logged only) */
static void CompareComponents(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    for (int i = 0; kAllComponents[i]; i++) {
        uint32_t s1 = 0, s2 = 0;
        const uint8_t* c = (const uint8_t*)hf->component_record(kAllComponents[i], BASTION_GUN, &s1);
        const uint8_t* m = (const uint8_t*)hf->component_record(kAllComponents[i], MG_GUN, &s2);
        if (!c && !m) continue;
        if (!c || !m) { hf->log(mod, "components: %s only on the %s", kAllComponents[i], c ? "cannon" : "machine gun"); continue; }
        if (s1 == s2 && memcmp(c, m, s1)) hf->log(mod, "components: %s differs between cannon and machine gun (%u bytes)", kAllComponents[i], s1);
    }
}
static void HudInit(HfMod* mod);
static void MirrorTurret(HfMod* mod, const char* why);
static void MirrorSecond(HfMod* mod, const char* why);
void RailTankReady(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    if (!g_tank) return;
    /* 0.1.1: load_package refuses the Bastion's own package (not in HellForge's catalogue), so the stratagem loads it
     * instead (s.package); 0.1.0's stratagem loaded only the Pelican's, and the tracks and barrel drew purple */
    HoldPackage(BASTION_GUN_PACKAGE);
    /* the materials the new barrel may use: the RS-422's and the PLAS-1's (both held; harmless if unused) */
    HoldEntityPackage(mod, "RS-422", HF_ENTITY_RS422_RAILGUN);
    HoldEntityPackage(mod, "PLAS-1", HF_ENTITY_PLAS1_SCORCHER);
    HoldEntityPackage(mod, "PLAS-39", HF_ENTITY_PLAS39_ACCELERATOR_RIFLE);   /* 0.1.2: the barrel is built from its model */
    const HfMount* m = hf_record(mod, g_tank, HfMount);
    if (m) hf->log(mod, "tank mounts: slot 0 %016llx (node %08x), slot 1 %016llx, slot 2 %016llx, slot 3 %016llx, slot 4 %016llx",
        (unsigned long long)m->slot0_entity, m->slot0_attach_node, (unsigned long long)m->slot1_entity,
        (unsigned long long)m->slot2_entity, (unsigned long long)m->slot3_entity, (unsigned long long)m->slot4_entity);
    if (m && m->slot0_entity != g_gun) hf->log(mod, "ERROR: mount slot 0 does not carry the rail gun");
    if (m && m->slot1_entity != g_mg) hf->log(mod, "ERROR: mount slot 1 does not carry the plasma gun");
    if (m) hf->log(mod, "mount nodes: rail gun %08x, plasma gun %08x", m->slot0_attach_node, m->slot1_attach_node);
    const HfProjectileWeapon* pw = hf_record(mod, g_gun, HfProjectileWeapon);
    const HfWeaponMagazine* mg = hf_record(mod, g_gun, HfWeaponMagazine);
    const HfWeaponData* wd = hf_record(mod, g_gun, HfWeaponData);
    if (pw && mg && wd) hf->log(mod, "rail gun: round %u (function %u), %.0f RPM, fire modes %u/%u/%u, magazine type %u: %u rounds "
        "(first %u, pattern %u), spares %u", pw->projectile, pw->weapon_function_projectile_type, pw->fire_rate[1],
        wd->fire_modes[0], wd->fire_modes[1], wd->fire_modes[2], mg->magazine_type, mg->capacity, mg->first_projectile,
        mg->pattern[0], mg->starting_magazines);
    CompareComponents(mod);
    AsMachineGun(mod, "ProjectileWeaponComponentData", 616, kKeepPw);
    AsMachineGun(mod, "WeaponDataComponentData", 1232, kKeepWd);
    AsMachineGun(mod, "TurretComponentData", 76, kKeepTurret);
    PlasmaNodes(mod);
    HudInit(mod);
    MirrorTurret(mod, "entities ready"); MirrorSecond(mod, "entities ready");
}

/* the round's damage row: the Maelstrom's DPS at 1.5 a second; AP stays the RS-422's */
static void Rows(HfMod* mod, HfEvent event, void* user)
{
    (void)event; (void)user;
    const HfApi* hf = HF_API(mod);
    uint8_t* d = g_damage ? (uint8_t*)hf->damage_row(g_damage) : NULL;
    if (!d) { hf->log(mod, "ERROR: the rail round's damage row is unreadable"); return; }
    int32_t was[2], now[2] = {RAIL_DAMAGE, RAIL_DURABLE};
    memcpy(was, d + 4, 8);
    memcpy(d + 4, now, 8);
    hf->log(mod, "rail round %u: damage %u %d / %d durable -> %d / %d (AP %u/%u/%u/%u)", g_round, g_damage, was[0], was[1],
        now[0], now[1], d[12], d[16], d[20], d[24]);
    /* 0.4.0: the HUD icons of the two rounds (a projectile row's +0x10) */
    struct { uint32_t type; const char* icon; const char* what; } icons[2] = {{g_round, ICON_RAIL, "rail round"}, {g_bolt, ICON_PLASMA, "plasma bolt"}};
    for (int i = 0; i < 2; i++) {
        uint8_t* pr = icons[i].type ? (uint8_t*)hf->projectile_row(icons[i].type) : NULL;
        if (!pr) continue;
        uint64_t old, icon = hf->resource_hash(icons[i].icon);
        memcpy(&old, pr + 0x10, 8); memcpy(pr + 0x10, &icon, 8);
        hf->log(mod, "%s %u: HUD icon %016llx -> %016llx", icons[i].what, icons[i].type, (unsigned long long)old, (unsigned long long)icon);
    }
    uint8_t* b = g_boltDamage ? (uint8_t*)hf->damage_row(g_boltDamage) : NULL;
    if (!b) { hf->log(mod, "ERROR: the plasma bolt's damage row is unreadable"); return; }
    int32_t bwas[2], bnow[2] = {BOLT_DAMAGE, BOLT_DURABLE};
    uint32_t ap = BOLT_AP;
    memcpy(bwas, b + 4, 8);
    memcpy(b + 4, bnow, 8);
    memcpy(b + 12, &ap, 4); memcpy(b + 16, &ap, 4); memcpy(b + 20, &ap, 4);   /* the three AP slots the PLAS-1 uses */
    hf->log(mod, "plasma bolt %u: damage %u %d / %d -> %d / %d, AP %u/%u/%u/%u (plus the Scorcher's impact blast)", g_bolt,
        g_boltDamage, bwas[0], bwas[1], bnow[0], bnow[1], b[12], b[16], b[20], b[24]);
}

/* ---- 0.2.2: Armored Overhaul ------------------------------------------------------------------------------------
 * Its Tank MBT Turrets option finds the hull by its unit (the Bastion's, which this tank keeps), so the turret top
 * already turns; but its traverse, elevation and speed changes are written to the Bastion gun's own TurretComponent
 * record (its list of guns by entity), and this gun has a record of its own with the game's limits. So the gun takes
 * the Bastion gun's current aim fields (speeds and limits, +0x08 .. +0x23) whenever a stratagem is called, a mission
 * starts or the gun spawns: whatever Armored Overhaul set (360, 180 or off), or the game's own without it. */
static void MirrorTurret(HfMod* mod, const char* why)
{
    const HfApi* hf = HF_API(mod);
    uint32_t stride = 0;
    const uint8_t* from = (const uint8_t*)hf->component_record("TurretComponentData", BASTION_GUN, &stride);
    HfTurret* to = hf_record(mod, g_gun, HfTurret);
    if (!from || !to) { hf->log(mod, "turret: no record to mirror (%s)", why); return; }
    float now[7], was[7];
    memcpy(now, from + 0x08, sizeof now);
    memcpy(was, (uint8_t*)to + 0x08, sizeof was);
    if (!memcmp(now, was, sizeof now)) return;
    memcpy((uint8_t*)to + 0x08, now, sizeof now);
    hf->log(mod, "turret (%s): the Bastion gun's aim now: yaw %.1f..%.1f (was %.1f..%.1f), pitch %.1f..%.1f, speeds %.1f / %.1f",
        why, now[5], now[6], was[5], was[6], now[3], now[4], now[0], now[1]);
}
static void MirrorSecond(HfMod* mod, const char* why)   /* 0.3.2: the plasma gun aims as the cannon does (they share its node) */
{
    const HfApi* hf = HF_API(mod);
    uint32_t stride = 0;
    const uint8_t* from = (const uint8_t*)hf->component_record("TurretComponentData", BASTION_GUN, &stride);
    HfTurret* to = hf_record(mod, g_mg, HfTurret);
    if (!from || !to) return;
    if (!memcmp(from + 0x08, (uint8_t*)to + 0x08, 28)) return;
    memcpy((uint8_t*)to + 0x08, from + 0x08, 28);
    hf->log(mod, "plasma gun turret (%s): the Bastion cannon's aim taken", why);
}
static void Stratagem(HfMod* mod, const HfEventInfo* event, void* user) { (void)event; (void)user; MirrorTurret(mod, "stratagem called"); MirrorSecond(mod, "stratagem called"); }
static void MissionStart(HfMod* mod, const HfEventInfo* event, void* user) { (void)event; (void)user; MirrorTurret(mod, "mission start"); MirrorSecond(mod, "mission start"); }

/* ---- 0.4.3: the gunner HUD's icons -------------------------------------------------------------------------------
 * The tank HUD (game.dll 0x17BF610) draws the main gun's bar with the icon at its vehicle record's +0x818 (+0x828 in
 * its other mode) and the second gun's with +0x820: the hull's VehicleComponentData (3704-byte records, game.dll
 * 0x4FA7A0), not the rounds' projectile rows. The tank has a record of its own, so its three icons become the slug
 * and the comet: materials of the mod's own (data/007e093ca718ca1a.patch_0) in the vehicle HUD's texture slot
 * (0x5F8113D2), drawing hellforge-data.json's hud_rail / hud_plasma. No hooks. */
#define ICON_MECH_RAIL NAME "icons/mech_rail"
#define ICON_MECH_PLASMA NAME "icons/mech_plasma"
/* 0.4.5: no record of the Bastion's own names those icons (0.4.3, 0.4.4 found none), so the tank HUD's two bar drawers
 * are caught instead. The HUD (game.dll 0x17BF610) asks each gun's rounds (0x742900; the main gun's from +0x17BFB2B
 * and +0x17BFC1E, the second gun's from +0x17BFF91 and +0x17C004F), then draws the main bar (0x17C0880: the icon is its
 * sixth argument) and the second bar (0x17C0AE0: its fourth). For a Hyperion's guns (their entity ids from the spawn
 * events) the icon becomes the slug or the comet; everything else passes through. Checked byte for byte. */
typedef int (*RoundsFn)(void* ctx, uint32_t entity);
typedef uint64_t (*MainBarFn)(void*, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
typedef uint64_t (*SecondBarFn)(void*, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
static RoundsFn g_origCur;
static MainBarFn g_origMain;
static SecondBarFn g_origSecond;
static uintptr_t g_base;
static HfMod* g_hmod;
static volatile uint32_t g_railEntity, g_plasmaEntity;
static volatile DWORD g_mainThread, g_secondThread;
static uint64_t g_iconRail, g_iconPlasma;
static int g_iconLogged[2];

/* The tank HUD asked a gun's rounds (game.dll 0x742900), from `ret`: marks which bar draws next on this thread. Called by
 * the Prism's hook on that function when it is on (one hook per mod on an address), else by this file's own. */
void RailTankRounds(uint32_t entity, uintptr_t ret)
{
    if (g_base) LaserTankRounds(entity, (uint32_t)(ret - g_base));   /* (1.9.1) the TD-115 Cerberus's bars (laser_tank.c) */
    if (!entity || !g_base || (entity != g_railEntity && entity != g_plasmaEntity)) return;
    uint32_t rva = (uint32_t)(ret - g_base);
    if (entity == g_railEntity && (rva == 0x17BFB2Bu || rva == 0x17BFC1Eu)) g_mainThread = GetCurrentThreadId();
    if (entity == g_plasmaEntity && (rva == 0x17BFF91u || rva == 0x17C004Fu)) g_secondThread = GetCurrentThreadId();
}
static __attribute__((noinline)) int Cur(void* ctx, uint32_t entity)
{
    int r = g_origCur(ctx, entity);
    RailTankRounds(entity, (uintptr_t)__builtin_return_address(0));
    return r;
}
static void IconLog(int side, uint64_t was, uint64_t now)
{
    if (g_iconLogged[side] || !g_hmod) return;
    g_iconLogged[side] = 1;
    HF_API(g_hmod)->log(g_hmod, "hud: the %s bar's icon %016llx -> %016llx", side ? "plasma gun" : "rail gun",
        (unsigned long long)was, (unsigned long long)now);
}
static uint64_t MainBar(void* hud, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t icon, uint64_t a7, uint64_t a8)
{
    if (LaserTankBarBegin(0, &a2, &icon)) {   /* (1.9.1) a TD-115 Cerberus laser's bar */
        uint64_t r = g_origMain(hud, a2, a3, a4, a5, icon, a7, a8);
        LaserTankBarEnd();
        return r;
    }
    if (g_mainThread == GetCurrentThreadId()) {
        g_mainThread = 0;
        if ((icon >> 47) != 0 && g_iconRail) { IconLog(0, icon, g_iconRail); icon = g_iconRail; }
    }
    return g_origMain(hud, a2, a3, a4, a5, icon, a7, a8);
}
static uint64_t SecondBar(void* hud, uint64_t a2, uint64_t a3, uint64_t icon, uint64_t a5, uint64_t a6)
{
    if (LaserTankBarBegin(1, NULL, &icon)) {
        uint64_t r = g_origSecond(hud, a2, a3, icon, a5, a6);
        LaserTankBarEnd();
        return r;
    }
    if (g_secondThread == GetCurrentThreadId()) {
        g_secondThread = 0;
        if ((icon >> 47) != 0 && g_iconPlasma) { IconLog(1, icon, g_iconPlasma); icon = g_iconPlasma; }
    }
    return g_origSecond(hud, a2, a3, icon, a5, a6);
}
static void HudInit(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    size_t size = 0;
    g_hmod = mod;
    g_base = hf->module_base("game.dll", &size);
    g_iconRail = hf->resource_hash(ICON_MECH_RAIL);
    g_iconPlasma = hf->resource_hash(ICON_MECH_PLASMA);
    if (!g_base) return;
    struct { uint32_t rva; const char* bytes; void* detour; void** orig; const char* what; } f[3] = {
        {0x742900, "48 89 5C 24 20 55 56 57 48 83 EC 20 3B 15", (void*)Cur, (void**)&g_origCur, "rounds"},
        {0x17C0880, "48 89 5C 24 10 48 89 6C 24 18 56 57 41 56 48 83", (void*)MainBar, (void**)&g_origMain, "the main bar"},
        {0x17C0AE0, "48 89 5C 24 10 48 89 6C 24 18 56 57 41 56 48 83", (void*)SecondBar, (void**)&g_origSecond, "the second bar"},
    };
    int shared = PrismHooksRounds();   /* the Prism's hook on 0x742900 calls RailTankRounds: no second hook there */
    for (int i = shared; i < 3; i++)
        if (!hf->code_matches(g_base + f[i].rva, f[i].bytes)) { hf->log(mod, "hyperion hud: %s (%X) is not as expected: the HUD keeps its icons", f[i].what, f[i].rva); return; }
    for (int i = shared; i < 3; i++)
        if (hf->hook(mod, g_base + f[i].rva, f[i].detour, f[i].orig)) { hf->log(mod, "hyperion hud: hooking %s failed: %s", f[i].what, hf->last_log(mod)); return; }
    hf->log(mod, "hyperion hud: on (the slug and the comet beside the Hyperion's bars; rounds %s)", shared ? "from the Prism's hook" : "hooked here");
}

static void Spawned(HfMod* mod, const HfEventInfo* event, void* user)
{
    (void)user;
    const HfSpawnEvent* s = (const HfSpawnEvent*)event;
    const char* what = s->resource == g_tank ? "tank" : s->resource == g_gun ? "rail gun" : s->resource == g_mg ? "plasma gun" : NULL;
    if (what) HF_API(mod)->log(mod, "spawned: %s (entity %u, %s)", what, s->entity, s->authority ? "ours" : "remote");
    if (s->resource == g_gun) g_railEntity = s->entity;
    if (s->resource == g_mg) g_plasmaEntity = s->entity;
    if (s->resource == g_tank) { MirrorTurret(mod, "tank spawned"); MirrorSecond(mod, "tank spawned"); }
}

int AddRailTank(const HfApi* hf, HfMod* mod)
{
    HfDamage dmg = {sizeof dmg};
    dmg.base = RS422_DAMAGE;
    dmg.name = NAME "rail_damage";
    g_damage = hf->add_damage(mod, &dmg);
    HfProjectile round = {sizeof round};
    round.base = RS422_ROUND;
    round.name = NAME "rail_round";
    round.damage = g_damage;
    g_round = hf->add_projectile(mod, &round);
    if (!g_round || !g_damage) hf->log(mod, "the rail round was refused (%s): the gun fires the RS-422's", hf->last_log(mod));
    else for (int i = 0; i < 3; i++) gunSet[i].value = (HfValue)HF_U32(g_round);
    HfDamage bd = {sizeof bd};
    bd.base = SCORCHER_DAMAGE;
    bd.name = NAME "plasma_bolt_damage";
    g_boltDamage = hf->add_damage(mod, &bd);
    HfProjectile bolt = {sizeof bolt};
    bolt.base = SCORCHER_ROUND;
    bolt.name = NAME "plasma_bolt";
    bolt.damage = g_boltDamage;
    bolt.visual_from = HF_PROJECTILE_PLAS39_ACCELERATOR_RIFLE;   /* 0.3.3: the PLAS-39's bigger bolt and trail (its package is held) */
    g_bolt = hf->add_projectile(mod, &bolt);
    if (!g_bolt || !g_boltDamage) hf->log(mod, "the plasma bolt was refused (%s): the second gun fires the PLAS-1's", hf->last_log(mod));
    else
    {
        for (int i = 0; i < 3; i++) mgSet[i].value = (HfValue)HF_U32(g_bolt);
        PrLinkProjectile(PrBlast(NAME "plasma_bolt_blast", SCORCHER_BLAST, PrDamage(hf, mod, &kBoltBlastDamage), NULL), g_bolt, 0, SCORCHER_BLAST);
    }
    g_tank = hf->register_entity(mod, &tank);   /* registers the gun with it */
    if (!g_tank) { hf->log(mod, "the tank was refused: %s", hf->last_log(mod)); return 1; }
    g_gun = hf->resource_hash(gun.name);
    g_mg = hf->resource_hash(mg.name);

    static uint64_t payload[2];
    payload[0] = g_tank;
    payload[1] = HF_ENTITY_PELICAN_TRANSPORT;
    HfStratagem s = {sizeof s};
    s.base = HF_STRATAGEM_TD220_BASTION_MK_XVI;
    s.name = NAME "railcannon";   /* kept: the stratagem's identity (a saved loadout keeps it) */
    s.title = "Hyperion";            /* shown after the tank's designation: TD-330 Hyperion */
    s.icon = ICON_STRATAGEM;
    s.description = kDescription;
    s.code = "LDURRUL";
    s.payload = payload;
    s.payload_count = 2;
    s.loads_item = HF_ITEM_PLAS39_ACCELERATOR_RIFLE;   /* 0.1.2: the barrel's materials (the PLAS-39 model's) */
    s.package = BASTION_PACKAGE;     /* 0.1.1: the Bastion's package for the mission (0 picked the Pelican's) */
    /* (1.9.0) its editor page (the Bastion's): the tank, and the guns standing for the Bastion's cannon and machine gun.
     * The editor leaves a vehicle's weapon rows off a mod's page for now (fire rate, magazine, turret); with the guns
     * named here they appear once it takes them. The rounds and their damage are in the editor's own lists already. */
    static HfEditorEntity editor[4];
    editor[0] = (HfEditorEntity){g_tank, HF_ENTITY_TD220_BASTION_MK_XVI};
    editor[1] = (HfEditorEntity){g_gun, BASTION_GUN};
    editor[2] = (HfEditorEntity){g_mg, MG_GUN};
    editor[3] = (HfEditorEntity){0};
    s.editor_entities = editor;
    uint32_t type = AddPackStratagem(hf, mod, &s, 14);   /* the pack's supply section, after the EXO-51P Prism */
    if (!type) { hf->log(mod, "the stratagem was refused: %s", hf->last_log(mod)); return 1; }

    HyperionOwnerStart(hf, mod, s.name);   /* (1.8.6) in the loadout only with the PLAS-39's warbond (hyperion_owner.c) */
    hf->on(mod, HF_EVENT_PROJECTILES_READY, Rows, NULL);
    if (!hf->subscribe(mod, HF_ON_STRATAGEM, Stratagem, NULL, 0)) hf->log(mod, "hyperion: no stratagem events: %s", hf->last_log(mod));
    if (!hf->subscribe(mod, HF_ON_MISSION_START, MissionStart, NULL, 0)) hf->log(mod, "hyperion: no mission events: %s", hf->last_log(mod));
    if (!hf->subscribe(mod, HF_ON_SPAWN, Spawned, NULL, 0)) hf->log(mod, "hyperion: no spawn events: %s", hf->last_log(mod));
    hf->log(mod, "TD-330 Hyperion: stratagem %u, tank %016llx, gun %016llx (full auto rail shots, round %u)", type, (unsigned long long)g_tank, (unsigned long long)g_gun, g_round);
    return 0;
}
