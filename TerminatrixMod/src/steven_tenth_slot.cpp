#include "steven_tenth_slot.h"

#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>

typedef void (__fastcall* Queue_t)(void* manager, void* idStr, int diff);
typedef void (__fastcall* StrCtor_t)(void* strBuf, const char* s);
typedef void (__fastcall* StrAssign_t)(void* str, const char* s, size_t n);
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

static bool SigMatch(uintptr_t rva, const uint8_t* sig, size_t n) {
    return memcmp((const void*)(g_base + rva), sig, n) == 0;
}

static bool Require(bool ok, const char* what) {
    if (!ok && g_mj && g_mj->Log) g_mj->Log("Terminatrix", "stevenx: %s signature mismatch", what);
    return ok;
}

static const char* StringData(const void* p) {
    if (!p) return nullptr;
    const size_t len = *(const size_t*)((const char*)p + 0x10);
    const size_t cap = *(const size_t*)((const char*)p + 0x18);
    if (len == 0 || len > cap) return nullptr;
    const char* s = cap >= 16 ? *(const char* const*)p : (const char*)p;
    return s ? s : nullptr;
}

/* std::string the engine's way (RVA 0x52AF0). Every MenuPanel entry point below destroys the name it is handed,
   so each call gets a fresh short (inline-storage) string. */
static void MakeName(void* buf, const char* s) {
    memset(buf, 0, 0x20);
    fnStrCtor(buf, s);
}

static void __fastcall Hook_Queue(void* manager, void* idStr, int diff) {
    void* use = idStr;
    const char* id = StringData(idStr);
    if (g_mj && g_mj->Log) g_mj->Log("Terminatrix", "stevenx queue: id '%s' diff %d armed %d prompt %d", id ? id : "", diff, (int)g_swapArmed, (int)g_promptCX);
    if ((g_swapArmed || g_promptCX) && fnStrCtor && id && strcmp(id, "terminator_3") == 0) {
        char idBuf[0x20];
        MakeName(idBuf, "terminatrix");
        use = idBuf;
        g_swapArmed = false;
        g_promptCX = false;
        if (g_mj && g_mj->Log) g_mj->Log("Terminatrix", "stevenx: terminatrix summoned (difficulty %d)", diff);
    }
    if (fnQueue) fnQueue(manager, use, diff);
}

static void __fastcall Hook_Prompt(void* text, void* a, void* b, void* c) {
    void* use = text;
    const char* key = StringData(text);
    g_promptCX = false;
    if (g_swapArmed && key && strcmp(key, "POPUP_TRY_RESUMMON_T3") == 0) {
        char keyBuf[0x20];
        MakeName(keyBuf, "POPUP_TRY_RESUMMON_TX");
        use = keyBuf;
        g_swapArmed = false;
        g_promptCX = true;
        if (g_mj && g_mj->Log) g_mj->Log("Terminatrix", "stevenx: prompt key swapped to POPUP_TRY_RESUMMON_TX");
    }
    if (fnPrompt) fnPrompt(use, a, b, c);
}

typedef void* (__fastcall* ElementFactory_t)(void* container, void* name, void* a, void* b);
typedef void* (__fastcall* MenuBuilder_t)(void* self, int type, void* def);
typedef uintptr_t (__fastcall* GridRefresh_t)(void* self, int delta);
typedef void* (__fastcall* Alloc_t)(uint32_t size);
typedef void (__fastcall* Click_t)(void* closure);
typedef bool (__fastcall* Contains_t)(void* vec, void* keyStr);
typedef void* (__fastcall* GetButton_t)(void* panel, void* nameStr, bool createIfMissing);
typedef void (__fastcall* HideButton_t)(void* panel, void* nameStr);
typedef void (__fastcall* ShowButton_t)(void* panel, void* nameStr);
typedef void (__fastcall* StrCopy_t)(void* dstStr, const void* srcStr);
typedef void (__fastcall* VecEmplace_t)(void* vec, void* where, const void* str);
typedef void (__fastcall* BeatBoss_t)(void* ctx);

static ElementFactory_t fnElementFactory = nullptr;
static MenuBuilder_t fnMenuBuilder = nullptr;
static GridRefresh_t fnGridRefresh = nullptr;
static Alloc_t fnAlloc = nullptr;
static Click_t fnClickCol3 = nullptr;
static Contains_t fnContains = nullptr;
static GetButton_t fnGetButton = nullptr;
static HideButton_t fnHideButton = nullptr;
static ShowButton_t fnShowButton = nullptr;
static StrAssign_t fnStrAssign = nullptr;
static StrCopy_t fnStrCopy = nullptr;
static VecEmplace_t fnVecEmplace = nullptr;
static BeatBoss_t fnBeatBoss = nullptr;
static void* g_officeContainer = nullptr;

static bool Readable(const void* p) {
    MEMORY_BASIC_INFORMATION mbi;
    if (!p || VirtualQuery(p, &mbi, sizeof(mbi)) != sizeof(mbi)) return false;
    return (mbi.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) != 0;
}

static int ReadInt(const void* base, size_t off, int fallback) {
    const char* p = (const char*)base + off;
    return Readable(p) ? *(const int*)p : fallback;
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

/* glaiel::GlobalProgressionData (the progression context, reached as [[exe+0x13DAC30]+0x5A8]) in Mewgenics v1.1.21239.
   +0x440  int, act-3 row's selected difficulty: written by the office arrows at RVA 0x282301 and the value the
           row's resummon closure queues the fight with (RVA 0x283E05).
   +0x44C  int, highest difficulty terminator_3 has been beaten on: GlobalProgressionData::BeatHouseBoss, act 3 /
           index 3 branch at RVA 0x1C7212 (prologue 48 89 5c 24 10 48 89 74 24 18 48 89 7c 24 20), saved with the
           campaign through RVA 0x1D3B90. The vanilla office shows a boss button iff this value >= the selected
           difficulty (RVA 0x28245F / 0x28262B).
   +0x458  std::string, id of the house boss currently incoming (BeatHouseBoss clears it at RVA 0x1C7235).
   +0x4A0  std::vector<std::string>, ids of beaten house bosses. Saved with the campaign (RVA 0x1D4056 -> 0x1DA440 /
           0x1DA620) and only ever queried by name (RVA 0x49DD0), so it also carries the per-difficulty C-X clears:
           the per-boss table at +0x408 has a slot for each of the nine vanilla bosses only (house_boss_info act /
           index), and terminatrix is act 3 / index 4. */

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

static void* ResolveBossStateMap() {
    void* ctx = ResolveContext();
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
    char keyBuf[0x20];
    MakeName(keyBuf, id);
    return fnContains(map, keyBuf);
}

/* std::string copy constructor RVA 0x52460 (48 89 5c 24 08 48 89 74 24 10 48 89 7c 24 18) and the growing
   vector<std::string> insert RVA 0x4C5F0 (48 89 5c 24 08 48 89 6c 24 10 48 89 74 24 18): the same append the
   engine does at RVA 0x1C6A9E — skip when present, else copy-construct into the spare tail slot or grow. */
static void PushBossId(void* list, const char* id) {
    if (!fnStrCopy || !fnVecEmplace) return;
    if (ContainsBoss(list, id)) return;
    char copy[0x20];
    MakeName(copy, id);
    void* end = *(void**)((char*)list + 8);
    if (end != *(void**)((char*)list + 0x10)) {
        fnStrCopy(end, copy);
        *(void**)((char*)list + 8) = (char*)end + 0x20;
    } else {
        fnVecEmplace(list, end, copy);
    }
}

static void MarkCxClear(int diff) {
    void* beatenList = ResolveBossStateMap();
    if (!beatenList) return;
    char marker[16];
    snprintf(marker, sizeof(marker), "cx_clear_%d", diff);
    PushBossId(beatenList, marker);
    if (g_mj && g_mj->Log) g_mj->Log("Terminatrix", "stevenx: terminatrix cleared on difficulty %d", diff);
}

static bool CxClearedAt(void* beatenList, int diff) {
    char marker[16];
    snprintf(marker, sizeof(marker), "cx_clear_%d", diff);
    return ContainsBoss(beatenList, marker);
}

/* GlobalProgressionData::BeatHouseBoss in Mewgenics v1.1.21239, RVA 0x1C69D0 (prologue
   48 89 5c 24 10 48 89 74 24 18 48 89 7c 24 20). It clears +0x458 / +0x480 before returning, so the beaten id and
   the fight difficulty are read on entry. */
static void __fastcall Hook_BeatBoss(void* ctx) {
    char id[64] = {};
    int diff = -1;
    const bool known = ctx && Readable((const char*)ctx + 0x480)
        && ReadMsString((uintptr_t)ctx + 0x458, id, sizeof(id));
    if (known) diff = *(const int*)((const char*)ctx + 0x480);
    if (fnBeatBoss) fnBeatBoss(ctx);
    if (!known || strcmp(id, "terminatrix") != 0 || diff < 1 || diff > 3) return;
    MarkCxClear(diff);
}

struct CxGate {
    bool valid;
    int diff;
    int t3Max;
    bool beaten;
    bool incoming;
    bool cleared;
    char incomingId[64];
};

static CxGate EvaluateCxGate() {
    CxGate g = {};
    g.t3Max = -1;
    void* ctx = ResolveContext();
    if (!ctx) return g;
    g.valid = true;
    g.diff = ReadInt(ctx, 0x440, 0);
    if (g.diff < 0 || g.diff > 3) g.diff = 0;
    g.t3Max = ReadInt(ctx, 0x44c, -1);
    g.incoming = ReadMsString((uintptr_t)ctx + 0x458, g.incomingId, sizeof(g.incomingId)) && g.incomingId[0] != 0;
    void* map = ResolveBossStateMap();
    g.beaten = map && ContainsBoss(map, "terminatrix");
    g.cleared = g.diff == 0 ? g.beaten : map && CxClearedAt(map, g.diff);
    return g;
}

/* Threshold only: beaten C-X plus terminator_3 beaten on this difficulty. `incoming` is not part of the
   threshold — a boss being incoming only blocks the click, it must not hide an unlocked button. */
static bool CxUnlockable(const CxGate& g) {
    return g.valid && g.beaten && (g.diff == 0 || g.t3Max >= g.diff);
}

static bool CxGateOpen(const CxGate& g) {
    return CxUnlockable(g) && !g.incoming;
}

static const char* CxGateReason(const CxGate& g) {
    if (!g.valid) return "no progression context";
    if (g.incoming) return "boss incoming";
    if (!g.beaten) return "terminatrix not beaten";
    if (g.diff > 0 && g.t3Max < g.diff) return "terminator_3 not beaten on this difficulty";
    return "open";
}

static void __fastcall ClickThunk(void* closure) {
    const CxGate g = EvaluateCxGate();
    if (!CxGateOpen(g)) {
        if (g_mj && g_mj->Log) {
            if (g.incoming) g_mj->Log("Terminatrix", "stevenx: cx button locked (boss incoming '%s')", g.incomingId);
            else g_mj->Log("Terminatrix", "stevenx: cx button locked (%s)", CxGateReason(g));
        }
        return;
    }
    g_swapArmed = true;
    if (fnClickCol3) fnClickCol3(closure);
}

/* glaiel::Button (Engine\UtilComponents\Button.cpp) in Mewgenics v1.1.21239.
   +0x2F0 int state: 0 up / 1 over / 2 down / 3 selected / 4 disabled / 5 enable.
   +0x300 + state*0x20: std::string frame label for that state; empty means the clip's default name. The vanilla
           office writes up_dead/over_dead/down_dead/disabled_dead to +0x300/+0x320/+0x340/+0x380 for beaten bosses
           (RVA 0x28267A..0x28296E) through std::string::assign at RVA 0x520D0. Button::update (RVA 0x97E330)
           re-applies the label of the current state every frame when +0x235 is 0 (the office button case).
   +0xF0  pointer to the click closure (std::_Func_impl_no_alloc, invoked at RVA 0x97E9C4 as vtable[2]).

   HideButton (RVA 0x97C930) does two things: state = 4, then clears bit 0x20 in the registry entry at
   [panel+0x38] map value +8. ShowButton (RVA 0x97CA00) sets that bit and lifts state 4 -> 5 (state 5 or lower is
   left alone). A cleared bit alone already removes the button from the draw list, so "greyed but visible" is
   bit set + state 4 — exactly what the vanilla incoming branch does (RVA 0x2824E1: state = 4 after the per-boss
   enable pass, never HideButton). State 4 survives the per-frame loops (RVA 0x980740 / 0x980410): their
   interaction test 0x97EAF0 returns false for state 4, so the state reset is skipped. */

static void SetStateLabels(void* elem, bool cleared) {
    static const char* const state[4] = {"up", "over", "down", "disabled"};
    static const size_t offset[4] = {0x300, 0x320, 0x340, 0x380};
    for (int i = 0; i < 4; ++i) {
        char label[24];
        snprintf(label, sizeof(label), "%s%s", state[i], cleared ? "_dead" : "");
        char* field = (char*)elem + offset[i];
        const char* cur = StringData(field);
        if (cur ? strcmp(cur, label) == 0 : label[0] == 0) continue;
        fnStrAssign(field, label, strlen(label));
    }
}

static void RefreshCxButton(void* page) {
    void* panel = nullptr;
    void** holder = (void**)((char*)page + 0x18);
    if (Readable(holder)) {
        const void* h = *holder;
        if (h && Readable((const char*)h + 0x40)) panel = *(void**)((char*)h + 0x40);
    }
    if (!panel) return;
    char name[0x20];
    MakeName(name, "a3cx");
    void* elem = fnGetButton(panel, name, false);
    if (!elem) return;
    const CxGate g = EvaluateCxGate();
    const bool unlockable = CxUnlockable(g);
    SetStateLabels(elem, g.cleared);
    const char* result;
    if (!unlockable) {
        /* Threshold not met: hard hide, the button does not exist on screen. */
        MakeName(name, "a3cx");
        fnHideButton(panel, name);
        result = "hidden";
    } else {
        /* Registered (bit 0x20 set). ShowButton only lifts state 4 to 5, so an incoming placeholder must be
           written back to 4 afterwards; clicks are already blocked by CxGateOpen in ClickThunk. */
        MakeName(name, "a3cx");
        fnShowButton(panel, name);
        if (g.incoming) {
            *(volatile int*)((char*)elem + 0x2F0) = 4;
            result = "incoming-greyed";
        } else {
            result = "enabled";
        }
    }
    if (g_mj && g_mj->Log) {
        g_mj->Log("Terminatrix", "stevenx: cx state diff %d t3max %d beaten %d cleared %d incoming %d -> %s",
            g.diff, g.t3Max, (int)g.beaten, (int)g.cleared, (int)g.incoming, result);
    }
}

static uintptr_t __fastcall Hook_GridRefresh(void* self, int delta) {
    const uintptr_t ret = fnGridRefresh ? fnGridRefresh(self, delta) : 0;
    RefreshCxButton(self);
    return ret;
}

static void* __fastcall Hook_MenuBuilder(void* self, int type, void* def) {
    g_officeContainer = nullptr;
    return fnMenuBuilder ? fnMenuBuilder(self, type, def) : nullptr;
}

static void* __fastcall CloneShallow(void* self, void* where) {
    if (!where || where == self) return self;
    memcpy(where, self, 0x40);
    return where;
}

static void __fastcall NoopDtor(void* self, char freeSelf) {
    (void)self;
    (void)freeSelf;
}

/* MSVC std::_Func_impl_no_alloc vtable (game table RVA 0xF03C50): [0] _Copy -> where, [1] _Move -> where,
   [2] _Do_call, [3] _Target_type, [4] _Delete_this(bool), [5] _Get. The clone shares the original closure's
   captured strings, so its copies stay ours and its destructors free nothing. */

static void* __fastcall Hook_ElementFactory(void* container, void* name, void* a, void* b) {
    const char* s = StringData(name);
    const bool anchor = s && strcmp(s, "a3h3") == 0;
    if (!fnElementFactory) return nullptr;
    void* elem = fnElementFactory(container, name, a, b);
    if (!anchor || container == g_officeContainer || !elem) return elem;
    g_officeContainer = container;
    void* srcClosure = *(void**)((const char*)elem + 0xF0);
    if (!srcClosure) return elem;
    void* closure = fnAlloc(0x40);
    if (!closure) return elem;
    char makeName[0x20];
    MakeName(makeName, "a3cx");
    void* made = fnElementFactory(container, makeName, a, b);
    if (!made || made == elem) return elem;
    memcpy(closure, srcClosure, 0x40);
    static void* vt[6];
    void** srcVt = *(void***)srcClosure;
    for (int i = 0; i < 6; ++i) vt[i] = srcVt[i];
    vt[0] = (void*)CloneShallow;
    vt[1] = (void*)CloneShallow;
    vt[2] = (void*)ClickThunk;
    vt[4] = (void*)NoopDtor;
    *(void**)closure = vt;
    *(void**)((char*)made + 0xF0) = closure;
    if (g_mj && g_mj->Log) g_mj->Log("Terminatrix", "stevenx: cx button element %p ready (src %p closure %p)", made, s, closure);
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

    static const uint8_t SIG_ALLOC[11] = {0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0xd9,0xeb,0x0f};
    static const uint8_t SIG_THUNK[10] = {0x48,0x83,0xc1,0x08,0xba,0x03,0x00,0x00,0x00,0xe9};
    static const uint8_t SIG_CONTAINS[15] = {0x48,0x89,0x5c,0x24,0x18,0x48,0x89,0x74,0x24,0x20,0x57,0x48,0x83,0xec,0x20};
    static const uint8_t SIG_ASSIGN[14] = {0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x6c,0x24,0x18,0x56,0x57,0x41,0x57};
    static const uint8_t SIG_GETBUTTON[15] = {0x48,0x89,0x54,0x24,0x10,0x53,0x55,0x56,0x57,0x41,0x54,0x41,0x56,0x41,0x57};
    static const uint8_t SIG_HIDEBUTTON[13] = {0x48,0x89,0x5c,0x24,0x18,0x48,0x89,0x54,0x24,0x10,0x55,0x56,0x57};
    static const uint8_t SIG_BUILDER[15] = {0x48,0x8b,0xc4,0x4c,0x89,0x40,0x18,0x55,0x53,0x56,0x57,0x41,0x54,0x41,0x55};
    static const uint8_t SIG_FACTORY[15] = {0x4c,0x89,0x4c,0x24,0x20,0x4c,0x89,0x44,0x24,0x18,0x48,0x89,0x54,0x24,0x10};
    static const uint8_t SIG_GRID[14] = {0x89,0x54,0x24,0x10,0x55,0x53,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x56};
    static const uint8_t SIG_STRCOPY[15] = {0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x74,0x24,0x10,0x48,0x89,0x7c,0x24,0x18};
    static const uint8_t SIG_VECEMPLACE[15] = {0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x10,0x48,0x89,0x74,0x24,0x18};
    static const uint8_t SIG_BEATBOSS[15] = {0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x74,0x24,0x18,0x48,0x89,0x7c,0x24,0x20};

    const bool sigButton = Require(SigMatch(0xd3e0a4, SIG_ALLOC, sizeof(SIG_ALLOC)), "alloc")
        && Require(SigMatch(0x285980, SIG_THUNK, sizeof(SIG_THUNK)), "click thunk")
        && Require(SigMatch(0x49dd0, SIG_CONTAINS, sizeof(SIG_CONTAINS)), "contains")
        && Require(SigMatch(0x520d0, SIG_ASSIGN, sizeof(SIG_ASSIGN)), "string assign")
        && Require(SigMatch(0x52460, SIG_STRCOPY, sizeof(SIG_STRCOPY)), "string copy")
        && Require(SigMatch(0x4c5f0, SIG_VECEMPLACE, sizeof(SIG_VECEMPLACE)), "vector insert")
        && Require(SigMatch(0x97c4f0, SIG_GETBUTTON, sizeof(SIG_GETBUTTON)), "get button")
        && Require(SigMatch(0x97c930, SIG_HIDEBUTTON, sizeof(SIG_HIDEBUTTON)), "hide button")
        && Require(SigMatch(0x97ca00, SIG_HIDEBUTTON, sizeof(SIG_HIDEBUTTON)), "show button")
        && Require(SigMatch(0x280660, SIG_BUILDER, sizeof(SIG_BUILDER)), "menu builder")
        && Require(SigMatch(0x97c070, SIG_FACTORY, sizeof(SIG_FACTORY)), "element factory")
        && Require(SigMatch(0x282110, SIG_GRID, sizeof(SIG_GRID)), "grid refresh")
        && Require(SigMatch(0x1c69d0, SIG_BEATBOSS, sizeof(SIG_BEATBOSS)), "beat house boss");
    if (sigButton) {
        fnAlloc = (Alloc_t)(gameBase + 0xd3e0a4);
        fnClickCol3 = (Click_t)(gameBase + 0x285980);
        fnContains = (Contains_t)(gameBase + 0x49dd0);
        fnStrAssign = (StrAssign_t)(gameBase + 0x520d0);
        fnStrCopy = (StrCopy_t)(gameBase + 0x52460);
        fnVecEmplace = (VecEmplace_t)(gameBase + 0x4c5f0);
        fnGetButton = (GetButton_t)(gameBase + 0x97c4f0);
        fnHideButton = (HideButton_t)(gameBase + 0x97c930);
        fnShowButton = (ShowButton_t)(gameBase + 0x97ca00);
        mj->InstallHook(0x280660, 15, (void*)Hook_MenuBuilder, (void**)&fnMenuBuilder, 20, "Terminatrix");
        mj->InstallHook(0x97c070, 15, (void*)Hook_ElementFactory, (void**)&fnElementFactory, 20, "Terminatrix");
        mj->InstallHook(0x282110, 14, (void*)Hook_GridRefresh, (void**)&fnGridRefresh, 20, "Terminatrix");
        mj->InstallHook(0x1c69d0, 15, (void*)Hook_BeatBoss, (void**)&fnBeatBoss, 20, "Terminatrix");
        mj->Log("Terminatrix", "stevenx: ready (cx button on act-3 row)");
    } else {
        mj->Log("Terminatrix", "stevenx: C-X button not installed");
    }
    return fnQueue != nullptr;
#endif
}
