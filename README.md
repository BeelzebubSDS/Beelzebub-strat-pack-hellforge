# Beelzebub's Strat Pack

A HellForge mod (C source, built by HellForge; SDK 8; tested on HellForge 0.4.0-beta, game build 25480438): thirteen stratagems
under a **Beelzebub's Strat Pack** heading of their own in the stratagem selection screen, ordered offensive, supply, defensive.

Every stratagem owns what it changes: its sentry or weapon (a copy with records of its own in every component), its
rounds and its damage rows. Nothing is swapped, matched in flight or switched on a shared record while the game runs,
so these and their vanilla counterparts (and each other) can all be in the same mission without projectiles swapping.
The exceptions are the Orbital Arc Barrage's EMS field, which is shared with the Orbital EMS Strike and the EMS
Mortar Sentry, the Orbital Plasma Barrage's blast, which is the PLAS-45 Epoch's own, and the stagger of the G-109
Urchin's pulse, which the Pylon Launcher's pylons use: each is changed only while its barrage fires or its pylons pulse
(see their sections). With the Explosives Library installed (1.9.0, below) there are no exceptions left.

## Tuning in the HellForge editor (1.9.0)

Every hit and blast the pack deals is a row of its own, so the in-game editor (F8) can change it without touching a
vanilla weapon. The defaults are the pack's numbers as before.

- **Without anything else installed:** each stratagem's page (Offensive, Support Weapons, Defensive...) has its
  cooldown and call-in, its entity's fields (handling, fire modes, spread, sentry turn speed, range, magazine, health,
  bombardment salvos and spacing) and the projectile and damage rows it fires: the shells' and rounds' direct hits
  (velocity, mass, drag, gravity, **pellet count**, damage, armour penetration, demolition, stagger, push, statuses).
- **With the Explosives Library (`hade.explosives-library` 0.3.0 or later):** every explosion is the pack's own too, a
  copy of the game's dealing a damage row of the pack's own, with its own radii: the Arc Barrage's field and its layered
  arcs, the Plasma Barrage's Epoch blast, the Gatling's ground fire, the Flame and Airburst Mortars' blasts and burst, the
  Incinerator's fire and mine blast, the Pylon's pulse and arcs, the Hyperion's bolt blast and the Prism's Quasar blast.
  The blast's damage is on its stratagem's page where the vanilla page has one ("Explosion standard damage"...), and the
  library lists every custom projectile, damage row and blast (radii included) in the editor's own categories. The
  shared rows the pack used to change while a stratagem was active (the EMS field, the Epoch blast, the Urchin pulse,
  the MD-I4 mine) are then never changed. Without the library every blast is the game's own, as in 1.8.x.
- **Not in the editor yet:** the Hyperion's and Prism's weapon rows (fire rate, magazine, turret): the editor leaves a
  vehicle's mounted weapons off a mod's page. Their rounds and damage are editable through the library's entries. The
  pack already names its guns for the page (`editor_entities`), so they appear once the editor takes them. The Prism's
  beam damage (the LAS-98's shared row) and the Sanitiser's Acid Storm duration (a status) cannot be copied at all.

Pages: the Orbital Plasma Barrage is on the Orbital 380mm HE Barrage's page (the 120mm's is the Arc Barrage's).

The log is `logs/sessions/<session>/mod-giblett.beelzebub-pack.log`; each stratagem logs what it fires at mission start.

Replaces the separate HellForge mods `giblett.belt-fed-flak-cannon`, `giblett.flak-sentry`, `giblett.gas-sentry`,
`giblett.flame-mortar-sentry`, `giblett.airburst-mortar-sentry`, `giblett.incendiary-gatling-barrage` and (1.8.0)
`giblett.prism-exosuit` and (1.8.6) `giblett.rail-tank`: remove those
from the mods folder (they add the same content).

## Orbital Incendiary Gatling Barrage

| | |
|---|---|
| Code | RDLDD (→ ↓ ← ↓ ↓) |
| Cooldown | 90 s |

- The Orbital Gatling Barrage firing the game's own incendiary rounds (72, 254, 254, 254): every fourth round bursts into burning ground, 60 fires a call.

### What changed from the HD2Runtime version

- Its own bombardment entity with the incendiary round list: a vanilla Gatling Barrage called in the same mission keeps its rounds. Nothing is written or put back per call.
- The ground fire's effects (Reckoning Gatling's 24-resource list) load with the Gatling package through hellforge-data.json.

### Log lines (`logs/sessions/<session>/mod-giblett.beelzebub-pack.log`)

- `barrage called: rounds 72 254 254 254, 4 salvos of 60`

## Orbital Arc Barrage

| | |
|---|---|
| Code | RRDLRL (→ → ↓ ← → ←) |
| Cooldown | 180 s (the 120mm's) |
| Barrage | the Orbital 120mm HE Barrage's: 5 salvos of 3 shells, 27 m scatter, its beacon, ship and call-in |
| Shells | each bursts into the A/M-23 EMS Mortar's static field (explosion 180) |
| Field | while the barrage fires: 600 / 450 damage, AP 5, demolition 5, stagger 40, push 10, no stun, 4 / 14 / 16 m |
| Layered arcs | at every field, 3 vanilla GL-52 De-Escalator blasts (centre and a 6 m ring) and a vanilla G-31 Arc grenade blast, credited to the field's own source: 60 arc blasts a barrage |

A sidegrade to the 120mm: better against groups, much worse at destruction. The GL-52 De-Escalator and G-31 Arc grenade
are never changed: the layered blasts are their vanilla explosions.

### How it works in HellForge

- The barrage is a copy of the 120mm's bombardment with its own field shells (copies of 194 and 137).
- The layered arcs use the game's own explosion request (`RequestExplosion`, from HD2Runtime's research), the call
  HD2Runtime's `explode` makes. Before each game update the mod reads the game's explosion queue, where a shell's impact
  waits for the next frame, and for each EMS field within 80 m of your beacon (or any during a teammate's barrage)
  requests the arc blasts with the field's own source, owner and creditor, so the arcs start at the impact. At most 14
  at once, then 4 a second. Every machine does this for its own copy of the field, as in 0.3.6.
- Every instruction the request relies on is checked against the pinned game build first. On another build there are
  no arcs (`arcs:` in the log) and the fields still do their damage.
- As before, the EMS field's damage row, radii and 7 s volume are shared with the Orbital EMS Strike and the EMS Mortar
  Sentry, so they are changed only while a barrage fires (until 25 s after it activates) and then put back: an EMS
  Strike or EMS Mortar field in that window does damage instead of stunning, and gets the arcs if it lands within 80 m
  of your beacon.
- The call-in is the 120mm's own (no borrowed Napalm Barrage beacon).

### Log lines (`logs/sessions/<session>/mod-giblett.beelzebub-pack.log`)

- `Orbital Arc Barrage 1.1.1: stratagem ..., field shells ...` at load.
- `field: the EMS field kills while the barrage fires (...)` and `field: the EMS field is vanilla again` around each barrage.
- `arcs: a field at ... from entity ...` for the first fields, and `arcs: this mission: N fields, N layered blasts, N skipped`.

**1.6.0.** The explosion request and its checks moved to `explosion_request.c`, shared with the ARC-11 Pylon
Launcher; on HellForge SDK 13 and up the request's code is checked as the game shipped it (`read_code`, before any hook).

**1.5.1 arc fix.** Newer HellForge (SDK 11 and up) hooks the game's explosion request itself, so its first bytes are
HellForge's jump; 1.1.0's check took that for a changed game and turned the arcs off (`arcs: the game's explosion request
changed (pin at +13C0A80)`): only the EMS fields showed. 1.1.1 accepts HellForge's hook there and requests the arcs
through it; every other check of the request and the queue is as before.

## Orbital Plasma Barrage

| | |
|---|---|
| Code | RRDLRR (→ → ↓ ← → →) |
| Cooldown | 180 s (the 120mm's) |
| Barrage | the Orbital 120mm HE Barrage's beacon, ship, 5 s call-in and 27 m scatter, in rapid fire: **6 salvos of 15 shells, 0.1 s apart** (the 120mm: 5 of 3): 90 shells in about 18 s |
| Shells | each bursts as one PLAS-45 Epoch full-charge blast (explosion 407): 3 / 4 / 5 m, demolition 30, stagger 35, push 30 |
| Damage | **900 / 900, AP 5** while the barrage fires (the Epoch's own: 800 / 800) |

A sidegrade to the 120mm: about its damage a second (about 98%) with far more even coverage over the area (about 116% of
its total damage), weaker per hit on one big target (900 against 1200) and at destroying objectives (demolition 30
against 50).

### How it works in HellForge

- The barrage is a copy of the 120mm's bombardment with its own plasma shells (copies of 194 and 137, impact explosion
  407) and its own rapid-fire pattern, so the vanilla 120mm and the Orbital Arc Barrage are never changed. The HD2Runtime
  version had to rewrite the 120mm's own pattern around each call; this one doesn't.
- Its own copy of the 120mm stratagem, so it no longer borrows the Orbital Napalm Barrage's beacon: the Plasma and Arc
  Barrages can both be picked, together or with the Napalm Barrage.
- The Epoch's package (the blast's effect and sound) is held for the session, so nobody needs to bring an Epoch.
- HellForge can't add an explosion of its own, so the blast's damage row (61) is the Epoch's. It is raised to 900 / 900
  only while a barrage fires (from the call until 30 s after its barrage spawned, also for a teammate's barrage) and
  then put back. A real Epoch fired in that window hits for 900 too.
- Friendly fire: 90 blasts over 27 m. Stay well clear.

### Log lines (`logs/sessions/<session>/mod-giblett.beelzebub-pack.log`)

- `Orbital Plasma Barrage 1.0.0: stratagem ..., plasma shells ..., 6 x 15 shells, 0.10 s apart` at load.
- `damage: the Epoch blast does 900 / 900, AP 5 while the barrage fires (0 refused)` and
  `damage: the Epoch blast is its own again` around each barrage.

## FLK-28 Belt-Fed Flak Cannon

| | |
|---|---|
| Code | DLULUD (↓ ← ↑ ← ↑ ↓) |
| Cooldown | the GL-28's |

- The GL-28 Belt-Fed Grenade Launcher firing the EXO-55 Breakthrough's flak round: 10 pellets a shot, 40 damage (20 durable), AP 5, 400 mrad cone, the GL-28's 160 / 240 / 320 rpm, the Breakthrough's flak sound.
- A 200-round backpack (100 per resupply), "FLK-28 Belt-Fed Flak Cannon Backpack"; weapon and backpack yellow.
- Its own weapon, backpack, rack, round and damage: the vanilla GL-28 is untouched and can be in the same loadout.

### Settings (1.5.0)

The HD2Runtime version's mod manager options, in game: **ESC > OPTIONS > MODS > Beelzebub's Strat Pack** (Universal Mod
Menu; its own entry since 1.5.2, with no "Mod" picker row), and in `mods\beelzebubs-strat-pack.ini` (written with the defaults at the first start;
the menu saves there, and a hand edit works too). The first of each is the default.

| Setting | Choices | Applies |
|---|---|---|
| Weapon model | **Yellow flak model**; Default GL-28 model | the next game start |
| Armour penetration | **AP 5** (the AC-8's, Light Anti-Tank); AP 4 (the GL-28's own, Heavy Armor Penetrating) | at once (the next hit) |
| Spread | **Standard 400 mrad**; Tight 300; Wide 500 | the next Flak Cannon called in |
| Damage (a pellet, 10 a shot) | **Standard 40 / 20 durable, about 2130 dps**; High 45 / 23, about 2400; Low 35 / 18, about 1870 (dps at 320 rpm, every pellet landing) | at once (the next hit) |

Every player in a lobby should pick the same armour penetration, spread and damage: each machine applies its own. Without
Universal Mod Menu the .ini still works; with Vanilla Plus Native the rows go through its MODS tab instead. Log lines:
`settings: ...`.

**With the HellForge Editor installed (1.5.2)** only the weapon model is in the menu: the editor's FLK-28 Belt-Fed Flak
Cannon page already edits armour penetration, spread and damage, so the pack leaves those to it. The .ini keeps its
`flak_ap`, `flak_spread` and `flak_damage` values but does not use them; the Flak Cannon starts at its standard values
(AP 5, 400 mrad, 40 / 20) and the editor's saved edits apply on top.

## ARC-11 Pylon Launcher

| | |
|---|---|
| Code | DLDRUR (↓ ← ↓ → ↑ →): the S-11 Speargun's (↓ → ↓ ← ↑ →) with its second and fourth inputs swapped |
| Cooldown | the S-11's |
| Weapon | the S-11 Speargun's model (dark blue trim) and 2.5 s reload; 1 spear loaded, 10 spare at the start and at most (the S-11: 12) (set on its own magazine record), 6 per resupply |

- The spear lodges in what it hits: 655 / 277 damage, AP 5, stagger 80 (a Bile Titan's stagger threshold is 50,
  helldivers.wiki.gg), and the large stun instead of the speargun's gas.
- 1 s after the shot (the speargun's gas burst: 1.7 s) it becomes an **arc pylon**, hit or miss: **5 discharges, 1 s
  apart** (8 before 1.6.8). Every discharge is the G-109 Urchin's stun pulse (the large stun, stagger 75, and 15 / 35 damage at AP 5
  within 4 m while pylons pulse) and the G-31 Arc's blast (its arcs: 100 / 70, AP 4, chaining). In an enemy the pylon
  **follows it**; in the ground it pulses in place.
- Balance (1.6.6): the impact and 7 discharges should kill a Charger. In 1.6.5 each discharge also had two GL-52
  De-Escalator arc blasts, and a Spore Charger died on the 3rd discharge after the impact; one arc source a discharge
  is about a third of that, plus the pulse's small hit. Dials: `PYLON_DEESCALATORS`, `PYLON_PULSE_DAMAGE`,
  `PYLON_PULSE_DURABLE` in `src/pylon_launcher.c`.
- Arcs hit Helldivers too, and the stun pulse ragdolls anyone within about 4 m of it.

### How it works in HellForge

- Its own weapon (an S-11 copy, own_all), hellpod rack, spear (a copy of projectile 125, lifetime 1 s, expiry explosion
  the Urchin pulse 369 instead of the gas burst 97) and spear damage (a copy of DamageInfo 65 with the gas statuses
  swapped for the stun). The vanilla speargun is never changed.
- The pylon starts at the spear's burst, which HellForge's explosion event names after the weapon that fired it, on
  every machine. If this machine applied a projectile hit within 4 m of it just before (the spear's own, known by its
  655 / 277), the pylon follows that enemy's hits: every hit on it (the pylon's own discharges, a teammate's bullets) says
  where it was hit, and the next discharge goes there (a move of more than 15 m is not taken; a running enemy is at most
  one discharge's run ahead). Hits are only known on the machine that applies them (for enemies the host; solo, you); on
  the other machines, and for a spear in the ground, the pylon pulses where the spear burst.
- The discharges go through the game's own explosion request (`explosion_request.c`, shared with the Orbital Arc
  Barrage), credited to the shooter. They name no source entity: the game draws an arc from its blast's source, and the
  spear's blasts name the weapon in the shooter's hands, so naming it drew every arc from the player (1.6.3). For the
  same reason the spear's own burst is the Urchin pulse (no arcs), and the arcs are added there.
- At most 16 pylons pulse at once and 24 explosions are requested per game update; the queue always keeps 8 places free.
- The Urchin pulse's damage row (280) is the G-109's own: only while a pylon pulses is it raised (stagger 50 to 75,
  damage 0 to 15 / 35 at AP 5), then put back. A real Urchin thrown in that window hits as hard.
- Packages held for the session: the G-31's, the GL-52's and the G-109's (their blasts' effects and sounds).

### Colours

The model is the S-11's with colour tables of its own (`hellforge-data.json`, the speargun package 70d708e5fd627493): the
body (`m_weapon`, table BE722135C2DD7825) and the spear (`m_projectile`, table CC4B43C1E8B66EA0), on the launcher and,
through a copy of the spear's model (unit F21E8DD5E27FEF7C) that the spear's projectile row names, on the fired spear.

| Part | Zone | Vanilla | Pylon Launcher |
|---|---|---|---|
| Body | 1, 3 | tan | dark blue `#111C45` (zone 3's detail shade `#0C1433`) |
| Body | 6 | yellow-khaki (base, and the decal colours in columns 5 and 6) | light blue `#6EC6FF` |
| Spear | 2 | pale yellow-khaki | dark blue `#111C45` (detail shade `#0C1433`) |

Every other zone keeps the speargun's colours.

### Log lines (`logs/sessions/<session>/mod-giblett.beelzebub-pack.log`)

- `ARC-11 Pylon Launcher 1.7.0: stratagem ..., spear ..., damage ...` at load; once the rows load, `ARC-11 spear ...:
  damage ... (655 / 277 ...)` and `ARC-11 spear ...: its model at row +0x... is its own` (or that the row does not name
  the speargun spear's model: the fired spear then keeps its colours).
- `mission: the ARC-11 fires ... (the pylon spear)` and `mission: the pylon spear ... bursts as explosion 369 1.0 s after it is fired`.
- `ARC-11: a Pylon Launcher spawned`, `ARC-11: a spear hit entity ...`, `ARC-11: a pylon at ... following the enemy the
  spear hit` (or `in place`) for the first ones, and `ARC-11: this mission: N pylons (N in an enemy), N discharges, ...`.

## GL-I4 Incinerator

↓ ← → ↑ ← ↓ — a GL-52 De-Escalator with two incendiary payloads on its ammunition menu (hold reload): IMPACT, grenades
that burst as the G-13 Incendiary Impact, and DEPLOY, MD-I4 incendiary mines laid exactly where it is aimed (up and
down included).

### How it works in HellForge

- **Mines.** A mine fired on its own lies inert: only a mine deployer arms and throws one. So every shot spawns a copy of
  the MD-I4's deployer that throws a single mine at once (one salvo of one; every delay cut to 0.05 s), silently (its two
  sound ids cleared) and out of sight (scale 0.001).
- **Aim.** The deployer throws from launch tubes on six arms at ±30°, ±90° and ±150°; the first mine left from the arm 30°
  right. `hellforge-data.json` copies the deployer's model with that arm turned to the front and its animation link
  dropped (the animation put the arm back).
- **No collision.** The same model copy moves the root (and node 126) 500 m down with the arms re-hung in its place, and
  a second patch of the same package carries its physics with both collision shapes 500 m down (one patch cannot hold
  a second physics of that name).
- **Small mines (1.7.11, 1.7.12).** A copy of the MD-I4 mine's model (`models/mine`) with nodes 3 and 8, the parents of all seven
  of its meshes, at quarter scale (1.7.12; 1.7.11: half); node 5, its collision body, as it was, and the trigger is not in the model. The mine's
  model record names the copy once the entity data is in (`INCINERATOR_SMALL_MINES`): the deployer throws only the real
  mine, so every MD-I4 mine in the session is quarter size. In game the mines stayed full size (a thrown mine's model is fixed when
  the entity data loads; the record changed after that), so 1.7.13 turns it off (`INCINERATOR_SMALL_MINES` 0).
- **Mine blast (1.7.19, 1.7.20).** Explosion 72 and its damage row 407 (the MD-I4 mine's own): full damage within 2.5 m
  (1.2), out to 6 m (4), 450 standard and durable (300), AP 4 (3). Since 1.7.20 only in missions with an Incinerator: the
  first spawn of the weapon or its deployer switches it on, mission end puts the game's values back. An MD-I4 stratagem
  in the same mission shares the rows, so its mines are buffed too.
- **The Incinerator's own mine (1.7.21-1.7.35).** `giblett/incinerator/mine`: the MD-I4 mine with a half-size model
  (hellforge-data.json), its unit named as the entity: the deployer spawns the unit its Thrower +0x0 names (the mine's
  behaviour stays the MD-I4's). Thrower +0x0 is written at ENTITIES_READY (the stats loader refuses a mod's entity). The
  MD-I4 stratagem keeps the game's mine. Trigger range: not found. Enlarging either physics sphere (0.34 m, 0.24 m; even
  to 0.75 m, or raised off the ground) makes the mine vanish half a second after landing (as it arms); Explosive +0x20
  (0.5) at 5 changed nothing. The mine keeps its trigger; the 6 m blast covers near misses.
- **Tilted launch.** Neither the tube (Mine Facing test) nor the head (1.7.15, undone in 1.7.16) sets a thrown mine's
  starting tilt: it always leaves flat. 1.7.16 spins it instead (`INCINERATOR_MINE_SPIN` 2.6: no visible tilt;
  1.7.17: 150). Rotating was abandoned in 1.7.18: the spin is the game's own (0).
- **Spin (1.7.14).** A thrown mine flies as it spawns, flat like a frisbee: its Throwable spin X (`INCINERATOR_MINE_SPIN`)
  turns it end over end in flight. A mine turned in its own model (Small Incendiary Mines 1.1.0) flew facing away but
  lay on its edge once landed: the game sets a landed mine's up to the ground's. Every MD-I4 mine spins.
- **Lower (1.7.10).** The first tube sat 1.6 m above the deployer's origin (the muzzle): the copy also lowers the front
  arm 1.7 m (1.7.13; 1.7.10: 1.5 m, which still left it above the barrel), so the mine leaves from the barrel.
- **Two modes.** The game's programmable-ammunition menu (as the GL-15 Evictor Ammo Swap uses it). Option 0 fires the
  weapon's round and entity, option 1 its function round and function entity (+0x248, the W.A.S.P.'s second missile);
  an empty function entity falls back to option 0's (1.7.0: both options laid mines). So option 0 is the fire round, a
  GL-28 grenade copy bursting as the G-13 Incendiary Impact (explosion 69), and option 1 the mines. The game has no
  "MINE" ammunition text: the mines borrow its "INCENDIARY", the grenades its "FLAMES", both with the flame icon.
- **No arcs.** No muzzle flash, and no arc round (222) in either mode.
- **1.7.2.** Option 0 now loads the fire round: the game re-arms it from the weapon's WeaponRounds record (1.7.1 fired
  the GL-52's arc round). Option 1's icon is the incendiary-mine symbol (`images/ammo_mine.png`). 1.7.2 halved the
  MD-I4 mine's model-record scale: a thrown mine does not use it (no change in game), so 1.7.3 leaves it at 1. Option 1's
  icon is drawn at 150 of 256 pixels (1.7.2's filled the frame); 1.7.7 draws it hard-edged (alpha 0 or 255 only) and 4 px thinner: the HUD shows any pixel not fully clear as solid, so soft edges, outlines and a distance field (1.7.2-1.7.6) all came out fattened. 1.7.9 follows the game's own flame ammunition icon (A7522D189E489FFD, copied through HellForge's data builder): an opaque 256 x 256 BC1 texture whose red and green hold the symbol and whose blue holds it grown by 4 px (its dark rim), the alpha unused. 1.7.2-1.7.8 put the shape in the alpha of a white picture, so the HUD read the wrong channels. `images/ammo_mine.png` is built that way and published raw. The stratagem icon (`images/incinerator.png`) is the 1.7.8 artwork, drawn at 86% of its frame. Menu labels (1.7.6): the game's own words, from its weapon
  text table (Text Dump tool): IMPACT for the grenades and DEPLOY for the mines (the game has no "MINE"; CALTROPS, PAYLOAD,
  STICKY and DETONATE also fit; labels past 9 letters are cut off).

### Log lines (`logs/sessions/<session>/mod-giblett.beelzebub-pack.log`)

- `GL-I4 Incinerator 1.6.0: stratagem ..., fire round ..., mine round ...` at load; `GL-I4: its mine deployer: 14 of 14
  settings in place` once the entity data is in.
- At mission start: what it lays and fires, whether its ammunition menu is on, and whether the fire round bursts as the
  G-13's fire yet.

### Not tested yet

1.7.0: the menu appeared but did not change the shot, and the mine option had no text or icon. 1.7.1 (above) is
untested. The mines (aim, silence,
no collision) are as tested in the Mine Launcher test 0.12.1.

## B/TX-80 Sanitiser

| | |
|---|---|
| Code | DDRDUD (↓ ↓ → ↓ ↑ ↓) |
| Cooldown | the Cremator's (480 s) |

- The B/FLAM-80 Cremator spraying the TX-41 Sterilizer's gas: 6 damage per hit (6 durable), AP 5, gas and gas confusion 0.75 per hit (the Sterilizer's 0.5), and Acid Storm (armour one level lower), no ground fire.
- Acid Storm lingers 10 s after the last hit (the game's 1 s) from the first Sanitiser down in a mission until it ends. The status is the game's own, so every Acid Storm (the acid rain weather's, the Gas Sentry's) lingers as long meanwhile.
- The weapon and its backpack in the Sterilizer's colours: the Cremator's red is gas yellow #B9AE3F and its grey zone 1 dark green-grey #363834; the backpack is named "B/TX-80 Sanitiser Backpack".
- Its own weapon, backpack, rack, spray record and damage: the vanilla Cremator is untouched and can be in the same loadout.

### What changed from the HD2Runtime version

- The HD2Runtime Sanitiser (0.2.3) turned the vanilla Cremator into it for the mission and blocked the Cremator for the lobby. Here the Sanitiser is a Cremator copy with a spray record of its own (the Sterilizer's, the Cremator's nozzle, its own damage), written once per data load over the Cremator's exact bytes.
- The Acid Storm linger is a HellForge live edit of the status row, made only while it holds the game's 1 s and undone at mission end.

### Log lines (`logs/sessions/<session>/mod-giblett.beelzebub-pack.log`)

- `B/TX-80 spray: the Sanitiser sprays the Sterilizer's gas (damage ...)`
- `B/TX-80 damage ...: 6 per hit (6 durable), AP 5/5/5/0, statuses 43 0.75, 45 0.75, 55 1.00`
- `B/TX-80 acid: Acid Storm lingers 10 s after the last hit` and, at mission end, `... lasts the game's 1 s again`

### Not tested yet

- Built offline with HellForge's pinned Zig 0.17.0 and its flags; not run in game. The colour data was checked against your game's Cremator files (the Sanitiser dump), but HellForge builds it from your game copy at the next session.

## A/FLK-28 Flak Sentry

| | |
|---|---|
| Code | DURDUD (↓ ↑ → ↓ ↑ ↓) |
| Cooldown | 150 s |

- The A/MG-43 Machine Gun Sentry firing the EXO-55 Breakthrough's flak round: 40 pellets a shot, 20 damage (10 durable), AP 5, stagger 30.
- 120 rpm, 50 rounds, 250 mrad cone, engages within 20 m, the Breakthrough's flak cannon sound, sand body (zones 1 and 4).

### What changed from the HD2Runtime version

- Its own sentry, round and damage row: nothing is matched in flight or switched on a shared record, so a vanilla Machine Gun Sentry or a Breakthrough in the same mission is unchanged.
- The rate is the sentry's own record (no shot gating); the range is its own (no landing window).

### Log lines (`logs/sessions/<session>/mod-giblett.beelzebub-pack.log`)

- `round 360: 40 pellets of damage ... (20 standard, 10 durable, AP 5/5/5/..., stagger 30)`
- `mission: the Flak Sentry fires round ... (the flak round) at 120 rpm, 50 rounds ...`
- `Flak Sentry N is down`

## A/TX-40 Gas Sentry

| | |
|---|---|
| Code | DURDUL (↓ ↑ → ↓ ↑ ←) |
| Cooldown | 100 s |

- The A/FLAM-40 Flame Sentry spraying the TX-41 Sterilizer's gas: 15 per hit (AP 5), gas, gas confusion and Acid Storm; a G-4 gas cloud when destroyed; khaki body.

### What changed from the HD2Runtime version

- The spray is the sentry's own SprayWeaponComponentData record, so it is permanently gas and a vanilla Flame Sentry beside it always sprays fire: no switching between bursts.
- 1.10.17: it ends in the G-4 gas cloud, not the Flame Sentry's fire. 1.10.16 and before set an Explosive component the Flame Sentry does not have, so the fire blast stayed; now the blast (Turret_Destroyed_Flame, explosion 190) is changed where the sentry's own records name it.

### Log lines (`logs/sessions/<session>/mod-giblett.beelzebub-pack.log`)

- `spray: the Gas Sentry sprays the Sterilizer's gas (damage ...)`
- `damage ...: 15 per hit ..., statuses 43 0.50, 45 0.50, 55 1.00`
- `death: <component> +0x.. named the Flame Sentry's fire blast (190): now the G-4 gas cloud (177)` (1.10.17)

### Not ported / limits

- The fuel canister and the tube under the barrel are gas yellow (1.0.3): the Gas Sentry's body material names its own 256 px copy of the warning-label sheet with those banners recoloured. Labels on its body are softer than the game's 2048 px sheet.

## A/FM-17 Flame Mortar Sentry

| | |
|---|---|
| Code | DURUU (↓ ↑ → ↑ ↑) |
| Cooldown | 180 s |

- The A/GM-17 Gas Mortar Sentry firing incendiary shells: each bursts as the G-13 Incendiary Impact's detonation.
- 24 shells at 120 a minute, dark red and orange body. The Gas Mortar has no model of its own (it uses the A/M-12's), so 1.0.2 recolours a copy of its khaki body material and points the Flame Mortar's own unit record at it (`colour:` log lines). 1.0.0 tried a model copy under the Gas Mortar's id, which does not exist, and the pack's data could not be built.

### What changed from the HD2Runtime version

- Its own shell type with the G-13 detonation as its impact explosion: no shell is matched in flight, so a vanilla Gas Mortar nearby always keeps its gas.

### Log lines (`logs/sessions/<session>/mod-giblett.beelzebub-pack.log`)

- `mission: the Flame Mortar fires shell ... (its fire shell)`

**1.4.1 crash fix.** 1.4.0 painted each Flame Mortar with a colour table made at run time (the engine's render buffer
API) and bound that one object to every Flame Mortar of the session. When a sentry was destroyed the game freed it with
the sentry's materials, the next Flame Mortars were bound to the freed object, and the game crashed in the renderer
(reported 2026-10-24: RAM climbing, then `c0000005` at `helldivers2.exe+0xd3e4ac` 30-60 s after a Flame Mortar was
recoloured). Now each Flame Mortar is bound to the pack's data-built table (`giblett/flame_mortar_sentry/models/body/lut`),
which the game loads and owns like the vanilla khaki one; nothing is made at run time.
- `mission: shell ... bursts as explosion 69 (the G-13's fire)`

### Not ported / limits

- The blast is the G-13's own 150, not 100: explosions are shared rows. FLAME_SHARED_BLAST 1 in the source sets 100 for the session (every G-13 too).

## A/AM-12 Airburst Mortar Sentry

| | |
|---|---|
| Code | DURUR (↓ ↑ → ↑ →) |
| Cooldown | 180 s |

- The A/M-12 Mortar Sentry whose shells burst about 10 m above the ground as the W.A.S.P. Launcher's cluster burst; a shell that hits something first explodes as a normal A/M-12 shell.
- 28 shells, amber body.

### What changed from the HD2Runtime version

- Its own shell type carries the W.A.S.P. burst as data; the fuse follows only shells of that type (no matching by distance), so a vanilla Mortar Sentry nearby is never touched.
- The fuse checks the 60 projectile-pool code pins first; on another game build it stays off and the shells impact.

### Log lines (`logs/sessions/<session>/mod-giblett.beelzebub-pack.log`)

- `fuse: the projectile pool's 60 code pins hold on this game.dll`
- `fuse: the written lifetime counts down`
- `shell #1 fuse 2.10 s: ... / shell #1 burst 10.4 m above the ground estimate`
- `fuse: mission over: N shells fired, N burst in the air, N hit something first`

### Not ported / limits

- The burst deals the W.A.S.P.'s own 600 / 600 (its damage row is shared with every W.A.S.P.).
- The ground under a shell is an earlier impact nearby, else the launch height (the enemy-height estimate read HD2Runtime's enemy tables). On lower ground than the sentry the burst is higher.

## Orbital Glassing Beam (moved out in 1.13.0)

While it is in development the Orbital Glassing Beam is its own mod, **Orbital Glassing Beam (dev)** (id
`giblett.orbital-glassing-beam`), with its own README and log. It will be merged back into the pack when it is done.

## Game-thread hook chain (1.8.5)

In 1.8.4 the own per-frame hook (when HellForge's game-thread slots are all taken) still never ran on some setups: the caller check walked the stack frames, which stops at HellForge's hook chain, and on some setups only the hooked function's second caller (game.dll+0x13F8938) reaches it. It now searches the stack memory for the game's call, and runs from the second caller when the frame update has not called for 250 ms: once per frame either way.

## Game-thread hook chain (1.8.4)

With HellForge's game-thread slots all taken and other mods hooking the same per-frame update, the pack's per-frame code
never ran: HellForge's hook chain calls the hook from its own code, so the check for the frame update's call failed. It
now finds the frame update further up the stack, and logs once whether the per-frame code runs.

## Game-thread slots (1.8.3)

HellForge gives all mods together 16 game-thread callbacks. The pack used to take six (one each for the Airburst
Mortar Sentry, the Flame Mortar colour, the Orbital Arc Barrage, the FLK-28's menu rows, the Orbital Plasma Barrage and
the ARC-11); with a large mod list the 16 ran out and other mods (or some of these features) did not start. They now
share one slot (`src/hf_frame.h`). If HellForge has none left, the pack runs them from its own hook on the game's
per-frame update (game.dll+0x13270B0, the same update HellForge's callbacks run from) and says so in its log.

## Tuning

Each stratagem's `#define`s are at the top of its file in `src/` (one file per stratagem; `beelzebub.c` registers the
heading). HellForge rebuilds the pack at the next session. The `..._COLOURED` defines keep the vanilla colours.

**If HellForge reports that the pack's data cannot be built**, it names the resource: a sentry's model ids in its colour
block of `hellforge-data.json` do not match your game. Delete that block (the patch whose archive is the sentry's
package) and set that sentry's `..._COLOURED` to 0; the rest of the pack loads as before.

Every player in a co-op session needs the same mods (HellForge checks the modlist before a join).

## Credits

HellForge and HD2Runtime by SkyeShade (the projectile pool research the Airburst fuse uses); the incendiary Gatling
sequence and call-in package list by Reckoning Gatling.

## EXO-51P Prism (1.8.0)

| | |
|---|---|
| Code | LDRURLD (← ↓ → ↑ → ← ↓) |
| Base | EXO-51 Lumberer |

- **Left arm:** a custom laser-cannon model firing the real LAS-98 beam from its barrel. A battery of 67.5 s of beam (the
  Patriot minigun's 1350 rounds at 1200 RPM), no cooldown, no overheat alarm. While you are in the Prism the beam deals
  the minigun's 1800 / 460 durable a second (client-side, put back when you leave).
- **Right arm:** a custom 2.2x Quasar model with the real LAS-99 charge-up at its barrel, 20 shots a suit, a 10 s
  cooldown (1.8.2; the LAS-99's is 15 s): with the 3.03 s charge, a 2000-damage shot every 13 s, 153 DPS.
- **HUD:** the laser bar shows the battery left (counting down); the Quasar bar fills when ready to fire and its number
  is the shots left. Both bars use the pack's battery and cell icons (`data/007e093ca718ca1a.patch_0`: materials of the
  pack's own in the mech HUD's texture slot, `0x5F8113D2`; HellForge's icon materials use `0x3461FF0D`, which the mech
  HUD finds but draws as nothing).
- **Settings:** `mods\prism-exosuit.ini` (left, right, beam_damage, battery_seconds, quasar_shots, quasar_cooldown, hud_numbers, hud_icon, block_ads).
- **No ADS (1.9.5, 1.9.6):** aiming down sights in the Prism moved the Quasar arm onto the Helldiver and broke the suit
  (after that, every ADS pulled the arm back to you), so the ADS mouse button does nothing while you are in the Prism
  (`block_ads`: middle by default; right, x1, x2 or none). 1.9.5's low-level mouse hook did not stop it (the game reads
  raw input); 1.9.6 takes the button out of the game's own input reads (GetRawInputData, GetRawInputBuffer,
  GetAsyncKeyState, GetKeyState) while you are in the Prism. Controller ADS is not covered.
- Source: `src/prism_exosuit.c`; models `data/9ba626afa44a3aa3.patch_0` (left arm) and `.patch_1` (right arm).


## TD-330 Hyperion (1.8.6)

| | |
|---|---|
| Code | LDURRUL (← ↓ ↑ → → ↑ ←) |
| Tank | a TD-220 Bastion copy wearing giblett's rail barrel (built from the PLAS-39 Accelerator Rifle's model) |
| Main gun | full-auto rail shots at 90 RPM: a copy of the RS-422 Railgun's round (AP 5), 2000 / 467 durable a shot (the Maelstrom's DPS); 23 a magazine, 4 spares; the RS-422's firing sound |
| Second gun | PLAS-1 Scorcher bolts from the rail barrel's mouth at 500 RPM, 80 / 0 at AP 4 plus the Scorcher's blast; 1700 bolts; the PLAS-39's bolt and flash |
| HUD | the slug and the comet beside the gunner's bars |
| Ownership | in your loadout only when your synced account (Profile > Account sync) owns the PLAS-39's warbond (its token, as HellForge checks a warbond); the log's `hyperion owner` line says what it found |

Armored Overhaul's turret settings (traverse, elevation, 360 turrets) are mirrored from the Bastion's gun. A player
without the warbond still sees and plays alongside a friend's Hyperion; only their own loadout leaves it out.

## EXO-51P Prism: power (1.8.6)

`prism_mode` in `mods\beelzebubs-strat-pack.ini`, and the "Prism: power" row of the pack's MODS entry:

- `BATTERY` (default): one battery a suit: the laser cannon never cools and its bar is the charge left; the Quasar has 20 shots.
- `HEATSINK`: heatsinks instead of a battery, and no Quasar shot limit. The laser cannon has the LAS-98's own heat, cooling, overheat lock and warnings (an
  exosuit cannot reload, so the mod changes the heatsink by itself 2.5 s after an overheat: the fitted heatsink and one spare a Prism, the bar showing spares left (1 / 1, then 0 / 1); after the second overheat the arm is spent until a new Prism); the Quasar keeps its cooldown.

Applies to the next Prism called in. Each player's own setting applies to their own Prism.

## TD-115 Cerberus (1.9.1)

Code ◀▼▲▶▶▲▶ (LDURRUR). A TD-110 Maelstrom copy wearing giblett's twin laser cannon barrel (the laser-tank mod 0.6.9,
merged in; delete laser-tank-*.zip). As the gunner, left click fires the left laser and right click the right one, each
with its own heat: 3 s of beam to overheat, then 3 s with no fire while it changes its heatsink (2 spares, so 3 heats a
laser; the HUD number beside each bar is the heatsinks left, 0 when that laser is spent, until a new tank). The middle
mouse button raises an EMS field around the tank instead of the smoke screen. The Maelstrom's missile pods are taken off.
Its HUD icons are the Prism's battery. Nothing vanilla is changed: guns, launcher, shell and tank are all copies.

1.10.11: without Armored Overhaul the gunner's camera faced backwards on getting in: the laser guns' turret arc (the game's 20 degrees each side, moved round 180 for the barrel) kept the camera behind; a limited arc is now a full turn, as Armored Overhaul's full-turn turret already was. The driver's left click (the EMS launcher it holds) crashed the game seconds later: the press went nowhere; it now fires the launcher, whose rounds are EMS shells, and raises the field.

1.10.12: the 1.10.11 camera change is undone (the camera stayed backwards and the barrel turned round into the hull). The real limit was the game's gunner view preset (20 degrees each side of the gun's own forward, which on the laser guns is turned round). While you gunner a Cerberus that view's yaw is opened to a full turn, and put back when you get out; with Armored Overhaul's full-turn tank option it is already open and is left alone.

1.10.13: without Armored Overhaul the guns followed the aim only when looking backwards (their 20-degree arc, moved round for the turned barrel, went past the turret's -180..180 range). The guns now turn freely like Armored Overhaul's, kept within gun_arc degrees of the front (laser-tank.ini; 180 for no limit) so they don't swing into the hull.

1.10.14: the guns came down turned off to the side (their starting yaw was held at the arc's edge before it was set to the front): they now start facing forward. The guns' arc is 45 degrees each side of the front by default (gun_arc in laser-tank.ini, 5 to 180).

1.10.15: the guns' arc is the Maelstrom gun's own by default (gun_arc = 0; any other value, 5 to 180, overrides it). On getting into the gunner seat the view is turned round to face the front (the game starts it along the gun's own forward, which on the laser guns is behind): the mod turns it with small mouse moves for up to three seconds (turn_view = 0 in laser-tank.ini turns this off).

1.10.16: the gunner view sits further back (view_back in laser-tank.ini, metres added to the view's distances, default 4; 0 for the game's). The turn to the front on getting in no longer swings left and right (it works out the turn once and makes it in a few moves). The guns aim down to 20 degrees (gun_down, default 20; the game's are 3).

1.10.17: the gunner's EMS press is passed on to the launcher, as the driver's has been since 1.10.11. The pack used to take that press out and raise the field by itself, and a player's game crashed a few seconds after a gunner's EMS (helldivers2.exe+0xd3e4ac, the same place the driver's did before 1.10.11).

1.13.2: the pickup test build is removed (the "pickup diag:" log lines are gone): support weapons from a broken hellpod can be picked up again since HellForge fixed it (0.5 nightly, 16 Nov).
1.13.1: test build for support weapons from a broken hellpod that cannot be picked up: each support weapon, backpack and rack is compared with its vanilla base at load ("pickup diag:" lines in the log; nothing changed).
1.13.0: the Orbital Glassing Beam is out of the pack while in development: it is its own mod (Orbital Glassing Beam (dev) 0.5.0, the 1.12.6 build), to be merged back when done. The pack has fourteen stratagems.
1.12.6: the Glassing Beam's four beams come from activating its beacon four times (1.12.5's four payload copies still made one beam, which walked 22 m off to the side); test build: the log names each extra activation and each beam's lane.
1.12.5: the Glassing Beam is back to 1.12.1's (area and impact x8, the 1.12.2-1.12.4 width experiments removed) and drops four beams per call, side by side 15 m apart across its path, walking forward together (test build: the log names each beam's lane).
1.12.4: the Glassing Beam fires a widened copy of the Orbital Laser's beam row (26: 1000 m, damage 539, named by its record's +0x1F8): radius 4 m and its two width values x8 (test build: the log says what changed). Its look units are found without UnitWorldPose, which HellForge 0.5's loader does not map (1.12.3 stopped there).

1.12.3: the Glassing Beam's look units are looked for from the game's loading on (1.12.2 asked for HellForge's unit functions too early and got none). A research step logs copies of beam rows 26 and 18 (the numbers the Orbital Laser's record names), to find what draws its beam.

1.12.2: the Orbital Glassing Beam's look: 1.12.1's wider pose did not change it (that effect is particles, which keep their size). Units the game spawns with the beam (within 4 m of its point in its first 3 s) are now widened 8x across the ground with HellForge's unit scale (HellForge 0.5); the log names each one, and says so when none spawn (then the look is particles only).

1.12.1: the TD-115 Cerberus's heatsinks cool from full in 6 s (16 in 1.12.0), overheated or not. The Orbital Glassing Beam is 8x wider (3x in 1.11) and only wider: its height is the Orbital Laser's, where 1.11 scaled it 3x all round; its area radius is 8x the Orbital Laser's to match. Each beam's log line at its end says how many hits it dealt and how far from its point the farthest landed.

1.12.0: the TD-115 Cerberus's heatsinks hold twice the heat: 6 s of beam a heatsink (3 before), 16 s to cool from full. On HellForge 0.5 (the nightly) each Cerberus beam deals 2250 / 525 durable a second at AP 4, about 75% of the Maelstrom gun's 3000 / 700, on a beam and damage row of the tank's own (editable in F8); the EXO-51P Prism's beam arm likewise fires its own beam with its own row (beam_damage / beam_durable_damage, 1800 / 460), so it no longer changes the LAS-98's shared damage while you pilot it (beam_damage_mode is only used on HellForge 0.4). Every blast of the pack's own is a HellForge explosion type (add_explosion), so the Explosives Library is no longer needed on the nightly. The TD-330 Hyperion's ownership check reads the session's own profile, asks for a sync HellForge 0.5 honours (synced with 0.5, at most 14 days old), and in HellForge's Linux sandbox says to turn off Settings > Sandbox instead of "no synced account".

1.11.1: the Glassing Beam walks: its direction is from the thrower's camera to the beacon when the beacon activates (1.11.0 asked for the thrower's position, which the game does not have for a player, so the beam stayed put). Its area radius is written (1.11.0 read the Laser's record wrongly and skipped it). It walks on from where the game puts the beam. The log says when its effect is scaled.

1.11.0: the Orbital Glassing Beam (test build): an Orbital Laser copy that does not seek targets and walks forward from its beacon, with a 3x area and look (its section above).

1.10.18: a player's own fire on a Prism (a Cerberus laser, a grenade, anyone's) no longer reaches it: a player's game crashed 0.1 s after a Cerberus laser hit a Prism walker (game.dll+0x922182, the walker's health zone of the hit part: none). The Cerberus's damage boost forgets the last mission's guns at each mission start (it had boosted that hit as its own).

1.9.2: the Cerberus's beams deal 1.85x the LAS-98's damage (DAMAGE_SCALE in laser_tank.c), so both lasers on a Bile
Titan's head kill it in about 3 s.

1.9.3: the Prism defaults to heatsink mode (prism_mode = HEATSINK); a saved choice still wins.
1.9.4: every raw patch in `data/` ships all three files (patch, `.gpu_resources`, `.stream`; the missing `.stream` files are empty), as mod managers write them: a shared Lua loader that walks a bundle's patches by their files can then reach the mods after this pack's (Helldiver Gore OFF reported broken since 1.8).
1.9.5: no ADS in the Prism: the ADS mouse button (middle by default, `block_ads` in prism-exosuit.ini) does nothing while you are in it (ADS during the Quasar charge moved the arm onto the Helldiver).
1.9.6: the ADS block works on the game's own input reads (raw input) instead of a low-level mouse hook, which the game never saw.
1.9.7: research build: blocking the button did not stop ADS from handing the Quasar arm to the Helldiver (the presses were taken out, the arm still came off), so the log compares five handheld weapons with every exosuit arm over all components (`ads hunt:` lines) to find what lets a weapon be aimed down sights. Nothing is changed by it.
1.9.8: the hunt found three things only handheld weapons have: the scope block in WeaponData (+0x1D4..+0x1EF, already removed from both arms), Unit +0x84 (0x0246; every exosuit arm has 0) and a LoadoutEntry record. The Quasar arm loses the last two (`ads_fix` in prism-exosuit.ini: 1 Unit, 2 LoadoutEntry, 3 both, the default; 0 off). The research code is gone.
1.9.9: 1.9.8 could not clear the LoadoutEntry (the arm shared the LAS-99's record); the arm's definition now sets its traits, which gives it a record of its own to clear. Unit +0x84 alone did not stop ADS taking the arm.
1.9.10: 1.9.9 put the new LoadoutEntry setting in the middle of the Quasar arm's list, which the settings fill by position: the shot's type went into the cooldown's slot, the arm was refused and the Prism left the menu. The setting is now last.
1.9.11: TEST build: HellForge will not give the Quasar arm a LoadoutEntry of its own, so `ads_fix` 4 (on by default here, 7) clears the one it shares with the handheld LAS-99, to learn whether that record is what lets ADS take the arm. The handheld Quasar Cannon may misbehave while it is on.
1.9.12: the shared LoadoutEntry made no difference, so the test is off (`ads_fix` 1, the Unit value, is all that stays). The ADS block now also takes the button out of the game's window messages (PeekMessage / GetMessage), which raw input sends alongside: the presses taken out of raw input still reached the game.


## TD-35 Target Designator (1.10.0 - 1.10.9; moved out in 1.10.10)

The Target Designator was built here from 1.10.0 to 1.10.9 and now has a mod of its own (`giblett.target-designator`) while it is worked out. 1.10.10 is 1.9.12 again, plus nothing else.
