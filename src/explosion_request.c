/* The game's explosion request and queue (explosion_request.h). Moved here from orbital_arc_barrage.c (1.6.0) so the
 * Pylon Launcher can request its pulses the same checked way.
 *
 * HellForge (SDK 11 and up) hooks RequestExplosion itself for HF_ON_EXPLOSION, so the function starts with a jump to
 * HellForge's detour, which runs the game's own: calling it through the hook is the same request (and HellForge sees
 * it). With SDK 13's read_code the prologue is checked as the game shipped it, before any hook; on an older loader the
 * hook's jump is allowed over the first 15 bytes and the rest is checked (1.5.1). */
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include "explosion_request.h"

#define GAME_IMAGE 74727424u      /* game.dll's image size, build F5FEE03DCFDB */
#define XQ_GLOBAL 54973784u       /* game.dll: the explosion system (its queue) */
#define XQ_COUNT 32u
#define XQ_ENTRIES 40u
#define XQ_STRIDE 152u
#define XQ_CAPACITY 256u
#define XQ_REQUEST 20712064u      /* RequestExplosion */

typedef void (*RequestFn)(void* queue, const float* position, uint32_t type, uint32_t source, uint32_t owner, uint64_t peer,
    uint32_t a7, const float* a8, uint8_t a9, uint32_t a10, const uint32_t* a11, const float* a12, const float* a13,
    uint8_t a14, uint32_t a15);

static const struct { uint32_t rva; const char* hex; } kPins[] = {
    {20712064, "40534883ec308b41204c8bda488bd93d000100000f8369020000"},   /* RequestExplosion's prologue */
    {20712079, "3d00010000"},       /* the queue holds 256 */
    {20712128, "4969fa98000000"},   /* entry stride 0x98 */
    {20712145, "f20f11440f28"},     /* entries from +0x28: position */
    {20712155, "4489440f34"},       /* +0x0C type */
    {20712207, "4889441f40"},       /* +0x18 creditor */
    {20712229, "44894c1f38"},       /* +0x10 source */
    {20712244, "894c1f3c"},         /* +0x14 owner */
    {9220491, "488b0dc623ba02"},    /* the queue global */
    {20936322, "e9593afbff"},       /* impacts queue after the explosion kick */
};

static int state;                 /* 0 not checked, 1 ready, -1 off */
static const char* why = "not checked yet";
static uintptr_t gameBase;
static RequestFn request;

static int Hex(const char* h, uint8_t* out)
{
    int n = 0;
    for (; h[0] && h[1]; h += 2) { unsigned v; sscanf(h, "%2x", &v); out[n++] = (uint8_t)v; }
    return n;
}

static const char* Check(const HfApi* hf)
{
    size_t size = 0;
    gameBase = hf->module_base("game.dll", &size);
    if (!gameBase || size != GAME_IMAGE) return "another game build (game.dll's image size)";
    int preHook = hf->size >= offsetof(HfApi, read_code) + sizeof hf->read_code && hf->read_code != NULL;
    for (size_t i = 0; i < sizeof kPins / sizeof kPins[0]; i++)
    {
        uint8_t want[32], got[32];
        int n = Hex(kPins[i].hex, want), from = 0;
        int failed = preHook ? hf->read_code(gameBase + kPins[i].rva, got, n) : hf->read(gameBase + kPins[i].rva, got, n);
        if (failed != 0) return "the game's explosion request could not be read";
        if (!preHook && i == 0 && (got[0] == 0xE9 || (got[0] == 0xFF && got[1] == 0x25))) from = 15;
        if (memcmp(got + from, want + from, n - from) != 0)
        {
            static char text[64];
            snprintf(text, sizeof text, "the game's explosion request changed (pin at +%X)", kPins[i].rva);
            return text;
        }
    }
    request = (RequestFn)(gameBase + XQ_REQUEST);
    return NULL;
}

int XqOpen(HfMod* mod)
{
    if (state == 0)
    {
        const char* reason = Check(HF_API(mod));
        state = reason ? -1 : 1;
        why = reason ? reason : "ready";
    }
    return state > 0;
}

const char* XqWhy(void) { return why; }

uintptr_t XqQueue(HfMod* mod, uint32_t* count)
{
    const HfApi* hf = HF_API(mod);
    uint64_t queue = 0;
    uint32_t n = 0;
    if (!XqOpen(mod) || hf->read(gameBase + XQ_GLOBAL, &queue, 8) != 0 || queue < 0x10000
        || hf->read(queue + XQ_COUNT, &n, 4) != 0 || n > XQ_CAPACITY) return 0;
    if (count) *count = n;
    return (uintptr_t)queue;
}

int XqRead(HfMod* mod, uintptr_t queue, uint32_t index, XqEntry* out)
{
    uint8_t e[32];
    if (!queue || index >= XQ_CAPACITY || HF_API(mod)->read(queue + XQ_ENTRIES + (uint64_t)index * XQ_STRIDE, e, sizeof e) != 0)
        return 0;
    memcpy(out->position, e, 12);
    memcpy(&out->type, e + 12, 4);
    memcpy(&out->source, e + 16, 4);
    memcpy(&out->owner, e + 20, 4);
    memcpy(&out->peer, e + 24, 8);
    return 1;
}

int XqRequest(HfMod* mod, uint32_t type, const float position[3], uint32_t source, uint32_t owner, uint64_t peer)
{
    uint32_t count = 0;
    uintptr_t queue = XqQueue(mod, &count);
    if (!queue || count >= XQ_CAPACITY - 8) return 0;
    request((void*)queue, position, type, source, owner, peer, 0, NULL, 1, 0, NULL, NULL, NULL, 0, 0);
    return 1;
}
