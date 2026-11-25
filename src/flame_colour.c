/* The Flame Mortar's dark red and orange body, painted on each sentry after it lands: the method of FlameMortarSentry
 * 1.1.0-1.3.1 (HD2Runtime), ported to C.
 *
 * The Gas Mortar's khaki is put on its model by the game while it runs, over whatever model its entity names, so it
 * cannot be changed in the game data alone. As before, each Flame Mortar that spawns gets its own copy of the khaki
 * colour table (23244937F4188A52, 23 x 8) with rows 1 (khaki -> dark red) and 2, 3, 4, 6 (yellow-green -> orange)
 * repainted, bound to that sentry's own materials only, through the engine calls Match Your Colors (CowboyBingus,
 * Vanilla Plus Megapack) documents: Unit meshes / materials, Material set_resource on the colour table slot, Mesh
 * commit, the render buffer API's textures. A vanilla Gas Mortar keeps the game's khaki.
 *
 * The sentry's engine unit comes from the game's health manager (entity -> record -> descriptor, HD2Runtime's
 * event_natives). Every engine function's address is checked against its expected one first, and the image sizes of
 * game.dll and the executable must be the pinned build's; any mismatch (another game build) leaves the sentry khaki
 * and says so once in the log. Nothing is written to game memory except through the engine's own calls.
 *
 * 1.4.1 (Flame Mortar 2.0.1): the red table bound is the data-built one (giblett/flame_mortar_sentry/models/body/lut,
 * hellforge-data.json), a texture resource the game loads with the Gas Mortar's package and owns like the khaki one.
 * 1.4.0 made a texture at run time through the render buffer API, kept it in a static and bound that one object to every
 * Flame Mortar: when a sentry was destroyed the game released its materials and that buffer with them, the next sentries
 * were bound to the freed object, and the renderer crashed reading it (two players' logs, 2026-10-24: c0000005 at
 * helldivers2.exe+0xd3e4ac under D3D12Core, 30-60 s after a Flame Mortar was recoloured). No render buffer is made now. */
#include <stdio.h>
#include <string.h>
#include "beelzebub.h"

#define LUT_SLOT 0x7E662968u
#define TEXTURE_TYPE 0xCD4238C6A0C69E32ull
#define KHAKI_LUT 0x23244937F4188A52ull
#define LUT_W 23
#define LUT_H 8

/* build F5FEE03DCFDB (game.dll 2E2C3B7C...) */
#define GAME_IMAGE 74727424u
#define EXE_IMAGE 60719104u
#define ENG_SCRIPT 0x3326308u          /* game.dll: the script API */
#define ENG_GET_API 0xA4E50u           /* exe: get_engine_api */
static const uint8_t kGetApiPrefix[] = {0x48, 0x83, 0xEC, 0x28, 0x83, 0xF9, 0x01, 0x0F, 0x85};
#define HEALTH_GLOBAL 53634696u        /* game.dll: the health manager */
#define HEALTH_HEADER 4112u

typedef uint8_t (*AliveFn)(uint32_t unit);
typedef uint32_t (*MeshesFn)(uint32_t unit);
typedef uint64_t (*MeshFn)(uint32_t unit, uint32_t index);
typedef uint32_t (*MaterialsFn)(uint64_t mesh);
typedef uint64_t (*MaterialFn)(uint64_t mesh, uint32_t index);
typedef void (*CommitFn)(uint64_t mesh);
typedef void (*SetResourceFn)(uint64_t material, uint32_t slot, uint64_t resource);
typedef uint64_t (*GetApiFn)(uint32_t id);
typedef uint32_t (*CreateFn)(uint32_t size, uint32_t validity, uint32_t view_type, const void* view, const void* data);
typedef void (*DestroyFn)(uint32_t handle);
typedef uint64_t (*ResourceFn)(uint32_t handle);
typedef uint8_t (*CanGetFn)(uint64_t type, uint64_t name);
typedef uint64_t (*GetFn)(uint64_t type, uint64_t name);

enum { T_UNIT, T_MESH, T_MATERIAL, T_BUFFERS, T_RESOURCES };
static const struct { int table; uint32_t offset, rva; } kFns[] = {
    {T_UNIT, 1824, 0x1FEEB0}, {T_UNIT, 424, 0x200CD0}, {T_UNIT, 440, 0x200D20},
    {T_MESH, 8, 0x344300}, {T_MESH, 24, 0x344350}, {T_MESH, 32, 0x344360},
    {T_MATERIAL, 128, 0x30F2B0},
    {T_BUFFERS, 0x60, 0x1C7CC0}, {T_BUFFERS, 0x78, 0x1C8670}, {T_BUFFERS, 0x70, 0x1C81A0},
    {T_RESOURCES, 0x30, 0xA0D30}, {T_RESOURCES, 0x40, 0xA0DF0}};
static const char* const kFnNames[] = {"alive", "meshes", "mesh", "materials", "material", "commit", "set_resource",
    "create", "resource", "destroy", "can_get", "get"};

static struct
{
    AliveFn alive; MeshesFn meshes; MeshFn mesh; MaterialsFn materials; MaterialFn material; CommitFn commit;
    SetResourceFn set_resource; CreateFn create; ResourceFn resource; DestroyFn destroy; CanGetFn can_get; GetFn get;
} E;
static int state;                      /* 0 not opened, 1 ready, -1 off */
static uintptr_t game;
static HfRef flameRef;
static uint64_t ourLut;                /* resource_hash of the data-built red table (a fallback) */
static struct { uint32_t entity; int tries, wait; } queue[32];
static int queued;

static int U64(const HfApi* hf, uintptr_t at, uint64_t* out) { return hf->read(at, out, 8) == 0; }

static const char* Open(const HfApi* hf)
{
    size_t gsize = 0, esize = 0;
    game = hf->module_base("game.dll", &gsize);
    uintptr_t exe = hf->module_base("helldivers2.exe", &esize);
    if (!game || !exe) return "modules not found";
    if (gsize != GAME_IMAGE || esize != EXE_IMAGE) return "another game build (image sizes)";
    uint8_t prefix[sizeof kGetApiPrefix];
    if (hf->read(exe + ENG_GET_API, prefix, sizeof prefix) != 0 || memcmp(prefix, kGetApiPrefix, sizeof prefix) != 0)
        return "get_engine_api changed (another game build)";
    uint64_t script = 0, tables[5] = {0};
    if (!U64(hf, game + ENG_SCRIPT, &script) || script < 0x10000) return "script API unavailable";
    if (!U64(hf, script + 24, &tables[T_UNIT]) || !U64(hf, script + 232, &tables[T_MESH]) || !U64(hf, script + 40, &tables[T_MATERIAL]))
        return "script API tables unreadable";
    GetApiFn getApi = (GetApiFn)(exe + ENG_GET_API);
    tables[T_BUFFERS] = getApi(26);
    tables[T_RESOURCES] = getApi(5);
    void* fns[12];
    for (size_t i = 0; i < sizeof kFns / sizeof kFns[0]; i++)
    {
        uint64_t at = 0;
        if (!tables[kFns[i].table] || !U64(hf, tables[kFns[i].table] + kFns[i].offset, &at) || at != exe + kFns[i].rva)
        {
            static char why[64];
            snprintf(why, sizeof why, "engine function changed: %s", kFnNames[i]);
            return why;
        }
        fns[i] = (void*)(uintptr_t)at;
    }
    E.alive = (AliveFn)fns[0]; E.meshes = (MeshesFn)fns[1]; E.mesh = (MeshFn)fns[2]; E.materials = (MaterialsFn)fns[3];
    E.material = (MaterialFn)fns[4]; E.commit = (CommitFn)fns[5]; E.set_resource = (SetResourceFn)fns[6];
    E.create = (CreateFn)fns[7]; E.resource = (ResourceFn)fns[8]; E.destroy = (DestroyFn)fns[9];
    E.can_get = (CanGetFn)fns[10]; E.get = (GetFn)fns[11];
    return NULL;
}

/* The engine unit of an entity, through the health manager's hash: 0 if it has no record (yet). */
static uint32_t UnitOf(const HfApi* hf, uint32_t entity)
{
    uint64_t manager = 0;
    uint8_t h[88];
    if (!U64(hf, game + HEALTH_GLOBAL, &manager) || manager < 0x10000 || hf->read(manager + HEALTH_HEADER, h, sizeof h) != 0) return 0;
    uint32_t capacity, live, hashCap, empty, mult;
    uint64_t buckets, descriptors;
    memcpy(&capacity, h + 0, 4); memcpy(&live, h + 16, 4); memcpy(&buckets, h + 32, 8); memcpy(&hashCap, h + 40, 4);
    memcpy(&empty, h + 44, 4); memcpy(&mult, h + 48, 4); memcpy(&descriptors, h + 56, 8);
    if (capacity == 0 || capacity > 4096 || live > capacity || hashCap == 0 || hashCap > 65536 || hashCap % 2 || !buckets || !descriptors)
        return 0;
    uint32_t start = entity * mult;
    for (uint32_t probe = 0; probe < hashCap; probe++)
    {
        uint32_t slot = (uint32_t)(((uint64_t)start + probe) % hashCap), kv[2];
        if (hf->read(buckets + (uint64_t)slot * 8, kv, 8) != 0) return 0;
        if (kv[0] == entity)
        {
            uint64_t d = 0;
            uint32_t desc[6];
            if (kv[1] >= live || !U64(hf, descriptors + (uint64_t)kv[1] * 8, &d) || d < 0x10000 || hf->read(d, desc, sizeof desc) != 0) return 0;
            return desc[2] == entity ? desc[3] : 0;   /* +8 entity, +12 unit */
        }
        if (kv[0] == empty) return 0;
    }
    return 0;
}

static uint64_t Texture(uint64_t name) { return E.can_get(TEXTURE_TYPE, name) ? E.get(TEXTURE_TYPE, name) : 0; }

/* The red table's texture object: the data-built one, looked up each time it is bound (the game owns it; nothing here
 * keeps a pointer to it between sentries). 0 while the Gas Mortar's package (which carries it) is not loaded. */
static uint64_t RedTable(HfMod* mod)
{
    (void)mod;
    return Texture(ourLut);
}

/* Binds the red table to every material of the unit whose table is the khaki one: the number bound, or -1. */
static int Paint(HfMod* mod, uint32_t unit, const char** why)
{
    const HfApi* hf = HF_API(mod);
    if (!E.alive(unit)) { *why = "unit not alive"; return -1; }
    uint64_t khaki = Texture(KHAKI_LUT);
    if (!khaki) { *why = "the Gas Mortar's colour table is not loaded"; return -1; }
    uint64_t red = RedTable(mod);
    if (!red) { *why = "the dark red table is not loaded yet"; return -1; }
    int bound = 0;
    uint32_t meshes = E.meshes(unit);
    for (uint32_t m = 0; m < meshes && m < 64; m++)
    {
        uint64_t mesh = E.mesh(unit, m);
        if (!mesh) continue;
        int changed = 0;
        uint32_t mats = E.materials(mesh);
        for (uint32_t j = 0; j < mats && j < 64; j++)
        {
            uint64_t mat = E.material(mesh, j);
            uint8_t h[16];
            if (!mat || hf->read(mat + 24, h, sizeof h) != 0) continue;
            uint32_t count;
            uint64_t arr;
            memcpy(&count, h, 4); memcpy(&arr, h + 8, 8);
            if (count == 0 || count > 64 || arr < 0x10000) continue;
            uint8_t b[64 * 16];
            if (hf->read(arr, b, count * 16) != 0) continue;
            for (uint32_t i = 0; i < count; i++)
            {
                uint32_t slot;
                uint64_t obj;
                memcpy(&slot, b + i * 16, 4); memcpy(&obj, b + i * 16 + 8, 8);
                if (slot == LUT_SLOT && obj == khaki)
                {
                    E.set_resource(mat, LUT_SLOT, red);
                    bound++, changed = 1;
                    break;
                }
            }
        }
        if (changed) E.commit(mesh);
    }
    if (!bound) *why = "no material uses the khaki table yet";
    return bound;
}

static void Tick(HfMod* mod, float dt, void* user)
{
    if (!queued || state < 0) return;
    const HfApi* hf = HF_API(mod);
    if (state == 0)
    {
        const char* why = Open(hf);
        if (why) { state = -1; queued = 0; hf->log(mod, "colour: engine unavailable (%s); Flame Mortars keep the khaki", why); return; }
        state = 1;
        hf->log(mod, "colour: engine calls verified");
    }
    for (int i = queued - 1; i >= 0; i--)
    {
        if (--queue[i].wait > 0) continue;
        queue[i].wait = 6;
        queue[i].tries++;
        const char* why = "its unit was not found";
        uint32_t unit = UnitOf(hf, queue[i].entity);
        int bound = unit ? Paint(mod, unit, &why) : -1;
        if (bound > 0)
            hf->log(mod, "colour: Flame Mortar %u (unit %u): %d material(s) dark red and orange", queue[i].entity, unit, bound);
        else if (queue[i].tries < 60)
            continue;
        else
            hf->log(mod, "colour: Flame Mortar %u not recoloured (%s)", queue[i].entity, why);
        queue[i] = queue[--queued];
    }
}

static void Spawned(HfMod* mod, const HfEventInfo* event, void* user)
{
    const HfSpawnEvent* spawn = (const HfSpawnEvent*)event;
    if (spawn->resource != flameRef || state < 0 || queued >= (int)(sizeof queue / sizeof queue[0])) return;
    queue[queued].entity = spawn->entity;
    queue[queued].tries = 0;
    queue[queued].wait = 2;
    queued++;
}

static void MissionEnd(HfMod* mod, const HfEventInfo* event, void* user)
{
    queued = 0;
}

void FlameColourInit(const HfApi* hf, HfMod* mod, HfRef sentry, const char* dataLut)
{
    flameRef = sentry;
    ourLut = hf->resource_hash(dataLut);
    if (!PackFrame(hf, mod, Tick, NULL)) { hf->log(mod, "colour: no game-thread update: Flame Mortars keep the khaki"); return; }
    hf->subscribe(mod, HF_ON_SPAWN, Spawned, NULL, 0);
    hf->subscribe(mod, HF_ON_MISSION_END, MissionEnd, NULL, 0);
}
