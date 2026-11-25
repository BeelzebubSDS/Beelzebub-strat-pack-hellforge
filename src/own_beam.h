/* own_beam.h (1.12.0): a beam of the pack's own for its laser vehicles (the TD-115 Cerberus's guns and the Prism's beam
 * arm), so their damage is a row of their own and never the LAS-98's shared one (DamageInfo 507: every LAS-98 beam,
 * the A/LAS-98 Laser Sentry's and the Automaton laser turret's).
 *
 *   beam     add_beam (SDK 17, HellForge 0.5): a copy of the A/LAS-98 Laser Sentry's beam row (BeamSettings 10, the
 *            row its record names; the stats schema's only laser row with a named consumer), at the LAS-98's 1000 m
 *            (the sentry's is 200), dealing the vehicle's own damage row.
 *   damage   PrDamage (private_rows.c): a copy of the LAS-98's row (350 / 200 a second, AP 4, its forces), with the
 *            vehicle's own standard and durable damage on top, so the HellForge editor (F8) shows and changes it.
 *   record   once the entities are ready, the weapon's own BeamWeaponComponentData +0x00 (the beam type it fires; the
 *            look and sounds after it stay as each vehicle sets them) names the new type.
 *
 * On a HellForge before SDK 17 nothing here happens and each vehicle keeps its 1.11 damage (the Cerberus's per-hit
 * scale, the Prism's live edit of row 507). */
#pragma once
#include <stdint.h>
#include <string.h>
#include "hellforge_mod.h"
#include "private_rows.h"

#define OWN_BEAM_BASE 10u            /* the A/LAS-98 Laser Sentry's beam row */
#define OWN_BEAM_LENGTH 1000.0f      /* metres, as the LAS-98's (its candidate rows 1, 11 and 25 are all 1000 m) */
#define OWN_BEAM_DONOR_DAMAGE 507u   /* the LAS-98's beam damage: AP 4 and its forces */

#if HF_MOD_SDK_VERSION >= 17
#define OWN_BEAM_SDK 1
#else
#define OWN_BEAM_SDK 0
#endif

/* A beam type of the pack's own dealing `damage` (a PrDamage row), or 0 (an older HellForge, or refused: logged). Call
 * from hellforge_mod_init. */
static inline uint32_t OwnBeamAdd(const HfApi* hf, HfMod* mod, const char* name, uint32_t damage)
{
#if OWN_BEAM_SDK
    if (!damage || hf->size < offsetof(HfApi, add_beam) + sizeof hf->add_beam || !hf->add_beam) return 0;
    HfBeam b = {sizeof b};
    b.base = OWN_BEAM_BASE;
    b.name = name;
    b.damage = damage;
    b.length = OWN_BEAM_LENGTH;
    uint32_t type = hf->add_beam(mod, &b);
    if (type) hf->log(mod, "own beam: %s is beam type %u (a copy of %u, %.0f m) dealing damage %u", name, type, OWN_BEAM_BASE,
        (double)OWN_BEAM_LENGTH, damage);
    else hf->log(mod, "own beam: %s was refused (%s): the old damage stays", name, hf->last_log(mod));
    return type;
#else
    (void)hf, (void)mod, (void)name, (void)damage;
    return 0;
#endif
}

/* Names `type` in the weapon's own BeamWeaponComponentData (+0x00). 1 done. */
static inline int OwnBeamSet(const HfApi* hf, HfMod* mod, const char* what, HfRef weapon, uint32_t type)
{
    if (!type) return 0;
    uint8_t* own = (uint8_t*)hf->record(mod, weapon, "BeamWeaponComponentData", 25480438u, 120);
    if (!own) { hf->log(mod, "ERROR: own beam: %s has no beam record of its own: it fires the LAS-98's", what); return 0; }
    uint32_t was;
    memcpy(&was, own, 4);
    memcpy(own, &type, 4);
    hf->log(mod, "own beam: %s fires beam type %u (was %u)", what, type, was);
    return 1;
}
