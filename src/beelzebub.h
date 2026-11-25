/* The Beelzebub's Strat Pack: giblett's custom stratagems as HellForge game data (SDK 8), all under a "Beelzebub's Strat Pack" heading of
 * their own in the stratagem selection screen. One file per stratagem, each a port of its HD2Runtime mod:
 *
 *   incendiary_gatling_barrage.c  Orbital Incendiary Gatling Barrage   its own bombardment with the incendiary rounds
 *   belt_fed_flak_cannon.c        FLK-28 Belt-Fed Flak Cannon          a GL-28 copy firing its own flak round
 *   flak_sentry.c                 A/FLK-28 Flak Sentry                 an MG-43 sentry copy firing its own flak round
 *   gas_sentry.c                  A/TX-40 Gas Sentry                   a Flame Sentry copy with its own gas spray record
 *   flame_mortar_sentry.c         A/FM-17 Flame Mortar Sentry          a Gas Mortar copy firing its own fire shell
 *   airburst_mortar_sentry.c      A/AM-12 Airburst Mortar Sentry       an A/M-12 copy firing its own airburst shell
 *   orbital_arc_barrage.c         Orbital Arc Barrage                  a 120mm barrage copy firing EMS-field and arc shells
 *   sanitiser.c                   B/TX-80 Sanitiser                    a Cremator copy with its own gas spray record
 *   orbital_plasma_barrage.c      Orbital Plasma Barrage               a rapid-fire 120mm barrage copy firing Epoch-blast shells
 *   pylon_launcher.c              ARC-11 Pylon Launcher                an S-11 Speargun copy whose spear pulses arcs and stuns
 *   incinerator.c                 GL-I4 Incinerator                    a GL-52 copy laying MD-I4 mines (or firing G-13 rounds)
 *   prism_exosuit.c               EXO-51P Prism                        a Lumberer copy: LAS-98 beam arm and LAS-99 Quasar arm
 *   rail_tank.c                   TD-330 Hyperion                      a Bastion copy: rail cannon and coaxial plasma gun
 *   laser_tank.c                  TD-115 Cerberus                      a Maelstrom copy: twin laser cannons and an EMS burst
 *
 * The rule every one follows: a stratagem owns everything it changes (its entities with own_all, its rounds, its damage),
 * so nothing is swapped, matched or switched at run time, and a vanilla turret or weapon in the same mission is never
 * touched. Each file's own tuning #defines are at its top. */
#pragma once
#include <stdio.h>
#include "hellforge_mod.h"

int AddIncendiaryGatlingBarrage(const HfApi* hf, HfMod* mod);
int AddBeltFedFlakCannon(const HfApi* hf, HfMod* mod);
int AddFlakSentry(const HfApi* hf, HfMod* mod);
int AddGasSentry(const HfApi* hf, HfMod* mod);
int AddFlameMortarSentry(const HfApi* hf, HfMod* mod);
int AddAirburstMortarSentry(const HfApi* hf, HfMod* mod);
int AddSanitiser(const HfApi* hf, HfMod* mod);
int AddOrbitalArcBarrage(const HfApi* hf, HfMod* mod);
int AddOrbitalPlasmaBarrage(const HfApi* hf, HfMod* mod);
int AddPylonLauncher(const HfApi* hf, HfMod* mod);
int AddIncinerator(const HfApi* hf, HfMod* mod);
int AddPrismExosuit(const HfApi* hf, HfMod* mod);   /* its own settings: mods\prism-exosuit.ini */
int AddRailTank(const HfApi* hf, HfMod* mod);       /* (1.8.6) the TD-330 Hyperion */
void RailTankReady(HfMod* mod);                     /* after the entity data, after PrismReady, before the held packages load */
void RailTankRounds(uint32_t entity, uintptr_t ret); /* the tank HUD's rounds question (game.dll 0x742900), from the Prism's hook */
/* (1.9.1) laser_tank.c: the TD-115 Cerberus (the laser-tank mod 0.6.9 merged in): a Maelstrom copy with twin laser
 * cannons and an EMS burst; its HUD rides the Prism's and the Hyperion's hooks */
int AddLaserTank(const HfApi* hf, HfMod* mod);
void LaserTankRounds(uint32_t entity, uint32_t rva);   /* from RailTankRounds */
int LaserTankBarBegin(int side, uint64_t* number, uint64_t* icon);   /* from the Hyperion's bar hooks */
void LaserTankBarEnd(void);
int32_t LaserTankNumber(uint32_t hash, int32_t v);    /* from the Prism's number setters */
int PrismHooksRounds(void);                         /* 1: the Prism's hook on 0x742900 is on (and calls RailTankRounds) */
/* (1.8.6) hyperion_owner.c: reads the player's synced account (Profile > Account sync) for the PLAS-39 Accelerator
 * Rifle's warbond, and while it is not owned keeps the Hyperion's stratagem out of the session's registered-items.json */
void HyperionOwnerStart(const HfApi* hf, HfMod* mod, const char* stratagemName);
void PrismReady(HfMod* mod);                        /* after the entity data, before the held packages load */
int PrismDumpWanted(void);
int PrismHudTraceWanted(void);

/* The FLK-28's settings (flak_options.c): indexes into each row's choices. model 0 yellow / 1 the GL-28's; ap 0 AP 5 /
 * 1 AP 4; spread 0 400 / 1 300 / 2 500 mrad; damage 0 standard / 1 high / 2 low. */
typedef struct FlakSettings { int model, ap, spread, damage, prism_mode; } FlakSettings;   /* (1.8.6) prism_mode 0 battery / 1 heatsink */
extern FlakSettings g_flak;
void FlakOptionsLoad(const HfApi* hf, HfMod* mod);   /* reads mods\beelzebubs-strat-pack.ini (before registering) */
void FlakOptionsStep(HfMod* mod);                    /* each game-thread frame: the menu rows, once */
void FlakSettingChanged(HfMod* mod, int row);        /* belt_fed_flak_cannon.c: applies a changed row (0 model .. 3 damage, 4 the Prism's mode) */
void PrismModeChanged(HfMod* mod);                   /* prism_exosuit.c: (1.8.6) battery or heatsink, from g_flak.prism_mode */

/* add_stratagem under the pack's heading, at `order` (lowest first: offensive 0.., supply 10.., defensive 20..). */
uint32_t AddPackStratagem(const HfApi* hf, HfMod* mod, HfStratagem* stratagem, int32_t order);

/* A package the session holds once the entity data is in (load_package), each once however many stratagems ask. */
void FlameColourInit(const HfApi* hf, HfMod* mod, HfRef sentry, const char* dataLut);
void HoldPackage(uint64_t package);

/* (1.8.3) Every stratagem's per-frame code on ONE HellForge game-thread slot (hf_frame.h): HellForge has 16 for all mods
 * together, and the pack took six. With none left, its own hook on the game's per-frame update runs them. 1 = it runs. */
int PackFrame(const HfApi* hf, HfMod* mod, HfTickCallback cb, void* user);

/* (1.13.1) pickup_diag.c: compares a registered entity with its vanilla base at ENTITIES_READY (log only) */
void PickupDiagNote(const HfApi* hf, HfMod* mod, HfRef ours, uint64_t base, const char* label);

#define SUPPORT_HELLPOD 0x73F8498BFFDCF415ull /* the hellpod support weapons and sentries come in (payload[1]) */
