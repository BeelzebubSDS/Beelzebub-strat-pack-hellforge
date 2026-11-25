/* (1.9.1) TD-115 Cerberus, the laser tank's 0.6.9 merged into the pack (its working name was Helios): a TD-110 Maelstrom with giblett's twin laser cannon barrel, step 1 (0.1.0).
 *
 * The Maelstrom's gun (mount slot 0) becomes a laser gun wearing the new barrel model (data/9ba626afa44a3aa3.patch_0:
 * the Maelstrom gun's unit, its bones, state machine and animations, renamed to giblett/laser_tank/laser_unit). A second
 * laser gun (slot 1, an invisible copy of the barrel, laser_unit_b) fires from the other barrel when twin = 1.
 *
 * No vanilla tank weapon is a beam, and an entity cannot gain a component its base lacks, so the laser guns are copies
 * of a beam weapon (laser_base in <install>\mods\laser-tank.ini):
 *   sentry   (default) the A/LAS-98 Laser Sentry: a beam, heat, a turret and health of its own; it takes the Maelstrom
 *            gun's turret (aim joints, speeds, limits) and behaviour, so the gunner aims and fires it
 *   handheld the LAS-98 Laser Cannon itself (the Prism's laser arm's base): no turret, no health
 * Slots 2-4 (the Maelstrom's other weapons) are untouched. Step 1 also logs which components each candidate has.
 * Nothing vanilla is changed: every entity is a copy with records of its own (own_all). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <ctype.h>
#include "hellforge_mod.h"
#include <windows.h>
#include "beelzebub.h"
#include "own_beam.h"   /* pack 1.12.0: the guns' own beam and damage */

#define VERSION "0.8.1"   /* (pack 1.10.17: the gunner's EMS press is passed on too (a swallowed press crashed the game at helldivers2.exe+0xd3e4ac); pack 1.10.16: the view further back, steadier turn, the guns aim lower; 0.7.6 pack 1.10.15: the view starts at the front; 0.7.5 pack 1.10.14: the guns start at the front; 0.7.4 pack 1.10.13: the guns follow the aim; 0.7.3 pack 1.10.12: the gunner view; 0.7.2 pack 1.10.11: the driver's EMS; 0.7.1 pack 1.9.2; 0.7.0: laser-tank 0.6.9 as merged into the pack 1.9.1) */
#define NAME "giblett/laser_tank/"

#define MAELSTROM_GUN 0xD58AE6A04EDB10DEull          /* TD-110 Maelstrom / attach_tank_gun (mount slot 0) */
#define MAELSTROM_GUN_PACKAGE 0x534C2C49CA10D168ull  /* HD2Runtime package_residency */
#define MAELSTROM_PACKAGE 0x65EE777B72347CB4ull      /* the Maelstrom's own (its LoadoutPackage) */
#define LAS98_PACKAGE 0xCF1ACDE501CCFA1Bull          /* the LAS-98's: the barrel's laser cannon material, the beam */
#define LAS98_SENTRY_PACKAGE 0x36313BF684C1FD79ull

#define NODE_MUZZLE 0x2c8ece2bu        /* "muzzle": one barrel's mouth (joint 14, x +0.243): the right one, as seen in game */
#define NODE_MUZZLE_2 0xa37c1649u      /* the other's (joint 13, x -0.243): the left one */
/* 0.1.5: the main gun (left click, the left heat bar) fires from the left barrel and the second gun (right click) from
 * the right one; 0.1.4 had them the other way round */
#define NODE_MAIN NODE_MUZZLE_2
#define NODE_SECOND NODE_MUZZLE
/* 0.5.1: the model is turned 180 degrees in its data (data/: the Maelstrom's gun mount takes a barrel along -y; 0.4.3's
 * log: the turret had to turn pi to face forward). Aimed forward, each barrel is where it was when 0.4.x turned it round
 * by pi, so the sides stay as 0.1.5 set them (0.5.0's swap undone). */

static const char kDescription[] = "A heavy tank armed with twin laser cannons and an EMS burst that disrupts enemies around the tank.";
#define ICON_STRATAGEM NAME "icons/cerberus"   /* hellforge-data.json: images/cerberus.png */

static int g_sentry = 1, g_twin = 1;
/* 0.1.4: linked = 0.1.3's (the second beam fires with the first: its trigger set from the main gun's just before its
 * update, the only place it holds, since the game clears it every frame); independent (default) = each its own trigger
 * and heat (the second gun's trigger is the game's: which button sets it is logged) */
static int g_linked = 0;
static float g_targetingRest = 0.0f;   /* -1000: keep */
static int g_tankTrait = 1;   /* tank_trait = 0: 0.3.4's traits without vehicle and tank (off by default) */

static HfEntityDef laserA = {
    .size = sizeof(HfEntityDef),
    .name = NAME "laser_gun",
    .base = HF_ENTITY_ALAS98_LASER_SENTRY,
    .unit = NAME "laser_unit",        /* data/9ba626afa44a3aa3.patch_0 */
    .own_all = 1,
};
static HfEntityDef laserB = {
    .size = sizeof(HfEntityDef),
    .name = NAME "laser_gun_b",
    .base = HF_ENTITY_ALAS98_LASER_SENTRY,
    .unit = NAME "laser_unit_b",      /* data/9ba626afa44a3aa3.patch_1: nothing drawn */
    .own_all = 1,
};
/* ---- 0.2.0: the missile pods (mount slots 3 and 4) fire EMS missiles on Q --------------------------------------------
 * Right click is the second laser now (the Maelstrom's slot 1, the ability weapon that fired the pods, is gone), so the
 * pods are copies of the Maelstrom's own (0x8AFF7F0793A5BCED, ten MLS-4X Commando missiles each, six spare magazines)
 * firing a missile of the tank's own: the Commando's (type 245) with no damage of its own (a copy of its damage row,
 * 237, set to 0) and the A/M-23 EMS Mortar's impact explosion instead of its blast. Q fires them (see QTick). */
#define POD 0x8AFF7F0793A5BCEDull
#define LAUNCHER 0xC36B5B37C058DBDDull   /* the Maelstrom's slot 1: its missile launcher (an ability weapon) */
#define SMOKE 0x3A061009AA31E9CBull   /* the Maelstrom's slot 2: its smoke launcher, the gunner's middle mouse button */
#define COMMANDO_MISSILE 245u
#define COMMANDO_DAMAGE 237u
#define EMS_MORTAR_PACKAGE 0x4666692B63185121ull
/* 0.2.2: HellForge cannot copy the pods (0.2.1's log: "component 21 of the base is not understood"), so they stay the
 * Maelstrom's own, and the missile is changed per shot instead: the projectile weapon's fire (game.dll 0x6128B0;
 * argument 2 the weapon entity, argument 6 the caller's explicit projectile type, 0 for the weapon's own) fires the
 * tank's EMS missile when the weapon is one of a Helios's pods. Other Maelstroms' pods are never touched. */
static uint32_t g_missile, g_missileDamage, g_emsShell;
/* 0.3.0: the Maelstrom's slot 1 (its missile launcher: the ability weapon that fires the pods' missiles, laser-guided,
 * on the gunner's right click) stays. 0.3.1: the second laser takes slot 2 (the driver's smoke launcher, gone), so both
 * missile pods (slots 3, 4) stay; 0.3.0 had it on slot 4 (the right pod), where it fired from the wrong place. The
 * buttons are swapped round in Press below. */
/* 0.3.2: only slots 0 and 1 are aimed by the gunner (0.3.0's laser on slot 4 and 0.3.1's on slot 2 fired from an
 * unturned barrel), so the second laser is back on slot 1 (right click, as in 0.1.4-0.2.x) and the missile launcher
 * moves to slot 2 (the smoke's), attached where it was; middle click fires it (QTick). */
#define SECOND_SLOT 1
#define LAUNCHER_RES 0xC36B5B37C058DBDDull
/* 0.4.0: the missiles are dropped (giblett): slot 2 is the Maelstrom's smoke launcher again (middle click), its volley
 * also raising an EMS field around the tank (SmokeTick), and the missile pods (slots 3, 4) are taken off (Ready). */
/* 0.6.4: the smoke launcher is a copy of the Maelstrom's (its records our own), so its smoke can go without touching the
 * Maelstrom's: its projectile the EMS shell, its launch effects (ProjectileWeapon +0x48 / +0x50) off (Ready) */
static HfEntityDef smokeE = {
    .size = sizeof(HfEntityDef),
    .name = NAME "ems_launcher",
    .base = 0x3A061009AA31E9CBull,
    .own_all = 1,
};
static HfMountDef tankMounts[4] = {{.slot = 0, .entity = &laserA}, {.slot = SECOND_SLOT, .entity = &laserB}, {.slot = 2, .entity = &smokeE}, {0}};
static const HfEntityDef tank = {
    .size = sizeof(HfEntityDef),
    .name = NAME "tank",
    .base = HF_ENTITY_TD110_MAELSTROM,
    .mount = tankMounts,
    .own_all = 1,
    .designation = "TD-115",
    .title = "Cerberus",
    .description = kDescription,
};

static HfRef g_tank, g_a, g_b, g_smokeCopy;
static uint32_t g_ownBeam;   /* 0.8.0: the guns' own beam type (own_beam.h), 0 on HellForge 0.4 */
#define IS_SMOKE(r) ((r) == SMOKE || (g_smokeCopy && (r) == g_smokeCopy))
typedef struct { uint32_t a, b, tank, pod[2], smoke, aw; int logged; uint8_t last, lastB, qHeld, rHeld, emsWanted, emsLeft, aiOff, spun, woken, sinkInit; ULONGLONG wakeAt; int wakes; int spares[2]; uint8_t overheated[2], spent[2]; float swapIn[2]; ULONGLONG smokeAt, awAt, born, emsAt; int tlog; float emsAtPos[3]; } Pair;
#define PAIRS 16
static Pair g_pairs[PAIRS];
static void TriggerInit(HfMod* mod);
static void TwinHooks(HfMod* mod);
static void TurretInit(HfMod* mod);
static void AimInit(HfMod* mod);
static void XformInit(HfMod* mod);
static void WieldInit(HfMod* mod);
static void TargetingInit(HfMod* mod);
static void SinkInit(HfMod* mod);
static void HudInit(HfMod* mod);
static void ViewInit(HfMod* mod);
#define SPARES 2   /* 0.6.9: 2 spares (giblett), 3 before */
static void QHooks(HfMod* mod);
static void Heat(HfMod* mod, const char* what, HfRef gun);
static volatile uint32_t g_localWeapon;
static uint64_t g_ltPackages[8];
static int g_ltPackageCount;
static void LtHoldPackage(uint64_t package)
{
    for (int i = 0; i < g_ltPackageCount; i++) if (g_ltPackages[i] == package) return;
    if (package && g_ltPackageCount < 8) g_ltPackages[g_ltPackageCount++] = package;
}

static const char* const kAllComponents[] = {   /* (shared: LtAllComponents) */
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



static void LogHex(HfMod* mod, const char* what, const uint8_t* r, uint32_t n)
{
    char hex[600]; size_t k = 0;
    for (uint32_t j = 0; j < n && k + 3 < sizeof hex; j++) k += (size_t)snprintf(hex + k, sizeof hex - k, "%02x", r[j]);
    hex[k] = 0;
    HF_API(mod)->log(mod, "%s (%u bytes): %s", what, n, hex);
}
static void Components(HfMod* mod, const char* what, uint64_t entity)
{
    const HfApi* hf = HF_API(mod);
    char line[3000];
    size_t k = 0;
    int n = 0;
    for (int i = 0; kAllComponents[i]; i++) {
        uint32_t stride = 0;
        if (!hf->component_record(kAllComponents[i], entity, &stride)) continue;
        const char* c = kAllComponents[i];
        size_t len = strlen(c) - (strlen(c) > 13 && !strcmp(c + strlen(c) - 13, "ComponentData") ? 13 : 0);
        if (k + len + 3 < sizeof line) { line[k++] = ' '; memcpy(line + k, c, len); k += len; }
        n++;
    }
    line[k] = 0;
    hf->log(mod, "components of %s (%016llx): %d:%s", what, (unsigned long long)entity, n, line);
}

/* the whole of a record of the Maelstrom gun's in ours (where both have one) */
static void TakeMaelstroms(HfMod* mod, const char* what, HfRef to, const char* component, uint32_t size)
{
    const HfApi* hf = HF_API(mod);
    uint32_t stride = 0;
    const uint8_t* from = (const uint8_t*)hf->component_record(component, MAELSTROM_GUN, &stride);
    uint8_t* own = (uint8_t*)hf->record(mod, to, component, 25480438u, size);
    if (!from || !own || stride != size) { hf->log(mod, "%s: %s not taken from the Maelstrom gun (theirs %s, ours %s)", what,
        component, from ? "found" : "none", own ? "found" : "none"); return; }
    int same = !memcmp(own, from, size);
    memcpy(own, from, size);
    hf->log(mod, "%s: the Maelstrom gun's %s taken (%s)", what, component, same ? "already the same" : "changed");
}

/* 0.1.1: Armored Overhaul's turret options are written (in the game's Lua, after start-up) to the Maelstrom gun's own
 * Turret record, its speeds and limits (+0x08..+0x23); ours were the game's, so the turret pointed off. So the laser
 * guns take the Maelstrom gun's current record again whenever a stratagem is called, a mission starts or one spawns. */
/* 0.5.5: the barrel model's turning bone is "laser_traverse" (data/: "traverse" is a node at the left barrel's mouth,
 * for Armored Overhaul's turret, which turns the hull's turret to the gun's node of that name), so the laser guns'
 * Turret records name it instead of "traverse" (+0x04, +0x48: the Maelstrom gun's turret's bones) */
#define BONE_TRAVERSE 0x20e44d27u
#define BONE_LASER_TRAVERSE 0x1ff1e79du
static void Retarget(uint8_t* turret)
{
    (void)turret; return;   /* 0.5.6: off (the model's bones are as exported again) */
    for (int o = 0; o + 4 <= 76; o += 4) { uint32_t v; memcpy(&v, turret + o, 4); if (v == BONE_TRAVERSE) { v = BONE_LASER_TRAVERSE; memcpy(turret + o, &v, 4); } }
}
static int g_front;               /* 0.7.4: the game's turret arc was limited (no Armored Overhaul full turn): FrontTick */
static float g_gunArc = 0.0f;     /* gun_arc in laser-tank.ini: degrees each side of the front (180: no limit; 0, the default: the Maelstrom gun's own) */
static float g_gunDown = 20.0f;   /* 0.7.7: gun_down in laser-tank.ini: how far the guns aim down, in degrees */
static float g_maelArc = 20.0f;   /* 0.7.6: half the Maelstrom gun's arc, from its Turret record */
static void MirrorTurret(HfMod* mod, HfRef gun, const char* what, const char* why)
{
    const HfApi* hf = HF_API(mod);
    uint32_t stride = 0;
    const uint8_t* from = (const uint8_t*)hf->component_record("TurretComponentData", MAELSTROM_GUN, &stride);
    uint8_t* own = gun ? (uint8_t*)hf->record(mod, gun, "TurretComponentData", 25480438u, 76) : NULL;
    if (!from || !own || stride != 76) return;
    uint8_t want[76]; memcpy(want, from, 76); Retarget(want);
    {   /* 0.5.6: the barrel faces forward at a turn of half a turn (0.4.3, 0.5.4's logs: yaw pi), so a turret limited to an
         * arc (the game's 20 degrees each side, Armored Overhaul's 180 choice) had its arc moved round by 180 degrees.
         * 0.7.4: an arc moved round (160..200) is past the turret's -180..180, so aimed at the front the gun turned to the
         * arc's far end (it followed the aim only when looking back). A limited arc is now a full turn, as Armored
         * Overhaul's, and FrontTick keeps the barrel within gun_arc degrees of the front itself (the view: CameraTick) */
        float lo, hi; memcpy(&lo, want + 0x1C, 4); memcpy(&hi, want + 0x20, 4);
        if (hi - lo < 359.0f) {
            g_front = 1; g_maelArc = (hi - lo) * 0.5f; lo = -180.0f; hi = 180.0f; memcpy(want + 0x1C, &lo, 4); memcpy(want + 0x20, &hi, 4);
            /* 0.7.7: the game's guns go only 3 degrees down (+0x14 pitch min, +0x18 max): down to gun_down degrees */
            float pmin; memcpy(&pmin, want + 0x14, 4);
            if (pmin > -g_gunDown) { pmin = -g_gunDown; memcpy(want + 0x14, &pmin, 4); }
        }
        else g_front = 0;
    }
    if (!memcmp(own, want, 76)) return;
    float now[7], was[7];
    memcpy(now, from + 0x08, sizeof now); memcpy(was, own + 0x08, sizeof was);
    memcpy(own, want, 76);
    hf->log(mod, "turret (%s, %s): the Maelstrom gun's now: yaw %.1f..%.1f (was %.1f..%.1f), pitch %.1f..%.1f, speeds %.1f / %.1f",
        what, why, now[5], now[6], was[5], was[6], now[3], now[4], now[0], now[1]);
}
static void MirrorAll(HfMod* mod, const char* why);

static void SetNode(HfMod* mod, const char* what, HfRef entity, const char* component, uint32_t size, uint32_t off, uint32_t value)
{
    const HfApi* hf = HF_API(mod);
    uint8_t* r = hf->record(mod, entity, component, 25480438u, size);
    if (!r) { hf->log(mod, "node: %s has no %s", what, component); return; }
    uint32_t v; memcpy(&v, r + off, 4);
    if (!v) { hf->log(mod, "node: %s %s +0x%X is 0: left alone", what, component, off); return; }
    memcpy(r + off, &value, 4);
    hf->log(mod, "node: %s %s +0x%X %08x -> %08x", what, component, off, v, value);
}

static void DropScope(HfMod* mod, const char* what, HfRef entity)
{
    const HfApi* hf = HF_API(mod);
    uint8_t* r = hf->record(mod, entity, "WeaponDataComponentData", 25480438u, 1232);
    if (!r) return;
    uint32_t node; memcpy(&node, r + 0x1DC, 4);
    if (node != 0x4d25685au) return;
    memset(r + 0x1D4, 0, 0x1F0 - 0x1D4);
    hf->log(mod, "node: %s scope attachment removed", what);
}

static void Gun(HfMod* mod, const char* what, HfRef gun, uint32_t node)
{
    const HfApi* hf = HF_API(mod);
    if (g_sentry) {
        TakeMaelstroms(mod, what, gun, "TurretComponentData", 76);

        TakeMaelstroms(mod, what, gun, "BehaviorComponentData", 12);
    }
    /* 0.1.1: the sentry's beam sounds are in its own package, which HellForge cannot load (0.1.0: a silent beam), so
     * the beam record's look and sound (+0x00..+0x63) become the handheld LAS-98's, whose package the stratagem loads */
    if (g_sentry) {
        uint32_t stride = 0;
        const uint8_t* las = (const uint8_t*)hf->component_record("BeamWeaponComponentData", HF_ENTITY_LAS98_LASER_CANNON, &stride);
        uint8_t* own = hf->record(mod, gun, "BeamWeaponComponentData", 25480438u, 120);
        if (las && own && stride == 120) {
            int diff = 0;
            for (int i = 0; i < 0x64; i++) diff += own[i] != las[i];
            memcpy(own, las, 0x64);
            hf->log(mod, "%s: the LAS-98's beam look and sound taken (%d bytes differed)", what, diff);
        } else hf->log(mod, "ERROR: %s: the LAS-98's beam record could not be copied", what);
    }
    OwnBeamSet(hf, mod, what, gun, g_ownBeam);   /* 0.8.0: after the LAS-98's look and sound (both bases) */
    SetNode(mod, what, gun, "BeamWeaponComponentData", 120, 0x4C, node);
    /* 0.2.5: the barrel still drops in pointing backwards with the Targeting change (0.2.4), so the Unit record (what
     * spawns and how) becomes the Maelstrom gun's too, its unit resource kept ours; and the sentry's deployed lifetime
     * (HellpodPayload +0x04: a sentry's time before it leaves) is made endless */
    if (g_sentry) {
        uint32_t s1 = 0, s2 = 0;
        const uint8_t* mu = (const uint8_t*)hf->component_record("UnitComponentData", MAELSTROM_GUN, &s1);
        uint8_t* ou = (uint8_t*)hf->component_record("UnitComponentData", gun, &s2);
        if (mu && ou && s1 == 136 && s2 == 136) {
            uint8_t saved[136]; memcpy(saved, ou, 136);
            LogHex(mod, "the Maelstrom gun's Unit", mu, 136);
            LogHex(mod, what, ou, 136);
            memcpy(ou, mu, 136);
            uint64_t mine = 0;
            for (int i = 0; i + 8 <= 136; i += 4) {
                uint64_t v; memcpy(&v, ou + i, 8);
                if (v == MAELSTROM_GUN) { uint64_t o; memcpy(&o, saved + i, 8); memcpy(ou + i, &o, 8); mine = o; hf->log(mod, "%s: Unit +0x%X keeps our unit %016llx", what, i, (unsigned long long)o); }
            }
            if (!mine) { memcpy(ou, saved, 136); hf->log(mod, "%s: the Maelstrom gun's Unit names no unit of its id: left as it was", what); }
            else hf->log(mod, "%s: the Maelstrom gun's Unit record taken", what);
        } else hf->log(mod, "%s: Unit records not found (%p %u, %p %u)", what, (const void*)mu, s1, (void*)ou, s2);
        uint32_t ts = 0;
        uint64_t* tags = (uint64_t*)hf->component_record("TagComponentData", gun, &ts);
        if (tags && ts == 544) {   /* the Maelstrom gun has no tags at all: neither does the laser gun now */
            int n = 0; while (n < 64 && tags[n]) n++;
            hf->log(mod, "%s: its %d sentry tag(s) cleared (first %016llx)", what, n, (unsigned long long)tags[0]);
            memset(tags, 0, 544);
        }
        uint32_t hs = 0;
        const uint8_t* hpr = (const uint8_t*)hf->component_record("HellpodPayloadComponentData", gun, &hs);
        if (hpr) LogHex(mod, "its HellpodPayload", hpr, hs);
        HfHellpodPayload* hp = hf_record(mod, gun, HfHellpodPayload);
        if (hp) { hf->log(mod, "%s: deployed lifetime %.1f s -> endless", what, hp->lifetime); if (hp->lifetime > 0.0f) hp->lifetime = 1.0e9f; }
    }
    /* 0.1.3: the sentry's own eyes off (no range: it never picks a target of its own), and its turret and targeting
     * records logged: the turret spawns facing away (0.1.1, 0.1.2) though its Turret record is the Maelstrom gun's */
    if (g_sentry) {
        HfSensorEye* eye = hf_record(mod, gun, HfSensorEye);
        if (eye) { hf->log(mod, "%s: sensor ranges %.1f / %.1f / %.1f -> 0", what, eye->range, eye->side_range, eye->rear_range);
            eye->range = eye->side_range = eye->rear_range = 0.0f; }
        /* 0.2.1: with Armored Overhaul off the hull's turret drops in facing forward and the barrel backwards: the gun
         * starts turned 180 degrees, though its Turret record is the Maelstrom gun's. The sentry's Targeting record
         * (+0x10 90, +0x14 180: its arc and its rest heading?) is what a sentry has and the Maelstrom gun has not; its
         * +0x14 becomes 0 (targeting_rest in laser-tank.ini: any angle, or "keep") */
        uint32_t tst = 0;   /* (0.2.3: record() refuses components without mappings, so 0.2.1 and 0.2.2 never wrote it) */
        uint8_t* tg = (uint8_t*)hf->component_record("TargetingComponentData", gun, &tst);
        if (tst != 64) tg = NULL;
        if (tg && g_targetingRest > -1000.0f) {
            float was; memcpy(&was, tg + 0x14, 4);
            memcpy(tg + 0x14, &g_targetingRest, 4);
            hf->log(mod, "%s: Targeting +0x14 %.1f -> %.1f", what, was, g_targetingRest);
        }
        static const char* const dump[] = {"TurretComponentData", "TargetingComponentData", "SensorEyeComponentData"};
        for (int i = 0; i < 3; i++) {
            uint32_t st = 0;
            const uint8_t* r = (const uint8_t*)hf->component_record(dump[i], HF_ENTITY_ALAS98_LASER_SENTRY, &st);
            char hex[700]; size_t k = 0;
            for (uint32_t j = 0; r && j < st && j < 160 && k + 3 < sizeof hex; j++) k += (size_t)snprintf(hex + k, sizeof hex - k, "%02x", r[j]);
            hex[k] = 0;
            hf->log(mod, "the sentry's %s (%u bytes): %s", dump[i], st, r ? hex : "none");
        }
        uint32_t st = 0;
        const uint8_t* r = (const uint8_t*)hf->component_record("TurretComponentData", MAELSTROM_GUN, &st);
        char hex[200]; size_t k = 0;
        for (uint32_t j = 0; r && j < st && k + 3 < sizeof hex; j++) k += (size_t)snprintf(hex + k, sizeof hex - k, "%02x", r[j]);
        hex[k] = 0;
        hf->log(mod, "the Maelstrom gun's TurretComponentData: %s", hex);
    }
    SetNode(mod, what, gun, "WeaponDataComponentData", 1232, 0xCC, node);
    SetNode(mod, what, gun, "WeaponDataComponentData", 1232, 0x12C, node);
    SetNode(mod, what, gun, "WeaponHeatComponentData", 592, 0x1F4, node);
    DropScope(mod, what, gun);
    const HfBeamWeapon* bw = hf_record(mod, gun, HfBeamWeapon);
    if (bw) hf->log(mod, "%s: beam fire mode %u, %d RPM, %d beams a pulse of %.2f s", what, bw->fire_mode, bw->fire_rate, bw->pulse_beams, bw->pulse_seconds);
    const uint8_t* h = hf->record(mod, gun, "WeaponHeatComponentData", 25480438u, 592);
    if (h) { float f[4]; memcpy(f, h, 4); hf->log(mod, "%s: heat record present (level 1 at %.1f)", what, f[0]); }
}

static void Ready(HfMod* mod, HfEvent event, void* user)
{
    (void)event; (void)user;
    const HfApi* hf = HF_API(mod);
    LtHoldPackage(MAELSTROM_GUN_PACKAGE);
    LtHoldPackage(LAS98_PACKAGE);
    LtHoldPackage(LAS98_SENTRY_PACKAGE);
    LtHoldPackage(EMS_MORTAR_PACKAGE);   /* the EMS field's effects */
    for (int i = 0; i < g_ltPackageCount; i++)
        if (!hf->load_package(mod, g_ltPackages[i]))
            hf->log(mod, "package %016llx could not be loaded: %s", (unsigned long long)g_ltPackages[i], hf->last_log(mod));
    Components(mod, "the Maelstrom gun", MAELSTROM_GUN);
    Components(mod, "the Bastion gun", 0x1FA1F596769225C2ull);
    Components(mod, "the A/LAS-98 sentry", HF_ENTITY_ALAS98_LASER_SENTRY);
    Components(mod, "the LAS-98", HF_ENTITY_LAS98_LASER_CANNON);
    Components(mod, "the laser gun", g_a);
    uint32_t mstride = 0;
    const HfMount* bm = (const HfMount*)hf->component_record("MountComponentData", HF_ENTITY_TD110_MAELSTROM, &mstride);
    if (bm) Components(mod, "the Maelstrom's slot 1", bm->slot1_entity);
    HfMount* m = hf_record(mod, g_tank, HfMount);
    if (m) {
        if (g_twin && m->slot1_entity == g_b && m->slot1_attach_node != m->slot0_attach_node) {
            hf->log(mod, "mount: slot 1 node %08x -> %08x (the main gun's)", m->slot1_attach_node, m->slot0_attach_node);
            m->slot1_attach_node = m->slot0_attach_node;
        }
        uint32_t vs = 0;
        const uint8_t* vm = (const uint8_t*)hf->component_record("MountComponentData", HF_ENTITY_TD110_MAELSTROM, &vs);
        if (m->slot3_entity || m->slot4_entity) {
            hf->log(mod, "mount: the missile pods (slots 3, 4: %016llx, %016llx) taken off", (unsigned long long)m->slot3_entity, (unsigned long long)m->slot4_entity);
            m->slot3_entity = 0; m->slot4_entity = 0;
        }
        if (vm && vs == 120 && m->slot2_entity == LAUNCHER_RES) {   /* the launcher attached as the Maelstrom's slot 1 is */
            memcpy((uint8_t*)m + 0x38, vm + 0x20, 16);
            hf->log(mod, "mount: the missile launcher on slot 2, attached at node %08x (the Maelstrom's slot 1)", m->slot2_attach_node);
        }
        hf->log(mod, "tank mounts: slot 0 %016llx (node %08x), slot 1 %016llx (node %08x), slot 2 %016llx, slot 3 %016llx, slot 4 %016llx",
            (unsigned long long)m->slot0_entity, m->slot0_attach_node, (unsigned long long)m->slot1_entity, m->slot1_attach_node,
            (unsigned long long)m->slot2_entity, (unsigned long long)m->slot3_entity, (unsigned long long)m->slot4_entity);
        if (m->slot0_entity != g_a) hf->log(mod, "ERROR: mount slot 0 does not carry the laser gun");
    } else hf->log(mod, "ERROR: the tank has no mount record");
    Gun(mod, "laser gun", g_a, NODE_MAIN);
    TriggerInit(mod);
    if (g_twin) TwinHooks(mod);
    TurretInit(mod);
    AimInit(mod);
    XformInit(mod);
    WieldInit(mod);
    TargetingInit(mod);
    SinkInit(mod);
    HudInit(mod);
    /* research (0.3.5): which hull component says which mount slots the gunner aims (only 0 and 1 turn) */
    static const struct { const char* n; uint64_t e; } veh[] = {{"the Maelstrom", HF_ENTITY_TD110_MAELSTROM},
        {"the Bastion", HF_ENTITY_TD220_BASTION_MK_XVI}, {"the Cerberus", 0}};
    static const char* const comps[] = {"SeatCollectionComponentData", "TargetAimConstraintComponentData", "WeaponWielderComponentData",
        "VehicleComponentData", "WieldableComponentData", "FakeTankVehicleComponentData"};
    for (int i = 0; i < 3; i++) {
        uint64_t e = veh[i].e ? veh[i].e : g_tank;
        Components(mod, veh[i].n, e);
        for (int c = 0; c < 6; c++) {
            uint32_t vs = 0;
            const uint8_t* v = (const uint8_t*)hf->component_record(comps[c], e, &vs);
            if (!v) continue;
            for (uint32_t o = 0; o < vs && o < 8192; o += 512) {
                char hex[1100]; size_t k = 0;
                for (uint32_t q = o; q < vs && q < o + 512; q++) k += (size_t)snprintf(hex + k, sizeof hex - k, "%02x", v[q]);
                hex[k] = 0;
                hf->log(mod, "record %s of %s (%u bytes) +%04X: %s", comps[c], veh[i].n, vs, o, hex);
            }
        }
    }
    for (int c = 0; c < 6; c++) {   /* the guns and the launcher too */
        uint32_t vs = 0;
        static const uint64_t ents[] = {MAELSTROM_GUN, LAUNCHER_RES, 0x1FA1F596769225C2ull, 0x439F9E65C18567DAull};
        for (int x = 0; x < 4; x++) {
            const uint8_t* v = (const uint8_t*)hf->component_record(comps[c], ents[x], &vs);
            if (!v) continue;
            char hex[1100]; size_t k = 0;
            for (uint32_t q = 0; q < vs && q < 512; q++) k += (size_t)snprintf(hex + k, sizeof hex - k, "%02x", v[q]);
            hex[k] = 0;
            hf->log(mod, "record %s of %016llx (%u bytes): %s", comps[c], (unsigned long long)ents[x], vs, hex);
        }
    }
    Components(mod, "the launcher", LAUNCHER_RES);
    Components(mod, "the smoke launcher", SMOKE);
    if (g_smokeCopy) {
        uint8_t* pw = hf->record(mod, g_smokeCopy, "ProjectileWeaponComponentData", 25480438u, 616);
        if (pw) {
            uint32_t was; memcpy(&was, pw, 4);
            if (g_emsShell) memcpy(pw, &g_emsShell, 4);
            uint64_t e1, e2; memcpy(&e1, pw + 0x48, 8); memcpy(&e2, pw + 0x50, 8);
            memset(pw + 0x48, 0, 0x10);
            /* 0.6.5: still smoke: its other resource (+0x238, beside a node at +0x240) off too */
            /* (0.6.7 cleared the resource at +0x21C: the game crashed as the tank landed. Left alone: the launcher is
             * never pressed now) */
            hf->log(mod, "EMS launcher: projectile %u -> %u, launch effects %016llx / %016llx off", was, g_emsShell, (unsigned long long)e1, (unsigned long long)e2);
        } else hf->log(mod, "EMS launcher: no projectile weapon record of its own (%s)", hf->last_log(mod));
    } else hf->log(mod, "EMS launcher: not ours (the Maelstrom's smoke launcher is on the tank)");
    for (int i = 0; kAllComponents[i]; i++) {   /* 0.6.3: research: where its smoke is */
        uint32_t st = 0;
        const uint8_t* r = (const uint8_t*)hf->component_record(kAllComponents[i], SMOKE, &st);
        if (!r) continue;
        for (uint32_t o = 0; o < st && o < 0x400; o += 256) {
            char hex[600]; size_t k = 0;
            for (uint32_t q = o; q < st && q < o + 256; q++) k += (size_t)snprintf(hex + k, sizeof hex - k, "%02x", r[q]);
            hex[k] = 0;
            hf->log(mod, "smoke launcher %s (%u bytes) +%03X: %s", kAllComponents[i], st, o, hex);
        }
    }
    QHooks(mod);
    Heat(mod, "laser gun", g_a);
    if (g_twin) { Gun(mod, "second laser gun", g_b, NODE_SECOND); Heat(mod, "second laser gun", g_b); }
}

static void MirrorAll(HfMod* mod, const char* why)
{
    if (!g_sentry) return;
    MirrorTurret(mod, g_a, "laser gun", why);
    if (g_twin) MirrorTurret(mod, g_b, "second laser gun", why);
}
static void Stratagem(HfMod* mod, const HfEventInfo* event, void* user) { (void)event; (void)user; MirrorAll(mod, "stratagem called"); }
static uint32_t g_gunNet[16];   /* the Cerberus guns' network ids (Spawned; DamagePre) */
static void MissionStart(HfMod* mod, const HfEventInfo* event, void* user) { (void)event; (void)user; memset(g_pairs, 0, sizeof g_pairs); memset(g_gunNet, 0, sizeof g_gunNet); /* 1.10.18: last mission's guns' ids no longer match */ g_localWeapon = 0; MirrorAll(mod, "mission start"); }

/* ---- 0.1.2: both beams on the main trigger -----------------------------------------------------------------------
 * A beam fires while its weapon's trigger byte is set: the beam update (game.dll 0x83E200) reads it at +0x83E488 from
 * the weapon state table [game.dll+0x3326660] (an entity hash: keys +0x28, capacity +0x30, empty +0x34, multiplier
 * +0x38; the bytes at +0x58, one a weapon). The gunner's trigger sets the main gun's (slot 0); the second gun's is set
 * here to the same every frame, so both beams fire together. Every machine running the mod does this for every Helios
 * it sees (the main gun's byte is the one the game sends across the network). Checked byte for byte before use. */
#define RVA_TRIGGER_LOAD 0x83E42Fu
static uintptr_t g_triggerSlot;

static void TriggerInit(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    size_t size = 0;
    uintptr_t base = hf->module_base("game.dll", &size);
    if (!base || !hf->code_matches(base + RVA_TRIGGER_LOAD, "48 8B 1D 2A 82 AE 02 74 45 44 8B 4B 30 41 8B D4 44 8B 53 38 44 0F AF D0")
        || !hf->code_matches(base + 0x83E484u, "48 8B 43 58 44 38 24 01 74 10 41 B6 01")) {
        hf->log(mod, "twin: the beam trigger (game.dll+%X) is not as expected: the second beam fires on its own button", RVA_TRIGGER_LOAD);
        return;
    }
    int32_t disp; memcpy(&disp, (const void*)(base + RVA_TRIGGER_LOAD + 3), 4);
    g_triggerSlot = base + RVA_TRIGGER_LOAD + 7 + (intptr_t)disp;
    hf->log(mod, "twin: the weapon trigger table pointer at game.dll+%llX", (unsigned long long)(g_triggerSlot - base));
}

static uint8_t* Trigger(uint32_t entity)
{
    if (!g_triggerSlot || !entity) return NULL;
    uint8_t* t = *(uint8_t* const*)g_triggerSlot;
    if (!t) return NULL;
    uint32_t cap = *(const uint32_t*)(t + 0x30), empty = *(const uint32_t*)(t + 0x34), mul = *(const uint32_t*)(t + 0x38);
    const uint32_t* keys = *(const uint32_t* const*)(t + 0x28);
    uint8_t* bytes = *(uint8_t* const*)(t + 0x58);
    if (!cap || (cap & (cap - 1)) || cap > (1u << 22) || !keys || !bytes) return NULL;
    uint32_t mask = cap - 1, start = mul * entity;
    for (uint32_t i = 0; i < cap; i++) {
        uint32_t k = (start + i) & mask, key = keys[k * 2];
        if (key == empty) return NULL;
        if (key == entity) { uint32_t idx = keys[k * 2 + 1]; return idx == 0xFFFFFFFFu ? NULL : bytes + idx; }
    }
    return NULL;
}

static void TwinTick(HfMod* mod, float dt, void* user)
{
    (void)dt; (void)user;
    if (!g_triggerSlot) return;
    for (int i = 0; i < PAIRS; i++) {
        Pair* p = &g_pairs[i];
        if (!p->a || !p->b) continue;
        uint8_t* ta = Trigger(p->a);
        uint8_t* tb = Trigger(p->b);
        if (!ta || !tb) continue;
        if (!p->logged) { p->logged = 1; HF_API(mod)->log(mod, "twin: guns %u and %u paired (trigger bytes %u, %u)", p->a, p->b, *ta, *tb); }
        if (*ta != p->last && p->logged < 12) { p->logged++; HF_API(mod)->log(mod, "twin: gun %u trigger %u -> %u", p->a, p->last, *ta); }
        p->last = *ta;
        if (g_linked && *tb != *ta) *tb = *ta;
    }
}

/* ---- 0.1.3: 0.1.2 set the second gun's trigger (its log: paired, the main gun's trigger 0 -> 1), but it never fired.
 * So, in the game's own order: the beam update (game.dll 0x83E200, called per beam weapon: its descriptor
 * [[arg1 + 0x58] + index * 8], the entity at +8) sets the second gun's trigger from the main gun's just before it runs,
 * and the weapon's can-fire question (0x744AD0: the weapon state table, the entity) answers for a second gun as for its
 * main gun when its own says no (its log says when, and the first time). */
typedef uint64_t (*BeamUpdateFn)(void* sub, uint32_t index, float dt);
typedef uint8_t (*CanFireFn)(void* table, uint32_t entity);
static BeamUpdateFn g_origBeam;
static CanFireFn g_origCanFire;
static HfMod* g_mod;
static int g_canFireLogged, g_beamLogged;

static Pair* PairOfB(uint32_t entity)
{
    if (!entity) return NULL;
    for (int i = 0; i < PAIRS; i++) if (g_pairs[i].b == entity && g_pairs[i].a) return &g_pairs[i];
    return NULL;
}

static uint64_t BeamUpdate(void* sub, uint32_t index, float dt)
{
    uint8_t* const* descs = sub ? *(uint8_t* const* const*)((uint8_t*)sub + 0x58) : NULL;
    const uint8_t* d = descs ? descs[index] : NULL;
    Pair* p = d ? PairOfB(*(const uint32_t*)(d + 8)) : NULL;
    if (p) {
        uint8_t* ta = Trigger(p->a);
        uint8_t* tb = Trigger(p->b);
        if (ta && tb) {
            if (g_linked) {
                if (*ta && g_beamLogged < 6) { g_beamLogged++; HF_API(g_mod)->log(g_mod, "twin: second gun %u updated with the trigger held (its byte was %u)", p->b, *tb); }
                *tb = *ta;
            } else if (*tb != p->lastB) {
                if (g_beamLogged < 40) { g_beamLogged++; HF_API(g_mod)->log(g_mod, "twin: second gun %u trigger %u -> %u (main gun's %u)", p->b, p->lastB, *tb, *ta); }
                p->lastB = *tb;
            }
        }
    }
    return g_origBeam(sub, index, dt);
}

static int Spent(uint32_t entity)   /* (0.6.4: or changing its heatsink) */
{
    for (int i = 0; i < PAIRS && entity; i++) {
        if (g_pairs[i].a == entity) return g_pairs[i].spent[0] || g_pairs[i].overheated[0];
        if (g_pairs[i].b == entity) return g_pairs[i].spent[1] || g_pairs[i].overheated[1];
    }
    return 0;
}
static uint8_t CanFire(void* table, uint32_t entity)
{
    if (Spent(entity)) return 0;   /* 0.6.1: out of heatsinks */
    uint8_t r = g_origCanFire(table, entity);
    if (r) return r;
    Pair* p = PairOfB(entity);
    if (!p || !Trigger(entity)) return r;
    if (!g_linked) {   /* its own heat decides: logged only */
        if (g_canFireLogged < 6) { g_canFireLogged++; HF_API(g_mod)->log(g_mod, "twin: second gun %u cannot fire (its own state)", entity); }
        return r;
    }
    uint8_t ra = g_origCanFire(table, p->a);
    if (g_canFireLogged < 6) { g_canFireLogged++; HF_API(g_mod)->log(g_mod, "twin: second gun %u says it cannot fire; the main gun %u %s", entity, p->a, ra ? "can: it fires with it" : "cannot either"); }
    return ra;
}

static void TwinHooks(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    size_t size = 0;
    uintptr_t base = hf->module_base("game.dll", &size);
    if (!base || !g_triggerSlot) return;
    if (!hf->code_matches(base + 0x83E200u, "4C 8B DC 55 53 56 41 55 41 57 49 8D AB 88 FE FF FF 48 81 EC 50 02 00 00")
        || !hf->code_matches(base + 0x83E241u, "48 8B 41 58 44 0F 28 FA 4C 8B 79 60 8B D2 49 89 7B 18 4C 6B EA 70 48 8B 1C D0")
        || !hf->code_matches(base + 0x5737A8u, "48 8D 8F 58 67 EB 00 8B D3 E8")
        || !hf->code_matches(base + 0x744AD0u, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 56 48 83 EC 20 3B 15")) {
        hf->log(mod, "twin: the beam update or can-fire (game.dll+83E200, +744AD0) is not as expected: not hooked");
        return;
    }
    if (hf->hook(mod, base + 0x83E200u, (void*)BeamUpdate, (void**)&g_origBeam)) { hf->log(mod, "twin: hooking the beam update failed: %s", hf->last_log(mod)); return; }
    if (hf->hook(mod, base + 0x744AD0u, (void*)CanFire, (void**)&g_origCanFire)) { hf->log(mod, "twin: hooking can-fire failed: %s", hf->last_log(mod)); return; }
    hf->log(mod, "twin: the beam update and can-fire hooked");
}

/* each second gun goes with the main gun spawned with it (the newest one waiting for its partner) */
static void Pairing(uint64_t resource, uint32_t entity)
{
    for (int i = 0; i < PAIRS; i++) {   /* an entity id seen again is a new entity: forget what it was */
        if (g_pairs[i].a == entity && resource != g_a) g_pairs[i] = (Pair){0};
        if (g_pairs[i].b == entity && resource != g_b) g_pairs[i] = (Pair){0};
        for (int k = 0; k < 2; k++) if (g_pairs[i].pod[k] == entity && resource != POD) g_pairs[i].pod[k] = 0;
        if (g_pairs[i].smoke == entity && !IS_SMOKE(resource)) g_pairs[i].smoke = 0;
        if (g_pairs[i].aw == entity && resource != LAUNCHER) g_pairs[i].aw = 0;
    }
    /* the tank and its pods: entities spawned with its guns (ids within 8 of them); a pod spawned before its tank waits */
    static uint32_t waiting[8];
    static uint32_t smokeWaiting[4];
    if (IS_SMOKE(resource)) { memmove(smokeWaiting + 1, smokeWaiting, sizeof smokeWaiting - sizeof smokeWaiting[0]); smokeWaiting[0] = entity; }
    static uint32_t awWaiting[4];
    if (resource == LAUNCHER) { memmove(awWaiting + 1, awWaiting, sizeof awWaiting - sizeof awWaiting[0]); awWaiting[0] = entity; }
    if (resource == g_tank || resource == POD || IS_SMOKE(resource) || resource == LAUNCHER) {
        if (resource == POD) { memmove(waiting + 1, waiting, sizeof waiting - sizeof waiting[0]); waiting[0] = entity; }
        for (int i = 0; i < PAIRS; i++) {
            Pair* p = &g_pairs[i];
            uint32_t g = p->a ? p->a : p->b;
            if (!g) continue;
            if (resource == g_tank && entity + 8 > g && entity < g + 8) p->tank = entity;
            for (int w = 0; w < 4; w++) if (smokeWaiting[w] && smokeWaiting[w] + 8 > g && smokeWaiting[w] < g + 8 && !p->smoke) { p->smoke = smokeWaiting[w]; smokeWaiting[w] = 0; }
            for (int w = 0; w < 4; w++) if (awWaiting[w] && awWaiting[w] + 8 > g && awWaiting[w] < g + 8 && !p->aw) { p->aw = awWaiting[w]; awWaiting[w] = 0; }
            for (int w = 0; w < 8; w++) {
                uint32_t e = waiting[w];
                if (!e || !(e + 8 > g && e < g + 8) || p->pod[0] == e || p->pod[1] == e) continue;
                if (!p->pod[0]) p->pod[0] = e; else if (!p->pod[1]) p->pod[1] = e; else continue;
                waiting[w] = 0;
            }
        }
        return;
    }
    if (resource != g_a && resource != g_b) return;
    int isA = resource == g_a;
    for (int i = PAIRS - 1; i >= 0; i--) {
        Pair* p = &g_pairs[i];
        if (isA ? (p->b && !p->a) : (p->a && !p->b)) { if (isA) p->a = entity; else p->b = entity; return; }
    }
    for (int i = 0; i < PAIRS; i++) if (!g_pairs[i].a && !g_pairs[i].b) { if (isA) g_pairs[i].a = entity; else g_pairs[i].b = entity; return; }
    memmove(g_pairs, g_pairs + 1, sizeof g_pairs - sizeof g_pairs[0]);   /* full: the oldest goes */
    g_pairs[PAIRS - 1] = (Pair){0};
    if (isA) g_pairs[PAIRS - 1].a = entity; else g_pairs[PAIRS - 1].b = entity;
}

/* ---- 0.2.0: the heat: each barrel overheats after HEAT_SECONDS of beam, cools from full in COOL_SECONDS, and once
 * overheated fires again below RELEASE of its capacity (the sentry's own capacity, logged). The beam is the LAS-98's
 * (350 a second), so the pair is 700 a second for HEAT_SECONDS, then a wait: alternating barrels keeps one firing. */
#define HEAT_SECONDS 3.0f   /* 0.6.9: 3 s of beam (giblett); 4 in 0.6.0, 6 before */
#define COOL_SECONDS 8.0f   /* 0.6.0: slower cooling (giblett), 5 before */
/* 0.8.0 (pack 1.12.0, giblett): each heatsink holds twice the heat. The heat a second of beam and the cooling a second
 * stay as above (both from the sentry's capacity), so a heatsink lasts 2 x HEAT_SECONDS of beam (6 s) and cools from
 * full in 2 x COOL_SECONDS (16 s); 0.8.1: in COOL_FULL (6 s). */
#define HEAT_CAPACITY_X 2.0f
/* 0.8.1 (giblett): a full heatsink cools in COOL_FULL seconds (16 in 0.8.0), cooling while overheated too */
#define COOL_FULL 6.0f
#define RELEASE 0.35f
static void Heat(HfMod* mod, const char* what, HfRef gun)
{
    const HfApi* hf = HF_API(mod);
    {   /* research (0.5.1): the sentry's overheat bursts into an explosion effect, the LAS-98's does not: both records */
        static int once;
        static const struct { const char* n; uint64_t e; } src[] = {{"the A/LAS-98 sentry", HF_ENTITY_ALAS98_LASER_SENTRY}, {"the LAS-98", HF_ENTITY_LAS98_LASER_CANNON}};
        for (int i = 0; i < 2 && !once; i++) {
            uint32_t st = 0;
            const uint8_t* r = (const uint8_t*)hf->component_record("WeaponHeatComponentData", src[i].e, &st);
            if (!r) continue;
            for (uint32_t o = 0; o < st; o += 296) {
                char hex[700]; size_t k = 0;
                for (uint32_t q = o; q < st && q < o + 296; q++) k += (size_t)snprintf(hex + k, sizeof hex - k, "%02x", r[q]);
                hex[k] = 0;
                hf->log(mod, "heat record of %s +%03X: %s", src[i].n, o, hex);
            }
        }
        once = 1;
    }
    HfWeaponHeat* h = hf_record(mod, gun, HfWeaponHeat);
    if (!h) { hf->log(mod, "ERROR: %s has no heat record of its own", what); return; }
    hf->log(mod, "%s heat was: capacity %.1f (release %.1f, lock %u), %.2f a second, %.2f a shot, cooling %.2f (overheated %.2f, held %u)",
        what, h->capacity, h->overheat_release_threshold, h->overheat_lock, h->heat_per_second, h->heat_per_shot, h->cool_per_second,
        h->cool_per_second_overheated, h->prevent_overheat_cooling);
    float cap = h->capacity > 0.0f ? h->capacity : 100.0f;   /* the sentry's (250): the rates are from it */
    h->capacity = cap * HEAT_CAPACITY_X;
    h->heat_per_second = cap / HEAT_SECONDS;
    h->cool_per_second = cap * HEAT_CAPACITY_X / COOL_FULL;
    h->cool_per_second_overheated = cap * HEAT_CAPACITY_X / COOL_FULL;
    h->prevent_overheat_cooling = 0;
    h->overheat_lock = 1;
    h->overheat_release_threshold = h->capacity * RELEASE;
    {   /* 0.8.0: the heat bar's two warnings (+0x68, +0x6C) and the heat levels are heat units too: the same share of the bar */
        float* warn = (float*)((uint8_t*)h + 0x68);
        for (int i = 0; i < 2; i++) if (warn[i] > 0.0f && warn[i] <= cap) warn[i] *= HEAT_CAPACITY_X;
        float* level[3] = {&h->level_1_threshold, &h->level_2_threshold, &h->level_3_threshold};
        for (int i = 0; i < 3; i++) if (*level[i] > 0.0f && *level[i] <= cap) *level[i] *= HEAT_CAPACITY_X;
    }
    /* 0.6.0: the sentry's overheat burst (two resources at +0xB0..+0xBF, 0 in the LAS-98's record: 0.5.1's log) off */
    memset((uint8_t*)h + 0xB0, 0, 0x10);
    /* 0.6.1: one laser still burst: the sentry's other overheat effects (+0x1F8 and +0x20C, resources the LAS-98 has
     * others in) off too; its sounds (+0x1E4..+0x1F3) and the node (+0x1F4) stay */
    memset((uint8_t*)h + 0x1F8, 0, 0x10);
    memset((uint8_t*)h + 0x20C, 0, 0x08);
    /* 0.6.2: one still burst: all of the heat record's effect fields become the LAS-98's (its overheat vents, no burst;
     * its package is the stratagem's): +0x1E4..+0x1F3, +0x1F8..+0x213 and +0x248, the node at +0x1F4 kept */
    {
        uint32_t st = 0;
        const uint8_t* las = (const uint8_t*)hf->component_record("WeaponHeatComponentData", HF_ENTITY_LAS98_LASER_CANNON, &st);
        if (las && st >= 0x250) {
            memcpy((uint8_t*)h + 0x1E4, las + 0x1E4, 0x10);
            memcpy((uint8_t*)h + 0x1F8, las + 0x1F8, 0x1C);
            memcpy((uint8_t*)h + 0x248, las + 0x248, 4);
            hf->log(mod, "%s: the LAS-98's overheat effects taken", what);
        } else hf->log(mod, "%s: no LAS-98 heat record (stride %u): its overheat effects off", what, st);
    }
    hf->log(mod, "%s heat now: capacity %.0f, overheats after %.0f s of beam, cools in %.0f s, fires again below %.0f%% (no overheat burst; %d spare heatsinks)",
        what, h->capacity, HEAT_SECONDS * HEAT_CAPACITY_X, COOL_FULL, RELEASE * 100.0f, SPARES);
}

const char* const* LtAllComponents(void);
const char* const* LtAllComponents(void) { return kAllComponents; }

/* ---- 0.2.0: Q -----------------------------------------------------------------------------------------------------
 * A weapon's trigger is pressed and released through two game functions (game.dll 0x7413D0 press(_, entity): sets the
 * weapon's trigger byte and sends it to the other players; 0x7417A0 release(table, entity)), which the local player's
 * weapon input (0x77E3A0) calls on a press and a release of the weapon's button. The pods have no button now, so while
 * Q is held (the game in front) the pods of the Helios whose lasers the local player is firing are pressed here, and the
 * game's own release of them is held back until Q is let go. Whose tank: the last weapon the local player pressed (or
 * the one the game says the Helldiver holds), a laser of that Helios. */
typedef void (*PressFn)(void* unused, uint32_t entity);
typedef void (*ReleaseFn)(void* table, uint32_t entity);
static PressFn g_origPress;
static ReleaseFn g_origRelease;
/* g_localWeapon: the local player's last pressed or held weapon */
static int g_qLogged;
/* ---- 0.3.0: the gunner's buttons ------------------------------------------------------------------------------------
 * The game presses a mounted weapon through press (game.dll 0x7413D0) when its button goes down and its trigger is not
 * set, and releases it (0x7417A0) when the trigger is set and the button is up. On a Helios, for the gunner only (the
 * game says the local Helldiver holds its main laser), a press is passed on to another weapon of the same tank:
 *   right click  the missile launcher's press  -> the second laser (the right barrel)
 *   middle click the smoke launcher's press    -> the missile launcher (the Maelstrom's laser-guided missiles)
 * The weapon pressed instead keeps its trigger set, so the game's own release of it (its own button is up) is held
 * back; the button's own weapon keeps no trigger, so the game presses it again every frame the button is down: the
 * weapon is let go once no press has come for HOLD_GAP ms (QTick). The driver's smoke and everyone else's tanks are
 * untouched. The presses and releases are the game's own, sent to the other players as any trigger is. */
#define HOLD_GAP 120
static int Gunner(const Pair* p) { return p && g_localWeapon && (g_localWeapon == p->a || g_localWeapon == p->b); }
static void Press(void* unused, uint32_t entity)
{
    for (int i = 0; i < PAIRS && entity; i++)
        if (entity == g_pairs[i].aw) return;   /* the slot 2 button (the driver's and gunner's middle click): QTick's */
    /* 0.6.7: the smoke is the launcher's own firing, whatever it fires (0.6.1-0.6.6): a Helios's launcher is not pressed
     * at all; the press raises the EMS field (SmokeTick) instead, once a second at most */
    for (int i = 0; i < PAIRS && entity; i++)
        if (entity == g_pairs[i].smoke && g_pairs[i].tank) {
            /* 0.7.2: the driver holds the launcher itself (its left click): the press went nowhere and the game crashed
             * seconds later (helldivers2.exe+0xd3e4ac, 7 s after the EMS). The driver's press goes through: the launcher
             * fires, and Fire turns its rounds into EMS shells and raises the field. The gunner's (middle click) is as before. */
            /* 0.7.8: the gunner's press is passed on as well. 0.7.2-0.7.7 took it out and raised the field by itself:
             * a player's game crashed at the same place a few seconds after a gunner's EMS (helldivers2.exe+0xd3e4ac).
             * The launcher fires, and Fire turns its rounds into EMS shells and raises the field, whoever pressed it. */
            static int pressLogged;
            if (pressLogged < 4) { pressLogged++; HF_API(g_mod)->log(g_mod, "smoke: launcher %u pressed by the %s: it fires (EMS shells, the EMS field)", entity, Gunner(&g_pairs[i]) ? "gunner" : "driver"); }
            g_origPress(unused, entity);
            return;
        }
    g_origPress(unused, entity);
}
static void Release(void* table, uint32_t entity)
{
    for (int i = 0; i < PAIRS && entity; i++)
        if (g_pairs[i].qHeld && entity == g_pairs[i].aw) return;
    g_origRelease(table, entity);
}
typedef uint64_t (*FireFn)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
static FireFn g_origFire;
static int g_fireLogged;
static int OurPod(uint32_t entity)
{
    if (!entity) return 0;
    for (int i = 0; i < PAIRS; i++) if (g_pairs[i].pod[0] == entity || g_pairs[i].pod[1] == entity) return 1;
    return 0;
}
static uint64_t Fire(uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6, uint64_t a7, uint64_t a8,
    uint64_t a9, uint64_t a10, uint64_t a11, uint64_t a12)
{
    for (int i = 0; i < PAIRS; i++)
        if (g_pairs[i].smoke && g_pairs[i].smoke == (uint32_t)a2 && g_pairs[i].tank) {
            /* 0.6.1: a Helios's smoke launcher fires no smoke: only the EMS field (giblett) */
            g_pairs[i].emsWanted = 1;
            /* 0.6.2 fired nothing (answer 0) and the game asked again and again, then crashed: back to 0.6.1's EMS
             * shells in the grenades' place (the smoke itself is the launcher's: 0.6.3 logs its records to find it) */
            if (g_emsShell) {
                if (g_fireLogged < 8) { g_fireLogged++; HF_API(g_mod)->log(g_mod, "smoke: launcher %u fires EMS shell %u (was type %u; args %llx %llx %llx %llx %llx %llx)", (uint32_t)a2, g_emsShell, (uint32_t)a6,
                    (unsigned long long)a3, (unsigned long long)a4, (unsigned long long)a5, (unsigned long long)a7, (unsigned long long)a8, (unsigned long long)a9); }
                a6 = (a6 & ~0xFFFFFFFFull) | g_emsShell;
            }
            return g_origFire(a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12);
        }
    if (g_missile && (uint32_t)a6 == 0 && OurPod((uint32_t)a2)) {
        a6 = (a6 & ~0xFFFFFFFFull) | g_missile;
        if (g_fireLogged < 8) { g_fireLogged++; HF_API(g_mod)->log(g_mod, "missile: pod %u fires the EMS missile %u", (uint32_t)a2, g_missile); }
    }
    return g_origFire(a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12);
}
static int g_missileKey = VK_MBUTTON;   /* (0.2.x's missile_key: unused since 0.3.0) */
/* ---- 0.3.3: research: the turret component's live state (game.dll 0x6E06F0: the manager [game.dll+0x3326D70], an
 * entity hash at +0x28..+0x38, 16 bytes a turret at +0x58: +0 a flag, +4 a float from 0x6DE820, +8 / +0xC its yaw and
 * pitch speeds), logged for the guns and the launcher for 6 s after a Helios spawns */
static uintptr_t g_turretSlot;
static void TurretInit(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    size_t size = 0;
    uintptr_t base = hf->module_base("game.dll", &size);
    if (!base || !hf->code_matches(base + 0x6E197Cu, "48 8B 2D ED 53 C4 02 74 47 44 8B 4D 30 33 D2 44 8B 55 38 44 0F AF D0")) {
        hf->log(mod, "turret state: not as expected (game.dll+6E197C): not read"); return; }
    g_turretSlot = base + 0x6E197Cu + 7 + 0x2C453EDu;
}
/* 0.4.3: the turret's live record (0x84 bytes at manager +0x50, the same index: game.dll 0x6DEEF6), what the turret
 * update turns (+0x64 / +0x68 read and written there), logged at the spawn and while gunning */
static uint8_t* TurretLive(uint32_t entity);
static void LogLive(HfMod* mod, const char* what, uint32_t entity)
{
    uint8_t* r = TurretLive(entity);
    if (!r) { HF_API(mod)->log(mod, "turret live (%s %u): none", what, entity); return; }
    char line[1200]; size_t k = 0;
    for (int i = 0; i < 0x84; i += 4) {
        float f; uint32_t u; memcpy(&f, r + i, 4); memcpy(&u, r + i, 4);
        if (u > 0x00FFFFFFu && (f > 1e6f || f < -1e6f || (f > -1e-6f && f < 1e-6f))) k += (size_t)snprintf(line + k, sizeof line - k, " %02X:%08x", i, u);
        else k += (size_t)snprintf(line + k, sizeof line - k, " %02X:%.3f", i, f);
        if (k > sizeof line - 24) break;
    }
    HF_API(mod)->log(mod, "turret live (%s %u):%s", what, entity, line);
}
static uint8_t* TurretState(uint32_t entity)
{
    if (!g_turretSlot || !entity) return NULL;
    uint8_t* t = *(uint8_t* const*)g_turretSlot;
    if (!t) return NULL;
    uint32_t cap = *(const uint32_t*)(t + 0x30), empty = *(const uint32_t*)(t + 0x34), mul = *(const uint32_t*)(t + 0x38);
    const uint32_t* keys = *(const uint32_t* const*)(t + 0x28);
    uint8_t* recs = *(uint8_t* const*)(t + 0x58);
    if (!cap || (cap & (cap - 1)) || cap > (1u << 22) || !keys || !recs) return NULL;
    uint32_t mask = cap - 1, start = mul * entity;
    for (uint32_t i = 0; i < cap; i++) {
        uint32_t k = (start + i) & mask, key = keys[k * 2];
        if (key == empty) return NULL;
        if (key == entity) { uint32_t idx = keys[k * 2 + 1]; return idx == 0xFFFFFFFFu ? NULL : recs + (size_t)idx * 16; }
    }
    return NULL;
}
/* ---- 0.3.6: the third aimed slot -----------------------------------------------------------------------------------
 * The turret update (game.dll 0x6DEE50, per turret) turns a turret toward the aim point in its aim record: the manager
 * [game.dll+0x3326CE0] (an entity hash at +0x30..+0x40, 0x3F0-byte records at +0x58; the point at +0, its node at +0xE0
 * or +0x78[+0xDC]), checked at +0x6DF054. The gunner's aim reaches only slots 0 and 1, so the missile launcher (slot 2)
 * gets the left laser's aim point every frame: it turns with the gun, and its guiding laser points where the gunner
 * aims. */
static uintptr_t g_aimSlot;
static void AimInit(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    size_t size = 0;
    uintptr_t base = hf->module_base("game.dll", &size);
    if (!base || !hf->code_matches(base + 0x6DF054u, "48 8B 1D 85 7C C4 02 3B C2 74 45 44 8B 4B 38 33 D2 44 8B 53 40 44 0F AF D0")
        || !hf->code_matches(base + 0x6DF0ABu, "48 69 E9 F0 03 00 00 48 03 6B 58 8B 9D E0 00 00 00 85 DB 75 0A")) {
        hf->log(mod, "aim: the turret's aim record (game.dll+6DF054) is not as expected: the missile launcher does not turn"); return; }
    g_aimSlot = base + 0x6DF054u + 7 + 0x2C47C85u;
    hf->log(mod, "aim: the turrets' aim records at game.dll+%llX", (unsigned long long)(g_aimSlot - base));
}
static uint8_t* AimRecord(uint32_t entity)
{
    if (!g_aimSlot || !entity) return NULL;
    uint8_t* t = *(uint8_t* const*)g_aimSlot;
    if (!t) return NULL;
    uint32_t cap = *(const uint32_t*)(t + 0x38), empty = *(const uint32_t*)(t + 0x3C), mul = *(const uint32_t*)(t + 0x40);
    const uint32_t* keys = *(const uint32_t* const*)(t + 0x30);
    uint8_t* recs = *(uint8_t* const*)(t + 0x58);
    if (!cap || (cap & (cap - 1)) || cap > (1u << 22) || !keys || !recs) return NULL;
    uint32_t mask = cap - 1, start = mul * entity;
    for (uint32_t i = 0; i < cap; i++) {
        uint32_t k = (start + i) & mask, key = keys[k * 2];
        if (key == empty) return NULL;
        if (key == entity) { uint32_t idx = keys[k * 2 + 1]; return idx == 0xFFFFFFFFu ? NULL : recs + (size_t)idx * 0x3F0; }
    }
    return NULL;
}
static void LogAim(HfMod* mod, const char* why, const uint32_t* e, const char* const* n, int count)
{
    char line[600]; size_t k = 0;
    for (int i = 0; i < count; i++) {
        const uint8_t* r = AimRecord(e[i]);
        float f[3] = {0, 0, 0}; uint32_t dc = 0, e0 = 0;
        if (r) { memcpy(f, r, 12); memcpy(&dc, r + 0xDC, 4); memcpy(&e0, r + 0xE0, 4); }
        k += (size_t)snprintf(line + k, sizeof line - k, " %s %u: %s(%.2f, %.2f, %.2f) dc %u e0 %08x;", n[i], e[i], r ? "" : "no record ", f[0], f[1], f[2], dc, e0);
        if (k >= sizeof line - 80) break;
    }
    HF_API(mod)->log(mod, "aim (%s):%s", why, line);
}
/* 0.3.7: 0.3.6's log: every aim point is (0, 0, 0) until a gunner aims, so an empty turret turns toward the map's
 * origin (the barrel "backwards" on the drop, wherever the origin lies). An aim point still at 0 becomes a point 60 m
 * ahead of the tank (its transform: the manager [game.dll+0x3326508], an entity hash at +0x40..+0x50, 0x308-byte records
 * at +0x68, its matrix rows at +0x2B0 (x), +0x2C0 (y, forward), +0x2D0 (z, up), +0x2E0 (position); used only when the
 * rows are unit length and the position is the record's), checked at +0x6AC1BC. */
static uintptr_t g_xformSlot;
static void XformInit(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    size_t size = 0;
    uintptr_t base = hf->module_base("game.dll", &size);
    if (!base || !hf->code_matches(base + 0x6AC1BCu, "48 8B 0D 45 A3 C7 02 41 8B D7 44 8B 51 50 44 8B 49 48")
        || !hf->code_matches(base + 0x6AC254u, "48 69 C8 08 03 00 00 48 8B 05 A6 A2 C7 02 48 8B 40 68 F2 0F 10 84 01 E0 02 00 00")) {
        hf->log(mod, "aim: the transforms (game.dll+6AC1BC) are not as expected: no forward aim on the drop"); return; }
    g_xformSlot = base + 0x6AC1BCu + 7 + 0x2C7A345u;
}
static const float* Xform(uint32_t entity)
{
    if (!g_xformSlot || !entity) return NULL;
    uint8_t* t = *(uint8_t* const*)g_xformSlot;
    if (!t) return NULL;
    uint32_t cap = *(const uint32_t*)(t + 0x48), empty = *(const uint32_t*)(t + 0x4C), mul = *(const uint32_t*)(t + 0x50);
    const uint32_t* keys = *(const uint32_t* const*)(t + 0x40);
    uint8_t* recs = *(uint8_t* const*)(t + 0x68);
    if (!cap || (cap & (cap - 1)) || cap > (1u << 22) || !keys || !recs) return NULL;
    uint32_t mask = cap - 1, start = mul * entity;
    for (uint32_t i = 0; i < cap; i++) {
        uint32_t k = (start + i) & mask, key = keys[k * 2];
        if (key == empty) return NULL;
        if (key == entity) { uint32_t idx = keys[k * 2 + 1]; return idx == 0xFFFFFFFFu ? NULL : (const float*)(recs + (size_t)idx * 0x308 + 0x2B0); }
    }
    return NULL;
}
static int g_aimLogged;
static int Ahead(HfMod* mod, uint32_t tank, float* out)
{
    const float* m = Xform(tank);
    if (!m) return 0;
    (void)mod;
    float x = m[8], y = m[9], z = m[10], w = m[11];
    float lq = x * x + y * y + z * z + w * w;
    if (!(lq > 0.9f && lq < 1.1f)) {
        if (g_aimLogged < 3) { g_aimLogged++; HF_API(mod)->log(mod, "aim: the tank's transform does not read as expected: %.3f %.3f %.3f %.3f / %.3f %.3f %.3f %.3f / %.3f %.3f %.3f %.3f / %.3f %.3f %.3f %.3f",
            m[0], m[1], m[2], m[3], m[4], m[5], m[6], m[7], m[8], m[9], m[10], m[11], m[12], m[13], m[14], m[15]); }
        return 0;
    }
    float fwd[3] = {2 * (x * y - w * z), 1 - 2 * (x * x + z * z), 2 * (y * z + w * x)};   /* the quaternion turning +y */
    for (int k = 0; k < 3; k++) out[k] = m[12 + k] + fwd[k] * 60.0f;
    return 1;
}
/* 0.3.8: 0.3.7's log: the launcher has the gunner's aim point and still does not turn. The turret update aims only a
 * turret that has a wielder (game.dll +0x6DEF37: the table [game.dll+0x3326730], an entity hash at +0x18..+0x28, a u32
 * a weapon at +0x38: its wielder, or the game's none); the gunner wields slots 0 and 1. The launcher on slot 2 is given
 * the left laser's wielder (the gunner), once it has one. */
static uintptr_t g_wieldSlot;
static void WieldInit(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    size_t size = 0;
    uintptr_t base = hf->module_base("game.dll", &size);
    if (!base || !hf->code_matches(base + 0x6DEF37u, "48 8B 35 F2 77 C4 02 3B C2 74 51 44 8B 56 20 45 33 C0 44 8B 5E 28")
        || !hf->code_matches(base + 0x6DEF98u, "4C 8B 46 38 44 8B C9 8B 0D 8F 4C DA 02 43 39 0C 88 75 2C")) {
        hf->log(mod, "aim: the turrets' wielders (game.dll+6DEF37) are not as expected: the launcher does not turn"); return; }
    g_wieldSlot = base + 0x6DEF37u + 7 + 0x2C477F2u;
}
static uint32_t* Wielder(uint32_t entity)
{
    if (!g_wieldSlot || !entity) return NULL;
    uint8_t* t = *(uint8_t* const*)g_wieldSlot;
    if (!t) return NULL;
    uint32_t cap = *(const uint32_t*)(t + 0x20), empty = *(const uint32_t*)(t + 0x24), mul = *(const uint32_t*)(t + 0x28);
    const uint32_t* keys = *(const uint32_t* const*)(t + 0x18);
    uint32_t* arr = *(uint32_t* const*)(t + 0x38);
    if (!cap || (cap & (cap - 1)) || cap > (1u << 22) || !keys || !arr) return NULL;
    uint32_t mask = cap - 1, start = mul * entity;
    for (uint32_t i = 0; i < cap; i++) {
        uint32_t k = (start + i) & mask, key = keys[k * 2];
        if (key == empty) return NULL;
        if (key == entity) { uint32_t idx = keys[k * 2 + 1]; return idx == 0xFFFFFFFFu ? NULL : arr + idx; }
    }
    return NULL;
}
static int g_wieldLogged;
static void WieldTick(HfMod* mod)
{
    for (int i = 0; i < PAIRS; i++) {
        Pair* p = &g_pairs[i];
        if (!p->a || !p->aw) continue;
        uint32_t* wa = Wielder(p->a);
        uint32_t* ww = Wielder(p->aw);
        if (g_wieldLogged < 6 && Gunner(p)) {
            g_wieldLogged++;
            HF_API(mod)->log(mod, "aim: wielders: left laser %u: %s %08x, launcher %u: %s %08x", p->a, wa ? "" : "no entry", wa ? *wa : 0,
                p->aw, ww ? "" : "no entry", ww ? *ww : 0);
        }
        if (wa && ww && *ww != *wa) *ww = *wa;
    }
}
static void LogPoses(HfMod* mod, Pair* p)
{
    uint32_t e[4] = {p->tank, p->a, p->b, p->aw};
    const char* n[4] = {"tank", "left laser", "right laser", "launcher"};
    char line[600]; size_t k = 0;
    for (int i = 0; i < 4; i++) {
        const float* m = Xform(e[i]);
        if (!m) { k += (size_t)snprintf(line + k, sizeof line - k, " %s: none;", n[i]); continue; }
        k += (size_t)snprintf(line + k, sizeof line - k, " %s: rot (%.3f %.3f %.3f %.3f) at (%.1f %.1f %.1f);", n[i], m[8], m[9], m[10], m[11], m[12], m[13], m[14]);
    }
    HF_API(mod)->log(mod, "poses:%s", line);
}

static void AimTick(HfMod* mod)
{
    for (int i = 0; i < PAIRS; i++) {
        Pair* p = &g_pairs[i];
        if (!p->a) continue;
        uint8_t* ra = AimRecord(p->a);
        uint8_t* rb = AimRecord(p->b);
        uint8_t* rw = AimRecord(p->aw);
        float ahead[3];
        int have = p->tank && Ahead(mod, p->tank, ahead);
        (void)have; (void)rb;   /* (0.3.8: the aim point is not a world point, 0.3.7's log: no point ahead is written) */
        if (ra && rw) memcpy(rw, ra, 12);   /* the launcher looks where the left laser looks */
    }
}
static uint8_t* TurretLive(uint32_t entity)
{
    uint8_t* st = TurretState(entity);
    if (!st) return NULL;
    uint8_t* t = *(uint8_t* const*)g_turretSlot;
    uint8_t* recs16 = *(uint8_t* const*)(t + 0x58);
    uint8_t* recs84 = *(uint8_t* const*)(t + 0x50);
    if (!recs84) return NULL;
    size_t idx = (size_t)(st - recs16) / 16;
    return recs84 + idx * 0x84;
}
static void LogTurrets(HfMod* mod, Pair* p, const char* why)
{
    LogLive(mod, "left laser", p->a); LogLive(mod, "right laser", p->b);
    { uint32_t e[3] = {p->a, p->b, p->aw}; const char* n[3] = {"left laser", "right laser", "launcher"}; LogAim(mod, why, e, n, 3); }
    uint32_t e[3] = {p->a, p->b, p->aw};
    const char* n[3] = {"left laser", "right laser", "launcher"};
    char line[400]; size_t k = 0;
    for (int i = 0; i < 3; i++) {
        uint8_t* r = TurretState(e[i]);
        float f[3] = {0, 0, 0};
        if (r) memcpy(f, r + 4, 12);
        k += (size_t)snprintf(line + k, sizeof line - k, " %s %u: %s%u %.4f %.2f %.2f;", n[i], e[i], r ? "" : "none ", r ? r[0] : 0, f[0], f[1], f[2]);
    }
    HF_API(mod)->log(mod, "turret state (%s):%s", why, line);
}
static uint32_t g_vanillaGun, g_vanillaAw; static ULONGLONG g_vanillaBorn; static int g_vanillaLog;
/* the EMS field: the EMS mortar shell's explosion (its row, read at PROJECTILES_READY) at the tank and in a ring of
 * EMS_RING around it, EMS_RADIUS out, once a volley (EMS_EVERY ms apart); spawn_explosion is the host's */
#define EMS_RING 6
#define EMS_RADIUS 7.0f
#define EMS_EVERY 4000
static uint32_t g_emsExplosion;
static int g_emsLogged;
/* 0.4.1: 0.4.0 counted every answer as a burst; spawn_explosion answers HF_ACT_WAITING while the explosion's packages
 * load (it must be asked again), so each burst that waits is asked again every frame for up to EMS_WAIT ms */
#define EMS_WAIT 5000
static void SmokeTick(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    ULONGLONG now = GetTickCount64();
    if (hf->size < offsetof(HfApi, spawn_explosion) + sizeof hf->spawn_explosion || !hf->spawn_explosion) return;
    for (int i = 0; i < PAIRS; i++) {
        Pair* p = &g_pairs[i];
        if (p->emsWanted) {
            p->emsWanted = 0;
            if (now - p->emsAt >= EMS_EVERY) {
                const float* m = Xform(p->tank);
                if (!m || !g_emsExplosion) {
                    if (g_emsLogged < 6) { g_emsLogged++; hf->log(mod, "EMS: no field (%s)", !m ? "the tank's position unknown" : "no EMS explosion"); }
                } else {
                    p->emsAt = now;
                    memcpy(p->emsAtPos, m + 12, 12);
                    p->emsLeft = (uint8_t)((1u << (EMS_RING + 1)) - 1);   /* one bit a burst still to place */
                }
            }
        }
        if (!p->emsLeft) continue;
        if (now - p->emsAt > EMS_WAIT) {
            if (g_emsLogged < 12) { g_emsLogged++; hf->log(mod, "EMS: bursts %02x still waiting after %d ms: dropped (%s)", p->emsLeft, EMS_WAIT, hf->last_log(mod)); }
            p->emsLeft = 0; continue;
        }
        for (int k = 0; k <= EMS_RING; k++) {
            if (!(p->emsLeft & (1u << k))) continue;
            /* 0.6.0: 0.4.1's explosions were all requested (answer 2) and showed nothing: the EMS mortar's own shell is fired
             * instead, from 3 m above each point straight down, so it lands and opens its field as the mortar's does */
            float q[3] = {p->emsAtPos[0], p->emsAtPos[1], p->emsAtPos[2] + 3.0f};
            if (k) { float a = 6.2831853f * (float)(k - 1) / EMS_RING; q[0] += EMS_RADIUS * cosf(a); q[1] += EMS_RADIUS * sinf(a); }
            static const float down[3] = {0.0f, 0.0f, -1.0f};
            int r = (hf->size >= offsetof(HfApi, spawn_projectile) + sizeof hf->spawn_projectile && hf->spawn_projectile && g_emsShell)
                ? hf->spawn_projectile(mod, g_emsShell, q, down) : hf->spawn_explosion(mod, g_emsExplosion, q);
            if (r == (int)HF_ACT_WAITING) continue;
            p->emsLeft &= (uint8_t)~(1u << k);
            if (g_emsLogged < 24) { g_emsLogged++; hf->log(mod, "EMS: shell %d (explosion %u) at (%.1f %.1f %.1f): answer %d%s%s", k, g_emsExplosion,
                q[0], q[1], q[2], r, r ? "" : ": refused, ", r ? "" : hf->last_log(mod)); }
        }
    }
}
/* ---- 0.4.2: the barrel's rest -----------------------------------------------------------------------------------
 * A mounted turret nobody wields is not turned by the turret update (game.dll 0x6DEE50), and the Helios's guns came
 * down turned 180 degrees though the guns themselves face as the tank does (0.4.0's log): the sentry's own targeting
 * (the Laser Sentry's TargetingComponent, which the Maelstrom gun has not; its update game.dll 0x6BBDC0 runs every
 * targeting instance, skipping those whose descriptor has flag 2 at +0x14) turns them to a sentry's rest. Each laser
 * gun's targeting descriptor gets that flag: the gunner's aim alone turns them. The manager [game.dll+0x3326D30]: count
 * +0x144, descriptors +0x168 (the entity at +8). Checked byte for byte. */
static uintptr_t g_targetingSlot;
static int g_aiLogged;
static void TargetingInit(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    size_t size = 0;
    uintptr_t base = hf->module_base("game.dll", &size);
    if (!base || !hf->code_matches(base + 0x6BBDFDu, "48 8B 1D 2C AF C6 02")
        || !hf->code_matches(base + 0x6BBE15u, "8B 83 44 01 00 00")
        || !hf->code_matches(base + 0x6BBE50u, "48 8B 83 68 01 00 00 4C 8B 34 F0 41 F6 46 14 02 0F 85 B2 04 00 00")) {
        hf->log(mod, "rest: the sentry targeting (game.dll+6BBDFD) is not as expected: left on"); return; }
    g_targetingSlot = base + 0x6BBDFDu + 7 + 0x2C6AF2Cu;
}
static int TargetingOff(uint32_t entity)
{
    if (!g_targetingSlot || !entity) return 0;
    uint8_t* t = *(uint8_t* const*)g_targetingSlot;
    if (!t) return 0;
    uint32_t count = *(const uint32_t*)(t + 0x144);
    uint8_t* const* descs = *(uint8_t* const* const*)(t + 0x168);
    if (!descs || count > 100000) return 0;
    for (uint32_t i = 0; i < count; i++) {
        uint8_t* d = descs[i];
        if (d && *(const uint32_t*)(d + 8) == entity) { d[0x14] |= 2; return 1; }
    }
    return 0;
}
static void RestTick(HfMod* mod)
{
    for (int i = 0; i < PAIRS; i++) {
        Pair* p = &g_pairs[i];
        if (!p->a || (p->aiOff & 3) == 3) continue;
        if (!(p->aiOff & 1) && TargetingOff(p->a)) p->aiOff |= 1;
        if (!(p->aiOff & 2) && (!p->b || TargetingOff(p->b))) p->aiOff |= 2;
        if ((p->aiOff & 3) == 3 && g_aiLogged < 8) { g_aiLogged++; HF_API(mod)->log(mod, "rest: the sentry targeting of guns %u / %u is off", p->a, p->b); }
    }
}
/* ---- 0.5.6: the half turn ----------------------------------------------------------------------------------------
 * The laser guns face forward with their turret at a yaw of pi (0.4.3, 0.5.4: -3.11 while aimed forward), and a new
 * gun's live turret record starts at 0: the barrel came down backwards and turned round once a gunner aimed. Each new
 * laser gun's live record (+0x54 the yaw it turns to, +0x68 its yaw) starts at pi instead; the game turns the barrel
 * only while wielded, so on the drop it shows the model's rest until the turret's first update. */
static int g_spinLogged;
static void SpinTick(HfMod* mod)
{
    for (int i = 0; i < PAIRS; i++) {
        Pair* p = &g_pairs[i];
        uint32_t e[2] = {p->a, p->b};
        for (int k = 0; k < 2; k++) {
            if (!e[k] || (p->spun & (1 << k))) continue;
            uint8_t* r = TurretLive(e[k]);
            if (!r) continue;
            float yaw, to; memcpy(&to, r + 0x54, 4); memcpy(&yaw, r + 0x68, 4);
            if (fabsf(yaw) < 0.001f && fabsf(to) < 0.001f) {
                float pi = 3.14159265f;
                memcpy(r + 0x54, &pi, 4); memcpy(r + 0x68, &pi, 4);
            }
            p->spun |= (uint8_t)(1 << k);
            if (g_spinLogged < 8) { g_spinLogged++; HF_API(mod)->log(mod, "spin: gun %u starts at a yaw of pi (was %.3f / %.3f)", e[k], yaw, to); }
        }
    }
}
/* ---- 0.5.8: the pose on the drop -------------------------------------------------------------------------------
 * The turret update (game.dll 0x6DEE50) turns only a turret with a wielder (its table: Wielder()), so an empty Helios
 * shows its barrel's rest (backwards) until a gunner gets in. For a moment after it spawns, while nobody wields them, each
 * laser gun is given the tank as its wielder for one game update, with its aim point 50 m ahead of the tank (the guns'
 * forward is the tank's -y: 0.4.3, its yaw pi), and then its wielder is put back to none; the turret turns to the front
 * and stays there. Every WAKE_EVERY ms for WAKE_FOR ms after the spawn (the drop). The game's "none" is read from
 * game.dll+0x3483C34 (the turret update compares with it at +0x6DEF9F, checked in WieldInit). */
#define WAKE_EVERY 400
#define WAKE_FOR 15000
static uint32_t WieldNone(void)
{
    size_t size = 0;
    uintptr_t base = HF_API(g_mod)->module_base("game.dll", &size);
    return base ? *(const uint32_t*)(base + 0x3483C34u) : 0xFFFFFFFFu;
}
static int Forward(uint32_t tank, float* out)
{
    const float* m = Xform(tank);
    if (!m) return 0;
    float x = m[8], y = m[9], z = m[10], w = m[11];
    float lq = x * x + y * y + z * z + w * w;
    if (!(lq > 0.9f && lq < 1.1f)) return 0;
    float v[3] = {0.0f, -50.0f, 0.0f};
    float t[3] = {2 * (y * v[2] - z * v[1]), 2 * (z * v[0] - x * v[2]), 2 * (x * v[1] - y * v[0])};   /* 2 q x v */
    float r[3] = {v[0] + w * t[0] + (y * t[2] - z * t[1]), v[1] + w * t[1] + (z * t[0] - x * t[2]), v[2] + w * t[2] + (x * t[1] - y * t[0])};
    for (int k = 0; k < 3; k++) out[k] = m[12 + k] + r[k];
    return 1;
}
static int g_wakeLogged;
static void WakeTick(HfMod* mod)
{
    if (!g_wieldSlot || !g_aimSlot) return;
    ULONGLONG now = GetTickCount64();
    uint32_t none = WieldNone();
    for (int i = 0; i < PAIRS; i++) {
        Pair* p = &g_pairs[i];
        if (!p->a || !p->tank) continue;
        uint32_t e[2] = {p->a, p->b};
        if (p->woken) {   /* one update has run: their wielder back to none */
            for (int k = 0; k < 2; k++) { uint32_t* w = Wielder(e[k]); if (w && *w == p->tank) *w = none; }
            p->woken = 0;
            continue;
        }
        if (!p->born || now - p->born > WAKE_FOR || now - p->wakeAt < WAKE_EVERY || Gunner(p)) continue;
        float ahead[3];
        if (!Forward(p->tank, ahead)) continue;
        int n = 0;
        for (int k = 0; k < 2; k++) {
            uint32_t* w = Wielder(e[k]);
            uint8_t* ar = AimRecord(e[k]);
            if (!w || !ar || *w != none) continue;
            *w = p->tank;
            memcpy(ar, ahead, 12);
            n++;
        }
        p->wakeAt = now;
        if (n) { p->woken = 1; p->wakes++; }
        if (g_wakeLogged < 10) { g_wakeLogged++; HF_API(mod)->log(mod, "wake: %d of the guns %u / %u turned to (%.1f %.1f %.1f) for one update (wake %d)", n, p->a, p->b,
            ahead[0], ahead[1], ahead[2], p->wakes); }
    }
}
/* ---- 0.6.0: heatsinks (as the Prism's heatsink mode, prism_exosuit.c 1.8.6e-f) ------------------------------------
 * A laser that overheats changes its heatsink by itself SWAP seconds later: its heat goes to 0 and its overheat is cleared
 * (the game's own fresh-heatsink reset, game.dll 0x762430, and the weapon state flags that hold an overheated weapon).
 * Each laser has SPARES spare heatsinks a tank; with none left it cools by itself (COOL_SECONDS, firing again below
 * RELEASE). The live heat is the game's heat table ([game.dll+...] read at +0x7429C4: an entity hash at +0x28..+0x38,
 * 12 bytes a weapon at +0x58: the heat at +4, the overheated flag at +8). Every pinned instruction is checked. */
#define SPARES 2   /* 0.6.9: 2 spares (giblett), 3 before */
#define SWAP 3.0f   /* 0.6.4: 3 s, no firing meanwhile (giblett) */
static uintptr_t g_heatSlot;
static int g_sinkChecked, g_flagsChecked;
static uintptr_t g_flagsSlot;
static void SinkInit(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    size_t size = 0;
    uintptr_t base = hf->module_base("game.dll", &size);
    if (!base || !hf->code_matches(base + 0x7429C4u, "4C 8B 15 7D 43 BE 02 8B CE 45 8B 42 30")
        || !hf->code_matches(base + 0x742A13u, "49 8B 42 58 48 8D 14 49 F3 0F 10 44 90 04")
        || !hf->code_matches(base + 0x765285u, "F3 0F 10 4C 8A 04 0F 2F 8D AC 00 00 00 77 10 38 44 8A 08")) {
        hf->log(mod, "heatsinks: the heat table (game.dll+7429C4) is not as expected: no heatsink changes"); return; }
    int32_t disp; memcpy(&disp, (const void*)(base + 0x7429C4u + 3), 4);
    g_heatSlot = base + 0x7429C4u + 7 + (intptr_t)disp;
    g_sinkChecked = base && hf->code_matches(base + 0x7624B9u,
        "48 8B 7E 50 48 8B CD 44 8B F0 4B 8D 1C F6 E8 ?? ?? ?? ?? 48 C7 04 DF 00 00 80 3F 44 88 64 DF 11 44 89 64 DF 08 4C 89 64 DF 2C 48 8B 46 40 4A 8B 0C F0 F6 41 14 01") ? 1 : -1;
    g_flagsChecked = hf->code_matches(base + 0x7777A6u, "48 8B 1D C3 F2 BA 02") && hf->code_matches(base + 0x777714u, "44 8B 51 28 45 33 C9 8B 59 30 0F AF DA")
        && hf->code_matches(base + 0x777786u, "8B C8 49 8B 43 50 44 85 34 88") ? 1 : -1;
    if (g_flagsChecked > 0) g_flagsSlot = base + 0x7777A6u + 7 + 0x2BAF2C3u;
    hf->log(mod, "heatsinks: %d spares a laser, changed %.1f s after an overheat (reset %s, state flags %s)", SPARES, SWAP,
        g_sinkChecked > 0 ? "full" : "heat only", g_flagsChecked > 0 ? "cleared" : "left");
}
static uint8_t* g_hTable; static uint32_t g_hIndex;
static uint8_t* HeatOf(uint32_t entity)
{
    if (!g_heatSlot || !entity) return NULL;
    uint8_t* t = *(uint8_t* const*)g_heatSlot;
    if (!t) return NULL;
    uint32_t cap = *(const uint32_t*)(t + 0x30), empty = *(const uint32_t*)(t + 0x34), mul = *(const uint32_t*)(t + 0x38);
    const uint32_t* keys = *(const uint32_t* const*)(t + 0x28);
    uint8_t* entries = *(uint8_t* const*)(t + 0x58);
    if (!cap || (cap & (cap - 1)) || cap > (1u << 22) || !keys || !entries) return NULL;
    uint32_t mask = cap - 1, start = mul * entity;
    for (uint32_t i = 0; i < cap; i++) {
        uint32_t slot = (start + i) & mask, key = keys[slot * 2];
        if (key == empty) return NULL;
        if (key == entity) { uint32_t idx = keys[slot * 2 + 1]; if (idx == 0xFFFFFFFFu) return NULL; g_hTable = t; g_hIndex = idx; return entries + (size_t)idx * 12; }
    }
    return NULL;
}
static uint32_t* FlagsOf(uint32_t entity)
{
    if (!g_flagsSlot || !entity) return NULL;
    const uint8_t* t = *(const uint8_t* const*)g_flagsSlot;
    if (!t) return NULL;
    uint32_t cap = *(const uint32_t*)(t + 0x28), empty = *(const uint32_t*)(t + 0x2C), mul = *(const uint32_t*)(t + 0x30);
    const uint32_t* keys = *(const uint32_t* const*)(t + 0x20);
    uint32_t* flags = *(uint32_t* const*)(t + 0x50);
    if (!cap || (cap & (cap - 1)) || cap > (1u << 22) || !keys || !flags) return NULL;
    uint32_t mask = cap - 1, start = mul * entity;
    for (uint32_t i = 0; i < cap; i++) {
        uint32_t k = (start + i) & mask, key = keys[k * 2];
        if (key == empty) return NULL;
        if (key == entity) { uint32_t idx = keys[k * 2 + 1]; return idx == 0xFFFFFFFFu ? NULL : flags + idx; }
    }
    return NULL;
}
static void FreshSink(uint32_t entity, uint8_t* st)
{
    float zero = 0.0f;
    memcpy(st + 4, &zero, 4);
    st[8] = 0;
    if (g_sinkChecked > 0 && g_hTable) {
        uint8_t* recs = *(uint8_t* const*)(g_hTable + 0x50);
        uint8_t* const* settings = *(uint8_t* const* const*)(g_hTable + 0x40);
        uint8_t* flags = *(uint8_t* const*)(g_hTable + 0x48);
        if (recs) {
            uint8_t* r = recs + (size_t)g_hIndex * 72;
            uint64_t one = 0x3F800000ull, z = 0;
            memcpy(r + 0x00, &one, 8); r[0x11] = 0; memset(r + 0x08, 0, 4);
            memcpy(r + 0x2C, &z, 8); memcpy(r + 0x14, &z, 8); memcpy(r + 0x1C, &z, 8); memcpy(r + 0x24, &z, 8);
            const float big = 3.40282347e38f;
            for (int k = 0; k < 4; k++) memcpy(r + 0x38 + 4 * k, &big, 4);
            if (settings && flags && settings[g_hIndex] && (settings[g_hIndex][0x14] & 1)) flags[g_hIndex] = 0;
        }
    }
    uint32_t* sf = FlagsOf(entity);
    if (sf) {
        uint32_t now = *sf;
        if (now & 1 && !(now & 2)) now &= ~1u;
        if (now & 8 && !(now & 0x10)) now &= ~8u;
        if (now & 0x20 && !(now & 0x40)) now &= ~0x20u;
        now &= ~4u;
        *sf = now;
    }
}
static int g_sinkLogged;
static void SinkTick(HfMod* mod, float dt)
{
    if (!g_heatSlot) return;
    if (dt <= 0.0f || dt > 0.5f) dt = 1.0f / 60.0f;
    for (int i = 0; i < PAIRS; i++) {
        Pair* p = &g_pairs[i];
        uint32_t e[2] = {p->a, p->b};
        for (int k = 0; k < 2; k++) {
            if (!e[k]) continue;
            if (!(p->sinkInit & (1 << k))) { p->sinkInit |= (uint8_t)(1 << k); p->spares[k] = SPARES; p->overheated[k] = 0; p->spent[k] = 0; }
            uint8_t* st = HeatOf(e[k]);
            if (!st) continue;
            float heat; memcpy(&heat, st + 4, 4);
            if (!(heat >= 0.0f && heat < 100000.0f)) continue;
            if (!p->overheated[k]) {
                if (!st[8]) continue;
                p->overheated[k] = 1; p->swapIn[k] = SWAP;
                if (g_sinkLogged < 40) { g_sinkLogged++; HF_API(mod)->log(mod, "heatsinks: laser %u overheated: %s", e[k], p->spares[k] ? "changing its heatsink" : "no spare left: spent"); }
            }
            if (p->overheated[k] && !p->spares[k]) {   /* 0.6.1: no spare left: that laser is spent (giblett) */
                if (!p->spent[k]) { p->spent[k] = 1; if (g_sinkLogged < 40) { g_sinkLogged++; HF_API(mod)->log(mod, "heatsinks: laser %u: out of heatsinks: spent", e[k]); } }
                st[8] = 1;   /* it stays overheated: the HUD shows it so */
                continue;
            }
            if (p->spares[k]) { float zero = 0.0f; memcpy(st + 4, &zero, 4); }   /* 0.6.5: the bar stays at 0 while it changes */
            if (!p->spares[k] || (p->swapIn[k] -= dt) > 0.0f) continue;
            p->spares[k]--;
            FreshSink(e[k], st);
            p->overheated[k] = 0;
            if (g_sinkLogged < 24) { g_sinkLogged++; HF_API(mod)->log(mod, "heatsinks: laser %u: fresh heatsink (%d spare left)", e[k], p->spares[k]); }
        }
    }
}

/* ---- 0.6.0: the gunner HUD's icons: the Prism's battery (its left arm's) beside both lasers' bars -----------------
 * The Hyperion's way (rail_tank.c 0.4.5): the tank HUD (game.dll 0x17BF610) asks each gun's rounds (0x742900; the
 * main gun's from +0x17BFB2B / +0x17BFC1E, the second's from +0x17BFF91 / +0x17C004F), then draws the main bar
 * (0x17C0880: the icon its sixth argument) and the second (0x17C0AE0: its fourth). For a Helios's lasers the icon is the
 * Strat Pack's giblett/prism_exosuit/icons/mech_laser (the Prism's battery: the pack's own data). Checked byte for byte. */
#define ICON_BATTERY "giblett/prism_exosuit/icons/mech_laser"
/* (pack 1.9.1) The pack already hooks these (one hook per mod on an address): the Prism's rounds and number setters
 * (prism_exosuit.c) and the Hyperion's bars (rail_tank.c) call the four functions below. */
static uint64_t g_iconBattery;
static volatile uint32_t g_mainEntity, g_secondEntity;
static volatile int g_barShots = -1;
static volatile DWORD g_barThread;
static int SparesOf(uint32_t e)
{
    for (int i = 0; i < PAIRS && e; i++) {
        if (g_pairs[i].a == e) return g_pairs[i].spent[0] ? 0 : g_pairs[i].spares[0] + 1;
        if (g_pairs[i].b == e) return g_pairs[i].spent[1] ? 0 : g_pairs[i].spares[1] + 1;
    }
    return -1;
}
static int OurA(uint32_t e) { for (int i = 0; i < PAIRS; i++) if (e && g_pairs[i].a == e) return 1; return 0; }
static int OurB(uint32_t e) { for (int i = 0; i < PAIRS; i++) if (e && g_pairs[i].b == e) return 1; return 0; }
/* the tank HUD asked a gun's rounds (game.dll 0x742900) from `rva`: the main bar's (+0x17BFB2B / +0x17BFC1E) or the
 * second's (+0x17BFF91 / +0x17C004F), whichever tank */
void LaserTankRounds(uint32_t entity, uint32_t rva)
{
    if (rva == 0x17BFB2Bu || rva == 0x17BFC1Eu) g_mainEntity = entity;
    if (rva == 0x17BFF91u || rva == 0x17C004Fu) g_secondEntity = entity;
}
/* a bar is about to be drawn (side 0 main: 0x17C0880, its number *number and its icon *icon (sixth argument); side 1
 * second: 0x17C0AE0, its icon its fourth): 1 when it is a Cerberus laser's, with its icon the Prism's battery, its number
 * the heatsinks left; LaserTankBarEnd after the game's drawing */
int LaserTankBarBegin(int side, uint64_t* number, uint64_t* icon)
{
    uint32_t e = side ? g_secondEntity : g_mainEntity;
    if (!(side ? OurB(e) : OurA(e))) return 0;
    if (!g_iconBattery && g_mod) g_iconBattery = HF_API(g_mod)->resource_hash(ICON_BATTERY);
    if (icon && (*icon >> 47) != 0 && g_iconBattery) *icon = g_iconBattery;
    int left = SparesOf(e);
    if (number && left >= 0) *number = (uint64_t)(uint32_t)left;   /* (the main bar's a2; 0.6.5: a4 is added to it) */
    g_barShots = left; g_barThread = GetCurrentThreadId();
    return 1;
}
void LaserTankBarEnd(void) { g_barThread = 0; g_barShots = -1; }
/* the bar's number (game.dll 0x143C9D0 / 0x1441D20, hash 0xA20FB2AA or 0xAB2A7B35) while a laser's bar draws */
int32_t LaserTankNumber(uint32_t hash, int32_t v)
{
    if (g_barThread && g_barThread == GetCurrentThreadId() && g_barShots >= 0 && (hash == 0xA20FB2AAu || hash == 0xAB2A7B35u)) return g_barShots;
    return v;
}
static void HudInit(HfMod* mod)
{
    ViewInit(mod);
    g_iconBattery = HF_API(mod)->resource_hash(ICON_BATTERY);
    HF_API(mod)->log(mod, "hud: the Prism's battery icon and the heatsinks left (of %d) on both lasers' bars (the pack's HUD hooks)", SPARES + 1);
}

/* ---- 0.7.3: the gunner's view without Armored Overhaul ----------------------------------------------------------
 * The gunner camera keeps to the Maelstrom gunner view preset's yaw limits (game.dll+0x32F9990, preset 26 of 0x90 bytes,
 * its limits at +0x4C: pitch min / max, yaw min / max; Armored Overhaul's turretcore finds and opens it the same way).
 * The game's are 20 degrees each side of the gun's own forward, and the laser guns' forward is turned round (their
 * barrel faces the front at a yaw of pi), so the view was held looking backwards. While the local player gunners a
 * Cerberus the preset's yaw goes to a full turn (the guns keep their own arc, so they still turn only round the front);
 * on getting out it is put back, unless something else (Armored Overhaul) has changed it meanwhile. */
#define VIEW_PRESETS 0x32F9990u
#define VIEW_STRIDE 0x90u
#define VIEW_MAELSTROM 26u
static uintptr_t g_view;          /* the preset's address, or 0 (not found as expected) */
static float g_viewSaved[2];      /* the yaw limits before ours */
/* 0.7.7: the view's three distances (+0x24 near, +0x28 middle, +0x2C far: 2, 1, 0.5 m on the game's; Armored Overhaul's
 * Gunner Camera adds its reach to the same three) get view_back metres more while gunning a Cerberus */
static float g_viewBack = 4.0f, g_distSaved[3], g_distOurs[3];
static int g_distOpen;
static int g_viewOpen, g_viewLogged;
static void ViewInit(HfMod* mod)
{
    size_t size = 0;
    uintptr_t base = HF_API(mod)->module_base("game.dll", &size);
    if (!base) return;
    uintptr_t rec = base + VIEW_PRESETS + VIEW_MAELSTROM * VIEW_STRIDE;
    uint32_t id[3]; float lim[4];
    if (HF_API(mod)->read(rec - VIEW_STRIDE, &id[0], 4) || HF_API(mod)->read(rec, &id[1], 4) || HF_API(mod)->read(rec + VIEW_STRIDE, &id[2], 4)
        || HF_API(mod)->read(rec + 0x4C, lim, 16)) return;
    if (id[1] != VIEW_MAELSTROM || id[0] != VIEW_MAELSTROM - 1 || id[2] != VIEW_MAELSTROM + 1 || !(lim[2] >= -180.0f && lim[3] <= 180.0f && lim[2] < lim[3])) {
        HF_API(mod)->log(mod, "view: the Maelstrom gunner view preset is not as expected (ids %u %u %u): the camera is left as it is", id[0], id[1], id[2]);
        return;
    }
    g_view = rec;
    HF_API(mod)->log(mod, "view: the Maelstrom gunner view preset at game.dll+%X: pitch %.0f..%.0f, yaw %.0f..%.0f", VIEW_PRESETS + VIEW_MAELSTROM * VIEW_STRIDE,
        lim[0], lim[1], lim[2], lim[3]);
}
static void CameraTick(HfMod* mod)
{
    if (!g_view) return;
    int gunning = 0;
    for (int i = 0; i < PAIRS; i++) if (g_pairs[i].tank && Gunner(&g_pairs[i])) gunning = 1;
    float yaw[2];
    if (HF_API(mod)->read(g_view + 0x54, yaw, 8)) return;
    if (gunning && !g_viewOpen) {
        if (yaw[0] <= -179.0f && yaw[1] >= 179.0f) return;   /* already a full turn (Armored Overhaul) */
        memcpy(g_viewSaved, yaw, 8);
        const float full[2] = {-180.0f, 180.0f};
        if (HF_API(mod)->write(g_view + 0x54, full, 8) == 0) {
            g_viewOpen = 1;
            float d[3], o[3];
            if (g_viewBack > 0.0f && !HF_API(mod)->read(g_view + 0x24, d, 12) && !HF_API(mod)->read(g_view + 0x34, o, 12)
                && d[0] >= 0.0f && d[0] < 50.0f && d[1] >= 0.0f && d[1] < 50.0f && d[2] >= 0.0f && d[2] < 50.0f) {
                memcpy(g_distSaved, d, 12);
                for (int k = 0; k < 3; k++) g_distOurs[k] = d[k] + g_viewBack;
                if (HF_API(mod)->write(g_view + 0x24, g_distOurs, 12) == 0) g_distOpen = 1;
                if (g_viewLogged < 6) HF_API(mod)->log(mod, "view: distances %.2f / %.2f / %.2f + %.1f m (offset side %.2f back %.2f up %.2f)", d[0], d[1], d[2], g_viewBack, o[0], o[1], o[2]);
            }
            if (g_viewLogged < 6) { g_viewLogged++; HF_API(mod)->log(mod, "view: gunning a Cerberus: the view turns all the way round (was %.0f..%.0f)", yaw[0], yaw[1]); }
        }
    }
    else if (!gunning && g_viewOpen) {
        g_viewOpen = 0;
        if (yaw[0] <= -179.0f && yaw[1] >= 179.0f) HF_API(mod)->write(g_view + 0x54, g_viewSaved, 8);
        if (g_distOpen) {
            float d[3]; g_distOpen = 0;
            if (!HF_API(mod)->read(g_view + 0x24, d, 12) && !memcmp(d, g_distOurs, 12)) HF_API(mod)->write(g_view + 0x24, g_distSaved, 12);
        }
        if (g_viewLogged < 6) { g_viewLogged++; HF_API(mod)->log(mod, "view: out of the Cerberus: the view's yaw back to %.0f..%.0f", g_viewSaved[0], g_viewSaved[1]); }
    }
}

/* ---- 0.7.4: the front arc ---------------------------------------------------------------------------------------
 * The guns' forward is a turret yaw of pi (0.5.6), their live record's +0x54 the yaw they turn to and +0x68 their yaw
 * (radians). Without Armored Overhaul's full turn the guns are kept within gun_arc of the front, so the barrels do not
 * swing round into the hull when the gunner looks behind. */
static int g_frontLogged;
static float WrapPi(float a) { while (a > 3.14159265f) a -= 6.2831853f; while (a <= -3.14159265f) a += 6.2831853f; return a; }
static void FrontTick(HfMod* mod)
{
    float deg = g_gunArc > 0.0f ? g_gunArc : g_maelArc;
    if (!g_front || deg >= 180.0f) return;
    float arc = deg * 0.01745329f;
    for (int i = 0; i < PAIRS; i++) {
        uint32_t e[2] = {g_pairs[i].a, g_pairs[i].b};
        for (int k = 0; k < 2; k++) {
            uint8_t* r = e[k] && (g_pairs[i].spun & (1 << k)) ? TurretLive(e[k]) : NULL;
            if (!r) continue;
            {   /* 0.7.5: a yaw of 0 is a new (or reset) gun's, facing back: it starts at the front instead */
                float to, yaw; memcpy(&to, r + 0x54, 4); memcpy(&yaw, r + 0x68, 4);
                if (fabsf(yaw) < 0.001f && fabsf(to) < 0.001f) { float pi = 3.14159265f; memcpy(r + 0x54, &pi, 4); memcpy(r + 0x68, &pi, 4); continue; }
            }
            for (int o = 0x54; o <= 0x68; o += 0x14) {
                float v; memcpy(&v, r + o, 4);
                if (!(v > -10.0f && v < 10.0f)) continue;
                float d = WrapPi(v - 3.14159265f);
                if (d > arc || d < -arc) {
                    float c = WrapPi(3.14159265f + (d > 0 ? arc : -arc));
                    memcpy(r + o, &c, 4);
                    if (g_frontLogged < 6) { g_frontLogged++; HF_API(mod)->log(mod, "front: gun %u +0x%X %.2f held at %.2f (arc %.0f)", e[k], o, v, c, deg); }
                }
            }
        }
    }
}

/* ---- 0.7.6: the view starts at the front -------------------------------------------------------------------------
 * The gunner view starts along the gun's own forward, which on the laser guns is behind the tank. Nothing in the data
 * says where it starts, so on getting in the view is turned round as the player would turn it: small mouse moves (the
 * game's own input, SendInput) until the gun's wanted yaw (its live record's +0x54, from the aim) is the front (pi).
 * The first moves find which way and how far a count turns it; stops at the front or after TURN_FOR ms (turn_view = 0
 * in laser-tank.ini: off). Only while the game's window is in front. */
#define TURN_FOR 3000
static int g_turnView = 1;
static uint32_t g_turnGun;     /* the gun being turned to the front, or 0 */
static int g_turnPhase, g_turnFrames, g_turnLogged;
static float g_turnStart, g_turnGain;   /* radians per count */
static ULONGLONG g_turnAt;
static uint32_t g_turnSeen;    /* the gun last gunned (a new one starts a turn) */
static int GameInFront(void)
{
    HWND w = GetForegroundWindow(); DWORD pid = 0;
    if (w) GetWindowThreadProcessId(w, &pid);
    return pid == GetCurrentProcessId();
}
static void MoveMouse(int dx)
{
    INPUT in; memset(&in, 0, sizeof in);
    in.type = INPUT_MOUSE; in.mi.dx = dx; in.mi.dwFlags = MOUSEEVENTF_MOVE;
    SendInput(1, &in, sizeof in);
}
static int g_turnLeft, g_turnWait;   /* counts still to send this step; frames to wait before measuring again */
static void TurnTick(HfMod* mod)
{
    uint32_t gun = 0;
    for (int i = 0; i < PAIRS; i++) if (g_pairs[i].a && Gunner(&g_pairs[i])) gun = g_localWeapon;
    if (gun != g_turnSeen) {
        g_turnSeen = gun;
        g_turnGun = (gun && g_turnView && g_front) ? gun : 0;
        g_turnPhase = 0; g_turnFrames = 0; g_turnLeft = 0; g_turnWait = 0; g_turnAt = GetTickCount64();
    }
    if (!g_turnGun) return;
    ULONGLONG now = GetTickCount64();
    if (now - g_turnAt < 300) return;   /* the seat's view first */
    uint8_t* r = TurretLive(g_turnGun);
    float to; if (!r) return; memcpy(&to, r + 0x54, 4);
    float e = WrapPi(to - 3.14159265f);
    const char* end = NULL;
    /* 0.7.7: 0.7.6 moved the mouse every frame by what the last frame's yaw said, and the view's lag made it swing
     * left and right. Now: a probe of PROBE counts, a wait for the view to settle, then the whole turn worked out once
     * and sent in a few even moves, a wait, and at most two smaller corrections the same way. */
    enum { PROBE = 200, SETTLE = 12, CHUNK = 250 };
    if (now - g_turnAt > 300 + TURN_FOR) end = "out of time";
    else if (!GameInFront()) return;
    else if (g_turnLeft) { int dx = g_turnLeft > CHUNK ? CHUNK : g_turnLeft < -CHUNK ? -CHUNK : g_turnLeft; MoveMouse(dx); g_turnLeft -= dx; if (!g_turnLeft) g_turnWait = SETTLE; }
    else if (g_turnWait) g_turnWait--;
    else if (g_turnPhase == 0) { g_turnStart = e; g_turnLeft = PROBE; g_turnPhase = 1; }
    else if (g_turnPhase == 1) {
        float d = WrapPi(e - g_turnStart);
        if (fabsf(d) < 0.005f) end = "the view did not move";
        else { g_turnGain = d / (float)PROBE; g_turnPhase = 2; }
    }
    if (!end && g_turnPhase >= 2 && !g_turnLeft && !g_turnWait) {
        if (fabsf(e) < 0.05f) end = "at the front";
        else if (g_turnPhase > 4) end = "close enough";
        else {
            float want = -e / g_turnGain;
            if (want > 20000.0f) want = 20000.0f; if (want < -20000.0f) want = -20000.0f;
            g_turnLeft = (int)want; if (!g_turnLeft) g_turnLeft = want > 0 ? 1 : -1;
            g_turnPhase++;
        }
    }
    if (end) {
        if (g_turnLogged < 8) { g_turnLogged++; HF_API(mod)->log(mod, "view: turned to the front for gun %u: %s (yaw %.2f from the front, %.5f per count)", g_turnGun, end, e, g_turnGain); }
        g_turnGun = 0; g_turnLeft = 0;
    }
}

static void QTick(HfMod* mod, float dt, void* user)
{
    (void)user;
    (void)dt;
    SinkTick(mod, dt);
    CameraTick(mod);
    (void)RestTick;
    SpinTick(mod);
    TurnTick(mod);    /* 0.7.6: before FrontTick holds the wanted yaw */
    FrontTick(mod);   /* 0.7.5: after SpinTick (before it, a new gun's yaw of 0 was held at the arc's edge, so SpinTick left it off to the side) */
    WakeTick(mod);   /* 0.4.3: off: the flag is the entity's (every component's update skips it): 0.4.2's lasers never fired */
    SmokeTick(mod);
    AimTick(mod);     /* (both idle without the launcher) */
    WieldTick(mod);
    {   /* research (0.5.6): a vanilla Maelstrom's gun while the local player holds it, every 2 s (10 lines) */
        static ULONGLONG lastV; static int nv;
        ULONGLONG now = GetTickCount64();
        if (g_vanillaGun && g_localWeapon == g_vanillaGun && nv < 10 && now - lastV >= 2000) { lastV = now; nv++; LogLive(mod, "gunning: a vanilla Maelstrom's gun", g_vanillaGun); }
    }
    {   /* while the local player gunnes a Helios: its aim records once a second (20 lines) */
        static ULONGLONG last; static int n;
        ULONGLONG now = GetTickCount64();
        for (int i = 0; i < PAIRS && n < 20; i++) {
            Pair* p = &g_pairs[i];
            if (!Gunner(p) || now - last < 1000) continue;
            last = now; n++;
            uint32_t e[3] = {p->a, p->b, p->aw}; const char* nm[3] = {"left laser", "right laser", "launcher"};
            LogAim(mod, "gunning", e, nm, 3);
            if (n % 2) LogLive(mod, "gunning: left laser", p->a);
        }
    }
    {
        ULONGLONG now = GetTickCount64();
        if (g_vanillaGun && now - g_vanillaBorn < 6000 && (int)((now - g_vanillaBorn) / 500) >= g_vanillaLog) {
            g_vanillaLog++;
            uint8_t* r = TurretState(g_vanillaGun); uint8_t* q = TurretState(g_vanillaAw);
            float f[3] = {0, 0, 0}, h[3] = {0, 0, 0};
            if (r) memcpy(f, r + 4, 12);
            if (q) memcpy(h, q + 4, 12);
            { uint32_t e[2] = {g_vanillaGun, g_vanillaAw}; const char* n[2] = {"vanilla gun", "vanilla launcher"}; LogAim(mod, "a vanilla Maelstrom", e, n, 2);
              const float* m = Xform(g_vanillaGun); const float* t2 = Xform(g_vanillaGun - 1);
              if (m && t2 && g_vanillaLog <= 3) HF_API(mod)->log(mod, "poses (a vanilla Maelstrom): its hull? %u rot (%.3f %.3f %.3f %.3f); gun rot (%.3f %.3f %.3f %.3f)",
                  g_vanillaGun - 1, t2[8], t2[9], t2[10], t2[11], m[8], m[9], m[10], m[11]); }
            if (g_vanillaLog <= 3) LogLive(mod, "a vanilla Maelstrom's gun", g_vanillaGun);
            HF_API(mod)->log(mod, "turret state (a vanilla Maelstrom): gun %u: %u %.4f %.2f %.2f; launcher %u: %u %.4f %.2f %.2f", g_vanillaGun,
                r ? r[0] : 0, f[0], f[1], f[2], g_vanillaAw, q ? q[0] : 0, h[0], h[1], h[2]);
        }
        for (int i = 0; i < PAIRS; i++) {
            Pair* p = &g_pairs[i];
            if (!p->a || !p->b || !p->tank) continue;
            if (!p->born) p->born = now;
            if (now - p->born < 12000 && (int)((now - p->born) / 500) >= p->tlog) { p->tlog++; if (p->tlog <= 3) { LogTurrets(mod, p, "after the spawn"); LogPoses(mod, p); } }
        }
    }
    if (!g_origPress || !g_triggerSlot) return;
    uint8_t* t = *(uint8_t* const*)g_triggerSlot;
    if (!t) return;
    HWND w = GetForegroundWindow(); DWORD pid = 0;
    if (w) GetWindowThreadProcessId(w, &pid);
    int mmb = pid == GetCurrentProcessId() && (GetAsyncKeyState(g_missileKey) & 0x8000);
    for (int i = 0; i < PAIRS; i++) {
        Pair* p = &g_pairs[i];
        int want = mmb && Gunner(p) && p->aw;
        if (want && !p->qHeld) {
            p->qHeld = 1;
            if (Trigger(p->aw)) g_origPress(NULL, p->aw);
            if (g_qLogged < 16) { g_qLogged++; HF_API(mod)->log(mod, "buttons: middle click: the missile launcher %u pressed", p->aw); }
        } else if (!want && p->qHeld) {
            p->qHeld = 0;
            g_origRelease(t, p->aw);
        }
    }
}
static void Holding(HfMod* mod, const HfEventInfo* event, void* user)
{
    (void)user;
    const HfWeaponEvent* w = (const HfWeaponEvent*)event;
    static int logged;
    if (logged++ < 20) HF_API(mod)->log(mod, "held: entity %u (resource %016llx, selection %u)", w->entity, (unsigned long long)w->resource, w->selection);
    if (w->entity) g_localWeapon = w->entity;
}
static void QHooks(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    size_t size = 0;
    uintptr_t base = hf->module_base("game.dll", &size);
    if (!base || !g_triggerSlot) return;
    if (!hf->code_matches(base + 0x7413D0u, "48 89 4C 24 08 53 55 56 57 41 55 41 56 41 57 48 83 EC 20 48 8B 05")
        || !hf->code_matches(base + 0x7417A0u, "48 89 5C 24 18 48 89 6C 24 20 56 57 41 54 48 83 EC 20 45 33 E4 8B DA 3B 15")
        || !hf->code_matches(base + 0x77E83Au, "8B D6 E8 8F 2B FC FF")) {
        hf->log(mod, "Q: the weapon press and release (game.dll+7413D0, +7417A0) are not as expected: Q does nothing");
        return;
    }
    if (hf->hook(mod, base + 0x7413D0u, (void*)Press, (void**)&g_origPress)) { hf->log(mod, "Q: hooking the press failed: %s", hf->last_log(mod)); g_origPress = NULL; return; }
    if (hf->hook(mod, base + 0x7417A0u, (void*)Release, (void**)&g_origRelease)) { hf->log(mod, "Q: hooking the release failed: %s", hf->last_log(mod)); return; }
    hf->log(mod, "Q: the weapon press and release hooked: the missile button (key %d) fires the missile pods", g_missileKey);
    if (!hf->code_matches(base + 0x6128B0u, "48 8B C4 48 89 58 10 55 56 57 41 54 41 55 41 56 41 57 48 8D A8 18 FB FF FF 48 81 EC B0 05 00 00")
        || !hf->code_matches(base + 0x61405Bu, "8B 85 18 05 00 00 85 C0 75 19")) {
        hf->log(mod, "missile: the projectile fire (game.dll+6128B0) is not as expected: the pods fire the Commando's missiles");
        return;
    }
    if (hf->hook(mod, base + 0x6128B0u, (void*)Fire, (void**)&g_origFire)) hf->log(mod, "missile: hooking the projectile fire failed: %s", hf->last_log(mod));
    else hf->log(mod, "missile: the projectile fire hooked: a Helios's pods fire EMS missiles");
}

/* the missile: no damage of its own, the EMS mortar shell's impact explosion */
static void Rows(HfMod* mod, HfEvent event, void* user)
{
    (void)event; (void)user;
    const HfApi* hf = HF_API(mod);
    uint8_t* d = g_missileDamage ? (uint8_t*)hf->damage_row(g_missileDamage) : NULL;
    if (d) { int32_t was[2], z[2] = {0, 0}; memcpy(was, d + 4, 8); memcpy(d + 4, z, 8);
        hf->log(mod, "missile damage %u: %d / %d -> 0 / 0", g_missileDamage, was[0], was[1]); }
    HfProjectileSettings* m = g_missile ? (HfProjectileSettings*)hf->projectile_row(g_missile) : NULL;
    const HfProjectileSettings* e = g_emsShell ? (const HfProjectileSettings*)hf->projectile_row(g_emsShell) : NULL;
    if (m && e) {
        hf->log(mod, "missile %u: impact explosion %u -> %u (the EMS mortar shell's), expiry %u", g_missile, m->impact_explosion, e->impact_explosion, m->expiry_explosion);
        g_emsExplosion = e->impact_explosion;
        /* 0.6.6: still smoke: the shell's own look (row +0x48, the mortar shell's trail) off; ours only (type 369) */
        HfProjectileSettings* ew = (HfProjectileSettings*)e;
        /* 0.6.6: the shell's look off (0.6.9 kept it for its sparks: the game crashed on the EMS: off again) */
        hf->log(mod, "EMS shell %u: its look %016llx off", g_emsShell, (unsigned long long)ew->spawn_effect);
        ew->spawn_effect = 0;
        m->impact_explosion = e->impact_explosion;
    } else hf->log(mod, "ERROR: the missile's or the EMS shell's row is unreadable: the missile keeps its blast");
}

/* ---- 0.7.1 (pack 1.9.2): damage (giblett: both lasers on a Bile Titan's head kill it in 3 s) ----------------------
 * The lasers' beams deal the LAS-98's damage (DamageInfo 507, shared with every LAS-98 beam, so not edited): 350
 * standard / 200 durable a second at armour penetration 4. A Bile Titan's head: 1500 health, heavy armour (4: AP equal
 * to it deals 65%), 95% durable: 0.65 x (0.05 x 350 + 0.95 x 200) = 135 a second a beam, 810 in 3 s from two. So a
 * Cerberus beam's hits (dealt by one of its guns: their network ids from the spawn events) are x DAMAGE_SCALE before
 * the game's armour: 1500 / 810. */
#define DAMAGE_SCALE 1.85f
/* 0.8.0 (pack 1.12.0, giblett: one beam about 75% of the Maelstrom's gun): on HellForge 0.5 the guns fire a beam of
 * their own (own_beam.h) dealing a damage row of their own. The Maelstrom's gun fires projectile 251 at 1200 a minute,
 * each round DamageInfo 205: 150 standard / 35 durable, AP 4: 3000 / 700 a second. A beam deals its row's values a
 * second, so 75%: 2250 / 525 at AP 4 (the LAS-98's, copied). DAMAGE_SCALE is then not applied; on HellForge 0.4 it is. */
#define BEAM_STANDARD 2250
#define BEAM_DURABLE 525
static void BeamTune(HfDamageInfo* d) { d->standard_damage = BEAM_STANDARD; d->durable_damage = BEAM_DURABLE; }
static const PrDamageDef kBeamDamage = {NAME "beam_damage", OWN_BEAM_DONOR_DAMAGE, OWN_BEAM_DONOR_DAMAGE, 0, 0, BeamTune};
static int g_dmgLogged;
static void DamagePre(HfMod* mod, const HfEventInfo* event, void* user)
{
    (void)user;
    HfDamagePreEvent* e = (HfDamagePreEvent*)event;
    HfDamageEvent* d = &e->damage;
    if (e->cancel || d->amount <= 0) return;
    int ours = 0;
    for (int i = 0; i < 16 && !ours; i++) ours = g_gunNet[i] && (d->dealer == g_gunNet[i] || d->owner == g_gunNet[i]);
    if (!ours) {   /* (to find the beam's dealer if it is not the gun: beam-like hits while a Cerberus is out) */
        static int other;
        if (g_gunNet[0] && other < 12 && (d->kind == 2 || d->kind == 3)) { other++; HF_API(mod)->log(mod, "damage: another beam-like hit (kind %u, element %u, dealer %u, owner %u, target %u, %d); the guns are %u / %u",
            d->kind, d->element, d->dealer, d->owner, d->target, d->amount, g_gunNet[0], g_gunNet[1]); }
        return;
    }
    if (g_ownBeam) return;   /* 0.8.0: the beam's own damage row: nothing to scale */
    int32_t before = d->amount;
    double v = (double)before * DAMAGE_SCALE + 0.5;
    d->amount = v > 2000000000.0 ? 2000000000 : (int32_t)v;
    if (g_dmgLogged < 20) { g_dmgLogged++; HF_API(mod)->log(mod, "damage: a laser's hit (kind %u, dealer %u, owner %u, target %u): %d -> %d",
        d->kind, d->dealer, d->owner, d->target, before, d->amount); }
}

static void Spawned(HfMod* mod, const HfEventInfo* event, void* user)
{
    (void)user;
    const HfSpawnEvent* s = (const HfSpawnEvent*)event;
    if ((s->resource == g_a || s->resource == g_b) && s->network) {
        static int next;
        g_gunNet[next] = s->network; next = (next + 1) % 16;
    }
    const char* what = s->resource == g_tank ? "tank" : s->resource == g_a ? "laser gun" : s->resource == g_b ? "second laser gun"
        : NULL;
    if (what) HF_API(mod)->log(mod, "spawned: %s (entity %u, %s)", what, s->entity, s->authority ? "ours" : "remote");
    if (s->resource == POD) HF_API(mod)->log(mod, "spawned: a Maelstrom missile pod (entity %u)", s->entity);
    if (s->resource == g_tank) MirrorAll(mod, "tank spawned");
    Pairing(s->resource, s->entity);
    if (s->resource == MAELSTROM_GUN) { g_vanillaGun = s->entity; g_vanillaAw = 0; g_vanillaBorn = GetTickCount64(); g_vanillaLog = 0; }
    if (s->resource == LAUNCHER && g_vanillaGun && s->entity + 4 > g_vanillaGun && s->entity < g_vanillaGun + 4) g_vanillaAw = s->entity;
    if (s->resource == POD || s->resource == g_tank || IS_SMOKE(s->resource) || s->resource == LAUNCHER)
        for (int i = 0; i < PAIRS; i++) if (g_pairs[i].a && (g_pairs[i].pod[0] == s->entity || g_pairs[i].tank == s->entity))
            HF_API(mod)->log(mod, "Cerberus: guns %u / %u, tank %u, pod %u, launcher %u, smoke %u", g_pairs[i].a, g_pairs[i].b, g_pairs[i].tank, g_pairs[i].pod[0], g_pairs[i].aw, g_pairs[i].smoke);
}

/* <install>\mods\laser-tank.ini: laser_base = sentry | handheld, twin = 0 | 1 */
static void LoadSettings(const HfApi* hf, HfMod* mod)
{
    char folder[1024], lower[1024], path[1100];
    snprintf(folder, sizeof folder, "%s", hf->mod_folder(mod));
    for (char* q = folder; *q; q++) if (*q == '/') *q = '\\';
    snprintf(lower, sizeof lower, "%s", folder);
    for (char* q = lower; *q; q++) *q = (char)tolower((unsigned char)*q);
    char* at = strstr(lower, "\\mods\\");
    if (at) folder[at - lower + 5] = 0;
    snprintf(path, sizeof path, "%s\\laser-tank.ini", folder);
    FILE* f = fopen(path, "rb");
    if (f) {
        char line[256];
        while (fgets(line, sizeof line, f)) {
            char* eq = strchr(line, '=');
            if (line[0] == '#' || !eq) continue;
            *eq = 0;
            char* key = line; while (isspace((unsigned char)*key)) key++;
            for (char* e = eq - 1; e >= key && isspace((unsigned char)*e); e--) *e = 0;
            char* val = eq + 1; while (isspace((unsigned char)*val)) val++;
            if (!strcmp(key, "laser_base")) g_sentry = strncmp(val, "handheld", 8) != 0;
            else if (!strcmp(key, "twin")) g_twin = atoi(val) == 1;
            else if (!strcmp(key, "twin_mode")) g_linked = !strncmp(val, "linked", 6);
            else if (!strcmp(key, "missile_key")) {
                if (!strncmp(val, "mmb", 3) || !strncmp(val, "middle", 6)) g_missileKey = VK_MBUTTON;
                else if (!strncmp(val, "mouse4", 6)) g_missileKey = VK_XBUTTON1;
                else if (!strncmp(val, "mouse5", 6)) g_missileKey = VK_XBUTTON2;
                else if (isalnum((unsigned char)val[0]) && !isalnum((unsigned char)val[1])) g_missileKey = toupper((unsigned char)val[0]);
            }
            else if (!strcmp(key, "tank_trait")) g_tankTrait = atoi(val) != 0;
            else if (!strcmp(key, "gun_down")) { float a = (float)atof(val); if (a >= 0.0f && a <= 60.0f) g_gunDown = a; }
            else if (!strcmp(key, "view_back")) { float a = (float)atof(val); if (a >= 0.0f && a <= 30.0f) g_viewBack = a; }
            else if (!strcmp(key, "turn_view")) g_turnView = atoi(val) != 0;
            else if (!strcmp(key, "gun_arc")) { float a = (float)atof(val); if (a == 0.0f || (a >= 5.0f && a <= 180.0f)) g_gunArc = a; }
            else if (!strcmp(key, "targeting_rest")) g_targetingRest = !strncmp(val, "keep", 4) ? -1000.0f : (float)atof(val);
        }
        fclose(f);
    }
    hf->log(mod, "settings: laser_base = %s, twin = %d, twin_mode = %s (%s%s)", g_sentry ? "sentry" : "handheld", g_twin,
        g_linked ? "linked" : "independent", path, f ? "" : ", not found: defaults");
}

int AddLaserTank(const HfApi* hf, HfMod* mod)
{
    g_mod = mod;
    LoadSettings(hf, mod);
    laserA.base = laserB.base = g_sentry ? HF_ENTITY_ALAS98_LASER_SENTRY : HF_ENTITY_LAS98_LASER_CANNON;
    if (!g_twin) tankMounts[1] = (HfMountDef){0};
    g_ownBeam = OwnBeamAdd(hf, mod, NAME "beam", PrDamage(hf, mod, &kBeamDamage));   /* 0.8.0 */
    HfDamage md = {sizeof md};
    md.base = COMMANDO_DAMAGE;
    md.name = NAME "missile_damage";
    g_missileDamage = hf->add_damage(mod, &md);
    HfProjectile mp = {sizeof mp};
    mp.base = COMMANDO_MISSILE;
    mp.name = NAME "ems_missile";
    mp.damage = g_missileDamage;
    g_missile = hf->add_projectile(mod, &mp);
    HfProjectile es = {sizeof es};
    es.base = HF_PROJECTILE_AM23_EMS_MORTAR_SENTRY;
    es.name = NAME "ems_shell";   /* read only: its impact explosion */
    g_emsShell = hf->add_projectile(mod, &es);
    if (!g_missile) hf->log(mod, "the EMS missile was refused (%s): the pods fire the Commando's", hf->last_log(mod));
    g_tank = hf->register_entity(mod, &tank);
    if (!g_tank) {   /* 0.6.4: without our smoke launcher copy if that is what was refused */
        hf->log(mod, "the tank was refused (%s): again with the Maelstrom's own smoke launcher", hf->last_log(mod));
        tankMounts[2] = (HfMountDef){0};
        g_tank = hf->register_entity(mod, &tank);
    } else g_smokeCopy = hf->resource_hash(smokeE.name);
    if (!g_tank) { hf->log(mod, "the tank was refused: %s", hf->last_log(mod)); return 1; }
    g_a = hf->resource_hash(laserA.name);
    g_b = hf->resource_hash(laserB.name);

    static uint64_t payload[2];
    payload[0] = g_tank;
    payload[1] = HF_ENTITY_PELICAN_TRANSPORT;
    HfStratagem s = {sizeof s};
    s.base = HF_STRATAGEM_TD110_MAELSTROM;
    s.name = NAME "laser_tank";
    s.title = "Cerberus";
    s.icon = ICON_STRATAGEM;
    s.description = kDescription;
    s.code = "LDURRUR";
    s.payload = payload;
    s.payload_count = 2;
    s.loads_item = HF_ITEM_LAS98_LASER_CANNON;   /* the barrel's material and the beam's effects */
    s.package = MAELSTROM_PACKAGE;
    /* 0.3.4: its traits without HF_TRAIT_VEHICLE (the game's one-vehicle-per-loadout rule), so a Helios goes in a loadout
     * with another tank (tank_trait = 0 in laser-tank.ini also drops HF_TRAIT_TANK, the tank category's, if that alone
     * still keeps them apart) */
    /* 0.3.5: back to the Maelstrom's traits (0: the base's): dropping the vehicle trait broke Armored Overhaul */
    if (!g_tankTrait) s.flags = HF_TRAIT_BEAM | HF_TRAIT_HEAT;
    uint32_t type = AddPackStratagem(hf, mod, &s, 15);   /* the pack's supply section, after the TD-330 Hyperion */
    if (!type) { hf->log(mod, "the stratagem was refused: %s", hf->last_log(mod)); return 1; }

    hf->on(mod, HF_EVENT_ENTITIES_READY, Ready, NULL);
    hf->on(mod, HF_EVENT_PROJECTILES_READY, Rows, NULL);
    if (!PackFrame(hf, mod, QTick, NULL)) hf->log(mod, "Q: no frame callback: Q does nothing");
    if (!hf->subscribe(mod, HF_ON_WEAPON, Holding, NULL, 0)) hf->log(mod, "no weapon events: %s", hf->last_log(mod));
    if (!hf->subscribe(mod, HF_ON_STRATAGEM, Stratagem, NULL, 0)) hf->log(mod, "no stratagem events: %s", hf->last_log(mod));
    if (!hf->subscribe(mod, HF_ON_MISSION_START, MissionStart, NULL, 0)) hf->log(mod, "no mission events: %s", hf->last_log(mod));
    if (g_twin && !PackFrame(hf, mod, TwinTick, NULL)) hf->log(mod, "twin: no frame callback: the second beam fires on its own button");
    if (!hf->subscribe(mod, HF_ON_SPAWN, Spawned, NULL, 0)) hf->log(mod, "no spawn events: %s", hf->last_log(mod));
    if (g_ownBeam) hf->log(mod, "damage: each beam deals %d / %d durable a second at AP 4 (75%% of the Maelstrom's gun), its own row", BEAM_STANDARD, BEAM_DURABLE);
    if (!hf->subscribe(mod, HF_ON_DAMAGE_PRE, DamagePre, NULL, 0)) hf->log(mod, "damage: no damage events: the lasers deal the LAS-98's: %s", hf->last_log(mod));
    hf->log(mod, "TD-115 Cerberus " VERSION " registered: stratagem %u, tank %016llx, laser gun %016llx (%s base%s)", type,
        (unsigned long long)g_tank, (unsigned long long)g_a, g_sentry ? "A/LAS-98 sentry" : "LAS-98", g_twin ? ", twin" : "");
    return 0;
}
