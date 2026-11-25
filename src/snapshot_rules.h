/* snapshot_rules.h (Strat Pack 1.11.2, the same rules as Scope of Authority 2.21.0's soa_owner.c): which profile the
 * session runs, whether the account sync's seal is one HellForge 0.5 honours (version 2, at most 14 days old), and
 * whether the session is sandboxed so mods cannot read the sync at all. Included once, by hyperion_owner.c. */
#pragma once
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "hellforge_mod.h"

static char* snap_read_all(const char* path, size_t* size)
{
    FILE* f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char* text = n > 0 && n < (64l << 20) ? (char*)malloc((size_t)n + 1) : NULL;
    if (text) { *size = fread(text, 1, (size_t)n, f); text[*size] = 0; }
    fclose(f);
    return text;
}

/* 1 when the session is HellForge's Linux sandbox, which shows the game no account-snapshot folder (root: HellForge's) */
static int snap_sandboxed(const char* root)
{
    char path[MAX_PATH], v[8];
    snprintf(path, sizeof path, "%s\\account-snapshot", root);
    return GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES && GetEnvironmentVariableA("HELLFORGE_SANDBOX_STATS", v, sizeof v) > 0;
}

/* 2.21.0: the session's profile. HellForge names it in HELLFORGE_CLOUD_DIR (...\profiles\<profile>\cloud), the folder
 * it gives the game for that profile's cloud saves, which a sandboxed session has too. launcher-settings.json's
 * "selectedProfile" is what the launcher shows selected, which a session started with another profile (the CLI, a
 * sandbox without the installation's files) does not follow; up to 2.20.0 only that was read, else "default". */
static const char* snap_session_profile(char* profile, size_t size, const char* root)
{
    char env[1024];
    DWORD got = GetEnvironmentVariableA("HELLFORGE_CLOUD_DIR", env, sizeof env);
    if (got > 0 && got < sizeof env)
    {
        for (char* c = env; *c; c++) if (*c == '/') *c = '\\';
        size_t n = strlen(env);
        while (n && env[n - 1] == '\\') env[--n] = 0;
        char* leaf = strrchr(env, '\\');
        if (leaf && !_stricmp(leaf + 1, "cloud"))
        {
            *leaf = 0;
            char* name = strrchr(env, '\\');
            if (name)
            {
                *name = 0;
                char* parent = strrchr(env, '\\');
                if (parent && !_stricmp(parent + 1, "profiles") && name[1] && !strpbrk(name + 1, "/.:"))
                {
                    snprintf(profile, size, "%s", name + 1);
                    return "the session's";
                }
            }
        }
    }
    char path[MAX_PATH];
    size_t n = 0;
    snprintf(path, sizeof path, "%s\\launcher-settings.json", root);
    char* settings = snap_read_all(path, &n);
    if (settings)
    {
        char* p = strstr(settings, "\"selectedProfile\"");
        if (p && (p = strchr(p + 17, '"')))
        {
            p++;
            size_t k = 0;
            for (; *p && *p != '"' && k + 1 < size; p++) if (*p != '\\' && *p != '/' && *p != '.') profile[k++] = *p;
            profile[k] = 0;
        }
        free(settings);
        if (profile[0]) return "the launcher's selected";
    }
    snprintf(profile, size, "default");
    return "the default";
}

/* 2.21.0: the seal as HellForge 0.5 writes it (SnapshotSeal.cs): "version" 2, signed by this PC's snapshot signer, and
 * good for 14 days from "capturedUtc". HellForge itself honours nothing premium without such a seal, so neither does
 * this mod; its signature needs HellForge's own key and is not checked here. An older HellForge (SDK below 17) writes
 * version 1 seals, which are taken as before. 0 good, else why not in why. */
#define SEAL_DAYS 14
static int snap_seal_problem(const HfApi* hf, const char* path, char* why, size_t size)
{
    size_t n = 0;
    char* text = snap_read_all(path, &n);
    if (!text) { snprintf(why, size, "its seal.json could not be read"); return 1; }
    long version = 1;
    char* v = strstr(text, "\"version\"");
    if (v) { v += 9; while (*v == ' ' || *v == ':') v++; version = strtol(v, NULL, 10); }
    int newLoader = hf->version >= 17;
    if (newLoader && version < 2)
    {
        free(text);
        snprintf(why, size, "it was synced with an older HellForge (seal version %ld): sync again (Profile > Sync Inventory)", version);
        return 1;
    }
    char* c = strstr(text, "\"capturedUtc\"");
    SYSTEMTIME at = {0};
    int parsed = 0;
    if (c && (c = strchr(c + 13, '"')))
    {
        int y, mo, d, h, mi, sec;
        if (sscanf(c + 1, "%4d-%2d-%2dT%2d:%2d:%2d", &y, &mo, &d, &h, &mi, &sec) == 6)
        {
            at.wYear = (WORD)y; at.wMonth = (WORD)mo; at.wDay = (WORD)d; at.wHour = (WORD)h; at.wMinute = (WORD)mi; at.wSecond = (WORD)sec;
            parsed = 1;
        }
    }
    free(text);
    if (!newLoader) return 0;
    FILETIME then, now;
    if (!parsed || !SystemTimeToFileTime(&at, &then)) { snprintf(why, size, "its seal has no capture time: sync again"); return 1; }
    GetSystemTimeAsFileTime(&now);
    ULARGE_INTEGER a = {{then.dwLowDateTime, then.dwHighDateTime}}, b = {{now.dwLowDateTime, now.dwHighDateTime}};
    double days = b.QuadPart > a.QuadPart ? (double)(b.QuadPart - a.QuadPart) / (864000000000.0) : 0.0;
    if (days > SEAL_DAYS)
    {
        snprintf(why, size, "its sync is %.0f days old (HellForge honours %d): sync again (Profile > Sync Inventory)", days, SEAL_DAYS);
        return 1;
    }
    return 0;
}

