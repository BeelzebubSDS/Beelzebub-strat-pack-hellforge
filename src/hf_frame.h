/* hf_frame.h: a mod's per-frame callbacks on ONE HellForge game-thread slot, with a fallback when HellForge has none left.
 *
 * HellForge hands out 16 on_game_thread callbacks in all, to every mod together; once they are taken, on_game_thread
 * refuses and a mod that relied on it never runs its frame code. hf_frame_add() puts any number of a mod's callbacks
 * on a single slot (taken by the first add). If HellForge refuses it, the callbacks run from the mod's own hook on the
 * per-frame update HellForge's callbacks themselves run from: game.dll 0x13270B0 (the menu sound manager's update,
 * void(void* manager, float dt)), called from the frame update at 0xAB4BE7. HellForge chains hooks, so other mods can
 * hook it too. That function has a second caller later in the frame (0x13F8938), the only one on some setups: the callbacks run from the frame
 * update's call, so once per frame. The hook is set once game.dll's code is ready (HF_EVENT_GAME_LOADED), after
 * checking the call is where this game build has it (game build 25480438; otherwise nothing is hooked, and logged).
 *
 * Include it in ONE .c file of the mod (it defines static functions and state); call hf_frame_add from
 * hellforge_mod_init or later. Windows only. */
#ifndef HF_FRAME_H
#define HF_FRAME_H
#include <windows.h>
#include <string.h>
#include <stdio.h>
#include "hellforge_mod.h"

#define HF_FRAME_MAX 16
#define HF_FRAME_UPDATE_RVA 0x13270B0u
#define HF_FRAME_CALL_RVA 0xAB4BE7u
#define HF_FRAME_CALL2_RVA 0x13F8938u   /* the second caller (the only one on some setups) */

typedef struct HfFrameEntry { HfTickCallback cb; void* user; } HfFrameEntry;
static struct
{
    const HfApi* hf;
    HfMod* mod;
    HfFrameEntry list[HF_FRAME_MAX];
    int count;
    int mode;              /* 0 none yet, 1 HellForge's slot, 2 waiting for the game to load, 3 own hook, -1 no way */
    uintptr_t from;        /* the frame update's return address */
    uintptr_t from2;       /* the second caller's return address (0: not this build's) */
    ULONGLONG lastFirst;   /* when a call from the frame update last ran the callbacks (ms) */
    void (*original)(void* manager, float dt);
} hfFrame;

static void HfFrameRun(HfMod* mod, float dt, void* user)
{
    (void)user;
    for (int i = 0; i < hfFrame.count; i++) hfFrame.list[i].cb(mod, dt, hfFrame.list[i].user);
}

/* When other mods hook the same function, HellForge's hook chain calls this detour from its own code, so the return
 * address is not the frame update's. The game's call still pushed that return address on this thread's stack, a few
 * frames up: the stack itself is searched for it (up to 8 KB above this frame, within the thread's stack). Walking the
 * frames does not work there (HellForge's chain code has no unwind data). The second caller is not inside that call
 * (the frame update's later calls overwrite its slot), so the callbacks still run once per frame. One log line, ~10 s
 * in, says whether they run. */
static int HfFrameOnStack(uintptr_t from, uintptr_t want)
{
    if (!want) return 0;
    if (from == want) return 1;
    volatile uintptr_t here = 0;
    uintptr_t at = ((uintptr_t)&here + 7) & ~(uintptr_t)7;
    uintptr_t top = (uintptr_t)((NT_TIB*)NtCurrentTeb())->StackBase, end = at + 0x2000;
    if (!top || top < at) return 0;
    if (end > top) end = top;
    for (; at + sizeof(uintptr_t) <= end; at += sizeof(uintptr_t))
        if (*(const uintptr_t*)at == want) return 1;
    return 0;
}

/* Run from the frame update's call; else from the second caller, when the frame update has not called it for 250 ms
 * (on some setups only the second caller reaches it): either way, once per frame. */
static int HfFrameFromUpdate(uintptr_t from)
{
    ULONGLONG now = GetTickCount64();
    if (HfFrameOnStack(from, hfFrame.from)) { hfFrame.lastFirst = now; return 1; }
    return now - hfFrame.lastFirst > 250 && HfFrameOnStack(from, hfFrame.from2);
}

/* Where a call came from, for the log: "module+offset". */
static void HfFrameWhere(uintptr_t a, char* out, size_t cap)
{
    HMODULE m = NULL;
    char name[MAX_PATH] = "?";
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)a, &m) && m)
    {
        char full[MAX_PATH];
        DWORD n = GetModuleFileNameA(m, full, sizeof full);
        const char* b = full;
        for (DWORD i = 0; i < n; i++) if (full[i] == '\\' || full[i] == '/') b = full + i + 1;
        if (n) snprintf(name, sizeof name, "%s", b);
        snprintf(out, cap, "%s+0x%llx", name, (unsigned long long)(a - (uintptr_t)m));
    }
    else snprintf(out, cap, "%p", (void*)a);
}

/* Logged once: the distinct return addresses this hook is called from, and the first call's stack (game.dll addresses
 * on it), to see how the game reaches it when the frame update's call is not found. */
static void HfFrameReport(uintptr_t from)
{
    static uintptr_t seen[8];
    static int seenCount, stackDone;
    int i = 0;
    for (; i < seenCount; i++) if (seen[i] == from) break;
    if (i == seenCount && seenCount < 8)
    {
        seen[seenCount++] = from;
        char w[MAX_PATH + 32];
        HfFrameWhere(from, w, sizeof w);
        hfFrame.hf->log(hfFrame.mod, "game thread: the own hook is called from %s", w);
    }
    if (stackDone) return;
    stackDone = 1;
    uintptr_t game = (uintptr_t)GetModuleHandleA("game.dll");
    volatile uintptr_t here = 0;
    uintptr_t at = ((uintptr_t)&here + 7) & ~(uintptr_t)7, top = (uintptr_t)((NT_TIB*)NtCurrentTeb())->StackBase;
    char line[1024];
    int len = snprintf(line, sizeof line, "game thread: game.dll addresses on the stack above the hook:");
    int found = 0;
    for (uintptr_t p = at; p + 8 <= top && p < at + 0x4000 && found < 24; p += 8)
    {
        uintptr_t v = *(const uintptr_t*)p;
        if (game && v > game + 0x1000 && v < game + 0x4800000)
        {
            found++;
            len += snprintf(line + len, sizeof line - len, " +%llx@%llx", (unsigned long long)(v - game), (unsigned long long)(p - at));
            if (len > (int)sizeof line - 40) break;
        }
    }
    hfFrame.hf->log(hfFrame.mod, "%s", line);
}

static void HfFrameDetour(void* manager, float dt)
{
    static unsigned calls, runs;
    static int told;
    uintptr_t from = (uintptr_t)__builtin_return_address(0);
    hfFrame.original(manager, dt);
    calls++;
    if (calls <= 120) HfFrameReport(from);
    if (HfFrameFromUpdate(from)) { runs++; HfFrameRun(hfFrame.mod, dt, NULL); }
    if (!told && calls >= 600)
    {
        told = 1;
        if (runs) hfFrame.hf->log(hfFrame.mod, "game thread: the own hook runs the mod's per-frame code once per frame (%u of %u calls)", runs, calls);
        else hfFrame.hf->log(hfFrame.mod, "game thread: the own hook was called %u times but never from the frame update (game.dll+0x%X) or its "
                                          "second caller (+0x%X): the mod's per-frame code does not run. Please send this log", calls, HF_FRAME_CALL_RVA, HF_FRAME_CALL2_RVA);
    }
}

static int HfFrameHook(void)
{
    const HfApi* hf = hfFrame.hf;
    uint8_t* game = (uint8_t*)GetModuleHandleA("game.dll");
    if (!game) return 0;
    uint8_t* call = game + HF_FRAME_CALL_RVA;
    int32_t rel;
    memcpy(&rel, call + 1, 4);
    if (call[0] != 0xE8 || call + 5 + rel != game + HF_FRAME_UPDATE_RVA)
    {
        hf->log(hfFrame.mod, "game thread: HellForge has no game-thread slot left, and the frame update's call at game.dll+0x%X is not where "
                             "this game build has it: the mod's per-frame code does not run", HF_FRAME_CALL_RVA);
        return 0;
    }
    hfFrame.from = (uintptr_t)(call + 5);
    uint8_t* call2 = game + HF_FRAME_CALL2_RVA;
    int32_t rel2;
    memcpy(&rel2, call2 + 1, 4);
    hfFrame.from2 = call2[0] == 0xE8 && call2 + 5 + rel2 == game + HF_FRAME_UPDATE_RVA ? (uintptr_t)(call2 + 5) : 0;
    if (hf->hook(hfFrame.mod, (uintptr_t)(game + HF_FRAME_UPDATE_RVA), (void*)HfFrameDetour, (void**)&hfFrame.original) != 0 || !hfFrame.original)
    {
        hf->log(hfFrame.mod, "game thread: HellForge has no game-thread slot left, and game.dll+0x%X could not be hooked (modloader.log says "
                             "why): the mod's per-frame code does not run", HF_FRAME_UPDATE_RVA);
        return 0;
    }
    hf->log(hfFrame.mod, "game thread: HellForge's 16 game-thread slots are all taken; the mod's %d per-frame callback(s) run from its own hook "
                         "on the per-frame update (game.dll+0x%X, a shared hook; second caller %s)", hfFrame.count, HF_FRAME_UPDATE_RVA,
            hfFrame.from2 ? "known" : "not found");
    return 1;
}

static void HfFrameLoaded(HfMod* mod, HfEvent event, void* user)
{
    (void)mod, (void)event, (void)user;
    if (hfFrame.mode == 2) hfFrame.mode = HfFrameHook() ? 3 : -1;
}

/* Adds cb(mod, dt, user) to the mod's per-frame callbacks. 1 when it will run (on HellForge's slot, or from the own hook
 * once the game has loaded); 0 when it cannot (no slot and the hook failed, or too many callbacks). */
static int hf_frame_add(const HfApi* hf, HfMod* mod, HfTickCallback cb, void* user)
{
    if (!hf || !cb || hfFrame.mode == -1 || hfFrame.count >= HF_FRAME_MAX) return 0;
    for (int i = 0; i < hfFrame.count; i++) if (hfFrame.list[i].cb == cb && hfFrame.list[i].user == user) return 1;
    hfFrame.list[hfFrame.count].cb = cb, hfFrame.list[hfFrame.count].user = user;
    hfFrame.count++;
    if (hfFrame.mode) return 1;
    hfFrame.hf = hf, hfFrame.mod = mod;
    if (hf->on_game_thread && hf->on_game_thread(mod, HfFrameRun, NULL)) { hfFrame.mode = 1; return 1; }
    /* no slot: the own hook, now if game.dll's code is ready, else at its load event */
    uint8_t* game = (uint8_t*)GetModuleHandleA("game.dll");
    uint8_t* call = game ? game + HF_FRAME_CALL_RVA : NULL;
    int32_t rel = 0;
    if (call) memcpy(&rel, call + 1, 4);
    if (call && call[0] == 0xE8 && call + 5 + rel == game + HF_FRAME_UPDATE_RVA)
    {
        hfFrame.mode = HfFrameHook() ? 3 : -1;
        return hfFrame.mode == 3;
    }
    hfFrame.mode = 2;
    hf->on(mod, HF_EVENT_GAME_LOADED, HfFrameLoaded, NULL);
    return 1;
}
#endif
