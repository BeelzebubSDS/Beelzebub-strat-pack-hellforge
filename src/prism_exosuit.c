/* EXO-51P Prism: a Lumberer-derived exosuit with laser weapons on its arms.
 *
 *   mount slot 0  left arm   an own_all copy of the Lumberer's flame arm (it keeps the arm's aiming joints and animation)
 *                            wearing giblett's custom model, built in Blender (HD2SDK) on the flame arm's own unit: the
 *                            flame barrel replaced by a mech-sized LAS-98, tied to elevation_02, the muzzle bone at its
 *                            mouth. The model ships in data/ under its own name (giblett/prism_exosuit/left_arm_unit), the
 *                            arm's physics copied under that name by hellforge-data.json; the vanilla Lumberer is untouched.
 *                            It still fires the flamethrower: the beam swap comes later.
 *   mount slot 1  right arm  an own_all copy of the Lumberer's AT-cannon arm wearing giblett's model (a mech-sized
 *                            Quasar, converted from the game's own Quasar unit, tied to the barrel joint), firing Quasar
 *                            shots (projectile 133) at QUASAR_RPM with the Quasar's sounds and muzzle flash. Its model
 *                            ships as data/9ba626afa44a3aa3.patch_1 (giblett/prism_exosuit/right_arm_unit).
 *
 * What the builds so far showed:
 *   0.1.0  a handheld LAS-98 / LAS-99 in slots 0 and 1 fires and aims, but its model does not swing (no arm joints).
 *   0.2.0  a weapon wearing another entity's model loses its muzzle (the beam fired from under the ground).
 *   0.3.0  only what slots 0 and 1 carry is aimed; models in slots 2 and 3 stay still.
 *   0.4.0  arm copies fire and move; an arm cannot be given a beam (HellForge cannot add a component).
 *   0.5.0  a custom model on the LAS-98's unit loads, but does not swing and was rolled 90 degrees.
 *   0.6.x  the flame arm with the custom model swings and aims, but on the Emancipator body it sits off the shoulder
 *          (the Emancipator's arm node is further out); the walker is now a Lumberer copy, the arm's own body.
 * Nothing vanilla is changed: every entity is a copy with records of its own (own_all). */
#include <ctype.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#ifdef _WIN32
#include <windows.h>
#endif
#include "beelzebub.h"
#include "own_beam.h"   /* pack 1.12.0: the beam arm's own beam and damage */
#include "private_rows.h"

#define NAME "giblett/prism_exosuit/"

#define QUASAR_ROUND HF_PROJECTILE_LAS99_QUASAR_CANNON
#define PATRIOT_LEFT_GUN 0x824B7E0C4C879EB5ull    /* (1.9.0) EXO-45 Patriot / left_gun: its editor page's entity */
#define PATRIOT_RIGHT_GUN 0x08F6089289C83D22ull   /* EXO-45 Patriot / right_gun */
#define QUASAR_DAMAGE 383u          /* (1.9.0) the LAS-99 shot's hit */
#define QUASAR_BLAST 67u            /* its impact blast */
#define QUASAR_BLAST_DAMAGE 384u
#define QUASAR_RPM 20.0f     /* one Quasar shot every 3 seconds */
#define QUASAR_SHOTS 20u   /* right = quasar only (the cannon arm's magazine) */

#define LUMBERER_FLAME_ARM 0x0736BEE2D6328726ull     /* EXO-51 Lumberer / left_gun (the flamethrower); its unit has the same id */
#define LUMBERER_CANNON_ARM 0x17C5D12D8D5DEE2Cull    /* EXO-51 Lumberer / right_gun (the AT cannon) */
#define PACKAGE_LASER_CANNON 0xCF1ACDE501CCFA1Bull   /* packages/generated/loadout/laser_cannon (the LAS-98's and LAS-99's archive) */
#define PELICAN_TRANSPORT HF_ENTITY_PELICAN_TRANSPORT

static const char kDescription[] =
    "An exosuit fitted with a continuous-beam laser cannon and a Quasar charge projector. Each suit carries a single "
    "battery, so every second of beam counts.";

/* ---- slot 0: the left arm (Lumberer flame arm, custom model) ---------------------------------------------------- */
/* A copy of the Lumberer's flame arm, so it keeps the arm's aiming joints and animation, wearing giblett's model: the
 * flame barrel replaced by a mech-sized LAS-98, tied to elevation_02 (the barrel joint), the muzzle bone at its mouth.
 * It still fires the flamethrower for now; the beam comes later. */
static const HfEntityDef laserArm = {
    .size = sizeof(HfEntityDef),
    .name = NAME "left_laser_arm",
    .base = LUMBERER_FLAME_ARM,
    .unit = NAME "left_arm_unit",      /* data/9ba626afa44a3aa3.patch_0 */
    .own_all = 1,
};

/* ---- slot 1: the Quasar arm (Lumberer cannon arm, custom model) ---------------------------------------------------------------- */
static const HfSet quasarSet[] = {
    {HF_FIELD(ProjectileWeapon, projectile), HF_U32(QUASAR_ROUND)},
    {HF_FIELD(WeaponMagazine, first_projectile), HF_U32(QUASAR_ROUND)},
    {HF_FIELD_AT(ProjectileWeapon, fire_rate, 0), HF_F32(QUASAR_RPM)},
    {HF_FIELD_AT(ProjectileWeapon, fire_rate, 1), HF_F32(QUASAR_RPM)},
    {HF_FIELD_AT(ProjectileWeapon, fire_rate, 2), HF_F32(QUASAR_RPM)},
    {HF_FIELD(ProjectileWeapon, infinite_ammo), HF_U8(0)},
    {HF_FIELD(ProjectileWeapon, projectile_entity), HF_U64(0)},
    {HF_FIELD(ProjectileWeapon, heat_buildup), HF_F32(0)},
    {HF_FIELD(ProjectileWeapon, maximum_heat), HF_F32(0)},
    {HF_FIELD(ProjectileWeapon, heat_bleed_speed), HF_F32(0)},
    {HF_FIELD(ProjectileWeapon, heat_bleed_delay), HF_F32(0)},
    {HF_FIELD(ProjectileWeapon, spinup_time), HF_F32(0)},
    {HF_FIELD(ProjectileWeapon, ejection_effect), HF_U64(0)},
    {HF_FIELD(ProjectileWeapon, casing_effect), HF_U64(0)},
    {HF_FIELD(ProjectileWeapon, link_effect), HF_U64(0)},
    {HF_FIELD(ProjectileWeapon, casing_audio_event), HF_U32(0)},
    {HF_FIELD(ProjectileWeapon, casing_playbacks), HF_U32(0)},
    {HF_FIELD(ProjectileWeapon, weapon_function_projectile_type), HF_U32(0)},
    {HF_FIELD(WeaponMagazine, capacity), HF_U32(QUASAR_SHOTS)},
    {HF_FIELD(WeaponMagazine, starting_magazines), HF_U32(0)},
    {HF_FIELD(WeaponMagazine, magazines_from_supply), HF_U32(0)},
    {HF_FIELD(WeaponMagazine, max_magazines), HF_U32(0)},
    {HF_FIELD(WeaponMagazine, reload_threshold), HF_U32(0)},
    {HF_FIELD(WeaponMagazine, chambered), HF_U8(0)},
    {0}
};
static const HfCopy quasarCopy[] = {
    HF_COPY_GROUP(HF_ENTITY_LAS99_QUASAR_CANNON, ProjectileWeapon, firing_sounds),
    {HF_ENTITY_LAS99_QUASAR_CANNON, HF_FIELD(ProjectileWeapon, muzzle_flash)},
    {HF_ENTITY_LAS99_QUASAR_CANNON, HF_FIELD(ProjectileWeapon, shockwave_type)},
    {HF_ENTITY_LAS99_QUASAR_CANNON, HF_FIELD(ProjectileWeapon, use_faint_shockwave)},
    {0}
};
/* A copy of the Lumberer's AT-cannon arm (it keeps the arm's aiming joints, its fit on the Lumberer's shoulder and its
 * recoil animation), wearing giblett's model: a mech-sized Quasar tied to the barrel joint, the muzzle bone at its
 * mouth, the Quasar's own materials. It fires the Quasar's shot with the Quasar's sounds. */
static const HfEntityDef quasarArm = {
    .size = sizeof(HfEntityDef),
    .name = NAME "right_quasar_arm",
    .base = LUMBERER_CANNON_ARM,
    .unit = NAME "right_arm_unit",     /* data/9ba626afa44a3aa3.patch_1 */
    .copy = quasarCopy,
    .set = quasarSet,
    .own_all = 1,
};

/* ---- 0.9.0: the real weapons wearing the custom arm models (weapons = native) ---------------------------------------
 * The LAS-98 (a real beam, BeamWeaponComponentData) and the LAS-99 (its own charge-up, heat and Quasar shot) as the
 * arm entities, each with the custom arm unit, which has the Lumberer arm's aiming joints and a "muzzle" bone at the
 * new barrel's mouth. 0.9.0 with both on: the arms swung, a short beam came from under the ground, then the game
 * crashed (helldivers2.exe+0xd3e4ac) 18 s after the drop; 0.9.1 turns them on one at a time and dumps the records. */
/* A battery, not heatsinks (the walker does not pass the reload to its arms, so a heatsink swap cannot happen): the
 * LAS-98's heat with no cooling at all, so the 100 heat units are the charge and a full heat bar is an empty battery.
 * It drains at 100 / battery_seconds a second while the beam is on (the default 67.5 s: the Patriot minigun's 1350 rounds
 * at 1200 RPM); a tap costs nothing extra (no heat per shot). */
static HfSet laserNativeSet[] = {
    {HF_FIELD(WeaponData, stationary_while_firing), HF_U8(0)},
    {HF_FIELD(WeaponHeat, heat_per_second), HF_F32(100.0 / 67.5)},  /* filled from the settings */
    {HF_FIELD(WeaponHeat, heat_per_shot), HF_F32(0)},
    {HF_FIELD(WeaponHeat, cool_per_second), HF_F32(0)},
    {HF_FIELD(WeaponHeat, cool_per_second_overheated), HF_F32(0)},
    {HF_FIELD(WeaponHeat, starting), HF_U32(0)},      /* no heatsinks: the HUD's "0/2" */
    {HF_FIELD(WeaponHeat, spare), HF_U32(0)},
    {HF_FIELD(WeaponHeat, from_supply), HF_U32(0)},
    {0}
};
static const HfEntityDef laserNative = {
    .size = sizeof(HfEntityDef),
    .name = NAME "left_beam_arm",
    .base = HF_ENTITY_LAS98_LASER_CANNON,
    .unit = NAME "left_arm_unit",
    .set = laserNativeSet,
    .own_all = 1,
};
static HfSet quasarNativeSet[] = {
    {HF_FIELD(WeaponData, stationary_while_firing), HF_U8(0)},
    {HF_FIELD(ProjectileWeapon, projectile), HF_U32(QUASAR_ROUND)},   /* the mod's own copy of it (add_projectile) */
    /* 1.8.2: the cooldown after a shot (the shot's 100 heat at this rate): filled from quasar_cooldown. The LAS-99's own is
     * 6.66 a second (15 s); 10 a second (10 s) plus its 3.03 s charge is a shot every 13 s: 2000 / 13 = 153 DPS */
    {HF_FIELD(WeaponHeat, cool_per_second), HF_F32(100.0 / 10.0)},
    {HF_FIELD(WeaponHeat, cool_per_second_overheated), HF_F32(100.0 / 10.0)},
    {0}
};
/* The Quasar shot under a type of the mod's own, so its row's HUD icon (+0x10) can be the bolt without touching the
 * LAS-99's. 0 until added. */
static uint32_t g_quasarRound;
#define ICON_BOLT NAME "icons/ammo_bolt"   /* hellforge-data.json: images/ammo_bolt.png (the HUD ammunition format) */
static const HfEntityDef quasarNative = {
    .size = sizeof(HfEntityDef),
    .name = NAME "right_charge_arm",
    .base = HF_ENTITY_LAS99_QUASAR_CANNON,
    .unit = NAME "right_arm_unit",
    .set = quasarNativeSet,
    .own_all = 1,
};

/* ---- 0.12.0: the beam on a 40-K Meltagun (left = cells, the default) ---------------------------------------------
 * The Meltagun is the one vanilla beam weapon with a magazine: each pulse spends a round, so the HUD counts its ammo DOWN
 * with no heat bar, heatsinks or alarm. Its beam record gets the LAS-98's beam (type, look, sound: +0x00..+0x63, copied
 * at PrismReady) and keeps a magazine-friendly pulse: 1 s pulses back to back at 60 a minute while the trigger is held,
 * one round each, so the magazine holds battery_seconds of beam. Its charge is cut to a flick and fires at full by
 * itself, so holding the trigger keeps the beam on. */
static HfSet laserCellsSet[] = {
    {HF_FIELD(WeaponData, stationary_while_firing), HF_U8(0)},
    {HF_FIELD(WeaponMagazine, capacity), HF_U32(68)},          /* filled from the settings: battery_seconds rounds */
    {HF_FIELD(WeaponMagazine, starting_magazines), HF_U32(0)},
    {HF_FIELD(WeaponMagazine, magazines_from_supply), HF_U32(0)},
    {HF_FIELD(WeaponMagazine, max_magazines), HF_U32(0)},
    {HF_FIELD(WeaponMagazine, chambered), HF_U8(0)},
    {HF_FIELD(WeaponCharge, level_1), HF_F32(0)},
    {HF_FIELD(WeaponCharge, level_2), HF_F32(0.02)},
    {HF_FIELD(WeaponCharge, level_3), HF_F32(0.04)},
    {HF_FIELD(WeaponCharge, auto_fire_at_full), HF_U8(1)},
    {HF_FIELD(BeamWeapon, fire_rate), HF_I32(60)},
    {HF_FIELD(BeamWeapon, pulse_beams), HF_I32(1)},
    {HF_FIELD(BeamWeapon, pulse_seconds), HF_F32(1.0)},
    {0}
};
static const HfEntityDef laserCells = {
    .size = sizeof(HfEntityDef),
    .name = NAME "left_cell_arm",
    .base = HF_ENTITY_40K_MELTAGUN,
    .unit = NAME "left_arm_unit",
    .set = laserCellsSet,
    .own_all = 1,
};

/* ---- settings: <installation>\mods\prism-exosuit.ini ---------------------------------------------------------- */
#define LEFT_FLAME 0
#define LEFT_BEAM 1   /* the LAS-98 itself, its heat bar as the battery (0.11) */
#define LEFT_CELLS 2  /* the beam on a Meltagun's magazine: the HUD counts down (0.12, the default) */
static int g_beam = LEFT_BEAM;    /* left = beam (default) | cells (0.12.0, dropped as default: too many side effects) | flame */
static int g_charge = 1;  /* 1.8.3: charge by default (without the ini, 1.8.2 and before gave the 60-shot cannon arm). right = charge (the LAS-99 itself wearing the custom model) or quasar (0.8.0: Quasar shots from the cannon arm) */
/* The beam's damage x this (HF_ON_DAMAGE_PRE). The LAS-98 deals 350 standard / 200 durable a second; the Patriot's
 * minigun 90 (23 durable) a bullet at 1200 RPM, 1800 / 460 a second: 1800 / 350. */
static float g_beamScale = 1800.0f / 350.0f;
/* 0.14.0 (default, beam_damage_mode = live): while the local player is in a Prism, the laser cannon's damage row
 * (DamageInfo 507: every LAS-98 beam, the laser sentry's and the Automaton laser turret's on this machine) is set live
 * to the minigun's numbers, and put back on leaving. beam_damage_mode = hits: 0.12's per-hit multiplier instead. */
#define DAMAGE_LAS98 507u
static int g_liveDamage = 1;
static int g_beamStandard = 1800, g_beamDurable = 460;
/* pack 1.12.0: on HellForge 0.5 the beam arm fires a beam of its own (own_beam.h) dealing a damage row of its own with
 * these numbers, whatever beam_damage_mode says: no live edit of row 507 (which every LAS-98 beam on this machine deals,
 * a teammate's included) and no per-hit scale. On HellForge 0.4, beam_damage_mode works as before. */
static uint32_t g_ownBeam;
static void PrismBeamTune(HfDamageInfo* d) { d->standard_damage = g_beamStandard; d->durable_damage = g_beamDurable; }
static const PrDamageDef kPrismBeamDamage = {NAME "beam_damage", OWN_BEAM_DONOR_DAMAGE, OWN_BEAM_DONOR_DAMAGE, 0, 0, PrismBeamTune};
static int g_prismOut, g_inPrism;      /* a Prism of ours is out; the local player is in it (the live damage is on) */
static uint32_t g_walkerEntity;
static void SetInPrism(HfMod* mod, int in, const char* why);
static unsigned g_quasarShots = 20;      /* Quasar shots a mech gets (giblett: 20; the Lumberer cannon has 25); 0: no limit */
static float g_batterySeconds = 67.5f;
static float g_quasarCooldown = 10.0f;   /* quasar_cooldown: seconds from a Quasar shot until it can charge again (the LAS-99's: 15) */
static int g_dumpCode;   /* dump_code = 1: write game.dll and the exe, as loaded, to the session's logs folder (HUD mapping) */
int PrismDumpWanted(void) { return g_dumpCode; }
static int g_hudNumbers = 1;
static int g_iconMode = 4;           /* hud_icon = prism (4, default: the battery and cell icons) | game (0) | bolt (1) | cycle (2) | <hex resource> (3) */
static uint64_t g_iconLaser, g_iconQuasar;
static uint64_t g_iconPick;
#define ICONS 160
static uint64_t g_icons[ICONS];      /* 0.17.3: every icon the projectile rows name (the HUD's ammunition icons) */
static unsigned g_iconCount;   /* hud_numbers = 0: leave the Exosuit's bar numbers as the game has them */
static int g_hudWatch;   /* hud_watch = 1: 0.16.0's hardware read breakpoints on the arms' heat capacity (watch.c) */
static volatile LONG g_seated;   /* 1.9.5: the local player is in a Prism (whatever beam_damage_mode is): ADS is blocked */
enum { ADS_NONE, ADS_RIGHT = 2, ADS_MIDDLE, ADS_X1, ADS_X2 };
static int g_adsButton = ADS_MIDDLE;
static int g_adsFix = 1;   /* 1.9.12: 1 only; 2 (no own record) and 4 (the LAS-99's shared one) did not help */   /* ads_fix (1.9.8): bits of NotHandheld's changes to the Quasar arm */   /* block_ads: the mouse button swallowed while in the Prism */
static int g_hudTrace;   /* hud_trace = 1: hook and log the HUD's drawing (0.13-0.14's search for the Exosuit's bar numbers) */
int PrismHudTraceWanted(void) { return g_hudTrace; }   /* the beam's battery: seconds of beam (the Patriot minigun's 1350 / 20 a second) */

static void LoadSettings(const HfApi* hf, HfMod* mod)
{
    char folder[1024], lower[1024], path[1100];
    snprintf(folder, sizeof folder, "%s", hf->mod_folder(mod));
    for (char* q = folder; *q; q++) if (*q == '/') *q = '\\';
    snprintf(lower, sizeof lower, "%s", folder);
    for (char* q = lower; *q; q++) *q = (char)tolower((unsigned char)*q);
    char* at = strstr(lower, "\\mods\\");
    if (at) folder[at - lower + 5] = 0;
    else { char* slash = strrchr(folder, '\\'); if (slash) *slash = 0; }
    snprintf(path, sizeof path, "%s\\prism-exosuit.ini", folder);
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
            if (!strcmp(key, "left")) g_beam = !strncmp(val, "flame", 5) ? LEFT_FLAME : !strncmp(val, "cells", 5) ? LEFT_CELLS : LEFT_BEAM;
            else if (!strcmp(key, "right")) g_charge = strncmp(val, "charge", 6) == 0;
            else if (!strcmp(key, "beam_damage_mode")) g_liveDamage = strncmp(val, "hits", 4) != 0;
            else if (!strcmp(key, "beam_damage")) { int v = atoi(val); if (v > 0 && v <= 100000) g_beamStandard = v; }
            else if (!strcmp(key, "beam_durable_damage")) { int v = atoi(val); if (v >= 0 && v <= 100000) g_beamDurable = v; }
            else if (!strcmp(key, "beam_damage_scale")) { float v = (float)atof(val); if (v > 0.0f && v <= 20.0f) g_beamScale = v; }
            else if (!strcmp(key, "quasar_cooldown")) { float v = (float)atof(val); if (v >= 0.1f && v <= 60.0f) g_quasarCooldown = v; }
            else if (!strcmp(key, "quasar_shots")) { int v = atoi(val); if (v >= 0 && v <= 1000) g_quasarShots = (unsigned)v; }
            else if (!strcmp(key, "hud_watch")) g_hudWatch = atoi(val) == 1;
            else if (!strcmp(key, "hud_numbers")) g_hudNumbers = atoi(val) != 0;
            else if (!strcmp(key, "hud_icon")) {
                if (!strncmp(val, "prism", 5)) g_iconMode = 4;
                else if (!strncmp(val, "bolt", 4)) g_iconMode = 1;
                else if (!strncmp(val, "cycle", 5)) g_iconMode = 2;
                else if (!strncmp(val, "game", 4)) g_iconMode = 0;
                else { g_iconPick = strtoull(val, NULL, 16); g_iconMode = g_iconPick ? 3 : 0; }
            }
            else if (!strcmp(key, "ads_fix")) { int v = atoi(val); if (v >= 0 && v <= 7) g_adsFix = v; }
            else if (!strcmp(key, "block_ads")) g_adsButton = !strncmp(val, "none", 4) ? ADS_NONE : !strncmp(val, "right", 5) ? ADS_RIGHT
                : !strncmp(val, "x1", 2) ? ADS_X1 : !strncmp(val, "x2", 2) ? ADS_X2 : ADS_MIDDLE;
            else if (!strcmp(key, "hud_trace")) g_hudTrace = atoi(val) == 1;
            else if (!strcmp(key, "dump_code")) g_dumpCode = atoi(val) == 1;
            else if (!strcmp(key, "battery_seconds")) { float v = (float)atof(val); if (v >= 1.0f && v <= 3600.0f) g_batterySeconds = v; }
        }
        fclose(f);
    }
    hf->log(mod, "settings: beam damage %s (%d / %d durable while in the Prism; per-hit scale %.3f)", g_liveDamage ? "live" : "hits",
        g_beamStandard, g_beamDurable, g_beamScale);
    hf->log(mod, "settings: left = %s, right = %s, beam_damage_scale = %.3f, battery_seconds = %.1f, quasar_shots = %u (%s)",
        g_beam == LEFT_CELLS ? "cells" : g_beam == LEFT_BEAM ? "beam" : "flame",
        g_charge ? "charge" : "quasar", g_beamScale, g_batterySeconds, g_quasarShots, path);
}

/* ---- no ADS in the Prism (1.9.5, 1.9.6) ---------------------------------------------------------------------
 * Aiming down sights (first person, middle mouse by default) in the Prism moved the Quasar arm onto the Helldiver and
 * broke the suit (afterwards every ADS pulled the arm back to the Helldiver). HellForge has no input API.
 * 1.9.5 swallowed the button in a low-level mouse hook: that does not stop the game, which reads the mouse as raw
 * input. 1.9.6 hooks the game process's own reads instead (user32 GetRawInputData and GetRawInputBuffer, and
 * GetAsyncKeyState / GetKeyState for the button's key) and takes the ADS button out of what they return while the local
 * player is in a Prism. A press that started before getting in passes; a release is taken out only after its press
 * was, so the game never sees the button stuck down. block_ads in prism-exosuit.ini: middle (default), right, x1, x2
 * or none. Controllers are not covered. The first read through each path and the first swallowed press are logged. */
static volatile LONG g_adsSwallowed;
static HfMod* g_adsMod;
static volatile LONG g_adsSeen[6];   /* raw data, raw buffer, async key, key state, peek, get: first seen logged */

static void AdsFlags(USHORT* down, USHORT* up, int* vk)
{
    switch (g_adsButton) {
    case ADS_RIGHT: *down = RI_MOUSE_RIGHT_BUTTON_DOWN; *up = RI_MOUSE_RIGHT_BUTTON_UP; *vk = VK_RBUTTON; break;
    case ADS_X1: *down = RI_MOUSE_BUTTON_4_DOWN; *up = RI_MOUSE_BUTTON_4_UP; *vk = VK_XBUTTON1; break;
    case ADS_X2: *down = RI_MOUSE_BUTTON_5_DOWN; *up = RI_MOUSE_BUTTON_5_UP; *vk = VK_XBUTTON2; break;
    default: *down = RI_MOUSE_MIDDLE_BUTTON_DOWN; *up = RI_MOUSE_MIDDLE_BUTTON_UP; *vk = VK_MBUTTON; break;
    }
}

static void AdsSeen(int path, const char* what)
{
    if (g_adsMod && !InterlockedExchange(&g_adsSeen[path], 1)) HF_API(g_adsMod)->log(g_adsMod, "ads: the game reads input through %s", what);
}

static void AdsStrip(RAWINPUT* ri, const char* path)
{
    if (ri->header.dwType != RIM_TYPEMOUSE) return;
    USHORT down, up;
    int vk;
    AdsFlags(&down, &up, &vk);
    USHORT f = ri->data.mouse.usButtonFlags;
    if ((f & down) && g_seated) {
        f &= (USHORT)~down;
        if (!InterlockedExchange(&g_adsSwallowed, 1) && g_adsMod) HF_API(g_adsMod)->log(g_adsMod, "ads: a press taken out (%s)", path);
    }
    if ((f & up) && InterlockedExchange(&g_adsSwallowed, 0)) f &= (USHORT)~up;
    ri->data.mouse.usButtonFlags = f;
}

typedef UINT (WINAPI* RawDataFn)(HRAWINPUT, UINT, LPVOID, PUINT, UINT);
typedef UINT (WINAPI* RawBufferFn)(PRAWINPUT, PUINT, UINT);
typedef SHORT (WINAPI* KeyFn)(int);
static RawDataFn g_origRawData;
static RawBufferFn g_origRawBuffer;
static KeyFn g_origAsync, g_origKeyState;

static UINT WINAPI AdsRawData(HRAWINPUT h, UINT command, LPVOID data, PUINT size, UINT header)
{
    UINT r = g_origRawData(h, command, data, size, header);
    if (command == RID_INPUT && data && r != (UINT)-1 && r >= sizeof(RAWINPUTHEADER) + sizeof(RAWMOUSE)) {
        AdsSeen(0, "GetRawInputData");
        if (g_adsButton != ADS_NONE) AdsStrip((RAWINPUT*)data, "GetRawInputData");
    }
    return r;
}

static UINT WINAPI AdsRawBuffer(PRAWINPUT data, PUINT size, UINT header)
{
    UINT n = g_origRawBuffer(data, size, header);
    if (data && n != (UINT)-1 && n > 0) {
        AdsSeen(1, "GetRawInputBuffer");
        if (g_adsButton != ADS_NONE) {
            RAWINPUT* ri = data;
            for (UINT i = 0; i < n; i++) { AdsStrip(ri, "GetRawInputBuffer"); ri = (RAWINPUT*)(((ULONG_PTR)ri + ri->header.dwSize + 7) & ~(ULONG_PTR)7); }   /* NEXTRAWINPUTBLOCK */
        }
    }
    return n;
}

static SHORT AdsKey(KeyFn orig, int key, int path, const char* name)
{
    SHORT r = orig(key);
    USHORT down, up;
    int vk;
    AdsFlags(&down, &up, &vk);
    if (key == vk) {
        AdsSeen(path, name);
        if (g_adsButton != ADS_NONE && g_seated) return 0;
    }
    return r;
}
static SHORT WINAPI AdsAsync(int key) { return AdsKey(g_origAsync, key, 2, "GetAsyncKeyState"); }
static SHORT WINAPI AdsKeyState(int key) { return AdsKey(g_origKeyState, key, 3, "GetKeyState"); }

/* 1.9.12: the presses taken out of raw input still reached the game: it also takes mouse buttons from window messages
 * (WM_MBUTTONDOWN and the rest, which raw input sends alongside unless the game asks it not to). The message pumps
 * (PeekMessageW/A, GetMessageW/A) now turn the ADS button's messages into WM_NULL while in the Prism. */
typedef BOOL (WINAPI* PeekFn)(LPMSG, HWND, UINT, UINT, UINT);
typedef BOOL (WINAPI* GetFn)(LPMSG, HWND, UINT, UINT);
static PeekFn g_origPeekW, g_origPeekA;
static GetFn g_origGetW, g_origGetA;
static volatile LONG g_adsMsgSwallowed;

static void AdsMessage(MSG* m, const char* path)
{
    UINT down, up, dbl;
    switch (g_adsButton) {
    case ADS_RIGHT: down = WM_RBUTTONDOWN; up = WM_RBUTTONUP; dbl = WM_RBUTTONDBLCLK; break;
    case ADS_X1: case ADS_X2: down = WM_XBUTTONDOWN; up = WM_XBUTTONUP; dbl = WM_XBUTTONDBLCLK; break;
    default: down = WM_MBUTTONDOWN; up = WM_MBUTTONUP; dbl = WM_MBUTTONDBLCLK; break;
    }
    if (m->message != down && m->message != up && m->message != dbl) return;
    if (m->message != up && (g_adsButton == ADS_X1 || g_adsButton == ADS_X2) &&
        GET_XBUTTON_WPARAM(m->wParam) != (g_adsButton == ADS_X1 ? XBUTTON1 : XBUTTON2)) return;
    if (g_adsMod && !InterlockedExchange(&g_adsSeen[4 + (path[0] == 'G')], 1))
        HF_API(g_adsMod)->log(g_adsMod, "ads: the game gets the button as window messages too (%s)", path);
    if (m->message != up && g_seated) {
        if (!InterlockedExchange(&g_adsMsgSwallowed, 1) && g_adsMod) HF_API(g_adsMod)->log(g_adsMod, "ads: a press message taken out (%s)", path);
        m->message = WM_NULL;
    }
    else if (m->message == up && InterlockedExchange(&g_adsMsgSwallowed, 0)) m->message = WM_NULL;
}
static BOOL WINAPI AdsPeekW(LPMSG m, HWND w, UINT a, UINT b, UINT r) { BOOL ok = g_origPeekW(m, w, a, b, r); if (ok && m && g_adsButton != ADS_NONE) AdsMessage(m, "PeekMessage"); return ok; }
static BOOL WINAPI AdsPeekA(LPMSG m, HWND w, UINT a, UINT b, UINT r) { BOOL ok = g_origPeekA(m, w, a, b, r); if (ok && m && g_adsButton != ADS_NONE) AdsMessage(m, "PeekMessage"); return ok; }
static BOOL WINAPI AdsGetW(LPMSG m, HWND w, UINT a, UINT b) { BOOL ok = g_origGetW(m, w, a, b); if (ok > 0 && m && g_adsButton != ADS_NONE) AdsMessage(m, "GetMessage"); return ok; }
static BOOL WINAPI AdsGetA(LPMSG m, HWND w, UINT a, UINT b) { BOOL ok = g_origGetA(m, w, a, b); if (ok > 0 && m && g_adsButton != ADS_NONE) AdsMessage(m, "GetMessage"); return ok; }

static void StartAdsBlock(const HfApi* hf, HfMod* mod)
{
    static const char* names[] = {"none", "?", "right", "middle", "x1", "x2"};
    g_adsMod = mod;
    if (g_adsButton == ADS_NONE) { hf->log(mod, "ads: block_ads = none: ADS works in the Prism"); return; }
    HMODULE u = GetModuleHandleW(L"user32.dll");
    if (!u) u = LoadLibraryW(L"user32.dll");
    struct { const char* name; void* detour; void** orig; } f[] = {
        {"GetRawInputData", (void*)AdsRawData, (void**)&g_origRawData},
        {"GetRawInputBuffer", (void*)AdsRawBuffer, (void**)&g_origRawBuffer},
        {"GetAsyncKeyState", (void*)AdsAsync, (void**)&g_origAsync},
        {"GetKeyState", (void*)AdsKeyState, (void**)&g_origKeyState},
        {"PeekMessageW", (void*)AdsPeekW, (void**)&g_origPeekW},
        {"PeekMessageA", (void*)AdsPeekA, (void**)&g_origPeekA},
        {"GetMessageW", (void*)AdsGetW, (void**)&g_origGetW},
        {"GetMessageA", (void*)AdsGetA, (void**)&g_origGetA},
    };
    int hooked = 0;
    const int count = (int)(sizeof f / sizeof f[0]);
    for (int i = 0; i < count; i++) {
        FARPROC at = u ? GetProcAddress(u, f[i].name) : NULL;
        if (!at) { hf->log(mod, "ads: %s not found", f[i].name); continue; }
        if (hf->hook(mod, (uintptr_t)at, f[i].detour, f[i].orig)) { hf->log(mod, "ads: hooking %s failed: %s", f[i].name, hf->last_log(mod)); *f[i].orig = NULL; continue; }
        hooked++;
    }
    hf->log(mod, "ads: block_ads = %s: that mouse button does nothing while in the Prism (%d of %d input reads hooked)", names[g_adsButton], hooked, count);
}

/* ---- the walker ------------------------------------------------------------------------------------------------ */
static HfMountDef walkerMounts[3]; /* filled from the settings before registering */
static const HfEntityDef walker = {
    .size = sizeof(HfEntityDef),
    .name = NAME "walker",
    /* 1.8.15: the EXO-45 Patriot's body (free content: a copy of the Lumberer, a warbond's, was in a player's loadout only
     * when they owned it). The arm models are built on the Lumberer's arm joints, whose package is still held for them
     * (packages load for everyone); on the Patriot's shoulder they may sit off it, as on the Emancipator in 0.6.x. */
    .base = HF_ENTITY_EXO45_PATRIOT_EXOSUIT,
    .mount = walkerMounts,
    .own_all = 1,
    .designation = "EXO-51P",
    .title = "Prism",
    .description = kDescription,
};

static HfRef g_walker, g_laser, g_quasar;
static uint32_t g_stratagem;

/* ---- after the entity data loads ---------------------------------------------------------------------------------- */
static void HoldEntityPackage(HfMod* mod, const char* what, HfRef entity, uint64_t expected)
{
    const HfApi* hf = HF_API(mod);
    const HfLoadoutPackage* lp = hf_record(mod, entity, HfLoadoutPackage);
    uint64_t package = lp ? lp->package : 0;
    if (expected && package != expected) HoldPackage(expected);
    if (package) HoldPackage(package);
    hf->log(mod, "%s: package %016llx held", what, (unsigned long long)(package ? package : expected));
}

/* ---- the model points (nodes) the real weapons look for ---------------------------------------------------------
 * Found from 0.9.1's record dump (thin name hashes, compared with the Lumberer arms and the Automaton laser turret):
 *   WeaponData +0xCC     the muzzle node: LAS-98 / LAS-99 "attach_muzzle", the Lumberer arms and the turret "muzzle"
 *   BeamWeapon +0x4C     where the beam starts: LAS-98 "boss" (the handheld gun's root), the laser turret "muzzle"
 *   WeaponHeat +0x1F4    the heat effects' node: LAS-98 "boss", LAS-99 "muzzle"
 *   WeaponData +0x1D4..  the scope attachment (two ids and the "attach_optic" node): the arms have none
 * The custom arm models have no "attach_optic", and their "boss" is the arm's root at the shoulder joint, so the beam
 * started inside the mech. Each is set to "muzzle" (the bone at the barrel mouth) only over the value expected. */
#define NODE_MUZZLE 0x2c8ece2bu          /* "muzzle" */
#define NODE_ATTACH_MUZZLE 0x57520abfu   /* "attach_muzzle" */
#define NODE_BOSS 0x9b115563u            /* "boss" */

static void SetNode(HfMod* mod, const char* what, HfRef entity, const char* component, uint32_t size, uint32_t off,
    uint32_t expect, uint32_t value)
{
    const HfApi* hf = HF_API(mod);
    uint8_t* r = hf->record(mod, entity, component, 25480438u, size);
    if (!r) { hf->log(mod, "ERROR: node: %s has no %s of its own", what, component); return; }
    uint32_t v; memcpy(&v, r + off, 4);
    if (v == value) { hf->log(mod, "node: %s %s +0x%X already %08x", what, component, off, value); return; }
    if (v != expect) { hf->log(mod, "ERROR: node: %s %s +0x%X reads %08x, expected %08x: left alone", what, component, off, v, expect); return; }
    memcpy(r + off, &value, 4);
    hf->log(mod, "node: %s %s +0x%X %08x -> %08x", what, component, off, v, value);
}

static void DropScope(HfMod* mod, const char* what, HfRef entity)
{
    const HfApi* hf = HF_API(mod);
    uint8_t* r = hf->record(mod, entity, "WeaponDataComponentData", 25480438u, 1232);
    if (!r) return;
    uint32_t node; memcpy(&node, r + 0x1DC, 4);
    if (node != 0x4d25685au) { hf->log(mod, "node: %s scope block reads %08x at +0x1DC, left alone", what, node); return; }
    memset(r + 0x1D4, 0, 0x1F0 - 0x1D4);
    hf->log(mod, "node: %s scope attachment removed (WeaponData +0x1D4..+0x1EF)", what);
}

/* 1.9.8: ADS in the Prism handed the Quasar arm (a LAS-99 copy) to the Helldiver even with the button blocked (1.9.6)
 * and the scope block gone (DropScope). 1.9.7 compared five handheld weapons with all eight exosuit arms over every
 * component: besides that scope block, only these split them, so they come off the arm's own records (ads_fix in
 * prism-exosuit.ini, bits: 1 Unit +0x84, the handhelds' 0x0246 where every arm has 0; 2 the LoadoutEntry record, which
 * only handhelds have, all 32 bytes cleared). Default 3, both. */
static void NotHandheld(HfMod* mod, const char* what, HfRef entity)
{
    const HfApi* hf = HF_API(mod);
    if (g_adsFix & 1) {
        uint8_t* u = hf->record(mod, entity, "UnitComponentData", 25480438u, 136);
        if (!u) hf->log(mod, "ads fix: %s has no Unit record of its own", what);
        else { uint32_t was; memcpy(&was, u + 0x84, 4); memset(u + 0x84, 0, 4); hf->log(mod, "ads fix: %s Unit +0x84 %08x -> 0 (as the exosuit arms)", what, was); }
    }
    if (g_adsFix & 2) {
        uint8_t* l = hf->record(mod, entity, "LoadoutEntryComponentData", 25480438u, 32);
        if (!l && (g_adsFix & 4)) {
            /* 1.9.11 test (ads_fix 4): HellForge gives the arm no LoadoutEntry of its own, so this clears the record it
             * shares: the LAS-99's own. The handheld Quasar Cannon may misbehave in this session. */
            uint32_t st = 0;
            uintptr_t shared = hf->component_record("LoadoutEntryComponentData", entity, &st);
            uint32_t w[8] = {0}, zero[8] = {0};
            if (shared && st == 32 && hf->read(shared, w, 32) == 0 && hf->write(shared, zero, 32) == 0)
                hf->log(mod, "ads fix: TEST: the LoadoutEntry %s shares with the LAS-99 cleared (was %08x %08x %08x %08x %08x %08x %08x %08x)",
                    what, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7]);
            else hf->log(mod, "ads fix: TEST: the shared LoadoutEntry could not be cleared (record %p, stride %u)", (void*)shared, st);
        }
        else if (!l) hf->log(mod, "ads fix: %s has no LoadoutEntry record of its own", what);
        else {
            uint32_t w[8]; memcpy(w, l, 32);
            memset(l, 0, 32);
            hf->log(mod, "ads fix: %s LoadoutEntry cleared (was %08x %08x %08x %08x %08x %08x %08x %08x; the exosuit arms have none)", what,
                w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7]);
        }
    }
}

static void PointAtMuzzle(HfMod* mod)
{
    if (g_beam == LEFT_CELLS) {
        /* the LAS-98's beam (type, effects, sounds, node) over the Meltagun's: +0x00..+0x63; fire mode, rate and pulse stay */
        const HfApi* hf = HF_API(mod);
        uint32_t stride = 0;
        uintptr_t las = hf->component_record("BeamWeaponComponentData", HF_ENTITY_LAS98_LASER_CANNON, &stride);
        uint8_t* own = hf->record(mod, g_laser, "BeamWeaponComponentData", 25480438u, 120);
        if (las && stride == 120 && own) {
            uint32_t was; memcpy(&was, own, 4);
            memcpy(own, (const void*)las, 0x64);
            hf->log(mod, "laser arm: the LAS-98's beam on the Meltagun's magazine (beam type %u -> %u)", was, *(const uint32_t*)own);
        }
        else hf->log(mod, "ERROR: laser arm: the LAS-98's beam record could not be copied (%s)", own ? "LAS-98's unreadable" : "no own record");
    }
    if (g_beam == LEFT_BEAM || g_beam == LEFT_CELLS) OwnBeamSet(HF_API(mod), mod, "laser arm", g_laser, g_ownBeam);   /* 1.12.0 */
    /* The left arm model's barrel-mouth bone is "attach_muzzle" too since 0.12.0 (the handheld guns' name; the Meltagun's
     * charge effects look for it): the beam starts there instead of at "boss" (the arm's root, at the shoulder). */
    if (g_beam) {
        SetNode(mod, "laser arm", g_laser, "WeaponDataComponentData", 1232, 0xCC, NODE_ATTACH_MUZZLE, NODE_ATTACH_MUZZLE);
        SetNode(mod, "laser arm", g_laser, "BeamWeaponComponentData", 120, 0x4C, NODE_BOSS, NODE_ATTACH_MUZZLE);
        if (g_beam == LEFT_BEAM) SetNode(mod, "laser arm", g_laser, "WeaponHeatComponentData", 592, 0x1F4, NODE_BOSS, NODE_ATTACH_MUZZLE);
        DropScope(mod, "laser arm", g_laser);
    } else {
        SetNode(mod, "laser arm", g_laser, "WeaponDataComponentData", 1232, 0xCC, NODE_MUZZLE, NODE_ATTACH_MUZZLE);
        SetNode(mod, "laser arm", g_laser, "WeaponDataComponentData", 1232, 0x12C, NODE_MUZZLE, NODE_ATTACH_MUZZLE);
    }
    /* The right arm model's barrel-mouth bone is named "attach_muzzle" since 0.9.3 (renamed in the unit from the cannon
     * arm's "muzzle"), the name the handheld LAS-99's model uses: its charge-up effect looks for it (at "muzzle" it
     * played at the arm's root, the shoulder). So the LAS-99 keeps its own muzzle node, and what fired from "muzzle"
     * fires from "attach_muzzle". */
    if (g_charge) {
        SetNode(mod, "quasar arm", g_quasar, "ProjectileWeaponComponentData", 616, 0x21C, NODE_MUZZLE, NODE_ATTACH_MUZZLE);
        SetNode(mod, "quasar arm", g_quasar, "WeaponHeatComponentData", 592, 0x1F4, NODE_MUZZLE, NODE_ATTACH_MUZZLE);
        SetNode(mod, "quasar arm", g_quasar, "WeaponDataComponentData", 1232, 0xCC, NODE_ATTACH_MUZZLE, NODE_ATTACH_MUZZLE);
        DropScope(mod, "quasar arm", g_quasar);
        NotHandheld(mod, "quasar arm", g_quasar);
    } else {
        SetNode(mod, "quasar arm", g_quasar, "ProjectileWeaponComponentData", 616, 0x21C, NODE_MUZZLE, NODE_ATTACH_MUZZLE);
        SetNode(mod, "quasar arm", g_quasar, "WeaponDataComponentData", 1232, 0xCC, NODE_MUZZLE, NODE_ATTACH_MUZZLE);
        SetNode(mod, "quasar arm", g_quasar, "WeaponDataComponentData", 1232, 0x12C, NODE_MUZZLE, NODE_ATTACH_MUZZLE);
    }
}

static void HudNumbersInit(HfMod* mod);
static volatile uint32_t g_laserEntity, g_quasarEntity;
static void QuasarCooling(HfMod* mod, int on);
static unsigned g_quasarFired;
/* 1.8.6: the power mode (Universal Mod Menu "Prism: power", beelzebubs-strat-pack.ini prism_mode): 0 battery (the laser
 * cannon's heat bar is a battery that never recharges, the Quasar has quasar_shots), 1 heatsink (no limit on either: the
 * laser cannon has the LAS-98's own heat and cooling, the Quasar is not counted). */
static int g_heatsink;
static int QuasarCounted(void);

/* ---- 1.8.6: battery or heatsink ------------------------------------------------------------------------------------
 * Both are the arms' own records (records of their own: nothing vanilla changes), written at start-up and again when the
 * menu row changes; the game copies them into the next Prism called in.
 *   battery   the laser arm: the heat drains 100 / battery_seconds a second while the beam is on and never cools (a full
 *             bar is an empty battery), the heat warnings past the battery (no alarm); the Quasar: quasar_shots, then it
 *             stays overheated (Stat, QuasarCooling).
 *   heatsink  the laser arm: the LAS-98's own heat per second and per shot, cooling, overheat lock and release, and
 *             warnings (read from the vanilla LAS-98's record); the Quasar: no count (it keeps quasar_cooldown). The arms
 *             cannot change heatsinks (the walker does not pass the reload on), so when the LAS-98 would need a new one to
 *             recover from an overheat (no cooling while overheated), the arm cools at its normal rate instead. */
static struct {
    int have;
    float per_shot, per_second, cool, cool_overheated, release, warn[2];
    uint8_t lock, prevent;
    uint32_t starting, spare, from_supply;
} g_las98;
/* 1.8.6b: the LAS-99's own overheat (it overheats on every shot and cools back by itself, no heatsink change) */
static struct { int have; uint8_t lock, prevent; float release; uint32_t starting, spare, from_supply; } g_las99;

#define HEATSINKS 2           /* (1.8.6e) heatsink mode: the fitted one and one spare */
#define HEATSINK_SWAP 2.5f    /* seconds from the overheat to the fresh heatsink (a reload's time) */
static void ApplyMode(HfMod* mod, const char* why)
{
    const HfApi* hf = HF_API(mod);
    g_heatsink = g_flak.prism_mode == 1;
    if (g_beam == LEFT_BEAM) {
        uint8_t* raw = hf->record(mod, g_laser, "WeaponHeatComponentData", 25480438u, 592);
        HfWeaponHeat* h = (HfWeaponHeat*)raw;
        if (!g_las98.have) {
            uint32_t stride = 0;
            const uint8_t* v = (const uint8_t*)hf->component_record("WeaponHeatComponentData", HF_ENTITY_LAS98_LASER_CANNON, &stride);
            if (v && stride == 592) {
                const HfWeaponHeat* vh = (const HfWeaponHeat*)v;
                g_las98.per_shot = vh->heat_per_shot; g_las98.per_second = vh->heat_per_second;
                g_las98.cool = vh->cool_per_second; g_las98.cool_overheated = vh->cool_per_second_overheated;
                g_las98.release = vh->overheat_release_threshold; g_las98.lock = vh->overheat_lock;
                g_las98.prevent = vh->prevent_overheat_cooling;
                g_las98.starting = vh->starting; g_las98.spare = vh->spare; g_las98.from_supply = vh->from_supply;
                memcpy(g_las98.warn, v + 0x68, 8);
                g_las98.have = 1;
                hf->log(mod, "prism power: the LAS-98's heat: %.2f/s, %.2f a shot of %.0f, cools %.2f/s (%.2f overheated, %s), "
                    "lock %u, release at %.1f, warnings at %.0f and %.0f", vh->heat_per_second, vh->heat_per_shot, vh->capacity,
                    vh->cool_per_second, vh->cool_per_second_overheated, vh->prevent_overheat_cooling ? "prevented" : "allowed",
                    vh->overheat_lock, vh->overheat_release_threshold, g_las98.warn[0], g_las98.warn[1]);
            }
            else hf->log(mod, "ERROR: prism power: the LAS-98's heat record is unreadable: heatsink mode keeps the battery's heat");
        }
        if (!g_las99.have) {
            uint32_t stride = 0;
            const HfWeaponHeat* qh = (const HfWeaponHeat*)hf->component_record("WeaponHeatComponentData", HF_ENTITY_LAS99_QUASAR_CANNON, &stride);
            if (qh && stride == 592) {
                g_las99.lock = qh->overheat_lock; g_las99.prevent = qh->prevent_overheat_cooling;
                g_las99.release = qh->overheat_release_threshold;
                g_las99.starting = qh->starting; g_las99.spare = qh->spare; g_las99.from_supply = qh->from_supply;
                g_las99.have = 1;
                hf->log(mod, "prism power: the LAS-99's overheat: lock %u, cooling while overheated %s (%.2f/s), release at %.1f, "
                    "heatsinks %u + %u spare (%u from supply)", qh->overheat_lock, qh->prevent_overheat_cooling ? "prevented" : "allowed",
                    qh->cool_per_second_overheated, qh->overheat_release_threshold, qh->starting, qh->spare, qh->from_supply);
            }
        }
        if (!h) hf->log(mod, "ERROR: prism power: the laser arm has no heat record of its own");
        else if (g_heatsink && g_las98.have) {
            h->heat_per_shot = g_las98.per_shot;
            h->heat_per_second = g_las98.per_second;
            h->cool_per_second = g_las98.cool;
            /* 1.8.6b: an overheat as the LAS-99's (1.8.6 kept the LAS-98's lock, and an overheated arm asked for a new
             * heatsink it cannot get: "out of ammo"): at full heat the beam stops, the arm cools at twice its normal rate
             * (10 s from full with the LAS-98's 5 a second) and fires again from the release level. No heatsinks. */
            /* 1.8.6e: the LAS-98's own overheat, all of it (lock, no cooling while overheated, release at 0), as the battery's
             * empty is: that stops the beam at full heat (1.8.6b-d let it cool while overheated, and the beam never stopped);
             * HeatTick then fits a fresh heatsink, as the LAS-98's reload would */
            h->overheat_lock = g_las98.lock;
            h->prevent_overheat_cooling = g_las98.prevent;
            h->overheat_release_threshold = g_las98.release;
            h->cool_per_second_overheated = g_las98.cool_overheated;
            h->starting = g_las99.have ? g_las99.starting : 0;
            h->spare = g_las99.have ? g_las99.spare : 0;
            h->from_supply = g_las99.have ? g_las99.from_supply : 0;
            memcpy(raw + 0x68, g_las98.warn, 8);
            hf->log(mod, "prism power: heatsink (%s): the laser cannon heats %.2f/s and cools %.2f/s; an overheat locks %u (cooling %s), "
                "release at %.1f, and the mod fits a fresh heatsink %.1f s later (%d a Prism); the Quasar has no shot limit", why,
                h->heat_per_second, h->cool_per_second, h->overheat_lock, h->prevent_overheat_cooling ? "stopped" : "allowed",
                h->overheat_release_threshold, HEATSINK_SWAP, HEATSINKS);
        } else {
            h->heat_per_shot = 0.0f;
            h->heat_per_second = 100.0f / g_batterySeconds;
            h->cool_per_second = 0.0f;
            h->cool_per_second_overheated = 0.0f;
            h->starting = 0; h->spare = 0; h->from_supply = 0;   /* no heatsinks (laserNativeSet's) */
            if (g_las98.have) {
                h->overheat_lock = g_las98.lock;
                h->overheat_release_threshold = g_las98.release;
                h->prevent_overheat_cooling = g_las98.prevent;
            }
            const float off[2] = {1.0e6f, 1.0e6f};   /* the warnings past the battery: no alarm */
            memcpy(raw + 0x68, off, 8);
            hf->log(mod, "prism power: battery (%s): %.1f s of beam (drains %.3f/s of %.0f, no recharge); the Quasar has %u shots",
                why, g_batterySeconds, h->heat_per_second, h->capacity, g_quasarShots);
        }
    }
    else hf->log(mod, "prism power: %s (%s): the laser arm is not the LAS-98 (left = %s): only the Quasar changes",
        g_heatsink ? "heatsink" : "battery", why, g_beam == LEFT_CELLS ? "cells" : "flame");
    if (g_charge) {
        if (g_heatsink) QuasarCooling(mod, 1);   /* (an empty Quasar left overheated by the count cools again) */
        else if (g_quasarShots && g_quasarFired >= g_quasarShots) QuasarCooling(mod, 0);
    } else {
        HfProjectileWeapon* qp = hf_record(mod, g_quasar, HfProjectileWeapon);
        if (qp) qp->infinite_ammo = g_heatsink ? 1 : 0;
    }
}

/* ---- 1.8.6e: heatsink mode's heatsinks ------------------------------------------------------------------------
 * The LAS-98's overheat waits for a heatsink change (a reload), which an exosuit cannot do: the walker does not pass the
 * reload to its arms (1.8.6, 1.8.6b: "out of ammo"), and a cap at 99 (1.8.6c) never stopped the beam. So the game's own
 * overheat is let happen (the beam stops at full heat) and this mod changes the heatsink by itself: HEATSINK_SWAP seconds
 * after an overheat the arm's heat goes to 0 and the overheat is cleared, as a fresh heatsink would. Each Prism has
 * HEATSINKS (the one fitted and one spare): after the spare is used, an overheat is final (out of heatsinks) until a new
 * Prism. The live heat is where the game's rounds question reads it (game.dll 0x742900: at +0x7429C4 the heat table, an
 * entity hash at +0x28..+0x38, its per-weapon state at +0x58, 12 bytes each: the heat a float at +4, the overheated
 * flag a byte at +8, as game.dll 0x765294 tests it), checked byte for byte before use. */
#define RVA_HEAT_TABLE_LOAD 0x7429C4u
static uintptr_t g_heatTableSlot;   /* the address of the game's pointer to its heat table, or 0 */
static int g_spares = HEATSINKS - 1, g_overheated, g_ventLogged;
static float g_swapIn;
static uint32_t g_sinkEntity;       /* the laser arm the spares are counted for */

static void HeatInit(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    size_t size = 0;
    uintptr_t base = hf->module_base("game.dll", &size);
    if (!base || !hf->code_matches(base + RVA_HEAT_TABLE_LOAD, "4C 8B 15 7D 43 BE 02 8B CE 45 8B 42 30")
        || !hf->code_matches(base + 0x742A13u, "49 8B 42 58 48 8D 14 49 F3 0F 10 44 90 04")
        || !hf->code_matches(base + 0x765285u, "F3 0F 10 4C 8A 04 0F 2F 8D AC 00 00 00 77 10 38 44 8A 08")) {
        hf->log(mod, "prism power: the heat state (game.dll+%X) is not as expected: heatsink mode cannot vent the laser arm", RVA_HEAT_TABLE_LOAD);
        return;
    }
    int32_t disp; memcpy(&disp, (const void*)(base + RVA_HEAT_TABLE_LOAD + 3), 4);
    g_heatTableSlot = base + RVA_HEAT_TABLE_LOAD + 7 + (intptr_t)disp;
    hf->log(mod, "prism power: heat table pointer at game.dll+%llX (heatsink mode: %d heatsinks a Prism, changed %.1f s after an overheat)",
        (unsigned long long)(g_heatTableSlot - base), HEATSINKS, HEATSINK_SWAP);
}

static uint8_t* g_heatTable;   /* (the last lookup's table and index, for HeatsinkReset) */
static uint32_t g_heatIndex;
static uint8_t* HeatState(uint32_t entity)
{
    if (!g_heatTableSlot || !entity) return NULL;
    uint8_t* t = *(uint8_t* const*)g_heatTableSlot;
    if (!t) return NULL;
    uint32_t cap = *(const uint32_t*)(t + 0x30), empty = *(const uint32_t*)(t + 0x34), mul = *(const uint32_t*)(t + 0x38);
    const uint32_t* keys = *(const uint32_t* const*)(t + 0x28);
    uint8_t* entries = *(uint8_t* const*)(t + 0x58);
    if (!cap || (cap & (cap - 1)) || cap > (1u << 22) || !keys || !entries) return NULL;
    uint32_t mask = cap - 1, start = mul * entity;
    for (uint32_t i = 0; i < cap; i++) {
        uint32_t slot = (start + i) & mask, key = keys[slot * 2];
        if (key == empty) return NULL;
        if (key == entity) {
            uint32_t idx = keys[slot * 2 + 1];
            if (idx == 0xFFFFFFFFu) return NULL;
            g_heatTable = t, g_heatIndex = idx;
            return entries + (size_t)idx * 12;
        }
    }
    return NULL;
}

/* 1.8.8: the weapon's state flags (game.dll 0x7777A0 asks them before letting a heat weapon fire: 1 without 2, 8 without
 * 0x10, 0x20 without 0x40, or 4 holds it), a table at game.dll+0x3326A70 (from +0x7777A6): an entity hash at +0x20..+0x30,
 * the flags a u32 each at +0x50. 1.8.7's fresh heatsink left the arm held: the hold is cleared here too. */
static uint32_t* StateFlags(HfMod* mod, uint32_t entity)
{
    static uintptr_t slot;
    static int checked;
    if (!checked) {
        const HfApi* hf = HF_API(mod);
        size_t size = 0;
        uintptr_t base = hf->module_base("game.dll", &size);
        checked = base && hf->code_matches(base + 0x7777A6u, "48 8B 1D C3 F2 BA 02")
            && hf->code_matches(base + 0x777714u, "44 8B 51 28 45 33 C9 8B 59 30 0F AF DA")
            && hf->code_matches(base + 0x777786u, "8B C8 49 8B 43 50 44 85 34 88") ? 1 : -1;
        if (checked > 0) slot = base + 0x7777A6u + 7 + 0x2BAF2C3u;
        else hf->log(mod, "prism power: the weapon state flags (game.dll+7777A6) are not as expected: not cleared");
    }
    if (checked < 0 || !entity) return NULL;
    const uint8_t* t = *(const uint8_t* const*)slot;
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

/* 1.8.6f: a fresh heatsink as the game fits one (game.dll 0x762430, checked at its +0x89): the weapon's 72-byte heat
 * record at +0x50 back to its start (the overheat with it: 1.8.6e's heat and +8 flag alone left the arm locked), its
 * flag at +0x48 cleared when the weapon has one, and the heat 0. Only the sound the game plays then is not played. */
static int g_resetChecked;
static void HeatsinkReset(HfMod* mod, uint8_t* st)
{
    const HfApi* hf = HF_API(mod);
    if (!g_resetChecked) {
        size_t size = 0;
        uintptr_t base = hf->module_base("game.dll", &size);
        g_resetChecked = base && hf->code_matches(base + 0x7624B9u,
            "48 8B 7E 50 48 8B CD 44 8B F0 4B 8D 1C F6 E8 ?? ?? ?? ?? 48 C7 04 DF 00 00 80 3F 44 88 64 DF 11 44 89 64 DF 08 4C 89 64 DF 2C 48 8B 46 40 4A 8B 0C F0 F6 41 14 01")
            ? 1 : -1;
        if (g_resetChecked < 0) hf->log(mod, "prism power: the game's heatsink change (game.dll+7624B9) is not as expected: only the heat is reset");
    }
    float zero = 0.0f;
    memcpy(st + 4, &zero, 4);
    st[8] = 0;
    if (g_resetChecked < 0 || !g_heatTable) return;
    uint8_t* recs = *(uint8_t* const*)(g_heatTable + 0x50);
    uint8_t* const* settings = *(uint8_t* const* const*)(g_heatTable + 0x40);
    uint8_t* flags = *(uint8_t* const*)(g_heatTable + 0x48);
    if (!recs) return;
    uint8_t* r = recs + (size_t)g_heatIndex * 72;
    uint64_t one = 0x3F800000ull, z = 0;
    memcpy(r + 0x00, &one, 8);
    r[0x11] = 0;
    memset(r + 0x08, 0, 4);
    memcpy(r + 0x2C, &z, 8);
    memcpy(r + 0x14, &z, 8); memcpy(r + 0x1C, &z, 8); memcpy(r + 0x24, &z, 8);
    const float big = 3.40282347e38f;
    for (int k = 0; k < 4; k++) memcpy(r + 0x38 + 4 * k, &big, 4);
    if (settings && flags && settings[g_heatIndex] && (settings[g_heatIndex][0x14] & 1)) flags[g_heatIndex] = 0;
    uint32_t* sf = StateFlags(mod, g_laserEntity);
    if (sf) {
        uint32_t was = *sf, now = was;
        if (now & 1 && !(now & 2)) now &= ~1u;
        if (now & 8 && !(now & 0x10)) now &= ~8u;
        if (now & 0x20 && !(now & 0x40)) now &= ~0x20u;
        now &= ~4u;
        *sf = now;
    }
}

/* 1.8.11: spare heatsinks left for the HUD, as the game shows a heat weapon's (1 / 1, then 0 / 1); a new Prism has one */
static int HeatsinksLeft(void)
{
    if (!g_laserEntity || g_sinkEntity != g_laserEntity) return HEATSINKS - 1;
    return g_spares;
}

static void HeatTick(HfMod* mod, float dt, void* user)
{
    (void)user;
    if (!g_heatsink || g_beam != LEFT_BEAM || !g_laserEntity) { g_overheated = 0; return; }
    if (g_sinkEntity != g_laserEntity) { g_sinkEntity = g_laserEntity; g_spares = HEATSINKS - 1; g_overheated = 0; }   /* a new Prism */
    uint8_t* st = HeatState(g_laserEntity);
    if (!st) return;
    float heat; memcpy(&heat, st + 4, 4);
    uint8_t over = st[8];

    if (!(heat >= 0.0f && heat < 1000.0f)) return;
    if (dt <= 0.0f || dt > 0.5f) dt = 1.0f / 60.0f;
    const HfApi* hf = HF_API(mod);
    if (!g_overheated) {
        if (!over && heat < 99.9f) return;
        g_overheated = 1;
        g_swapIn = HEATSINK_SWAP;
        if (g_ventLogged < 24) { g_ventLogged++; hf->log(mod, "prism power: the laser arm overheated: %s",
            g_spares > 0 ? "changing to the spare heatsink" : "no spare heatsink left, the arm is spent"); }
    }
    if (g_spares <= 0) return;                 /* out of heatsinks: it stays overheated until a new Prism */
    if ((g_swapIn -= dt) > 0.0f) return;
    g_spares--;
    HeatsinkReset(mod, st);
    g_overheated = 0;
    if (g_ventLogged < 24) { g_ventLogged++; hf->log(mod, "prism power: fresh heatsink fitted (%d spare left)", g_spares); }
}

void PrismModeChanged(HfMod* mod)
{
    if (!g_walker) return;
    g_sinkEntity = 0;   /* (the heatsinks are counted afresh) */
    ApplyMode(mod, "Universal Mod Menu: the next Prism called in");
}   /* our arms (spawn events): the HUD numbers' hooks change only theirs */

void PrismReady(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    HeatInit(mod);
    if (g_hudNumbers) HudNumbersInit(mod);
    HoldEntityPackage(mod, "LAS-98", HF_ENTITY_LAS98_LASER_CANNON, PACKAGE_LASER_CANNON); /* the laser parts' materials */
    HoldEntityPackage(mod, "lumberer", HF_ENTITY_EXO51_LUMBERER_EXOSUIT, 0);  /* the left arm: housing, joints' animations, flames */
    HoldEntityPackage(mod, "LAS-99", HF_ENTITY_LAS99_QUASAR_CANNON, 0);       /* the Quasar shot's (also loads_item) */

    const HfMount* m = hf_record(mod, g_walker, HfMount);
    if (m) {
        hf->log(mod, "walker mounts: slot 0 %016llx node %08x (laser arm), slot 1 %016llx node %08x (quasar arm)",
            (unsigned long long)m->slot0_entity, m->slot0_attach_node, (unsigned long long)m->slot1_entity, m->slot1_attach_node);
        if (m->slot0_entity != g_laser || m->slot1_entity != g_quasar) hf->log(mod, "ERROR: a mount slot does not carry what it should");
    }
    else hf->log(mod, "ERROR: the walker has no mount record of its own");

    uint64_t expected = hf->resource_hash(NAME "left_arm_unit");
    const HfUnit* u = hf_record(mod, g_laser, HfUnit);
    if (u) {
        uint64_t unit = *(const uint64_t*)u;
        hf->log(mod, "laser arm: unit %016llx (%s)", (unsigned long long)unit,
            unit == expected ? "the custom model" : "ERROR: not the custom model");
    }
    else hf->log(mod, "ERROR: the laser arm has no unit record of its own");

    uint64_t expectedRight = hf->resource_hash(NAME "right_arm_unit");
    const HfUnit* ru = hf_record(mod, g_quasar, HfUnit);
    if (ru) hf->log(mod, "quasar arm: unit %016llx (%s)", (unsigned long long)*(const uint64_t*)ru,
        *(const uint64_t*)ru == expectedRight ? "the custom model" : "ERROR: not the custom model");
    else hf->log(mod, "ERROR: the quasar arm has no unit record of its own");

    if (g_beam == LEFT_CELLS) HoldEntityPackage(mod, "Meltagun", HF_ENTITY_40K_MELTAGUN, 0); /* the cell arm's base */
    PointAtMuzzle(mod);
    if (g_beam == LEFT_CELLS) {
        const HfWeaponMagazine* lm = hf_record(mod, g_laser, HfWeaponMagazine);
        const HfBeamWeapon* lb = hf_record(mod, g_laser, HfBeamWeapon);
        if (lm && lb) hf->log(mod, "laser arm cells: %u rounds, no spares; beam mode %u at %d a minute, %.2f s pulses",
            lm->capacity, lb->fire_mode, lb->fire_rate, lb->pulse_seconds);
    }
    ApplyMode(mod, "start-up");
    const HfProjectileWeapon* pw = hf_record(mod, g_quasar, HfProjectileWeapon);
    const HfWeaponMagazine* mg = hf_record(mod, g_quasar, HfWeaponMagazine);
    if (pw) hf->log(mod, "quasar arm: projectile %u, %.0f RPM, fires from node %08x, magazine %u", pw->projectile, pw->fire_rate[1],
        pw->fire_node, mg ? mg->capacity : 0);
    else hf->log(mod, "ERROR: the quasar arm's weapon record is missing");
    const HfWeaponHeat* qh = hf_record(mod, g_quasar, HfWeaponHeat);
    if (qh) hf->log(mod, "quasar arm: wind-up %.2f at %.2f/s, heat/shot %.1f of %.1f, cooling %.1f/s", qh->firing_charge,
        qh->charge_gain_per_second, qh->heat_per_shot, qh->capacity, qh->cool_per_second);
}

/* Every beam arm in this machine's world: its entity and network ids (0.10.0's spawn events gave network 32767, "none
 * yet", so hits are matched by either). Each machine scales the damage it applies; every player runs the same mods. */
static uint32_t g_beamIds[32];
static unsigned g_beamIdCount, g_beamLogged, g_otherLogged, g_statLogged;
/* 0.12.0's log: the beam's hits come from its network id (599 there; its spawn event said 32767, none yet), as kind 2
 * hits, element 1 for the beam itself (~31 every 80 ms: 350 a second) and element 0 for the fire it sets. The mission
 * stats name the arm as the source of that damage a moment later, so the dealer of the last such hit is learnt then. */
static uint32_t g_lastBeamLikeDealer;
static unsigned long long g_lastBeamLikeTick;

static void Remember(uint32_t* list, unsigned* count, unsigned cap, uint32_t id)
{
    if (id == 0 || id == 0x7FFF || id == 0xFFFFFFFFu) return;
    for (unsigned i = 0; i < *count; i++) if (list[i] == id) return;
    if (*count < cap) list[(*count)++] = id;
    else { memmove(list, list + 1, (cap - 1) * sizeof *list); list[cap - 1] = id; }
}
static int Known(const uint32_t* list, unsigned count, uint32_t id)
{
    for (unsigned i = 0; i < count; i++) if (list[i] == id) return 1;
    return 0;
}

/* ---- the Quasar's shot limit -----------------------------------------------------------------------------------
 * The LAS-99 has no magazine (HellForge cannot add one), so the shots are counted (the local player's mission stats,
 * HF_ON_STAT, attributed to the arm) and after the last one the arm stops cooling: its 100 heat from that shot stays,
 * so it stays overheated (empty). A new Prism (our spawn) puts the cooling back. */
static float g_quasarCool = -1.0f, g_quasarCoolHot = -1.0f;

static void QuasarCooling(HfMod* mod, int on)
{
    HfWeaponHeat* h = hf_record(mod, g_quasar, HfWeaponHeat);
    if (!h) return;
    if (g_quasarCool < 0.0f) { g_quasarCool = h->cool_per_second; g_quasarCoolHot = h->cool_per_second_overheated; }
    h->cool_per_second = on ? g_quasarCool : 0.0f;
    h->cool_per_second_overheated = on ? g_quasarCoolHot : 0.0f;
}

static uint32_t g_prismParts[24];   /* every Prism walker and arm out (1.10.18: friendly fire on them is taken out) */
static unsigned g_prismPartCount;
static int PrismPart(uint32_t entity);
static void Spawned(HfMod* mod, const HfEventInfo* event, void* user)
{
    (void)user;
    const HfSpawnEvent* s = (const HfSpawnEvent*)event;
    const char* what = s->resource == g_walker ? "walker" : s->resource == g_laser ? "laser arm" : s->resource == g_quasar ? "quasar arm" : NULL;
    if (!what) return;
    if (s->entity && !PrismPart(s->entity)) {
        if (g_prismPartCount < sizeof g_prismParts / sizeof g_prismParts[0]) g_prismParts[g_prismPartCount++] = s->entity;
        else { memmove(g_prismParts, g_prismParts + 1, sizeof g_prismParts - sizeof g_prismParts[0]); g_prismParts[g_prismPartCount - 1] = s->entity; }
    }
    if (s->resource == g_laser) { Remember(g_beamIds, &g_beamIdCount, 32, s->entity); Remember(g_beamIds, &g_beamIdCount, 32, s->network); }
    if (s->authority && s->resource == g_laser) g_laserEntity = s->entity;
    if (s->authority && s->resource == g_quasar) g_quasarEntity = s->entity;
    if (s->resource == g_walker && s->authority) { g_prismOut = 1; g_walkerEntity = s->entity; }
    if (s->resource == g_quasar && s->authority && g_charge && g_quasarShots) {
        g_quasarFired = 0;
        QuasarCooling(mod, 1);
    }
    HF_API(mod)->log(mod, "spawned: %s (entity %u, network %u, %s)", what, s->entity, s->network, s->authority ? "ours" : "remote");
}

static void Stat(HfMod* mod, const HfEventInfo* event, void* user)
{
    (void)user;
    const HfStatEvent* e = (const HfStatEvent*)event;
    for (uint32_t i = 0; i < e->count && i < HF_STAT_SOURCES; i++) {
        const HfStatSource* src = &e->sources[i];
        static unsigned seen;
        if (seen < 30 && (e->stat == HF_STAT_SHOTS || e->stat == HF_STAT_DAMAGE)) {   /* which resource the mech's stats go to */
            seen++;
            HF_API(mod)->log(mod, "stat %s: +%d from %016llx", e->stat == HF_STAT_SHOTS ? "shots" : "damage", src->added,
                (unsigned long long)src->resource);
        }
        if (e->stat == HF_STAT_SHOTS && src->resource == g_quasar && QuasarCounted() && src->added > 0) {
            unsigned before = g_quasarFired;
            g_quasarFired += (unsigned)src->added;
            HF_API(mod)->log(mod, "quasar: shot %u of %u", g_quasarFired, g_quasarShots);
            if (before < g_quasarShots && g_quasarFired >= g_quasarShots) {
                QuasarCooling(mod, 0);
                HF_API(mod)->log(mod, "quasar: out of shots, it stays overheated");
            }
        }
        if (e->stat == HF_STAT_DAMAGE && src->resource == g_laser) {
            SetInPrism(mod, 1, "the beam arm dealt damage");
            unsigned long long now = GetTickCount64();
            if (g_lastBeamLikeDealer && now - g_lastBeamLikeTick < 400 && !Known(g_beamIds, g_beamIdCount, g_lastBeamLikeDealer)) {
                Remember(g_beamIds, &g_beamIdCount, 32, g_lastBeamLikeDealer);
                HF_API(mod)->log(mod, "beam: learnt the beam arm's dealer id %u (from the mission stats)", g_lastBeamLikeDealer);
            }
            if (g_statLogged < 10) { g_statLogged++; HF_API(mod)->log(mod, "stats: the beam arm dealt %d damage (after armour)", src->added); }
        }
    }
}

/* ---- in the Prism or not (beam_damage_mode = live) -------------------------------------------------------------
 * In: a Prism of ours is out and the local Helldiver holds nothing of its own (the weapon event's entity 0) or one of
 * the Prism's parts, or the beam arm deals damage. Out: the Helldiver holds anything else, the Prism is destroyed, the
 * player goes down, or the mission ends. Each change is a live edit of DamageInfo 507 (value NULL puts it back). */
static unsigned g_weaponLogged;

static void SetInPrism(HfMod* mod, int in, const char* why)
{
    if (InterlockedExchange(&g_seated, in) != in)
        HF_API(mod)->log(mod, "ads: %s (%s)", in ? "blocked while in the Prism" : "allowed again", why);
    if (!g_liveDamage || !g_beam || g_ownBeam || in == g_inPrism) return;
    const HfApi* hf = HF_API(mod);
    HfField standard = HF_FIELD(DamageInfo, standard_damage), durable = HF_FIELD(DamageInfo, durable_damage);
    int a, b;
    if (in) {
        HfValue vs = HF_I32(g_beamStandard), vd = HF_I32(g_beamDurable);
        a = hf->set_live(mod, DAMAGE_LAS98, &standard, &vs, HF_LIVE_SHARED);
        b = hf->set_live(mod, DAMAGE_LAS98, &durable, &vd, HF_LIVE_SHARED);
    } else {
        a = hf->set_live(mod, DAMAGE_LAS98, &standard, NULL, HF_LIVE_SHARED);
        b = hf->set_live(mod, DAMAGE_LAS98, &durable, NULL, HF_LIVE_SHARED);
    }
    g_inPrism = in;
    hf->log(mod, "beam damage: %s (%s): %s", in ? "in the Prism" : "out of the Prism", why,
        a && b ? (in ? "the laser cannon's damage is the minigun's" : "the laser cannon's damage is back") : hf->last_log(mod));
}

static void Weapon(HfMod* mod, const HfEventInfo* event, void* user)
{
    (void)user;
    const HfWeaponEvent* w = (const HfWeaponEvent*)event;
    if (g_weaponLogged < 40) {
        g_weaponLogged++;
        HF_API(mod)->log(mod, "held: entity %u (%016llx), selection %u, before %u (%016llx)", w->entity,
            (unsigned long long)w->resource, w->selection, w->previous, (unsigned long long)w->previous_resource);
    }
    if (!g_prismOut) return;
    int ours = w->resource == g_walker || w->resource == g_laser || w->resource == g_quasar;
    if (w->entity == 0 || ours) SetInPrism(mod, 1, "holds nothing of their own");
    else SetInPrism(mod, 0, "holds a weapon again");
}
static void Killed(HfMod* mod, const HfEventInfo* event, void* user)
{
    (void)user;
    const HfKillEvent* k = (const HfKillEvent*)event;
    if (g_walkerEntity && k->victim == g_walkerEntity) { g_prismOut = 0; g_walkerEntity = 0; SetInPrism(mod, 0, "the Prism was destroyed"); }
}
static void Down(HfMod* mod, const HfEventInfo* event, void* user)
{
    (void)user;
    const HfPlayerEvent* p = (const HfPlayerEvent*)event;
    if (p->local) SetInPrism(mod, 0, "the player went down");
}
static void MissionEnd(HfMod* mod, const HfEventInfo* event, void* user)
{
    (void)event; (void)user;
    g_prismOut = 0; g_walkerEntity = 0;
    g_prismPartCount = 0;
    g_laserEntity = 0; g_quasarEntity = 0;   /* 1.8.6c: the heat cap and HUD look for a new Prism's arms */
    SetInPrism(mod, 0, "the mission ended");
}

/* 1.10.18: a player's own fire on a Prism is taken out before the game applies it. A player's game crashed 130 ms after
 * a Cerberus laser's hit on a Prism walker (game.dll+0x922182, its health zone of a hit node: none, index -1), most
 * likely the custom arm models' nodes, which the walker's health zones do not name. Enemy damage still lands. */
static int g_friendlyLogged;
static int PrismPart(uint32_t entity)
{
    for (unsigned i = 0; i < g_prismPartCount; i++) if (g_prismParts[i] == entity) return 1;
    return 0;
}

/* The beam's hits, scaled to the minigun's damage a second. */
static void DamagePre(HfMod* mod, const HfEventInfo* event, void* user)
{
    (void)user;
    HfDamagePreEvent* e = (HfDamagePreEvent*)event;
    HfDamageEvent* d = &e->damage;
    if (!e->cancel && d->creditor != 0 && d->target && PrismPart(d->target)) {
        e->cancel = 1;
        if (g_friendlyLogged < 12) { g_friendlyLogged++; HF_API(mod)->log(mod, "friendly fire on a Prism taken out (kind %u, dealer %u, owner %u, target %u, %d)",
            d->kind, d->dealer, d->owner, d->target, d->amount); }
        return;
    }
    if (!g_beam || g_liveDamage || g_ownBeam || e->cancel || d->amount <= 0) return;
    if (d->kind == 2 && d->element == 1) { g_lastBeamLikeDealer = d->dealer; g_lastBeamLikeTick = GetTickCount64(); }
    if (Known(g_beamIds, g_beamIdCount, d->dealer) && d->kind == 2 && d->element == 1) {
        int32_t before = d->amount;
        double scaled = floor((double)before * g_beamScale + 0.5);
        d->amount = scaled > 2000000000.0 ? 2000000000 : (int32_t)scaled;
        if (g_beamLogged < 40) {
            g_beamLogged++;
            HF_API(mod)->log(mod, "beam hit: kind %u, element %u, dealer %u, owner %u, target %u, %d -> %d", d->kind, d->element,
                d->dealer, d->owner, d->target, before, d->amount);
        }
    }
    else if (g_otherLogged < 20) {   /* hits not matched (every kind): to find the beam's dealer */
        g_otherLogged++;
        HF_API(mod)->log(mod, "unmatched hit (left as it is): kind %u, element %u, dealer %u, owner %u, target %u, amount %d",
            d->kind, d->element, d->dealer, d->owner, d->target, d->amount);
    }
}

/* The own Quasar round's HUD ammunition icon: the bolt. */
static void Rows(HfMod* mod, HfEvent event, void* user)
{
    (void)event; (void)user;
    const HfApi* hf = HF_API(mod);
    if (!g_quasarRound) return;
    uint8_t* row = (uint8_t*)hf->projectile_row(g_quasarRound);
    if (!row || ((HfProjectileSettings*)row)->type != g_quasarRound) { hf->log(mod, "ERROR: the Quasar round's row is unreadable"); return; }
    uint64_t was; memcpy(&was, row + 0x10, 8);
    uint64_t icon = hf->resource_hash(ICON_BOLT);
    memcpy(row + 0x10, &icon, 8);
    hf->log(mod, "quasar round %u: HUD icon %016llx -> %016llx (the bolt)", g_quasarRound, (unsigned long long)was, (unsigned long long)icon);
    /* 0.17.3: the game's own ammunition icons, numbered for hud_icon = cycle */
    g_iconCount = 0;
    g_icons[g_iconCount++] = icon;
    for (uint32_t t = 1, misses = 0; t < 4000 && misses < 64 && g_iconCount < ICONS; t++) {
        uint8_t* r = (uint8_t*)hf->projectile_row(t);
        if (!r) { misses++; continue; }
        misses = 0;
        uint64_t h; memcpy(&h, r + 0x10, 8);
        if (!h || (h >> 47) == 0) continue;
        unsigned k = 0;
        while (k < g_iconCount && g_icons[k] != h) k++;
        if (k < g_iconCount) continue;
        g_icons[g_iconCount] = h;
        hf->log(mod, "hud icons: #%u is %016llx (first on projectile %u)", g_iconCount, (unsigned long long)h, t);
        g_iconCount++;
    }
    /* projectile_row reads only mods' own rows (0.17.3's list stayed at 1): add the vanilla icons this log has seen */
    static const uint64_t known[] = {0xE1B47BAA78517ACDull /* the Lumberer cannon's shell */, 0xA7522D189E489FFDull /* the flame */,
        0x6A6598587D4BC8F5ull /* the LAS-99's round */};
    for (unsigned i = 0; i < sizeof known / sizeof known[0] && g_iconCount < ICONS; i++) g_icons[g_iconCount++] = known[i];
    hf->log(mod, "hud icons: %u in the list (#0 the bolt, #1 shell, #2 flame, #3 the LAS-99 round)", g_iconCount);
}

int AddPrismExosuit(const HfApi* hf, HfMod* mod)
{
    LoadSettings(hf, mod);
    StartAdsBlock(hf, mod);
    laserNativeSet[1].value = (HfValue)HF_F32(100.0 / g_batterySeconds);
    quasarNativeSet[2].value = (HfValue)HF_F32(100.0f / g_quasarCooldown);
    quasarNativeSet[3].value = (HfValue)HF_F32(100.0f / g_quasarCooldown);
    hf->log(mod, "settings: quasar_cooldown = %.2f s (a shot every %.2f s with the 3.03 s charge: %.0f DPS)", g_quasarCooldown,
        g_quasarCooldown + 3.03f, 2000.0f / (g_quasarCooldown + 3.03f));
    /* (1.9.0) the shot's hit and, with the Explosives Library, its blast are rows of the pack's own (the LAS-99's values to
     * start), so they are editable and the LAS-99 never changes */
    static const PrDamageDef kQuasarDamage = {NAME "quasar_damage", QUASAR_DAMAGE, .donor_damage = QUASAR_DAMAGE};
    static const PrDamageDef kQuasarBlastDamage = {NAME "quasar_blast_damage", QUASAR_BLAST_DAMAGE, .donor_damage = QUASAR_BLAST_DAMAGE};
    HfProjectile round = {sizeof round};
    round.base = QUASAR_ROUND;
    round.name = NAME "quasar_round";
    round.damage = PrDamage(hf, mod, &kQuasarDamage);
    g_quasarRound = hf->add_projectile(mod, &round);
    if (g_quasarRound)
    {
        quasarNativeSet[1].value = (HfValue)HF_U32(g_quasarRound);
        PrLinkProjectile(PrBlast(NAME "quasar_blast", QUASAR_BLAST, PrDamage(hf, mod, &kQuasarBlastDamage), NULL), g_quasarRound, 0, QUASAR_BLAST);
    }
    else hf->log(mod, "the Quasar round of its own was refused (%s): the arm fires the LAS-99's", hf->last_log(mod));
    laserCellsSet[1].value = (HfValue)HF_U32((unsigned)(g_batterySeconds + 0.5f));
    if (g_beam == LEFT_BEAM || g_beam == LEFT_CELLS)   /* 1.12.0 */
    {
        g_ownBeam = OwnBeamAdd(hf, mod, NAME "beam", PrDamage(hf, mod, &kPrismBeamDamage));
        if (g_ownBeam) hf->log(mod, "beam damage: the beam arm's own row, %d / %d durable a second (beam_damage_mode is not needed)",
            g_beamStandard, g_beamDurable);
    }
    walkerMounts[0] = (HfMountDef){.slot = 0, .entity = g_beam == LEFT_CELLS ? &laserCells : g_beam == LEFT_BEAM ? &laserNative : &laserArm};
    walkerMounts[1] = (HfMountDef){.slot = 1, .entity = g_charge ? &quasarNative : &quasarArm};
    walkerMounts[2] = (HfMountDef){0};
    g_walker = hf->register_entity(mod, &walker); /* registers both arms with it */
    if (!g_walker) { hf->log(mod, "the walker was refused: %s", hf->last_log(mod)); return 1; }
    g_laser = hf->resource_hash(walkerMounts[0].entity->name);
    g_quasar = hf->resource_hash(walkerMounts[1].entity->name);

    static uint64_t payload[2];
    payload[0] = g_walker;
    payload[1] = PELICAN_TRANSPORT;
    HfStratagem s = {sizeof s};
    s.base = HF_STRATAGEM_EXO45_PATRIOT;   /* 1.8.15: the Patriot's (free), not the Lumberer's (a warbond's) */
    s.name = NAME "prism";
    s.title = "Prism"; /* shown after the walker's designation: EXO-51P Prism */
    s.description = kDescription;
    s.code = "LDRURLD";
    s.icon = NAME "icons/prism";   /* images/prism.png, built by hellforge-data.json */
    s.payload = payload;
    s.payload_count = 2;
    /* package 0: the walker's own LoadoutPackage record, a copy of the Patriot's (the Lumberer's is also held, for the arms) */
    s.loads_item = HF_ITEM_LAS99_QUASAR_CANNON; /* the Quasar shot; the same archive has the LAS-98 materials of the model */
    /* (1.9.0) its editor page (the Patriot's): the walker, and the arms standing for the Patriot's left and right guns.
     * The editor leaves an exosuit's weapon rows off a mod's page for now; with the arms named here they appear once it
     * takes them. The Quasar shot and its damage are in the editor's own lists already. */
    static HfEditorEntity editor[4];
    editor[0] = (HfEditorEntity){g_walker, HF_ENTITY_EXO45_PATRIOT_EXOSUIT};
    editor[1] = (HfEditorEntity){g_laser, PATRIOT_LEFT_GUN};
    editor[2] = (HfEditorEntity){g_quasar, PATRIOT_RIGHT_GUN};
    editor[3] = (HfEditorEntity){0};
    s.editor_entities = editor;
    g_stratagem = AddPackStratagem(hf, mod, &s, 13);   /* the pack's supply section, after the GL-I4 */
    if (!g_stratagem) { hf->log(mod, "the stratagem was refused: %s", hf->last_log(mod)); return 1; }

    if (!hf->subscribe(mod, HF_ON_SPAWN, Spawned, NULL, 0)) hf->log(mod, "no spawn events: %s", hf->last_log(mod));
    if (!PackFrame(hf, mod, HeatTick, NULL)) hf->log(mod, "prism power: no game-thread update: no heat cap in heatsink mode");
    hf->on(mod, HF_EVENT_PROJECTILES_READY, Rows, NULL);
    if (!hf->subscribe(mod, HF_ON_WEAPON, Weapon, NULL, 0)) hf->log(mod, "no weapon events: %s", hf->last_log(mod));
    if (!hf->subscribe(mod, HF_ON_KILL, Killed, NULL, 0)) hf->log(mod, "no kill events: %s", hf->last_log(mod));
    if (!hf->subscribe(mod, HF_ON_PLAYER_DOWN, Down, NULL, 0)) hf->log(mod, "no player events: %s", hf->last_log(mod));
    if (!hf->subscribe(mod, HF_ON_MISSION_END, MissionEnd, NULL, 0)) hf->log(mod, "no mission events: %s", hf->last_log(mod));
    if (!hf->subscribe(mod, HF_ON_STAT, Stat, NULL, 0)) hf->log(mod, "ERROR: no stat events, the Quasar has no shot limit: %s", hf->last_log(mod));
    if (!hf->subscribe(mod, HF_ON_DAMAGE_PRE, DamagePre, NULL, 0))
        hf->log(mod, "ERROR: no damage events, the beam deals the LAS-98's damage: %s", hf->last_log(mod));
    hf->log(mod, "EXO-51P Prism: stratagem %u, walker %016llx (the Patriot's body), laser arm %016llx, quasar arm %016llx",
        g_stratagem, (unsigned long long)g_walker, (unsigned long long)g_laser, (unsigned long long)g_quasar);
    return 0;
}

/* ---- 0.17.0: the Exosuit's own bar numbers -----------------------------------------------------------------------
 * 0.16.1's read watch on the arms' heat capacity led to the game's two "rounds" functions every weapon display asks:
 * current rounds (game.dll 0x742900 / 0x742FE0: for a heat weapon, its heat rounded up) and most rounds (0x743670: for a
 * heat weapon, its heat capacity). The Exosuit's bars ask them for each arm. For our two arms only (their entity ids
 * from our own spawn events) the answers change: the laser's current rounds become capacity minus heat (the battery
 * left, counting down); the Quasar's become the shots left of 20, and its most rounds 20. Every other weapon's answers
 * pass through untouched. Each function is checked byte for byte before hooking; on a mismatch nothing is hooked. */
typedef int (*RoundsFn)(void* ctx, uint32_t entity);
static RoundsFn g_origCur, g_origCur2, g_origMax;
static HfMod* g_numMod;
static uintptr_t g_numBase;
static volatile LONG g_numLogged;

static void NumLog(const char* fn, uint32_t entity, int was, int now, uintptr_t ret)
{
    static volatile LONG64 seen[24];
    if (g_numLogged >= 24 || !g_numMod) return;
    LONG64 key = (LONG64)(ret ^ ((uintptr_t)entity << 40) ^ ((uintptr_t)fn[0] << 56));
    for (int i = 0; i < 24; i++) {
        LONG64 cur = seen[i];
        if (cur == key) return;
        if (cur == 0) { if (InterlockedCompareExchange64(&seen[i], key, 0) == 0) break; if (seen[i] == key) return; }
    }
    if (InterlockedIncrement(&g_numLogged) > 24) return;
    HF_API(g_numMod)->log(g_numMod, "hud numbers: %s for the %s (entity %u): %d -> %d (asked from game.dll+%X)", fn,
        entity == g_laserEntity ? "laser" : "quasar", entity, was, now, (unsigned)(ret - g_numBase));
}

static int QuasarCounted(void) { return g_charge && g_quasarShots && !g_heatsink; }
static int QuasarLeft(void) { return g_quasarFired >= g_quasarShots ? 0 : (int)(g_quasarShots - g_quasarFired); }

/* 0.17.1: only the HUD's questions are answered differently (game.dll 0x17B0000-0x1830000); the game's own checks get
 * the true heat. The Exosuit's bars (0x17BD2F0) ask at +0x17BD814 and hand the answer to the bar drawer (0x17BDF30),
 * which both fills the bar (rounds / most) and writes the number. For the Quasar the bar gets its readiness (100 minus
 * heat: full when ready, empty on a shot, filling as it cools; never below 1 while shots are left, so the HUD's
 * "empty" never shows early) and the number its shots left: the drawer's number setter is caught while it draws. */
#define RVA_BARS_ASK 0x17BD814u
#define RVA_BAR_DRAW 0x17BDF30u
#define HUD_LO_RVA 0x17B0000u
#define HUD_HI_RVA 0x1830000u
static volatile DWORD g_barPendingThread, g_barThread;
static volatile int g_barShots;   /* the number the bar drawer writes (-1: its own) */
static volatile int g_barSide;    /* 0 laser, 1 quasar */
static volatile int g_barRoom = -1;  /* 1.8.13: heatsink mode: the bar's fill (the HUD's second drawing path passes 0 while firing) */
static uint64_t g_boltIcon;       /* 0.17.2: the bolt beside both bars (the drawer's sixth argument, the arm's icon) */
static int g_iconLogged[2], g_apiLogged;
static volatile DWORD g_inBarThread;

static int Turn(const char* fn, void* ctx, uint32_t entity, int heat, uintptr_t ret)
{
    uintptr_t rva = ret - g_numBase;
    if (rva < HUD_LO_RVA || rva >= HUD_HI_RVA) return heat;
    if (entity == g_laserEntity) {
        if (g_heatsink) {   /* 1.8.9: heatsink mode: the bar is the fitted heatsink's room (full when cold), the number the heatsinks left */
            int max = g_origMax(ctx, entity), room = max - heat;
            if (room < 0) room = 0;
            if (room > max) room = max;
            int sinks = HeatsinksLeft();
            if (rva == RVA_BARS_ASK) { g_barShots = sinks; g_barSide = 0; g_barRoom = room; g_barPendingThread = GetCurrentThreadId(); }
            NumLog(fn, entity, heat, rva == RVA_BARS_ASK ? room : sinks, ret);
            return rva == RVA_BARS_ASK ? room : sinks;
        }
        int max = g_origMax(ctx, entity), left = max - heat;
        if (left < 0) left = 0;
        if (left > max) left = max;
        if (rva == RVA_BARS_ASK) { g_barShots = -1; g_barSide = 0; g_barRoom = left; g_barPendingThread = GetCurrentThreadId(); }
        NumLog(fn, entity, heat, left, ret);
        return left;
    }
    if (!QuasarCounted()) {   /* not counted (heatsink mode): the game's bar and number, the cell icon */
        if (rva == RVA_BARS_ASK) { g_barShots = -1; g_barSide = 1; g_barPendingThread = GetCurrentThreadId(); }
        return heat;
    }
    int shots = QuasarLeft();
    if (rva == RVA_BARS_ASK) {
        int max = g_origMax(ctx, entity), ready = max - heat;
        if (ready > max) ready = max;
        if (shots == 0) ready = 0;
        else if (ready < 1) ready = 1;
        g_barShots = shots;
        g_barSide = 1;
        g_barPendingThread = GetCurrentThreadId();
        NumLog(fn, entity, heat, ready, ret);
        return ready;
    }
    NumLog(fn, entity, heat, shots, ret);
    return shots;
}

static __attribute__((noinline)) int Cur(void* ctx, uint32_t entity)
{
    int r = g_origCur(ctx, entity);
    RailTankRounds(entity, (uintptr_t)__builtin_return_address(0));   /* (1.8.6) the Hyperion's HUD icons (rail_tank.c) */
    if (!entity || (entity != g_laserEntity && entity != g_quasarEntity)) return r;
    return Turn("rounds", ctx, entity, r, (uintptr_t)__builtin_return_address(0));
}
static __attribute__((noinline)) int Cur2(void* ctx, uint32_t entity)
{
    int r = g_origCur2(ctx, entity);
    if (!entity || (entity != g_laserEntity && entity != g_quasarEntity)) return r;
    return Turn("rounds", ctx, entity, r, (uintptr_t)__builtin_return_address(0));
}
static __attribute__((noinline)) int Max(void* ctx, uint32_t entity)
{
    return g_origMax(ctx, entity);
}

typedef uint64_t (*BarDrawFn)(void*, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
typedef uint64_t (*SetIntFn)(void*, uint32_t, int32_t, uint64_t);
static BarDrawFn g_origBarDraw;
static SetIntFn g_origSetA, g_origSetB;

static uint64_t BarDraw(void* hud, uint64_t slot, uint64_t rounds, uint64_t most, uint64_t a5, uint64_t a6, uint64_t a7)
{
    DWORD me = GetCurrentThreadId();
    /* 1.8.16: the HUD sometimes draws a bar without asking its rounds first (on the second heatsink, while firing), so a
     * bar is also known by its own icon (the walker record's, seen on an asked drawing) while a Prism of ours is out */
    static uint64_t seenIcon[2];
    if (g_barPendingThread != me) {
        int known = -1;
        if (g_prismOut && a6 && (a6 >> 47) != 0) known = a6 == seenIcon[0] ? 0 : a6 == seenIcon[1] ? 1 : -1;
        if (known < 0) return g_origBarDraw(hud, slot, rounds, most, a5, a6, a7);
        g_barSide = known;
        if (known == 0) {
            if (g_heatsink) g_barShots = HeatsinksLeft();
            else { g_barShots = -1; if (g_barRoom >= 0) rounds = (uint64_t)(uint32_t)g_barRoom; }   /* battery: the charge left */
        }
        else if (QuasarCounted()) g_barShots = QuasarLeft();
        else g_barShots = -1;
    }
    g_barPendingThread = 0;
    int side = g_barSide;
    if ((a6 >> 47) != 0 && !seenIcon[side]) seenIcon[side] = a6;
    g_inBarThread = me;
    /* the icon is a resource hash from the walker's record (+0x818 / +0x820); a pointer would be below 2^47: kept */
    int isHash = (a6 >> 47) != 0;
    if (!g_iconLogged[side] && g_numMod) {
        g_iconLogged[side] = 1;
        HF_API(g_numMod)->log(g_numMod, "hud icons: the %s bar's icon is %016llx (%s)", side ? "quasar" : "laser",
            (unsigned long long)a6, !isHash ? "not a resource hash: kept" : g_iconMode ? "replaced" : "kept");
    }
    int number = g_barShots;
    if (isHash) {
        if (g_iconMode == 4 && g_iconLaser) a6 = side ? g_iconQuasar : g_iconLaser;
        else if (g_iconMode == 1 && g_boltIcon) a6 = g_boltIcon;
        else if (g_iconMode == 3) a6 = g_iconPick;
        else if (g_iconMode == 2 && g_iconCount) {
            unsigned k = (unsigned)((GetTickCount64() / 3000) % g_iconCount);
            static unsigned shown = ~0u;
            if (k != shown && g_numMod) { shown = k; HF_API(g_numMod)->log(g_numMod, "hud icons: showing #%u (%016llx)", k, (unsigned long long)g_icons[k]); }
            a6 = g_icons[k];
            if (side == 0) number = (int)k;   /* the laser bar's number is the icon's number while cycling */
        }
    }
    if (!g_apiLogged && g_numMod) {   /* the engine function the HUD's icon lookup calls (game.dll 0x12EE285) */
        g_apiLogged = 1;
        size_t es = 0;
        uintptr_t exe = HF_API(g_numMod)->module_base("helldivers2.exe", &es);
        uintptr_t api = *(uintptr_t*)(g_numBase + 0x3326308);
        uintptr_t tab = api ? *(uintptr_t*)(api + 0xD0) : 0;
        uintptr_t f230 = tab ? *(uintptr_t*)(tab + 0x230) : 0, f240 = tab ? *(uintptr_t*)(tab + 0x240) : 0;
        HF_API(g_numMod)->log(g_numMod, "hud icons: the lookup's engine functions are exe+%llX and exe+%llX (exe at %p)",
            (unsigned long long)(f230 - exe), (unsigned long long)(f240 - exe), (void*)exe);
    }
    g_barShots = number;
    /* 1.8.10: heatsink mode: the laser bar drawn as a magazine weapon's (its seventh argument, the style: 0, 1 with the
     * spare count beside the number, as the mechs with magazines show it, 2 heat), the number the heatsinks left and
     * beside it the heatsinks a Prism has: 2 | 2, 1 | 2, 0 | 2 */
    if (side == 0 && g_heatsink && g_barShots >= 0) {
        a5 = HEATSINKS - 1; a7 = 1;
        if (g_barRoom >= 0) rounds = (uint64_t)(uint32_t)g_barRoom;   /* 1.8.13: the fill from our answer, whichever path draws it */
    }   /* (1.8.11: spares left | spares a Prism has) */
    if (g_barShots < 0) { uint64_t r0 = g_origBarDraw(hud, slot, rounds, most, a5, a6, a7); g_inBarThread = 0; return r0; }
    g_barThread = me;
    uint64_t r = g_origBarDraw(hud, slot, rounds, most, a5, a6, a7);
    g_barThread = 0;
    g_inBarThread = 0;
    return r;
}

/* 0.17.4: the HUD's icon lookup (game.dll 0x12EE1E0: its cache, then the gui's materials, then a loaded material
 * resource of that name): what it finds for each icon our bars ask for */
typedef void* (*LookupFn)(void* cache, uint64_t name);
static LookupFn g_origLookup;
static void* Lookup(void* cache, uint64_t name)
{
    void* m = g_origLookup(cache, name);
    if (g_inBarThread && g_inBarThread == GetCurrentThreadId() && g_numMod) {
        static uint64_t seen[16]; static void* was[16];
        int i = 0;
        for (; i < 16 && seen[i]; i++) if (seen[i] == name) break;
        if (i < 16 && (seen[i] != name || was[i] != m)) {
            int fresh = seen[i] != name;
            seen[i] = name; was[i] = m;
            HF_API(g_numMod)->log(g_numMod, "hud icons: lookup %016llx -> %p%s", (unsigned long long)name, m,
                m ? "" : " (no material: the icon draws blank)");
            (void)fresh;
        }
    }
    return m;
}
/* the bar drawer's number: hash 0xA20FB2AA or 0xAB2A7B35 (its two styles), the rounds as the value */
static int IsBarNumber(uint32_t hash) { return hash == 0xA20FB2AAu || hash == 0xAB2A7B35u; }
static uint64_t SetA(void* el, uint32_t hash, int32_t v, uint64_t x)
{
    if (g_barThread && g_barThread == GetCurrentThreadId() && IsBarNumber(hash)) v = g_barShots;
    v = LaserTankNumber(hash, v);   /* (1.9.1) the TD-115 Cerberus's lasers: heatsinks left (laser_tank.c) */
    return g_origSetA(el, hash, v, x);
}
static uint64_t SetB(void* el, uint32_t hash, int32_t v, uint64_t x)
{
    if (g_barThread && g_barThread == GetCurrentThreadId() && IsBarNumber(hash)) v = g_barShots;
    v = LaserTankNumber(hash, v);
    return g_origSetB(el, hash, v, x);
}

static int g_roundsHooked;
int PrismHooksRounds(void) { return g_roundsHooked; }

static void HudNumbersInit(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    size_t size = 0;
    g_numMod = mod;
    g_numBase = hf->module_base("game.dll", &size);
    g_boltIcon = hf->resource_hash(ICON_BOLT);
    /* 0.17.6: data/007e093ca718ca1a.patch_0 holds two materials of the mod's own that draw the battery and cell textures
     * (hellforge-data.json) the way the mech HUD draws its icons: texture slot 0x5F8113D2, where HellForge's icon
     * materials use 0x3461FF0D (which the mech HUD finds but draws as nothing) */
    g_iconLaser = hf->resource_hash(NAME "icons/mech_laser");
    g_iconQuasar = hf->resource_hash(NAME "icons/mech_quasar");
    if (!g_numBase) { hf->log(mod, "hud numbers: no game.dll"); return; }
    struct { uint32_t rva; const char* bytes; void* detour; void** orig; const char* what; } f[7] = {
        {0x12EE1E0, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 44", (void*)Lookup, (void**)&g_origLookup, "the icon lookup"},
        {0x743670, "48 89 5C 24 18 55 56 57 48 83 EC 20 3B 15", (void*)Max, (void**)&g_origMax, "most rounds"},
        {0x742900, "48 89 5C 24 20 55 56 57 48 83 EC 20 3B 15", (void*)Cur, (void**)&g_origCur, "rounds"},
        {0x742FE0, "48 89 5C 24 20 56 57 41 56 48 83 EC 20 3B 15", (void*)Cur2, (void**)&g_origCur2, "rounds (2)"},
        {RVA_BAR_DRAW, "48 89 5C 24 18 55 56 41 55 41 56 41 57 48 83 EC", (void*)BarDraw, (void**)&g_origBarDraw, "the bar drawer"},
        {0x143C9D0, "40 53 48 83 EC 20 48 8B D9 48 81 C1 10 01 00 00", (void*)SetA, (void**)&g_origSetA, "the number setter"},
        {0x1441D20, "40 53 48 83 EC 20 48 8B D9 48 81 C1 10 01 00 00", (void*)SetB, (void**)&g_origSetB, "the number setter (2)"},
    };
    for (int i = 0; i < 7; i++)
        if (!hf->code_matches(g_numBase + f[i].rva, f[i].bytes)) { hf->log(mod, "hud numbers: %s (%X) is not as expected: the bars keep the game's numbers", f[i].what, f[i].rva); return; }
    for (int i = 0; i < 7; i++)
        if (hf->hook(mod, g_numBase + f[i].rva, f[i].detour, f[i].orig)) {
            hf->log(mod, "hud numbers: hooking %s failed: %s", f[i].what, hf->last_log(mod));
            return;
        }
    g_roundsHooked = 1;
    hf->log(mod, "hud numbers: on (laser: battery left, or its heat in heatsink mode; quasar: bar = ready, number = shots left of %u)", g_quasarShots);
}
