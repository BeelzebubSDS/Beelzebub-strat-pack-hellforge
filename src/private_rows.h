/* private_rows.h (1.9.0): every hit and blast the pack's stratagems deal on rows of the pack's own, so the HellForge
 * in-game editor (F8) can show and change them, and no vanilla weapon's row is ever touched.
 *
 *   damage    PrDamage: a damage row of the pack's own (add_damage). Its base is the vanilla row the stratagem's editor
 *             page shows for it (the page then points that row at this one); its values are copied from a donor (the
 *             vanilla row the hit or blast really comes from) once the game's lists are in, then the stratagem's own
 *             tuning goes on top. So the defaults are the pack's numbers, and the editor's saved values come after.
 *   blast     PrBlast: an explosion of the pack's own, a copy of a vanilla one dealing a PrDamage row. HellForge cannot
 *             copy an explosion, so this needs the Explosives Library (hade.explosives-library 0.3.0 or later, ABI 1):
 *             it registers the copy on the game thread once the library is ready. Its radii are editable too (the
 *             library's own editor entries). Without the library a blast stays 0 and each stratagem keeps its 1.8.x
 *             behaviour (the vanilla explosion, and its live edits of the shared rows while it is active).
 *   links     PrLinkProjectile / PrLinkExplosive: where a blast goes once it is registered: a projectile row of the
 *             pack's own (its impact or expiry explosion) or an entity of the pack's own (its Explosive record). A
 *             projectile link waits until the row holds `expect` (the vanilla explosion HellForge writes once that
 *             explosion's package is loaded, so its effects are in), then writes the blast; it is checked again every
 *             second, so a reload of the game's data never leaves a vanilla explosion behind.
 *
 * Call PrDamage / PrBlast / PrLink* from hellforge_mod_init (each stratagem's Add*), then PrStart once, last. */
#pragma once
#include <stdint.h>
#include "hellforge_mod.h"

/* A stratagem's own values over the donor's (NULL: the donor's as they are). */
typedef void (*PrTune)(HfDamageInfo* d);

typedef struct PrDamageDef
{
    const char* name;          /* NAME "..." */
    uint32_t base;             /* add_damage's base: the row the stratagem's editor page shows for it (else the donor) */
    uint32_t donor_damage;     /* its values from this vanilla damage row ... */
    uint32_t donor_explosion;  /* ... or from this vanilla explosion's damage row ... */
    uint32_t donor_projectile; /* ... or from this vanilla projectile's direct hit (all 0: the base's own) */
    PrTune tune;
} PrDamageDef;

/* A damage row of the pack's own (def must be static); its id, or 0 (logged). */
uint32_t PrDamage(const HfApi* hf, HfMod* mod, const PrDamageDef* def);

/* An explosion of the pack's own: a copy of `explosion` dealing `damage` (PrDamage's), radii {inner, outer, shockwave}
 * or NULL for the donor's (a shockwave below the outer radius is raised to it). A handle (1..), or 0 (logged). */
int PrBlast(const char* name, uint32_t explosion, uint32_t damage, const float* radii);
/* Where the blast goes once registered: a projectile row of the pack's (impact, or expiry when expiry is 1), written
 * once it holds `expect` (0: whatever it holds); an entity of the pack's (its own ExplosiveComponentData record). */
void PrLinkProjectile(int blast, uint32_t type, int expiry, uint32_t expect);
void PrLinkExplosive(int blast, HfRef entity);

/* The blast's explosion type once the library registered it, else 0 (no library, or not yet). */
uint32_t PrBlastId(int blast);
/* `vanilla`, or the blast standing in for it once registered (for requests, and to recognise it in events). */
static inline uint32_t PrBlastOr(int blast, uint32_t vanilla) { uint32_t id = PrBlastId(blast); return id ? id : vanilla; }
/* 1 when the type is the blast's own or the vanilla one it copies. */
static inline int PrBlastIs(int blast, uint32_t type, uint32_t vanilla) { return type == vanilla || (type && type == PrBlastId(blast)); }

/* The library: 1 found and registering, 0 still looking, -1 not there (each stratagem keeps its 1.8.x behaviour). */
int PrLibrary(void);

/* After every stratagem is added: the donor copies at HF_EVENT_PROJECTILES_READY, the library and links each frame. */
void PrStart(const HfApi* hf, HfMod* mod);
