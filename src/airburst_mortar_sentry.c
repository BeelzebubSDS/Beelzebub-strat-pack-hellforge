/* A/AM-12 Airburst Mortar Sentry (HellForge SDK 8): the A/M-12 Mortar Sentry firing airburst shells. Each shell flies
 * its normal arc, then bursts about 10 m above the ground as the StA-X3 W.A.S.P. Launcher's cluster burst, throwing its
 * submunitions down onto whatever is below. A shell that hits something first explodes as a normal A/M-12 shell.
 *
 * A port of the HD2Runtime mod (AirburstMortarSentry 1.2.3). There, the sentry fired the vanilla A/M-12 shell, so every
 * frame the mod had to work out which shells in the game's projectile pool an Airburst Mortar had fired (by the entity
 * that fired them, else by where they started: a vanilla A/M-12 standing within a few metres could have its shells
 * taken), then change each one's expiry explosion and set its fuse. Here the Airburst Mortar fires a shell type of its
 * own:
 *
 *   shell     a copy of the A/M-12's shell (ProjectileType 346: its flight, look, direct hit and impact explosion) whose
 *             expiry explosion is the W.A.S.P. cluster burst (explosion 87), as game data. Every shell of that type
 *             carries the burst from the moment it is fired; a vanilla A/M-12's shells are a different type and are never
 *             looked at.
 *   fuse      every game update, the shells of that type the pool spawned since the last look are followed (the type
 *             array says which is which: no matching by distance). Once a shell is falling, its own remaining lifetime is
 *             set to the time it needs to fall to AIR_HEIGHT above the ground, corrected every frame; when it runs out
 *             the game expires the shell where it is, and the expiry explosion is the burst. Gravity is measured from the
 *             shell's own flight. The ground is where an earlier shell of this mod hit nearby (within 30 m of where this
 *             one will come down), else the height it was fired from. The pool's layout is HD2Runtime's (projectile_rows
 *             pool, research projectile-pool-F5FEE03DCFDB), and all of its 60 code pins are checked against game.dll
 *             before the first read: on any other build nothing is read or written and the shells simply impact.
 *   sentry    a copy of the A/M-12 with a record of its own in every component (own_all): it fires the shell (its
 *             magazine's pattern names it in every slot), 28 shells (the A/M-12: 36), and an amber body
 *             (hellforge-data.json).
 *   stratagem a copy of the A/M-12's delivering the new sentry, loading the W.A.S.P. Launcher's package (the burst's
 *             effects) for the mission.
 *
 * (1.9.0) With the Explosives Library the burst and the shell's impact are explosions of the pack's own (copies of the
 * W.A.S.P.'s burst 87 and the A/M-12's shell blast 360), each dealing a damage row of its own, and the shell's direct hit
 * is one too: the impact blast and the hit stand for the A/M-12's on the editor page (rows 379 and 32), the burst is in
 * the editor's own list. Their values start as the game's (the burst 600 / 600, not the HD2Runtime mod's 500 / 200: set
 * it there). A W.A.S.P. Launcher or an A/M-12 never changes. Without the library both are the game's explosions. Not ported: the
 * enemy-height ground estimate (it read the enemy tables through HD2Runtime); the impact memory and the launch height
 * stand in for it. The fuse is per machine: on a client the host's shells burst where the host's game says.
 *
 * Tuning: the AIR_* values below. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "beelzebub.h"
#include "private_rows.h"

#define AIR_HEIGHT 10.0f          /* metres above the ground the shell bursts */
#define AIR_AMMO 28u              /* shells (the A/M-12: 36) */
#define AIR_GROUND_MEMORY 30.0f   /* an earlier shell's impact this close (horizontally) to the landing point sets the ground */
#define AIR_LAUNCH_DROP 1.0f      /* metres from the shell's launch height down to the ground the sentry stands on */
#define AIR_LOG_FIRST 8           /* shells described in the log each mission */
#define AIR_COLOURED 1            /* 1: the amber body (hellforge-data.json); 0: the A/M-12's colours */
#define AIR_COOLDOWN 180.0f

#define MORTAR_SHELL HF_PROJECTILE_AM12_MORTAR_SENTRY  /* 346 */
#define WASP_BURST 87u                                 /* support_weapon/stax3_wasp_launcher/function_impact */
#define MORTAR_BLAST 360u                              /* the A/M-12 shell's impact */
#define WASP_BURST_DAMAGE 397u
#define NAME "giblett/airburst_mortar_sentry/"
#define MIN_FUSE 0.01f            /* a shell already below its burst height bursts at once */
#define REFUSE 0.004f             /* a fuse is rewritten when it is off by more than this (a quarter frame) */

/* The projectile system and its pool (HD2Runtime domains/projectile_rows.lua pool, game build F5FEE03DCFDB). */
#define PJ_SYSTEM_RVA 55037608u   /* game.dll: the ProjectileSystem pointer */
#define PO_ACTIVE 40u             /* u8 1 while in a mission */
#define PO_COUNTER 48u            /* u32 spawn counter */
#define PO_SLOTS 2048u
#define PO_FLAGS 8252u            /* u16 per slot, bit 1: in flight */
#define PO_TYPES 938048u          /* u32 per slot: its ProjectileType */
#define PO_FLIGHT 12352u          /* 112 bytes per slot */
#define PO_FLIGHT_STRIDE 112u
#define FL_POS 0u                 /* 3 x f32 */
#define FL_VEL 12u                /* 3 x f32, m/s */
#define FL_SPEED 44u
#define FL_DISTANCE 48u           /* path length since spawn */
#define FL_LIFETIME 52u           /* remaining lifetime; counted down while above 0 */
#define PO_HIT 315456u            /* 200 bytes per slot */
#define PO_HIT_STRIDE 200u
#define HIT_IMPACT_REQUESTED 185u /* u8: its impact explosion was requested */

typedef struct Pin { uint32_t rva; const char* hex; } Pin;
static const Pin kPins[] = {
    {0x13A9854, "80792800"}, {0x13A986A, "8b4130"}, {0x13A9885, "448be0"}, {0x13A9890, "8d5001"}, {0x13A989B, "4181e4ff070000"},
    {0x13A98F4, "895130"}, {0x13A991F, "41399c31c0d00400"}, {0x13A9937, "41399c31bcd00400"}, {0x13A9941, "448be2"},
    {0x13A9949, "4181e4ff070000"}, {0x13A9950, "895630"}, {0x13A9BB5, "42898ca640500e00"}, {0x13A9C34, "4c6bff70"},
    {0x13A9C49, "66428994663c200000"}, {0x13A9E30, "498b06"}, {0x13A9E3D, "f2410f11843740300000"}, {0x13A9E4D, "4189843748300000"},
    {0x13A9E55, "498b4608"}, {0x13A9E59, "f30f594008"}, {0x13A9E75, "f2410f1184374c300000"}, {0x13A9E7F, "4189843754300000"},
    {0x13AA0BB, "41899c3770300000"}, {0x13AA0C3, "f3410f11b4376c300000"}, {0x13AA13F, "f3410f118c3774300000"},
    {0x13AA4DF, "4b8d14e4"}, {0x13AA4EA, "418b4618"}, {0x13AA4EE, "8984964cb00300"}, {0x13AA603, "488dbe40d00400"},
    {0x13AA60A, "4869c0c8000000"}, {0x13AA646, "8b8890000000"}, {0x13AA64C, "894f7c"}, {0x13AA653, "8b889c000000"},
    {0x13AA659, "898f80000000"}, {0x13AA784, "418b461c"}, {0x13AA788, "894708"}, {0x13AA78B, "498b4620"}, {0x13AA78F, "488907"},
    {0x13AB11C, "450f57e4"}, {0x13AB120, "488bd9"}, {0x13AB250, "f684733c20000002"}, {0x13AB25E, "4c6bee70"},
    {0x13AB262, "488dbb40300000"}, {0x13AB80E, "f30f584f30"}, {0x13AB813, "f30f114f30"}, {0x13AB82D, "f30f104734"},
    {0x13AB832, "410f2fc4"}, {0x13AB836, "0f86f4020000"}, {0x13AB83C, "f3410f5cc7"}, {0x13AED1D, "418b4e7c"},
    {0x13AED9B, "c644242800"}, {0x13AEDA7, "e814190000"}, {0x13AEDB4, "418b467c"}, {0x13AEDC6, "41898680000000"},
    {0x13B070F, "80bc0ff9d0040000"}, {0x13B0736, "8bb40fbcd00400"}, {0x13B073D, "c6840ff9d0040001"},
    {0x13B09DC, "488b841f40d00400"}, {0x13B09E9, "8b841f48d00400"}, {0x13B09F8, "448b8c834cb00300"}, {0x13B0A00, "e87b000100"},
};

static const char kDescription[] = "An automated mortar whose shells burst above the target, raining cluster submunitions "
    "on everything below. Its fuses do not distinguish friend from foe.";

static HfSet sentrySet[40];
static HfEntityDef sentry = {
    .size = sizeof(HfEntityDef),
    .name = NAME "airburst_mortar_sentry",
    .base = HF_ENTITY_AM12_MORTAR_SENTRY,
#if AIR_COLOURED
    .unit = NAME "models/body",
#endif
    .set = sentrySet,
    .own_all = 1,
    .title = "Airburst Mortar Sentry",
    .designation = "A/AM-12",
    .description = kDescription,
};

typedef struct Shell
{
    int used, n, writes, counting;
    uint32_t slot;
    float launch_z, ground, last_vz, last_distance, wrote;
    float pos[3];
    const char* ground_from;
} Shell;
typedef struct Impact { float x, y, z; } Impact;

static struct
{
    HfRef sentry;
    uint32_t shellType, stratagemType;
    int state;                   /* 0 pins unchecked, 1 ready, -1 off */
    uintptr_t game;
    int inMission;
    uint32_t last;               /* the spawn counter at the last look */
    Shell shells[64];
    Impact impacts[32];
    int impactCount, impactNext;
    float gravity;               /* measured, m/s^2 */
    float rowGravity;            /* 9.81 x the row's gravity factor */
    int seen, said, countdownSaid, bursts, hits;
} A;

static int ReadAt(HfMod* mod, uintptr_t at, void* out, size_t size) { return HF_API(mod)->read(at, out, size) == 0; }

static int Hex(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }

/* Every pool pin against the loaded game.dll: 1, or 0 with the first mismatch logged. */
static int ProvePins(HfMod* mod)
{
    const HfApi* hf = HF_API(mod);
    size_t size = 0;
    A.game = hf->module_base("game.dll", &size);
    if (A.game == 0) { hf->log(mod, "fuse: game.dll is not loaded"); return 0; }
    for (size_t i = 0; i < sizeof kPins / sizeof kPins[0]; i++)
    {
        size_t len = strlen(kPins[i].hex) / 2;
        uint8_t want[16], got[16];
        for (size_t k = 0; k < len; k++) want[k] = (uint8_t)(Hex(kPins[i].hex[2 * k]) * 16 + Hex(kPins[i].hex[2 * k + 1]));
        if (kPins[i].rva + len > size || !ReadAt(mod, A.game + kPins[i].rva, got, len) || memcmp(want, got, len) != 0)
        {
            hf->log(mod, "fuse: off: the projectile pool is not the one this mod knows (pin at game.dll+%X); the shells impact "
                "as A/M-12 shells", kPins[i].rva);
            return 0;
        }
    }
    hf->log(mod, "fuse: the projectile pool's %u code pins hold on this game.dll", (unsigned)(sizeof kPins / sizeof kPins[0]));
    return 1;
}

static void Remember(float x, float y, float z)
{
    A.impacts[A.impactNext] = (Impact){x, y, z};
    A.impactNext = (A.impactNext + 1) % 32;
    if (A.impactCount < 32) A.impactCount++;
}

/* Seconds to fall from z (vertical speed vz, up positive) to target under gravity g; 0 when already below it. */
static float FallTime(float z, float vz, float g, float target)
{
    float dz = z - target;
    if (dz <= 0.0f) return 0.0f;
    return (vz + sqrtf(vz * vz + 2.0f * g * dz)) / g;
}

/* The ground under where the shell will come down: the nearest remembered impact within AIR_GROUND_MEMORY of the
 * predicted landing point, else the shell's launch ground. */
static float Ground(Shell* s, const float* p, const float* v, float g)
{
    float guess = s->launch_z - AIR_LAUNCH_DROP;
    float t = FallTime(p[2], v[2], g, guess);
    float x = p[0] + v[0] * t, y = p[1] + v[1] * t, best = AIR_GROUND_MEMORY * AIR_GROUND_MEMORY;
    int found = -1;
    for (int i = 0; i < A.impactCount; i++)
    {
        float dx = A.impacts[i].x - x, dy = A.impacts[i].y - y, d = dx * dx + dy * dy;
        if (d < best) { best = d; found = i; }
    }
    s->ground_from = found >= 0 ? "an earlier impact nearby" : "its launch height";
    return found >= 0 ? A.impacts[found].z : guess;
}

static void Finish(HfMod* mod, Shell* s, uintptr_t system, float lifetime)
{
    uint8_t requested = 0;
    ReadAt(mod, system + PO_HIT + s->slot * PO_HIT_STRIDE + HIT_IMPACT_REQUESTED, &requested, 1);
    if (requested)
    {
        A.hits++;
        Remember(s->pos[0], s->pos[1], s->pos[2]);
        if (s->n <= AIR_LOG_FIRST) HF_API(mod)->log(mod, "shell #%d hit something first, %.1f m above the ground estimate", s->n,
            (double)(s->pos[2] - s->ground));
    }
    else
    {
        A.bursts++;
        if (s->n <= AIR_LOG_FIRST) HF_API(mod)->log(mod, "shell #%d burst %.1f m above the ground estimate (%s; fuse written %d times)",
            s->n, (double)(s->pos[2] - s->ground), s->ground_from ? s->ground_from : "?", s->writes);
    }
    s->used = 0;
}

static void Tick(HfMod* mod, float dt, void* user)
{
    const HfApi* hf = HF_API(mod);
    if (A.state < 0) return;
    if (A.state == 0) { A.state = ProvePins(mod) ? 1 : -1; if (A.state < 0) return; }
    uint64_t system = 0;
    uint8_t active = 0;
    if (!ReadAt(mod, A.game + PJ_SYSTEM_RVA, &system, 8) || system < 0x10000 || !ReadAt(mod, (uintptr_t)system + PO_ACTIVE, &active, 1) || active != 1)
    {
        if (A.inMission)
        {
            hf->log(mod, "fuse: mission over: %d shells fired, %d burst in the air, %d hit something first", A.seen, A.bursts, A.hits);
            memset(A.shells, 0, sizeof A.shells);
            A.impactCount = A.impactNext = A.seen = A.bursts = A.hits = 0;
            A.inMission = 0;
        }
        return;
    }
    uint32_t counter = 0;
    if (!ReadAt(mod, (uintptr_t)system + PO_COUNTER, &counter, 4)) return;
    if (!A.inMission) { A.inMission = 1; A.last = counter; A.gravity = 0.0f; }

    /* the shells spawned since the last look: only this mod's own type */
    uint32_t fresh = counter - A.last;
    if (fresh > PO_SLOTS) fresh = 0;
    for (uint32_t k = 0; k < fresh; k++)
    {
        uint32_t slot = (A.last + k) % PO_SLOTS, type = 0;
        if (!ReadAt(mod, (uintptr_t)system + PO_TYPES + slot * 4, &type, 4) || type != A.shellType) continue;
        for (int i = 0; i < 64; i++)
            if (!A.shells[i].used)
            {
                A.shells[i] = (Shell){.used = 1, .n = ++A.seen, .slot = slot, .launch_z = NAN};
                break;
            }
    }
    A.last = counter;

    float g = A.gravity > 1.0f ? A.gravity : A.rowGravity;
    for (int i = 0; i < 64; i++)
    {
        Shell* s = &A.shells[i];
        if (!s->used) continue;
        uint16_t flags = 0;
        uint32_t type = 0;
        float f[14];
        uintptr_t flight = (uintptr_t)system + PO_FLIGHT + s->slot * PO_FLIGHT_STRIDE;
        if (!ReadAt(mod, (uintptr_t)system + PO_FLAGS + s->slot * 2, &flags, 2) || !ReadAt(mod, (uintptr_t)system + PO_TYPES + s->slot * 4, &type, 4)
            || !ReadAt(mod, flight, f, sizeof f)) { s->used = 0; continue; }
        float* p = &f[FL_POS / 4];
        float* v = &f[FL_VEL / 4];
        float distance = f[FL_DISTANCE / 4], lifetime = f[FL_LIFETIME / 4], speed = f[FL_SPEED / 4];
        if (type != A.shellType || distance < s->last_distance - 0.01f) { s->used = 0; continue; }   /* the slot was reused */
        if (!(flags & 2)) { Finish(mod, s, (uintptr_t)system, lifetime); continue; }                  /* it ended */
        memcpy(s->pos, p, sizeof s->pos);
        if (isnan(s->launch_z)) s->launch_z = p[2] - (speed > 0.1f ? v[2] / speed * distance : 0.0f);
        if (s->last_distance > 0.0f && dt > 0.001f)                                                   /* gravity from its own flight */
        {
            float m = (s->last_vz - v[2]) / dt;
            if (m > 2.0f && m < 40.0f) A.gravity = A.gravity > 1.0f ? A.gravity * 0.9f + m * 0.1f : m;
        }
        s->last_vz = v[2];
        s->last_distance = distance;
        if (s->writes > 0 && !s->counting && lifetime < s->wrote - 1e-4f)
        {
            s->counting = 1;
            if (!A.countdownSaid) { A.countdownSaid = 1; hf->log(mod, "fuse: the written lifetime counts down (%.3f -> %.3f s)", (double)s->wrote, (double)lifetime); }
        }
        if (v[2] >= 0.0f) continue;                                                                    /* still climbing */
        s->ground = Ground(s, p, v, g);
        float want = FallTime(p[2], v[2], g, s->ground + AIR_HEIGHT) - 0.5f * dt;
        if (want < MIN_FUSE) want = MIN_FUSE;
        if (fabsf(lifetime - want) > REFUSE)
        {
            if (hf->write(flight + FL_LIFETIME, &want, 4) != 0) { s->used = 0; continue; }
            if (s->writes++ == 0 && s->n <= AIR_LOG_FIRST)
                hf->log(mod, "shell #%d fuse %.2f s: %.1f m up, falling %.1f m/s, gravity %.1f, ground %.1f (%s)", s->n, (double)want,
                    (double)(p[2] - s->ground), (double)-v[2], (double)g, (double)s->ground, s->ground_from);
            s->wrote = want;
        }
    }
}

/* The shell's gravity factor, once the lists exist (the measured gravity takes over after a shell's first frames). */
static void Rows(HfMod* mod, HfEvent event, void* user)
{
    const HfProjectileSettings* row = (const HfProjectileSettings*)HF_API(mod)->projectile_row(A.shellType);
    float factor = row != NULL ? row->gravity : 1.0f;
    A.rowGravity = 9.81f * (factor > 0.05f && factor < 20.0f ? factor : 1.0f);
    if (row != NULL)
        HF_API(mod)->log(mod, "shell %u: impact %u, expiry %u (the W.A.S.P. burst once its package is in), lifetime %.1f s, gravity x%.2f",
            row->type, row->impact_explosion, row->expiry_explosion, (double)row->lifetime, (double)factor);
}

static void MissionStart(HfMod* mod, const HfEventInfo* event, void* user)
{
    const HfApi* hf = HF_API(mod);
    const HfProjectileWeapon* pw = hf_record(mod, A.sentry, HfProjectileWeapon);
    const HfWeaponMagazine* mag = hf_record(mod, A.sentry, HfWeaponMagazine);
    const HfProjectileSettings* row = (const HfProjectileSettings*)hf->projectile_row(A.shellType);
    if (pw != NULL && mag != NULL)
        hf->log(mod, "mission: the Airburst Mortar fires shell %u%s, %u shells", pw->projectile,
            pw->projectile == A.shellType ? " (its airburst shell)" : " (NOT its airburst shell)", mag->capacity);
    if (row != NULL)
        hf->log(mod, "mission: the shell's expiry explosion is %u%s", row->expiry_explosion,
            row->expiry_explosion == WASP_BURST ? " (the W.A.S.P. burst)" : row->expiry_explosion > 422u ? " (its own copy of the burst)" : " (NOT the burst yet)");
}

static const PrDamageDef kShellDamage = {NAME "shell_damage", 32u, .donor_projectile = MORTAR_SHELL};
static const PrDamageDef kImpactDamage = {NAME "impact_blast_damage", 379u, .donor_explosion = MORTAR_BLAST};
static const PrDamageDef kBurstDamage = {NAME "airburst_damage", WASP_BURST_DAMAGE, .donor_explosion = WASP_BURST};

int AddAirburstMortarSentry(const HfApi* hf, HfMod* mod)
{
    A.rowGravity = 9.81f;

    HfProjectile shell = {sizeof shell};
    shell.base = MORTAR_SHELL;
    shell.name = NAME "airburst_shell";
    shell.damage = PrDamage(hf, mod, &kShellDamage);   /* (1.9.0) its own direct hit */
    A.shellType = hf->add_projectile(mod, &shell);
    if (A.shellType == 0) return 1;
    if (hf_set(mod, A.shellType, ProjectileSettings, expiry_explosion, HF_U32(WASP_BURST)) != 0) return 1;
    /* (1.9.0) then the pack's own copies, once the library has registered them (private_rows.h) */
    PrLinkProjectile(PrBlast(NAME "airburst", WASP_BURST, PrDamage(hf, mod, &kBurstDamage), NULL), A.shellType, 1, WASP_BURST);
    PrLinkProjectile(PrBlast(NAME "impact_blast", MORTAR_BLAST, PrDamage(hf, mod, &kImpactDamage), NULL), A.shellType, 0, MORTAR_BLAST);

    int n = 0;
    sentrySet[n++] = (HfSet){HF_FIELD(ProjectileWeapon, projectile), HF_U32(A.shellType)};
    sentrySet[n++] = (HfSet){HF_FIELD(WeaponMagazine, capacity), HF_U32(AIR_AMMO)};
    sentrySet[n++] = (HfSet){HF_FIELD(WeaponMagazine, first_projectile), HF_U32(A.shellType)};
    for (int i = 0; i < 32; i++) sentrySet[n++] = (HfSet){HF_FIELD_AT(WeaponMagazine, pattern, i), HF_U32(A.shellType)};
    sentrySet[n] = (HfSet){0};
    A.sentry = hf->register_entity(mod, &sentry);
    if (!A.sentry) return 1;

    static uint64_t payload[2];
    payload[0] = A.sentry;
    payload[1] = SUPPORT_HELLPOD;
    HfStratagem s = {sizeof s};
    s.base = HF_STRATAGEM_AM12_MORTAR_SENTRY;
    s.name = NAME "airburst_mortar_sentry";
    s.title = "Airburst Mortar Sentry"; /* shown after its sentry's designation: A/AM-12 Airburst Mortar Sentry */
    s.description = kDescription;
    s.code = "DURUR";
    s.icon = NAME "icons/airburst_mortar_sentry";
    s.cooldown = AIR_COOLDOWN;
    s.payload = payload;
    s.payload_count = 2;
    s.loads_item = HF_ITEM_STAX3_W_A_S_P_LAUNCHER; /* the burst's effects */
    s.flags = HF_TRAIT_HELLPOD | HF_TRAIT_SENTRY | HF_TRAIT_EXPLOSIVE;
    A.stratagemType = AddPackStratagem(hf, mod, &s, 23);
    if (A.stratagemType == 0) return 1;

    hf->on(mod, HF_EVENT_PROJECTILES_READY, Rows, NULL);
    hf->subscribe(mod, HF_ON_MISSION_START, MissionStart, NULL, 0);
    if (!PackFrame(hf, mod, Tick, NULL))
        hf->log(mod, "fuse: the game thread could not be hooked: the shells impact as A/M-12 shells");
    hf->log(mod, "A/AM-12 Airburst Mortar Sentry 2.1.0: stratagem %u, shell %u", A.stratagemType, A.shellType);
    return 0;
}
