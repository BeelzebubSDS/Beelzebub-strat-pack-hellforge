/* The FLK-28 Belt-Fed Flak Cannon's settings (1.5.0, 1.5.2): the HD2Runtime mod's mod manager options (model, armour
 * penetration, spread, damage), here as rows of Universal Mod Menu (ESC > OPTIONS > MODS) and keys of
 * mods\beelzebubs-strat-pack.ini.
 *
 *   the editor (1.5.2) when the HellForge Editor (hellforge.editor) is in the session, its FLK-28 page owns the stats:
 *              the AP, spread and damage rows are not in the menu, and the file's values for them are kept in the file
 *              but not applied (the Flak Cannon starts with its standard values, which the editor's edits then change).
 *              The model row stays: the editor cannot change it.
 *
 *   the file   <installation>\mods\beelzebubs-strat-pack.ini, written with the defaults when missing. It is the source of
 *              truth: read at start-up (before the Flak Cannon is registered), and every change in the menu is written
 *              back to it, so a hand edit and the menu agree, and the settings work without the menu installed.
 *   the menu   the rows are the pack's own MODS entry, "Beelzebub's Strat Pack" (1.5.2: no longer a page of the
 *              "Beelzebub's Conversions" section, so no "Mod" picker row), through UMM's ModOptionsMenu table as a plain C
 *              client of umm_api: the table's register_option(id, spec), on_change(id, fn) and set(id, value), the spec
 *              as UMM's own v1 bridge builds it (tm_umm.c V1RegisterBody) plus spec.mod_id. Without that
 *              (an older UMM, or Vanilla Plus Native), the rows go through HD2_MOD_OPTIONS_v1 as their own MODS entry.
 *              Looked for every frame until registered (the menu may start after this mod).
 *   applying   damage and armour penetration: the round's own damage row, a live edit (the next hit). Spread: the
 *              weapon's own WeaponData record, a live edit (the next Flak Cannon called in: the game copies it then).
 *              Model: the weapon's and backpack's unit records are set when they are registered, so the next game start.
 *
 * Every player in a lobby should pick the same AP, spread and damage: each machine applies its own to its own copy. */
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "beelzebub.h"
#include "umm_api.h"
#include "hd2_mod_options.h"
#include "vpm_mom.h"

#define MOD_NAME "Beelzebub's Strat Pack"
#define MOD_ID "giblett.beelzebub-pack"
#define ID_PREFIX "beelzebub_pack."
#define INI_NAME "beelzebubs-strat-pack.ini"
#define MOD_TEXT "Beelzebub's Strat Pack: the FLK-28 Belt-Fed Flak Cannon's and the EXO-51P Prism's options. Saved in mods\\" \
    INI_NAME ". Every player in a lobby should pick the same armour penetration, spread and damage."
#define EDITOR_ID "hellforge.editor"

FlakSettings g_flak = {0, 0, 0, 0, 1};   /* what the Flak Cannon uses (1.9.2: the Prism on heatsinks by default) */
static FlakSettings saved;             /* what the file holds (the same, unless the editor owns the stats) */
static int editorOwns;                 /* 1: the HellForge Editor is in the session: AP, spread and damage are its */

typedef struct Row
{
    int stat;                   /* 1: a stat the HellForge Editor's page owns when it is installed */
    const char* key;            /* the .ini key and the row id's tail */
    const char* label;
    const char* description;
    int count;
    const char* file[4];        /* the .ini values */
    const char* shown[4];       /* the menu's choices */
    int* value;
} Row;

static Row kRows[] = {
    {0, "flak_model", "Flak Cannon: weapon model",
     "YELLOW: the Flak Cannon and its backpack in yellow. DEFAULT: the GL-28 Belt-Fed Grenade Launcher's own model and "
     "colours. Applies at the next game start.",
     2, {"YELLOW", "DEFAULT"}, {"YELLOW FLAK MODEL (DEFAULT)", "DEFAULT GL-28 MODEL"}, &g_flak.model},
    {1, "flak_ap", "Flak Cannon: armour penetration",
     "How much armour the pellets go through. AP 5: the AC-8 Autocannon's (Light Anti-Tank). AP 4: the GL-28's own "
     "(Heavy Armor Penetrating). Applies at once.",
     2, {"5", "4"}, {"AP 5 (DEFAULT)", "AP 4"}, &g_flak.ap},
    {1, "flak_spread", "Flak Cannon: spread",
     "The width of the cone of pellets: wider hits more targets up close, tighter lands more pellets at range. "
     "Applies to the next Flak Cannon called in.",
     3, {"STANDARD", "TIGHT", "WIDE"}, {"STANDARD: 400 MRAD (DEFAULT)", "TIGHT: 300 MRAD", "WIDE: 500 MRAD"}, &g_flak.spread},
    {1, "flak_damage", "Flak Cannon: damage",
     "Damage per pellet, 10 pellets a shot (damage per second at 320 rpm with every pellet landing). STANDARD: 40 "
     "(20 durable), about 2130 dps. HIGH: 45 (23), about 2400 dps. LOW: 35 (18), about 1870 dps. Applies at once.",
     3, {"STANDARD", "HIGH", "LOW"}, {"STANDARD: ~2130 DPS (DEFAULT)", "HIGH: ~2400 DPS", "LOW: ~1870 DPS"}, &g_flak.damage},
    /* (1.8.6) not a stat the HellForge Editor owns */
    {0, "prism_mode", "Prism: power",
     "BATTERY: one battery a suit: the laser cannon never cools, its heat bar is the charge left, and the Quasar has "
     "20 shots. HEATSINK: the laser cannon heats and cools like the LAS-98 Laser Cannon, with one spare heatsink fitted "
     "by itself after an overheat (a second overheat spends the arm), and the Quasar has no shot limit. Applies to the next Prism called in.",
     2, {"BATTERY", "HEATSINK"}, {"BATTERY", "HEATSINK: 1 SPARE (DEFAULT)"}, &g_flak.prism_mode},
};
#define NROWS ((int)(sizeof kRows / sizeof kRows[0]))

static HfMod* omod;
static char iniPath[1024];
static int registered;          /* 0 not yet, 1 through UMM's table, 2 through v1, 3 (1.8.6) the Vanilla Plus Megapack's */
static int frames;

/* ---- the file ----------------------------------------------------------------------------------------------------- */
static void Trim(char* s)
{
    size_t n = strlen(s);
    while (n && isspace((unsigned char)s[n - 1])) s[--n] = 0;
    size_t i = 0;
    while (s[i] && isspace((unsigned char)s[i])) i++;
    if (i) memmove(s, s + i, n - i + 1);
}

/* (1.8.6) the game cannot always write the mods folder (1.8.6's menu changes logged "could not be updated"), so every
 * change is also saved to %USERPROFILE%\AppData\LocalLow\BeelzebubsStratPack\settings.ini, read after the mods folder's
 * file. LocalLow, because with HellForge's sandbox (Settings > Sandbox) the game runs at Windows' low integrity level,
 * where only low-integrity folders such as LocalLow can be written; it is writable without the sandbox too. */
static char userPath[1024];
static FILE* OpenPath(const char* path, const char* mode)
{
    if (!path[0]) return NULL;
#ifdef _WIN32
    wchar_t w[1024], m[8];
    if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, w, 1024) || !MultiByteToWideChar(CP_UTF8, 0, mode, -1, m, 8)) return NULL;
    return _wfopen(w, m);
#else
    return fopen(path, mode);
#endif
}
static FILE* Open(const char* mode) { return OpenPath(iniPath, mode); }

static int WriteTo(const char* path);
static int Write(void)
{
    int a = WriteTo(iniPath), b = WriteTo(userPath);
    return a || b;
}
static int WriteTo(const char* path)
{
    FILE* f = OpenPath(path, "wb");
    if (!f) return 0;
    fprintf(f, "# Beelzebub's Strat Pack settings. Also in game: ESC > OPTIONS > MODS > %s (Universal Mod Menu).\r\n",
        MOD_NAME);
    fprintf(f, "# Every player in a lobby should pick the same flak_ap, flak_spread and flak_damage.\r\n");
    fprintf(f, "# With the HellForge Editor installed, flak_ap, flak_spread and flak_damage are not used: the editor's\r\n"
               "# FLK-28 Belt-Fed Flak Cannon page sets those stats instead.\r\n\r\n");
    fprintf(f, "# FLK-28 Belt-Fed Flak Cannon\r\n");
    fprintf(f, "# flak_model: YELLOW (the yellow weapon and backpack) or DEFAULT (the GL-28's own). The next game start.\r\n");
    fprintf(f, "flak_model = %s\r\n", kRows[0].file[saved.model]);
    fprintf(f, "# flak_ap: 5 (the AC-8 Autocannon's) or 4 (the GL-28's own). At once.\r\n");
    fprintf(f, "flak_ap = %s\r\n", kRows[1].file[saved.ap]);
    fprintf(f, "# flak_spread: STANDARD (400 mrad), TIGHT (300) or WIDE (500). The next Flak Cannon called in.\r\n");
    fprintf(f, "flak_spread = %s\r\n", kRows[2].file[saved.spread]);
    fprintf(f, "# flak_damage: STANDARD (40 / 20 durable a pellet), HIGH (45 / 23) or LOW (35 / 18). At once.\r\n");
    fprintf(f, "flak_damage = %s\r\n", kRows[3].file[saved.damage]);
    fprintf(f, "\r\n# EXO-51P Prism\r\n");
    fprintf(f, "# prism_mode: BATTERY (one battery a suit, the Quasar's 20 shots) or HEATSINK (the laser cannon heats and cools\r\n"
               "# like the LAS-98 with one spare heatsink, the Quasar has no shot limit). The next Prism called in.\r\n");
    fprintf(f, "prism_mode = %s\r\n", kRows[4].file[saved.prism_mode]);
    return fclose(f) == 0;
}

static void Parse(const char* text)
{
    const char* p = text;
    while (p && *p)
    {
        const char* e = strchr(p, '\n');
        size_t n = e ? (size_t)(e - p) : strlen(p);
        char line[256];
        if (n >= sizeof line) n = sizeof line - 1;
        memcpy(line, p, n), line[n] = 0;
        p = e ? e + 1 : NULL;
        Trim(line);
        if (!line[0] || line[0] == '#' || line[0] == ';') continue;
        char* eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        char* val = eq + 1;
        Trim(line), Trim(val);
        for (char* q = line; *q; q++) *q = (char)tolower((unsigned char)*q);
        for (char* q = val; *q; q++) *q = (char)toupper((unsigned char)*q);
        if (!strncmp(val, "AP", 2)) { memmove(val, val + 2, strlen(val + 2) + 1); Trim(val); }
        for (int i = 0; i < NROWS; i++)
            if (!strcmp(line, kRows[i].key))
                for (int j = 0; j < kRows[i].count; j++)
                    if (!strcmp(val, kRows[i].file[j])) *kRows[i].value = j;
    }
}

/* Reads the file (writes it with the defaults when missing): before the Flak Cannon is registered. */
void FlakOptionsLoad(const HfApi* hf, HfMod* mod)
{
    omod = mod;
    /* <installation>\mods\beelzebubs-strat-pack.ini, from the mod's folder (mods\<folder> or mods\.unpacked\<zip>) */
    char folder[1024], lower[1024];
    snprintf(folder, sizeof folder, "%s", hf->mod_folder(mod));
    for (char* q = folder; *q; q++) if (*q == '/') *q = '\\';
    snprintf(lower, sizeof lower, "%s", folder);
    for (char* q = lower; *q; q++) *q = (char)tolower((unsigned char)*q);
    char* at = strstr(lower, "\\mods\\");
    if (at) folder[at - lower + 5] = 0;
    else { char* slash = strrchr(folder, '\\'); if (slash) *slash = 0; }
    snprintf(iniPath, sizeof iniPath, "%s\\" INI_NAME, folder);
#ifdef _WIN32
    {
        char local[MAX_PATH];
        DWORD n = GetEnvironmentVariableA("USERPROFILE", local, sizeof local);
        if (n && n < sizeof local - 60) {
            snprintf(userPath, sizeof userPath, "%s\\AppData\\LocalLow\\BeelzebubsStratPack", local);
            CreateDirectoryA(userPath, NULL);
            snprintf(userPath, sizeof userPath, "%s\\AppData\\LocalLow\\BeelzebubsStratPack\\settings.ini", local);
        }
    }
#endif

    /* the HellForge Editor in the session (SDK 10 mods): listed from the start, though it loads after this pack */
    if (hf->size >= offsetof(HfApi, mods) + sizeof hf->mods)
    {
        HfModInfo m;
        for (uint32_t i = 0; m.size = sizeof m, hf->mods(mod, i, &m); i++)
            if (m.id && !strcmp(m.id, EDITOR_ID)) editorOwns = 1;
    }

    FILE* f = Open("rb");
    FILE* u = OpenPath(userPath, "rb");
    if (f || u)
    {
        static char text[8192];
        for (int k = 0; k < 2; k++) {
            FILE* g = k ? u : f;   /* the mods folder's file, then the saved menu choices over it */
            if (!g) continue;
            size_t n = fread(text, 1, sizeof text - 1, g);
            fclose(g);
            text[n] = 0;
            Parse(text);
        }
        if (u) hf->log(mod, "settings: the menu's saved choices read from %s", userPath);
        saved = g_flak;
        Write();                /* (adds any key a hand-written file lacks; keeps its values) */
    }
    else if ((saved = g_flak, Write())) hf->log(mod, "settings: wrote %s with the defaults", iniPath);
    else hf->log(mod, "settings: %s could not be written; using the defaults", iniPath);
    hf->log(mod, "settings: Flak Cannon model %s, AP %s, spread %s, damage %s; Prism %s (%s)", kRows[0].file[g_flak.model],
        kRows[1].file[g_flak.ap], kRows[2].file[g_flak.spread], kRows[3].file[g_flak.damage], kRows[4].file[g_flak.prism_mode], iniPath);
    if (editorOwns)
    {
        g_flak.ap = g_flak.spread = g_flak.damage = 0;
        hf->log(mod, "settings: the HellForge Editor is installed: its FLK-28 page sets AP, spread and damage (the "
            "file's are not used; the Flak Cannon starts at AP 5, 400 mrad, 40 / 20); only the model is in the menu");
    }
}

/* A row changed in the menu: the file, then the game (belt_fed_flak_cannon.c). */
static void Changed(int row, int value)
{
    if (row < 0 || row >= NROWS || value < 0 || value >= kRows[row].count) return;
    if (*kRows[row].value == value) return;   /* (the menu showing the file's own value: nothing to do) */
    if (editorOwns && kRows[row].stat) return; /* (not in the menu then) */
    *kRows[row].value = value;
    ((int*)&saved)[kRows[row].value - (int*)&g_flak] = value;   /* the same field of the file's values */
    const HfApi* hf = HF_API(omod);
    if (!Write()) hf->log(omod, "settings: neither %s nor %s could be updated", iniPath, userPath);
    hf->log(omod, "settings: %s = %s (Universal Mod Menu)", kRows[row].key, kRows[row].file[value]);
    FlakSettingChanged(omod, row);
}

/* ---- the menu: UMM's own MODS entry (umm_api.h) ----------------------------------------------------------------------- */
typedef struct Block { struct Block* next; } Block;
typedef struct Arena { umm_arena a; Block* blocks; } Arena;
static void* ArenaAlloc(umm_arena* self, size_t bytes)
{
    Arena* ar = (Arena*)self->impl;
    Block* b = (Block*)calloc(1, sizeof(Block) + 16 + bytes);
    if (!b) return NULL;
    b->next = ar->blocks, ar->blocks = b;
    return (void*)(((uintptr_t)(b + 1) + 15) & ~(uintptr_t)15);
}
static void ArenaInit(Arena* ar) { ar->a.alloc = ArenaAlloc, ar->a.impl = ar, ar->blocks = NULL; }
static void ArenaFree(Arena* ar)
{
    while (ar->blocks) { Block* n = ar->blocks->next; free(ar->blocks); ar->blocks = n; }
}

static umm_value Str(const char* s) { umm_value v = {UMM_STR, (uint32_t)strlen(s), {0}}; v.u.s = s; return v; }
static umm_value Num(double n) { umm_value v = {UMM_NUM, 0, {0}}; v.u.n = n; return v; }

/* on_change callbacks: one per row, owned here for the session (never freed: retain / release only count) */
static const char kOwner = 0;
static int CbCall(umm_callback* self, int argc, umm_value* argv, umm_arena* out, umm_value* rets, int maxrets, uint32_t flags)
{
    (void)out, (void)rets, (void)maxrets, (void)flags;
    if (argc >= 1 && argv[0].type == UMM_NUM) Changed((int)self->user, (int)argv[0].u.n - 1);   /* choices are 1-based */
    return 0;
}
static void CbRetain(umm_callback* self) { self->refs++; }
static void CbRelease(umm_callback* self) { if (self->refs) self->refs--; }
static umm_callback callbacks[NROWS];

static umm_value Field(const umm_table* t, const char* key)
{
    umm_value nil = {UMM_NIL, 0, {0}};
    for (uint32_t i = 0; t && i < t->count; i++)
        if (t->pairs[i].key.type == UMM_STR && !strcmp(t->pairs[i].key.u.s, key)) return t->pairs[i].value;
    return nil;
}

static int Truthy(umm_value v) { return v.type != UMM_NIL && !(v.type == UMM_BOOL && !v.u.b); }

static int Call(umm_callback* fn, int argc, umm_value* argv, umm_value* first)
{
    Arena ar;
    ArenaInit(&ar);
    umm_value rets[UMM_MAXRETS];
    memset(rets, 0, sizeof rets);
    int n = fn->call(fn, argc, argv, &ar.a, rets, UMM_MAXRETS, 0);
    int ok = n > 0 && Truthy(rets[0]);
    if (n < 0 && rets[0].type == UMM_STR) HF_API(omod)->log(omod, "settings: the menu refused a call: %s", rets[0].u.s);
    if (first) *first = n > 0 ? rets[0] : (umm_value){0};
    ArenaFree(&ar);
    return n < 0 ? -1 : ok;
}

static int RegisterMenu(void)
{
    const umm_api* api = umm_api_find();
    if (!api || !api->snapshot) return 0;
    Arena ar;
    ArenaInit(&ar);
    umm_value fields = {0};
    uint64_t instance = 0;
    int done = 0;
    if (api->snapshot("ModOptionsMenu", &ar.a, &fields, &instance) && fields.type == UMM_TAB)
    {
        const umm_table* t = fields.u.t;
        umm_value reg = Field(t, "register_option"), onc = Field(t, "on_change"), set = Field(t, "set"), ver = Field(t, "api");
        if (reg.type == UMM_FN && onc.type == UMM_FN && set.type == UMM_FN && ver.type == UMM_NUM && ver.u.n == 1)
        {
            int added = 0, shown = 0;
            for (int i = 0; i < NROWS; i++)
            {
                const Row* r = &kRows[i];
                if (editorOwns && r->stat) continue;   /* the HellForge Editor's FLK-28 page has it */
                shown++;
                char id[96];
                snprintf(id, sizeof id, ID_PREFIX "%s", r->key);
                umm_pair choicePairs[4];
                for (int j = 0; j < r->count; j++) choicePairs[j].key = Num(j + 1), choicePairs[j].value = Str(r->shown[j]);
                umm_table choices = {(uint32_t)r->count, UMM_TF_ARRAY, choicePairs};
                umm_value choicesV = {UMM_TAB, 0, {0}};
                choicesV.u.t = &choices;
                umm_pair specPairs[] = {
                    {Str("type"), Str("choice")}, {Str("label"), Str(r->label)}, {Str("mod"), Str(MOD_NAME)},
                    {Str("mod_id"), Str(MOD_ID)}, {Str("description"), Str(r->description)},
                    {Str("default"), Num(*r->value + 1)}, {Str("choices"), choicesV}};
                umm_table spec = {(uint32_t)(sizeof specPairs / sizeof specPairs[0]), 0, specPairs};
                umm_value specV = {UMM_TAB, 0, {0}};
                specV.u.t = &spec;
                umm_value args[2] = {Str(id), specV};
                if (Call(reg.u.fn, 2, args, NULL) <= 0) continue;
                callbacks[i] = (umm_callback){sizeof(umm_callback), 0, CbCall, CbRetain, CbRelease, &kOwner, (uintptr_t)i};
                umm_value fn = {UMM_FN, 0, {0}};
                fn.u.fn = &callbacks[i];
                umm_value a2[2] = {Str(id), fn};
                Call(onc.u.fn, 2, a2, NULL);
                umm_value a3[2] = {Str(id), Num(*r->value + 1)};   /* (the file's value is the truth) */
                Call(set.u.fn, 2, a3, NULL);
                added++;
            }
            done = added > 0;
            HF_API(omod)->log(omod, "settings: %d of %d rows in Universal Mod Menu (MODS > %s)%s", added, shown, MOD_NAME,
                editorOwns ? "; AP, spread and damage are on the HellForge Editor's FLK-28 page" : "");
        }
    }
    ArenaFree(&ar);
    return done;
}

/* ---- the menu: HD2_MOD_OPTIONS_v1 (its own MODS entry), when UMM's table is not there ----------------------------- */
static void V1Changed(void* user, const char* id, int32_t value) { (void)id; Changed((int)(intptr_t)user, (int)value); }
static int RegisterV1(void)
{
#ifdef _WIN32
    const Hd2ModOptionsApi* api = hd2_mod_options();
    if (!api) return 0;
    int added = 0, shown = 0;
    for (int i = 0; i < NROWS; i++)
    {
        const Row* r = &kRows[i];
        if (editorOwns && r->stat) continue;
        shown++;
        char id[96];
        snprintf(id, sizeof id, ID_PREFIX "%s", r->key);
        Hd2ModOption o = {sizeof o, MOD_NAME, id, r->label, MOD_TEXT, HD2_MOD_OPTION_CHOICE, (uint32_t)r->count, r->shown,
            *r->value, V1Changed, (void*)(intptr_t)i};
        if (api->register_option(&o)) added++;
    }
    HF_API(omod)->log(omod, "settings: %d of %d rows in the MODS tab as %s (HD2_MOD_OPTIONS_v1)", added, shown, MOD_NAME);
    return added > 0;
#else
    return 0;
#endif
}

/* ---- the menu: (1.8.6) the Vanilla Plus Megapack's Mod Options Menu (vpm_mom.h) ----------------------------------- */
static void VpmChanged(const char* id, double value, void* user)
{
    (void)id;
    Changed((int)(intptr_t)user, (int)(value + 0.5) - 1);   /* choices are 1-based */
}
static int vpmLogged;
static int RegisterVpm(void)
{
#ifdef _WIN32
    HMODULE dll = GetModuleHandleA("vanilla_plus_megapack.dll");
    if (!dll) return 0;
    VpmMomApiFn find = (VpmMomApiFn)(void*)GetProcAddress(dll, "vpm_mom_api");
    const VpmMomApi* api = find ? find(1) : NULL;
    if (!api || api->version != 1 || api->size < sizeof(VpmMomApi) || api->spec_size != sizeof(VpmMomSpec)
        || !api->register_option || !api->set || !api->on_change)
    {
        if (!vpmLogged++) HF_API(omod)->log(omod, "settings: the Vanilla Plus Megapack is loaded but its Mod Options Menu "
            "is %s", !find ? "not offered (no vpm_mom_api)" : !api ? "off" : "not the layout this pack knows: other menus tried");
        return 0;
    }
    int added = 0, shown = 0;
    for (int i = 0; i < NROWS; i++)
    {
        const Row* r = &kRows[i];
        if (editorOwns && r->stat) continue;
        shown++;
        static char ids[NROWS][96];
        snprintf(ids[i], sizeof ids[i], ID_PREFIX "%s", r->key);
        VpmMomSpec spec;
        memset(&spec, 0, sizeof spec);
        spec.type = "choice", spec.label = r->label, spec.mod = MOD_NAME, spec.mod_id = MOD_ID;
        spec.description = r->description, spec.choices = r->shown, spec.count = r->count;
        spec.has_default = 1, spec.default_value = *r->value + 1;
        const char* why = NULL;
        if (!api->register_option(ids[i], &spec, &why))
        {
            HF_API(omod)->log(omod, "settings: the Vanilla Plus Megapack's menu refused %s: %s", ids[i], why ? why : "no reason given");
            continue;
        }
        api->on_change(ids[i], VpmChanged, (void*)(intptr_t)i);
        why = NULL;
        api->set(ids[i], *r->value + 1, &why);   /* (the file's value is the truth) */
        added++;
    }
    HF_API(omod)->log(omod, "settings: %d of %d rows in the Vanilla Plus Megapack's Mod Options Menu (MODS > %s)%s", added,
        shown, MOD_NAME, editorOwns ? "; AP, spread and damage are on the HellForge Editor's FLK-28 page" : "");
    return added > 0;
#else
    return 0;
#endif
}

/* Each game-thread frame until registered: the Vanilla Plus Megapack's menu or UMM's table first, else the v1 entry
 * (after ~5 s, so a slow menu wins). */
void FlakOptionsStep(HfMod* mod)
{
    if (registered || !omod) return;
    (void)mod;
    frames++;
    if (RegisterVpm()) { registered = 3; return; }
    if (RegisterMenu()) { registered = 1; return; }
    if (frames > 300 && RegisterV1()) { registered = 2; return; }
    if (frames == 1800) HF_API(omod)->log(omod, "settings: no mod menu found after 30 s (the Vanilla Plus Megapack's, Universal "
        "Mod Menu's or HD2_MOD_OPTIONS_v1): the settings are in mods\\" INI_NAME " only");
}
