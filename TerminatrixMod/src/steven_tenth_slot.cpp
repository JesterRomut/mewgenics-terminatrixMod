#include "steven_tenth_slot.h"

#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>

typedef void (__fastcall* Queue_t)(void* manager, void* idStr, int diff);
typedef void (__fastcall* StrCtor_t)(void* strBuf, const char* s);
typedef void (__fastcall* Prompt_t)(void* text, void* a, void* b, void* c);

static MewjectorAPI* g_mj = nullptr;
static uintptr_t g_base = 0;
static Queue_t fnQueue = nullptr;
static StrCtor_t fnStrCtor = nullptr;
static Prompt_t fnPrompt = nullptr;
static volatile bool g_swapArmed = false;
static volatile bool g_promptCX = false;

static const uint8_t SIG_QUEUE[15] = {0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x74,0x24,0x18,0x48,0x89,0x54,0x24,0x10};
static const uint8_t SIG_PROMPT[15] = {0x48,0x8b,0xc4,0x4c,0x89,0x40,0x18,0x48,0x89,0x50,0x10,0x48,0x89,0x48,0x08};

static const char* StringData(const void* p) {
    if (!p) return nullptr;
    const size_t len = *(const size_t*)((const char*)p + 0x10);
    const size_t cap = *(const size_t*)((const char*)p + 0x18);
    if (len == 0 || len > cap) return nullptr;
    const char* s = cap >= 16 ? *(const char* const*)p : (const char*)p;
    return s ? s : nullptr;
}

static void __fastcall Hook_Queue(void* manager, void* idStr, int diff) {
    void* use = idStr;
    const char* id = StringData(idStr);
    if (g_mj && g_mj->Log) g_mj->Log("Terminatrix", "stevenx queue: id '%s' diff %d armed %d prompt %d", id ? id : "", diff, (int)g_swapArmed, (int)g_promptCX);
    if ((g_swapArmed || g_promptCX) && fnStrCtor && id && strcmp(id, "terminator_3") == 0) {
        static char idBuf[0x20];
        memset(idBuf, 0, sizeof(idBuf));
        fnStrCtor(idBuf, "terminatrix");
        use = idBuf;
        g_swapArmed = false;
        g_promptCX = false;
        if (g_mj && g_mj->Log) g_mj->Log("Terminatrix", "stevenx: terminatrix summoned (difficulty %d)", diff);
    }
    if (fnQueue) fnQueue(manager, use, diff);
}

static void __fastcall Hook_Prompt(void* text, void* a, void* b, void* c) {
    if (g_mj && g_mj->Log) {
        const char* s = StringData(text);
        char hx[160];
        int k = 0;
        static const char* h = "0123456789abcdef";
        for (int i = 0; i < 48; ++i) {
            const unsigned char v = text ? ((const unsigned char*)text)[i] : 0;
            hx[k++] = h[v >> 4];
            hx[k++] = h[v & 15];
            hx[k++] = ' ';
        }
        hx[k] = 0;
        g_mj->Log("Terminatrix", "stevenx prompt: text %p '%s' raw[%s] a %p b %p c %p",
            text, s ? s : "", hx, a, b, c);
    }
    void* use = text;
    const char* key = StringData(text);
    g_promptCX = false;
    if (g_swapArmed && key && strcmp(key, "POPUP_TRY_RESUMMON_T3") == 0) {
        static char keyBuf[0x20];
        memset(keyBuf, 0, sizeof(keyBuf));
        if (fnStrCtor) fnStrCtor(keyBuf, "POPUP_TRY_RESUMMON_TX");
        use = keyBuf;
        g_swapArmed = false;
        g_promptCX = true;
        if (g_mj && g_mj->Log) g_mj->Log("Terminatrix", "stevenx: prompt key swapped to POPUP_TRY_RESUMMON_TX");
    }
    if (fnPrompt) fnPrompt(use, a, b, c);
}

typedef void* (__fastcall* ElementFactory_t)(void* container, void* name, void* a, void* b);
typedef void* (__fastcall* MenuBuilder_t)(void* self, int type, void* def);
typedef void* (__fastcall* Alloc_t)(uint32_t size);
typedef void (__fastcall* Click_t)(void* closure);
typedef bool (__fastcall* Contains_t)(void* map, void* keyStr);
typedef void (__fastcall* BeatBoss_t)(void* ctx);
typedef void (__fastcall* SaveOpen_t)(void* a, void* pathStr);
typedef HANDLE (WINAPI* CreateFileW_t)(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
typedef HANDLE (WINAPI* CreateFileA_t)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);

static ElementFactory_t fnElementFactory = nullptr;
static MenuBuilder_t fnMenuBuilder = nullptr;
static Alloc_t fnAlloc = nullptr;
static Click_t fnClickCol3 = nullptr;
static Contains_t fnContains = nullptr;
static BeatBoss_t fnBeatBoss = nullptr;
static SaveOpen_t fnSaveOpen = nullptr;
static void* g_officeContainer = nullptr;
static void* g_bossStateMap = nullptr;

static bool IsBossId(const char* key) {
    static const char* ids[] = {"guillotina_1","guillotina_2","guillotina_3","pyrophina","zaratana","pyrophina_vs_zaratana","terminator_1","terminator_2","terminator_3"};
    for (const char* id : ids) {
        if (strcmp(key, id) == 0) return true;
    }
    return strcmp(key, "terminatrix") == 0;
}

static bool __fastcall Hook_Contains(void* map, void* keyStr) {
    const char* key = StringData(keyStr);
    if (key && IsBossId(key)) g_bossStateMap = map;
    return fnContains(map, keyStr);
}

static bool Readable(const void* p) {
    MEMORY_BASIC_INFORMATION mbi;
    if (!p || VirtualQuery(p, &mbi, sizeof(mbi)) != sizeof(mbi)) return false;
    return (mbi.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) != 0;
}

static void* ResolveBossStateMap() {
    void** slot = (void**)(g_base + 0x13dac30);
    if (!Readable(slot)) return nullptr;
    void* mgr = *slot;
    if (!mgr) return nullptr;
    void** ctxSlot = (void**)((char*)mgr + 0x5a8);
    if (!Readable(ctxSlot)) return nullptr;
    void* ctx = *ctxSlot;
    if (!ctx) return nullptr;
    void* map = (char*)ctx + 0x4a0;
    if (!Readable(map) || !Readable((char*)map + 8)) return nullptr;
    void* begin = *(void**)map;
    void* end = *(void**)((char*)map + 8);
    if (!begin && !end) return map;
    if (!begin || !end || begin > end) return nullptr;
    const uintptr_t bytes = (uintptr_t)end - (uintptr_t)begin;
    if (bytes % 0x20 != 0 || bytes > 0x10000) return nullptr;
    return map;
}

static bool ContainsBoss(void* map, const char* id) {
    if (!map || !fnContains || !fnStrCtor) return false;
    static char keyBuf[0x20];
    memset(keyBuf, 0, sizeof(keyBuf));
    fnStrCtor(keyBuf, id);
    return fnContains(map, keyBuf);
}

static void __fastcall NoopDtor(void* self, char freeSelf) {
    (void)self;
    (void)freeSelf;
}

static void* ResolveContext() {
    void** slot = (void**)(g_base + 0x13dac30);
    if (!Readable(slot)) return nullptr;
    void* mgr = *slot;
    if (!mgr) return nullptr;
    void** ctxSlot = (void**)((char*)mgr + 0x5a8);
    if (!Readable(ctxSlot)) return nullptr;
    void* ctx = *ctxSlot;
    if (!ctx || !Readable((char*)ctx + 0x460)) return nullptr;
    return ctx;
}

static int CurrentDifficulty() {
    void* ctx = ResolveContext();
    if (!ctx) return 0;
    const int d = *(int*)((char*)ctx + 0x440);
    return (d >= 0 && d <= 3) ? d : 0;
}

static char g_modDir[MAX_PATH] = {0};
static char g_saveName[48] = {0};
static volatile LONG g_unlockCount = 0;
static volatile LONG g_needsBackfill = 0;
static bool g_unlockLoaded = false;
static volatile bool g_hookSaveSeen = false;
static char g_unlockLoadedFor[48] = {0};

struct UnlockRec {
    char id[24];
    int diff;
};
static UnlockRec g_unlocks[64];

static const char* UnlockSaveTag() {
    return g_saveName[0] ? g_saveName : "default";
}

static void BuildUnlockPath(char* out, size_t n) {
    if (!g_modDir[0]) {
        out[0] = 0;
        return;
    }
    snprintf(out, n, "%s\\cx_unlocks\\%s.txt", g_modDir, UnlockSaveTag());
}

static void EnsureUnlockDir() {
    if (!g_modDir[0]) return;
    char dir[MAX_PATH];
    snprintf(dir, sizeof(dir), "%s\\cx_unlocks", g_modDir);
    CreateDirectoryA(dir, nullptr);
}

static bool TryMigrateFile(const char* src, const char* dst) {
    if (!src || !src[0] || !dst) return false;
    if (GetFileAttributesA(src) == INVALID_FILE_ATTRIBUTES) return false;
    if (!CopyFileA(src, dst, FALSE)) return false;
    char renamed[MAX_PATH];
    snprintf(renamed, sizeof(renamed), "%s.migrated", src);
    MoveFileA(src, renamed);
    return true;
}

static void MigrateLegacyUnlocks(const char* dst) {
    if (GetFileAttributesA(dst) != INVALID_FILE_ATTRIBUTES) return;
    char p[MAX_PATH];
    if (g_modDir[0]) {
        snprintf(p, sizeof(p), "%s\\cx_unlocks.txt", g_modDir);
        if (TryMigrateFile(p, dst)) return;
        if (strcmp(UnlockSaveTag(), "default") != 0) {
            snprintf(p, sizeof(p), "%s\\cx_unlocks\\default.txt", g_modDir);
            if (TryMigrateFile(p, dst)) return;
        }
    }
    char appdata[MAX_PATH] = {0};
    if (ExpandEnvironmentStringsA("%APPDATA%\\Glaiel Games\\Mewgenics\\cx_unlocks.txt", appdata, MAX_PATH) > 0 &&
        GetFileAttributesA(appdata) != INVALID_FILE_ATTRIBUTES) {
        if (CopyFileA(appdata, dst, FALSE)) DeleteFileA(appdata);
    }
}

static void AppendUnlockLine(const char* id, int diff) {
    char path[MAX_PATH];
    BuildUnlockPath(path, sizeof(path));
    if (!path[0]) return;
    EnsureUnlockDir();
    FILE* f = fopen(path, "a");
    if (!f) return;
    fprintf(f, "%s %d\n", id, diff);
    fclose(f);
}

static void AddUnlockMem(const char* id, int diff) {
    if (!id || !id[0] || diff < 0 || diff > 3) return;
    for (LONG i = 0; i < g_unlockCount; ++i) {
        if (g_unlocks[i].diff == diff && strcmp(g_unlocks[i].id, id) == 0) return;
    }
    if (g_unlockCount >= 64) return;
    strncpy(g_unlocks[g_unlockCount].id, id, sizeof(g_unlocks[0].id) - 1);
    g_unlocks[g_unlockCount].diff = diff;
    g_unlockCount++;
}

static void AddUnlock(const char* id, int diff) {
    const LONG before = g_unlockCount;
    AddUnlockMem(id, diff);
    if (g_unlockCount != before) AppendUnlockLine(id, diff);
}

static void RewriteUnlockFile() {
    char path[MAX_PATH];
    BuildUnlockPath(path, sizeof(path));
    if (!path[0]) return;
    FILE* f = fopen(path, "w");
    if (!f) return;
    for (LONG i = 0; i < g_unlockCount; ++i) fprintf(f, "%s %d\n", g_unlocks[i].id, g_unlocks[i].diff);
    fclose(f);
}

static void ResolveSaveNameByMtime() {
    char base[MAX_PATH] = {0};
    if (ExpandEnvironmentStringsA("%APPDATA%\\Glaiel Games\\Mewgenics", base, MAX_PATH) == 0) return;
    char pattern[MAX_PATH];
    snprintf(pattern, sizeof(pattern), "%s\\*", base);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    ULONGLONG best = 0;
    char bestName[48] = {0};
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
        if (fd.cFileName[0] == '.') continue;
        char sub[MAX_PATH];
        char pat2[MAX_PATH];
        snprintf(sub, sizeof(sub), "%s\\%s\\saves", base, fd.cFileName);
        snprintf(pat2, sizeof(pat2), "%s\\*.sav", sub);
        WIN32_FIND_DATAA fd2;
        HANDLE h2 = FindFirstFileA(pat2, &fd2);
        if (h2 == INVALID_HANDLE_VALUE) continue;
        do {
            const ULONGLONG t = ((ULONGLONG)fd2.ftLastWriteTime.dwHighDateTime << 32) | fd2.ftLastWriteTime.dwLowDateTime;
            if (t > best) {
                best = t;
                strncpy(bestName, fd2.cFileName, sizeof(bestName) - 1);
                bestName[sizeof(bestName) - 1] = 0;
            }
        } while (FindNextFileA(h2, &fd2));
        FindClose(h2);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    char* dot = strrchr(bestName, '.');
    if (dot) *dot = 0;
    if (bestName[0] && strcmp(bestName, g_saveName) != 0) {
        strncpy(g_saveName, bestName, sizeof(g_saveName) - 1);
        if (g_mj && g_mj->Log) g_mj->Log("Terminatrix", "stevenx: save fallback '%s'", g_saveName);
    }
}

static void MaybeCommitPending();

static DWORD WINAPI SaveWatchThread(LPVOID) {
    for (;;) {
        MaybeCommitPending();
        if (!g_hookSaveSeen) ResolveSaveNameByMtime();
        Sleep(10000);
    }
    return 0;
}

static bool RpmCopy(uintptr_t addr, void* dst, size_t n) {
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), (const void*)addr, dst, n, &got) && got == n;
}

static bool ReadMsString(uintptr_t addr, char* out, size_t outSize) {
    if (!addr || !out || outSize < 8) return false;
    unsigned long long hdr[4] = {0, 0, 0, 0};
    if (!RpmCopy(addr, hdr, sizeof(hdr))) return false;
    const size_t len = (size_t)hdr[2];
    const size_t cap = (size_t)hdr[3];
    if (len == 0 || len > cap || len > 256 || len > outSize - 1) return false;
    if (cap >= 16) {
        if (!RpmCopy((uintptr_t)hdr[0], out, len)) return false;
    } else {
        memcpy(out, hdr, len);
    }
    out[len] = 0;
    return true;
}

static void LoadUnlocks() {
    MaybeCommitPending();
    if (!g_hookSaveSeen) ResolveSaveNameByMtime();
    const char* tag = UnlockSaveTag();
    if (g_unlockLoaded && strcmp(g_unlockLoadedFor, tag) == 0) return;
    g_unlockCount = 0;
    g_needsBackfill = 0;
    g_unlockLoaded = true;
    memset(g_unlockLoadedFor, 0, sizeof(g_unlockLoadedFor));
    strncpy(g_unlockLoadedFor, tag, sizeof(g_unlockLoadedFor) - 1);
    char path[MAX_PATH];
    BuildUnlockPath(path, sizeof(path));
    if (!path[0]) return;
    EnsureUnlockDir();
    MigrateLegacyUnlocks(path);
    FILE* f = fopen(path, "r");
    if (!f) {
        g_needsBackfill = 1;
        return;
    }
    char line[64];
    LONG lines = 0;
    while (fgets(line, sizeof(line), f)) {
        char id[24];
        int diff = -1;
        if (sscanf(line, "%23s %d", id, &diff) == 2) {
            ++lines;
            AddUnlockMem(id, diff);
        }
    }
    fclose(f);
    if (lines != g_unlockCount) RewriteUnlockFile();
    if (g_mj && g_mj->Log) g_mj->Log("Terminatrix", "stevenx: unlock load '%s' %lld entries", path, (long long)g_unlockCount);
}

static void BackfillUnlocks() {
    void* ctx = ResolveContext();
    if (!ctx) return;
    char* begin = *(char**)((char*)ctx + 0x4a0);
    char* end = *(char**)((char*)ctx + 0x4a8);
    if (!begin || !end || end <= begin) return;
    const size_t n = (size_t)(end - begin) / 0x20;
    for (size_t i = 0; i < n && i < 32; ++i) {
        const char* id = StringData(begin + i * 0x20);
        if (!id) continue;
        AddUnlock(id, 0);
    }
    if (g_mj && g_mj->Log) g_mj->Log("Terminatrix", "stevenx: unlock backfill %lld entries", (long long)g_unlockCount);
}

static bool HasUnlock(const char* id, int diff) {
    for (LONG i = 0; i < g_unlockCount; ++i) {
        if (g_unlocks[i].diff == diff && strcmp(g_unlocks[i].id, id) == 0) return true;
    }
    return false;
}

static void __fastcall Hook_BeatBoss(void* ctx) {
    if (ctx) {
        const char* id = StringData((char*)ctx + 0x458);
        const int fightDiff = *(int*)((char*)ctx + 0x480);
        const int selDiff = *(int*)((char*)ctx + 0x440);
        const int diff = (fightDiff >= 0 && fightDiff <= 3) ? fightDiff : selDiff;
        if (g_mj && g_mj->Log) g_mj->Log("Terminatrix", "stevenx: beat '%s' fight %d sel %d", id ? id : "", fightDiff, selDiff);
        if (id) AddUnlock(id, diff);
    }
    if (fnBeatBoss) fnBeatBoss(ctx);
}

static void __fastcall Hook_SaveOpen(void* a, void* pathStr) {
    const char* p = StringData(pathStr);
    if (p && strstr(p, ".sav")) {
        const char* base = p;
        for (const char* q = p; *q; ++q) {
            if (*q == '\\' || *q == '/') base = q + 1;
        }
        size_t len = 0;
        while (base[len] && base[len] != '.' && len < sizeof(g_saveName) - 1) ++len;
        if (len > 0) {
            memcpy(g_saveName, base, len);
            g_saveName[len] = 0;
            g_hookSaveSeen = true;
            if (g_mj && g_mj->Log) g_mj->Log("Terminatrix", "stevenx: save '%s'", g_saveName);
        }
    }
    if (fnSaveOpen) fnSaveOpen(a, pathStr);
}

static CreateFileW_t g_origCreateFileW = nullptr;
static CreateFileA_t g_origCreateFileA = nullptr;
static char g_pendingSave[48] = {0};
static volatile DWORD g_pendingTick = 0;

static void MaybeCommitPending() {
    if (!g_pendingSave[0]) return;
    if ((DWORD)(GetTickCount() - g_pendingTick) > 1500) {
        if (strcmp(g_pendingSave, g_saveName) != 0) {
            strncpy(g_saveName, g_pendingSave, sizeof(g_saveName) - 1);
            if (g_mj && g_mj->Log) g_mj->Log("Terminatrix", "stevenx: save '%s'", g_saveName);
        }
        g_hookSaveSeen = true;
        g_pendingSave[0] = 0;
    }
}

static void CommitPendingNow() {
    if (!g_pendingSave[0]) return;
    if (strcmp(g_pendingSave, g_saveName) != 0) {
        strncpy(g_saveName, g_pendingSave, sizeof(g_saveName) - 1);
        if (g_mj && g_mj->Log) g_mj->Log("Terminatrix", "stevenx: save '%s'", g_saveName);
    }
    g_hookSaveSeen = true;
    g_pendingSave[0] = 0;
}

static void NoteSaveCandidate(const char* name) {
    if (!name || !name[0]) return;
    if (strcmp(name, g_pendingSave) != 0) {
        strncpy(g_pendingSave, name, sizeof(g_pendingSave) - 1);
        g_pendingTick = GetTickCount();
    }
}

static void CaptureSaveFromPath(const char* ansi, DWORD access) {
    if (!ansi || !ansi[0]) return;
    static volatile LONG logs = 0;
    if (g_mj && g_mj->Log && InterlockedIncrement(&logs) <= 40) {
        g_mj->Log("Terminatrix", "stevenx: open '%s' access 0x%x", ansi, access);
    }
    NoteSaveCandidate(ansi);
}

static void CaptureSaveFromWide(const wchar_t* path, DWORD access) {
    if (!path) return;
    const wchar_t* base = path;
    for (const wchar_t* q = path; *q; ++q) {
        if (*q == L'\\' || *q == L'/') base = q + 1;
    }
    const size_t len = wcslen(base);
    if (len < 5 || _wcsicmp(base + len - 4, L".sav") != 0) return;
    char ansi[64];
    const int n = WideCharToMultiByte(CP_ACP, 0, base, (int)(len - 4), ansi, sizeof(ansi) - 1, nullptr, nullptr);
    if (n <= 0) return;
    ansi[n] = 0;
    CaptureSaveFromPath(ansi, access);
}

static HANDLE WINAPI Hook_CreateFileW(LPCWSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disposition, DWORD flags, HANDLE tmpl) {
    if (g_origCreateFileW) {
        CaptureSaveFromWide(path, access);
        return g_origCreateFileW(path, access, share, sa, disposition, flags, tmpl);
    }
    return INVALID_HANDLE_VALUE;
}

static HANDLE WINAPI Hook_CreateFileA(LPCSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disposition, DWORD flags, HANDLE tmpl) {
    if (g_origCreateFileA) {
        if (path) {
            const char* base = path;
            for (const char* q = path; *q; ++q) {
                if (*q == '\\' || *q == '/') base = q + 1;
            }
            const size_t len = strlen(base);
            if (len >= 5 && _stricmp(base + len - 4, ".sav") == 0) {
                char name[64];
                const size_t copy = (len - 4 < sizeof(name) - 1) ? len - 4 : sizeof(name) - 1;
                memcpy(name, base, copy);
                name[copy] = 0;
                CaptureSaveFromPath(name, access);
            }
        }
        return g_origCreateFileA(path, access, share, sa, disposition, flags, tmpl);
    }
    return INVALID_HANDLE_VALUE;
}

static void InstallCreateFileHook() {
    if (!g_base) return;
    uint8_t* base = (uint8_t*)g_base;
    IMAGE_DOS_HEADER* dos = (IMAGE_DOS_HEADER*)base;
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return;
    IMAGE_NT_HEADERS* nt = (IMAGE_NT_HEADERS*)(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return;
    const IMAGE_DATA_DIRECTORY dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress) return;
    IMAGE_IMPORT_DESCRIPTOR* desc = (IMAGE_IMPORT_DESCRIPTOR*)(base + dir.VirtualAddress);
    for (; desc->Name; ++desc) {
        const char* dll = (const char*)(base + desc->Name);
        if (_stricmp(dll, "kernel32.dll") != 0 && _stricmp(dll, "kernelbase.dll") != 0) continue;
        IMAGE_THUNK_DATA* oft = (IMAGE_THUNK_DATA*)(base + desc->OriginalFirstThunk);
        IMAGE_THUNK_DATA* ft = (IMAGE_THUNK_DATA*)(base + desc->FirstThunk);
        if (!oft) continue;
        for (; oft->u1.AddressOfData; ++oft, ++ft) {
            if (IMAGE_SNAP_BY_ORDINAL(oft->u1.Ordinal)) continue;
            IMAGE_IMPORT_BY_NAME* ibn = (IMAGE_IMPORT_BY_NAME*)(base + oft->u1.AddressOfData);
            const char* fname = (const char*)ibn->Name;
            const bool isW = strcmp(fname, "CreateFileW") == 0;
            const bool isA = strcmp(fname, "CreateFileA") == 0;
            if (!isW && !isA) continue;
            DWORD old = 0;
            if (VirtualProtect(&ft->u1.Function, sizeof(void*), PAGE_READWRITE, &old)) {
                if (isW) {
                    g_origCreateFileW = (CreateFileW_t)ft->u1.Function;
                    ft->u1.Function = (ULONG_PTR)&Hook_CreateFileW;
                } else {
                    g_origCreateFileA = (CreateFileA_t)ft->u1.Function;
                    ft->u1.Function = (ULONG_PTR)&Hook_CreateFileA;
                }
                VirtualProtect(&ft->u1.Function, sizeof(void*), old, &old);
                if (g_mj && g_mj->Log) g_mj->Log("Terminatrix", "stevenx: iat hook %s ok", fname);
            }
        }
    }
}

static void __fastcall ClickThunk(void* closure) {
    LoadUnlocks();
    if (g_needsBackfill) {
        if (ResolveContext()) {
            BackfillUnlocks();
            g_needsBackfill = 0;
        }
    }
    void* ctx = ResolveContext();
    char incomingBuf[64] = {0};
    const bool incoming = ctx && ReadMsString((uintptr_t)ctx + 0x458, incomingBuf, sizeof(incomingBuf)) && incomingBuf[0];
    if (incoming) {
        if (g_mj && g_mj->Log) g_mj->Log("Terminatrix", "stevenx: cx button locked (boss incoming '%s')", incomingBuf);
        return;
    }
    void* map = ResolveBossStateMap();
    if (!map) map = g_bossStateMap;
    if (!map) {
        if (g_mj && g_mj->Log) g_mj->Log("Terminatrix", "stevenx: cx gate skipped (boss state map unknown yet)");
    } else if (!ContainsBoss(map, "terminatrix")) {
        if (g_mj && g_mj->Log) g_mj->Log("Terminatrix", "stevenx: cx button locked (terminatrix not beaten)");
        return;
    } else {
        const int diff = CurrentDifficulty();
        if (diff > 0 && !HasUnlock("terminator_3", diff)) {
            if (g_mj && g_mj->Log) g_mj->Log("Terminatrix", "stevenx: cx button locked (terminator_3 not beaten on difficulty %d)", diff);
            return;
        }
    }
    g_swapArmed = true;
    if (fnClickCol3) fnClickCol3(closure);
}

static void* __fastcall Hook_MenuBuilder(void* self, int type, void* def) {
    CommitPendingNow();
    g_officeContainer = nullptr;
    return fnMenuBuilder(self, type, def);
}

static void* __fastcall Hook_ElementFactory(void* container, void* name, void* a, void* b) {
    const char* s = StringData(name);
    char srcName[0x20];
    memset(srcName, 0, sizeof(srcName));
    bool anchor = false;
    if (s && strstr(s, "3h3")) {
        anchor = true;
        strncpy(srcName, s, sizeof(srcName) - 1);
    }
    void* elem = fnElementFactory(container, name, a, b);
    if (!anchor || container == g_officeContainer || !elem || !fnStrCtor || !fnAlloc || !fnClickCol3) return elem;
    g_officeContainer = container;
    char madeName[0x20];
    memset(madeName, 0, sizeof(madeName));
    strcpy(madeName, srcName);
    char* slot = strstr(madeName, "3h3");
    memcpy(slot, "3cx", 4);
    static char nullName[0x20];
    memset(nullName, 0, sizeof(nullName));
    fnStrCtor(nullName, madeName);
    void* made = fnElementFactory(container, nullName, a, b);
    if (!made || made == elem) return elem;
    memcpy((char*)made + 0x70, (char*)elem + 0x70, 0x10);
    void* srcClosure = *(void**)((const char*)elem + 0xF0);
    if (!srcClosure) return elem;
    void* closure = fnAlloc(0x40);
    if (!closure) return elem;
    memcpy(closure, srcClosure, 0x40);
    static void* vt[6];
    void** srcVt = *(void***)srcClosure;
    for (int i = 0; i < 6; ++i) vt[i] = srcVt[i];
    vt[1] = (void*)NoopDtor;
    vt[2] = (void*)ClickThunk;
    vt[4] = (void*)NoopDtor;
    *(void**)closure = vt;
    *(void**)((char*)made + 0xF0) = closure;
    if (g_mj && g_mj->Log) g_mj->Log("Terminatrix", "stevenx: cx button element %p ready (src %p closure %p)", made, srcName, closure);
    return elem;
}

bool InitStevenTenthSlot(uintptr_t gameBase, MewjectorAPI* mj) {
#if !TX_STEVEN_TENTH_SLOT
    (void)gameBase;
    (void)mj;
    return false;
#else
    if (!gameBase || !mj || !mj->InstallHook || !mj->Log) return false;

    g_base = gameBase;
    g_mj = mj;
    fnStrCtor = (StrCtor_t)(gameBase + 0x52af0);

    if (memcmp((const void*)(gameBase + 0x1c65a0), SIG_QUEUE, sizeof(SIG_QUEUE)) != 0) {
        mj->Log("Terminatrix", "stevenx skipped: queue signature mismatch");
        return false;
    }
    const bool sigPrompt = memcmp((const void*)(gameBase + 0x77dd30), SIG_PROMPT, sizeof(SIG_PROMPT)) == 0;

    mj->InstallHook(0x1c65a0, 15, (void*)Hook_Queue, (void**)&fnQueue, 50, "Terminatrix");
    if (sigPrompt) mj->InstallHook(0x77dd30, 15, (void*)Hook_Prompt, (void**)&fnPrompt, 50, "Terminatrix");
    mj->Log("Terminatrix", "stevenx: prompt sig %d", (int)sigPrompt);
    fnAlloc = (Alloc_t)(gameBase + 0xd3e0a4);
    fnClickCol3 = (Click_t)(gameBase + 0x285980);
    static const uint8_t SIG_BUILDER[15] = {0x48,0x8b,0xc4,0x4c,0x89,0x40,0x18,0x55,0x53,0x56,0x57,0x41,0x54,0x41,0x55};
    static const uint8_t SIG_FACTORY[15] = {0x4c,0x89,0x4c,0x24,0x20,0x4c,0x89,0x44,0x24,0x18,0x48,0x89,0x54,0x24,0x10};
    if (memcmp((const void*)(gameBase + 0x280660), SIG_BUILDER, sizeof(SIG_BUILDER)) == 0) {
        mj->InstallHook(0x280660, 15, (void*)Hook_MenuBuilder, (void**)&fnMenuBuilder, 20, "Terminatrix");
    } else {
        mj->Log("Terminatrix", "stevenx: menu builder signature mismatch");
    }
    if (memcmp((const void*)(gameBase + 0x97c070), SIG_FACTORY, sizeof(SIG_FACTORY)) == 0) {
        mj->InstallHook(0x97c070, 15, (void*)Hook_ElementFactory, (void**)&fnElementFactory, 20, "Terminatrix");
    } else {
        mj->Log("Terminatrix", "stevenx: element factory signature mismatch");
    }
    static const uint8_t SIG_CONTAINS[15] = {0x48,0x89,0x5c,0x24,0x18,0x48,0x89,0x74,0x24,0x20,0x57,0x48,0x83,0xec,0x20};
    if (memcmp((const void*)(gameBase + 0x49dd0), SIG_CONTAINS, sizeof(SIG_CONTAINS)) == 0) {
        mj->InstallHook(0x49dd0, 15, (void*)Hook_Contains, (void**)&fnContains, 20, "Terminatrix");
    } else {
        mj->Log("Terminatrix", "stevenx: contains signature mismatch");
    }
    static const uint8_t SIG_BEATBOSS[15] = {0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x74,0x24,0x18,0x48,0x89,0x7c,0x24,0x20};
    if (memcmp((const void*)(gameBase + 0x1c69d0), SIG_BEATBOSS, sizeof(SIG_BEATBOSS)) == 0) {
        mj->InstallHook(0x1c69d0, 15, (void*)Hook_BeatBoss, (void**)&fnBeatBoss, 20, "Terminatrix");
    } else {
        mj->Log("Terminatrix", "stevenx: beat signature mismatch");
    }
    HMODULE selfModule = nullptr;
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)(void*)&Hook_Queue, &selfModule)) {
        char path[MAX_PATH];
        if (GetModuleFileNameA(selfModule, path, MAX_PATH)) {
            char* slash = strrchr(path, '\\');
            if (slash) {
                *slash = 0;
                strncpy(g_modDir, path, MAX_PATH - 1);
                mj->Log("Terminatrix", "stevenx: mod dir '%s'", g_modDir);
                char dirPath[MAX_PATH];
                snprintf(dirPath, sizeof(dirPath), "%s\\cx_unlocks", g_modDir);
                CreateDirectoryA(dirPath, nullptr);
            }
        }
    }
    static const uint8_t SIG_SAVEOPEN[14] = {0x48,0x89,0x54,0x24,0x10,0x48,0x89,0x4c,0x24,0x08,0x55,0x53,0x56,0x57};
    if (memcmp((const void*)(gameBase + 0x3194f0), SIG_SAVEOPEN, sizeof(SIG_SAVEOPEN)) == 0) {
        mj->InstallHook(0x3194f0, 14, (void*)Hook_SaveOpen, (void**)&fnSaveOpen, 20, "Terminatrix");
    } else {
        mj->Log("Terminatrix", "stevenx: save open signature mismatch");
    }
    InstallCreateFileHook();
    CreateThread(nullptr, 0, SaveWatchThread, nullptr, 0, nullptr);
    mj->Log("Terminatrix", "stevenx: ready (cx button on act-3 row)");
    return fnQueue != nullptr;
#endif
}
