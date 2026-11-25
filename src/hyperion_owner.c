/* (1.8.6) The TD-330 Hyperion's ownership check. Its rail barrel is the PLAS-39 Accelerator Rifle's model, and the PLAS-39
 * is Arrowhead's premium content (its warbond, seasonPassDetails 2248848355 in HellForge's progression-data.json), so
 * the Hyperion may only reach the loadout of a player who owns that warbond (docs/modding/concepts.md, "Premium
 * content"). HellForge locks a copy of a premium item by itself (the GL-I4, a GL-52 copy, is locked that way), but the
 * Hyperion is a copy of the free Bastion, and the manifest's "premium" list would lock the whole pack. So, as Scope of
 * Authority does (its soa_owner.c and cos.c KeepItems):
 *
 *   owned     read once at start-up from the account the player synced (Profile > Account sync): the selected
 *             profile's account-snapshot\<profile>\real-inventory.json, with its seal.json (no sync: nothing owned).
 *             Owned when the warbond's token is held (amount above 0), as HellForge's own "warbond:" check.
 *   locked    while not owned, the Hyperion's stratagem entry (its name, giblett/rail_tank/railcannon) is taken out of
 *             the session's registered-items.json, the list HellForge puts in the player's loadout, again whenever it
 *             comes back. Nothing else in the file is touched, and nothing at all for an owner.
 *
 * The stratagem itself stays registered on every machine (stratagem types are numbered across mods), so a friend
 * without the warbond still plays with an owner and sees their Hyperion, and the mod sync's modlists match. Only the
 * Hyperion is affected: the pack's other stratagems are never read or written here. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "beelzebub.h"
#include "snapshot_rules.h"   /* 1.11.2: session profile, sandbox and seal rules, as Scope of Authority 2.21.0 */

/* The warbond's token, as HellForge checks a manifest's "warbond:<id>" ("owned when the player holds any of that
 * warbond's tokens", docs/modding/concepts.md): seasonPassDetails 2248848355's premiumTokenMixIds. */
static const uint32_t kWarbond[] = {3377946761u};

static HfMod* g_mod;
static char g_root[MAX_PATH], g_items[MAX_PATH], g_key[160];
static int g_owned;

static char* ReadAll(const char* path, size_t* size)
{
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    DWORD n = GetFileSize(h, NULL), got = 0;
    char* text = n != INVALID_FILE_SIZE && n < (64u << 20) ? (char*)malloc((size_t)n + 1) : NULL;
    if (text && ReadFile(h, text, n, &got, NULL)) { text[got] = 0; *size = got; }
    else { free(text); text = NULL; }
    CloseHandle(h);
    return text;
}

/* HellForge's folder: the parent of the nearest folder named "mods" above the pack's folder (mods\.unpacked\<zip> or
 * mods\<folder>). */
static int InstallRoot(const HfApi* hf, HfMod* mod)
{
    char walk[MAX_PATH];
    snprintf(walk, sizeof walk, "%s", hf->mod_folder(mod));
    for (char* c = walk; *c; c++) if (*c == '/') *c = '\\';
    for (int up = 0; up < 8; up++) {
        char* s = strrchr(walk, '\\');
        if (!s) break;
        if (!_stricmp(s + 1, "mods")) { *s = 0; snprintf(g_root, sizeof g_root, "%s", walk); return 1; }
        *s = 0;
    }
    return 0;
}

static const char* CheckOwned(void)
{
    static char why[400];
    char path[MAX_PATH], profile[128] = "";
    size_t n = 0;
    /* 1.11.2: the session's profile (HELLFORGE_CLOUD_DIR), the Linux sandbox, and HellForge 0.5's seal rules */
    const char* from = snap_session_profile(profile, sizeof profile, g_root);
    if (snap_sandboxed(g_root)) {
        snprintf(why, sizeof why, "this session runs in HellForge's sandbox, which hides the account sync from mods: turn off "
            "Settings > Sandbox in the launcher to use the Hyperion (profile \"%s\")", profile);
        return why;
    }
    snprintf(path, sizeof path, "%s\\account-snapshot\\%s\\seal.json", g_root, profile);
    if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) {
        snprintf(why, sizeof why, "%s profile \"%s\" has no synced account (Profile > Sync Inventory)", from, profile);
        return why;
    }
    char problem[256];
    if (snap_seal_problem(HF_API(g_mod), path, problem, sizeof problem)) {
        snprintf(why, sizeof why, "%s profile \"%s\": %s", from, profile, problem);
        return why;
    }
    snprintf(path, sizeof path, "%s\\account-snapshot\\%s\\real-inventory.json", g_root, profile);
    char* text = ReadAll(path, &n);
    if (!text) { snprintf(why, sizeof why, "profile \"%s\": its synced inventory could not be read", profile); return why; }
    unsigned held = 0;
    char* items = strstr(text, "\"items\"");
    char* end = items ? strchr(items, ']') : NULL;
    for (char* p = items; p && p < end && (p = strstr(p, "\"mixId\"")) && p < end; ) {
        p += 7;
        while (*p == ' ' || *p == ':') p++;
        uint32_t id = (uint32_t)strtoul(p, &p, 10);
        char* a = strstr(p, "\"amount\"");
        char* next = strstr(p, "\"mixId\"");
        long amount = 1;
        if (a && (!next || a < next)) { a += 8; while (*a == ' ' || *a == ':') a++; amount = strtol(a, NULL, 10); }
        held++;
        if (amount <= 0) continue;
        for (size_t i = 0; i < sizeof kWarbond / sizeof kWarbond[0]; i++) if (kWarbond[i] == id) g_owned = 1;
    }
    free(text);
    snprintf(why, sizeof why, "%s profile \"%s\", %u items synced", from, profile, held);
    return why;
}

/* <install>\logs\play-session.json {"run":"<this session's folder>"} -> <run>\registered-items.json */
static int FindItems(void)
{
    char path[MAX_PATH], run[MAX_PATH], full[MAX_PATH];
    size_t n = 0;
    snprintf(path, sizeof path, "%s\\logs\\play-session.json", g_root);
    char* text = ReadAll(path, &n);
    if (!text) return 0;
    char* r = strstr(text, "\"run\"");
    int ok = 0;
    if (r && (r = strchr(r + 5, '"'))) {
        r++;
        size_t k = 0;
        for (; *r && *r != '"' && k + 1 < sizeof run; r++) { if (*r == '\\' && r[1] == '\\') r++; run[k++] = *r; }
        run[k] = 0;
        ExpandEnvironmentStringsA(run, full, sizeof full);
        snprintf(g_items, sizeof g_items, "%s\\registered-items.json", full);
        ok = 1;
    }
    free(text);
    return ok;
}

/* Takes the Hyperion's entry out of the list, when it is there. Only that one object is removed; the rest of the file
 * is written back byte for byte. */
static void KeepOut(void)
{
    size_t n = 0;
    char* text = ReadAll(g_items, &n);
    if (!text) return;
    char* at = strstr(text, g_key);
    if (!at) { free(text); return; }
    char* open = at;
    while (open > text && *open != '{') open--;
    char* close = strchr(at, '}');
    if (*open != '{' || !close) { free(text); return; }
    char* from = open;
    char* to = close + 1;
    /* its separating comma: the one after it, else the one before it */
    char* q = to;
    while (*q == ' ' || *q == '\r' || *q == '\n' || *q == '\t') q++;
    if (*q == ',') to = q + 1;
    else {
        char* b = from - 1;
        while (b > text && (*b == ' ' || *b == '\r' || *b == '\n' || *b == '\t')) b--;
        if (*b == ',') from = b;
    }
    HANDLE h = CreateFileA(g_items, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        static int failed;
        if (!failed++) HF_API(g_mod)->log(g_mod, "hyperion owner: ERROR: %s could not be written (error %lu%s): the Hyperion "
            "stays in the loadout this session", g_items, GetLastError(),
            GetLastError() == ERROR_ACCESS_DENIED ? ", access denied: HellForge's sandbox (Settings > Sandbox) blocks it" : "");
        free(text);
        return;
    }
    DWORD w = 0;
    WriteFile(h, text, (DWORD)(from - text), &w, NULL);
    WriteFile(h, to, (DWORD)(text + n - to), &w, NULL);
    CloseHandle(h);
    free(text);
    static int logged;
    if (logged++ < 4) HF_API(g_mod)->log(g_mod, "hyperion owner: the Hyperion was taken out of the session's loadout list (%s)", g_items);
}

static DWORD WINAPI Watch(LPVOID unused)
{
    (void)unused;
    for (int tries = 0; !FindItems(); tries++) {
        if (tries == 120) { HF_API(g_mod)->log(g_mod, "hyperion owner: the session's registered-items.json was not found"); return 0; }
        Sleep(250);
    }
    for (;;) { KeepOut(); Sleep(250); }
}

void HyperionOwnerStart(const HfApi* hf, HfMod* mod, const char* stratagemName)
{
    g_mod = mod;
    snprintf(g_key, sizeof g_key, "\"name\":\"%s\"", stratagemName);   /* HellForge writes "name":"<name>" (no spaces) */
    if (!InstallRoot(hf, mod)) {
        hf->log(mod, "hyperion owner: HellForge's folder was not found above %s: the Hyperion is locked", hf->mod_folder(mod));
    } else {
        const char* why = CheckOwned();
        hf->log(mod, "hyperion owner (%s): the PLAS-39's warbond is %s", why,
            g_owned ? "owned: the Hyperion is in the loadout" : "NOT owned: the Hyperion is kept out of the loadout (its barrel is the PLAS-39's model)");
        if (g_owned) return;
    }
    if (!InstallRoot(hf, mod)) return;
    HANDLE th = CreateThread(NULL, 0, Watch, NULL, 0, NULL);
    if (th) CloseHandle(th);
    else hf->log(mod, "hyperion owner: no watcher thread: the Hyperion stays in the loadout this session");
}
